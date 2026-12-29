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
from ._native import Record, call_bytes, call_json, check, data, ffi, json_argument, lib, text
from .errors import ApError, PeerOfflineError
from .core import HardwareKeys, _Handle, _release_hardware_binding, p256_der_to_raw64


class Session(_Handle):
    """Relace s jinym zarizenim (sifrovany proud bajtu od konce ke konci).

    Vznika z Device.connect_to() / Device.accept_incoming(). Podporuje `with dev.connect_to(...) as session:`.
    wait_open() a receive() smi v jednu chvili volat jen jedno vlakno; send(), state() a wake() libovolne."""

    _free = staticmethod(lib.ap_device_session_free)

    def __exit__(self, *unused):
        try:
            if self._pointer is not None:
                self.close()
        finally:
            self.free()

    def wait_open(self, timeout_ms: int = 30000) -> None:
        """Ceka, az je protejsek overeny. Vyjimky: Timeout, Io, VerificationFailedError (text nese duvod)."""
        check(lib.ap_device_session_wait_open(self.pointer, timeout_ms))

    def send(self, payload: bytes) -> None:
        """Data protejsku; pri zahlcene lince ceka (zpetny tlak)."""
        check(lib.ap_device_session_send(self.pointer, *data(payload)))

    def receive(self, timeout_ms: int = 0) -> tuple:
        """(data, info): ceka nejdele timeout_ms (0 = neceka, < 0 = bez meze) na data, konec nebo wake().
        info: closed (relace skoncila a vse je precteno), clean, reason, failure, woken (receive
        skoncil kvuli wake(); data smi byt i tak neprazdna)."""
        info = ffi.new("ap_buffer*")
        received = ffi.new("ap_buffer*")
        check(lib.ap_device_session_receive(self.pointer, timeout_ms, info, received))
        return _native.take(received), _native.decode(json.loads(_native.take(info).decode("utf-8")))

    def state(self) -> Record:
        """session_id, peer_device_id, peer_name, application, incoming, state (handshake | open |
        closed), bytes_sent, bytes_received, stopped."""
        return call_json(lib.ap_device_session_state, self.pointer)

    def close(self) -> None:
        """Radne zavreni."""
        check(lib.ap_device_session_close(self.pointer))

    def wake(self) -> None:
        """Probudi receive() jineho vlakna: vrati se hned s info.woken = True. Kdyz nikdo neceka,
        probuzeni se zapamatuje pro pristi receive(). Smi volat libovolne vlakno (i soucasne s
        receive()); po close() nic nedela."""
        check(lib.ap_device_session_wake(self.pointer))

    async def wait_open_async(self, timeout_ms: int = 30000) -> None:
        await asyncio.to_thread(self.wait_open, timeout_ms)

    async def send_async(self, payload: bytes) -> None:
        await asyncio.to_thread(self.send, payload)

    async def receive_async(self, timeout_ms: int = 1000) -> tuple:
        return await asyncio.to_thread(self.receive, timeout_ms)


class Device(_Handle):
    """Jedno zarizeni: profil na disku + ridici spojeni + relace.

    Podporuje context manager `with ap.Device(...) as dev:`.
    profile: slozka profilu (None = promenna ITHACA_CONFIG_DIR, jinak vychozi slozka uzivatele);
    kazda slozka je samostatne zarizeni a smi ji mit otevrenou jediny proces (jinak vyjimka Busy).
    create=False: profil musi existovat. log=True: log do <profil>/ap.log.
    transport / reconnect: jako u ap.core.Connection (testy: {"test_root": ...}).
    verify_dns_pin=True: pin primarniho relay z DNS TXT _ap.<domena> (bez zaznamu a bez ulozeneho pinu
    connect() selze, zadne TOFU). key_store="platform": klice zarizeni v ulozisti OS (vyzaduje profile).
    Metody smi volat vice vlaken; free() ne behem jineho volani."""

    _free = staticmethod(lib.ap_device_free)

    def __init__(self, profile: str | None = None, *, create: bool = True, log: bool = True,
                 transport: dict | None = None, reconnect: dict | None = None,
                 client_role_applications: list | None = None, contact_applications: list | None = None,
                 default_realm: str | None = None, primary_service_key_pin: bytes | None = None,
                 secondary_relay: dict | None = None, require_service_key_pin: bool = False,
                 invisible: bool = False, allow_phone_user_key: bool = False,
                 hardware_keys: HardwareKeys | None = None, callbacks=None,
                 protocol_versions: list | None = None, require_pairing_commitment: bool = False,
                 verify_dns_pin: bool = False, key_store: str = "software"):
        if hardware_keys is not None and callbacks is not None:
            raise ValueError("specify at most one of hardware_keys and callbacks")
        key_adapter = hardware_keys if hardware_keys is not None else callbacks
        options = {
            "profile": None if profile is None else str(profile),
            "create": create,
            "log": log,
            "transport": transport,
            "reconnect": reconnect,
            "client_role_applications": None if client_role_applications is None else list(client_role_applications),
            "contact_applications": None if contact_applications is None else list(contact_applications),
            "allow_phone_user_key": bool(allow_phone_user_key),
            "require_service_key_pin": bool(require_service_key_pin),
            "invisible": bool(invisible),
            "require_pairing_commitment": bool(require_pairing_commitment),
            "verify_dns_pin": bool(verify_dns_pin),
            "key_store": key_store,
        }
        if default_realm is not None:
            options["default_realm"] = default_realm
        if primary_service_key_pin is not None:
            options["primary_service_key_pin"] = primary_service_key_pin
        if secondary_relay is not None:
            options["secondary_relay"] = dict(secondary_relay)
        if protocol_versions is not None:
            # [1, 2] zapne parovani se zavazkem (QR / kratky kod), offline schranku a push.
            options["protocol_versions"] = [int(version) for version in protocol_versions]
        out = ffi.new("ap_device**")
        if key_adapter is None:
            check(lib.ap_device_open(*json_argument(options), out))
        elif isinstance(key_adapter, HardwareKeys):
            c_callbacks, token = key_adapter._make_c_callbacks()
            try:
                check(lib.ap_device_open_with_keys(*json_argument(options), c_callbacks, out))
            except Exception:
                _release_hardware_binding(token)
                raise
        else:
            check(lib.ap_device_open_with_keys(*json_argument(options), key_adapter, out))
        super().__init__(out[0])

    def set_primary_pin(self, service_key: bytes | None) -> None:
        if service_key is None:
            check(lib.ap_device_set_primary_pin(self.pointer, ffi.NULL, 0))
        else:
            check(lib.ap_device_set_primary_pin(self.pointer, *data(service_key)))

    def set_secondary_relay(self, relay: str | None, service_key: bytes | None = None) -> None:
        """Nastavi nebo smaze sekundarni relay pro Active-Passive failover (relay=None sekundarni relay zrusi)."""
        c_relay = ffi.NULL if relay is None else text(relay)
        c_key = (ffi.NULL, 0) if service_key is None else data(service_key)
        check(lib.ap_device_set_secondary_relay(self.pointer, c_relay, *c_key))

    def set_invisible(self, invisible: bool) -> None:
        """Zapne nebo vypne invisible rezim (potlaceni automatickeho route_share mereni; lze i pred connect)."""
        check(lib.ap_device_set_invisible(self.pointer, 1 if invisible else 0))

    def set_contact_peers(self, peers: list) -> None:
        """Nastavi overena zarizeni kontaktu: [{"device_id":bytes,"signing_key":bytes,"key_agreement_key":bytes,
        "key_agreement_signature":bytes,"realm":str,"user_id":str,"user_fp":bytes}]. realm a user_id jsou ucet
        kontaktu z pripnuteho zaznamu. seal_to_device kontaktu vyzaduje podpis dohodoveho klice pro tento ucet
        (ap-ka/2; bez podpisu nebo uctu NotFoundError, s neplatnym VerificationFailedError)."""
        check(lib.ap_device_set_contact_peers(self.pointer, *json_argument(list(peers))))

    def delete_hardware_keys(self) -> None:
        """Smaze klice ulozene ve vnejsim/HW ulozisti zarizeni."""
        check(lib.ap_device_delete_hardware_keys(self.pointer))

    @staticmethod
    def p256_der_to_raw64(der_signature: bytes) -> bytes:
        """Prisny prevod podpisu ECDSA-P256 z ASN.1 DER na kanonicky 64B surovy podpis r || s (Low-S)."""
        return p256_der_to_raw64(der_signature)

    @staticmethod
    def last_error_info() -> Record:
        """Strukturovana diagnostika posledni chyby tohoto vlakna: code, error_name, category, detail."""
        return _native.last_error_info()

    # --- stav a nastaveni ---

    @property
    def gateway_state(self) -> str:
        """Stav spojeni s branou: unconfigured | connecting | connected_primary | connected_secondary | offline_retrying | pin_mismatch_mitm."""
        return self.status().gateway_state

    @property
    def invisible(self) -> bool:
        """Zda je zapnuty invisible rezim zarizeni."""
        return bool(self.status().invisible)

    def status(self) -> Record:
        """directory, version, device_id, key_store, settings, registration (unregistered |
        registered | lost), user_id, safety_code, device_list_version, device_count, service_pin,
        started, link, connected, gateway_state, invisible, attempt, close_reason, pending, pairing_code,
        pin_source (none | manual | dns_txt | dns_txt_dnssec | stored | tofu), primary_pin_mismatch, dns_pin."""
        return call_json(lib.ap_device_status, self.pointer)

    def self_user_key(self) -> bytes:
        """Verejny klic uzivatele (uctu) z profilu: 65 B P-256 nekomprimovany (0x04 || X || Y). Z nej
        aplikace sestavi bezpecnostni kod kontaktu; status().safety_code je jeho otisk. Bez spojeni.
        NotFoundError = profil ucet nema (registrace ani pridani zarizeni jeste neskoncilo)."""
        return call_bytes(lib.ap_device_self_user_key, self.pointer)

    def signed_device_list(self) -> bytes:
        """Bajty drzeneho podepsaneho seznamu zarizeni uctu (signed_device_list); rozbor v ithaca.ap.core.
        Bez spojeni. NotFoundError = profil ucet nema."""
        return call_bytes(lib.ap_device_signed_device_list, self.pointer)

    def profile_created(self) -> bool:
        """True = profil zalozilo toto otevreni (prvni spusteni), False = profil uz existoval."""
        created = ffi.new("int32_t*")
        check(lib.ap_device_profile_created(self.pointer, created))
        return bool(created[0])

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

    # --- verze 2: parovani se zavazkem (protocol_versions=[1, 2]; docs/ap/pairing.md) ---

    def claim_device_add(self, pairing_id: bytes) -> None:
        """Schvalujici zarizeni: uzivatel zadost otevrel. -> pairing_sas_ready {pairing_id, pairing_sas,
        approver: True} (kod porovnat s novym zarizenim) | pairing_commit_mismatch | operation_failed;
        pozdeji (od 11300) pairing_signature_invalid {pairing_id}, kdyz podpis noveho zarizeni neplati
        (device_add_challenge / already_resolved = resi jine zarizeni). Schvalit jde az po overenem QR
        (verify_pairing_qr) nebo po confirm_pairing_sas()."""
        check(lib.ap_device_claim_device_add(self.pointer, *data(pairing_id)))

    def confirm_pairing_sas(self, pairing_id: bytes) -> None:
        """Schvalujici zarizeni, cesta bez QR: uzivatel potvrdil, ze kratky kod z pairing_sas_ready se shoduje
        s kodem na novem zarizeni. Teprve pak projde approve_device_add(); InvalidArgumentError = kod jeste
        neni, neshoda QR nebo uz rozhodnuto."""
        check(lib.ap_device_confirm_pairing_sas(self.pointer, *data(pairing_id)))

    def verify_pairing_qr(self, pairing_id: bytes, qr_text: str) -> None:
        """Schvalujici zarizeni: overi QR naskenovany z noveho zarizeni (hlavni cesta misto opisovani kodu).
        VerificationFailedError = klice nesedi - zadost zamitnout; InvalidArgumentError = QR jine zadosti."""
        check(lib.ap_device_verify_pairing_qr(self.pointer, *data(pairing_id), text(qr_text)))

    # --- verze 2: push a offline schranka ---

    def register_push(self, platform: str, token: str) -> None:
        """platform "fcm" | "apns"; token je tajemstvi. -> push_registered."""
        check(lib.ap_device_register_push(self.pointer, text(platform), text(token)))

    def unregister_push(self) -> None:
        """-> push_unregistered."""
        check(lib.ap_device_unregister_push(self.pointer))

    def mailbox_put(self, target_device_id: bytes, box: bytes, expires_in: int = 604800) -> None:
        """Box (1..32768 B, zapecetit predem - relay do nej nevidi) do schranky cile.
        -> mailbox_stored {item_id, target_device_id, expires_at} | operation_failed {operation: "mailbox_put",
        error: "mailbox_full" | "not_allowed" | "throttled" | ...}."""
        check(lib.ap_device_mailbox_put(self.pointer, *data(target_device_id), *data(box), expires_in))

    def seal_to_device(self, target_device_id: bytes, plaintext: bytes, associated_data: bytes) -> bytes:
        """Zapeceti box pro cil schranky klici, ktere zarizeni drzi (cil ze seznamu uctu - podpis
        dohodoveho klice se overi - nebo kontakt s key_agreement_key). Obsah i associated_data urcuje
        aplikace; vysledek = len(plaintext) + 82 B. NotFoundError = cil bez znameho dohodoveho klice,
        VerificationFailedError = podpis v seznamu neplati."""
        return call_bytes(lib.ap_device_seal_to_device, self.pointer, *data(target_device_id), *data(plaintext),
                          *data(associated_data))

    def open_from_device(self, sealed: bytes, associated_data: bytes) -> bytes:
        """Otevre box zapeceteny pro toto zarizeni klici profilu. InvalidArgumentError, FormatError,
        VerificationFailedError = vadny nebo cizi box (zahodit a potvrdit); ApError "Device" /
        InternalError = docasne (nepotvrzovat, zkusit pozdeji)."""
        return call_bytes(lib.ap_device_open_from_device, self.pointer, *data(sealed), *data(associated_data))

    def mailbox_fetch(self, max_items: int = 64) -> None:
        """-> mailbox_fetched {items: [{item_id, from_device_id, box, stored_at, expires_at}], more}."""
        check(lib.ap_device_mailbox_fetch(self.pointer, max_items))

    def mailbox_ack(self, item_ids: list) -> None:
        """Smaze zpracovane polozky (seznam 16B id, 1..64). -> mailbox_acked {item_ids}."""
        check(lib.ap_device_mailbox_ack(self.pointer, *data(b"".join(bytes(i) for i in item_ids))))

    # --- zarizeni uctu ---

    def devices(self) -> list:
        """Zarizeni z podepsaneho seznamu (overeno) se stavem od relay (online, device_info - neovereno)."""
        return call_json(lib.ap_device_devices, self.pointer)

    def set_own_device_name(self, name: str) -> None:
        """Jmeno tohoto zarizeni pred registraci / pridanim do uctu (jen profil bez uctu; s uctem rename).
        Ulozi nastaveni "name" a bezicimu spojeni ho preda, takze ho ponese pristi register_account /
        request_device_add (za spojeni nove hello -> udalost connected znovu). Skonci-li to hello chybou
        (operation_failed "hello"), register_account / request_device_add vyhodi InvalidArgumentError,
        dokud se jmeno nezada znovu (i stejne). InvalidArgumentError: ucet existuje, registrace nebo
        pridani uz bezi, hello je na ceste, neplatne jmeno."""
        check(lib.ap_device_set_own_device_name(self.pointer, text(name)))

    def rename(self, device_id: bytes, name: str) -> None:
        """Nove jmeno zarizeni v seznamu; plati az po potvrzeni relay (devices_changed), jinak operation_failed "hello"."""
        check(lib.ap_device_rename(self.pointer, *data(device_id), text(name)))

    def revoke(self, device_id: bytes) -> None:
        """Odvola zarizeni uctu; plati az po potvrzeni relay (devices_changed). Odmitnuti relay nebo
        chybejici verdikt = operation_failed s operation "hello" (stale_list / unavailable): zopakovat."""
        check(lib.ap_device_revoke(self.pointer, *data(device_id)))

    def reset_account(self) -> None:
        check(lib.ap_device_reset_account(self.pointer))

    def forget_service_key(self) -> None:
        check(lib.ap_device_forget_service_key(self.pointer))

    # --- pozvanky kontaktu a sprava hran ---

    def invite_create(self, handle: bytes, box: bytes) -> None:
        check(lib.ap_device_invite_create(self.pointer, *data(handle), *data(box)))

    def invite_cancel(self, handle: bytes) -> None:
        check(lib.ap_device_invite_cancel(self.pointer, *data(handle)))

    def invite_fetch(self, handle: bytes) -> None:
        check(lib.ap_device_invite_fetch(self.pointer, *data(handle)))

    def invite_accept(self, handle: bytes, box: bytes) -> None:
        check(lib.ap_device_invite_accept(self.pointer, *data(handle), *data(box)))

    def invite_done(self, handle: bytes, box: bytes | None = None) -> None:
        """Dokonci pozvanku. `box` (verze 3, 1..256 B) = neprusvitny box vysledku pro prijemce;
        relay ho preda v udalosti invite_result_received / invite_status_received (pole "box", bytes). Bez vyjednane verze 3
        s boxem = chyba (AP_UNSUPPORTED)."""
        if box is None:
            check(lib.ap_device_invite_done(self.pointer, *data(handle)))
        else:
            check(lib.ap_device_invite_done_box(self.pointer, *data(handle), *data(box)))

    def invite_reject(self, handle: bytes) -> None:
        check(lib.ap_device_invite_reject(self.pointer, *data(handle)))

    def invite_status(self, handle: bytes) -> None:
        check(lib.ap_device_invite_status(self.pointer, *data(handle)))

    def contact_remove(self, peer_user_id: str) -> None:
        check(lib.ap_device_contact_remove(self.pointer, text(peer_user_id)))

    def group_edges_sync(self, group_id: str, member_user_ids: list, remove: bool = False) -> None:
        """Synchronizuje clenske hrany skupiny na relayi (pri remove=True hrany odebere)."""
        check(lib.ap_device_group_edges_sync(
            self.pointer, text(group_id), *json_argument(list(member_user_ids)), 1 if remove else 0))

    # --- relace ---

    def connect_to(self, device_id: bytes, application: str, timeout_ms: int = 30000, *,
                   typed_failure: bool = True, with_retry_after: bool = True) -> Session:
        """Spoji se se zarizenim uctu; na overeni protejsku ceka Session.wait_open().
        Chyba nese `failure` ("peer_offline", "not_allowed", "throttled", "timeout", ...) a `retry_after`
        (sekundy, po ktere relay zada dalsi pokus nezkouset; nenulove jen u "throttled" a "unavailable",
        limit plati pro cele zarizeni); cil bez spojeni je PeerOfflineError (podtrida NotFoundError).
        typed_failure=False = puvodni volani bez `failure` a `retry_after`; with_retry_after=False = volani
        ap_device_connect_to_failure (chyba nese `failure`, `retry_after` je vzdy 0; pred verzi 10900)."""
        out = ffi.new("ap_device_session**")
        if not typed_failure:
            check(lib.ap_device_connect_to(self.pointer, *data(device_id), text(application), timeout_ms, out))
            return Session(out[0])
        failure = ffi.new("int32_t*")
        retry_after = ffi.new("uint32_t*")
        if with_retry_after:
            code = lib.ap_device_connect_to_retry_after(self.pointer, *data(device_id), text(application), timeout_ms,
                                                        out, failure, retry_after)
        else:
            code = lib.ap_device_connect_to_failure(self.pointer, *data(device_id), text(application), timeout_ms, out,
                                                    failure)
        if code != 0:
            reason = ffi.string(lib.ap_connect_failure_name(failure[0])).decode("ascii")
            try:
                check(code)
            except ApError as error:
                if reason == "peer_offline":
                    raised = PeerOfflineError(error.code, error.name, error.message)
                    raised.failure = reason
                    raised.retry_after = retry_after[0]
                    raise raised from None
                error.failure = reason
                error.retry_after = retry_after[0]
                raise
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
