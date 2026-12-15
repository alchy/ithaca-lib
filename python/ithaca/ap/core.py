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

class DeviceKeys(_Handle):
    """Softwarove klice zarizeni (podpisovy a pro dohodu klice). Soukrome casti neopousti knihovnu,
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

    def serialize_for_tests(self) -> bytes:
        """Soukrome klice v bajtech - jen pro testy a vektory."""
        return call_bytes(lib.ap_device_keys_serialize_for_tests, self.pointer)

    def describe(self) -> Record:
        """signing_key, key_agreement_key, key_agreement_signature, device_id."""
        return call_json(lib.ap_device_keys_describe, self.pointer)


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


def describe_device_list(signed_device_list: bytes) -> Record:
    """Obsah podepsaneho seznamu zarizeni BEZ overeni podpisu (jen ke cteni a zobrazeni)."""
    return call_json(lib.ap_device_list_describe, *data(signed_device_list))


# --- log --------------------------------------------------------------------------------------------

def encode_event(event: str, fields: dict) -> Record:
    """Zaznam logu podle katalogu: channel, level, message. Neznama udalost nebo pole = vyjimka."""
    return call_json(lib.ap_event_encode, text(event), *json_argument(fields))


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

    def connect_contact(self, target_device_id: bytes, application: str, now_ms: int) -> None:
        """Spojeni se zarizenim jineho uctu (kontakt); relay ho pusti jen po hrane mezi ucty."""
        check(lib.ap_client_connect_contact(self.pointer, *data(target_device_id), text(application), now_ms))

    def send_hello(self, now_ms: int) -> None:
        check(lib.ap_client_send_hello(self.pointer, now_ms))

    def open_session(self, event: dict, now_ms: int) -> "DeviceSession":
        """Relace mezi zarizenimi z udalosti `connect_accepted` (volajici) nebo
        `incoming_session_received` (cil) - presne tak, jak ji vratil take_events()."""
        out = ffi.new("ap_session**")
        check(lib.ap_client_open_session(self.pointer, *json_argument(event), now_ms, out))
        return DeviceSession._adopt(out[0], self._keys)

    def revoke_device(self, device_id: bytes, now_ms: int) -> None:
        """Odvola zarizeni uctu: nova verze seznamu bez nej (udalost device_list_changed) a nove hello.
        Jen pocitac, ktery drzi uzivatelsky klic; odvolany pocitac klic dal zna (design R3)."""
        check(lib.ap_client_revoke_device(self.pointer, *data(device_id), now_ms))

    def invite_create(self, handle: bytes, box_a: bytes, now_ms: int) -> None:
        """Uvod do kontaktu (ControlClient.inviteCreate); vysledek prijde jako udalost."""
        check(lib.ap_client_invite_create(self.pointer, *data(handle), *data(box_a), now_ms))

    def invite_cancel(self, handle: bytes, now_ms: int) -> None:
        """Uvod do kontaktu (ControlClient.inviteCancel); vysledek prijde jako udalost."""
        check(lib.ap_client_invite_cancel(self.pointer, *data(handle), now_ms))

    def invite_fetch(self, handle: bytes, now_ms: int) -> None:
        """Uvod do kontaktu (ControlClient.inviteFetch); vysledek prijde jako udalost."""
        check(lib.ap_client_invite_fetch(self.pointer, *data(handle), now_ms))

    def invite_accept(self, handle: bytes, box_b: bytes, now_ms: int) -> None:
        """Uvod do kontaktu (ControlClient.inviteAccept); vysledek prijde jako udalost."""
        check(lib.ap_client_invite_accept(self.pointer, *data(handle), *data(box_b), now_ms))

    def invite_reject(self, handle: bytes, now_ms: int) -> None:
        """Uvod do kontaktu (ControlClient.inviteReject); vysledek prijde jako udalost."""
        check(lib.ap_client_invite_reject(self.pointer, *data(handle), now_ms))

    def invite_done(self, handle: bytes, now_ms: int) -> None:
        """Uvod do kontaktu (ControlClient.inviteDone); vysledek prijde jako udalost."""
        check(lib.ap_client_invite_done(self.pointer, *data(handle), now_ms))

    def invite_status(self, handle: bytes, now_ms: int) -> None:
        """Uvod do kontaktu (ControlClient.inviteStatus); vysledek prijde jako udalost."""
        check(lib.ap_client_invite_status(self.pointer, *data(handle), now_ms))

    def contact_remove(self, user_id: str, now_ms: int) -> None:
        """Uvod do kontaktu (ControlClient.contactRemove); vysledek prijde jako udalost."""
        check(lib.ap_client_contact_remove(self.pointer, text(user_id), now_ms))

    def contact_list(self, now_ms: int) -> None:
        """Uvod do kontaktu (ControlClient.contactList); vysledek prijde jako udalost."""
        check(lib.ap_client_contact_list(self.pointer, now_ms))

    def rename_device(self, device_id: bytes, name: str, now_ms: int) -> None:
        """Nove jmeno zarizeni v seznamu (nova verze seznamu a nove hello)."""
        check(lib.ap_client_rename_device(self.pointer, *data(device_id), text(name), now_ms))

    def accept_peer_device_list(self, signed_device_list: bytes, now_ms: int) -> None:
        """Seznam, ktery relace prijala od protejsku (udalost relace `device_list_changed`)."""
        check(lib.ap_client_accept_peer_device_list(self.pointer, *data(signed_device_list), now_ms))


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

    def invite_create(self, handle: bytes, box_a: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteCreate); vysledek prijde jako udalost."""
        check(lib.ap_connection_invite_create(self.pointer, *data(handle), *data(box_a)))

    def invite_cancel(self, handle: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteCancel); vysledek prijde jako udalost."""
        check(lib.ap_connection_invite_cancel(self.pointer, *data(handle)))

    def invite_fetch(self, handle: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteFetch); vysledek prijde jako udalost."""
        check(lib.ap_connection_invite_fetch(self.pointer, *data(handle)))

    def invite_accept(self, handle: bytes, box_b: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteAccept); vysledek prijde jako udalost."""
        check(lib.ap_connection_invite_accept(self.pointer, *data(handle), *data(box_b)))

    def invite_reject(self, handle: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteReject); vysledek prijde jako udalost."""
        check(lib.ap_connection_invite_reject(self.pointer, *data(handle)))

    def invite_done(self, handle: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteDone); vysledek prijde jako udalost."""
        check(lib.ap_connection_invite_done(self.pointer, *data(handle)))

    def invite_status(self, handle: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteStatus); vysledek prijde jako udalost."""
        check(lib.ap_connection_invite_status(self.pointer, *data(handle)))

    def contact_remove(self, user_id: str) -> None:
        """Uvod do kontaktu (ControlClient.contactRemove); vysledek prijde jako udalost."""
        check(lib.ap_connection_contact_remove(self.pointer, text(user_id)))

    def contact_list(self) -> None:
        """Uvod do kontaktu (ControlClient.contactList); vysledek prijde jako udalost."""
        check(lib.ap_connection_contact_list(self.pointer))

    def rename_device(self, device_id: bytes, name: str) -> None:
        """Nove jmeno zarizeni v seznamu (ControlClient.rename_device)."""
        check(lib.ap_connection_rename_device(self.pointer, *data(device_id), text(name)))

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
        """(udalosti, data): ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze) na udalost nebo data."""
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


LIBRARY_PATH = _native.LIBRARY_PATH
HEADER_PATH = _native.HEADER_PATH
