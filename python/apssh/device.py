"""Fasada apssh pro Python: zarizeni s profilem na disku a jeho relace.

@component apssh-python
@purpose Tridy Device (profil na disku, spojeni s relay, registrace, pridani zarizeni, seznam zarizeni, relace, prikaz na jinem zarizeni), Session a AccessService (cil vzdalenych prikazu) nad funkcemi apssh_device_* a apssh_access_* C API.
@depends -

Jedina trida, kterou potrebuje aplikace nad apssh:

    import apssh
    device = apssh.Device(profile="C:/profily/a")      # profil se zalozi nebo nacte a zamkne
    device.set_setting("relay", "relay.example.org")
    device.connect(); device.wait_connected(20000)      # compat, pripnuti klice sluzby, hello
    device.register_account("tomas@firma.cz")           # -> udalost registration_started
    for event in device.wait_events(1000): ...          # registration_email_confirmed -> zeptat se na kod
    device.complete_registration(code)                  # -> registration_completed (ucet je v profilu)
    session = device.connect_to(peer_id, "apsshtest")  # relace s jinym zarizenim uctu
    session.wait_open(30000); session.send(b"..."); data, info = session.receive(1000)

Prikaz na jinem zarizeni uctu (SSH uvnitr relace; knihovna musi byt sestavena s SSH - access_available()):

    service = apssh.AccessService(target_device, allow_exec=True)     # cil; vychozi je zakazano
    # cil u udalosti incoming_session s application == "apssh": service.accept(event.session_id)
    done = device.exec(target_id, "hostname", password=heslo_uctu_na_cili)   # heslo jen poprve
    done.exit_status, done.stdout, done.stderr

Zadna logika: kazda metoda je jedno volani C API. Vse, co se o uctu a seznamu zmeni, uklada knihovna
do profilu sama. Udalosti jsou slovniky (Record) s klicem `event`; bajty (id, kody) jsou `bytes`,
kody k zobrazeni maji navic text `<jmeno>_display`. Chyby jsou vyjimky ApsshError.
Tajemstvi (kody z telefonu) predavej jen parametrem a nikam je nezapisuj.
"""
from __future__ import annotations

import asyncio
import json

from . import _native
from ._native import Record, call_json, check, data, ffi, json_argument, lib, text
from .core import _Handle

# Jmeno aplikace relace vzdaleneho pristupu (udalost incoming_session, klic application).
REMOTE_ACCESS_APPLICATION = "apssh"


def access_available() -> bool:
    """True = sdilena knihovna je sestavena s SSH (Device.exec a AccessService jdou pouzit)."""
    return bool(lib.apssh_access_available())


class Session(_Handle):
    """Relace s jinym zarizenim uctu (sifrovany proud bajtu od konce ke konci).

    Vznika z Device.connect_to() / Device.accept_incoming(). wait_open() a receive() smi v jednu
    chvili volat jen jedno vlakno; send() a state() libovolne."""

    _free = staticmethod(lib.apssh_device_session_free)

    def wait_open(self, timeout_ms: int = 30000) -> None:
        """Ceka, az je protejsek overeny. Vyjimky: Timeout, Io, VerificationFailedError (text nese duvod)."""
        check(lib.apssh_device_session_wait_open(self.pointer, timeout_ms))

    def send(self, payload: bytes) -> None:
        """Data protejsku; pri zahlcene lince ceka (zpetny tlak)."""
        check(lib.apssh_device_session_send(self.pointer, *data(payload)))

    def receive(self, timeout_ms: int = 0) -> tuple:
        """(data, info): ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze) na data nebo konec.
        info: closed (relace skoncila a vse je precteno), clean, reason, failure."""
        info = ffi.new("apssh_buffer*")
        received = ffi.new("apssh_buffer*")
        check(lib.apssh_device_session_receive(self.pointer, timeout_ms, info, received))
        return _native.take(received), _native.decode(json.loads(_native.take(info).decode("utf-8")))

    def state(self) -> Record:
        """session_id, peer_device_id, peer_name, application, incoming, state (handshake | open |
        closed), bytes_sent, bytes_received, stopped."""
        return call_json(lib.apssh_device_session_state, self.pointer)

    def close(self) -> None:
        """Radne zavreni."""
        check(lib.apssh_device_session_close(self.pointer))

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
    create=False: profil musi existovat. log=True: log do <profil>/apssh.log.
    transport / reconnect: jako u apssh.core.Connection (testy: {"test_root": ...}).
    Metody smi volat vice vlaken; free() ne behem jineho volani."""

    _free = staticmethod(lib.apssh_device_free)

    def __init__(self, profile: str | None = None, *, create: bool = True, log: bool = True,
                 transport: dict | None = None, reconnect: dict | None = None,
                 client_role_applications: list | None = None):
        # client_role_applications: aplikace, ktere zarizeni s roli client prijme (napr. ["chat"] v apchat);
        # None = zadne (apssh).
        options = {"profile": None if profile is None else str(profile), "create": create, "log": log,
                   "transport": transport, "reconnect": reconnect,
                   "client_role_applications": None if client_role_applications is None else list(client_role_applications)}
        out = ffi.new("apssh_device**")
        check(lib.apssh_device_open(*json_argument(options), out))
        super().__init__(out[0])

    # --- stav a nastaveni ---

    def status(self) -> Record:
        """directory, version, device_id, key_store, settings, registration (unregistered |
        registered | lost), user_id, safety_code, device_list_version, device_count, service_pin,
        started, link, connected, attempt, close_reason, pending, pairing_code."""
        return call_json(lib.apssh_device_status, self.pointer)

    def set_setting(self, key: str, value: str) -> None:
        """name | device_class | role | relay | realm | log.level | language | proxy | direct. Krome log.level, language a proxy jen bez spojeni."""
        check(lib.apssh_device_set_setting(self.pointer, text(key), text(value)))

    # --- spojeni ---

    def connect(self) -> None:
        """compat, pripnuti klice sluzby (zmena klice = VerificationFailedError) a start spojeni."""
        check(lib.apssh_device_connect(self.pointer))

    def wait_connected(self, timeout_ms: int = 20000) -> None:
        check(lib.apssh_device_wait_connected(self.pointer, timeout_ms))

    def disconnect(self) -> None:
        check(lib.apssh_device_disconnect(self.pointer))

    def reconnect_now(self) -> None:
        check(lib.apssh_device_reconnect_now(self.pointer))

    def wait_events(self, timeout_ms: int = 0) -> list:
        """Udalosti v poradi; ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze), dokud aspon jedna neni."""
        return call_json(lib.apssh_device_wait_events, self.pointer, timeout_ms)

    async def wait_events_async(self, timeout_ms: int = 1000) -> list:
        """wait_events() pro asyncio (cekani v pomocnem vlakne)."""
        return await asyncio.to_thread(self.wait_events, timeout_ms)

    # --- registrace a pridani zarizeni ---

    def register_account(self, email: str) -> None:
        check(lib.apssh_device_register_account(self.pointer, text(email)))

    def complete_registration(self, totp_code: str) -> None:
        check(lib.apssh_device_complete_registration(self.pointer, text(totp_code)))

    def cancel_registration(self) -> None:
        check(lib.apssh_device_cancel_registration(self.pointer))

    def request_device_add(self, email: str) -> None:
        check(lib.apssh_device_request_device_add(self.pointer, text(email)))

    def confirm_device_add(self, totp_code: str) -> None:
        check(lib.apssh_device_confirm_device_add(self.pointer, text(totp_code)))

    def confirm_pairing_code(self) -> None:
        check(lib.apssh_device_confirm_pairing_code(self.pointer))

    def discard_device_add(self) -> None:
        check(lib.apssh_device_discard_device_add(self.pointer))

    def pending_requests(self) -> list:
        """Zadosti o pridani zarizeni, ktere cekaji na rozhodnuti tohoto pocitace."""
        return call_json(lib.apssh_device_pending_requests, self.pointer)

    def approve_device_add(self, pairing_id: bytes) -> None:
        check(lib.apssh_device_approve_device_add(self.pointer, *data(pairing_id)))

    def reject_device_add(self, pairing_id: bytes) -> None:
        check(lib.apssh_device_reject_device_add(self.pointer, *data(pairing_id)))

    # --- zarizeni uctu ---

    def devices(self) -> list:
        """Zarizeni z podepsaneho seznamu (overeno) se stavem od relay (online, device_info - neovereno)."""
        return call_json(lib.apssh_device_devices, self.pointer)

    def rename(self, device_id: bytes, name: str) -> None:
        check(lib.apssh_device_rename(self.pointer, *data(device_id), text(name)))

    def revoke(self, device_id: bytes) -> None:
        check(lib.apssh_device_revoke(self.pointer, *data(device_id)))

    def reset_account(self) -> None:
        check(lib.apssh_device_reset_account(self.pointer))

    def forget_service_key(self) -> None:
        check(lib.apssh_device_forget_service_key(self.pointer))

    # --- relace ---

    def connect_to(self, device_id: bytes, application: str, timeout_ms: int = 30000) -> Session:
        """Spoji se se zarizenim uctu; na overeni protejsku ceka Session.wait_open()."""
        out = ffi.new("apssh_device_session**")
        check(lib.apssh_device_connect_to(self.pointer, *data(device_id), text(application), timeout_ms, out))
        return Session(out[0])

    async def connect_to_async(self, device_id: bytes, application: str, timeout_ms: int = 30000) -> Session:
        return await asyncio.to_thread(self.connect_to, device_id, application, timeout_ms)

    def accept_incoming(self, session_id: bytes) -> Session:
        out = ffi.new("apssh_device_session**")
        check(lib.apssh_device_accept_incoming(self.pointer, *data(session_id), out))
        return Session(out[0])

    def reject_incoming(self, session_id: bytes) -> None:
        check(lib.apssh_device_reject_incoming(self.pointer, *data(session_id)))

    def pending_incoming(self) -> list:
        return call_json(lib.apssh_device_pending_incoming, self.pointer)

    def sessions(self) -> list:
        return call_json(lib.apssh_device_sessions, self.pointer)

    # --- prikaz na jinem zarizeni ---

    def exec(self, device_id: bytes, command: str, *, password: str | bytes | None = None, input: bytes = b"",
             timeout_ms: int = 0, connect_timeout_ms: int = 30000, max_output_bytes: int | None = None) -> Record:
        """Vykona prikaz na zarizeni uctu a pocka na konec. Vraci Record: exit_status (None = cil kod
        neposlal), exit_signal, stdout, stderr (bytes), used_password, host_key_fingerprint,
        output_truncated.

        max_output_bytes: mez vystupu drzeneho v pameti (stdout a stderr dohromady); None = vychozi
        knihovny (16 MiB), 0 = bez meze. Co se nevejde, se zahodi a output_truncated je True;
        prikaz bezi dal a exit_status plati.

        password: heslo uctu, pod kterym na cili apssh bezi. Cil ho chce jen poprve (pak ma toto
        zarizeni povoleni); None = heslo neni k dispozici. Heslo nikam neukladej ani neloguj.
        Vyjimky (duvod v error.detail): ApsshError Unsupported "policy_denied" /
        "verifier_unavailable", VerificationFailedError "password_required" / "bad_password" /
        "host_key_mismatch", ApsshError Busy "blocked:<sekund>", NotFound (cil je offline), Timeout, Io."""
        request = {"command": command, "timeout_ms": timeout_ms, "connect_timeout_ms": connect_timeout_ms}
        if max_output_bytes is not None:
            request["max_output_bytes"] = max_output_bytes
        if password is None:
            secret, secret_size = ffi.NULL, 0
        else:
            secret, secret_size = data(password.encode("utf-8") if isinstance(password, str) else password)
        result = ffi.new("apssh_buffer*")
        output = ffi.new("apssh_buffer*")
        error_output = ffi.new("apssh_buffer*")
        check(lib.apssh_device_exec(self.pointer, *data(device_id), *json_argument(request), *data(input), secret, secret_size,
                                    result, output, error_output))
        record = _native.decode(json.loads(_native.take(result).decode("utf-8")))
        record["stdout"] = _native.take(output)
        record["stderr"] = _native.take(error_output)
        return record

    async def exec_async(self, device_id: bytes, command: str, **options) -> Record:
        return await asyncio.to_thread(lambda: self.exec(device_id, command, **options))

    def end_access(self, device_id: bytes, timeout_ms: int = 30000) -> None:
        """Zrusi na cili povoleni tohoto zarizeni (pristi prikaz bude znovu chtit heslo)."""
        check(lib.apssh_device_end_access(self.pointer, *data(device_id), timeout_ms))


class AccessService(_Handle):
    """Cil vzdalenych prikazu: prijima relace aplikace "apssh" a vykonava prikazy pod uctem procesu.

    Vychozi je ZAKAZANO (allow_exec=False): kazdy prikaz se odmitne. Heslo overuje operacni system.
    Klic hostitele a pocitadla spatnych hesel drzi v profilu zarizeni; povoleni (kdo uz heslo zadal)
    jen v pameti. Sluzbu uvolni (free) driv nez zarizeni.
    options: failure_delay_ms, max_failures, block_seconds, max_connections."""

    _free = staticmethod(lib.apssh_access_service_free)

    def __init__(self, device: Device, *, allow_exec: bool = False, **options):
        out = ffi.new("apssh_access_service**")
        check(lib.apssh_access_service_open(device.pointer, *json_argument({"allow_exec": allow_exec, **options}), out))
        super().__init__(out[0])
        self._device = device   # zarizeni musi sluzbu prezit

    @classmethod
    def for_tests(cls, device: Device, test_password: str, *, allow_exec: bool = False, **options) -> "AccessService":
        """JEN PRO TESTY: heslo neoveruje operacni system, prijme se presne `test_password`
        (aspon 8 znaku). Testy tak nikdy nepotrebuji skutecne heslo uctu."""
        out = ffi.new("apssh_access_service**")
        check(lib.apssh_access_service_open_for_tests(device.pointer, *json_argument({"allow_exec": allow_exec, **options}),
                                                      *data(test_password.encode("utf-8")), out))
        service = cls.__new__(cls)
        _Handle.__init__(service, out[0])
        service._device = device
        return service

    def info(self) -> Record:
        """account, host_key_fingerprint, allow_exec, verifier, verifier_available, verifier_test_only, connections."""
        return call_json(lib.apssh_access_service_info, self.pointer)

    def set_allow_exec(self, allow: bool) -> None:
        check(lib.apssh_access_service_set_allow_exec(self.pointer, 1 if allow else 0))

    def accept(self, session_id: bytes) -> None:
        """Prijme prichozi relaci (udalost incoming_session s application "apssh") a obslouzi ji ve vlakne sluzby."""
        check(lib.apssh_access_service_accept(self.pointer, *data(session_id)))

    def grants(self) -> list:
        """Zarizeni s povolenim: [{device_id, granted_at_ms}]."""
        return call_json(lib.apssh_access_service_grants, self.pointer)

    def revoke(self, device_id: bytes) -> None:
        """Odvola povoleni zarizeni a zavre jeho bezici relace. Vyjimka NotFound, kdyz povoleni nema."""
        check(lib.apssh_access_service_revoke(self.pointer, *data(device_id)))

    def revoke_all(self) -> int:
        count = ffi.new("int32_t*")
        check(lib.apssh_access_service_revoke_all(self.pointer, count))
        return int(count[0])
