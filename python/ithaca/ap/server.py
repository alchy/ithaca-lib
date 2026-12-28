"""Jadro protokolu pro relay: jedno ridici spojeni = jeden ControlServer.

@component ap-python
@purpose Trida ControlServer (prikazy pro relay a jejich vysledky), typy Command a result() a tovarna create_relay_core nad C API.
@depends -

Deleni prace: knihovna drzi vse, co je videt na jednom spojeni (obal, kodek zprav, poradi kroku,
opravneni, overeni seznamu zarizeni, zapis udalosti do logu). Relay drzi jen stav sdileny mezi
spojenimi (ucty, seznamy, cekajici operace, meze, e-maily) a odpovida na prikazy:

    server.receive(data, now_ms)            # bajty ze site
    for command in server.take_commands():  # co ma relay udelat nad svym ulozistem
        if command.awaits_result:
            server.complete(command.id, result("ok", ...), now_ms)
    send(server.take_output())              # bajty do site
    write(server.take_log())                # zaznamy logu (jadro je uz zakodovalo)

Zadna operace neskonci bez vysledku prikazu: dokud relay nezavola complete(), zarizeni odpoved
nedostane. Popis prikazu a vysledku: docs/api/ap_python.md.
"""
from __future__ import annotations

from ._native import Record, call_bytes, call_json, check, data, ffi, json_argument, lib, text
from .core import _Handle, service_public_key

# Jmena prikazu (hodnota pole `command`).
COMMANDS = (
    "lookup_device", "store_device_list", "session_ready", "start_registration", "verify_registration_code",
    "create_account", "cancel_registration", "start_device_add", "verify_device_add_code", "approve_device_add",
    "reject_device_add", "open_session", "refresh_presence", "close_transport",
    "invite_create", "invite_cancel", "invite_fetch", "invite_accept", "invite_done",
    "invite_reject", "invite_status", "contact_remove", "group_edges_sync",
    # verze 2 (docs/ap/pairing.md, docs/ap/mailbox.md)
    "device_add_challenge", "device_add_reveal", "push_register", "push_unregister", "mailbox_put", "mailbox_fetch",
    "mailbox_ack",
    # verze 4 (pridani zarizeni vazane na ucet)
    "device_add_account", "device_add_signed",
)

# Stavy vysledku (hodnota `status`).
STATUSES = (
    "ok", "invalid", "not_allowed", "expired", "bad_code", "throttled", "realm_unknown", "realm_full", "realm_locked",
    "peer_offline", "already_resolved", "stale_list", "email_failed", "unavailable",
    "invite_invalid", "invite_expired", "contact_limit",
    "mailbox_full", "group_limit", "group_member_limit",   # verze 2
)

# Pole vysledku, ktera jadro prijima.
RESULT_FIELDS = frozenset({
    "retry_after", "limit", "user_id", "email", "id", "registration_code", "expires_at", "account", "realm_policy",
    "pending", "user_public_key", "account_reset", "session_token", "leg_node",
    "handle", "box", "expires_in", "outcome",
    "peer_user_id",   # verze 4: invite_fetch {box, expires_in, peer_user_id}
    "item_id", "items", "more",   # verze 2: mailbox_put {item_id, expires_at}, mailbox_fetch {items, more}
})


class Command(Record):
    """Prikaz pro relay: `id`, `awaits_result`, `command` a pole prikazu (bajty jako bytes)."""

    __slots__ = ()


def result(status: str = "ok", **fields) -> dict:
    """Vysledek prikazu. Neznamy stav nebo pole je chyba volajiciho (ValueError)."""
    if status not in STATUSES:
        raise ValueError("unknown status %r" % (status,))
    unknown = set(fields) - RESULT_FIELDS
    if unknown:
        raise ValueError("unknown result fields: %s" % ", ".join(sorted(unknown)))
    return {"status": status, **fields}


class ControlServer(_Handle):
    """Ridici spojeni na strane relay (L2 + L4 + L5) bez site a hodin."""

    _free = staticmethod(lib.ap_server_free)

    def __init__(self, config: dict, now_ms: int):
        out = ffi.new("ap_server**")
        check(lib.ap_server_create(*json_argument(config), now_ms, out))
        super().__init__(out[0])

    def receive(self, received: bytes, now_ms: int) -> None:
        check(lib.ap_server_receive(self.pointer, *data(received), now_ms))

    def take_output(self) -> bytes:
        return call_bytes(lib.ap_server_take_output, self.pointer)

    def tick(self, now_ms: int) -> None:
        check(lib.ap_server_tick(self.pointer, now_ms))

    def next_wake_ms(self) -> int:
        out = ffi.new("uint64_t*")
        check(lib.ap_server_next_wake_ms(self.pointer, out))
        return int(out[0])

    def transport_closed(self, reason: str = "network", now_ms: int | None = None) -> None:
        """Transport skoncil. reason: "peer" | "network" | "protocol" (zarizeni porusilo protokol
        transportu, napr. textova zprava WebSocketu; audit `disconnect` nese `protocol_error`).
        `now_ms` (nepovinny, i u notify / offer_notification / close) da zaznamum logu cas tohoto
        volani; bez nej nesou cas posledniho volani, ktere cas predalo."""
        if now_ms is None:
            check(lib.ap_server_transport_closed(self.pointer, text(reason)))
        else:
            check(lib.ap_server_transport_closed_at(self.pointer, text(reason), now_ms))

    def take_commands(self) -> list:
        return [Command(command) for command in call_json(lib.ap_server_take_commands, self.pointer)]

    def complete(self, command_id: int, command_result: dict, now_ms: int) -> None:
        check(lib.ap_server_complete(self.pointer, command_id, *json_argument(command_result), now_ms))

    def notify(self, notification: dict, now_ms: int | None = None) -> None:
        """Oznameni zarizeni (`type` + pole zpravy podle CDDL); jde jen po dokoncenem hello."""
        if now_ms is None:
            check(lib.ap_server_notify(self.pointer, *json_argument(notification)))
        else:
            check(lib.ap_server_notify_at(self.pointer, *json_argument(notification), now_ms))

    def offer_notification(self, notification: dict, now_ms: int | None = None) -> bool:
        """Jako notify(), ale oznameni, ktere se pro stav spojeni nehodi (zavreno, pred hello,
        nepatri stavu zarizeni), neni vyjimka: vraci True = odeslano, False = neodeslano.
        Vyjimka jen pro vadne oznameni."""
        out = ffi.new("int32_t*")
        if now_ms is None:
            check(lib.ap_server_offer_notification(self.pointer, *json_argument(notification), out))
        else:
            check(lib.ap_server_offer_notification_at(self.pointer, *json_argument(notification), now_ms, out))
        return bool(out[0])

    def close(self, reason: str = "shutdown", now_ms: int | None = None) -> None:
        """Posle `bye` a ukonci spojeni. reason: "shutdown" | "replaced" | "revoked"."""
        if now_ms is None:
            check(lib.ap_server_close(self.pointer, text(reason)))
        else:
            check(lib.ap_server_close_at(self.pointer, text(reason), now_ms))

    def take_log(self) -> list:
        """Zaznamy logu relay a auditu; `timestamp_us` je cas predany volanim (now_ms * 1000)."""
        return call_json(lib.ap_server_take_log, self.pointer)

    def take_wire_messages(self) -> list:
        return call_json(lib.ap_server_take_wire_messages, self.pointer)

    def state(self) -> Record:
        return call_json(lib.ap_server_state, self.pointer)


class RelayCore:
    """Tovarna spojeni pro jeden klic sluzby a jeden uzel relay."""

    def __init__(self, service_private_key: bytes, node: str = "1"):
        self._service_private_key = bytes(service_private_key)
        self._service_public_key = service_public_key(self._service_private_key)
        self.node = node

    def service_public_key(self) -> bytes:
        return self._service_public_key

    def create_connection(self, client_address: str, now_ms: int, **options) -> ControlServer:
        """Novy automat pro prave prijate spojeni. options: protocol_versions, timing, record_messages, random."""
        config = {"service_private_key": self._service_private_key, "node": self.node, "client_address": client_address}
        config.update(options)
        return ControlServer(config, now_ms)


def create_relay_core(service_private_key: bytes, node: str = "1") -> RelayCore:
    return RelayCore(service_private_key, node)
