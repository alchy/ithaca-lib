"""Primitiva pod protokolem ap pro Python: kodovani, hashe, Argon2id, zapeceteni pro zarizeni a soukromy soubor.

@component ap-python
@purpose Funkce base32/crockford/base45, hmac_sha1/hmac_sha512, blake2b, Sha256Stream, argon2id, seal_to_device/open_from_device a read_private_file/shred_file nad C API.
@depends -

Zadna vlastni logika ani kryptografie: kazda funkce je jedno volani funkce z ap_c.h (C++ jadro).
Chyby jsou vyjimky ApError (FormatError = neplatny text, VerificationFailedError = zapeceteni nejde
otevrit, InvalidArgumentError = spatny parametr); kod je v atributu `code` (2 = NotFound, 3 = Io).

Tajemstvi: Python `bytes` nejde vynulovat. Knihovna svoje kopie nuluje (ap_buffer_free), kopie v
Pythonu ale zustane v pameti procesu, dokud ji neuklidi spravce pameti. Pouziti: docs/api/ap_python.md.
"""
from __future__ import annotations

from ._native import call_bytes, call_text, check, data, ffi, lib, text

__all__ = [
    "base32_encode", "base32_decode", "crockford_encode", "crockford_decode", "base45_encode", "base45_decode",
    "hmac_sha1", "hmac_sha512", "blake2b", "Sha256Stream", "argon2id",
    "SEAL_TO_DEVICE_OVERHEAD_BYTES", "verify_key_agreement_signature", "seal_to_device", "open_from_device", "read_private_file", "shred_file",
]


def _text_argument(value: str) -> tuple:
    encoded = text(value)
    return encoded, len(encoded)


# --- kodovani (C++ ithaca::core) -----------------------------------------------------------------

def base32_encode(value: bytes, padding: bool = True) -> str:
    """Base32 RFC 4648 (A-Z 2-7); padding=True doplni '=' na nasobek 8 znaku."""
    return call_text(lib.ap_base32_encode, *data(value), 1 if padding else 0)


def base32_decode(value: str, padding: bool = True) -> bytes:
    """Striktni Base32: jen velka pismena, kanonicke doplnkove bity, vypln presne podle `padding`."""
    return call_bytes(lib.ap_base32_decode, *_text_argument(value), 1 if padding else 0)


def crockford_encode(value: bytes) -> str:
    """Crockford Base32 bez vyplne, velkymi pismeny (poradi bitu jako RFC 4648)."""
    return call_text(lib.ap_crockford_encode, *data(value))


def crockford_decode(value: str, human: bool = False) -> bytes:
    """Striktni Crockford Base32. human=True: mala pismena, I/L = 1, O = 0, pomlcky se preskoci."""
    return call_bytes(lib.ap_crockford_decode, *_text_argument(value), 1 if human else 0)


def base45_encode(value: bytes) -> str:
    """Base45 RFC 9285 (alfanumericky rezim QR)."""
    return call_text(lib.ap_base45_encode, *data(value))


def base45_decode(value: str) -> bytes:
    """Striktni Base45: neplatny znak, delka mod 3 == 1 nebo hodnota mimo rozsah = FormatError."""
    return call_bytes(lib.ap_base45_decode, *_text_argument(value))


# --- hashe a odvozeni klice (C++ ithaca::crypto) ---------------------------------------------------

def hmac_sha1(key: bytes, message: bytes) -> bytes:
    """HMAC-SHA1 (20 B) - jen kde ho protokol predepisuje (TOTP RFC 6238)."""
    return call_bytes(lib.ap_hmac_sha1, *data(key), *data(message))


def hmac_sha512(key: bytes, message: bytes) -> bytes:
    """HMAC-SHA512 (64 B)."""
    return call_bytes(lib.ap_hmac_sha512, *data(key), *data(message))


def blake2b(message: bytes, output_size: int = 64, key: bytes = b"") -> bytes:
    """BLAKE2b RFC 7693; output_size 1-64, key 0-64 B (prazdny = bez klice)."""
    return call_bytes(lib.ap_blake2b, *data(key), *data(message), output_size)


class Sha256Stream:
    """SHA-256 dat po castech: update() libovolnekrat, pak finish(); reset() zacne znovu.

    Lze pouzit v `with` bloku; close() uvolni objekt knihovny (jinak pri zaniku).
    """

    def __init__(self):
        out = ffi.new("ap_sha256_stream**")
        check(lib.ap_sha256_stream_create(out))
        self._pointer = out[0]

    def _stream(self):
        if self._pointer is None:
            raise ValueError("Sha256Stream is closed")
        return self._pointer

    def update(self, chunk: bytes) -> None:
        check(lib.ap_sha256_stream_update(self._stream(), *data(chunk)))

    def finish(self) -> bytes:
        """Otisk 32 B. Druhe volani bez reset() = InvalidArgumentError."""
        return call_bytes(lib.ap_sha256_stream_finish, self._stream())

    def reset(self) -> None:
        check(lib.ap_sha256_stream_reset(self._stream()))

    def close(self) -> None:
        if self._pointer is not None:
            lib.ap_sha256_stream_free(self._pointer)
            self._pointer = None

    def __del__(self):
        try:
            self.close()
        except Exception:  # pri ukoncovani interpretu uz knihovna nemusi byt
            pass

    def __enter__(self):
        return self

    def __exit__(self, *unused):
        self.close()


def argon2id(password: bytes, salt: bytes, *, memory_kib: int, iterations: int, parallelism: int,
             output_size: int = 32, secret: bytes = b"", associated_data: bytes = b"") -> bytes:
    """Argon2id RFC 9106 -> klic `output_size` B. Sul aspon 8 B. CPU a pamet narocne (memory_kib KiB)."""
    return call_bytes(lib.ap_argon2id, *data(password), *data(salt), *data(secret), *data(associated_data),
                      memory_kib, iterations, parallelism, output_size)


# --- zapeceteni pro zarizeni (C++ ithaca::ap::secure) ----------------------------------------------

SEAL_TO_DEVICE_OVERHEAD_BYTES = int(lib.ap_seal_to_device_overhead_bytes())


def seal_to_device(plaintext: bytes, associated_data: bytes, recipient_device_id: bytes,
                   key_agreement_key: bytes) -> bytes:
    """Zapeceti data pro zarizeni (device_id 32 B, dohodovy klic 65 B s overenym key_agreement_signature).

    len(vysledek) == len(plaintext) + SEAL_TO_DEVICE_OVERHEAD_BYTES.
    """
    return call_bytes(lib.ap_seal_to_device, *data(plaintext), *data(associated_data), *data(recipient_device_id),
                      *data(key_agreement_key))


def verify_key_agreement_signature(signing_key: bytes, key_agreement_key: bytes, signature: bytes) -> None:
    """Overi key_agreement_signature ciziho zarizeni (65 B, 65 B, 64 B) pred seal_to_device.

    VerificationFailedError = podpis neplati; InvalidArgumentError = klic neni bod nebo spatna delka.
    """
    check(lib.ap_verify_key_agreement_signature(*data(signing_key), *data(key_agreement_key), *data(signature)))


def open_from_device(keys, sealed: bytes, associated_data: bytes) -> bytes:
    """Otevre zapeceteni klici zarizeni `keys` (ithaca.ap.core.DeviceKeys).

    VerificationFailedError = cizi nebo pozmenene zapeceteni, jina associated_data.
    """
    return call_bytes(lib.ap_open_from_device, keys.pointer, *data(sealed), *data(associated_data))


# --- soukromy soubor (C++ ithaca::io) ----------------------------------------------------------------

def read_private_file(path: str, max_size: int) -> bytes:
    """Obsah souboru jen pro uzivatele (0600 / ACL, ne symbolicky odkaz), nejvys max_size bajtu.

    ApError s code 2 = soubor neni; code 3 = odkaz, cizi prava nebo chyba cteni; FormatError = vetsi.
    """
    return call_bytes(lib.ap_read_private_file, text(str(path)), max_size)


def shred_file(path: str) -> None:
    """Prepise soubor nulami a smaze ho; symbolicky odkaz nenasleduje ani nemaze (ApError code 3)."""
    check(lib.ap_shred_file(text(str(path))))
