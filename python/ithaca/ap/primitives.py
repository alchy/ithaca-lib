"""Primitiva `ithaca-lib` pro Python: kodovani, hashe, KDF, strankove/chunkovane AEAD, text, kryptografie zarizeni a soukrome soubory.

@component ap-python
@purpose Tenke typovane Python funkce nad C ABI (ap_c.h): Base32/Crockford/Base45, SHA-256, HMAC-SHA1/256/512, BLAKE2b, Argon2id, PBKDF2, strankove a chunkovane AEAD, UTF-8/NFC, sanitizace nazvu souboru, zapeceteni pro zarizeni, podpisy ap-ka/2 a ap-add-account/1, soukrome soubory.
@depends -

V Pythonu neni zadna vlastni kryptografie ani logika: kazda funkce vola primo prelozene jadro C++
pres `libap`. Chyby se vraci jako vyjimky `ApError` (`FormatError`, `VerificationFailedError`,
`InvalidArgumentError`, `NotFoundError`, `InternalError`).

Bezpecnost tajemstvi v Pythonu: objekt `bytes` nelze po vytvoreni v pameti Pythonu vynulovat.
Nativni knihovna nuluje vsechny sve docasne buffery i vystupni `ap_buffer` pri `ap_buffer_free()`,
ale kopie v Pythonu zustava v pameti procesu do uvolneni garbage collectorem.
"""
from __future__ import annotations

import os
from types import TracebackType
from typing import TYPE_CHECKING, Any, Literal

from ._native import BytesLike, call_bytes, call_text, check, data, ffi, lib, text
from .errors import InvalidArgumentError

if TYPE_CHECKING:
    from .core import DeviceKeys

CrockfordMode = Literal["canonical", "human", "strict_case_insensitive"]
AeadAlgorithm = Literal["aes-256-gcm", "chacha20-poly1305"]
PathLike = str | os.PathLike[str]

# Rezie zapeceteni pro zarizeni (82 B) a strankoveho/chunkovaneho AEAD s vlozenym nonce (28 B).
SEAL_TO_DEVICE_OVERHEAD_BYTES: int = int(lib.ap_seal_to_device_overhead_bytes())
AEAD_NONCE_BYTES: int = 12
AEAD_TAG_BYTES: int = 16
AEAD_RECORD_OVERHEAD_BYTES: int = AEAD_NONCE_BYTES + AEAD_TAG_BYTES

_CROCKFORD_MODES: dict[str, int] = {
    "canonical": int(lib.AP_CROCKFORD_CANONICAL),
    "human": int(lib.AP_CROCKFORD_HUMAN),
    "strict_case_insensitive": int(lib.AP_CROCKFORD_STRICT_CI),
}

_AEAD_ALGORITHMS: dict[str, int] = {
    "aes-256-gcm": int(lib.AP_AEAD_AES_256_GCM),
    "aes256gcm": int(lib.AP_AEAD_AES_256_GCM),
    "chacha20-poly1305": int(lib.AP_AEAD_CHACHA20_POLY1305),
    "chacha20poly1305": int(lib.AP_AEAD_CHACHA20_POLY1305),
}

__all__ = [
    # Kodovani
    "base32_encode",
    "base32_decode",
    "crockford_encode",
    "crockford_decode",
    "crockford_encode_bits",
    "crockford_decode_bits",
    "base45_encode",
    "base45_decode",
    # Hashe a KDF
    "sha256",
    "Sha256Stream",
    "hmac_sha1",
    "hmac_sha256",
    "hmac_sha512",
    "blake2b",
    "argon2id",
    "pbkdf2_hmac_sha256",
    "pbkdf2_hmac_sha512",
    # Strankove a chunkovane AEAD
    "AEAD_NONCE_BYTES",
    "AEAD_TAG_BYTES",
    "AEAD_RECORD_OVERHEAD_BYTES",
    "aead_derive_subkey",
    "aead_seal_page",
    "aead_open_page",
    "aead_derive_chunk_nonce",
    "aead_seal_chunk",
    "aead_open_chunk",
    # Text a soubory
    "utf8_is_valid",
    "utf8_normalize_nfc",
    "sanitize_filename",
    "read_private_file",
    "shred_file",
    # Kryptografie zarizeni
    "SEAL_TO_DEVICE_OVERHEAD_BYTES",
    "seal_to_device",
    "open_from_device",
    "verify_key_agreement_signature_for_account",
    "sign_add_account",
    "verify_add_account",
]


def _text_argument(value: str) -> tuple[bytes, int]:
    encoded = text(value)
    return encoded, len(encoded)


def _utf8_bytes_argument(value: str | BytesLike) -> tuple[bytes, int]:
    if isinstance(value, str):
        encoded = value.encode("utf-8")
        return encoded, len(encoded)
    return data(value)


def _non_negative(value: int, name: str, *, maximum: int | None = None) -> int:
    if not isinstance(value, int) or isinstance(value, bool):
        raise TypeError(f"{name} must be int, got {type(value).__name__}")
    if value < 0 or (maximum is not None and value > maximum):
        raise InvalidArgumentError(1, "InvalidArgument", f"{name} is out of range: {value}")
    return value


def _crockford_mode_code(mode: str) -> int:
    if not isinstance(mode, str):
        raise TypeError(f"mode must be str, got {type(mode).__name__}")
    code = _CROCKFORD_MODES.get(mode)
    if code is None:
        raise ValueError(f"unknown crockford mode {mode!r}; expected one of {sorted(_CROCKFORD_MODES)}")
    return code


def _aead_algorithm_code(algorithm: str) -> int:
    if not isinstance(algorithm, str):
        raise TypeError(f"algorithm must be str, got {type(algorithm).__name__}")
    code = _AEAD_ALGORITHMS.get(algorithm.strip().lower())
    if code is None:
        raise ValueError(f"unknown AEAD algorithm {algorithm!r}; expected 'aes-256-gcm' or 'chacha20-poly1305'")
    return code


def _optional_nonce_argument(nonce: BytesLike | None) -> tuple[Any, int]:
    if nonce is None:
        return ffi.NULL, 0
    raw, size = data(nonce)
    # Prazdne bytes predane explicitne musi C API videt jako non-NULL (chyba delky, ne nahodny nonce).
    if size == 0:
        return ffi.new("uint8_t[1]"), 0
    return raw, size


# --- kodovani (C++ ithaca::core) --------------------------------------------------------------------

def base32_encode(value: BytesLike, padding: bool = True) -> str:
    """Base32 RFC 4648 (`A-Z`, `2-7`); `padding=True` doplni `'='` na nasobek 8 znaku."""
    return call_text(lib.ap_base32_encode, *data(value), 1 if padding else 0)


def base32_decode(value: str, padding: bool = True) -> bytes:
    """Striktni Base32 RFC 4648: jen velka pismena, kanonicke doplnkove bity, vypln podle `padding`."""
    return call_bytes(lib.ap_base32_decode, *_text_argument(value), 1 if padding else 0)


def crockford_encode(value: BytesLike) -> str:
    """Crockford Base32 bez vyplne, velkymi pismeny (poradi bitu jako RFC 4648)."""
    return call_text(lib.ap_crockford_encode, *data(value))


def crockford_decode(
    value: str,
    human: bool = False,
    *,
    mode: CrockfordMode | None = None,
) -> bytes:
    """Striktni Crockford Base32.

    Rezim dekodovani:
      - vychozi (`human=False`, `mode=None`): `"canonical"` – jen kanonicka velka pismena bez pomlcek,
      - `human=True` nebo `mode="human"`: mala pismena = velka, `I/L -> 1`, `O -> 0`, pomlcky se preskoci,
      - `mode="strict_case_insensitive"`: mala pismena = velka a pomlcky se preskoci, ale `I/L/O/U` jsou chyba.
    """
    if mode is not None and human:
        raise ValueError("specify either human=True or mode=..., not both")
    resolved = mode if mode is not None else ("human" if human else "canonical")
    return call_bytes(lib.ap_crockford_decode, *_text_argument(value), _crockford_mode_code(resolved))


def crockford_encode_bits(msb_bits: BytesLike, symbol_count: int, group_size: int = 0) -> str:
    """Zakoduje presne `symbol_count` 5bitovych znaku Crockford Base32 (MSB-first) z `msb_bits`.

    Kdyz `group_size > 0`, vlozi `'-'` po kazdych `group_size` znacich (napr. `4` -> `"XXXX-XXXX"`).
    Vhodne pro kody nezarovnane na bajty (napr. 202bitovy kod = 41 znaku, 120bitova fraze = 24 znaku).
    """
    symbols = _non_negative(symbol_count, "symbol_count")
    group = _non_negative(group_size, "group_size")
    return call_text(lib.ap_crockford_encode_bits, *data(msb_bits), symbols, group)


def crockford_decode_bits(
    value: str,
    expected_symbols: int,
    *,
    mode: CrockfordMode = "canonical",
    skip_whitespace: bool = False,
) -> bytes:
    """Dekoduje presne `expected_symbols` znaku Crockford Base32 do MSB-first bufferu `ceil(expected_symbols * 5 / 8)` B.

    Prebytecne dolni bity posledniho bajtu jsou vzdy 0. Neplatny znak nebo jiny pocet znaku vyvola `FormatError`.
    """
    symbols = _non_negative(expected_symbols, "expected_symbols")
    return call_bytes(
        lib.ap_crockford_decode_bits,
        *_text_argument(value),
        symbols,
        _crockford_mode_code(mode),
        1 if skip_whitespace else 0,
    )


def base45_encode(value: BytesLike) -> str:
    """Base45 RFC 9285 (alfanumericky rezim QR)."""
    return call_text(lib.ap_base45_encode, *data(value))


def base45_decode(value: str) -> bytes:
    """Striktni Base45 RFC 9285: neplatny znak, delka mod 3 == 1 nebo hodnota mimo rozsah vyvola `FormatError`."""
    return call_bytes(lib.ap_base45_decode, *_text_argument(value))


# --- hashe a KDF (C++ ithaca::crypto) ---------------------------------------------------------------

def sha256(message: BytesLike) -> bytes:
    """Jednorazovy SHA-256 (32 B)."""
    return call_bytes(lib.ap_sha256, *data(message))


class Sha256Stream:
    """SHA-256 dat po castech: `update()` libovolnekrat, pak `finish()`; `reset()` zacne znovu.

    Podporuje context manager (`with Sha256Stream() as s:`).
    """

    def __init__(self) -> None:
        out = ffi.new("ap_sha256_stream**")
        check(lib.ap_sha256_stream_create(out))
        self._pointer: Any = out[0]

    def _stream(self) -> Any:
        if self._pointer is None:
            raise ValueError("Sha256Stream is closed")
        return self._pointer

    def update(self, chunk: BytesLike) -> None:
        """Prida dalsi blok bajtu do rozpracovaneho vypoctu."""
        check(lib.ap_sha256_stream_update(self._stream(), *data(chunk)))

    def finish(self) -> bytes:
        """Dokonci vypocet a vrati 32B otisk. Druhe volani bez `reset()` vyvola `InvalidArgumentError`."""
        return call_bytes(lib.ap_sha256_stream_finish, self._stream())

    def reset(self) -> None:
        """Zahodi rozpracovany vypocet a pripravi objekt pro novy vstup."""
        check(lib.ap_sha256_stream_reset(self._stream()))

    def close(self) -> None:
        """Deterministicky uvolni nativni objekt."""
        if self._pointer is not None:
            lib.ap_sha256_stream_free(self._pointer)
            self._pointer = None

    def __del__(self) -> None:
        try:
            self.close()
        except Exception:  # pri ukoncovani interpretu uz knihovna nemusi byt
            pass

    def __enter__(self) -> "Sha256Stream":
        return self

    def __exit__(
        self,
        exc_type: type[BaseException] | None,
        exc: BaseException | None,
        tb: TracebackType | None,
    ) -> None:
        self.close()


def hmac_sha1(key: BytesLike, message: BytesLike) -> bytes:
    """HMAC-SHA1 (20 B) – pouze pro protokoly, ktere ho predepisuji (TOTP RFC 6238)."""
    return call_bytes(lib.ap_hmac_sha1, *data(key), *data(message))


def hmac_sha256(key: BytesLike, message: BytesLike) -> bytes:
    """HMAC-SHA256 (32 B, RFC 2104)."""
    return call_bytes(lib.ap_hmac_sha256, *data(key), *data(message))


def hmac_sha512(key: BytesLike, message: BytesLike) -> bytes:
    """HMAC-SHA512 (64 B, RFC 2104)."""
    return call_bytes(lib.ap_hmac_sha512, *data(key), *data(message))


def blake2b(message: BytesLike, output_size: int = 64, key: BytesLike = b"") -> bytes:
    """BLAKE2b (RFC 7693); `output_size` 1..64 B, `key` 0..64 B (prazdny = bez klice)."""
    out_len = _non_negative(output_size, "output_size")
    return call_bytes(lib.ap_blake2b, *data(key), *data(message), out_len)


def argon2id(
    password: BytesLike,
    salt: BytesLike,
    *,
    memory_kib: int,
    iterations: int,
    parallelism: int,
    output_size: int = 32,
    secret: BytesLike = b"",
    associated_data: BytesLike = b"",
) -> bytes:
    """Argon2id (RFC 9106) -> odvozeny klic `output_size` B. Sul ma mit alespon 8 B (doporuceno 16 B)."""
    mem = _non_negative(memory_kib, "memory_kib", maximum=0xFFFFFFFF)
    iters = _non_negative(iterations, "iterations", maximum=0xFFFFFFFF)
    lanes = _non_negative(parallelism, "parallelism", maximum=0xFFFFFFFF)
    out_len = _non_negative(output_size, "output_size")
    return call_bytes(
        lib.ap_argon2id,
        *data(password),
        *data(salt),
        *data(secret),
        *data(associated_data),
        mem,
        iters,
        lanes,
        out_len,
    )


def pbkdf2_hmac_sha256(
    password: BytesLike,
    salt: BytesLike,
    iterations: int,
    output_size: int = 32,
) -> bytes:
    """PBKDF2-HMAC-SHA256 (RFC 8018 / RFC 6070). `iterations`: 1..10 000 000, `output_size`: 1..1024 B."""
    iters = _non_negative(iterations, "iterations", maximum=0xFFFFFFFF)
    out_len = _non_negative(output_size, "output_size")
    return call_bytes(lib.ap_pbkdf2_hmac_sha256, *data(password), *data(salt), iters, out_len)


def pbkdf2_hmac_sha512(
    password: BytesLike,
    salt: BytesLike,
    iterations: int,
    output_size: int = 64,
) -> bytes:
    """PBKDF2-HMAC-SHA512 (RFC 8018). `iterations`: 1..10 000 000, `output_size`: 1..1024 B."""
    iters = _non_negative(iterations, "iterations", maximum=0xFFFFFFFF)
    out_len = _non_negative(output_size, "output_size")
    return call_bytes(lib.ap_pbkdf2_hmac_sha512, *data(password), *data(salt), iters, out_len)


# --- strankove a chunkovane AEAD (C++ ithaca::crypto/aead_pages.h) ----------------------------------

def aead_derive_subkey(master_key: BytesLike, domain: str) -> bytes:
    """Odvozeni 32B domenoveho AEAD podklice pres HKDF-SHA256 (nulova sul, `info = domain`)."""
    return call_bytes(lib.ap_aead_derive_subkey, *data(master_key), *_text_argument(domain))


def aead_seal_page(
    key: BytesLike,
    domain: str,
    role: int,
    page_index: int,
    plaintext: BytesLike,
    *,
    algorithm: AeadAlgorithm = "aes-256-gcm",
) -> bytes:
    """Zasifruje stranku blokoveho uloziste: `[12 B nahodny nonce][ciphertext][16 B tag]` (+28 B).

    AAD = `domain || 0x00 || uint8(role) || be64(page_index)`.
    """
    role_u8 = _non_negative(role, "role", maximum=0xFF)
    idx_u64 = _non_negative(page_index, "page_index", maximum=0xFFFFFFFFFFFFFFFF)
    return call_bytes(
        lib.ap_aead_seal_page,
        *data(key),
        *_text_argument(domain),
        role_u8,
        idx_u64,
        *data(plaintext),
        _aead_algorithm_code(algorithm),
    )


def aead_open_page(
    key: BytesLike,
    domain: str,
    role: int,
    page_index: int,
    record: BytesLike,
    *,
    algorithm: AeadAlgorithm = "aes-256-gcm",
) -> bytes:
    """Overi a desifruje stranku zasifrovanou pomoci `aead_seal_page()`.

    Pri nesouladu klice, domeny, role, indexu nebo poruseni integrity vyvola `VerificationFailedError`.
    """
    role_u8 = _non_negative(role, "role", maximum=0xFF)
    idx_u64 = _non_negative(page_index, "page_index", maximum=0xFFFFFFFFFFFFFFFF)
    return call_bytes(
        lib.ap_aead_open_page,
        *data(key),
        *_text_argument(domain),
        role_u8,
        idx_u64,
        *data(record),
        _aead_algorithm_code(algorithm),
    )


def aead_derive_chunk_nonce(base_nonce: BytesLike, chunk_index: int) -> bytes:
    """Odvozeni deterministickeho 12B nonce pro chunk: `base_nonce XOR (4x 0x00 || be64(chunk_index))`."""
    idx_u64 = _non_negative(chunk_index, "chunk_index", maximum=0xFFFFFFFFFFFFFFFF)
    return call_bytes(lib.ap_aead_derive_chunk_nonce, *data(base_nonce), idx_u64)


def aead_seal_chunk(
    key: BytesLike,
    domain: str,
    context_id: BytesLike,
    chunk_index: int,
    is_final: bool,
    plaintext: BytesLike,
    *,
    nonce: BytesLike | None = None,
    algorithm: AeadAlgorithm = "aes-256-gcm",
) -> bytes:
    """Zasifruje chunk proudu/blobu s AAD `domain || context_id || be64(chunk_index) || is_final`.

    - `nonce=None`: generuje nahodny 12B nonce a vraci `[12 B nonce][ciphertext][16 B tag]` (+28 B).
    - `nonce=<12 B>`: pouzije externi (typicky deterministicky) nonce a vraci `[ciphertext][16 B tag]` (+16 B).
    """
    idx_u64 = _non_negative(chunk_index, "chunk_index", maximum=0xFFFFFFFFFFFFFFFF)
    return call_bytes(
        lib.ap_aead_seal_chunk,
        *data(key),
        *_optional_nonce_argument(nonce),
        *_text_argument(domain),
        *data(context_id),
        idx_u64,
        1 if is_final else 0,
        *data(plaintext),
        _aead_algorithm_code(algorithm),
    )


def aead_open_chunk(
    key: BytesLike,
    domain: str,
    context_id: BytesLike,
    chunk_index: int,
    is_final: bool,
    ciphertext: BytesLike,
    *,
    nonce: BytesLike | None = None,
    algorithm: AeadAlgorithm = "aes-256-gcm",
) -> bytes:
    """Overi a desifruje chunk zasifrovany pomoci `aead_seal_chunk()`.

    - `nonce=None`: ocekava `[12 B nonce][ciphertext][16 B tag]`.
    - `nonce=<12 B>`: ocekava `[ciphertext][16 B tag]` s externim nonce.
    """
    idx_u64 = _non_negative(chunk_index, "chunk_index", maximum=0xFFFFFFFFFFFFFFFF)
    return call_bytes(
        lib.ap_aead_open_chunk,
        *data(key),
        *_optional_nonce_argument(nonce),
        *_text_argument(domain),
        *data(context_id),
        idx_u64,
        1 if is_final else 0,
        *data(ciphertext),
        _aead_algorithm_code(algorithm),
    )


# --- text a soukrome soubory (C++ ithaca::util, ithaca::io) -----------------------------------------

def utf8_is_valid(value: BytesLike) -> bool:
    """Prisna kontrola UTF-8 podle RFC 3629 (odmita overlong sekvence, surrogaty i hodnoty nad U+10FFFF)."""
    out_valid = ffi.new("int32_t*")
    check(lib.ap_utf8_is_valid(*data(value), out_valid))
    return bool(out_valid[0])


def utf8_normalize_nfc(value: str | BytesLike) -> str:
    """Deterministicka normalizace UTF-8 do tvaru NFC (bez ICU; bezpecna i pro hesla pred KDF).

    Prijima `str` nebo surove `bytes` (neplatne UTF-8 vyvola `FormatError`).
    """
    return call_text(lib.ap_utf8_normalize_nfc, *_utf8_bytes_argument(value))


def sanitize_filename(
    raw: str | BytesLike,
    *,
    max_bytes: int = 128,
    fallback: str = "file",
) -> str:
    """Bezpecna sanitizace nazvu souboru pro macOS, Linux i Windows (0 I/O).

    Odstrani cesty (`/` i `\\`), sekvence `..`, Unicode BiDi ridici znaky (vcetne RLO), zakazane
    znaky Windows, ochrani rezervovana jmena (`CON`, `NUL`, `COM1`, ...) a zkrati na hranici UTF-8.
    """
    limit = _non_negative(max_bytes, "max_bytes")
    return call_text(
        lib.ap_sanitize_filename,
        *_utf8_bytes_argument(raw),
        limit,
        *_text_argument(fallback),
    )


def read_private_file(path: PathLike, max_size: int) -> bytes:
    """Precte soukromy soubor (0600 / ACL jen pro uzivatele, ne symbolicky odkaz), nejvys `max_size` B.

    Vyjimky: `NotFoundError` (soubor neexistuje), `ApError` s `code == 3` (odkaz, cizi prava, I/O),
    `FormatError` (soubor je vetsi nez `max_size`).
    """
    limit = _non_negative(max_size, "max_size")
    return call_bytes(lib.ap_read_private_file, text(os.fspath(path)), limit)


def shred_file(path: PathLike) -> None:
    """Prepise soubor nulami a smaze ho; symbolicky odkaz nenasleduje ani nemaze (`ApError`, `code == 3`)."""
    check(lib.ap_shred_file(text(os.fspath(path))))


# --- kryptografie zarizeni (C++ ithaca::ap::secure) -------------------------------------------------

def seal_to_device(
    plaintext: BytesLike,
    associated_data: BytesLike,
    recipient_device_id: BytesLike,
    key_agreement_key: BytesLike,
) -> bytes:
    """Zapeceti data pro cilove zarizeni (`device_id` 32 B, `key_agreement_key` 65 B s overenym ap-ka/2).

    `len(vysledek) == len(plaintext) + SEAL_TO_DEVICE_OVERHEAD_BYTES` (82 B).
    """
    return call_bytes(
        lib.ap_seal_to_device,
        *data(plaintext),
        *data(associated_data),
        *data(recipient_device_id),
        *data(key_agreement_key),
    )


def open_from_device(keys: "DeviceKeys", sealed: BytesLike, associated_data: BytesLike) -> bytes:
    """Otevre zapeceteni klici zarizeni `keys` (`ithaca.ap.core.DeviceKeys`).

    Cizi nebo pozmenene zapeceteni ci jina `associated_data` vyvola `VerificationFailedError`.
    """
    return call_bytes(lib.ap_open_from_device, keys.pointer, *data(sealed), *data(associated_data))


def verify_key_agreement_signature_for_account(
    signing_key: BytesLike,
    key_agreement_key: BytesLike,
    realm: str,
    user_id: str,
    signature: BytesLike,
) -> None:
    """Overi `key_agreement_signature` (`ap-ka/2`) vazany na ucet (`realm`, `user_id`).

    Neplatny podpis nebo podpis pro jiny ucet vyvola `VerificationFailedError`; spatna delka nebo
    neplatny format `realm`/`user_id` vyvola `InvalidArgumentError`.
    """
    check(
        lib.ap_verify_key_agreement_signature_for_account(
            *data(signing_key),
            *data(key_agreement_key),
            text(realm),
            text(user_id),
            *data(signature),
        )
    )


def sign_add_account(
    user_private_key: BytesLike,
    pairing_id: BytesLike,
    nonce_a: BytesLike,
    nonce_b: BytesLike,
    signing_key: BytesLike,
    key_agreement_key: BytesLike,
    realm: str,
    user_id: str,
) -> bytes:
    """Podepise ucet pro nove zarizeni pri parovani (`ap-add-account/1`) soukromym klicem uzivatele (32 B).

    Vraci surovy kanonicky podpis ECDSA P-256 (`r || s`, 64 B).
    """
    return call_bytes(
        lib.ap_sign_add_account,
        *data(user_private_key),
        *data(pairing_id),
        *data(nonce_a),
        *data(nonce_b),
        *data(signing_key),
        *data(key_agreement_key),
        text(realm),
        text(user_id),
    )


def verify_add_account(
    user_public_key: BytesLike,
    pairing_id: BytesLike,
    nonce_a: BytesLike,
    nonce_b: BytesLike,
    signing_key: BytesLike,
    key_agreement_key: BytesLike,
    realm: str,
    user_id: str,
    signature: BytesLike,
) -> None:
    """Overi podpis `ap-add-account/1` verejnym klicem uzivatele (65 B).

    Nove zarizeni predava udaje z vlastniho stavu parovani; ze zpravy bere pouze `realm` a `user_id`.
    """
    check(
        lib.ap_verify_add_account(
            *data(user_public_key),
            *data(pairing_id),
            *data(nonce_a),
            *data(nonce_b),
            *data(signing_key),
            *data(key_agreement_key),
            text(realm),
            text(user_id),
            *data(signature),
        )
    )
