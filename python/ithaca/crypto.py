"""Samostatna fasada kryptografickych, kodovacich, AEAD, textovych a platformnich primitiv `ithaca-lib`.

@component crypto-python
@purpose Pohodlny vstupni bod `from ithaca import crypto` nad primitivnimi funkcemi `ithaca.ap.primitives` a ulozistem OS `ithaca.ap.platform`.
@depends ap-python

Pouziti:
    >>> from ithaca import crypto
    >>> key = crypto.argon2id(b"heslo", b"0123456789abcdef", memory_kib=65536, iterations=3, parallelism=4)
    >>> page = crypto.aead_seal_page(key, "vault.page", role=1, page_index=0, plaintext=b"tajne data")
    >>> name = crypto.sanitize_filename("../tajny\\u202Egpj.exe")
"""
from __future__ import annotations

from .ap.platform import (
    DEFAULT_SECRET_SIZE,
    MAX_SECRET_SIZE,
    PlatformDeviceKeys,
    SecretStore,
    delete_secret,
    ensure_private_directory,
    is_private_directory,
    load_or_create_secret,
    load_secret,
    secret_backend,
    store_secret,
)
from .ap.primitives import (
    AEAD_NONCE_BYTES,
    AEAD_RECORD_OVERHEAD_BYTES,
    AEAD_TAG_BYTES,
    SEAL_TO_DEVICE_OVERHEAD_BYTES,
    Sha256Stream,
    aead_derive_chunk_nonce,
    aead_derive_subkey,
    aead_open_chunk,
    aead_open_page,
    aead_seal_chunk,
    aead_seal_page,
    argon2id,
    base32_decode,
    base32_encode,
    base45_decode,
    base45_encode,
    blake2b,
    crockford_decode,
    crockford_decode_bits,
    crockford_encode,
    crockford_encode_bits,
    hmac_sha1,
    hmac_sha256,
    hmac_sha512,
    open_from_device,
    pbkdf2_hmac_sha256,
    pbkdf2_hmac_sha512,
    read_private_file,
    sanitize_filename,
    seal_to_device,
    sha256,
    shred_file,
    sign_add_account,
    utf8_is_valid,
    utf8_normalize_nfc,
    verify_add_account,
    verify_key_agreement_signature_for_account,
)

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
    # Text a soukrome soubory
    "utf8_is_valid",
    "utf8_normalize_nfc",
    "sanitize_filename",
    "read_private_file",
    "shred_file",
    "ensure_private_directory",
    "is_private_directory",
    # Kryptografie zarizeni a uloziste OS
    "SEAL_TO_DEVICE_OVERHEAD_BYTES",
    "seal_to_device",
    "open_from_device",
    "verify_key_agreement_signature_for_account",
    "sign_add_account",
    "verify_add_account",
    "DEFAULT_SECRET_SIZE",
    "MAX_SECRET_SIZE",
    "secret_backend",
    "load_or_create_secret",
    "store_secret",
    "load_secret",
    "delete_secret",
    "SecretStore",
    "PlatformDeviceKeys",
]
