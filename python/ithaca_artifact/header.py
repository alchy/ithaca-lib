"""Hlavicka artefaktu.

@component artifact-python
@purpose Hlavicka artefaktu: datove typy, rozbor a zapis textu, otisk obsahu, kontrola formatu, aktualnost vuci vstupum.
@depends -

Odpovida ithaca/artifact/artifact.h v C++ (Header, InputRef, FileRef, Producer, parseHeader,
headerToJson, contentFingerprint, checkType, readHeader, freshness, makeInputRef). Format na
disku popisuje docs/protocols/artifact-header.md.
"""
from __future__ import annotations

import json
import math
import time
import zlib
from dataclasses import dataclass, field

from .canonical import INT_MAX, INT_MIN, canonical_json, hash_hex, normalize_json
from .errors import FORMAT, IO, NOT_FOUND, ArtifactError

# Verze tvaru samotne hlavicky (pole "artifact"). Jinou verzi cteni odmitne chybou Format.
HEADER_SCHEMA_VERSION = 1
# Nejvetsi velikost souboru hlavicky.
HEADER_SIZE_LIMIT = 1024 * 1024
# Verze ithaca-lib, se kterou tento modul vznikl (pole producer.lib). Musi odpovidat
# include/ithaca/core/version.h - hlida to test.
LIB_VERSION = "0.1.0"

# Stav vystupu.
DRAFT = "draft"   # rozpracovano (bude se menit)
FINAL = "final"   # hotovo

# Aktualnost vystupu vuci vstupum (freshness).
MISSING = "missing"   # vystup neexistuje
FRESH = "fresh"       # vznikl presne z dnesnich vstupu
STALE = "stale"       # nektery vstup se zmenil, zmizel nebo pribyl
INVALID = "invalid"   # na miste vstupu lezi soubor jineho formatu

# Poradi hlavnich poli v souboru hlavicky.
_FIELD_ORDER = ("artifact", "format", "version", "revision", "status", "updated", "fingerprint",
                "producer", "inputs", "files", "data")


@dataclass
class Producer:
    """Kdo soubor vytvoril."""
    module: str = ""
    module_version: str = ""
    app: str = ""
    lib: str = ""            # verze ithaca-lib; prazdne doplni write()


@dataclass
class InputRef:
    """Z ceho vystup vznikl: revize a otisk vstupniho artefaktu v okamziku vypoctu."""
    role: str = ""
    format: str = ""
    version: int = 0
    path: str = ""
    revision: int = 0
    fingerprint: str = ""


@dataclass
class FileRef:
    """Priloha, jak je zapsana v hlavicce."""
    name: str = ""           # logicke jmeno v ramci artefaktu
    path: str = ""           # jmeno souboru ve slozce hlavicky (bez slozek)
    bytes: int = 0
    fingerprint: str = ""    # CRC-32 obsahu, 8 hexadecimalnich znaku
    key: str = ""            # nepovinny klic obsahu od zapisovatele


@dataclass
class Header:
    """Hlavicka artefaktu. Modul vyplnuje format, version, status, producer, inputs a data;
    revizi, cas, otisky a seznam priloh doplni write()."""
    format: str = ""
    version: int = 0
    revision: int = 0
    status: str = DRAFT
    updated: str = ""
    fingerprint: str = ""
    producer: Producer = field(default_factory=Producer)
    inputs: list = field(default_factory=list)   # list[InputRef]
    files: list = field(default_factory=list)    # list[FileRef]
    data: dict = field(default_factory=dict)

    def find_file(self, name: str):
        """Priloha podle logickeho jmena; None = artefakt takovou nema."""
        for item in self.files:
            if item.name == name:
                return item
        return None


# ---- rozbor ------------------------------------------------------------------------------------

def _format_error(what: str) -> ArtifactError:
    return ArtifactError(FORMAT, "artifact header: " + what)


def _reject_constant(name: str):
    raise ValueError("JSON text must not contain %s" % name)


def _parse_float(text: str) -> float:
    # Cislo mimo rozsah (1e999) C++ odmitne; tady by z nej bylo nekonecno.
    number = float(text)
    if not math.isfinite(number):
        raise ValueError("number out of range")
    return number


def _parse_int(text: str):
    # Cele cislo mimo 64 bitu drzi C++ jako desetinne; tady stejne, aby otisk vysel shodne.
    number = int(text)
    return number if INT_MIN <= number <= INT_MAX else _parse_float(text)


def _read_string(obj: dict, key: str) -> str:
    value = obj.get(key, "")
    if not isinstance(value, str):
        raise _format_error("field '%s' must be a string" % key)
    return value


def _read_unsigned(obj: dict, key: str) -> int:
    value = obj.get(key, 0)
    if isinstance(value, bool) or not isinstance(value, int) or value < 0:
        raise _format_error("field '%s' must be a non-negative integer" % key)
    return value


def _read_int(obj: dict, key: str) -> int:
    value = _read_unsigned(obj, key)
    if value > 1000000000:
        raise _format_error("field '%s' is out of range" % key)
    return value


def _read_object_array(obj: dict, key: str) -> list:
    value = obj.get(key, [])
    if not isinstance(value, list):
        raise _format_error("field '%s' must be an array" % key)
    for item in value:
        if not isinstance(item, dict):
            raise _format_error("items of '%s' must be objects" % key)
    return value


def _is_plain_file_name(path: str) -> bool:
    return path not in ("", ".", "..") and "/" not in path and "\\" not in path


def parse_header(text) -> Header:
    """Rozebere text hlavicky (str nebo bajty UTF-8).
    Chyba Format: neni to JSON, chybi povinne pole, spatny typ pole, neznama verze tvaru hlavicky."""
    try:
        if isinstance(text, (bytes, bytearray)):
            text = bytes(text).decode("utf-8")
        if text.startswith("﻿"):
            text = text[1:]
        root = json.loads(text, parse_constant=_reject_constant, parse_int=_parse_int, parse_float=_parse_float)
    except (ValueError, RecursionError):
        raise _format_error("the file is not valid JSON") from None
    if not isinstance(root, dict):
        raise _format_error("the file is not a JSON object")

    # Verze tvaru hlavicky: bez ni (nebo s jinou) nevime, jak zbytek cist.
    if "artifact" not in root:
        raise _format_error("missing field 'artifact' (this is not an artifact header)")
    schema = _read_int(root, "artifact")
    if schema != HEADER_SCHEMA_VERSION:
        raise _format_error("header schema version %d is not supported (this library reads version %d)"
                            % (schema, HEADER_SCHEMA_VERSION))

    for required in ("format", "version", "revision", "status", "fingerprint"):
        if required not in root:
            raise _format_error("missing field '%s'" % required)
    header = Header()
    header.format = _read_string(root, "format")
    if not header.format:
        raise _format_error("field 'format' is empty")
    header.version = _read_int(root, "version")
    if header.version < 1:
        raise _format_error("field 'version' must be 1 or more")
    header.revision = _read_unsigned(root, "revision")
    if header.revision < 1:
        raise _format_error("field 'revision' must be 1 or more")
    header.status = _read_string(root, "status")
    if header.status not in (DRAFT, FINAL):
        raise _format_error("field 'status' must be \"draft\" or \"final\", found \"%s\"" % header.status)
    header.updated = _read_string(root, "updated")
    header.fingerprint = _read_string(root, "fingerprint")

    if "producer" in root:
        producer = root["producer"]
        if not isinstance(producer, dict):
            raise _format_error("field 'producer' must be an object")
        header.producer = Producer(module=_read_string(producer, "module"),
                                   module_version=_read_string(producer, "module_version"),
                                   app=_read_string(producer, "app"), lib=_read_string(producer, "lib"))

    for item in _read_object_array(root, "inputs"):
        header.inputs.append(InputRef(role=_read_string(item, "role"), format=_read_string(item, "format"),
                                      version=_read_int(item, "version"), path=_read_string(item, "path"),
                                      revision=_read_unsigned(item, "revision"),
                                      fingerprint=_read_string(item, "fingerprint")))

    for item in _read_object_array(root, "files"):
        ref = FileRef(name=_read_string(item, "name"), path=_read_string(item, "path"),
                      bytes=_read_unsigned(item, "bytes"), fingerprint=_read_string(item, "fingerprint"),
                      key=_read_string(item, "key"))
        if not ref.name:
            raise _format_error("an item of 'files' has no name")
        # Cesta prilohy je neduveryhodny vstup: jen jmeno souboru vedle hlavicky.
        if not _is_plain_file_name(ref.path):
            raise _format_error("attachment '%s' has an invalid path (must be a file name next to the header)" % ref.name)
        if header.find_file(ref.name) is not None:
            raise _format_error("attachment name '%s' is repeated" % ref.name)
        header.files.append(ref)

    if "data" in root:
        if not isinstance(root["data"], dict):
            raise _format_error("field 'data' must be an object")
        header.data = root["data"]
    return header


# ---- zapis textu a otisk ---------------------------------------------------------------------

def header_to_json(header: Header) -> dict:
    """Prevede hlavicku na slovnik se stejnymi poli jako soubor."""
    files = []
    for ref in header.files:
        item = {"name": ref.name, "path": ref.path, "bytes": ref.bytes, "fingerprint": ref.fingerprint}
        if ref.key:
            item["key"] = ref.key
        files.append(item)
    return {
        "artifact": HEADER_SCHEMA_VERSION,
        "format": header.format,
        "version": header.version,
        "revision": header.revision,
        "status": header.status,
        "updated": header.updated,
        "fingerprint": header.fingerprint,
        "producer": {"module": header.producer.module, "module_version": header.producer.module_version,
                     "app": header.producer.app, "lib": header.producer.lib},
        "inputs": [{"role": ref.role, "format": ref.format, "version": ref.version, "path": ref.path,
                    "revision": ref.revision, "fingerprint": ref.fingerprint} for ref in header.inputs],
        "files": files,
        "data": header.data if isinstance(header.data, dict) else {},
    }


def header_text(header: Header) -> str:
    """Text hlavicky pro soubor: hlavni pole v pevnem poradi, uvnitr kanonicky JSON s odsazenim
    2 mezery. Bajtove stejny text jako zapisuje C++."""
    values = header_to_json(header)
    lines = []
    for key in _FIELD_ORDER:
        # Vnorene radky hodnoty se odsadi o uroven hlavniho objektu.
        value = canonical_json(values[key], 2).replace("\n", "\n  ")
        lines.append('  "%s": %s' % (key, value))
    return "{\n" + ",\n".join(lines) + "\n}\n"


def content_fingerprint(header: Header) -> str:
    """Otisk obsahu "r<revize>-<8 hex>": CRC-32 z radku jmeno / otisk / velikost kazde prilohy
    (v poradi header.files) a z kanonickeho JSON pole data."""
    crc = 0
    for ref in header.files:
        line = "%s\n%s\n%d\n" % (ref.name, ref.fingerprint, ref.bytes)
        crc = zlib.crc32(line.encode("utf-8"), crc)
    data = header.data if isinstance(header.data, dict) else {}
    crc = zlib.crc32(canonical_json(data).encode("utf-8"), crc)
    return "r%d-%s" % (header.revision, hash_hex(crc))


# ---- cteni a kontrola ------------------------------------------------------------------------

def open_for_reading(path: str):
    """Otevre soubor ke cteni (binarne). Windows: ve chvili, kdy zapisovatel soubor nahrazuje
    (prejmenovani docasneho souboru na cil), otevreni kratce selze chybou PermissionError -
    zkusi se to znovu, nejdele pul sekundy. Jinde k tomu nedochazi a otevre se napoprve."""
    for attempt in range(50):
        try:
            return open(path, "rb")
        except PermissionError:
            if attempt == 49:
                raise
            time.sleep(0.01)


def read_header(path: str) -> Header:
    """Precte JEN hlavicku (prilohy neotvira).
    Chyby: NotFound (soubor neni), Io, Format (poskozena nebo prilis velka hlavicka)."""
    try:
        with open_for_reading(path) as handle:
            raw = handle.read(HEADER_SIZE_LIMIT + 1)
    except (FileNotFoundError, NotADirectoryError, IsADirectoryError):
        raise ArtifactError(NOT_FOUND, "cannot open %s" % path) from None
    except OSError as error:
        raise ArtifactError(IO, "cannot read %s (%s)" % (path, error)) from None
    if len(raw) > HEADER_SIZE_LIMIT:
        raise ArtifactError(FORMAT, "artifact header is too large (over %d bytes): %s" % (HEADER_SIZE_LIMIT, path))
    try:
        return parse_header(raw)
    except ArtifactError as error:
        raise ArtifactError(FORMAT, "%s (%s)" % (error.message, path)) from None


def check_type(header: Header, format: str, version_min: int = 1, version_max: int = 1) -> None:
    """Overi format a rozsah verzi, ktere program umi cist. Chyba Format s textem, co se cekalo."""
    if header.format != format:
        raise ArtifactError(FORMAT, "artifact has format '%s', expected '%s'" % (header.format, format))
    if header.version < version_min or header.version > version_max:
        raise ArtifactError(FORMAT, "artifact '%s' has format version %d, this program reads versions %d to %d"
                            % (header.format, header.version, version_min, version_max))


def make_input_ref(role: str, path: str, input_header: Header) -> InputRef:
    """Sestavi odkaz na vstup z jeho hlavicky (to, co si modul zapise do Header.inputs)."""
    return InputRef(role=role, format=input_header.format, version=input_header.version, path=path,
                    revision=input_header.revision, fingerprint=input_header.fingerprint)


def freshness(output, current_inputs: dict) -> str:
    """Porovna otisky ulozene ve vystupu s hlavickami dnesnich vstupu. Jen porovnani retezcu.

    output: Header vystupu nebo None (vystup neexistuje).
    current_inputs: slovnik role -> Header dnesniho vstupu (None = vstup neexistuje).
    Vraci MISSING, FRESH, STALE nebo INVALID.
    """
    if output is None:
        return MISSING
    stale = False
    # Kazdy vstup, ze ktereho vystup vznikl, musi dnes existovat se stejnym otiskem.
    for used in output.inputs:
        current = current_inputs.get(used.role)
        if current is None:
            stale = True   # vstup zmizel
            continue
        if current.format != used.format:
            return INVALID
        if current.fingerprint != used.fingerprint or current.version != used.version:
            stale = True
    # Dnesni vstup, o kterem vystup nevi (pribyl po vypoctu).
    known = {used.role for used in output.inputs}
    for role, current in current_inputs.items():
        if current is not None and role not in known:
            stale = True
    return STALE if stale else FRESH


def normalized_data(data) -> dict:
    """Pole data prevedene na ciste typy JSON (viz canonical.normalize_json)."""
    return normalize_json(data, "data")
