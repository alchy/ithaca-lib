"""Fasada ap pro Python: zarizeni s profilem na disku a jeho relace.

@component ap-python
@purpose Tridy Device (profil na disku, spojeni s relay, registrace, pridani zarizeni, seznam zarizeni, relace) a Session nad funkcemi ap_device_* C API.
@depends -

Jedina trida, kterou potrebuje aplikace nad ap:

    from ithaca import ap
    device = ap.Device(profile="C:/profily/a")      # profil se zalozi nebo nacte a zamkne
    device.set_setting("relay", "relay.example.org")
    device.connect(); device.wait_connected(20000)      # compat, pripnuti klice sluzby, hello
    device.register_account("tomas@firma.cz")           # -> udalost registration_started
    for event in device.wait_events(1000): ...          # registration_email_confirmed -> zeptat se na kod
    device.complete_registration(code)                  # -> registration_completed (ucet je v profilu)
    session = device.connect_to(peer_id, "aptest")  # relace s jinym zarizenim uctu
    session.wait_open(30000); session.send(b"..."); data, info = session.receive(1000)

Zadna logika: kazda metoda je jedno volani C API. Vse, co se o uctu a seznamu zmeni, uklada knihovna
do profilu sama. Udalosti jsou slovniky (Record) s klicem `event`; bajty (id, kody) jsou `bytes`,
kody k zobrazeni maji navic text `<jmeno>_display`. Chyby jsou vyjimky ApError.
Tajemstvi (kody z telefonu) predavej jen parametrem a nikam je nezapisuj.
"""
from __future__ import annotations

import asyncio
import json

from . import _native
from ._native import Record, call_json, check, data, ffi, json_argument, lib, text
from .core import _Handle


class Session(_Handle):
    """Relace s jinym zarizenim uctu (sifrovany proud bajtu od konce ke konci).

    Vznika z Device.connect_to() / Device.accept_incoming(). wait_open() a receive() smi v jednu
    chvili volat jen jedno vlakno; send() a state() libovolne."""

    _free = staticmethod(lib.ap_device_session_free)

    def wait_open(self, timeout_ms: int = 30000) -> None:
        """Ceka, az je protejsek overeny. Vyjimky: Timeout, Io, VerificationFailedError (text nese duvod)."""
        check(lib.ap_device_session_wait_open(self.pointer, timeout_ms))

    def send(self, payload: bytes) -> None:
        """Data protejsku; pri zahlcene lince ceka (zpetny tlak)."""
        check(lib.ap_device_session_send(self.pointer, *data(payload)))

    def receive(self, timeout_ms: int = 0) -> tuple:
        """(data, info): ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze) na data nebo konec.
        info: closed (relace skoncila a vse je precteno), clean, reason, failure."""
        info = ffi.new("ap_buffer*")
        received = ffi.new("ap_buffer*")
        check(lib.ap_device_session_receive(self.pointer, timeout_ms, info, received))
        return _native.take(received), _native.decode(json.loads(_native.take(info).decode("utf-8")))

    def state(self) -> Record:
        """session_id, peer_device_id, peer_name, application, incoming, state (handshake | open |
        closed), bytes_sent, bytes_received, stopped, peer_user_id ("" = vlastni ucet), peer_own_account,
        peer_user_fp (otisk uzivatelskeho klice uctu protejsku; peer_user_fp_display text)."""
        return call_json(lib.ap_device_session_state, self.pointer)

    def close(self) -> None:
        """Radne zavreni."""
        check(lib.ap_device_session_close(self.pointer))

    async def wait_open_async(self, timeout_ms: int = 30000) -> None:
        await asyncio.to_thread(self.wait_open, timeout_ms)

    async def send_async(self, payload: bytes) -> None:
        await asyncio.to_thread(self.send, payload)

    async def receive_async(self, timeout_ms: int = 1000) -> tuple:
        return await asyncio.to_thread(self.receive, timeout_ms)


class Device(_Handle):
    """Jedno zarizeni: profil na disku + ridici spojeni + relace.

    profile: slozka profilu (None = promenna ITHACA_CONFIG_DIR, jinak vychozi slozka uzivatele);
    kazda slozka je samostatne zarizeni a smi ji mit otevrenou jediny proces (jinak vyjimka Busy).
    create=False: profil musi existovat. log=True: log do <profil>/ap.log.
    transport / reconnect: jako u ap.core.Connection (testy: {"test_root": ...}).
    Metody smi volat vice vlaken; free() ne behem jineho volani."""

    _free = staticmethod(lib.ap_device_free)

    def __init__(self, profile: str | None = None, *, create: bool = True, log: bool = True,
                 transport: dict | None = None, reconnect: dict | None = None,
                 client_role_applications: list | None = None, default_realm: str | None = None,
                 contact_applications: list | None = None):
        # client_role_applications: aplikace, ktere zarizeni s roli client prijme (napr. ["chat"] v apchat);
        # None = zadne (ap). default_realm: realm noveho profilu (voli aplikace); None = vychozi knihovny.
        # contact_applications: aplikace, ktere zarizeni prijme od kontaktu (jineho uctu) a kontaktum nabidne;
        # None = zadne (relace od cizich uctu se odmitaji).
        options = {"profile": None if profile is None else str(profile), "create": create, "log": log,
                   "transport": transport, "reconnect": reconnect,
                   "client_role_applications": None if client_role_applications is None else list(client_role_applications)}
        if default_realm is not None:
            options["default_realm"] = default_realm
        if contact_applications is not None:
            options["contact_applications"] = list(contact_applications)
        out = ffi.new("ap_device**")
        check(lib.ap_device_open(*json_argument(options), out))
        super().__init__(out[0])

    # --- stav a nastaveni ---

    def status(self) -> Record:
        """directory, version, device_id, key_store, settings, registration (unregistered |
        registered | lost), user_id, safety_code, device_list_version, device_count, service_pin,
        started, link, connected, attempt, close_reason, pending, pairing_code."""
        return call_json(lib.ap_device_status, self.pointer)

    def set_setting(self, key: str, value: str) -> None:
        """name | device_class | role | relay | realm | log.level | language | proxy | direct. Krome log.level, language a proxy jen bez spojeni."""
        check(lib.ap_device_set_setting(self.pointer, text(key), text(value)))

    # --- spojeni ---

    def connect(self) -> None:
        """compat, pripnuti klice sluzby (zmena klice = VerificationFailedError) a start spojeni."""
        check(lib.ap_device_connect(self.pointer))

    def wait_connected(self, timeout_ms: int = 20000) -> None:
        check(lib.ap_device_wait_connected(self.pointer, timeout_ms))

    def disconnect(self) -> None:
        check(lib.ap_device_disconnect(self.pointer))

    def reconnect_now(self) -> None:
        check(lib.ap_device_reconnect_now(self.pointer))

    def wait_events(self, timeout_ms: int = 0) -> list:
        """Udalosti v poradi; ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze), dokud aspon jedna neni."""
        return call_json(lib.ap_device_wait_events, self.pointer, timeout_ms)

    async def wait_events_async(self, timeout_ms: int = 1000) -> list:
        """wait_events() pro asyncio (cekani v pomocnem vlakne)."""
        return await asyncio.to_thread(self.wait_events, timeout_ms)

    # --- registrace a pridani zarizeni ---

    def register_account(self, email: str) -> None:
        check(lib.ap_device_register_account(self.pointer, text(email)))

    def complete_registration(self, totp_code: str) -> None:
        check(lib.ap_device_complete_registration(self.pointer, text(totp_code)))

    def cancel_registration(self) -> None:
        check(lib.ap_device_cancel_registration(self.pointer))

    def request_device_add(self, email: str) -> None:
        check(lib.ap_device_request_device_add(self.pointer, text(email)))

    def confirm_device_add(self, totp_code: str) -> None:
        check(lib.ap_device_confirm_device_add(self.pointer, text(totp_code)))

    def confirm_pairing_code(self) -> None:
        check(lib.ap_device_confirm_pairing_code(self.pointer))

    def discard_device_add(self) -> None:
        check(lib.ap_device_discard_device_add(self.pointer))

    def pending_requests(self) -> list:
        """Zadosti o pridani zarizeni, ktere cekaji na rozhodnuti tohoto pocitace."""
        return call_json(lib.ap_device_pending_requests, self.pointer)

    def approve_device_add(self, pairing_id: bytes) -> None:
        check(lib.ap_device_approve_device_add(self.pointer, *data(pairing_id)))

    def reject_device_add(self, pairing_id: bytes) -> None:
        check(lib.ap_device_reject_device_add(self.pointer, *data(pairing_id)))

    # --- zarizeni uctu ---

    def devices(self) -> list:
        """Zarizeni z podepsaneho seznamu (overeno) se stavem od relay (online, device_info - neovereno)."""
        return call_json(lib.ap_device_devices, self.pointer)

    def rename(self, device_id: bytes, name: str) -> None:
        check(lib.ap_device_rename(self.pointer, *data(device_id), text(name)))

    def revoke(self, device_id: bytes) -> None:
        check(lib.ap_device_revoke(self.pointer, *data(device_id)))

    def invite_create(self, handle: bytes, box_a: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteCreate); vysledek prijde jako udalost."""
        check(lib.ap_device_invite_create(self.pointer, *data(handle), *data(box_a)))

    def invite_cancel(self, handle: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteCancel); vysledek prijde jako udalost."""
        check(lib.ap_device_invite_cancel(self.pointer, *data(handle)))

    def invite_fetch(self, handle: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteFetch); vysledek prijde jako udalost."""
        check(lib.ap_device_invite_fetch(self.pointer, *data(handle)))

    def invite_accept(self, handle: bytes, box_b: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteAccept); vysledek prijde jako udalost."""
        check(lib.ap_device_invite_accept(self.pointer, *data(handle), *data(box_b)))

    def invite_reject(self, handle: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteReject); vysledek prijde jako udalost."""
        check(lib.ap_device_invite_reject(self.pointer, *data(handle)))

    def invite_done(self, handle: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteDone); vysledek prijde jako udalost."""
        check(lib.ap_device_invite_done(self.pointer, *data(handle)))

    def invite_status(self, handle: bytes) -> None:
        """Uvod do kontaktu (ControlClient.inviteStatus); vysledek prijde jako udalost."""
        check(lib.ap_device_invite_status(self.pointer, *data(handle)))

    def contact_remove(self, user_id: str) -> None:
        """Uvod do kontaktu (ControlClient.contactRemove); vysledek prijde jako udalost."""
        check(lib.ap_device_contact_remove(self.pointer, text(user_id)))

    def contact_list(self) -> None:
        """Uvod do kontaktu (ControlClient.contactList); vysledek prijde jako udalost."""
        check(lib.ap_device_contact_list(self.pointer))

    def reset_account(self) -> None:
        check(lib.ap_device_reset_account(self.pointer))

    def forget_service_key(self) -> None:
        check(lib.ap_device_forget_service_key(self.pointer))

    # --- kontakty: registr pro relace mezi ucty ---

    def directory_pin(self, user_public_key: bytes, signed_device_list: bytes) -> Record:
        """Pripne uzivatelsky klic (65 B) a podepsany seznam zarizeni kontaktu (z baliku pozvanky). `user_id` a
        `realm` se berou z podepsaneho seznamu. Vraci zaznam: user_id, realm, user_public_key, user_fp (+ _display),
        signed_device_list, version, devices. Chyby: VerificationFailedError (podpis, pravidla seznamu, jiny
        pripnuty klic stejneho uctu), InvalidArgument (zarizeni uz drzi jiny kontakt)."""
        return call_json(lib.ap_device_directory_pin, self.pointer, *data(user_public_key), *data(signed_device_list))

    def directory_update(self, user_id: str, signed_device_list: bytes) -> str:
        """Novejsi seznam kontaktu proti pripnutemu klici; vraci verdikt (accepted, unchanged, older, invalid,
        bad_signature, wrong_account, fork, broken_chain). Jen accepted seznam zmeni."""
        return call_json(lib.ap_device_directory_update, self.pointer, text(user_id), *data(signed_device_list))["verdict"]

    def directory_remove(self, user_id: str) -> bool:
        """Smaze kontakt z registru (pripnuty klic i seznam); vraci, zda tam byl."""
        return call_json(lib.ap_device_directory_remove, self.pointer, text(user_id))["removed"]

    def directory(self) -> list:
        """Vsechny zaznamy registru kontaktu."""
        return call_json(lib.ap_device_directory_list, self.pointer)

    # --- relace ---

    def connect_contact(self, device_id: bytes, application: str, timeout_ms: int = 30000) -> Session:
        """Spoji se se zarizenim kontaktu (aplikace musi byt v contact_applications); jako connect_to."""
        out = ffi.new("ap_device_session**")
        check(lib.ap_device_connect_contact(self.pointer, *data(device_id), text(application), timeout_ms, out))
        return Session(out[0])

    async def connect_contact_async(self, device_id: bytes, application: str, timeout_ms: int = 30000) -> Session:
        return await asyncio.to_thread(self.connect_contact, device_id, application, timeout_ms)

    def connect_to(self, device_id: bytes, application: str, timeout_ms: int = 30000) -> Session:
        """Spoji se se zarizenim uctu; na overeni protejsku ceka Session.wait_open()."""
        out = ffi.new("ap_device_session**")
        check(lib.ap_device_connect_to(self.pointer, *data(device_id), text(application), timeout_ms, out))
        return Session(out[0])

    async def connect_to_async(self, device_id: bytes, application: str, timeout_ms: int = 30000) -> Session:
        return await asyncio.to_thread(self.connect_to, device_id, application, timeout_ms)

    def accept_incoming(self, session_id: bytes) -> Session:
        out = ffi.new("ap_device_session**")
        check(lib.ap_device_accept_incoming(self.pointer, *data(session_id), out))
        return Session(out[0])

    def reject_incoming(self, session_id: bytes) -> None:
        check(lib.ap_device_reject_incoming(self.pointer, *data(session_id)))

    def pending_incoming(self) -> list:
        return call_json(lib.ap_device_pending_incoming, self.pointer)

    def sessions(self) -> list:
        return call_json(lib.ap_device_sessions, self.pointer)
