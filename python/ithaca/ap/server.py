"""Jadro protokolu pro relay: jedno ridici spojeni = jeden `ControlServer`.

@component ap-python
@purpose Trida ControlServer (prikazy pro relay a jejich vysledky), typy Command a result() a tovarna RelayCore / create_relay_core nad C API.
@depends -

Deleni prace: knihovna drzi vse, co je videt na jednom spojeni (obal Noise NK, kodek zprav,
poradi kroku, opravneni, overeni seznamu zarizeni, zapis udalosti do logu). Relay drzi jen stav
sdileny mezi spojenimi (ucty, seznamy, cekajici operace, meze, e-maily) a odpovida na prikazy:

    server.receive(data, now_ms)            # bajty ze site
    for command in server.take_commands():  # co ma relay udelat nad svym ulozistem
        if command.awaits_result:
            server.complete(command.id, result("ok", ...), now_ms)
    send(server.take_output())              # bajty do site
    write(server.take_log())                # zaznamy logu (jadro je uz zakodovalo)

Zadna operace neskonci bez vysledku prikazu: dokud relay nezavola `complete()`, zarizeni odpoved
nedostane. Vychozi verze ridicich zprav je verze 4 (`protocol_versions=(4,)`).
"""
from __future__ import annotations

from collections.abc import Sequence
from typing import Any

from ._native import BytesLike, Record, call_bytes, call_json, check, data, ffi, json_argument, lib, text
from .core import _Handle, service_public_key

__all__ = [
    "COMMANDS",
    "STATUSES",
    "RESULT_FIELDS",
    "Command",
    "result",
    "ControlServer",
    "RelayCore",
    "create_relay_core",
]

# Jmena prikazu (hodnota pole `command`).
COMMANDS: tuple[str, ...] = (
    "lookup_device", "store_device_list", "session_ready", "start_registration", "verify_registration_code",
    "create_account", "cancel_registration", "start_device_add", "verify_device_add_code", "approve_device_add",
    "reject_device_add", "open_session", "refresh_presence", "close_transport",
    "invite_create", "invite_cancel", "invite_fetch", "invite_accept", "invite_done",
    "invite_reject", "invite_status", "contact_remove", "group_edges_sync",
    "device_add_challenge", "device_add_reveal", "push_register", "push_unregister", "mailbox_put", "mailbox_fetch",
    "mailbox_ack",
    "device_add_account", "device_add_signed",
)

# Stavy vysledku (hodnota `status`).
STATUSES: tuple[str, ...] = (
    "ok", "invalid", "not_allowed", "expired", "bad_code", "throttled", "realm_unknown", "realm_full", "realm_locked",
    "peer_offline", "already_resolved", "stale_list", "email_failed", "unavailable",
    "invite_invalid", "invite_expired", "contact_limit",
    "mailbox_full", "group_limit", "group_member_limit",
)

# Pole vysledku, ktera jadro prijima.
RESULT_FIELDS: frozenset[str] = frozenset({
    "retry_after", "limit", "user_id", "email", "id", "registration_code", "expires_at", "account", "realm_policy",
    "pending", "user_public_key", "account_reset", "session_token", "leg_node",
    "handle", "box", "expires_in", "outcome", "peer_user_id",
    "item_id", "items", "more",
})


class Command(Record):
    """Prikaz jadra pro relay: `id`, `awaits_result`, `command` a pole prikazu (bajty jako `bytes`)."""

    __slots__ = ()


def result(status: str = "ok", **fields: Any) -> dict[str, Any]:
    """Sestavi slovnik vysledku prikazu pro `ControlServer.complete()`.

    Neznamy `status` nebo pole mimo `RESULT_FIELDS` vyvola `ValueError`.
    """
    if status not in STATUSES:
        raise ValueError(f"unknown status {status!r}")
    unknown = set(fields) - RESULT_FIELDS
    if unknown:
        raise ValueError(f"unknown result fields: {', '.join(sorted(unknown))}")
    return {"status": status, **fields}


class ControlServer(_Handle):
    """Ridici spojeni na strane relay (L2 + L4 + L5) bez site a hodin.

    Podporuje context manager (`with ControlServer(...) as srv:`). Vychozi verze ridicich zprav
    v `config` (kdyz `protocol_versions` neni zadano) je `[4]`.
    """

    _free = staticmethod(lib.ap_server_free)

    def __init__(self, config: dict[str, Any], now_ms: int) -> None:
        out = ffi.new("ap_server**")
        check(lib.ap_server_create(*json_argument(config), now_ms, out))
        super().__init__(out[0])

    def receive(self, received: BytesLike, now_ms: int) -> None:
        """Preda bajty prijate ze site."""
        check(lib.ap_server_receive(self.pointer, *data(received), now_ms))

    def take_output(self) -> bytes:
        """Vyprazdni a vrati bajty k odeslani do site."""
        return call_bytes(lib.ap_server_take_output, self.pointer)

    def tick(self, now_ms: int) -> None:
        """Zpracuje casovace (handshake, ping, keepalive, limit neregistrovaneho spojeni)."""
        check(lib.ap_server_tick(self.pointer, now_ms))

    def next_wake_ms(self) -> int:
        """Kdy nejpozdeji zavolat `tick()` (ms od epochy); `0` = automat je zavreny."""
        out = ffi.new("uint64_t*")
        check(lib.ap_server_next_wake_ms(self.pointer, out))
        return int(out[0])

    def transport_closed(self, reason: str = "network", now_ms: int | None = None) -> None:
        """Transport skoncil. `reason`: `'peer'` | `'network'` | `'protocol'`.

        Volitelny `now_ms` zapise cas do zaznamu logu a auditu.
        """
        if now_ms is None:
            check(lib.ap_server_transport_closed(self.pointer, text(reason)))
        else:
            check(lib.ap_server_transport_closed_at(self.pointer, text(reason), now_ms))

    def take_commands(self) -> list[Command]:
        """Vrati a vyprazdni frontu prikazu pro uloziste relay."""
        return [Command(command) for command in call_json(lib.ap_server_take_commands, self.pointer)]

    def complete(self, command_id: int, command_result: dict[str, Any], now_ms: int) -> None:
        """Preda jadru vysledek prikazu s `awaits_result == True`."""
        check(lib.ap_server_complete(self.pointer, command_id, *json_argument(command_result), now_ms))

    def notify(self, notification: dict[str, Any], now_ms: int | None = None) -> None:
        """Posle oznameni zarizeni (`type` + pole podle CDDL); vyzaduje dokoncene `hello`."""
        if now_ms is None:
            check(lib.ap_server_notify(self.pointer, *json_argument(notification)))
        else:
            check(lib.ap_server_notify_at(self.pointer, *json_argument(notification), now_ms))

    def offer_notification(self, notification: dict[str, Any], now_ms: int | None = None) -> bool:
        """Jako `notify()`, ale pri nevhodnem stavu spojeni vrati `False` misto vyjimky."""
        out = ffi.new("int32_t*")
        if now_ms is None:
            check(lib.ap_server_offer_notification(self.pointer, *json_argument(notification), out))
        else:
            check(lib.ap_server_offer_notification_at(self.pointer, *json_argument(notification), now_ms, out))
        return bool(out[0])

    def close(self, reason: str = "shutdown", now_ms: int | None = None) -> None:
        """Posle `bye` a ukonci spojeni. `reason`: `'shutdown'` | `'replaced'` | `'revoked'`."""
        if now_ms is None:
            check(lib.ap_server_close(self.pointer, text(reason)))
        else:
            check(lib.ap_server_close_at(self.pointer, text(reason), now_ms))

    def take_log(self) -> list[Record]:
        """Vrati a vyprazdni zaznamy logu relay a auditu (`timestamp_us = now_ms * 1000`)."""
        return call_json(lib.ap_server_take_log, self.pointer)

    def take_wire_messages(self) -> list[Record]:
        """Vrati a vyprazdni zaznam otevrenych zprav (jen s `record_messages=True`)."""
        return call_json(lib.ap_server_take_wire_messages, self.pointer)

    def state(self) -> Record:
        """Aktualni snimek stavu spojeni (`closed`, `authenticated`, `hello_done`, `device_id`, `user_id`, ...)."""
        return call_json(lib.ap_server_state, self.pointer)


class RelayCore:
    """Tovarna spojeni `ControlServer` pro jeden soukromy klic sluzby a uzel relay."""

    def __init__(self, service_private_key: BytesLike, node: str = "1") -> None:
        self._service_private_key = bytes(service_private_key)
        self._service_public_key = service_public_key(self._service_private_key)
        self.node = node

    def service_public_key(self) -> bytes:
        """Verejny klic sluzby X25519 (32 B) pro odpoved `GET /ap/v1/compat`."""
        return self._service_public_key

    def create_connection(
        self,
        client_address: str,
        now_ms: int,
        *,
        protocol_versions: Sequence[int] = (4,),
        **options: Any,
    ) -> ControlServer:
        """Vytvori novy `ControlServer` pro prijate spojeni (vychozi `protocol_versions=(4,)`).

        Dalsi volitelne parametry: `timing`, `record_messages`, `random`, `allow_phone_user_key`,
        `max_devices`, `cross_account_applications`.
        """
        config: dict[str, Any] = {
            "service_private_key": self._service_private_key,
            "node": self.node,
            "client_address": client_address,
            "protocol_versions": [int(version) for version in protocol_versions],
        }
        config.update(options)
        return ControlServer(config, now_ms)


def create_relay_core(service_private_key: BytesLike, node: str = "1") -> RelayCore:
    """Pohodlna tovarna pro `RelayCore`."""
    return RelayCore(service_private_key, node)
