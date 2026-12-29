"""Tenka vrstva nad C API jadra ap: klice, otisky, log, automat zarizeni a spojeni nad siti.

@component ap-python
@purpose Tridy DeviceKeys, ControlClient a DeviceSession (bez site), Connection a SessionConnection (nad siti), funkce compat a pomocne funkce (otisky, parovaci kod, seznam zarizeni, udalosti logu) nad C API.
@depends -

Zadna logika protokolu: kazda metoda je jedno volani funkce z ap_c.h. Strukturovane hodnoty
jsou slovniky (Record) s bajty jako `bytes`; chyby jsou vyjimky ApError.

Dve urovne:
  ControlClient, DeviceSession    automaty bez site a hodin (bajty a cas nosi volajici) - testy, relay
  compat, Connection, SessionConnection
                                  totez nad skutecnou siti: knihovna sama otevre wss:// na relay
                                  (TLS s overenim certifikatu, WebSocket), vede spojeni ve vlastnim
                                  vlakne a po vypadku se pripojuje znovu; udalosti se ctou s cekanim
"""
from __future__ import annotations

import asyncio

from . import _native
from ._native import Record, call_bytes, call_json, call_text, check, data, ffi, json_argument, lib, text

API_VERSION = int(lib.ap_api_version())
# Nejvetsi zprava WebSocketu datove nohy, kterou relay prijme (DeviceSession.take_output(max_bytes)).
MAX_LEG_MESSAGE_SIZE = 65536


class _Handle:
    """Nepruhledny objekt knihovny; uvolni se v close() nebo pri zaniku."""

    _free = None

    def __init__(self, pointer):
        self._pointer = pointer

    @property
    def pointer(self):
        if self._pointer is None:
            raise ValueError("object is closed")
        return self._pointer

    def free(self) -> None:
        if self._pointer is not None:
            type(self)._free(self._pointer)
            self._pointer = None

    def __del__(self):
        try:
            self.free()
        except Exception:  # pri ukoncovani interpretu uz knihovna nemusi byt
            pass

    def __enter__(self):
        return self

    def __exit__(self, *unused):
        self.free()


# --- klice ------------------------------------------------------------------------------------------

_LIVE_HARDWARE_BINDINGS: dict[int, tuple] = {}
_NEXT_HARDWARE_TOKEN = 0


class _HardwareBinding:
    def __init__(self, token: int, signing_public_key, agreement_public_key, sign, agree,
                 key_store_name: str | None, delete_keys):
        self.token = token
        self.signing_public_key = signing_public_key
        self.agreement_public_key = agreement_public_key
        self.sign = sign
        self.agree = agree
        self.c_store_name = ffi.new("char[]", (key_store_name or "external").encode("utf-8"))
        self.delete_keys = delete_keys


@ffi.callback("int32_t(void*, uint8_t*, size_t)")
def _cb_signing_public_key(user_data, out_key, out_capacity):
    try:
        binding = ffi.from_handle(user_data)
        raw = binding.signing_public_key() if callable(binding.signing_public_key) else binding.signing_public_key
        raw = bytes(raw)
        if len(raw) != out_capacity or out_key == ffi.NULL:
            return lib.AP_DEVICE
        ffi.memmove(out_key, raw, len(raw))
        return lib.AP_OK
    except Exception:
        return lib.AP_DEVICE


@ffi.callback("int32_t(void*, uint8_t*, size_t)")
def _cb_agreement_public_key(user_data, out_key, out_capacity):
    try:
        binding = ffi.from_handle(user_data)
        raw = binding.agreement_public_key() if callable(binding.agreement_public_key) else binding.agreement_public_key
        raw = bytes(raw)
        if len(raw) != out_capacity or out_key == ffi.NULL:
            return lib.AP_DEVICE
        ffi.memmove(out_key, raw, len(raw))
        return lib.AP_OK
    except Exception:
        return lib.AP_DEVICE


@ffi.callback("int32_t(void*, const uint8_t*, size_t, uint8_t*, size_t)")
def _cb_sign(user_data, message_ptr, message_size, out_sig, out_capacity):
    try:
        binding = ffi.from_handle(user_data)
        message = bytes(ffi.buffer(message_ptr, message_size)) if message_size else b""
        sig = bytes(binding.sign(message))
        if len(sig) != out_capacity or out_sig == ffi.NULL:
            return lib.AP_DEVICE
        ffi.memmove(out_sig, sig, len(sig))
        return lib.AP_OK
    except Exception:
        return lib.AP_DEVICE


@ffi.callback("int32_t(void*, const uint8_t*, size_t, uint8_t*, size_t)")
def _cb_agree(user_data, peer_ptr, peer_size, out_secret, out_capacity):
    try:
        binding = ffi.from_handle(user_data)
        peer = bytes(ffi.buffer(peer_ptr, peer_size)) if peer_size else b""
        secret = bytes(binding.agree(peer))
        if len(secret) != out_capacity or out_secret == ffi.NULL:
            return lib.AP_DEVICE
        ffi.memmove(out_secret, secret, len(secret))
        return lib.AP_OK
    except Exception:
        return lib.AP_DEVICE


@ffi.callback("const char*(void*)")
def _cb_key_store_name(user_data):
    try:
        binding = ffi.from_handle(user_data)
        return binding.c_store_name
    except Exception:
        return ffi.NULL


@ffi.callback("void(void*)")
def _cb_destroy(user_data):
    try:
        binding = ffi.from_handle(user_data)
        _LIVE_HARDWARE_BINDINGS.pop(binding.token, None)
    except Exception:
        pass


@ffi.callback("int32_t(void*)")
def _cb_delete_keys(user_data):
    try:
        binding = ffi.from_handle(user_data)
        if binding.delete_keys is None:
            return lib.AP_UNSUPPORTED
        res = binding.delete_keys()
        if res is None or res is True:
            return lib.AP_OK
        if res is False:
            return lib.AP_DEVICE
        return int(res)
    except Exception:
        return lib.AP_DEVICE


class HardwareKeys:
    """Cisty Python adapter pro vnejsi / hardwarove uloziste klicu zarizeni P-256.

    Obaluje CFFI callbacky (ap_device_keys_callbacks) s automatickou spravou zivotnosti bez nutnosti
    psat surove ffi.callback. Lze predat do ap.Device(..., hardware_keys=hw) nebo DeviceKeys.from_callbacks(hw).
    """

    def __init__(self, signing_public_key, agreement_public_key, sign, agree,
                 key_store_name: str = "python_hw", delete_keys=None):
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

    def _make_c_callbacks(self) -> tuple:
        global _NEXT_HARDWARE_TOKEN
        _NEXT_HARDWARE_TOKEN += 1
        token = _NEXT_HARDWARE_TOKEN
        binding = _HardwareBinding(token, self.signing_public_key, self.agreement_public_key,
                                   self.sign, self.agree, self.key_store_name, self.delete_keys)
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
    """Softwarove i vnejsi/hardwarove klice zarizeni (podpisovy a dohodovy klic). Soukrome casti neopousti knihovnu,
    krome serialize_for_tests()."""

    _free = staticmethod(lib.ap_device_keys_free)

    @classmethod
    def generate(cls) -> "DeviceKeys":
        out = ffi.new("ap_device_keys**")
        check(lib.ap_device_keys_generate(out))
        return cls(out[0])

    @classmethod
    def from_serialized(cls, serialized: bytes) -> "DeviceKeys":
        out = ffi.new("ap_device_keys**")
        check(lib.ap_device_keys_from_serialized(*data(serialized), out))
        return cls(out[0])

    @classmethod
    def from_callbacks(cls, callbacks) -> "DeviceKeys":
        """Vnejsi / hardwarove klice zarizeni pres HardwareKeys nebo C vtable ap_device_keys_callbacks."""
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
        """Soukrome klice v bajtech - jen pro testy a vektory."""
        return call_bytes(lib.ap_device_keys_serialize_for_tests, self.pointer)

    def describe(self) -> Record:
        """signing_key, key_agreement_key, device_id (od 10800 bez key_agreement_signature: viz describe_for_account)."""
        return call_json(lib.ap_device_keys_describe, self.pointer)

    def describe_for_account(self, realm: str, user_id: str) -> Record:
        """Jako describe, ale key_agreement_signature je ap-ka/2 vazany na ucet (od 10700).

        realm: [a-z][a-z0-9-]{0,31}; user_id: "u_" + 32 hex malymi. InvalidArgumentError = realm nebo user_id.
        """
        return call_json(lib.ap_device_keys_describe_for_account, self.pointer, text(realm), text(user_id))

    def delete_hardware(self) -> None:
        """Smaze klice ulozene ve vnejsim/HW ulozisti (u softwarovych klicu vyvola ApError / Unsupported)."""
        check(lib.ap_device_keys_delete_hardware(self.pointer))


def p256_der_to_raw64(der_signature: bytes) -> bytes:
    """Prisny prevod podpisu ECDSA-P256 z ASN.1 DER na kanonicky 64B surovy podpis r || s (Low-S)."""
    return call_bytes(lib.ap_p256_der_to_raw64, *data(der_signature))


last_error_info = _native.last_error_info


def generate_service_key() -> bytes:
    """Novy soukromy klic sluzby relay (32 B, tajemstvi)."""
    return call_bytes(lib.ap_service_key_generate)


def service_public_key(private_key: bytes) -> bytes:
    return call_bytes(lib.ap_service_public_key, *data(private_key))


# --- otisky, parovaci kod, seznam zarizeni -----------------------------------------------------------

def fingerprint(role: str, key: bytes) -> bytes:
    """Otisk klice (32 B). role: "device" | "user" | "service"."""
    return call_bytes(lib.ap_fingerprint, text(role), *data(key))


def fingerprint_text(value: bytes, form: str = "display") -> str:
    """Otisk jako text. form: "hex" | "display" | "short"."""
    return call_text(lib.ap_fingerprint_text, *data(value), text(form))


def pairing_code(signing_key: bytes, user_public_key: bytes) -> bytes:
    return call_bytes(lib.ap_pairing_code, *data(signing_key), *data(user_public_key))


# --- parovani se zavazkem (verze 2; docs/ap/pairing.md) ---------------------------------------------

def pairing_commit(signing_key: bytes, key_agreement_key: bytes, nonce_b: bytes) -> bytes:
    """Zavazek noveho zarizeni (32 B) = SHA-256("ap-pair-commit/1" || signing_key || key_agreement_key || nonce_b)."""
    return call_bytes(lib.ap_pairing_commit, *data(signing_key), *data(key_agreement_key), *data(nonce_b))


def verify_pairing_commit(commit: bytes, signing_key: bytes, key_agreement_key: bytes, nonce_b: bytes) -> None:
    """Overi odhalene nonce_b proti zavazku. VerificationFailedError = nesedi (mozny podvrh relay)."""
    check(lib.ap_pairing_verify_commit(*data(commit), *data(signing_key), *data(key_agreement_key), *data(nonce_b)))


def pairing_sas(pairing_id: bytes, signing_key: bytes, key_agreement_key: bytes, user_public_key: bytes,
                nonce_a: bytes, nonce_b: bytes) -> str:
    """Kratky overovaci kod: 6 cislic jako text ("042917"). K zobrazeni, nikdy do logu."""
    params = {"pairing_id": pairing_id, "signing_key": signing_key, "key_agreement_key": key_agreement_key,
              "user_public_key": user_public_key, "nonce_a": nonce_a, "nonce_b": nonce_b}
    return call_text(lib.ap_pairing_sas, *json_argument(params))


def _qr_params(pairing_id, signing_key, key_agreement_key, user_public_key, commit) -> dict:
    return {"pairing_id": pairing_id, "signing_key": signing_key, "key_agreement_key": key_agreement_key,
            "user_public_key": user_public_key, "commit": commit}


def pairing_qr_text(pairing_id: bytes, signing_key: bytes, key_agreement_key: bytes, user_public_key: bytes,
                    commit: bytes) -> str:
    """Text QR noveho zarizeni "AP-PAIR:1:<32 HEX pairing_id>:<64 HEX tag>" (107 znaku, nic tajneho)."""
    return call_text(lib.ap_pairing_qr_text,
                     *json_argument(_qr_params(pairing_id, signing_key, key_agreement_key, user_public_key, commit)))


def parse_pairing_qr(qr_text: str) -> Record:
    """Prisne rozebere text QR: Record(version, pairing_id: bytes, tag: bytes). FormatError / ApError(Unsupported)."""
    return call_json(lib.ap_pairing_qr_parse, text(qr_text))


def verify_pairing_qr(qr_text: str, pairing_id: bytes, signing_key: bytes, key_agreement_key: bytes,
                      user_public_key: bytes, commit: bytes) -> None:
    """Overi QR proti zadosti. VerificationFailedError = klice nesedi (podvrh); InvalidArgumentError = QR jine
    zadosti; FormatError = neni to QR parovani; ApError (Unsupported) = jina verze."""
    check(lib.ap_pairing_qr_verify(text(qr_text), *json_argument(
        _qr_params(pairing_id, signing_key, key_agreement_key, user_public_key, commit))))


def connect_failure_name(code: int) -> str:
    """Jmeno typovaneho duvodu z ap_device_connect_to_failure ("peer_offline")."""
    return ffi.string(lib.ap_connect_failure_name(code)).decode("ascii")


def describe_device_list(signed_device_list: bytes) -> Record:
    """Obsah podepsaneho seznamu zarizeni BEZ overeni podpisu (jen ke cteni a zobrazeni)."""
    return call_json(lib.ap_device_list_describe, *data(signed_device_list))


def same_device_name(a: str, b: str) -> bool:
    """True, kdyz a a b jsou stejne jmeno zarizeni podle pravidla nahrazeni seznamu (od 10600).

    Velikost pismen ASCII, Latin-1 a Latin Extended-A se nerozlisuje ("Office-PC" == "office-pc"),
    ostatni znaky presne. Chyba ApError(InvalidArgument): neplatne UTF-8 (napr. osamely surrogate).
    """
    out = ffi.new("int32_t*")
    check(lib.ap_same_device_name(text(a), text(b), out))
    return bool(out[0])


# --- log --------------------------------------------------------------------------------------------

def encode_event(event: str, fields: dict) -> Record:
    """Zaznam logu podle katalogu: channel, level, message. Neznama udalost nebo pole = vyjimka."""
    return call_json(lib.ap_event_encode, text(event), *json_argument(fields))


class AppEventCatalog(_Handle):
    """Katalog udalosti aplikace: stejny koder a bajtove stejna zprava jako katalog protokolu.

    `catalog` = {"enums": {"<jmeno>": ["hodnota", ...]}, "events": [{"event", "level", "channel",
    "fields": [{"name", "type"}]}]}; type = text, integer, seconds, boolean, id16, id32, fingerprint
    nebo "enum:<jmeno>"; kanal mimo "ap.*". Vadny katalog = InvalidArgumentError. Lze pouzit ve `with`.
    """

    _free = staticmethod(lambda pointer: lib.ap_app_catalog_free(pointer))

    def __init__(self, catalog: dict):
        out = ffi.new("ap_app_catalog**")
        check(lib.ap_app_catalog_create(*json_argument(catalog), out))
        super().__init__(out[0])

    def encode(self, event: str, fields: dict) -> Record:
        """Zaznam logu: channel, level, message. Pravidla poli jako encode_event (bajty jako bytes)."""
        return call_json(lib.ap_app_catalog_encode, self.pointer, text(event), *json_argument(fields))


def relay_line(timestamp_us: int, level: str, channel: str, message: str) -> str:
    """Radek logu relay (JSON na jednom radku)."""
    return call_text(lib.ap_relay_line, timestamp_us, text(level), text(channel), text(message))


def email_hint(email: str) -> str:
    return call_text(lib.ap_email_hint, text(email))


def event_catalog() -> list:
    """Katalog udalosti logu: event, level, channel, fields[{name, type}]."""
    return call_json(lib.ap_event_catalog)


# --- automat zarizeni -------------------------------------------------------------------------------

class ControlClient(_Handle):
    """Ridici spojeni na strane zarizeni (L2 + L4 + L5) bez site a hodin.

    Bajty ze site se predaji receive(), bajty k odeslani vraci take_output(); co se stalo,
    vraci take_events() (seznam Record s klicem `event`)."""

    _free = staticmethod(lib.ap_client_free)

    def __init__(self, config: dict, keys: DeviceKeys, now_ms: int):
        out = ffi.new("ap_client**")
        check(lib.ap_client_create(*json_argument(config), keys.pointer, now_ms, out))
        super().__init__(out[0])
        self._keys = keys   # klice musi zit dele nez automat

    def receive(self, received: bytes, now_ms: int) -> None:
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
        """Transport skoncil. reason: "peer" | "network" | "protocol" (poruseni protokolu transportu).
        `now_ms` (nepovinny) da zaznamum logu cas tohoto volani; bez nej nesou cas posledniho volani s casem."""
        if now_ms is None:
            check(lib.ap_client_transport_closed(self.pointer, text(reason)))
        else:
            check(lib.ap_client_transport_closed_at(self.pointer, text(reason), now_ms))

    def close(self, now_ms: int | None = None) -> None:
        """Posle bye (shutdown) a automat zavre. `now_ms` jako u transport_closed()."""
        if now_ms is None:
            check(lib.ap_client_close(self.pointer))
        else:
            check(lib.ap_client_close_at(self.pointer, now_ms))

    def take_events(self) -> list:
        return call_json(lib.ap_client_take_events, self.pointer)

    def take_log(self) -> list:
        """Zaznamy logu; `timestamp_us` je cas predany volanim (now_ms * 1000), ne systemove hodiny."""
        return call_json(lib.ap_client_take_log, self.pointer)

    def take_wire_messages(self) -> list:
        return call_json(lib.ap_client_take_wire_messages, self.pointer)

    def state(self) -> Record:
        return call_json(lib.ap_client_state, self.pointer)

    def push_random(self, random: bytes) -> None:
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
        """Uzivatel parovaci kod nepotvrdil. `now_ms` je nepovinny (jednotny tvar operaci; cas jde do logu)."""
        if now_ms is None:
            check(lib.ap_client_discard_device_add(self.pointer))
        else:
            check(lib.ap_client_discard_device_add_at(self.pointer, now_ms))

    def approve_device_add(self, pairing_id: bytes, now_ms: int) -> None:
        check(lib.ap_client_approve_device_add(self.pointer, *data(pairing_id), now_ms))

    def reject_device_add(self, pairing_id: bytes, now_ms: int) -> None:
        check(lib.ap_client_reject_device_add(self.pointer, *data(pairing_id), now_ms))

    def connect(self, target_device_id: bytes, application: str, now_ms: int) -> None:
        check(lib.ap_client_connect(self.pointer, *data(target_device_id), text(application), now_ms))

    def send_hello(self, now_ms: int) -> None:
        check(lib.ap_client_send_hello(self.pointer, now_ms))

    def open_session(self, event: dict, now_ms: int) -> "DeviceSession":
        """Relace mezi zarizenimi z udalosti `connect_accepted` (volajici) nebo
        `incoming_session_received` (cil) - presne tak, jak ji vratil take_events()."""
        out = ffi.new("ap_session**")
        check(lib.ap_client_open_session(self.pointer, *json_argument(event), now_ms, out))
        return DeviceSession._adopt(out[0], self._keys)

    def revoke_device(self, device_id: bytes, now_ms: int) -> None:
        """Odvola zarizeni uctu: nova verze seznamu bez nej v novem hello. Plati az po potvrzeni relay
        (udalost device_list_changed); odmitnuti nebo chybejici verdikt = operation_failed s operation
        "hello" (stale_list / unavailable / kod relay), pak jde volani zopakovat. Do verdiktu dalsi zmena
        seznamu InvalidArgumentError. Jen pocitac, ktery drzi uzivatelsky klic; odvolany pocitac klic dal
        zna (design R3)."""
        check(lib.ap_client_revoke_device(self.pointer, *data(device_id), now_ms))

    def rename_device(self, device_id: bytes, name: str, now_ms: int) -> None:
        """Nove jmeno zarizeni v seznamu (nova verze seznamu a nove hello); potvrzeni a chyby jako revoke_device."""
        check(lib.ap_client_rename_device(self.pointer, *data(device_id), text(name), now_ms))

    def set_own_device_name(self, name: str, now_ms: int) -> None:
        """Jmeno tohoto zarizeni pred registraci / pridanim do uctu (jen bez uctu; s uctem rename_device).
        Ponese ho pristi registrace / zadost o pridani; v otevrenem spojeni se posle nove hello."""
        check(lib.ap_client_set_own_device_name(self.pointer, text(name), now_ms))

    def accept_peer_device_list(self, signed_device_list: bytes, now_ms: int) -> None:
        """Seznam, ktery relace prijala od protejsku (udalost relace `device_list_changed`)."""
        check(lib.ap_client_accept_peer_device_list(self.pointer, *data(signed_device_list), now_ms))

    # --- verze 2 (config "protocol_versions": [1, 2]; bez vyjednane verze 2 ApError Unsupported) ---

    def claim_device_add(self, pairing_id: bytes, now_ms: int) -> None:
        """Schvalujici zarizeni otevrelo zadost se zavazkem -> udalost pairing_sas_ready (approver=True)
        nebo pairing_commit_mismatch."""
        check(lib.ap_client_claim_device_add(self.pointer, *data(pairing_id), now_ms))

    def confirm_pairing_sas(self, pairing_id: bytes, now_ms: int) -> None:
        """Uzivatel potvrdil shodu kratkeho kodu (cesta bez QR). Zadost se zavazkem jde schvalit az po
        overenem QR (verify_pairing_qr) nebo po tomto potvrzeni."""
        check(lib.ap_client_confirm_pairing_sas(self.pointer, *data(pairing_id), now_ms))

    def verify_pairing_qr(self, pairing_id: bytes, qr_text: str, now_ms: int) -> None:
        """Overi naskenovany QR noveho zarizeni proti zadosti (VerificationFailedError = podvrh)."""
        check(lib.ap_client_verify_pairing_qr(self.pointer, *data(pairing_id), text(qr_text), now_ms))

    def register_push(self, platform: str, token: str, now_ms: int) -> None:
        """platform "fcm" | "apns"; token je tajemstvi (nikam se neloguje). -> push_registered."""
        check(lib.ap_client_register_push(self.pointer, text(platform), text(token), now_ms))

    def unregister_push(self, now_ms: int) -> None:
        check(lib.ap_client_unregister_push(self.pointer, now_ms))

    def mailbox_put(self, target_device_id: bytes, box: bytes, expires_in: int, now_ms: int) -> None:
        """Zapecetny box (1..32768 B) do schranky cile; -> mailbox_stored | operation_failed (mailbox_full)."""
        check(lib.ap_client_mailbox_put(self.pointer, *data(target_device_id), *data(box), expires_in, now_ms))

    def mailbox_fetch(self, max_items: int, now_ms: int) -> None:
        """-> mailbox_fetched {items, more}."""
        check(lib.ap_client_mailbox_fetch(self.pointer, max_items, now_ms))

    def mailbox_ack(self, item_ids: list, now_ms: int) -> None:
        """Smaze zpracovane polozky (seznam 16B id). -> mailbox_acked."""
        check(lib.ap_client_mailbox_ack(self.pointer, *data(b"".join(bytes(i) for i in item_ids)), now_ms))


# --- relace mezi zarizenimi ---------------------------------------------------------------------------

class DeviceSession(_Handle):
    """Relace mezi dvema zarizenimi nad datovou nohou (token nohy + ap obal) bez site a hodin.

    Prvni take_output() vraci presne 32 B tokenu (samostatna prvni binarni zprava WebSocketu
    nohy), dalsi proud bajtu obalu. Po udalosti `session_opened` jdou data: send() a
    take_received(). close() = radne zavreni; transport_closed() bez nej je utnuti."""

    _free = staticmethod(lib.ap_session_free)

    def __init__(self, config: dict, keys: DeviceKeys, now_ms: int):
        out = ffi.new("ap_session**")
        check(lib.ap_session_create(*json_argument(config), keys.pointer, now_ms, out))
        super().__init__(out[0])
        self._keys = keys   # klice musi zit dele nez relace

    @classmethod
    def _adopt(cls, pointer, keys: DeviceKeys) -> "DeviceSession":
        session = cls.__new__(cls)
        _Handle.__init__(session, pointer)
        session._keys = keys
        return session

    def receive(self, received: bytes, now_ms: int) -> None:
        check(lib.ap_session_receive(self.pointer, *data(received), now_ms))

    def take_output(self, max_bytes: int = 0) -> bytes:
        """Bajty do nohy. `max_bytes` > 0 = nejvys tolik bajtu (zbytek pristim volanim); token vzdy cely
        a samotny. Kdo vede nohu sam, vola s MAX_LEG_MESSAGE_SIZE: relay bere zpravy nejvys 64 KiB."""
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
        """Noha skoncila. reason: "peer" | "network" | "protocol" | "token_invalid" | "pair_timeout".
        `now_ms` (nepovinny) da zaznamum logu cas tohoto volani."""
        if now_ms is None:
            check(lib.ap_session_transport_closed(self.pointer, text(reason)))
        else:
            check(lib.ap_session_transport_closed_at(self.pointer, text(reason), now_ms))

    def send(self, payload: bytes) -> None:
        check(lib.ap_session_send(self.pointer, *data(payload)))

    def take_received(self) -> bytes:
        return call_bytes(lib.ap_session_take_received, self.pointer)

    def close(self, now_ms: int | None = None) -> None:
        """Radne zavreni. `now_ms` (nepovinny) da zaznamum logu cas tohoto volani."""
        if now_ms is None:
            check(lib.ap_session_close(self.pointer))
        else:
            check(lib.ap_session_close_at(self.pointer, now_ms))

    def take_events(self) -> list:
        return call_json(lib.ap_session_take_events, self.pointer)

    def take_log(self) -> list:
        return call_json(lib.ap_session_take_log, self.pointer)

    def state(self) -> Record:
        return call_json(lib.ap_session_state, self.pointer)

    def push_random(self, random: bytes) -> None:
        check(lib.ap_session_push_random(self.pointer, *data(random)))


# --- nad siti: compat, ridici spojeni, relace nad datovou nohou ----------------------------------------

def compat(relay: str, client_version: str, transport: dict | None = None) -> Record:
    """GET https://<relay>/ap/v1/compat: compatible, relay_version, minimum_client_version,
    service_key (bytes; klic sluzby do konfigurace spojeni).

    relay: "relay.example.org" nebo "relay.example.org:8443". transport: volby transportu
    (connect_timeout_ms, open_timeout_ms; test_root = certifikat PEM/DER JEN PRO TESTY).
    Blokuje nejdele open_timeout_ms; certifikat relay se overuje ulozistem systemu."""
    return call_json(lib.ap_relay_compat, text(relay), text(client_version), *_optional_json(transport))


def _optional_json(value) -> tuple:
    return (ffi.NULL, 0) if value is None else json_argument(value)


class Connection(_Handle):
    """Ridici spojeni zarizeni nad skutecnou siti (wss://<relay>/ap/v1/control).

    Knihovna vede spojeni ve vlastnim vlakne: TLS s overenim certifikatu, WebSocket, handshake,
    hello, ping a po vypadku nove spojeni s prodlevou 1, 2, 4 ... 30 s. Konstruktor se vraci hned;
    co se deje, vraci wait_events() (udalosti automatu jako u ControlClient a navic udalosti linky
    `link_connecting`, `link_opened`, `link_connect_failed`, `link_closed`, `retry_scheduled`,
    `connection_stopped`). Operace selzou hned (IoError), kdyz linka prave neni otevrena.

    config: jako ControlClient (service_key, realm, device_info, account ...) a navic `relay`,
    volitelne `transport` a `reconnect`. Metody smi volat vice vlaken; free() ne behem jineho volani."""

    _free = staticmethod(lib.ap_connection_free)

    def __init__(self, config: dict, keys: DeviceKeys):
        out = ffi.new("ap_connection**")
        check(lib.ap_connection_open(*json_argument(config), keys.pointer, out))
        super().__init__(out[0])
        self._keys = keys   # klice musi zit dele nez spojeni

    def wait_events(self, timeout_ms: int = 0) -> list:
        """Udalosti v poradi; ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze), dokud aspon jedna neni."""
        return call_json(lib.ap_connection_wait_events, self.pointer, timeout_ms)

    async def wait_events_async(self, timeout_ms: int = 1000) -> list:
        """wait_events() pro asyncio: cekani bezi v pomocnem vlakne, smycka udalosti zustava volna."""
        return await asyncio.to_thread(self.wait_events, timeout_ms)

    def take_log(self) -> list:
        """Zaznamy logu spojeni; `timestamp_us` je ze systemovych hodin."""
        return call_json(lib.ap_connection_take_log, self.pointer)

    def state(self) -> Record:
        """relay, link (connecting | open | waiting | stopped), attempt, state, close_reason,
        registered, device_id, user_id, device_list_version, signed_device_list."""
        return call_json(lib.ap_connection_state, self.pointer)

    def reconnect_now(self) -> None:
        """Preskoci cekani na dalsi pokus o spojeni (zmena site)."""
        check(lib.ap_connection_reconnect_now(self.pointer))

    def close(self) -> None:
        """Radny konec (bye, zavreni linky, konec vlakna). Udalosti a log jdou cist i potom."""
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

    def approve_device_add(self, pairing_id: bytes) -> None:
        check(lib.ap_connection_approve_device_add(self.pointer, *data(pairing_id)))

    def reject_device_add(self, pairing_id: bytes) -> None:
        check(lib.ap_connection_reject_device_add(self.pointer, *data(pairing_id)))

    def connect(self, target_device_id: bytes, application: str) -> None:
        check(lib.ap_connection_connect(self.pointer, *data(target_device_id), text(application)))

    def send_hello(self) -> None:
        check(lib.ap_connection_send_hello(self.pointer))

    def accept_peer_device_list(self, signed_device_list: bytes) -> None:
        check(lib.ap_connection_accept_peer_device_list(self.pointer, *data(signed_device_list)))

    def revoke_device(self, device_id: bytes) -> None:
        """Odvola zarizeni uctu (ControlClient.revoke_device)."""
        check(lib.ap_connection_revoke_device(self.pointer, *data(device_id)))

    def rename_device(self, device_id: bytes, name: str) -> None:
        """Nove jmeno zarizeni v seznamu (ControlClient.rename_device)."""
        check(lib.ap_connection_rename_device(self.pointer, *data(device_id), text(name)))

    def set_own_device_name(self, name: str) -> None:
        """Jmeno tohoto zarizeni pred registraci / pridanim (ControlClient.set_own_device_name)."""
        check(lib.ap_connection_set_own_device_name(self.pointer, text(name)))

    # --- verze 2 (jako ControlClient, cas dodava knihovna) ---

    def claim_device_add(self, pairing_id: bytes) -> None:
        check(lib.ap_connection_claim_device_add(self.pointer, *data(pairing_id)))

    def confirm_pairing_sas(self, pairing_id: bytes) -> None:
        check(lib.ap_connection_confirm_pairing_sas(self.pointer, *data(pairing_id)))

    def verify_pairing_qr(self, pairing_id: bytes, qr_text: str) -> None:
        check(lib.ap_connection_verify_pairing_qr(self.pointer, *data(pairing_id), text(qr_text)))

    def register_push(self, platform: str, token: str) -> None:
        check(lib.ap_connection_register_push(self.pointer, text(platform), text(token)))

    def unregister_push(self) -> None:
        check(lib.ap_connection_unregister_push(self.pointer))

    def mailbox_put(self, target_device_id: bytes, box: bytes, expires_in: int = 604800) -> None:
        check(lib.ap_connection_mailbox_put(self.pointer, *data(target_device_id), *data(box), expires_in))

    def mailbox_fetch(self, max_items: int = 64) -> None:
        check(lib.ap_connection_mailbox_fetch(self.pointer, max_items))

    def mailbox_ack(self, item_ids: list) -> None:
        check(lib.ap_connection_mailbox_ack(self.pointer, *data(b"".join(bytes(i) for i in item_ids))))

    def open_session(self, event: dict) -> "SessionConnection":
        """Relace nad datovou nohou z udalosti `connect_accepted` (volajici) nebo
        `incoming_session_received` (cil) - presne tak, jak ji vratil wait_events()."""
        out = ffi.new("ap_session_connection**")
        check(lib.ap_connection_open_session(self.pointer, *json_argument(event), out))
        return SessionConnection(out[0], self._keys)


class SessionConnection(_Handle):
    """Relace mezi dvema zarizenimi nad skutecnou datovou nohou (wss://<relay>/ap/v1/leg/<uzel>).

    Vznika z Connection.open_session(); ma vlastni vlakno a na ridicim spojeni uz nezavisi.
    wait() vraci dvojici (udalosti, prijata data); po udalosti `session_opened` jde send().
    Posledni udalost je `connection_stopped`. Relace se neopakuje: spadla noha = konec relace."""

    _free = staticmethod(lib.ap_session_connection_free)

    def __init__(self, pointer, keys: DeviceKeys):
        super().__init__(pointer)
        self._keys = keys   # klice musi zit dele nez relace

    def wait(self, timeout_ms: int = 0) -> tuple:
        """(udalosti, data): ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze) na udalost, data nebo
        wake(). Po wake() je posledni udalost {"event": "woken"}."""
        events = ffi.new("ap_buffer*")
        received = ffi.new("ap_buffer*")
        check(lib.ap_session_connection_wait(self.pointer, timeout_ms, events, received))
        return _native.decode(_native.json.loads(_native.take(events).decode("utf-8"))), _native.take(received)

    async def wait_async(self, timeout_ms: int = 1000) -> tuple:
        """wait() pro asyncio (cekani v pomocnem vlakne)."""
        return await asyncio.to_thread(self.wait, timeout_ms)

    def send(self, payload: bytes) -> None:
        """Data aplikace protejsku; pri zahlcene lince ceka (zpetny tlak)."""
        check(lib.ap_session_connection_send(self.pointer, *data(payload)))

    async def send_async(self, payload: bytes) -> None:
        await asyncio.to_thread(self.send, payload)

    def state(self) -> Record:
        """state (handshake | open | closed), role, session_id, leg_node, device_id, peer_device_id,
        bytes_sent, bytes_received, stopped."""
        return call_json(lib.ap_session_connection_state, self.pointer)

    def take_log(self) -> list:
        return call_json(lib.ap_session_connection_take_log, self.pointer)

    def close(self) -> None:
        """Radne zavreni (zaviraci ramec obalu, zavreni nohy, konec vlakna)."""
        check(lib.ap_session_connection_close(self.pointer))

    def wake(self) -> None:
        """Probudi wait() jineho vlakna (posledni udalost {"event": "woken"}). Kdyz nikdo neceka,
        probuzeni se zapamatuje pro pristi wait(). Smi volat libovolne vlakno."""
        check(lib.ap_session_connection_wake(self.pointer))


LIBRARY_PATH = _native.LIBRARY_PATH
HEADER_PATH = _native.HEADER_PATH
