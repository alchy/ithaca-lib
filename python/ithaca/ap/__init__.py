"""Protokol ap pro Python: tenka typovana vrstva nad sdilenou knihovnou `ap` (C API, cffi).

@component ap-python
@purpose Verejne rozhrani balicku `ithaca.ap`: fasada Device/Session (protokol v4), automaty core, jadro pro relay server, primitiva a uloziste OS, vyjimky.
@depends -

    >>> from ithaca import ap                     # ap.Device: zarizeni s profilem na disku (vychozi v4)
    >>> from ithaca.ap import primitives          # kodovani, hashe, KDF, strankove/chunkovane AEAD, UTF-8/NFC
    >>> from ithaca.ap import platform            # OS Keychain/DPAPI (SecretStore, PlatformDeviceKeys), DNS TXT pin
    >>> import ithaca.ap.core, ithaca.ap.server   # automaty bez I/O, spojeni nad siti, jadro pro relay

Samotny import `from ithaca import ap` nenacita sdilenou knihovnu `libap`, takze pred prvnim
volanim lze zvolit vlastni knihovnu pres `ap.use_library(path)`. Dokumentace: `docs/api/ap_python.md`.
"""
from __future__ import annotations

import importlib
import os
import sys
from pathlib import Path
from typing import Any

from .errors import (
    ApError,
    FormatError,
    InternalError,
    InvalidArgumentError,
    LibraryNotFoundError,
    NotFoundError,
    PeerOfflineError,
    UnsupportedError,
    VerificationFailedError,
)

_SUBMODULES = frozenset({"core", "device", "server", "primitives", "platform"})
_DEVICE_EXPORTS = frozenset({"Device", "Session"})
_CORE_EXPORTS = frozenset({"HardwareKeys", "p256_der_to_raw64", "last_error_info"})
_PRIMITIVE_EXPORTS = frozenset({
    "base32_encode",
    "base32_decode",
    "crockford_encode",
    "crockford_decode",
    "crockford_encode_bits",
    "crockford_decode_bits",
    "base45_encode",
    "base45_decode",
    "sha256",
    "Sha256Stream",
    "hmac_sha1",
    "hmac_sha256",
    "hmac_sha512",
    "blake2b",
    "argon2id",
    "pbkdf2_hmac_sha256",
    "pbkdf2_hmac_sha512",
    "aead_derive_subkey",
    "aead_seal_page",
    "aead_open_page",
    "aead_derive_chunk_nonce",
    "aead_seal_chunk",
    "aead_open_chunk",
    "utf8_is_valid",
    "utf8_normalize_nfc",
    "sanitize_filename",
    "read_private_file",
    "shred_file",
    "seal_to_device",
    "open_from_device",
    "verify_key_agreement_signature_for_account",
    "sign_add_account",
    "verify_add_account",
})

__all__ = [
    # Vyjimky
    "ApError",
    "InvalidArgumentError",
    "FormatError",
    "VerificationFailedError",
    "InternalError",
    "NotFoundError",
    "PeerOfflineError",
    "UnsupportedError",
    "LibraryNotFoundError",
    # Vyber knihovny a sub-moduly
    "use_library",
    "core",
    "device",
    "server",
    "primitives",
    "platform",
    # Fasada a zakladni pomocnici
    "Device",
    "Session",
    "HardwareKeys",
    "p256_der_to_raw64",
    "last_error_info",
    # Primitiva re-exportovana pro pohodlne pouziti
    *sorted(_PRIMITIVE_EXPORTS),
]

_chosen_library: Path | None = None   # cesta z use_library(); cte ji ithaca.ap._native pri nacteni


def use_library(path: str | os.PathLike[str]) -> None:
    """Zvoli sdilenou knihovnu s rozhranim `ap_*` pred prvnim nactenim knihovny.

    Ma prednost pred promennou prostredi `AP_LIBRARY`. Pokud je uz nactena jina knihovna, vyhodi
    `LibraryNotFoundError`; opakovane volani se stejnou cestou je v poradku.
    """
    global _chosen_library
    chosen = Path(path).resolve()
    native = sys.modules.get(__name__ + "._native")
    if native is not None:
        if Path(native.LIBRARY_PATH).resolve() != chosen:
            raise LibraryNotFoundError(
                f"ap: knihovna uz je nactena z {native.LIBRARY_PATH}, use_library({chosen}) prisel pozde"
            )
        return
    _chosen_library = chosen


def __getattr__(name: str) -> Any:
    if name in _SUBMODULES:
        return importlib.import_module(f"{__name__}.{name}")
    if name in _DEVICE_EXPORTS:
        from . import device as _device
        return getattr(_device, name)
    if name in _CORE_EXPORTS:
        from . import core as _core
        return getattr(_core, name)
    if name in _PRIMITIVE_EXPORTS:
        from . import primitives as _primitives
        return getattr(_primitives, name)
    raise AttributeError(f"module {__name__!r} has no attribute {name!r}")


def __dir__() -> list[str]:
    return sorted(set(globals()) | _SUBMODULES | _DEVICE_EXPORTS | _CORE_EXPORTS | _PRIMITIVE_EXPORTS)
