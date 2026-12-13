"""Atomicky zapis a konzistentni cteni artefaktu.

@component artifact-python
@purpose Zapis revize artefaktu s prilohami (stejne poradi a pravidla jako C++), konzistentni cteni a uplna kontrola otisku.
@depends -

ZAPIS (write) ma stejne poradi jako ithaca::artifact::write v C++:
  1. prilohy   - kazda do docasneho souboru "<cil>.tmp" a prejmenovanim na
                 "<zaklad>.r<revize>.<jmeno><pripona>"; jmeno nese cislo NOVE revize, takze nikdy
                 neprepise soubor, na ktery odkazuje platna hlavicka,
  2. hlavicka  - docasny soubor a prejmenovani; teprve timto krokem zacne nova revize platit,
  3. uklid     - smazou se prilohy, na ktere neodkazuje nova ani predchozi hlavicka.
Ctenar (i v C++, i v jinem procesu) tak nikdy nevidi novou hlavicku se starou prilohou.
Jeden artefakt smi zapisovat jen JEDEN zapisovatel; ctenaru muze byt libovolne mnoho.

CTENI: open_artifact() precte hlavicku a otevre vsechny jeji prilohy; kdyz mezitim zapisovatel
postoupil o dve revize a prilohy uklidil, precte hlavicku znovu (nejvys 8x, pak Busy).
"""
from __future__ import annotations

import os
import re
import time
import zlib
from dataclasses import dataclass, field

from .arrays import decode_arrays
from .canonical import CHUNK_BYTES, canonical_json, hash_hex
from .errors import BUSY, FORMAT, INVALID_ARGUMENT, IO, NOT_FOUND, UNSUPPORTED, ArtifactError
from .header import (FINAL, DRAFT, HEADER_SIZE_LIMIT, LIB_VERSION, FileRef, Header, check_type,
                     content_fingerprint, header_text, normalized_data, open_for_reading, read_header)
from .msgpack_codec import pack, unpackb

# Kolikrat open_artifact() zkusi hlavicku precist znovu, kdyz mu zapisovatel uklidil prilohy.
OPEN_ATTEMPTS = 8
# Vychozi strop velikosti prilohy pri cteni do pameti (1 GiB).
READ_LIMIT = 1024 * 1024 * 1024
# Pripona priloh s MessagePackem (vychozi a jediny kodek, ktery Python modul cte a pise).
MSGPACK_EXTENSION = ".msgpack"

_SAFE_NAME = re.compile(r"[A-Za-z0-9_-]{1,64}\Z")
_SAFE_EXTENSION = re.compile(r"\.[A-Za-z0-9.]{1,15}\Z")


# ---- drobne pomucky ----------------------------------------------------------------------------

def _base_name(filename: str) -> str:
    """Zaklad jmen priloh: "eye.artifact.json" -> "eye", "eye.json" -> "eye", jinak cele jmeno."""
    for suffix in (".artifact.json", ".json"):
        if len(filename) > len(suffix) and filename.endswith(suffix):
            return filename[: -len(suffix)]
    return filename


def _revision_from_file_name(filename: str, base: str):
    """Cislo revize ze jmena "<zaklad>.r<cislo>.<zbytek>"; None = neni to priloha tohoto artefaktu."""
    prefix = base + ".r"
    if not filename.startswith(prefix):
        return None
    position = len(prefix)
    end = position
    while end < len(filename) and filename[end] in "0123456789" and end - position < 19:
        end += 1
    if end == position or end >= len(filename) or filename[end] != ".":
        return None
    return int(filename[position:end])


def _folder_of(path: str) -> str:
    return os.path.dirname(path) or "."


def _file_on_disk(folder: str, ref: FileRef) -> bool:
    """Lezi soubor prilohy na disku a ma velikost z hlavicky?"""
    try:
        return os.path.getsize(os.path.join(folder, ref.path)) == ref.bytes and os.path.isfile(os.path.join(folder, ref.path))
    except OSError:
        return False


def _replace(source: str, target: str) -> None:
    """Atomicky nahradi `target` souborem `source`. Windows: kdyz ma cil prave otevreny ctenar,
    prejmenovani kratce selze - zkusi se to znovu."""
    for attempt in range(50):
        try:
            os.replace(source, target)
            return
        except PermissionError:
            if attempt == 49:
                raise
            time.sleep(0.01)


def _remove_quietly(path: str) -> None:
    try:
        os.remove(path)
    except OSError:
        pass   # Windows: soubor ma nekdo otevreny - uklidi se pri pristim zapisu


def _now_iso() -> str:
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())


class _FingerprintWriter:
    """Zapisovac prilohy: pise do docasneho souboru a prubezne pocita otisk a velikost."""

    def __init__(self, handle):
        self._handle = handle
        self.crc = 0
        self.size = 0

    def write(self, data) -> None:
        """Pripise bajty na konec prilohy."""
        self._handle.write(data)
        self.crc = zlib.crc32(data, self.crc)
        self.size += len(data)


# ---- zapis ---------------------------------------------------------------------------------------

@dataclass
class Attachment:
    """Priloha k zapsani."""
    name: str                 # logicke jmeno: pismena, cislice, '_' a '-'; v artefaktu jedinecne
    extension: str            # pripona souboru vcetne tecky, napr. ".msgpack", ".png"
    write: object             # funkce write(writer): zapise obsah volanim writer.write(bajty)
    # Nepovinny klic obsahu (napr. cislo verze dat v modulu). Kdyz je neprazdny a stejny jako
    # u predchozi revize, priloha se VUBEC nezapisuje a hlavicka odkaze na stary soubor.
    key: str = ""


def json_attachment(name: str, value, key: str = "") -> Attachment:
    """Priloha s binarnim JSON (MessagePack). `value` smi obsahovat pole numpy - zapisi se jako
    objekty {dtype, shape, data}."""
    return Attachment(name=name, extension=MSGPACK_EXTENSION, write=lambda writer: pack(value, writer.write), key=key)


def bytes_attachment(name: str, extension: str, data, key: str = "") -> Attachment:
    """Priloha z hotovych bajtu (napr. PNG)."""
    def write_bytes(writer) -> None:
        if len(data) > 0:
            writer.write(data)
    return Attachment(name=name, extension=extension, write=write_bytes, key=key)


def write(path: str, header: Header, attachments=()) -> Header:
    """Zapise novou revizi artefaktu (poradi viz uvod souboru). Z `header` se pouzije format,
    version, status, producer, inputs a data; revizi, cas, otisky a seznam priloh doplni funkce.
    Priloha, jejiz obsah se proti predchozi revizi nezmenil, se neprepisuje. Vraci hlavicku tak,
    jak byla zapsana (predany objekt se nemeni).

    Chyby: InvalidArgument (prazdny format, verze < 1, data nejsou slovnik nebo je nejde ulozit
    do JSON, spatne nebo opakovane jmeno prilohy, prilis velka hlavicka) - nez se cokoli zapise;
    Io (zapis selhal - plati dal predchozi revize); chyba ze zapisove funkce prilohy.
    """
    # -- kontrola vstupu (nez se cokoli zapise) --
    if not header.format:
        raise ArtifactError(INVALID_ARGUMENT, "artifact format is empty")
    if isinstance(header.version, bool) or not isinstance(header.version, int) or header.version < 1:
        raise ArtifactError(INVALID_ARGUMENT, "artifact format version must be 1 or more")
    if header.status not in (DRAFT, FINAL):
        raise ArtifactError(INVALID_ARGUMENT, "artifact status must be \"draft\" or \"final\"")
    if not isinstance(header.data, dict):
        raise ArtifactError(INVALID_ARGUMENT, "artifact data must be a JSON object")
    data = normalized_data(header.data)
    if len(canonical_json(data).encode("utf-8")) > HEADER_SIZE_LIMIT // 2:
        raise ArtifactError(INVALID_ARGUMENT, "artifact data is too large for the header, move it to an attachment")
    attachments = list(attachments)
    names = set()
    for attachment in attachments:
        if not isinstance(attachment.name, str) or not _SAFE_NAME.match(attachment.name):
            raise ArtifactError(INVALID_ARGUMENT, "invalid attachment name '%s' (use letters, digits, '_' and '-')" % attachment.name)
        if attachment.extension != "" and not _SAFE_EXTENSION.match(attachment.extension):
            raise ArtifactError(INVALID_ARGUMENT, "invalid attachment extension '%s'" % attachment.extension)
        if attachment.name in names:
            raise ArtifactError(INVALID_ARGUMENT, "attachment name '%s' is repeated" % attachment.name)
        names.add(attachment.name)
        if not callable(attachment.write):
            raise ArtifactError(INVALID_ARGUMENT, "attachment '%s' has no write function" % attachment.name)

    # -- predchozi revize: cislo a seznam priloh --
    folder = _folder_of(path)
    try:
        os.makedirs(folder, exist_ok=True)
    except OSError as error:
        raise ArtifactError(IO, "cannot create folder %s (%s)" % (folder, error)) from None
    base = _base_name(os.path.basename(path))
    try:
        previous = read_header(path)
    except ArtifactError:
        previous = None   # hlavicka chybi nebo je poskozena: artefakt se prepise platnou revizi

    # Nova revize je o jednu vyssi nez predchozi. Kdyz hlavicka chybi nebo je poskozena, cislo
    # se odvodi ze jmen priloh ve slozce, aby nova priloha neprepsala starou stejneho jmena.
    last_revision = previous.revision if previous else 0
    for entry in os.listdir(folder):
        revision = _revision_from_file_name(entry, base)
        if revision is not None and revision > last_revision:
            last_revision = revision

    written = Header(format=header.format, version=header.version, revision=last_revision + 1, status=header.status,
                     producer=type(header.producer)(**vars(header.producer)),
                     inputs=[type(ref)(**vars(ref)) for ref in header.inputs], data=data)

    # -- krok 1: prilohy --
    try:
        for attachment in attachments:
            old = previous.find_file(attachment.name) if previous else None

            # Stejny klic obsahu jako minule: priloha se vubec nezapisuje.
            if old is not None and attachment.key and old.key == attachment.key and _file_on_disk(folder, old):
                written.files.append(old)
                continue

            ref = FileRef(name=attachment.name, key=attachment.key,
                          path="%s.r%d.%s%s" % (base, written.revision, attachment.name, attachment.extension))
            target = os.path.join(folder, ref.path)
            temporary = target + ".tmp"
            try:
                with open(temporary, "wb") as handle:
                    writer = _FingerprintWriter(handle)
                    attachment.write(writer)
            except ArtifactError as error:
                _remove_quietly(temporary)
                raise ArtifactError(error.code, "attachment '%s': %s" % (attachment.name, error.message)) from None
            except BaseException:
                _remove_quietly(temporary)
                raise
            ref.bytes = writer.size
            ref.fingerprint = hash_hex(writer.crc)

            # Stejny obsah jako minule: novy soubor se zahodi a hlavicka odkaze na stary.
            if old is not None and old.fingerprint == ref.fingerprint and old.bytes == ref.bytes and _file_on_disk(folder, old):
                _remove_quietly(temporary)
                written.files.append(FileRef(name=old.name, path=old.path, bytes=old.bytes, fingerprint=old.fingerprint,
                                             key=attachment.key))
                continue
            _replace(temporary, target)
            written.files.append(ref)

        # -- krok 2: hlavicka (timto prejmenovanim zacne nova revize platit) --
        written.updated = _now_iso()
        if not written.producer.lib:
            written.producer.lib = LIB_VERSION
        written.fingerprint = content_fingerprint(written)
        text = header_text(written).encode("utf-8")
        if len(text) > HEADER_SIZE_LIMIT:
            raise ArtifactError(INVALID_ARGUMENT, "artifact header is too large (%d bytes)" % len(text))
        temporary = path + ".tmp"
        try:
            with open(temporary, "wb") as handle:
                handle.write(text)
            _replace(temporary, path)
        except BaseException:
            _remove_quietly(temporary)
            raise
    except OSError as error:
        raise ArtifactError(IO, "cannot write artifact %s (%s)" % (path, error)) from None

    # -- krok 3: uklid priloh, na ktere neodkazuje nova ani predchozi hlavicka --
    # Ridi se ODKAZEM, ne cislem revize: nezmenena priloha nese stare cislo a musi zustat.
    keep = {ref.path for ref in written.files}
    if previous is not None:
        keep.update(ref.path for ref in previous.files)
    try:
        entries = os.listdir(folder)
    except OSError:
        entries = []
    for entry in entries:
        if entry in keep or _revision_from_file_name(entry, base) is None:
            continue
        full = os.path.join(folder, entry)
        if os.path.isfile(full):
            _remove_quietly(full)
    return written


# ---- konzistentni cteni ----------------------------------------------------------------------

@dataclass
class OpenFile:
    """Otevrena priloha."""
    ref: FileRef
    handle: object   # binarni soubor otevreny pro cteni


@dataclass
class Snapshot:
    """Hlavicka a k ni patrici otevrene prilohy - vse z JEDNE revize. Po pouziti zavri
    (close() nebo `with`)."""
    header: Header
    files: list = field(default_factory=list)   # list[OpenFile]

    def find(self, name: str):
        """Priloha podle logickeho jmena; None = artefakt takovou nema."""
        for item in self.files:
            if item.ref.name == name:
                return item
        return None

    def close(self) -> None:
        """Zavre vsechny otevrene prilohy."""
        for item in self.files:
            item.handle.close()
        self.files = []

    def __enter__(self):
        return self

    def __exit__(self, *exc) -> None:
        self.close()


def open_artifact(path: str) -> Snapshot:
    """Precte hlavicku a otevre vsechny jeji prilohy.
    Chyby: NotFound (hlavicka neni, nebo priloha chybi a hlavicka se nezmenila), Format
    (poskozena hlavicka, priloha ma jinou velikost nez v hlavicce), Io, Busy (zapisovatel
    prepisuje artefakt rychleji, nez ho jde otevrit)."""
    folder = _folder_of(path)
    last_revision = 0
    for attempt in range(OPEN_ATTEMPTS):
        snapshot = Snapshot(header=read_header(path))
        missing = ""
        try:
            for ref in snapshot.header.files:
                try:
                    handle = open_for_reading(os.path.join(folder, ref.path))
                except FileNotFoundError:
                    missing = ref.path
                    break
                snapshot.files.append(OpenFile(ref=ref, handle=handle))
                size = os.fstat(handle.fileno()).st_size
                if size != ref.bytes:
                    raise ArtifactError(FORMAT, "attachment %s has %d bytes, the header says %d" % (ref.path, size, ref.bytes))
        except OSError as error:
            snapshot.close()
            raise ArtifactError(IO, "cannot open attachments of %s (%s)" % (path, error)) from None
        except ArtifactError:
            snapshot.close()
            raise
        if not missing:
            return snapshot
        snapshot.close()

        # Priloha chybi. Bud ji zapisovatel uklidil, protoze mezitim postoupil o dve revize
        # (pak je na disku novejsi hlavicka a zkusi se to znovu), nebo opravdu chybi.
        if attempt > 0 and snapshot.header.revision == last_revision:
            raise ArtifactError(NOT_FOUND, "attachment %s of %s is missing" % (missing, path))
        last_revision = snapshot.header.revision
    raise ArtifactError(BUSY, "artifact %s is being rewritten faster than it can be opened" % path)


def _find_or_raise(snapshot: Snapshot, name: str) -> OpenFile:
    found = snapshot.find(name)
    if found is None:
        raise ArtifactError(NOT_FOUND, "artifact has no attachment '%s'" % name)
    return found


def read_attachment_bytes(snapshot: Snapshot, name: str, max_bytes: int = READ_LIMIT) -> bytes:
    """Nacte prilohu jako bajty. Chyby: NotFound, InvalidArgument (vetsi nez max_bytes), Io."""
    found = _find_or_raise(snapshot, name)
    if found.ref.bytes > max_bytes:
        raise ArtifactError(INVALID_ARGUMENT, "attachment %s has %d bytes, the limit is %d" % (found.ref.path, found.ref.bytes, max_bytes))
    try:
        found.handle.seek(0)
        data = found.handle.read(found.ref.bytes)
    except OSError as error:
        raise ArtifactError(IO, "cannot read attachment %s (%s)" % (found.ref.path, error)) from None
    if len(data) != found.ref.bytes:
        raise ArtifactError(IO, "cannot read attachment %s" % found.ref.path)
    return data


def read_json_attachment(snapshot: Snapshot, name: str, arrays: bool = False, max_bytes: int = READ_LIMIT):
    """Nacte prilohu s binarnim JSON (MessagePack). S `arrays=True` se objekty {dtype, shape,
    data} vrati rovnou jako pole numpy (jen pro cteni, bez kopie dat).
    Chyby: NotFound (takova priloha neni), Unsupported (pripona neni .msgpack), InvalidArgument
    (vetsi nez max_bytes), Io, Format (poskozena data)."""
    found = _find_or_raise(snapshot, name)
    if not found.ref.path.lower().endswith(MSGPACK_EXTENSION):
        raise ArtifactError(UNSUPPORTED, "attachment %s is not MessagePack (the Python module reads .msgpack only)" % found.ref.path)
    data = read_attachment_bytes(snapshot, name, max_bytes)
    try:
        value = unpackb(data)
    except ArtifactError as error:
        raise ArtifactError(FORMAT, "%s in attachment %s" % (error.message, found.ref.path)) from None
    return decode_arrays(value) if arrays else value


# ---- uplna kontrola ---------------------------------------------------------------------------

def validate(path: str, format: str = "", version_min: int = 1, version_max: int = 1) -> Header:
    """Uplna kontrola: otevre prilohy, prepocita jejich otisky i otisk hlavicky. S neprazdnym
    `format` overi i format a rozsah verzi. Prilohy se ctou po castech. Vraci hlavicku.
    Chyby: jako open_artifact() a check_type(); Format s popisem, ktery otisk nesedi."""
    with open_artifact(path) as snapshot:
        header = snapshot.header
        if format:
            check_type(header, format, version_min, version_max)
        for item in snapshot.files:
            try:
                item.handle.seek(0)
                crc = 0
                while True:
                    chunk = item.handle.read(CHUNK_BYTES)
                    if not chunk:
                        break
                    crc = zlib.crc32(chunk, crc)
            except OSError:
                raise ArtifactError(IO, "cannot read attachment %s" % item.ref.path) from None
            if hash_hex(crc) != item.ref.fingerprint:
                raise ArtifactError(FORMAT, "attachment %s is damaged: fingerprint %s, the header says %s"
                                    % (item.ref.path, hash_hex(crc), item.ref.fingerprint))
        try:
            fingerprint = content_fingerprint(header)
        except ArtifactError as error:
            raise ArtifactError(FORMAT, "artifact header data cannot be fingerprinted (%s)" % error.message) from None
        if fingerprint != header.fingerprint:
            raise ArtifactError(FORMAT, "artifact header was changed after writing: fingerprint %s, the header says %s"
                                % (fingerprint, header.fingerprint))
        return header
