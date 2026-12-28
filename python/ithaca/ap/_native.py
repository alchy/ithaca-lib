"""Nacteni sdilene knihovny ap pres cffi.

@component ap-python
@purpose Najde hlavicku ap_c.h a sdilenou knihovnu ap, nacte ji pres cffi (rezim ABI) a prevadi buffery, JSON a kody chyb.
@depends -

Rezim ABI (ffi.dlopen): deklarace se ctou primo z ap_c.h (cast mezi znackami AP-CDEF),
zadny prekladac pri instalaci a jeden balicek pro vsechny verze Pythonu na dane platforme.

Kde se hleda sdilena knihovna (prvni nalezena):
  0. cesta dana ithaca.ap.use_library() pred prvnim nactenim (aplikace s vlastni knihovnou),
  1. promenna prostredi AP_LIBRARY (cela cesta k souboru),
  2. slozka balicku (python/ithaca/ap/) - tam ji da budouci wheel,
  3. slozky build*/ap v koreni repozitare ithaca-lib (vystup ithaca-lib-run).
Hlavicka: promenna AP_HEADER, slozka balicku, jinak include/ithaca/ap/ap_c.h v repozitari.
"""
from __future__ import annotations

import json
import os
import re
import sys
from pathlib import Path

from .errors import ERROR_CLASSES, ApError, LibraryNotFoundError

try:
    import cffi
except ImportError as error:  # pragma: no cover - zalezi na prostredi
    raise LibraryNotFoundError(
        "ap: chybi balicek cffi. Instalace: python3 -m pip install -r python/ithaca/ap/requirements.txt") from error

PACKAGE_DIR = Path(__file__).resolve().parent
REPO_ROOT = PACKAGE_DIR.parent.parent.parent
CDEF_BEGIN = "/* AP-CDEF-BEGIN */"
CDEF_END = "/* AP-CDEF-END */"

# Klice JSON, jejichz hodnota jsou bajty (v JSON hex malymi pismeny).
BYTES_KEYS = frozenset({
    "signed_device_list", "device_list", "list_hash", "held_list_hash", "previous_list_hash", "registration_id",
    "pairing_id", "session_id", "session_token", "user_public_key", "signing_key", "key_agreement_key",
    "key_agreement_signature", "wrapped_user_key", "device_id", "new_device_id", "target_device_id", "from_device_id",
    "replaces_device_id", "resolved_by_device_id", "finished_device_add", "removed_device_ids", "pairing_code",
    "device_signing_key", "service_key", "service_private_key", "cbor", "random", "peer_device_id", "pending_id",
    "test_root", "safety_code", "fingerprint", "handle", "box", "request_ref",
    # verze 2 ridicich zprav
    "commit", "nonce_a", "nonce_b", "tag", "item_id", "item_ids", "claimed_by_device_id",
    # verze 4 (pridani zarizeni vazane na ucet)
    "sealed",
})


def library_file_name() -> str:
    if sys.platform == "win32":
        return "ap.dll"
    if sys.platform == "darwin":
        return "libap.dylib"
    return "libap.so"


def header_path() -> Path:
    """Cesta k ap_c.h. Vyjimka LibraryNotFoundError, kdyz neni."""
    candidates = []
    if os.environ.get("AP_HEADER"):
        candidates.append(Path(os.environ["AP_HEADER"]))
    candidates += [PACKAGE_DIR / "ap_c.h", REPO_ROOT / "include" / "ithaca" / "ap" / "ap_c.h"]
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    raise LibraryNotFoundError("ap: hlavicka ap_c.h nenalezena (hledano: %s); nastav AP_HEADER"
                               % ", ".join(str(c) for c in candidates))


def library_path() -> Path:
    """Cesta ke sdilene knihovne. Vyjimka LibraryNotFoundError, kdyz neni."""
    name = library_file_name()
    chosen = getattr(sys.modules.get(__package__), "_chosen_library", None)
    if chosen is not None:
        if not chosen.is_file():
            raise LibraryNotFoundError("ap: knihovna dana use_library() neexistuje: %s" % chosen)
        return chosen
    candidates = []
    if os.environ.get("AP_LIBRARY"):
        candidates.append(Path(os.environ["AP_LIBRARY"]))
    candidates.append(PACKAGE_DIR / name)
    if REPO_ROOT.is_dir():
        candidates += sorted(REPO_ROOT.glob("build*/ap/" + name))
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    raise LibraryNotFoundError(
        "ap: sdilena knihovna %s nenalezena (hledano: %s). Preloz ji (ithaca-lib-run build, volba "
        "ITHACA_LIB_WITH_AP=ON) nebo nastav AP_LIBRARY na cestu k souboru."
        % (name, ", ".join(str(c) for c in candidates) or "-"))


def declarations(header_text: str) -> str:
    """Deklarace pro cffi: cast hlavicky mezi znackami bez makra AP_API."""
    start, end = header_text.find(CDEF_BEGIN), header_text.find(CDEF_END)
    if start < 0 or end < 0:
        raise LibraryNotFoundError("ap: v hlavicce ap_c.h chybi znacky AP-CDEF")
    region = re.sub(r"\bAP_API\b", "", header_text[start + len(CDEF_BEGIN):end])
    # Straz typu ap_buffer (#ifndef / #endif, viz ap_c.h) cffi neumi; definice zustava.
    return re.sub(r"(?m)^[ \t]*#[ \t]*(?:ifndef|endif)\b.*$", "", region)


def function_names(header_text: str) -> list:
    """Jmena funkci C API v poradi hlavicky."""
    return re.findall(r"\bAP_API\b[^;(]*?\b(ap_\w+)\s*\(", header_text)


_companions = []   # predem nactene knihovny, ktere musi zit stejne dlouho jako `lib`


def _load():
    header = header_path()
    text = header.read_text(encoding="utf-8")
    ffi = cffi.FFI()
    ffi.cdef(declarations(text))
    path = library_path()
    try:
        lib = ffi.dlopen(str(path))
    except OSError as error:
        raise LibraryNotFoundError("ap: knihovnu %s nejde nacist: %s" % (path, error)) from error
    built, expected = lib.ap_api_version(), lib.AP_API_VERSION
    # Stejne hlavni cislo a knihovna aspon tak nova jako hlavicka (hlavicka smi deklarovat jen to, co knihovna ma).
    if built // 10000 != expected // 10000 or built < expected:
        raise LibraryNotFoundError("ap: knihovna %s ma verzi rozhrani %d, hlavicka %s verzi %d"
                                   % (path, built, header, expected))
    return ffi, lib, path, header


ffi, lib, LIBRARY_PATH, HEADER_PATH = _load()


# --- chyby, buffery, JSON ---------------------------------------------------------------------------

def last_error() -> str:
    buffer = ffi.new("ap_buffer*")
    if lib.ap_last_error(buffer) != 0:
        return ""
    return take(buffer).decode("utf-8", "replace")


def last_error_info() -> "Record":
    """Strukturovana diagnostika posledni chyby tohoto vlakna: code, error_name, category, detail."""
    return call_json(lib.ap_last_error_json)


def check(code: int) -> None:
    """Kod chyby C API -> vyjimka."""
    if code != 0:
        name = ffi.string(lib.ap_error_name(code)).decode("ascii")
        raise ERROR_CLASSES.get(code, ApError)(code, name, last_error())


def take(buffer) -> bytes:
    """Zkopiruje obsah bufferu knihovny a uvolni ho."""
    try:
        return bytes(ffi.buffer(buffer.data, buffer.size)) if buffer.size else b""
    finally:
        lib.ap_buffer_free(buffer)


def call_bytes(function, *arguments) -> bytes:
    """Zavola funkci, ktera jako posledni parametr plni ap_buffer."""
    buffer = ffi.new("ap_buffer*")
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
