"""Testovaci relay v pameti pro parovani se zavazkem (verze 2) a pridani zarizeni vazane na ucet (verze 4).

@component ap-python-tests
@purpose Podtrida TestRelay z flow_relay: prikazy verze 2 (challenge, reveal, push, offline schranka) a verze 4 (device_add_account, device_add_signed) se stavem sdilenym mezi spojenimi; zlovolny relay umi podvrhnout zapeceteny ucet nebo podpis.
@depends ap-python

Stejna role jako tests/ap/control/control_test_relay.h (handleVersion2, handleVersion4) v C++.
TestRelay z flow_relay zustava beze zmeny (zlate toky test_flows.py); tady se prikazy pridani
zarizeni obsluhuji cele, protoze ve verzi 4 zadost nenese podpis dohodoveho klice (ap-ka/1).
"""
from __future__ import annotations

import ithaca.ap.core as core
import ithaca.ap.server as server
from flow_relay import Connection, TestRelay

VERSIONS = (1, 2, 3, 4)


def raw(value) -> bytes:
    """Bajtove pole prikazu: most JSON nektera pole (sealed) vraci jako hex text."""
    return bytes.fromhex(value) if isinstance(value, str) else bytes(value)


class PairingRelay(TestRelay):
    """Relay verze 1-4: zavazek, kratky kod, ucet pro nove zarizeni a jeho podpis ap-ka/2."""
    __test__ = False

    def __init__(self, fixture: dict, server_versions=VERSIONS):
        super().__init__(fixture)
        self.server_versions = list(server_versions)
        self.bound = {}               # pairing_id -> device_id schvalujiciho zarizeni (otevrel zadost)
        self.commits = {}             # pairing_id -> zavazek ze start_device_add
        self.signatures = {}          # pairing_id -> key_agreement_signature z device_add_signed
        self.pending_delivered = 0    # device_add_pending, ktere schvalovatel prijal
        self.mailboxes = {}           # device_id -> [polozka]
        self.push_tokens = {}
        self.push_wakes = 0
        self.counter = 0
        # Zlovolny relay (testy): jiny zapeceteny ucet pro B, jiny podpis pro A, jine nonce_b pro A.
        self.account_override = None
        self.account_rewrite = None   # funkce (pairing_id, sealed) -> sealed, ktery relay doruci novemu zarizeni
        self.signature_override = None
        self.reveal_override = None
        self.last_sealed_account = None

    def open(self, name, peer_name, account=None, versions=VERSIONS, extra=None, server_versions=None):
        peer = self.peers[peer_name]
        connection = Connection(name, peer)
        config = {"service_key": self.bytes("service_key"), "realm": self.world["realm"], "device_info": peer.info,
                  "account": account, "record_messages": True, "random": peer.noise_ephemeral,
                  "protocol_versions": list(versions)}
        config.update(extra or {})
        connection.client = core.ControlClient(config, peer.keys, self.now_ms)
        relay_core = server.create_relay_core(self.bytes("service_private_key"), self.world["node"])
        connection.server = relay_core.create_connection(
            peer.address, self.now_ms,
            protocol_versions=list(self.server_versions if server_versions is None else server_versions))
        self.order.append(connection)
        self.connections[name] = connection
        self.pump()
        return connection

    def request_device_add(self, new: Connection, nonce_b: bytes = b"\xb0" * 32) -> None:
        """Nove zarizeni: zadost se zavazkem (nonce_b z fronty nahody) a kod z telefonu."""
        new.client.push_random(nonce_b)
        new.client.start_device_add(self.world["email"], self.now_ms)
        self.pump()
        new.client.confirm_device_add(self.world["device_add_totp"], self.now_ms)
        self.pump()

    def open_and_confirm(self, approver: Connection, new: Connection, nonce_a: bytes = b"\xa0" * 32) -> bytes:
        """Schvalujici zarizeni zadost otevre (challenge), obe strany maji kratky kod a potvrdi ho.
        Vraci pairing_id."""
        pairing_id = approver.last("device_add_requested").pairing_id
        approver.client.push_random(nonce_a)
        approver.client.claim_device_add(pairing_id, self.now_ms)
        self.pump()
        approver.client.confirm_pairing_sas(pairing_id, self.now_ms)
        new.client.confirm_pairing_code(self.now_ms)
        return pairing_id

    def approve(self, approver: Connection, pairing_id: bytes) -> None:
        """Schvaleni ve verzi 4: ucet zapeceteny pro nove zarizeni (prvni klic z fronty), jeho podpis
        ap-ka/2 a pak obaleni klice uctu (druhy klic z fronty)."""
        approver.client.push_random(self.bytes("wrap_ephemeral_scalar") * 2)
        approver.client.approve_device_add(pairing_id, self.now_ms)
        self.pump()

    def online_device(self, device_id: bytes):
        for other in self.order:
            if other.online and other.peer.device_id == device_id:
                return other
        return None

    def offer(self, connection: Connection, notification: dict) -> bool:
        """Oznameni jen spojeni, ktere jeho verzi vyjednalo (jinak False, nic se neposle)."""
        if not connection.online:
            return False
        sent = connection.server.offer_notification(notification)
        self.log += connection.server.take_log()
        return sent

    def handle(self, connection, command):
        name = command.command
        done = lambda status="ok", **fields: self._complete(connection, command, server.result(status, **fields))
        state = connection.server.state()
        device_id = state.device_id if state.authenticated else b""
        if name in self.override_next:
            return super().handle(connection, command)
        now = self.now_ms // 1000
        if name == "start_device_add":
            self.commands.append(name)
            first = self.bytes("pairing_id")
            pairing = {"id": self.bytes("pairing_id_2") if first in self.pairings else first, "device_id": device_id,
                       "signing_key": command.signing_key, "key_agreement_key": command.key_agreement_key,
                       "key_agreement_signature": command.get("key_agreement_signature"),
                       "device_name": command.device_name, "device_class": command.device_class,
                       "email": command.email, "address": connection.peer.address, "user_id": "",
                       "state": "waiting_code", "requested_at": now, "expires_at": now + 300,
                       "signed_list": b"", "wrapped_user_key": b""}
            if command.get("commit") is not None:
                self.commits[pairing["id"]] = command.commit
            self.registrations.pop(device_id, None)
            self.pairings[pairing["id"]] = pairing
            return done(id=pairing["id"], expires_at=pairing["expires_at"])
        if name == "verify_device_add_code":
            self.commands.append(name)
            pairing = self.pairings.get(command.pairing_id)
            account = next(iter(self.accounts.values()), None)
            if pairing is None:
                return done("expired")
            if account is None or account["email"] != pairing["email"] or \
                    command.totp_code != self.world["device_add_totp"]:
                return done("bad_code", email=pairing["email"])
            approvers = [other for other in self.order
                         if other.online and other.server.state().user_id == account["user_id"]
                         and other.peer.info["device_class"] == "computer"]
            if not approvers:
                return done("peer_offline", email=pairing["email"], user_id=account["user_id"])
            pairing["user_id"] = account["user_id"]
            pairing["state"] = "waiting_approval"
            done(email=pairing["email"], user_id=account["user_id"], user_public_key=account["user_public_key"])
            pending = {"type": "device_add_pending", "pairing_id": pairing["id"],
                       "device_name": pairing["device_name"], "device_class": pairing["device_class"],
                       "signing_key": pairing["signing_key"], "key_agreement_key": pairing["key_agreement_key"],
                       "key_agreement_signature": pairing["key_agreement_signature"],
                       "commit": self.commits.get(pairing["id"]), "requested_at": pairing["requested_at"],
                       "expires_at": pairing["expires_at"], "client_address": pairing["address"]}
            for approver in approvers:
                # Zadost se zavazkem prijme jen spojeni verze 2+ (None pole most vynecha).
                self.pending_delivered += int(self.offer(approver, pending))
            return None
        if name == "device_add_challenge":
            self.commands.append(name)
            pairing = self.pairings.get(command.pairing_id)
            if pairing is None:
                return done("expired")
            if pairing["state"] != "waiting_approval" or self.bound.get(command.pairing_id, device_id) != device_id:
                return done("already_resolved")
            target = self.online_device(pairing["device_id"])
            if target is None:
                return done("peer_offline")
            self.bound[command.pairing_id] = device_id     # v provozu atomicky (SET NX)
            done()
            self._notify(target, {"type": "device_add_challenged", "pairing_id": command.pairing_id,
                                  "nonce_a": command.nonce_a})
            for other in self.order:
                if other is not connection and other.online and other.server.state().user_id == command.user_id:
                    self.offer(other, {"type": "device_add_claimed", "pairing_id": command.pairing_id,
                                       "claimed_by_device_id": device_id})
            return None
        if name == "device_add_reveal":
            self.commands.append(name)
            pairing = self.pairings.get(command.pairing_id)
            bound = self.bound.get(command.pairing_id)
            approver = self.online_device(bound) if pairing is not None and bound is not None else None
            if pairing is None:
                return done("expired")
            if approver is None:
                return done("peer_offline")
            done()
            nonce_b = self.reveal_override if self.reveal_override is not None else command.nonce_b
            self._notify(approver, {"type": "device_add_revealed", "pairing_id": command.pairing_id,
                                    "nonce_b": nonce_b})
            return None
        # --- verze 4: ucet pro nove zarizeni a jeho podpis (relay jen predava; overuji automaty) ---
        if name == "device_add_account":
            self.commands.append(name)
            pairing = self.pairings.get(command.pairing_id)
            target = self.online_device(pairing["device_id"]) if pairing is not None else None
            if pairing is None:
                return done("expired")
            if self.bound.get(command.pairing_id) != device_id:
                return done("not_allowed")
            if target is None:
                return done("peer_offline")
            done()
            self.last_sealed_account = raw(command.sealed)
            sealed = self.account_override if self.account_override is not None else self.last_sealed_account
            if self.account_rewrite is not None:
                sealed = self.account_rewrite(command.pairing_id, sealed)
            self._notify(target, {"type": "device_add_account_delivered", "pairing_id": command.pairing_id,
                                  "sealed": sealed})
            return None
        if name == "device_add_signed":
            self.commands.append(name)
            pairing = self.pairings.get(command.pairing_id)
            bound = self.bound.get(command.pairing_id)
            approver = self.online_device(bound) if pairing is not None and bound is not None else None
            if pairing is None:
                return done("expired")
            if approver is None:
                return done("peer_offline")
            done()
            self.signatures[command.pairing_id] = command.key_agreement_signature
            pairing["key_agreement_signature"] = command.key_agreement_signature
            signature = self.signature_override if self.signature_override is not None \
                else command.key_agreement_signature
            self._notify(approver, {"type": "device_add_signature", "pairing_id": command.pairing_id,
                                    "key_agreement_signature": signature})
            return None
        # --- verze 2: push a offline schranka ---
        if name == "push_register":
            self.commands.append(name)
            self.push_tokens[command.device_id] = command.token
            return done()
        if name == "push_unregister":
            self.commands.append(name)
            self.push_tokens.pop(command.device_id, None)
            return done()
        if name == "mailbox_put":
            self.commands.append(name)
            box = self.mailboxes.setdefault(command.target_device_id, [])
            if len(box) >= 512:
                return done("mailbox_full")
            self.counter += 1
            item = {"item_id": bytes([self.counter]) + bytes(15), "from_device_id": command.from_device_id,
                    "box": command.box, "stored_at": now, "expires_at": now + command.expires_in}
            box.append(item)
            done(item_id=item["item_id"], expires_at=item["expires_at"])
            targets = [other for other in self.order
                       if other.online and other.peer.device_id == command.target_device_id]
            for other in targets:
                self.offer(other, {"type": "mailbox_available", "pending_items": len(box)})
            if not targets and command.target_device_id in self.push_tokens:
                self.push_wakes += 1
            return None
        if name == "mailbox_fetch":
            self.commands.append(name)
            box = self.mailboxes.get(command.device_id, [])
            items = box[:command.max_items]
            return done(items=items, more=len(box) > len(items))
        if name == "mailbox_ack":
            self.commands.append(name)
            box = self.mailboxes.get(command.device_id, [])
            self.mailboxes[command.device_id] = [item for item in box if item["item_id"] not in command.item_ids]
            return done()
        return super().handle(connection, command)
