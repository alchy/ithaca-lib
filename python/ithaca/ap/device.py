"""Fasada `ithaca.ap` pro Python: zarizeni s profilem na disku (`Device`) a koncove sifrovana relace (`Session`).

@component ap-python
@purpose Tridy Device (profil na disku, spojeni s relay, registrace, pridani zarizeni v4, seznam zarizeni, pozvanky, schranka, relace) a Session nad funkcemi ap_device_* C API.
@depends -

Jedina trida, kterou potrebuje vetsina aplikaci nad protokolem ap:

    >>> from ithaca import ap
    >>> with ap.Device(profile="/var/lib/moje-app/zarizeni") as device:
    ...     device.set_setting("name", "Pracovni-notebook")
    ...     device.set_setting("relay", "relay.example.org")
    ...     device.connect()
    ...     device.wait_connected(20_000)
    ...     device.register_account("jana@example.org")
    ...     with device.connect_to(peer_id, "mojeapp") as session:
    ...         session.wait_open(30_000)
    ...         session.send(b"ahoj")
    ...         payload, info = session.receive(1000)

Vychozi verze ridicich zprav je verze 4 (ucetne vazane parovani `ap-ka/2` s QR/SAS zavazkem,
`require_pairing_commitment=True`, pozvanky s `peer_user_id` a `result_box`, push a offline
schranka). Vse, co se o uctu a seznamu zmeni, uklada knihovna do profilu sama.
"""
from __future__ import annotations

import asyncio
import json
import os
from collections.abc import Mapping, Sequence
from types import TracebackType
from typing import Any

from . import _native
from ._native import BytesLike, Record, call_bytes, call_json, check, data, ffi, json_argument, lib, text
from .core import HardwareKeys, _Handle, _release_hardware_binding, p256_der_to_raw64
from .errors import ApError, PeerOfflineError

PathLike = str | os.PathLike[str]

__all__ = ["Device", "Session"]


class Session(_Handle):
    """Koncove sifrovana relace s jinym zarizenim (proudy bajtu nad Noise NN + AES-GCM).

    Vznika z `Device.connect_to()` nebo `Device.accept_incoming()`. Podporuje `with` blok.
    `wait_open()` a `receive()` smi v jednu chvili volat jen jedno vlakno; `send()`, `state()`,
    `close()` a `wake()` lze volat z libovolneho vlakna.
    """

    _free = staticmethod(lib.ap_device_session_free)

    def __exit__(
        self,
        exc_type: type[BaseException] | None,
        exc: BaseException | None,
        tb: TracebackType | None,
    ) -> None:
        try:
            if self._pointer is not None:
                self.close()
        finally:
            self.free()

    def wait_open(self, timeout_ms: int = 30_000) -> None:
        """Ceka na dokonceni oboustranneho overeni protejsku (`Timeout`, `Io`, `VerificationFailedError`)."""
        check(lib.ap_device_session_wait_open(self.pointer, timeout_ms))

    def send(self, payload: BytesLike) -> None:
        """Odesle data protejsku; pri zahlcene lince blokuje (zpetny tlak)."""
        check(lib.ap_device_session_send(self.pointer, *data(payload)))

    def receive(self, timeout_ms: int = 0) -> tuple[bytes, Record]:
        """Vrati `(data, info)` nejdele do `timeout_ms` (0 = neceka, < 0 = bez meze).

        Pole `info`: `closed` (relace skoncila a vse je precteno), `clean`, `reason`, `failure`,
        `woken` (`True`, kdyz cekani probudil `wake()`).
        """
        info = ffi.new("ap_buffer*")
        received = ffi.new("ap_buffer*")
        check(lib.ap_device_session_receive(self.pointer, timeout_ms, info, received))
        return _native.take(received), _native.decode(json.loads(_native.take(info).decode("utf-8")))

    def state(self) -> Record:
        """Snimek stavu relace (`session_id`, `peer_device_id`, `peer_name`, `application`, `incoming`, `path`, `state`, `bytes_sent`, `bytes_received`, `stopped`)."""
        return call_json(lib.ap_device_session_state, self.pointer)

    def close(self) -> None:
        """Radne uzavre relaci."""
        check(lib.ap_device_session_close(self.pointer))

    def wake(self) -> None:
        """Probudi blokujici `receive()` jineho vlakna (vrati `info.woken == True`); thread-safe."""
        check(lib.ap_device_session_wake(self.pointer))

    async def wait_open_async(self, timeout_ms: int = 30_000) -> None:
        """Asynchronni varianta `wait_open()` pro `asyncio`."""
        await asyncio.to_thread(self.wait_open, timeout_ms)

    async def send_async(self, payload: BytesLike) -> None:
        """Asynchronni varianta `send()` pro `asyncio`."""
        await asyncio.to_thread(self.send, payload)

    async def receive_async(self, timeout_ms: int = 1000) -> tuple[bytes, Record]:
        """Asynchronni varianta `receive()` pro `asyncio`."""
        return await asyncio.to_thread(self.receive, timeout_ms)


class Device(_Handle):
    """Jedno zarizeni: profil na disku, ridici spojeni s bránou a koncove sifrovane relace.

    Podporuje context manager `with ap.Device(profile=...) as dev:`.
    Vychozi nastaveni pouziva protokol v4 (`protocol_versions=[4]`, `require_pairing_commitment=True`),
    takze registrace, ucetne vazane parovani `ap-ka/2` (QR/SAS), pozvanky s `peer_user_id` a
    `result_box`, push i offline schranka funguji ihned bez dalsi konfigurace.

    Metody lze volat z vice vlaken; `free()` nesmi bezet soubezne s jinym volanim nad stejnou instanci.
    """

    _free = staticmethod(lib.ap_device_free)

    def __init__(
        self,
        profile: PathLike | None = None,
        *,
        create: bool = True,
        log: bool = True,
        transport: Mapping[str, Any] | None = None,
        reconnect: Mapping[str, Any] | None = None,
        client_role_applications: Sequence[str] | None = None,
        contact_applications: Sequence[str] | None = None,
        default_realm: str | None = None,
        primary_service_key_pin: BytesLike | None = None,
        secondary_relay: Mapping[str, Any] | None = None,
        require_service_key_pin: bool = False,
        invisible: bool = False,
        allow_phone_user_key: bool = False,
        hardware_keys: HardwareKeys | None = None,
        callbacks: Any = None,
        protocol_versions: Sequence[int] | None = None,
        require_pairing_commitment: bool = True,
        verify_dns_pin: bool = False,
        key_store: str = "software",
    ) -> None:
        if hardware_keys is not None and callbacks is not None:
            raise ValueError("specify at most one of hardware_keys and callbacks")
        key_adapter = hardware_keys if hardware_keys is not None else callbacks
        options: dict[str, Any] = {
            "profile": None if profile is None else os.fspath(profile),
            "create": bool(create),
            "log": bool(log),
            "transport": None if transport is None else dict(transport),
            "reconnect": None if reconnect is None else dict(reconnect),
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
            options["primary_service_key_pin"] = bytes(primary_service_key_pin)
        if secondary_relay is not None:
            options["secondary_relay"] = dict(secondary_relay)
        if protocol_versions is not None:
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

    # --- bezpecnost brany, kontakty a klice ---

    def set_primary_pin(self, service_key: BytesLike | None) -> None:
        """Nastavi nebo zrusi (`None`) Zero-TOFU pin verejneho X25519 klice primarni brany (32 B)."""
        if service_key is None:
            check(lib.ap_device_set_primary_pin(self.pointer, ffi.NULL, 0))
        else:
            check(lib.ap_device_set_primary_pin(self.pointer, *data(service_key)))

    def set_secondary_relay(self, relay: str | None, service_key: BytesLike | None = None) -> None:
        """Nastavi nebo zrusi (`relay=None`) sekundarni branu pro Active-Passive failover."""
        c_relay = ffi.NULL if relay is None else text(relay)
        c_key = (ffi.NULL, 0) if service_key is None else data(service_key)
        check(lib.ap_device_set_secondary_relay(self.pointer, c_relay, *c_key))

    def set_invisible(self, invisible: bool) -> None:
        """Zapne nebo vypne invisible rezim (potlaci automaticke `route_share` mereni; lze i pred `connect()`)."""
        check(lib.ap_device_set_invisible(self.pointer, 1 if invisible else 0))

    def set_contact_peers(self, peers: Sequence[Mapping[str, Any]]) -> None:
        """Nastavi seznam overenych zarizeni cizich kontaktu.

        Kazdy zaznam: `{"device_id": bytes, "signing_key": bytes, "user_fp": bytes, ...}` a pro
        `seal_to_device()` take `"key_agreement_key"`, `"key_agreement_signature"` (`ap-ka/2`),
        `"realm"` a `"user_id"`.
        """
        check(lib.ap_device_set_contact_peers(self.pointer, *json_argument([dict(p) for p in peers])))

    def delete_hardware_keys(self) -> None:
        """Smaze klice ulozene ve vnejsim nebo hardwarovem ulozisti zarizeni."""
        check(lib.ap_device_delete_hardware_keys(self.pointer))

    @staticmethod
    def p256_der_to_raw64(der_signature: BytesLike) -> bytes:
        """Prisny prevod podpisu ECDSA-P256 z ASN.1 DER na kanonicky 64B surovy podpis `r || s` (Low-S)."""
        return p256_der_to_raw64(der_signature)

    @staticmethod
    def last_error_info() -> Record:
        """Strukturovana diagnostika posledni chyby tohoto vlakna (`code`, `error_name`, `category`, `detail`)."""
        return _native.last_error_info()

    # --- stav a nastaveni ---

    @property
    def gateway_state(self) -> str:
        """Stav spojeni s branou: `'unconfigured'`, `'connecting'`, `'connected_primary'`, `'connected_secondary'`, `'offline_retrying'` nebo `'pin_mismatch_mitm'`."""
        return str(self.status().gateway_state)

    @property
    def invisible(self) -> bool:
        """`True`, pokud je zapnuty invisible rezim."""
        return bool(self.status().invisible)

    def status(self) -> Record:
        """Kompletni snimek stavu profilu, registrace, brany, pinu a vyjednane verze protokolu."""
        return call_json(lib.ap_device_status, self.pointer)

    def self_user_key(self) -> bytes:
        """Verejny klic uctu z profilu (65 B P-256 SEC1 uncompressed); bez spojeni (`NotFoundError` bez uctu)."""
        return call_bytes(lib.ap_device_self_user_key, self.pointer)

    def signed_device_list(self) -> bytes:
        """Drzeny podepsany seznam zarizeni uctu (`signed_device_list`); bez spojeni (`NotFoundError` bez uctu)."""
        return call_bytes(lib.ap_device_signed_device_list, self.pointer)

    def profile_created(self) -> bool:
        """`True`, pokud profil zalozilo toto otevreni (prvni spusteni)."""
        created = ffi.new("int32_t*")
        check(lib.ap_device_profile_created(self.pointer, created))
        return bool(created[0])

    def set_setting(self, key: str, value: str) -> None:
        """Nastavi polozku profilu (`name`, `device_class`, `role`, `relay`, `realm`, `log.level`, `language`, `proxy`, `direct`)."""
        check(lib.ap_device_set_setting(self.pointer, text(key), text(value)))

    # --- spojeni ---

    def connect(self) -> None:
        """Overi `compat`, pripne/overi klic brany (`VerificationFailedError` pri neshode) a spusti ridici spojeni."""
        check(lib.ap_device_connect(self.pointer))

    def wait_connected(self, timeout_ms: int = 20_000) -> None:
        """Ceka na vyrizene `hello` (`Timeout` nebo `Io` pri trvalem selhani)."""
        check(lib.ap_device_wait_connected(self.pointer, timeout_ms))

    def disconnect(self) -> None:
        """Radne uzavre ridici spojeni (`bye`); otevrene datove relace bezi dal."""
        check(lib.ap_device_disconnect(self.pointer))

    def reconnect_now(self) -> None:
        """Preskoci cekani na dalsi pokus o znovupripojeni (napr. po zmene site)."""
        check(lib.ap_device_reconnect_now(self.pointer))

    def wait_events(self, timeout_ms: int = 0) -> list[Record]:
        """Vrati udalosti v poradi vzniku; ceka nejdele `timeout_ms` (0 = neceka, < 0 = bez meze)."""
        return call_json(lib.ap_device_wait_events, self.pointer, timeout_ms)

    async def wait_events_async(self, timeout_ms: int = 1000) -> list[Record]:
        """Asynchronni varianta `wait_events()` pro `asyncio`."""
        return await asyncio.to_thread(self.wait_events, timeout_ms)

    # --- registrace (R1) a parovani dalsiho zarizeni (R2 v4) ---

    def register_account(self, email: str) -> None:
        """Zahaji registraci noveho uctu (R1) -> `registration_started`, `registration_email_confirmed`."""
        check(lib.ap_device_register_account(self.pointer, text(email)))

    def complete_registration(self, totp_code: str) -> None:
        """Dokonci registraci overenim 6mistneho TOTP kodu -> `registration_completed`."""
        check(lib.ap_device_complete_registration(self.pointer, text(totp_code)))

    def cancel_registration(self) -> None:
        """Zrusi rozpracovanou registraci -> `registration_ended`."""
        check(lib.ap_device_cancel_registration(self.pointer))

    def request_device_add(self, email: str) -> None:
        """Nove zarizeni: zahaji zadost o pridani do uctu (protokol v4 se zavazkem) -> `device_add_started`."""
        check(lib.ap_device_request_device_add(self.pointer, text(email)))

    def confirm_device_add(self, totp_code: str) -> None:
        """Nove zarizeni: potvrdi TOTP kod uctu -> `pairing_code_ready` (vcetne `pairing_qr`)."""
        check(lib.ap_device_confirm_device_add(self.pointer, text(totp_code)))

    def confirm_pairing_code(self) -> None:
        """Nove zarizeni: uzivatel potvrdil shodu QR/SAS kodu -> umozni prijeti uctu (`device_add_completed`)."""
        check(lib.ap_device_confirm_pairing_code(self.pointer))

    def discard_device_add(self) -> None:
        """Nove zarizeni: zahodi probihajici parovani -> `device_add_ended` (`reason == 'discarded'`)."""
        check(lib.ap_device_discard_device_add(self.pointer))

    def pending_requests(self) -> list[Record]:
        """Schvalujici pocitac: zadosti o pridani zarizeni cekajici na rozhodnuti."""
        return call_json(lib.ap_device_pending_requests, self.pointer)

    def claim_device_add(self, pairing_id: BytesLike) -> None:
        """Schvalujici pocitac: otevre zadost a posle `nonce_a` -> `pairing_sas_ready` | `pairing_commit_mismatch`."""
        check(lib.ap_device_claim_device_add(self.pointer, *data(pairing_id)))

    def verify_pairing_qr(self, pairing_id: BytesLike, qr_text: str) -> None:
        """Schvalujici pocitac: overi naskenovany QR text noveho zarizeni (`VerificationFailedError` = podvrh)."""
        check(lib.ap_device_verify_pairing_qr(self.pointer, *data(pairing_id), text(qr_text)))

    def confirm_pairing_sas(self, pairing_id: BytesLike) -> None:
        """Schvalujici pocitac (zalozni cesta bez QR): uzivatel potvrdil shodu 6mistneho SAS kodu."""
        check(lib.ap_device_confirm_pairing_sas(self.pointer, *data(pairing_id)))

    def approve_device_add(self, pairing_id: BytesLike) -> None:
        """Schvalujici pocitac: schvali zadost (az po overenem QR nebo `confirm_pairing_sas()`)."""
        check(lib.ap_device_approve_device_add(self.pointer, *data(pairing_id)))

    def reject_device_add(self, pairing_id: BytesLike) -> None:
        """Schvalujici pocitac: zamitne zadost o pridani zarizeni."""
        check(lib.ap_device_reject_device_add(self.pointer, *data(pairing_id)))

    # --- push a offline schranka ---

    def register_push(self, platform: str, token: str) -> None:
        """Zaregistruje push token zarizeni (`platform`: `'fcm'` | `'apns'`; token je tajemstvi)."""
        check(lib.ap_device_register_push(self.pointer, text(platform), text(token)))

    def unregister_push(self) -> None:
        """Zruší registraci push tokenu zarizeni -> `push_unregistered`."""
        check(lib.ap_device_unregister_push(self.pointer))

    def mailbox_put(self, target_device_id: BytesLike, box: BytesLike, expires_in: int = 604_800) -> None:
        """Ulozi zapeceteny box (1..32768 B) do offline schranky cile -> `mailbox_stored`."""
        check(lib.ap_device_mailbox_put(self.pointer, *data(target_device_id), *data(box), expires_in))

    def seal_to_device(
        self,
        target_device_id: BytesLike,
        plaintext: BytesLike,
        associated_data: BytesLike,
    ) -> bytes:
        """Zapeceti box pro cil z drzeneho seznamu uctu nebo overenych kontaktu (`ap-ka/2` se overi)."""
        return call_bytes(
            lib.ap_device_seal_to_device,
            self.pointer,
            *data(target_device_id),
            *data(plaintext),
            *data(associated_data),
        )

    def open_from_device(self, sealed: BytesLike, associated_data: BytesLike) -> bytes:
        """Otevre box zapeceteny pro toto zarizeni klici profilu."""
        return call_bytes(lib.ap_device_open_from_device, self.pointer, *data(sealed), *data(associated_data))

    def mailbox_fetch(self, max_items: int = 64) -> None:
        """Stahne nejstarsi polozky offline schranky (1..64) -> `mailbox_fetched`."""
        check(lib.ap_device_mailbox_fetch(self.pointer, max_items))

    def mailbox_ack(self, item_ids: Sequence[BytesLike]) -> None:
        """Potvrdi a smaze zpracovane polozky schranky (1..64 16B identifikatoru) -> `mailbox_acked`."""
        check(lib.ap_device_mailbox_ack(self.pointer, *data(b"".join(bytes(i) for i in item_ids))))

    # --- sprava zarizeni uctu ---

    def devices(self) -> list[Record]:
        """Seznam zarizeni uctu z podepsaneho seznamu (vcetne overenych klicu) doplneny o stav od relay."""
        return call_json(lib.ap_device_devices, self.pointer)

    def set_own_device_name(self, name: str) -> None:
        """Zmeni jmeno tohoto zarizeni pred registraci / pridanim (i za beziciho spojeni; bez uctu)."""
        check(lib.ap_device_set_own_device_name(self.pointer, text(name)))

    def rename(self, device_id: BytesLike, name: str) -> None:
        """Prejmenuje zarizeni v seznamu uctu; plati po potvrzeni relay (`devices_changed`)."""
        check(lib.ap_device_rename(self.pointer, *data(device_id), text(name)))

    def revoke(self, device_id: BytesLike) -> None:
        """Odvola zarizeni uctu; plati po potvrzeni relay (`devices_changed`), relace zavre hned."""
        check(lib.ap_device_revoke(self.pointer, *data(device_id)))

    def reset_account(self) -> None:
        """Smaze ucet z profilu (identita zarizeni zustava; pouze bez spojeni)."""
        check(lib.ap_device_reset_account(self.pointer))

    def forget_service_key(self) -> None:
        """Zapomene pripnuty klic brany (pouze pro profil bez uctu a bez spojeni)."""
        check(lib.ap_device_forget_service_key(self.pointer))

    # --- pozvanky kontaktu a skupinove hrany ---

    def invite_create(self, handle: BytesLike, box: BytesLike) -> None:
        """Vytvori pozvanku kontaktu (`handle` 8 B, `box` 1..16384 B) -> `invite_created`."""
        check(lib.ap_device_invite_create(self.pointer, *data(handle), *data(box)))

    def invite_cancel(self, handle: BytesLike) -> None:
        """Zrusi cekajici pozvanku -> `invite_cancel_completed`."""
        check(lib.ap_device_invite_cancel(self.pointer, *data(handle)))

    def invite_fetch(self, handle: BytesLike) -> None:
        """Stahne pozvanku -> `invite_fetched` (ve v4 vcetne `peer_user_id`)."""
        check(lib.ap_device_invite_fetch(self.pointer, *data(handle)))

    def invite_accept(self, handle: BytesLike, box: BytesLike) -> None:
        """Prijme pozvanku s odpovednim boxem -> `invite_accepted`."""
        check(lib.ap_device_invite_accept(self.pointer, *data(handle), *data(box)))

    def invite_done(self, handle: BytesLike, box: BytesLike | None = None) -> None:
        """Dokonci pozvanku; volitelny `box` (1..256 B) je neprusvitny box vysledku pro prijemce."""
        if box is None:
            check(lib.ap_device_invite_done(self.pointer, *data(handle)))
        else:
            check(lib.ap_device_invite_done_box(self.pointer, *data(handle), *data(box)))

    def invite_reject(self, handle: BytesLike) -> None:
        """Odmitne pozvanku -> `invite_rejected`."""
        check(lib.ap_device_invite_reject(self.pointer, *data(handle)))

    def invite_status(self, handle: BytesLike) -> None:
        """Dotaze stav pozvanky -> `invite_status_received`."""
        check(lib.ap_device_invite_status(self.pointer, *data(handle)))

    def contact_remove(self, peer_user_id: str) -> None:
        """Odebere hranu kontaktu na relay -> `contact_removed`."""
        check(lib.ap_device_contact_remove(self.pointer, text(peer_user_id)))

    def group_edges_sync(self, group_id: str, member_user_ids: Sequence[str], remove: bool = False) -> None:
        """Synchronizuje clenske hrany skupiny na relay (`remove=True` hrany odebere) -> `group_edges_synced`."""
        check(
            lib.ap_device_group_edges_sync(
                self.pointer,
                text(group_id),
                *json_argument(list(member_user_ids)),
                1 if remove else 0,
            )
        )

    # --- relace ---

    def connect_to(
        self,
        device_id: BytesLike,
        application: str,
        timeout_ms: int = 30_000,
        *,
        typed_failure: bool = True,
        with_retry_after: bool = True,
    ) -> Session:
        """Otevre koncove sifrovanou relaci se zarizenim uctu nebo overenym kontaktem.

        Po navratu overi protejsek `Session.wait_open()`. Pri chybe nese vyjimka `err.failure`
        (`'peer_offline'`, `'throttled'`, `'not_allowed'`, `'timeout'`, ...) a `err.retry_after`;
        pro cil bez spojeni vyvola primo `PeerOfflineError` (podtrida `NotFoundError`).
        """
        out = ffi.new("ap_device_session**")
        if not typed_failure:
            check(lib.ap_device_connect_to(self.pointer, *data(device_id), text(application), timeout_ms, out))
            return Session(out[0])
        failure = ffi.new("int32_t*")
        retry_after = ffi.new("uint32_t*")
        if with_retry_after:
            code = lib.ap_device_connect_to_retry_after(
                self.pointer, *data(device_id), text(application), timeout_ms, out, failure, retry_after
            )
        else:
            code = lib.ap_device_connect_to_failure(
                self.pointer, *data(device_id), text(application), timeout_ms, out, failure
            )
        if code != 0:
            reason = ffi.string(lib.ap_connect_failure_name(failure[0])).decode("ascii")
            try:
                check(code)
            except ApError as error:
                if reason == "peer_offline":
                    raised = PeerOfflineError(error.code, error.name, error.message)
                    raised.failure = reason
                    raised.retry_after = int(retry_after[0])
                    raise raised from None
                error.failure = reason
                error.retry_after = int(retry_after[0])
                raise
        return Session(out[0])

    async def connect_to_async(
        self,
        device_id: BytesLike,
        application: str,
        timeout_ms: int = 30_000,
    ) -> Session:
        """Asynchronni varianta `connect_to()` pro `asyncio`."""
        return await asyncio.to_thread(self.connect_to, device_id, application, timeout_ms)

    def accept_incoming(self, session_id: BytesLike) -> Session:
        """Prijme prichozi relaci z udalosti `incoming_session` (`session_id` 16 B)."""
        out = ffi.new("ap_device_session**")
        check(lib.ap_device_accept_incoming(self.pointer, *data(session_id), out))
        return Session(out[0])

    def reject_incoming(self, session_id: BytesLike) -> None:
        """Odmitne cekajici prichozi relaci (`session_id` 16 B)."""
        check(lib.ap_device_reject_incoming(self.pointer, *data(session_id)))

    def pending_incoming(self) -> list[Record]:
        """Seznam prichozich zadosti o relaci cekajicich na prijeti ci odmitnuti."""
        return call_json(lib.ap_device_pending_incoming, self.pointer)

    def sessions(self) -> list[Record]:
        """Seznam prave otevrenych relaci zarizeni."""
        return call_json(lib.ap_device_sessions, self.pointer)
