"""Uloziste OS, soukroma slozka a pin klice relay z DNS TXT (doplnky S19 body 17-20) nad C API.

@component ap-python
@purpose Funkce a trida PlatformDeviceKeys nad ap_c.h: tajemstvi v ulozisti OS, klice zarizeni v cipu nebo klicence, slozka jen pro uzivatele a rozbor / dotaz zaznamu DNS TXT `_ap.<domena>`.
@depends -

Kazda funkce je jedno volani ap_c.h; chyby jsou vyjimky ApError (kod a text z knihovny).
Tajemstvi se vraci jako `bytes` a nikdy se neobjevi v textu chyby. Pouziti: docs/api/crypto_platform.md.
"""
from __future__ import annotations

import json
import os

from ._native import Record, call_bytes, call_json, check, data, decode, ffi, json_argument, lib, take, text
from .core import DeviceKeys

DEFAULT_SECRET_SIZE = 32
MAX_SECRET_SIZE = 4096


def _path(value) -> bytes:
    return text(os.fspath(value))


# ---- soukroma slozka (S19 bod 19) ----

def ensure_private_directory(path) -> None:
    """Zalozi slozku (i rodice) jen pro uzivatele: POSIX 0700, Windows chranena DACL. Odkaz nebo soubor = ApError (Io)."""
    check(lib.ap_ensure_private_directory(_path(path)))


def is_private_directory(path) -> bool:
    """True, kdyz slozka patri uzivateli a nikdo jiny k ni nema pristup; odkaz = False; chybi = ApError (NotFound)."""
    out = ffi.new("int32_t*")
    check(lib.ap_is_private_directory(_path(path), out))
    return bool(out[0])


# ---- tajemstvi v ulozisti OS (S19 bod 18) ----

def secret_backend() -> str:
    """'macos_keychain', 'windows_dpapi', 'linux_keyring', 'linux_file' nebo 'unsupported'.

    Linux: 'linux_keyring', kdyz je ted dostupny trezor Secret Service (nove tajemstvi pujde do nej),
    jinak 'linux_file' (soubor 0600 v metadata_dir). Ulozene tajemstvi zustava tam, kde vzniklo.
    """
    return ffi.string(lib.ap_platform_secret_backend()).decode("ascii")


def load_or_create_secret(service: str, account: str, metadata_dir, size: int = DEFAULT_SECRET_SIZE) -> bytes:
    """Nacte tajemstvi, nebo zalozi nahodne o `size` bajtech. Jina ulozena delka = FormatError (neprepise se)."""
    return call_bytes(lib.ap_platform_secret_load_or_create, text(service), text(account), _path(metadata_dir), int(size))


def store_secret(service: str, account: str, metadata_dir, secret: bytes) -> None:
    """Ulozi (prepise) tajemstvi o 1..4096 bajtech."""
    check(lib.ap_platform_secret_store(text(service), text(account), _path(metadata_dir), *data(secret)))


def load_secret(service: str, account: str, metadata_dir) -> bytes:
    """Nacte tajemstvi; chybi = ApError (NotFound)."""
    return call_bytes(lib.ap_platform_secret_load, text(service), text(account), _path(metadata_dir))


def delete_secret(service: str, account: str, metadata_dir) -> None:
    """Smaze tajemstvi; kdyz neni, nic se nedeje."""
    check(lib.ap_platform_secret_delete(text(service), text(account), _path(metadata_dir)))


# ---- klice zarizeni v ulozisti OS (S19 bod 17) ----

def _key_options(service: str, metadata_dir, account: str | None, create: bool, use_hardware: bool,
                 allow_software_file: bool = True) -> tuple:
    return json_argument({"service": service, "metadata_dir": os.fspath(metadata_dir), "account": account,
                          "create": bool(create), "use_hardware": bool(use_hardware),
                          "allow_software_file": bool(allow_software_file)})


class PlatformDeviceKeys(DeviceKeys):
    """Klice zarizeni v ulozisti OS (Secure Enclave / Keychain, TPM / CNG). Pouzitelne vsude, kde DeviceKeys.

    store_kind: jmeno uloziste ('macos_secure_enclave', 'macos_keychain', 'windows_tpm', 'windows_cng',
    'linux_keyring', 'linux_file').
    storage: skutecne uloziste ('enclave', 'tpm', 'keychain', 'file', 'keyring'); fallback_reason: proc ne cip
    nebo trezor ('' = nepresel).
    created: True, kdyz open() klice prave zalozil.
    """

    store_kind: str = ""
    storage: str = ""            # "enclave" | "tpm" | "keychain" | "file" | "keyring" (skutecne uloziste)
    fallback_reason: str = ""    # proc ne cip, kdyz open() presel na zalozni uloziste; "" = nepresel
    created: bool = False

    @classmethod
    def open(cls, service: str, metadata_dir, *, account: str | None = None, create: bool = True,
             use_hardware: bool = True, allow_software_file: bool = True) -> "PlatformDeviceKeys":
        """Otevre nebo zalozi klice. account None = odvozeny z metadata_dir.

        allow_software_file=False: na Linuxu bez trezoru ApError (Unsupported) misto souborove zalohy
        'linux_file'; existujici profil 'linux_file' take Unsupported (nic se nesmaze). Systemy bez
        uloziste OS: ApError (Unsupported).
        """
        out = ffi.new("ap_device_keys**")
        info = ffi.new("ap_buffer*")
        check(lib.ap_device_keys_open_platform(*_key_options(service, metadata_dir, account, create, use_hardware,
                                                             allow_software_file),
                                               out, info))
        keys = cls(out[0])
        described = decode(json.loads(take(info).decode("utf-8")))
        keys.store_kind = described["store_kind"]
        keys.storage = described["storage"]
        keys.fallback_reason = described["fallback_reason"]
        keys.created = bool(described["created"])
        return keys

    @staticmethod
    def delete(service: str, metadata_dir, *, account: str | None = None) -> None:
        """Smaze klice a znacku profilu (i bez otevreni); kdyz nejsou, nic se nedeje."""
        check(lib.ap_device_keys_delete_platform(*_key_options(service, metadata_dir, account, True, True)))


# ---- pin klice relay z DNS TXT (S19 bod 20) ----

def parse_dns_txt_pin(txt: str) -> Record | None:
    """Rozbor textu zaznamu TXT: None (cizi zaznam) nebo Record(service_key, fingerprint|None).
    Poruseny v=ap1 = FormatError, fp nesedi ke key = VerificationFailedError."""
    return call_json(lib.ap_dns_pin_parse_txt, text(txt))["record"]


def is_public_dns_hostname(host: str) -> bool:
    """True pro verejna jmena DNS; False pro lokalni, IP literaly a rezervovane domeny."""
    return bool(lib.ap_dns_is_public_hostname(text(host)))


def parse_doh_pin_response(body: bytes, fqdn: str, source: str) -> Record:
    """Rozbor JSON odpovedi DoH: status, fqdn, service_key, fingerprint, dnssec_authenticated, source, detail.

    TC (uriznuta odpoved) a zaznam bez name/type = 'unavailable'; TXT jen od jmena fqdn nebo cile retezu CNAME.
    """
    return call_json(lib.ap_dns_pin_parse_doh, *data(body), text(fqdn), text(source))


def lookup_dns_pin(host: str, transport: dict | None = None) -> Record:
    """Dotaz na TXT _ap.<host> pres DoH (sit, blokuje). Pro lokalni jmena bez site: status 'skipped_local'."""
    if transport is None:
        return call_json(lib.ap_dns_pin_lookup, text(host), ffi.NULL, 0)
    return call_json(lib.ap_dns_pin_lookup, text(host), *json_argument(transport))
