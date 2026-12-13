"""Nacteni sdilene knihovny apssh pres cffi.

@component apssh-python
@purpose Najde hlavicku apssh_c.h a sdilenou knihovnu apssh, nacte ji pres cffi (rezim ABI) a prevadi buffery, JSON a kody chyb.
@depends -

Rezim ABI (ffi.dlopen): deklarace se ctou primo z apssh_c.h (cast mezi znackami APSSH-CDEF),
zadny prekladac pri instalaci a jeden balicek pro vsechny verze Pythonu na dane platforme.

Kde se hleda sdilena knihovna (prvni nalezena):
  1. promenna prostredi APSSH_LIBRARY (cela cesta k souboru),
  2. slozka balicku (python/apssh/) - tam ji da budouci wheel,
  3. slozky build*/apssh v koreni repozitare ithaca-lib (vystup ithaca-lib-run).
Hlavicka: promenna APSSH_HEADER, slozka balicku, jinak include/ithaca/apssh/apssh_c.h v repozitari.
"""
from __future__ import annotations

import json
import os
import re
import sys
from pathlib import Path

from .errors import ERROR_CLASSES, ApsshError, LibraryNotFoundError

try:
    import cffi
except ImportError as error:  # pragma: no cover - zalezi na prostredi
    raise LibraryNotFoundError(
        "apssh: chybi balicek cffi. Instalace: python3 -m pip install -r python/apssh/requirements.txt") from error

PACKAGE_DIR = Path(__file__).resolve().parent
REPO_ROOT = PACKAGE_DIR.parent.parent
CDEF_BEGIN = "/* APSSH-CDEF-BEGIN */"
CDEF_END = "/* APSSH-CDEF-END */"

# Klice JSON, jejichz hodnota jsou bajty (v JSON hex malymi pismeny).
BYTES_KEYS = frozenset({
    "signed_device_list", "device_list", "list_hash", "held_list_hash", "previous_list_hash", "registration_id",
    "pairing_id", "session_id", "session_token", "user_public_key", "signing_key", "key_agreement_key",
    "key_agreement_signature", "wrapped_user_key", "device_id", "new_device_id", "target_device_id", "from_device_id",
    "replaces_device_id", "resolved_by_device_id", "finished_device_add", "removed_device_ids", "pairing_code",
    "device_signing_key", "service_key", "service_private_key", "cbor", "random", "peer_device_id", "pending_id",
    "test_root", "safety_code", "fingerprint",
})


def library_file_name() -> str:
    if sys.platform == "win32":
        return "apssh.dll"
    if sys.platform == "darwin":
        return "libapssh.dylib"
    return "libapssh.so"


def header_path() -> Path:
    """Cesta k apssh_c.h. Vyjimka LibraryNotFoundError, kdyz neni."""
    candidates = []
    if os.environ.get("APSSH_HEADER"):
        candidates.append(Path(os.environ["APSSH_HEADER"]))
    candidates += [PACKAGE_DIR / "apssh_c.h", REPO_ROOT / "include" / "ithaca" / "apssh" / "apssh_c.h"]
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    raise LibraryNotFoundError("apssh: hlavicka apssh_c.h nenalezena (hledano: %s); nastav APSSH_HEADER"
                               % ", ".join(str(c) for c in candidates))


def library_path() -> Path:
    """Cesta ke sdilene knihovne. Vyjimka LibraryNotFoundError, kdyz neni."""
    name = library_file_name()
    candidates = []
    if os.environ.get("APSSH_LIBRARY"):
        candidates.append(Path(os.environ["APSSH_LIBRARY"]))
    candidates.append(PACKAGE_DIR / name)
    if REPO_ROOT.is_dir():
        candidates += sorted(REPO_ROOT.glob("build*/apssh/" + name))
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    raise LibraryNotFoundError(
        "apssh: sdilena knihovna %s nenalezena (hledano: %s). Preloz ji (ithaca-lib-run build, volba "
        "ITHACA_LIB_WITH_APSSH=ON) nebo nastav APSSH_LIBRARY na cestu k souboru."
        % (name, ", ".join(str(c) for c in candidates) or "-"))


def declarations(header_text: str) -> str:
    """Deklarace pro cffi: cast hlavicky mezi znackami bez makra APSSH_API."""
    start, end = header_text.find(CDEF_BEGIN), header_text.find(CDEF_END)
    if start < 0 or end < 0:
        raise LibraryNotFoundError("apssh: v hlavicce apssh_c.h chybi znacky APSSH-CDEF")
    return re.sub(r"\bAPSSH_API\b", "", header_text[start + len(CDEF_BEGIN):end])


def function_names(header_text: str) -> list:
    """Jmena funkci C API v poradi hlavicky."""
    return re.findall(r"\bAPSSH_API\b[^;(]*?\b(apssh_\w+)\s*\(", header_text)


_companions = []   # predem nactene knihovny, ktere musi zit stejne dlouho jako `lib`


def _load():
    header = header_path()
    text = header.read_text(encoding="utf-8")
    ffi = cffi.FFI()
    ffi.cdef(declarations(text))
    path = library_path()
    try:
        if sys.platform == "win32":
            # Knihovna s SSH potrebuje vedle sebe apssh-libssh.dll; Windows ji ve slozce knihovny sam
            # nehleda, proto se nacte predem (pak ji najde podle jmena).
            companion = path.with_name("apssh-libssh.dll")
            if companion.is_file():
                _companions.append(ffi.dlopen(str(companion)))
        lib = ffi.dlopen(str(path))
    except OSError as error:
        raise LibraryNotFoundError("apssh: knihovnu %s nejde nacist: %s" % (path, error)) from error
    built, expected = lib.apssh_api_version(), lib.APSSH_API_VERSION
    if built // 10000 != expected // 10000:
        raise LibraryNotFoundError("apssh: knihovna %s ma verzi rozhrani %d, hlavicka %s verzi %d"
                                   % (path, built, header, expected))
    return ffi, lib, path, header


ffi, lib, LIBRARY_PATH, HEADER_PATH = _load()


# --- chyby, buffery, JSON ---------------------------------------------------------------------------

def last_error() -> str:
    buffer = ffi.new("apssh_buffer*")
    if lib.apssh_last_error(buffer) != 0:
        return ""
    return take(buffer).decode("utf-8", "replace")


def check(code: int) -> None:
    """Kod chyby C API -> vyjimka."""
    if code != 0:
        name = ffi.string(lib.apssh_error_name(code)).decode("ascii")
        raise ERROR_CLASSES.get(code, ApsshError)(code, name, last_error())


def take(buffer) -> bytes:
    """Zkopiruje obsah bufferu knihovny a uvolni ho."""
    try:
        return bytes(ffi.buffer(buffer.data, buffer.size)) if buffer.size else b""
    finally:
        lib.apssh_buffer_free(buffer)


def call_bytes(function, *arguments) -> bytes:
    """Zavola funkci, ktera jako posledni parametr plni apssh_buffer."""
    buffer = ffi.new("apssh_buffer*")
    check(function(*arguments, buffer))
    return take(buffer)


def call_text(function, *arguments) -> str:
    return call_bytes(function, *arguments).decode("utf-8")


def call_json(function, *arguments):
    return decode(json.loads(call_bytes(function, *arguments).decode("utf-8")))


def text(value: str) -> bytes:
    """Text pro parametr const char*."""
    if not isinstance(value, str):
        raise TypeError("expected str, got %s" % type(value).__name__)
    return value.encode("utf-8")


def data(value) -> tuple:
    """Bajty pro dvojici parametru (ukazatel, delka)."""
    value = bytes(value)
    return value, len(value)


class Record(dict):
    """Slovnik s pristupem k polim i jako k atributum (record.pairing_id)."""

    __slots__ = ()

    def __getattr__(self, name):
        try:
            return self[name]
        except KeyError:
            raise AttributeError(name) from None


def decode(value, key=None):
    """JSON z knihovny -> hodnoty Pythonu: objekty jako Record, hex pod znamymi klici jako bytes."""
    if isinstance(value, dict):
        return Record((name, decode(item, name)) for name, item in value.items())
    if isinstance(value, list):
        return [decode(item, key) for item in value]
    if isinstance(value, str) and key in BYTES_KEYS:
        return bytes.fromhex(value)
    return value


def encode(value):
    """Hodnoty Pythonu -> JSON pro knihovnu: bytes jako hex, None se vynecha."""
    if isinstance(value, (bytes, bytearray, memoryview)):
        return bytes(value).hex()
    if isinstance(value, dict):
        return {name: encode(item) for name, item in value.items() if item is not None}
    if isinstance(value, (list, tuple)):
        return [encode(item) for item in value]
    return value


def json_argument(value) -> tuple:
    """Objekt pro dvojici parametru (JSON, delka)."""
    return data(json.dumps(encode(value), ensure_ascii=False).encode("utf-8"))
