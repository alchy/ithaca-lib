"""Nizkourovnove rozhrani jadra `ithaca.ap`: klice, otisky, parovani QR/SAS, log, automaty bez I/O a sitove spojeni bez profilu.

@component ap-python
@purpose Tridy HardwareKeys, DeviceKeys, AppEventCatalog, ControlClient, DeviceSession, Connection a SessionConnection a pomocne funkce (otisky, QR/SAS, seznam zarizeni, udalosti logu) nad C API.
@depends -

Dve urovne nad C ABI (`ap_c.h`):
  - `ControlClient`, `DeviceSession`: automaty bez site a hodin (bajty a `now_ms` nosi volajici).
  - `compat`, `Connection`, `SessionConnection`: totez nad skutecnou siti (`wss://`, TLS overovany
    ulozistem systemu, vlastni vlakno a obnova spojeni).

Vychozi verze ridicich zprav je verze 4 (`protocol_versions=[4]`, `require_pairing_commitment=True`).
"""
from __future__ import annotations

import asyncio
from collections.abc import Callable, Mapping, Sequence
from types import TracebackType
from typing import Any

from . import _native
from ._native import BytesLike, Record, call_bytes, call_json, call_text, check, data, ffi, json_argument, lib, text

API_VERSION: int = int(lib.ap_api_version())
# Nejvetsi binarni zprava WebSocketu datove nohy, kterou relay prijme (DeviceSession.take_output(max_bytes)).
MAX_LEG_MESSAGE_SIZE: int = 65536
LIBRARY_PATH = _native.LIBRARY_PATH
HEADER_PATH = _native.HEADER_PATH

__all__ = [
    "API_VERSION",
    "MAX_LEG_MESSAGE_SIZE",
    "LIBRARY_PATH",
    "HEADER_PATH",
    "HardwareKeys",
    "DeviceKeys",
    "p256_der_to_raw64",
    "last_error_info",
    "generate_service_key",
    "service_public_key",
    "fingerprint",
    "fingerprint_text",
    "pairing_code",
    "pairing_commit",
    "verify_pairing_commit",
    "pairing_sas",
    "pairing_qr_text",
    "parse_pairing_qr",
    "verify_pairing_qr",
    "connect_failure_name",
    "describe_device_list",
    "same_device_name",
    "encode_event",
    "AppEventCatalog",
    "relay_line",
    "email_hint",
    "event_catalog",
    "ControlClient",
    "DeviceSession",
    "compat",
    "Connection",
    "SessionConnection",
]


class _Handle:
    """Nepruhledny nativni objekt C API s deterministickym uvolnenim v `free()` a `with` bloku."""

    _free: Callable[[Any], None]

    def __init__(self, pointer: Any) -> None:
        self._pointer: Any = pointer

    @property
    def pointer(self) -> Any:
        if self._pointer is None:
            raise ValueError("object is closed")
        return self._pointer

    def free(self) -> None:
        """Deterministicky uvolni nativni objekt (idempotentni)."""
        if self._pointer is not None:
            type(self)._free(self._pointer)
            self._pointer = None

    def __del__(self) -> None:
        try:
            self.free()
        except Exception:  # pri ukoncovani interpretu uz knihovna nemusi byt
            pass

    def __enter__(self) -> Any:
        return self

    def __exit__(
        self,
        exc_type: type[BaseException] | None,
        exc: BaseException | None,
        tb: TracebackType | None,
    ) -> None:
        self.free()


# --- klice zarizeni ---------------------------------------------------------------------------------

_LIVE_HARDWARE_BINDINGS: dict[int, tuple[Any, Any, Any]] = {}
_NEXT_HARDWARE_TOKEN: int = 0


class _HardwareBinding:
    def __init__(
        self,
        token: int,
        signing_public_key: BytesLike | Callable[[], BytesLike],
        agreement_public_key: BytesLike | Callable[[], BytesLike],
        sign: Callable[[bytes], BytesLike],
        agree: Callable[[bytes], BytesLike],
        key_store_name: str | None,
        delete_keys: Callable[[], Any] | None,
    ) -> None:
        self.token = token
        self.signing_public_key = signing_public_key
        self.agreement_public_key = agreement_public_key
        self.sign = sign
        self.agree = agree
        self.c_store_name = ffi.new("char[]", (key_store_name or "external").encode("utf-8"))
        self.delete_keys = delete_keys


@ffi.callback("int32_t(void*, uint8_t*, size_t)")
def _cb_signing_public_key(user_data: Any, out_key: Any, out_capacity: int) -> int:
    try:
        binding = ffi.from_handle(user_data)
        raw = binding.signing_public_key() if callable(binding.signing_public_key) else binding.signing_public_key
        raw = bytes(raw)
        if len(raw) != out_capacity or out_key == ffi.NULL:
            return int(lib.AP_DEVICE)
        ffi.memmove(out_key, raw, len(raw))
        return int(lib.AP_OK)
    except Exception:
        return int(lib.AP_DEVICE)


@ffi.callback("int32_t(void*, uint8_t*, size_t)")
def _cb_agreement_public_key(user_data: Any, out_key: Any, out_capacity: int) -> int:
    try:
        binding = ffi.from_handle(user_data)
        raw = binding.agreement_public_key() if callable(binding.agreement_public_key) else binding.agreement_public_key
        raw = bytes(raw)
        if len(raw) != out_capacity or out_key == ffi.NULL:
            return int(lib.AP_DEVICE)
        ffi.memmove(out_key, raw, len(raw))
        return int(lib.AP_OK)
    except Exception:
        return int(lib.AP_DEVICE)


@ffi.callback("int32_t(void*, const uint8_t*, size_t, uint8_t*, size_t)")
def _cb_sign(user_data: Any, message_ptr: Any, message_size: int, out_sig: Any, out_capacity: int) -> int:
    try:
        binding = ffi.from_handle(user_data)
        message = bytes(ffi.buffer(message_ptr, message_size)) if message_size else b""
        sig = bytes(binding.sign(message))
        if len(sig) != out_capacity or out_sig == ffi.NULL:
            return int(lib.AP_DEVICE)
        ffi.memmove(out_sig, sig, len(sig))
        return int(lib.AP_OK)
    except Exception:
        return int(lib.AP_DEVICE)


@ffi.callback("int32_t(void*, const uint8_t*, size_t, uint8_t*, size_t)")
def _cb_agree(user_data: Any, peer_ptr: Any, peer_size: int, out_secret: Any, out_capacity: int) -> int:
    try:
        binding = ffi.from_handle(user_data)
        peer = bytes(ffi.buffer(peer_ptr, peer_size)) if peer_size else b""
        secret = bytes(binding.agree(peer))
        if len(secret) != out_capacity or out_secret == ffi.NULL:
            return int(lib.AP_DEVICE)
        ffi.memmove(out_secret, secret, len(secret))
        return int(lib.AP_OK)
    except Exception:
        return int(lib.AP_DEVICE)


@ffi.callback("const char*(void*)")
def _cb_key_store_name(user_data: Any) -> Any:
    try:
        binding = ffi.from_handle(user_data)
        return binding.c_store_name
    except Exception:
        return ffi.NULL


@ffi.callback("void(void*)")
def _cb_destroy(user_data: Any) -> None:
    try:
        binding = ffi.from_handle(user_data)
        _LIVE_HARDWARE_BINDINGS.pop(binding.token, None)
    except Exception:
        pass


@ffi.callback("int32_t(void*)")
def _cb_delete_keys(user_data: Any) -> int:
    try:
        binding = ffi.from_handle(user_data)
        if binding.delete_keys is None:
            return int(lib.AP_UNSUPPORTED)
        res = binding.delete_keys()
        if res is None or res is True:
            return int(lib.AP_OK)
        if res is False:
            return int(lib.AP_DEVICE)
        return int(res)
    except Exception:
        return int(lib.AP_DEVICE)


class HardwareKeys:
    """Cisty Python adapter pro vnejsi nebo hardwarove uloziste klicu zarizeni P-256.

    Spravuje zivotnost CFFI callbacku (`ap_device_keys_callbacks`) automaticky; lze predat do
    `ap.Device(..., hardware_keys=hw)` nebo `DeviceKeys.from_callbacks(hw)`.
    """

    def __init__(
        self,
        signing_public_key: BytesLike | Callable[[], BytesLike],
        agreement_public_key: BytesLike | Callable[[], BytesLike],
        sign: Callable[[bytes], BytesLike],
        agree: Callable[[bytes], BytesLike],
        key_store_name: str = "python_hw",
        delete_keys: Callable[[], Any] | None = None,
    ) -> None:
        if not callable(sign) or not callable(agree):
            raise TypeError("sign and agree must be callables")
        if delete_keys is not None and not callable(delete_keys):
            raise TypeError("delete_keys must be callable or None")
        if not callable(signing_public_key):
            signing_public_key = bytes(signing_public_key)
        if not callable(agreement_public_key):
            agreement_public_key = bytes(agreement_public_key)
        self.signing_public_key = signing_public_key
        self.agreement_public_key = agreement_public_key
        self.sign = sign
        self.agree = agree
        self.key_store_name = key_store_name
        self.delete_keys = delete_keys

    def _make_c_callbacks(self) -> tuple[Any, int]:
        global _NEXT_HARDWARE_TOKEN
        _NEXT_HARDWARE_TOKEN += 1
        token = _NEXT_HARDWARE_TOKEN
        binding = _HardwareBinding(
            token,
            self.signing_public_key,
            self.agreement_public_key,
            self.sign,
            self.agree,
            self.key_store_name,
            self.delete_keys,
        )
        handle = ffi.new_handle(binding)
        c_callbacks = ffi.new("ap_device_keys_callbacks*")
        c_callbacks.signing_public_key = _cb_signing_public_key
        c_callbacks.agreement_public_key = _cb_agreement_public_key
        c_callbacks.sign = _cb_sign
        c_callbacks.agree = _cb_agree
        c_callbacks.key_store_name = _cb_key_store_name
        c_callbacks.user_data = handle
        c_callbacks.destroy = _cb_destroy
        c_callbacks.delete_keys = ffi.NULL if self.delete_keys is None else _cb_delete_keys
        _LIVE_HARDWARE_BINDINGS[token] = (binding, handle, c_callbacks)
        return c_callbacks, token


def _release_hardware_binding(token: int | None) -> None:
    if token is not None:
        _LIVE_HARDWARE_BINDINGS.pop(token, None)


class DeviceKeys(_Handle):
    """Identita zarizeni P-256 (podpisovy a dohodovy klic). Soukrome skalary neopousti nativni knihovnu."""

    _free = staticmethod(lib.ap_device_keys_free)

    @classmethod
    def generate(cls) -> "DeviceKeys":
        """Vygeneruje novou nahodnou softwarovou identitu zarizeni."""
        out = ffi.new("ap_device_keys**")
        check(lib.ap_device_keys_generate(out))
        return cls(out[0])

    @classmethod
    def from_serialized(cls, serialized: BytesLike) -> "DeviceKeys":
        """Obnovi softwarove klice ze 64B serializovaneho tvaru (pouze pro testy a vektory)."""
        out = ffi.new("ap_device_keys**")
        check(lib.ap_device_keys_from_serialized(*data(serialized), out))
        return cls(out[0])

    @classmethod
    def from_callbacks(cls, callbacks: HardwareKeys | Any) -> "DeviceKeys":
        """Vytvori klice nad vnejsim nebo hardwarovym ulozistem (`HardwareKeys` nebo `ap_device_keys_callbacks*`)."""
        out = ffi.new("ap_device_keys**")
        if isinstance(callbacks, HardwareKeys):
            c_callbacks, token = callbacks._make_c_callbacks()
            try:
                check(lib.ap_device_keys_from_callbacks(c_callbacks, out))
            except Exception:
                _release_hardware_binding(token)
                raise
            return cls(out[0])
        check(lib.ap_device_keys_from_callbacks(callbacks, out))
        return cls(out[0])

    def serialize_for_tests(self) -> bytes:
        """Serializovane soukrome klice (64 B) – pouze pro testy a vektory (`UnsupportedError` u HW klicu)."""
        return call_bytes(lib.ap_device_keys_serialize_for_tests, self.pointer)

    def describe(self) -> Record:
        """Verejne udaje identity: `signing_key`, `key_agreement_key`, `device_id`."""
        return call_json(lib.ap_device_keys_describe, self.pointer)

    def describe_for_account(self, realm: str, user_id: str) -> Record:
        """Jako `describe()`, navic podepsany `key_agreement_signature` (`ap-ka/2`) vazany na `(realm, user_id)`."""
        return call_json(lib.ap_device_keys_describe_for_account, self.pointer, text(realm), text(user_id))

    def delete_hardware(self) -> None:
        """Smaze klice ve vnejsim nebo hardwarovem ulozisti (`UnsupportedError` u softwarovych klicu)."""
        check(lib.ap_device_keys_delete_hardware(self.pointer))


def p256_der_to_raw64(der_signature: BytesLike) -> bytes:
    """Prisny prevod podpisu ECDSA-P256 z ASN.1 DER na kanonicky 64B surovy podpis `r || s` (Low-S)."""
    return call_bytes(lib.ap_p256_der_to_raw64, *data(der_signature))


last_error_info = _native.last_error_info


def generate_service_key() -> bytes:
    """Vygeneruje novy soukromy klic sluzby relay X25519 (32 B, tajemstvi)."""
    return call_bytes(lib.ap_service_key_generate)


def service_public_key(private_key: BytesLike) -> bytes:
    """Vypocte verejny klic sluzby X25519 (32 B) ze soukromeho klice."""
    return call_bytes(lib.ap_service_public_key, *data(private_key))


# --- otisky, parovani QR / SAS, seznam zarizeni -----------------------------------------------------

def fingerprint(role: str, key: BytesLike) -> bytes:
    """Otisk klice (32 B). `role`: `'device'` | `'user'` | `'service'`."""
    return call_bytes(lib.ap_fingerprint, text(role), *data(key))


def fingerprint_text(value: BytesLike, form: str = "display") -> str:
    """Formatovany text otisku (`form`: `'hex'` | `'display'` | `'short'`)."""
    return call_text(lib.ap_fingerprint_text, *data(value), text(form))


def pairing_code(signing_key: BytesLike, user_public_key: BytesLike) -> bytes:
    """Parovaci kod (32 B) z podpisoveho klice noveho zarizeni a verejneho klice uctu."""
    return call_bytes(lib.ap_pairing_code, *data(signing_key), *data(user_public_key))


def pairing_commit(signing_key: BytesLike, key_agreement_key: BytesLike, nonce_b: BytesLike) -> bytes:
    """Zavazek noveho zarizeni (32 B) = `SHA-256('ap-pair-commit/1' || signing_key || key_agreement_key || nonce_b)`."""
    return call_bytes(lib.ap_pairing_commit, *data(signing_key), *data(key_agreement_key), *data(nonce_b))


def verify_pairing_commit(
    commit: BytesLike,
    signing_key: BytesLike,
    key_agreement_key: BytesLike,
    nonce_b: BytesLike,
) -> None:
    """Overi odhalene `nonce_b` proti zavazku (`VerificationFailedError` pri nesouladu)."""
    check(
        lib.ap_pairing_verify_commit(
            *data(commit), *data(signing_key), *data(key_agreement_key), *data(nonce_b)
        )
    )


def pairing_sas(
    pairing_id: BytesLike,
    signing_key: BytesLike,
    key_agreement_key: BytesLike,
    user_public_key: BytesLike,
    nonce_a: BytesLike,
    nonce_b: BytesLike,
) -> str:
    """Kratky 6mistny overovaci kod (`'042917'`). K zobrazeni uzivateli, nikdy do logu."""
    params = {
        "pairing_id": pairing_id,
        "signing_key": signing_key,
        "key_agreement_key": key_agreement_key,
        "user_public_key": user_public_key,
        "nonce_a": nonce_a,
        "nonce_b": nonce_b,
    }
    return call_text(lib.ap_pairing_sas, *json_argument(params))


def _qr_params(
    pairing_id: BytesLike,
    signing_key: BytesLike,
    key_agreement_key: BytesLike,
    user_public_key: BytesLike,
    commit: BytesLike,
) -> dict[str, BytesLike]:
    return {
        "pairing_id": pairing_id,
        "signing_key": signing_key,
        "key_agreement_key": key_agreement_key,
        "user_public_key": user_public_key,
        "commit": commit,
    }


def pairing_qr_text(
    pairing_id: BytesLike,
    signing_key: BytesLike,
    key_agreement_key: BytesLike,
    user_public_key: BytesLike,
    commit: BytesLike,
) -> str:
    """Text QR noveho zarizeni `'AP-PAIR:1:<32 HEX pairing_id>:<64 HEX tag>'` (107 znaku, bez tajemstvi)."""
    return call_text(
        lib.ap_pairing_qr_text,
        *json_argument(_qr_params(pairing_id, signing_key, key_agreement_key, user_public_key, commit)),
    )


def parse_pairing_qr(qr_text: str) -> Record:
    """Prisne rozebere text QR na `Record(version, pairing_id, tag)` (`FormatError` / `UnsupportedError`)."""
    return call_json(lib.ap_pairing_qr_parse, text(qr_text))


def verify_pairing_qr(
    qr_text: str,
    pairing_id: BytesLike,
    signing_key: BytesLike,
    key_agreement_key: BytesLike,
    user_public_key: BytesLike,
    commit: BytesLike,
) -> None:
    """Overi text QR proti zadosti (`VerificationFailedError` = podvrh; `InvalidArgumentError` = jina zadost)."""
    check(
        lib.ap_pairing_qr_verify(
            text(qr_text),
            *json_argument(_qr_params(pairing_id, signing_key, key_agreement_key, user_public_key, commit)),
        )
    )


def connect_failure_name(code: int) -> str:
    """Textove jmeno typovaneho duvodu selhani `connect_to` (`'peer_offline'`, `'throttled'`, ...)."""
    return ffi.string(lib.ap_connect_failure_name(code)).decode("ascii")


def describe_device_list(signed_device_list: BytesLike) -> Record:
    """Rozebere podepsany seznam zarizeni BEZ overeni podpisu (pouze ke cteni a diagnostice)."""
    return call_json(lib.ap_device_list_describe, *data(signed_device_list))


def same_device_name(a: str, b: str) -> bool:
    """`True`, pokud `a` a `b` predstavuji stejne jmeno zarizeni podle pravidla nahrazeni seznamu."""
    out = ffi.new("int32_t*")
    check(lib.ap_same_device_name(text(a), text(b), out))
    return bool(out[0])


# --- deterministicky log ----------------------------------------------------------------------------

def encode_event(event: str, fields: Mapping[str, Any]) -> Record:
    """Zakoduje udalost katalogu protokolu do `Record(channel, level, message)`."""
    return call_json(lib.ap_event_encode, text(event), *json_argument(dict(fields)))


class AppEventCatalog(_Handle):
    """Vlastni katalog udalosti aplikace nad stejnym koderem jako katalog protokolu (`channel` mimo `'ap.*'`)."""

    _free = staticmethod(lib.ap_app_catalog_free)

    def __init__(self, catalog: Mapping[str, Any]) -> None:
        out = ffi.new("ap_app_catalog**")
        check(lib.ap_app_catalog_create(*json_argument(dict(catalog)), out))
        super().__init__(out[0])

    def encode(self, event: str, fields: Mapping[str, Any]) -> Record:
        """Zakoduje udalost aplikacniho katalogu do `Record(channel, level, message)`."""
        return call_json(lib.ap_app_catalog_encode, self.pointer, text(event), *json_argument(dict(fields)))


def relay_line(timestamp_us: int, level: str, channel: str, message: str) -> str:
    """Sestavi radek logu relay (JSON na jednom radku vcetne LF)."""
    return call_text(lib.ap_relay_line, timestamp_us, text(level), text(channel), text(message))


def email_hint(email: str) -> str:
    """Zkraceny e-mail pro logovani (`'tomas@firma.cz'` -> `'t***@firma.cz'`)."""
    return call_text(lib.ap_email_hint, text(email))


def event_catalog() -> list[Record]:
    """Kompletni katalog udalosti protokolu (`event`, `level`, `channel`, `fields`)."""
    return call_json(lib.ap_event_catalog)


# --- automat zarizeni bez I/O -----------------------------------------------------------------------

class ControlClient(_Handle):
    """Ridici spojeni na strane zarizeni (L2 + L4 + L5) bez site a hodin.

    Vychozi konfigurace pouziva `protocol_versions=[4]` a `require_pairing_commitment=True`.
    """

    _free = staticmethod(lib.ap_client_free)

    def __init__(self, config: Mapping[str, Any], keys: DeviceKeys, now_ms: int) -> None:
        out = ffi.new("ap_client**")
        check(lib.ap_client_create(*json_argument(dict(config)), keys.pointer, now_ms, out))
        super().__init__(out[0])
        self._keys = keys   # klice musi prezit automat

    def receive(self, received: BytesLike, now_ms: int) -> None:
        check(lib.ap_client_receive(self.pointer, *data(received), now_ms))

    def take_output(self) -> bytes:
        return call_bytes(lib.ap_client_take_output, self.pointer)

    def tick(self, now_ms: int) -> None:
        check(lib.ap_client_tick(self.pointer, now_ms))

    def next_wake_ms(self) -> int:
        out = ffi.new("uint64_t*")
        check(lib.ap_client_next_wake_ms(self.pointer, out))
        return int(out[0])

    def transport_closed(self, reason: str = "network", now_ms: int | None = None) -> None:
        """Oznami konec transportu (`reason`: `'peer'` | `'network'` | `'protocol'`)."""
        if now_ms is None:
            check(lib.ap_client_transport_closed(self.pointer, text(reason)))
        else:
            check(lib.ap_client_transport_closed_at(self.pointer, text(reason), now_ms))

    def close(self, now_ms: int | None = None) -> None:
        """Posle `bye` (`shutdown`) a zavre automat."""
        if now_ms is None:
            check(lib.ap_client_close(self.pointer))
        else:
            check(lib.ap_client_close_at(self.pointer, now_ms))

    def take_events(self) -> list[Record]:
        return call_json(lib.ap_client_take_events, self.pointer)

    def take_log(self) -> list[Record]:
        return call_json(lib.ap_client_take_log, self.pointer)

    def take_wire_messages(self) -> list[Record]:
        return call_json(lib.ap_client_take_wire_messages, self.pointer)

    def state(self) -> Record:
        return call_json(lib.ap_client_state, self.pointer)

    def push_random(self, random: BytesLike) -> None:
        check(lib.ap_client_push_random(self.pointer, *data(random)))

    def start_registration(self, email: str, now_ms: int) -> None:
        check(lib.ap_client_start_registration(self.pointer, text(email), now_ms))

    def confirm_registration(self, totp_code: str, now_ms: int) -> None:
        check(lib.ap_client_confirm_registration(self.pointer, text(totp_code), now_ms))

    def cancel_registration(self, now_ms: int) -> None:
        check(lib.ap_client_cancel_registration(self.pointer, now_ms))

    def start_device_add(self, email: str, now_ms: int) -> None:
        check(lib.ap_client_start_device_add(self.pointer, text(email), now_ms))

    def confirm_device_add(self, totp_code: str, now_ms: int) -> None:
        check(lib.ap_client_confirm_device_add(self.pointer, text(totp_code), now_ms))

    def confirm_pairing_code(self, now_ms: int) -> None:
        check(lib.ap_client_confirm_pairing_code(self.pointer, now_ms))

    def discard_device_add(self, now_ms: int | None = None) -> None:
        if now_ms is None:
            check(lib.ap_client_discard_device_add(self.pointer))
        else:
            check(lib.ap_client_discard_device_add_at(self.pointer, now_ms))

    def claim_device_add(self, pairing_id: BytesLike, now_ms: int) -> None:
        check(lib.ap_client_claim_device_add(self.pointer, *data(pairing_id), now_ms))

    def verify_pairing_qr(self, pairing_id: BytesLike, qr_text: str, now_ms: int) -> None:
        check(lib.ap_client_verify_pairing_qr(self.pointer, *data(pairing_id), text(qr_text), now_ms))

    def confirm_pairing_sas(self, pairing_id: BytesLike, now_ms: int) -> None:
        check(lib.ap_client_confirm_pairing_sas(self.pointer, *data(pairing_id), now_ms))

    def approve_device_add(self, pairing_id: BytesLike, now_ms: int) -> None:
        check(lib.ap_client_approve_device_add(self.pointer, *data(pairing_id), now_ms))

    def reject_device_add(self, pairing_id: BytesLike, now_ms: int) -> None:
        check(lib.ap_client_reject_device_add(self.pointer, *data(pairing_id), now_ms))

    def connect(self, target_device_id: BytesLike, application: str, now_ms: int) -> None:
        check(lib.ap_client_connect(self.pointer, *data(target_device_id), text(application), now_ms))

    def send_hello(self, now_ms: int) -> None:
        check(lib.ap_client_send_hello(self.pointer, now_ms))

    def open_session(self, event: Mapping[str, Any], now_ms: int) -> "DeviceSession":
        """Zalozi `DeviceSession` z udalosti `connect_accepted` nebo `incoming_session_received`."""
        out = ffi.new("ap_session**")
        check(lib.ap_client_open_session(self.pointer, *json_argument(dict(event)), now_ms, out))
        return DeviceSession._adopt(out[0], self._keys)

    def revoke_device(self, device_id: BytesLike, now_ms: int) -> None:
        check(lib.ap_client_revoke_device(self.pointer, *data(device_id), now_ms))

    def rename_device(self, device_id: BytesLike, name: str, now_ms: int) -> None:
        check(lib.ap_client_rename_device(self.pointer, *data(device_id), text(name), now_ms))

    def set_own_device_name(self, name: str, now_ms: int) -> None:
        check(lib.ap_client_set_own_device_name(self.pointer, text(name), now_ms))

    def accept_peer_device_list(self, signed_device_list: BytesLike, now_ms: int) -> None:
        check(lib.ap_client_accept_peer_device_list(self.pointer, *data(signed_device_list), now_ms))

    def register_push(self, platform: str, token: str, now_ms: int) -> None:
        check(lib.ap_client_register_push(self.pointer, text(platform), text(token), now_ms))

    def unregister_push(self, now_ms: int) -> None:
        check(lib.ap_client_unregister_push(self.pointer, now_ms))

    def mailbox_put(self, target_device_id: BytesLike, box: BytesLike, expires_in: int, now_ms: int) -> None:
        check(lib.ap_client_mailbox_put(self.pointer, *data(target_device_id), *data(box), expires_in, now_ms))

    def mailbox_fetch(self, max_items: int, now_ms: int) -> None:
        check(lib.ap_client_mailbox_fetch(self.pointer, max_items, now_ms))

    def mailbox_ack(self, item_ids: Sequence[BytesLike], now_ms: int) -> None:
        check(lib.ap_client_mailbox_ack(self.pointer, *data(b"".join(bytes(i) for i in item_ids)), now_ms))


# --- relace mezi zarizenimi bez I/O -----------------------------------------------------------------

class DeviceSession(_Handle):
    """Relace mezi dvema zarizenimi nad datovou nohou (token nohy + ap obal) bez site a hodin."""

    _free = staticmethod(lib.ap_session_free)

    def __init__(self, config: Mapping[str, Any], keys: DeviceKeys, now_ms: int) -> None:
        out = ffi.new("ap_session**")
        check(lib.ap_session_create(*json_argument(dict(config)), keys.pointer, now_ms, out))
        super().__init__(out[0])
        self._keys = keys

    @classmethod
    def _adopt(cls, pointer: Any, keys: DeviceKeys) -> "DeviceSession":
        session = cls.__new__(cls)
        _Handle.__init__(session, pointer)
        session._keys = keys
        return session

    def receive(self, received: BytesLike, now_ms: int) -> None:
        check(lib.ap_session_receive(self.pointer, *data(received), now_ms))

    def take_output(self, max_bytes: int = 0) -> bytes:
        """Bajty do datove nohy (`max_bytes > 0` omezi velikost ramce, napr. `MAX_LEG_MESSAGE_SIZE`)."""
        if max_bytes:
            return call_bytes(lib.ap_session_take_output_limited, self.pointer, max_bytes)
        return call_bytes(lib.ap_session_take_output, self.pointer)

    def tick(self, now_ms: int) -> None:
        check(lib.ap_session_tick(self.pointer, now_ms))

    def next_wake_ms(self) -> int:
        out = ffi.new("uint64_t*")
        check(lib.ap_session_next_wake_ms(self.pointer, out))
        return int(out[0])

    def transport_closed(self, reason: str = "network", now_ms: int | None = None) -> None:
        if now_ms is None:
            check(lib.ap_session_transport_closed(self.pointer, text(reason)))
        else:
            check(lib.ap_session_transport_closed_at(self.pointer, text(reason), now_ms))

    def send(self, payload: BytesLike) -> None:
        check(lib.ap_session_send(self.pointer, *data(payload)))

    def take_received(self) -> bytes:
        return call_bytes(lib.ap_session_take_received, self.pointer)

    def close(self, now_ms: int | None = None) -> None:
        if now_ms is None:
            check(lib.ap_session_close(self.pointer))
        else:
            check(lib.ap_session_close_at(self.pointer, now_ms))

    def take_events(self) -> list[Record]:
        return call_json(lib.ap_session_take_events, self.pointer)

    def take_log(self) -> list[Record]:
        return call_json(lib.ap_session_take_log, self.pointer)

    def state(self) -> Record:
        return call_json(lib.ap_session_state, self.pointer)

    def push_random(self, random: BytesLike) -> None:
        check(lib.ap_session_push_random(self.pointer, *data(random)))


# --- sitova vrstva bez profilu: compat, Connection, SessionConnection -------------------------------

def _optional_json(value: Mapping[str, Any] | None) -> tuple[Any, int]:
    return (ffi.NULL, 0) if value is None else json_argument(dict(value))


def compat(relay: str, client_version: str, transport: Mapping[str, Any] | None = None) -> Record:
    """`GET https://<relay>/ap/v1/compat` -> `Record(compatible, relay_version, minimum_client_version, service_key)`."""
    return call_json(lib.ap_relay_compat, text(relay), text(client_version), *_optional_json(transport))


class Connection(_Handle):
    """Ridici spojeni zarizeni nad skutecnou siti (`wss://<relay>/ap/v1/control`) bez profilu na disku.

    Vychozi konfigurace pouziva `protocol_versions=[4]` a `require_pairing_commitment=True`.
    """

    _free = staticmethod(lib.ap_connection_free)

    def __init__(self, config: Mapping[str, Any], keys: DeviceKeys) -> None:
        out = ffi.new("ap_connection**")
        check(lib.ap_connection_open(*json_argument(dict(config)), keys.pointer, out))
        super().__init__(out[0])
        self._keys = keys

    def wait_events(self, timeout_ms: int = 0) -> list[Record]:
        return call_json(lib.ap_connection_wait_events, self.pointer, timeout_ms)

    async def wait_events_async(self, timeout_ms: int = 1000) -> list[Record]:
        return await asyncio.to_thread(self.wait_events, timeout_ms)

    def take_log(self) -> list[Record]:
        return call_json(lib.ap_connection_take_log, self.pointer)

    def state(self) -> Record:
        return call_json(lib.ap_connection_state, self.pointer)

    def reconnect_now(self) -> None:
        check(lib.ap_connection_reconnect_now(self.pointer))

    def close(self) -> None:
        check(lib.ap_connection_close(self.pointer))

    def start_registration(self, email: str) -> None:
        check(lib.ap_connection_start_registration(self.pointer, text(email)))

    def confirm_registration(self, totp_code: str) -> None:
        check(lib.ap_connection_confirm_registration(self.pointer, text(totp_code)))

    def cancel_registration(self) -> None:
        check(lib.ap_connection_cancel_registration(self.pointer))

    def start_device_add(self, email: str) -> None:
        check(lib.ap_connection_start_device_add(self.pointer, text(email)))

    def confirm_device_add(self, totp_code: str) -> None:
        check(lib.ap_connection_confirm_device_add(self.pointer, text(totp_code)))

    def confirm_pairing_code(self) -> None:
        check(lib.ap_connection_confirm_pairing_code(self.pointer))

    def discard_device_add(self) -> None:
        check(lib.ap_connection_discard_device_add(self.pointer))

    def claim_device_add(self, pairing_id: BytesLike) -> None:
        check(lib.ap_connection_claim_device_add(self.pointer, *data(pairing_id)))

    def verify_pairing_qr(self, pairing_id: BytesLike, qr_text: str) -> None:
        check(lib.ap_connection_verify_pairing_qr(self.pointer, *data(pairing_id), text(qr_text)))

    def confirm_pairing_sas(self, pairing_id: BytesLike) -> None:
        check(lib.ap_connection_confirm_pairing_sas(self.pointer, *data(pairing_id)))

    def approve_device_add(self, pairing_id: BytesLike) -> None:
        check(lib.ap_connection_approve_device_add(self.pointer, *data(pairing_id)))

    def reject_device_add(self, pairing_id: BytesLike) -> None:
        check(lib.ap_connection_reject_device_add(self.pointer, *data(pairing_id)))

    def connect(self, target_device_id: BytesLike, application: str) -> None:
        check(lib.ap_connection_connect(self.pointer, *data(target_device_id), text(application)))

    def send_hello(self) -> None:
        check(lib.ap_connection_send_hello(self.pointer))

    def accept_peer_device_list(self, signed_device_list: BytesLike) -> None:
        check(lib.ap_connection_accept_peer_device_list(self.pointer, *data(signed_device_list)))

    def revoke_device(self, device_id: BytesLike) -> None:
        check(lib.ap_connection_revoke_device(self.pointer, *data(device_id)))

    def rename_device(self, device_id: BytesLike, name: str) -> None:
        check(lib.ap_connection_rename_device(self.pointer, *data(device_id), text(name)))

    def set_own_device_name(self, name: str) -> None:
        check(lib.ap_connection_set_own_device_name(self.pointer, text(name)))

    def register_push(self, platform: str, token: str) -> None:
        check(lib.ap_connection_register_push(self.pointer, text(platform), text(token)))

    def unregister_push(self) -> None:
        check(lib.ap_connection_unregister_push(self.pointer))

    def mailbox_put(self, target_device_id: BytesLike, box: BytesLike, expires_in: int = 604_800) -> None:
        check(lib.ap_connection_mailbox_put(self.pointer, *data(target_device_id), *data(box), expires_in))

    def mailbox_fetch(self, max_items: int = 64) -> None:
        check(lib.ap_connection_mailbox_fetch(self.pointer, max_items))

    def mailbox_ack(self, item_ids: Sequence[BytesLike]) -> None:
        check(lib.ap_connection_mailbox_ack(self.pointer, *data(b"".join(bytes(i) for i in item_ids))))

    def open_session(self, event: Mapping[str, Any]) -> "SessionConnection":
        """Otevre relaci nad datovou nohou z udalosti `connect_accepted` nebo `incoming_session_received`."""
        out = ffi.new("ap_session_connection**")
        check(lib.ap_connection_open_session(self.pointer, *json_argument(dict(event)), out))
        return SessionConnection(out[0], self._keys)


class SessionConnection(_Handle):
    """Relace mezi dvema zarizenimi nad skutecnou datovou nohou (`wss://<relay>/ap/v1/leg/<uzel>`)."""

    _free = staticmethod(lib.ap_session_connection_free)

    def __init__(self, pointer: Any, keys: DeviceKeys) -> None:
        super().__init__(pointer)
        self._keys = keys

    def wait(self, timeout_ms: int = 0) -> tuple[list[Record], bytes]:
        """Vrati `(udalosti, data)` nejdele do `timeout_ms` (po `wake()` je posledni udalost `{'event': 'woken'}`)."""
        events = ffi.new("ap_buffer*")
        received = ffi.new("ap_buffer*")
        check(lib.ap_session_connection_wait(self.pointer, timeout_ms, events, received))
        return _native.decode(_native.json.loads(_native.take(events).decode("utf-8"))), _native.take(received)

    async def wait_async(self, timeout_ms: int = 1000) -> tuple[list[Record], bytes]:
        return await asyncio.to_thread(self.wait, timeout_ms)

    def send(self, payload: BytesLike) -> None:
        check(lib.ap_session_connection_send(self.pointer, *data(payload)))

    async def send_async(self, payload: BytesLike) -> None:
        await asyncio.to_thread(self.send, payload)

    def state(self) -> Record:
        return call_json(lib.ap_session_connection_state, self.pointer)

    def take_log(self) -> list[Record]:
        return call_json(lib.ap_session_connection_take_log, self.pointer)

    def close(self) -> None:
        check(lib.ap_session_connection_close(self.pointer))

    def wake(self) -> None:
        check(lib.ap_session_connection_wake(self.pointer))
