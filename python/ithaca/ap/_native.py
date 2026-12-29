"""Nacteni sdilene knihovny `ap` pres cffi (rezim ABI).

@component ap-python
@purpose Najde hlavicku ap_c.h a sdilenou knihovnu ap, nacte ji pres cffi (rezim ABI) a prevadi buffery, JSON a kody chyb.
@depends python-core

Rezim ABI (`ffi.dlopen`): deklarace se ctou primo z `ap_c.h` (cast mezi znackami `AP-CDEF-BEGIN`
a `AP-CDEF-END`), takze balicek nevyzaduje prekladac pri instalaci.

Poradi vyhledavani sdilene knihovny:
  0. cesta nastavena pres `ithaca.ap.use_library()` pred prvnim nactenim,
  1. promenna prostredi `AP_LIBRARY` (cela cesta k souboru),
  2. slozka balicku (`python/ithaca/ap/`),
  3. slozky `build*/ap` v koreni repozitare `ithaca-lib`.
Hlavicka: promenna `AP_HEADER`, slozka balicku, jinak `include/ithaca/ap/ap_c.h` v repozitari.
"""
from __future__ import annotations

import json
import re
import sys
from collections.abc import Callable
from pathlib import Path
from typing import Any

from .._cffi_loader import (
    extract_cdef_between_markers,
    find_header,
    find_shared_library,
    platform_library_name,
    take_c_buffer_bytes,
)
from .errors import ERROR_CLASSES, ApError, LibraryNotFoundError

try:
    import cffi
except ImportError as error:  # pragma: no cover - zalezi na prostredi
    raise LibraryNotFoundError(
        "ap: chybi balicek cffi. Instalace: python3 -m pip install -r python/ithaca/ap/requirements.txt"
    ) from error

__all__ = [
    "PACKAGE_DIR",
    "REPO_ROOT",
    "CDEF_BEGIN",
    "CDEF_END",
    "BYTES_KEYS",
    "LIBRARY_PATH",
    "HEADER_PATH",
    "ffi",
    "lib",
    "Record",
    "library_file_name",
    "header_path",
    "library_path",
    "declarations",
    "function_names",
    "last_error",
    "last_error_info",
    "check",
    "take",
    "call_bytes",
    "call_text",
    "call_json",
    "text",
    "data",
    "decode",
    "encode",
    "json_argument",
]

PACKAGE_DIR = Path(__file__).resolve().parent
REPO_ROOT = PACKAGE_DIR.parent.parent.parent
CDEF_BEGIN = "/* AP-CDEF-BEGIN */"
CDEF_END = "/* AP-CDEF-END */"

# Klice JSON, jejichz hodnota jsou bajty (v JSON hex malymi pismeny).
BYTES_KEYS: frozenset[str] = frozenset({
    "signed_device_list", "device_list", "list_hash", "held_list_hash", "previous_list_hash", "registration_id",
    "pairing_id", "session_id", "session_token", "user_public_key", "signing_key", "key_agreement_key",
    "key_agreement_signature", "wrapped_user_key", "device_id", "new_device_id", "target_device_id", "from_device_id",
    "replaces_device_id", "resolved_by_device_id", "finished_device_add", "removed_device_ids", "pairing_code",
    "device_signing_key", "service_key", "service_private_key", "cbor", "random", "peer_device_id", "pending_id",
    "test_root", "safety_code", "fingerprint", "handle", "box", "request_ref",
    "commit", "nonce_a", "nonce_b", "tag", "item_id", "item_ids", "claimed_by_device_id",
    "sealed",
})

BytesLike = bytes | bytearray | memoryview


def library_file_name() -> str:
    """Platformni nazev sdilene knihovny `ap`."""
    return platform_library_name("ap")


def header_path() -> Path:
    """Cesta k `ap_c.h`. Vyhodi `LibraryNotFoundError`, kdyz hlavicka neni nalezena."""
    try:
        return find_header(
            env_var="AP_HEADER",
            package_dir=PACKAGE_DIR,
            header_name="ap_c.h",
            repo_candidates=(REPO_ROOT / "include" / "ithaca" / "ap" / "ap_c.h",),
        )
    except FileNotFoundError as error:
        raise LibraryNotFoundError(f"ap: {error}") from error


def library_path() -> Path:
    """Cesta ke sdilene knihovne `ap`. Vyhodi `LibraryNotFoundError`, kdyz neni nalezena."""
    chosen = getattr(sys.modules.get(__package__ or ""), "_chosen_library", None)
    search_dirs = sorted(REPO_ROOT.glob("build*/ap")) if REPO_ROOT.is_dir() else ()
    try:
        return find_shared_library(
            stem="ap",
            override=chosen,
            env_var="AP_LIBRARY",
            package_dir=PACKAGE_DIR,
            search_dirs=search_dirs,
        )
    except FileNotFoundError as error:
        if chosen is not None:
            raise LibraryNotFoundError(f"ap: knihovna dana use_library() neexistuje: {chosen}") from error
        raise LibraryNotFoundError(
            f"ap: {error}. Preloz ji (ithaca-lib-run build, volba ITHACA_LIB_WITH_AP=ON)."
        ) from error


def declarations(header_text: str) -> str:
    """Deklarace pro cffi: cast hlavicky mezi znackami bez makra `AP_API`."""
    try:
        return extract_cdef_between_markers(
            header_text,
            CDEF_BEGIN,
            CDEF_END,
            strip_macros=("AP_API",),
            strip_preprocessor=True,
        )
    except ValueError as error:
        raise LibraryNotFoundError("ap: v hlavicce ap_c.h chybi znacky AP-CDEF") from error


def function_names(header_text: str) -> list[str]:
    """Jmena funkci C API v poradi deklarace v hlavicce."""
    return re.findall(r"\bAP_API\b[^;(]*?\b(ap_\w+)\s*\(", header_text)


def _load() -> tuple[cffi.FFI, Any, Path, Path]:
    header = header_path()
    header_text = header.read_text(encoding="utf-8")
    ffi_inst = cffi.FFI()
    ffi_inst.cdef(declarations(header_text))
    path = library_path()
    try:
        lib_inst = ffi_inst.dlopen(str(path))
    except OSError as error:
        raise LibraryNotFoundError(f"ap: knihovnu {path} nejde nacist: {error}") from error
    built, expected = int(lib_inst.ap_api_version()), int(lib_inst.AP_API_VERSION)
    if built // 10000 != expected // 10000 or built < expected:
        raise LibraryNotFoundError(
            f"ap: knihovna {path} ma verzi rozhrani {built}, hlavicka {header} verzi {expected}"
        )
    return ffi_inst, lib_inst, path, header


ffi, lib, LIBRARY_PATH, HEADER_PATH = _load()


# --- chyby, buffery, JSON ---------------------------------------------------------------------------

def last_error() -> str:
    """Text posledni chyby tohoto vlakna z C API."""
    buffer = ffi.new("ap_buffer*")
    if lib.ap_last_error(buffer) != 0:
        return ""
    return take(buffer).decode("utf-8", "replace")


def last_error_info() -> "Record":
    """Strukturovana diagnostika posledni chyby tohoto vlakna: `code`, `error_name`, `category`, `detail`."""
    return call_json(lib.ap_last_error_json)


def check(code: int) -> None:
    """Prevede nenulovy navratovy kod C API na odpovidajici podtridu `ApError`."""
    if code != 0:
        name = ffi.string(lib.ap_error_name(code)).decode("ascii")
        raise ERROR_CLASSES.get(code, ApError)(code, name, last_error())


def take(buffer: Any) -> bytes:
    """Zkopiruje obsah `ap_buffer*` do `bytes` a bezpecne jej vynuluje a uvolni pres `ap_buffer_free`."""
    return take_c_buffer_bytes(ffi, lib.ap_buffer_free, buffer)


def call_bytes(function: Callable[..., int], *arguments: Any) -> bytes:
    """Zavola funkci C API, ktera jako posledni parametr plni `ap_buffer*`, a vrati `bytes`."""
    buffer = ffi.new("ap_buffer*")
    check(function(*arguments, buffer))
    return take(buffer)


def call_text(function: Callable[..., int], *arguments: Any) -> str:
    """Zavola funkci C API plnici `ap_buffer*` a vrati dekodovany UTF-8 text."""
    return call_bytes(function, *arguments).decode("utf-8")


def call_json(function: Callable[..., int], *arguments: Any) -> Any:
    """Zavola funkci C API plnici `ap_buffer*` s JSON a prevede jej na `Record`/`list`."""
    return decode(json.loads(call_bytes(function, *arguments).decode("utf-8")))


def text(value: str) -> bytes:
    """Zakoduje Python `str` na UTF-8 pro parametr `const char*`."""
    if not isinstance(value, str):
        raise TypeError(f"expected str, got {type(value).__name__}")
    return value.encode("utf-8")


def data(value: BytesLike) -> tuple[bytes, int]:
    """Prevede bajtovy vstup na dvojici `(bytes, len)` pro C ABI."""
    if not isinstance(value, (bytes, bytearray, memoryview)):
        raise TypeError(f"expected bytes-like object, got {type(value).__name__}")
    raw = bytes(value)
    return raw, len(raw)


class Record(dict[str, Any]):
    """Slovnik s pristupem k polim take jako k atributum (`record.pairing_id`)."""

    __slots__ = ()

    def __getattr__(self, name: str) -> Any:
        try:
            return self[name]
        except KeyError:
            raise AttributeError(name) from None


def decode(value: Any, key: str | None = None) -> Any:
    """Prevede JSON z knihovny na hodnoty Pythonu (`Record`, binarni pole pod znamymi klici jako `bytes`)."""
    if isinstance(value, dict):
        return Record((name, decode(item, name)) for name, item in value.items())
    if isinstance(value, list):
        return [decode(item, key) for item in value]
    if isinstance(value, str) and key in BYTES_KEYS:
        return bytes.fromhex(value)
    return value


def encode(value: Any) -> Any:
    """Prevede hodnoty Pythonu na JSON pro knihovnu (`bytes` jako hex, `None` se vynecha)."""
    if isinstance(value, (bytes, bytearray, memoryview)):
        return bytes(value).hex()
    if isinstance(value, dict):
        return {name: encode(item) for name, item in value.items() if item is not None}
    if isinstance(value, (list, tuple)):
        return [encode(item) for item in value]
    return value


def json_argument(value: Any) -> tuple[bytes, int]:
    """Zakoduje objekt Pythonu do UTF-8 JSON jako dvojici `(bytes, len)`."""
    return data(json.dumps(encode(value), ensure_ascii=False).encode("utf-8"))
