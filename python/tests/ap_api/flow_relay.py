"""Testovaci relay v pameti pro testy balicku ap.

@component ap-python-tests
@purpose Male uloziste relay a propojeni ControlClient s ControlServer v pameti pres API Pythonu; zaznam toku ve tvaru control-flows.json.
@depends ap-python

Stejna role jako tests/ap/control/control_test_relay.h v C++: relay tu drzi jen stav sdileny
mezi spojenimi (ucty, registrace, zadosti o pridani) a odpovida na prikazy jadra. Hodnoty, ktere
by skutecny relay losoval, bere ze sveta vektoru (control-flows.json, klic `world`).
"""
from __future__ import annotations

import json
import os
from pathlib import Path

import ithaca.ap.core as core
import ithaca.ap.server as server

FIXTURE_DIR = Path(os.environ.get("ITHACA_LIB_ROOT", Path(__file__).resolve().parents[3])) / "tests" / "fixtures" / "ap"


def load_fixture(name: str):
    return json.loads((FIXTURE_DIR / name).read_text(encoding="utf-8"))


class Peer:
    """Zarizeni sveta: klice, popis, adresa a jeho log (spolecny pro vsechna jeho spojeni)."""

    def __init__(self, name: str, described: dict):
        self.name = name
        self.keys = core.DeviceKeys.from_serialized(
            bytes.fromhex(described["signing_private_scalar"]) + bytes.fromhex(described["key_agreement_private_scalar"]))
        self.info = described["device_info"]
        self.address = described["client_address"]
        self.noise_ephemeral = bytes.fromhex(described["noise_ephemeral_private_key"])
        self.device_id = bytes.fromhex(described["device_id"])
        self.log = []


class Connection:
    """Jedno ridici spojeni: automat zarizeni a automat relay."""

    def __init__(self, name: str, peer: Peer):
        self.name = name
        self.peer = peer
        self.client = None
        self.server = None
        self.online = False
        self.events = []
        self.wire = []

    def last(self, event: str):
        for item in reversed(self.events):
            if item.event == event:
                return item
        return None


class TestRelay:
    __test__ = False   # neni to trida testu

    def __init__(self, fixture: dict):
        self.world = fixture["world"]
        self.now_ms = self.seconds(0)
        self.log = []                 # auditni stopa relay ze vsech spojeni v poradi vzniku
        self.account_reset = False
        self.commands = []            # jmena vsech prikazu v poradi
        self.peers = {name: Peer(name, described) for name, described in self.world["devices"].items()}
        self.connections = {}
        self.order = []
        self.accounts = {}            # user_id -> {user_id, email, user_public_key, signed_list, hash, devices}
        self.registrations = {}       # device_id -> {id, email, state, user_id, expires_at}
        self.pairings = {}            # pairing_id -> zadost o pridani
        self.hold = False             # zdrzet oznameni ostatnim spojenim (release())
        self._held = []
        self.override_next = {}       # jmeno prikazu -> vysledek pristiho prikazu toho jmena
        # Zlate vektory control-flows.json pouzivaji dratovy format verze 1.
        self.client_versions = [1]
        self.server_versions = [1]
        self.require_pairing_commitment = False

    # --- svet ---
    def seconds(self, offset: int) -> int:
        return (self.world["time"] + offset) * 1000

    def at(self, offset: int) -> None:
        self.now_ms = self.seconds(offset)

    def bytes(self, key: str) -> bytes:
        return bytes.fromhex(self.world[key])

    def add_account(self, signed_list: bytes) -> None:
        account = {"user_id": self.world["user_id"], "email": self.world["email"],
                   "user_public_key": self.bytes("user_public_key")}
        self._set_list(account, signed_list)
        self.accounts[account["user_id"]] = account

    def client_account(self, list_key: str, wrapped_key: str) -> dict:
        return {"user_id": self.world["user_id"], "user_public_key": self.bytes("user_public_key"),
                "signed_device_list": self.bytes(list_key), "wrapped_user_key": self.bytes(wrapped_key)}

    # --- spojeni ---
    def open(self, name: str, peer_name: str, account: dict | None = None) -> Connection:
        peer = self.peers[peer_name]
        connection = Connection(name, peer)
        connection.client = core.ControlClient(
            {"service_key": self.bytes("service_key"), "realm": self.world["realm"], "device_info": peer.info,
             "account": account, "record_messages": True, "random": peer.noise_ephemeral,
             "protocol_versions": list(self.client_versions),
             "require_pairing_commitment": self.require_pairing_commitment}, peer.keys, self.now_ms)
        relay_core = server.create_relay_core(self.bytes("service_private_key"), self.world["node"])
        connection.server = relay_core.create_connection(peer.address, self.now_ms,
                                                         protocol_versions=list(self.server_versions))
        self.order.append(connection)
        self.connections[name] = connection
        self.pump()
        return connection

    def collect(self, connection: Connection) -> None:
        connection.events += connection.client.take_events()
        connection.wire += connection.client.take_wire_messages()
        connection.peer.log += connection.client.take_log()
        self.log += connection.server.take_log()

    def pump(self) -> None:
        """Prenasi bajty mezi automaty a vyrizuje prikazy, dokud se neco deje."""
        progress = True
        while progress:
            progress = False
            for connection in self.order:
                client, relay_side = connection.client, connection.server
                to_relay = client.take_output()
                if to_relay and not relay_side.state().closed:
                    try:
                        relay_side.receive(to_relay, self.now_ms)
                    except core._native.ApError:
                        pass   # chybu vstupu automat sam zapsal do logu a spojeni zavrel
                    progress = True
                self.collect(connection)
                for command in relay_side.take_commands():
                    self.handle(connection, command)
                    progress = True
                to_device = relay_side.take_output()
                if to_device and client.state().state != "closed":
                    try:
                        client.receive(to_device, self.now_ms)
                    except core._native.ApError:
                        pass
                    progress = True
                self.collect(connection)
                if client.state().state == "closed" and not relay_side.state().closed:
                    relay_side.transport_closed("peer")
                    connection.online = False
                    progress = True
                if relay_side.state().closed and client.state().state != "closed":
                    client.transport_closed("peer")
                    progress = True
                self.collect(connection)

    def confirm_email(self, connection: Connection) -> None:
        """Uzivatel otevrel odkaz z e-mailu (stranka relay)."""
        registration = self.registrations[connection.peer.device_id]
        registration["state"] = "waiting_code"
        registration["expires_at"] = self.now_ms // 1000 + 300
        self._notify(connection, {"type": "register_email_confirmed", "registration_id": registration["id"],
                                  "expires_at": registration["expires_at"]})
        self.pump()

    def drop(self, connection: Connection) -> None:
        """Sitovy vypadek spojeni (obe strany se dozvi o konci transportu)."""
        connection.client.transport_closed("network")
        connection.server.transport_closed("network")
        self.collect(connection)
        connection.online = False

    def expire_registration(self, connection: Connection) -> None:
        registration = self.registrations.pop(connection.peer.device_id)
        self._notify(connection, {"type": "register_expired", "registration_id": registration["id"]})
        self.pump()

    def expire_pairing(self, pairing_id: bytes) -> None:
        """Zadost o pridani vyprsela: vysledek novemu zarizeni a rozhodnuti pocitacum."""
        pairing = self.pairings.pop(pairing_id)
        for other in self.order:
            if not other.online:
                continue
            if other.peer.device_id == pairing["device_id"]:
                self._notify(other, {"type": "device_add_result", "pairing_id": pairing_id, "outcome": "expired"})
            elif (other.server.state().user_id == pairing["user_id"] and pairing["state"] == "waiting_approval"
                  and other.peer.info["device_class"] == "computer"):
                self._notify(other, {"type": "device_add_resolved", "pairing_id": pairing_id, "outcome": "expired"})
        self.pump()

    def later(self, action) -> None:
        """Oznameni ostatnim spojenim: hned, nebo az po release()."""
        if self.hold:
            self._held.append(action)
        else:
            action()

    def release(self) -> None:
        self.hold = False
        held, self._held = self._held, []
        for action in held:
            action()
        self.pump()

    def snapshot(self) -> dict:
        """Zaznam toku ve tvaru control-flows.json (bez pole value)."""
        flow = {"connections": {}, "log": {}}
        for connection in self.order:
            self.collect(connection)
            flow["connections"][connection.name] = [{"from": message["from"], "cbor": message.cbor.hex()}
                                                    for message in connection.wire]
            flow["log"][connection.peer.name] = [_log_entry(entry) for entry in connection.peer.log]
        flow["log"]["relay"] = [_log_entry(entry) for entry in self.log]
        return flow

    # --- uloziste ---
    @staticmethod
    def _set_list(account: dict, signed_list: bytes) -> None:
        described = core.describe_device_list(signed_list)
        account["signed_list"] = signed_list
        account["hash"] = described.list_hash
        account["devices"] = [device.device_id for device in described.devices]

    def _account_of_device(self, device_id: bytes):
        for account in self.accounts.values():
            if device_id in account["devices"]:
                return account
        return None

    def _pairing_of_device(self, device_id: bytes):
        for pairing in self.pairings.values():
            if pairing["device_id"] == device_id:
                return pairing
        return None

    def _notify(self, connection: Connection, notification: dict) -> None:
        if connection.online:
            connection.server.notify(notification)
            self.log += connection.server.take_log()

    def _complete(self, connection: Connection, command, command_result: dict) -> None:
        connection.server.complete(command.id, command_result, self.now_ms)
        self.log += connection.server.take_log()

    # --- prikazy jadra ---
    def handle(self, connection: Connection, command) -> None:
        name = command.command
        self.commands.append(name)
        state = connection.server.state()
        device_id = state.device_id if state.authenticated else b""
        now = self.now_ms // 1000
        world = self.world
        done = lambda status="ok", **fields: self._complete(connection, command, server.result(status, **fields))
        if name in self.override_next:
            return self._complete(connection, command, self.override_next.pop(name))

        if name == "lookup_device":
            if command.realm != world["realm"]:
                return done("realm_unknown")
            fields = {}
            account = self._account_of_device(device_id)
            if account is not None:
                fields["account"] = {"user_id": account["user_id"], "user_public_key": account["user_public_key"],
                                     "signed_device_list": account["signed_list"]}
            registration = self.registrations.get(device_id)
            pairing = self._pairing_of_device(device_id)
            if registration is not None:
                fields["pending"] = {"kind": "registration", "id": registration["id"], "state": registration["state"],
                                     "expires_at": registration["expires_at"],
                                     "user_id": registration["user_id"] if registration["state"] == "waiting_account_init" else None}
            elif pairing is not None:
                pending = {"kind": "device_add", "id": pairing["id"], "state": pairing["state"],
                           "expires_at": pairing["expires_at"]}
                if pairing["state"] in ("waiting_approval", "approved"):
                    pending["user_public_key"] = self.accounts[pairing["user_id"]]["user_public_key"]
                if pairing["state"] == "approved":
                    pending["device_list"] = pairing["signed_list"]
                    pending["wrapped_user_key"] = pairing["wrapped_user_key"] or None
                fields["pending"] = pending
            return done(**fields)
        if name == "store_device_list":
            account = self.accounts[command.user_id]
            if account["hash"] != command.held_list_hash:
                return done("stale_list")
            self._set_list(account, command.signed_device_list)
            return done()
        if name == "session_ready":
            for other in self.order:
                if other is not connection and other.online and other.peer is connection.peer:
                    other.server.close("replaced")
                    other.online = False
            connection.online = True
            if command.finished_device_add is not None:
                self.pairings.pop(command.finished_device_add, None)
            done()
            if command.list_changed:
                account = self.accounts[command.user_id]
                for other in self.order:
                    if other is not connection and other.server.state().user_id == account["user_id"]:
                        self._notify(other, {"type": "device_list_update", "device_list": account["signed_list"]})
            return None
        if name == "start_registration":
            registration = {"id": self.bytes("registration_id"), "email": command.email, "state": "waiting_email",
                            "user_id": "", "expires_at": now + 1800}
            self.registrations[device_id] = registration
            return done(id=registration["id"], registration_code=world["registration_code"],
                        expires_at=registration["expires_at"])
        if name == "verify_registration_code":
            registration = self.registrations.get(device_id)
            if registration is None or registration["id"] != command.registration_id:
                return done("expired")
            if command.totp_code != world["registration_totp"]:
                return done("bad_code", email=registration["email"])
            registration["state"] = "waiting_account_init"
            registration["user_id"] = world["user_id"]
            return done(user_id=registration["user_id"], email=registration["email"])
        if name == "create_account":
            registration = self.registrations.pop(device_id, None)
            if registration is None:
                return done("expired")
            account = {"user_id": command.user_id, "email": registration["email"],
                       "user_public_key": command.user_public_key}
            self._set_list(account, command.signed_device_list)
            self.accounts[account["user_id"]] = account
            return done(email=account["email"], account_reset=self.account_reset)
        if name == "cancel_registration":
            self.registrations.pop(device_id, None)
            return done()
        if name == "start_device_add":
            first = self.bytes("pairing_id")
            pairing = {"id": self.bytes("pairing_id_2") if first in self.pairings else first, "device_id": device_id,
                       "signing_key": command.signing_key, "key_agreement_key": command.key_agreement_key,
                       "key_agreement_signature": command.key_agreement_signature, "device_name": command.device_name,
                       "device_class": command.device_class, "email": command.email, "address": connection.peer.address,
                       "user_id": "", "state": "waiting_code", "requested_at": now, "expires_at": now + 300,
                       "signed_list": b"", "wrapped_user_key": b""}
            self.registrations.pop(device_id, None)
            self.pairings[pairing["id"]] = pairing
            return done(id=pairing["id"], expires_at=pairing["expires_at"])
        if name == "verify_device_add_code":
            pairing = self.pairings.get(command.pairing_id)
            account = next(iter(self.accounts.values()), None)
            if pairing is None:
                return done("expired")
            if account is None or account["email"] != pairing["email"] or command.totp_code != world["device_add_totp"]:
                return done("bad_code", email=pairing["email"])
            approvers = [other for other in self.order
                         if other.online and other.server.state().user_id == account["user_id"]
                         and other.peer.info["device_class"] == "computer"]
            if not approvers:
                return done("peer_offline", email=pairing["email"], user_id=account["user_id"])
            pairing["user_id"] = account["user_id"]
            pairing["state"] = "waiting_approval"
            done(email=pairing["email"], user_id=account["user_id"], user_public_key=account["user_public_key"])
            for approver in approvers:
                self._notify(approver, {
                    "type": "device_add_pending", "pairing_id": pairing["id"], "device_name": pairing["device_name"],
                    "device_class": pairing["device_class"], "signing_key": pairing["signing_key"],
                    "key_agreement_key": pairing["key_agreement_key"],
                    "key_agreement_signature": pairing["key_agreement_signature"],
                    "requested_at": pairing["requested_at"], "expires_at": pairing["expires_at"],
                    "client_address": pairing["address"]})
            return None
        if name == "approve_device_add":
            pairing = self.pairings.get(command.pairing_id)
            account = self.accounts[command.user_id]
            if pairing is None:
                return done("expired", email=account["email"])
            if pairing["state"] != "waiting_approval":
                return done("already_resolved", email=account["email"])
            if account["hash"] != command.held_list_hash:
                return done("stale_list", email=account["email"])
            self._set_list(account, command.signed_device_list)
            pairing.update(state="approved", signed_list=command.signed_device_list,
                           wrapped_user_key=command.wrapped_user_key)
            done(email=account["email"])
            resolved, user_id = dict(pairing), account["user_id"]

            def tell_approved():
                for other in self.order:
                    if other.peer.device_id == resolved["device_id"]:
                        self._notify(other, {"type": "device_add_result", "pairing_id": resolved["id"],
                                             "outcome": "approved", "device_list": resolved["signed_list"],
                                             "wrapped_user_key": resolved["wrapped_user_key"] or None})
                    elif other is not connection and other.online and other.server.state().user_id == user_id:
                        if other.peer.info["device_class"] == "computer":
                            self._notify(other, {"type": "device_add_resolved", "pairing_id": resolved["id"],
                                                 "outcome": "approved", "resolved_by_device_id": device_id})
                        self._notify(other, {"type": "device_list_update", "device_list": resolved["signed_list"]})

            self.later(tell_approved)
            return None
        if name == "reject_device_add":
            pairing = self.pairings.get(command.pairing_id)
            email = self.accounts[command.user_id]["email"]
            if pairing is None:
                return done("expired", email=email)
            if pairing["state"] != "waiting_approval":
                return done("already_resolved", email=email)
            pairing["state"] = "rejected"
            done(email=email)
            resolved, user_id = dict(pairing), command.user_id

            def tell_rejected():
                for other in self.order:
                    if not other.online:
                        continue
                    if other.peer.device_id == resolved["device_id"]:
                        self._notify(other, {"type": "device_add_result", "pairing_id": resolved["id"],
                                             "outcome": "rejected"})
                    elif (other is not connection and other.server.state().user_id == user_id
                          and other.peer.info["device_class"] == "computer"):
                        self._notify(other, {"type": "device_add_resolved", "pairing_id": resolved["id"],
                                             "outcome": "rejected", "resolved_by_device_id": device_id})

            self.later(tell_rejected)
            return None
        if name == "open_session":
            target = None
            for other in self.order:
                if other.online and other.peer.device_id == command.target_device_id \
                        and other.server.state().user_id == command.user_id:
                    target = other
            if target is None:
                return done("peer_offline")
            if target.peer.info["role"] == "client":
                return done("not_allowed")
            done(id=self.bytes("session_id"), session_token=self.bytes("caller_token"), leg_node=world["leg_node"])
            self._notify(target, {"type": "incoming_session", "session_id": self.bytes("session_id"),
                                  "from_device_id": device_id, "application": command.application,
                                  "session_token": self.bytes("target_token"), "leg_node": world["leg_node"]})
            return None
        if name == "refresh_presence":
            return None
        if name == "close_transport":
            connection.online = False
            return None
        raise AssertionError("unexpected command " + name)


def _log_entry(entry) -> dict:
    return {"channel": entry.channel, "level": entry.level, "message": entry.message}


def expected_flow(fixture: dict, name: str) -> dict:
    """Tok z vektoru ve tvaru snapshot() (bez pole value)."""
    for flow in fixture["flows"]:
        if flow["name"] == name:
            return {"connections": {connection: [{"from": message["from"], "cbor": message["cbor"]} for message in messages]
                                    for connection, messages in flow["connections"].items()},
                    "log": flow["log"]}
    raise KeyError(name)
