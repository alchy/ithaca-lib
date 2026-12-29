"""Uloziste OS (Keychain, DPAPI, Secret Service), hardwarove klice zarizeni, soukroma slozka a DNS TXT pin.

@component ap-python
@purpose Tridy SecretStore a PlatformDeviceKeys a funkce pro soukrome slozky a Zero-TOFU DNS TXT pin `_ap.<domena>` nad ap_c.h.
@depends -

Kazda operace vola primo nativni C API (`ap_c.h`); chyby se vraci jako vyjimky `ApError`.
Tajemstvi se vraci jako `bytes` a nikdy se neobjevi v textu chyby ani v logu.
"""
from __future__ import annotations

import json
import os
from typing import Any

from ._native import BytesLike, Record, call_bytes, call_json, check, data, decode, ffi, json_argument, lib, take, text
from .core import DeviceKeys

PathLike = str | os.PathLike[str]

DEFAULT_SECRET_SIZE: int = 32
MAX_SECRET_SIZE: int = 4096

__all__ = [
    "DEFAULT_SECRET_SIZE",
    "MAX_SECRET_SIZE",
    "ensure_private_directory",
    "is_private_directory",
    "secret_backend",
    "load_or_create_secret",
    "store_secret",
    "load_secret",
    "delete_secret",
    "SecretStore",
    "PlatformDeviceKeys",
    "parse_dns_txt_pin",
    "is_public_dns_hostname",
    "parse_doh_pin_response",
    "lookup_dns_pin",
]


def _path(value: PathLike) -> bytes:
    return text(os.fspath(value))


# ---- soukroma slozka -------------------------------------------------------------------------------

def ensure_private_directory(path: PathLike) -> None:
    """Zalozi slozku (i rodice) s pravy jen pro uzivatele (POSIX `0700`, Windows chranena DACL)."""
    check(lib.ap_ensure_private_directory(_path(path)))


def is_private_directory(path: PathLike) -> bool:
    """`True`, kdyz slozka patri uzivateli a nikdo jiny k ni nema pristup (`False` pro odkaz)."""
    out = ffi.new("int32_t*")
    check(lib.ap_is_private_directory(_path(path), out))
    return bool(out[0])


# ---- tajemstvi v ulozisti OS -----------------------------------------------------------------------

def secret_backend() -> str:
    """Nazev aktivniho backendu uloziste OS: `'macos_keychain'`, `'windows_dpapi'`, `'linux_keyring'`, `'linux_file'` nebo `'unsupported'`."""
    return ffi.string(lib.ap_platform_secret_backend()).decode("ascii")


def load_or_create_secret(
    service: str,
    account: str,
    metadata_dir: PathLike,
    size: int = DEFAULT_SECRET_SIZE,
) -> bytes:
    """Nacte tajemstvi z uloziste OS, nebo vygeneruje a ulozi nahodne o `size` bajtech.

    Pokud ulozene tajemstvi ma jinou delku nez `size`, vyvola `FormatError` a nic neprepise.
    """
    return call_bytes(
        lib.ap_platform_secret_load_or_create,
        text(service),
        text(account),
        _path(metadata_dir),
        int(size),
    )


def store_secret(service: str, account: str, metadata_dir: PathLike, secret: BytesLike) -> None:
    """Atomicky ulozi (prepise) tajemstvi o delce 1..4096 bajtu do uloziste OS."""
    check(lib.ap_platform_secret_store(text(service), text(account), _path(metadata_dir), *data(secret)))


def load_secret(service: str, account: str, metadata_dir: PathLike) -> bytes:
    """Nacte tajemstvi z uloziste OS; kdyz neexistuje, vyvola `NotFoundError`."""
    return call_bytes(lib.ap_platform_secret_load, text(service), text(account), _path(metadata_dir))


def delete_secret(service: str, account: str, metadata_dir: PathLike) -> None:
    """Smaze tajemstvi z uloziste OS; neexistujici polozka neni chyba."""
    check(lib.ap_platform_secret_delete(text(service), text(account), _path(metadata_dir)))


class SecretStore:
    """Objektovy pristup k ulozisti kratkych tajemstvi OS pro jednu sluzbu a profilovou slozku.

    Priklad:
        store = SecretStore("moje.aplikace", profile_dir)
        db_key = store.load_or_create("database-key", size=32)
    """

    def __init__(self, service: str, metadata_dir: PathLike) -> None:
        if not isinstance(service, str) or not service:
            raise ValueError("service must be a non-empty string")
        self.service = service
        self.metadata_dir = os.fspath(metadata_dir)

    @staticmethod
    def backend() -> str:
        """Nazev aktivniho backendu uloziste OS (`secret_backend()`)."""
        return secret_backend()

    def load_or_create(self, account: str, size: int = DEFAULT_SECRET_SIZE) -> bytes:
        """Nacte tajemstvi pod jmenem `account`, nebo vytvori nahodne o delce `size` bajtu."""
        return load_or_create_secret(self.service, account, self.metadata_dir, size=size)

    def store(self, account: str, secret: BytesLike) -> None:
        """Ulozi (prepise) tajemstvi pod jmenem `account`."""
        store_secret(self.service, account, self.metadata_dir, secret)

    def load(self, account: str) -> bytes:
        """Nacte ulozene tajemstvi (`NotFoundError`, kdyz neexistuje)."""
        return load_secret(self.service, account, self.metadata_dir)

    def delete(self, account: str) -> None:
        """Smaze tajemstvi pod jmenem `account` (idempotentni)."""
        delete_secret(self.service, account, self.metadata_dir)


# ---- klice zarizeni v ulozisti OS ------------------------------------------------------------------

def _key_options(
    service: str,
    metadata_dir: PathLike,
    account: str | None,
    create: bool,
    use_hardware: bool,
    allow_software_file: bool = True,
) -> tuple[bytes, int]:
    return json_argument({
        "service": service,
        "metadata_dir": os.fspath(metadata_dir),
        "account": account,
        "create": bool(create),
        "use_hardware": bool(use_hardware),
        "allow_software_file": bool(allow_software_file),
    })


class PlatformDeviceKeys(DeviceKeys):
    """Klice zarizeni P-256 v ulozisti OS (Secure Enclave / Keychain, TPM / CNG, Linux Secret Service).

    Pouzitelne vsude, kde `DeviceKeys` (v `with` bloku se uvolni deterministicky).
    Atributy po otevreni:
        store_kind: `'macos_secure_enclave'`, `'macos_keychain'`, `'windows_tpm'`, `'windows_cng'`,
                    `'linux_keyring'` nebo `'linux_file'`,
        storage: `'enclave'`, `'tpm'`, `'keychain'`, `'file'` nebo `'keyring'`,
        fallback_reason: duvod zalozni cesty (prazdny retezec = bez zalohy),
        created: `True`, kdyz klice vznikly v tomto `open()`.
    """

    store_kind: str = ""
    storage: str = ""
    fallback_reason: str = ""
    created: bool = False

    @classmethod
    def open(
        cls,
        service: str,
        metadata_dir: PathLike,
        *,
        account: str | None = None,
        create: bool = True,
        use_hardware: bool = True,
        allow_software_file: bool = True,
    ) -> "PlatformDeviceKeys":
        """Otevre existujici klice podle znacky v `metadata_dir`, nebo zalozi nove.

        `account=None` odvozi stabilni ID profilu ze SHA-256 cesty `metadata_dir`.
        `allow_software_file=False` zakaze souborovou zalohu `linux_file` (bez trezoru `UnsupportedError`).
        """
        out = ffi.new("ap_device_keys**")
        info = ffi.new("ap_buffer*")
        check(
            lib.ap_device_keys_open_platform(
                *_key_options(service, metadata_dir, account, create, use_hardware, allow_software_file),
                out,
                info,
            )
        )
        keys = cls(out[0])
        described = decode(json.loads(take(info).decode("utf-8")))
        keys.store_kind = str(described["store_kind"])
        keys.storage = str(described["storage"])
        keys.fallback_reason = str(described["fallback_reason"])
        keys.created = bool(described["created"])
        return keys

    @staticmethod
    def delete(service: str, metadata_dir: PathLike, *, account: str | None = None) -> None:
        """Smaze klice z uloziste OS i znacku profilu (idempotentni)."""
        check(lib.ap_device_keys_delete_platform(*_key_options(service, metadata_dir, account, True, True)))


# ---- Zero-TOFU pin klice relay z DNS TXT -----------------------------------------------------------

def parse_dns_txt_pin(txt: str) -> Record | None:
    """Rozebere text zaznamu DNS TXT `_ap.<domena>`.

    Vraci `None` pro cizi zaznam (nezacina `v=ap1`) nebo `Record(service_key, fingerprint)`.
    """
    return call_json(lib.ap_dns_pin_parse_txt, text(txt))["record"]


def is_public_dns_hostname(host: str) -> bool:
    """`True` pro verejna doménova jmena; `False` pro lokalni jmena, IP literaly a rezervovane domeny."""
    return bool(lib.ap_dns_is_public_hostname(text(host)))


def parse_doh_pin_response(body: BytesLike, fqdn: str, source: str) -> Record:
    """Rozebere JSON odpoved DoH (`status`, `fqdn`, `service_key`, `fingerprint`, `dnssec_authenticated`, `source`, `detail`)."""
    return call_json(lib.ap_dns_pin_parse_doh, *data(body), text(fqdn), text(source))


def lookup_dns_pin(host: str, transport: dict[str, Any] | None = None) -> Record:
    """Dotaz na TXT `_ap.<host>` pres DoH (sit, blokuje). Lokalni jmena vraci bez site `status == 'skipped_local'`."""
    if transport is None:
        return call_json(lib.ap_dns_pin_lookup, text(host), ffi.NULL, 0)
    return call_json(lib.ap_dns_pin_lookup, text(host), *json_argument(transport))
