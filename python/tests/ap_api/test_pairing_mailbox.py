"""Verze 2 ridicich zprav pres API Pythonu: konformita parovani se zavazkem C++ = Python a toky.

@component ap-python-tests
@purpose Konformita C++ = Python pro zavazek, kratky kod (SAS) a QR (zlaty vektor pairing-sas.json, QR vytvoreny v C++ overeny nezavislou referenci v Pythonu a naopak) a toky verze 2 (parovani se zavazkem, offline schranka, push, peer_offline) pres ap.core a ap.server.
@depends ap-python
"""
from __future__ import annotations

import hashlib
import os
import unittest

import ithaca.ap.core as core
from ithaca.ap import primitives
from ithaca.ap.errors import (ApError, FormatError, InvalidArgumentError, NotFoundError, PeerOfflineError,
                              VerificationFailedError)
from flow_relay import TestRelay, load_fixture


# --- nezavisla reference ve ciste Pythonu (jen hashlib; spec ap-messages.md kap. 5.1) ---------------

def ref_commit(signing_key: bytes, key_agreement_key: bytes, nonce_b: bytes) -> bytes:
    return hashlib.sha256(b"ap-pair-commit/1" + signing_key + key_agreement_key + nonce_b).digest()


def ref_sas(pairing_id, signing_key, key_agreement_key, user_public_key, nonce_a, nonce_b) -> str:
    digest = hashlib.sha256(b"ap-pair-sas/1" + pairing_id + signing_key + key_agreement_key + user_public_key
                            + nonce_a + nonce_b).digest()
    return "%06d" % (int.from_bytes(digest[:8], "big") % 1_000_000)


def ref_qr_text(pairing_id, signing_key, key_agreement_key, user_public_key, commit) -> str:
    tag = hashlib.sha256(b"ap-pair-qr/1" + pairing_id + signing_key + key_agreement_key + user_public_key
                         + commit).digest()
    return "AP-PAIR:1:" + pairing_id.hex().upper() + ":" + tag.hex().upper()


def ref_parse_qr(text: str) -> tuple:
    prefix, version, pairing_hex, tag_hex = text.split(":")
    assert prefix == "AP-PAIR" and version == "1" and len(text) == 107
    assert pairing_hex == pairing_hex.upper() and tag_hex == tag_hex.upper()
    return bytes.fromhex(pairing_hex), bytes.fromhex(tag_hex)


def random_keys() -> tuple:
    """Dva platne verejne klice P-256 (podpisovy a dohodovy) z nove identity zarizeni."""
    keys = core.DeviceKeys.generate()
    described = keys.describe()
    return described.signing_key, described.key_agreement_key


class PairingConformanceTests(unittest.TestCase):
    def setUp(self):
        self.vector = load_fixture("pairing-sas.json")
        self.v = {name: bytes.fromhex(value) for name, value in self.vector.items()
                  if name in ("pairing_id", "signing_key", "key_agreement_key", "user_public_key", "nonce_a", "nonce_b",
                              "commit")}

    def test_golden_vector_cpp_equals_python(self):
        v = self.v
        commit = core.pairing_commit(v["signing_key"], v["key_agreement_key"], v["nonce_b"])
        self.assertEqual(commit, v["commit"])
        self.assertEqual(commit, ref_commit(v["signing_key"], v["key_agreement_key"], v["nonce_b"]))
        core.verify_pairing_commit(commit, v["signing_key"], v["key_agreement_key"], v["nonce_b"])
        sas = core.pairing_sas(v["pairing_id"], v["signing_key"], v["key_agreement_key"], v["user_public_key"],
                               v["nonce_a"], v["nonce_b"])
        self.assertEqual(sas, self.vector["pairing_sas"])
        self.assertEqual(sas, ref_sas(v["pairing_id"], v["signing_key"], v["key_agreement_key"], v["user_public_key"],
                                      v["nonce_a"], v["nonce_b"]))
        qr = core.pairing_qr_text(v["pairing_id"], v["signing_key"], v["key_agreement_key"], v["user_public_key"], commit)
        self.assertEqual(qr, self.vector["qr_text"])
        parsed = core.parse_pairing_qr(qr)
        self.assertEqual(parsed.version, 1)
        self.assertEqual(parsed.pairing_id, v["pairing_id"])
        self.assertEqual(parsed.tag.hex(), self.vector["qr_tag"])

    def test_qr_made_in_cpp_is_verified_in_python_and_back(self):
        for _ in range(25):
            signing_key, key_agreement_key = random_keys()
            user_public_key, _unused = random_keys()
            pairing_id, nonce_b = os.urandom(16), os.urandom(32)
            commit = ref_commit(signing_key, key_agreement_key, nonce_b)
            # C++ -> Python: text QR z knihovny rozebere a prepocita reference.
            made_in_cpp = core.pairing_qr_text(pairing_id, signing_key, key_agreement_key, user_public_key, commit)
            self.assertEqual(made_in_cpp, ref_qr_text(pairing_id, signing_key, key_agreement_key, user_public_key, commit))
            parsed_id, tag = ref_parse_qr(made_in_cpp)
            self.assertEqual(parsed_id, pairing_id)
            # Python -> C++: text z reference overi knihovna.
            made_in_python = ref_qr_text(pairing_id, signing_key, key_agreement_key, user_public_key, commit)
            core.verify_pairing_qr(made_in_python, pairing_id, signing_key, key_agreement_key, user_public_key, commit)
            # Jine klice (podvrzene zarizeni) = VerificationFailed; QR jine zadosti = InvalidArgument.
            other_signing, other_agreement = random_keys()
            with self.assertRaises(VerificationFailedError):
                core.verify_pairing_qr(made_in_python, pairing_id, other_signing, other_agreement, user_public_key, commit)
            with self.assertRaises(InvalidArgumentError):
                core.verify_pairing_qr(made_in_python, os.urandom(16), signing_key, key_agreement_key, user_public_key,
                                       commit)

    def test_sas_matches_reference_on_random_inputs(self):
        for _ in range(200):
            signing_key, key_agreement_key = random_keys() if _ % 50 == 0 else (b"\x04" + os.urandom(64),) * 2
            args = (os.urandom(16), signing_key, key_agreement_key, b"\x04" + os.urandom(64), os.urandom(32), os.urandom(32))
            try:
                sas = core.pairing_sas(*args)
            except ApError:
                continue   # nahodne bajty nejsou bod krivky - knihovna je odmitne, reference to nekontroluje
            self.assertEqual(sas, ref_sas(*args))
            self.assertRegex(sas, r"^[0-9]{6}$")

    def test_strict_qr_parsing(self):
        qr = self.vector["qr_text"]
        for broken in (qr.lower(), qr + " ", qr[:-1], qr.replace("AP-PAIR", "AP-PAIX"), "", "AP-PAIR:1"):
            with self.assertRaises(FormatError, msg=broken):
                core.parse_pairing_qr(broken)
        with self.assertRaises(ApError) as raised:
            core.parse_pairing_qr(qr.replace("AP-PAIR:1:", "AP-PAIR:2:"))
        self.assertEqual(raised.exception.name, "Unsupported")
        with self.assertRaises(VerificationFailedError):
            v = self.v
            core.verify_pairing_commit(v["commit"], v["signing_key"], v["key_agreement_key"], v["nonce_a"])

    def test_errors_and_connect_failure_names(self):
        self.assertTrue(issubclass(PeerOfflineError, NotFoundError))
        self.assertTrue(issubclass(NotFoundError, ApError))
        names = [core.connect_failure_name(code) for code in range(10)]
        self.assertEqual(names, ["none", "not_connected", "invalid", "in_progress", "peer_offline", "not_allowed",
                                 "throttled", "unavailable", "timeout", "other"])
        self.assertEqual(core.connect_failure_name(99), "")


# --- toky verze 2 pres ap.core.ControlClient a ap.server.ControlServer -----------------------------

class Version2Relay(TestRelay):
    """Testovaci relay z flow_relay rozsirena o prikazy verze 2 (stav sdileny mezi spojenimi)."""
    __test__ = False

    def __init__(self, fixture: dict):
        super().__init__(fixture)
        self.bound = {}          # pairing_id -> device_id schvalujiciho zarizeni
        self.commits = {}        # pairing_id -> zavazek ze start_device_add
        self.mailboxes = {}      # device_id -> [polozka]
        self.push_tokens = {}
        self.push_wakes = 0
        self.counter = 0

    def open(self, name, peer_name, account=None, versions=(1, 2), extra=None):
        peer = self.peers[peer_name]
        from flow_relay import Connection
        import ithaca.ap.server as server
        connection = Connection(name, peer)
        config = {"service_key": self.bytes("service_key"), "realm": self.world["realm"], "device_info": peer.info,
                  "account": account, "record_messages": True, "random": peer.noise_ephemeral,
                  "protocol_versions": list(versions)}
        config.update(extra or {})
        connection.client = core.ControlClient(config, peer.keys, self.now_ms)
        relay_core = server.create_relay_core(self.bytes("service_private_key"), self.world["node"])
        connection.server = relay_core.create_connection(peer.address, self.now_ms, protocol_versions=[1, 2])
        self.order.append(connection)
        self.connections[name] = connection
        self.pump()
        return connection

    def _notify(self, connection, notification):
        # device_add_pending nese zavazek, ktery relay ulozil se zadosti.
        if notification.get("type") == "device_add_pending" and notification["pairing_id"] in self.commits:
            notification = dict(notification, commit=self.commits[notification["pairing_id"]])
            if connection.online:
                connection.server.offer_notification(notification)
                self.log += connection.server.take_log()
            return
        super()._notify(connection, notification)

    def handle(self, connection, command):
        import ithaca.ap.server as server
        name = command.command
        done = lambda status="ok", **fields: self._complete(connection, command, server.result(status, **fields))
        state = connection.server.state()
        device_id = state.device_id if state.authenticated else b""
        if name in self.override_next:
            return super().handle(connection, command)
        if name == "start_device_add" and command.get("commit") is not None:
            super().handle(connection, command)
            pairing = self._pairing_of_device(device_id)
            self.commits[pairing["id"]] = command.commit
            return None
        if name == "device_add_challenge":
            pairing = self.pairings.get(command.pairing_id)
            if pairing is None:
                return done("expired")
            if self.bound.get(command.pairing_id, device_id) != device_id:
                return done("already_resolved")
            self.bound[command.pairing_id] = device_id
            done()
            for other in self.order:
                if other.online and other.peer.device_id == pairing["device_id"]:
                    self._notify(other, {"type": "device_add_challenged", "pairing_id": command.pairing_id,
                                         "nonce_a": command.nonce_a})
                elif other is not connection and other.online and other.server.state().user_id == command.user_id:
                    other.server.offer_notification({"type": "device_add_claimed", "pairing_id": command.pairing_id,
                                                     "claimed_by_device_id": device_id})
            return None
        if name == "device_add_reveal":
            done()
            for other in self.order:
                if other.online and other.peer.device_id == self.bound.get(command.pairing_id):
                    self._notify(other, {"type": "device_add_revealed", "pairing_id": command.pairing_id,
                                         "nonce_b": command.nonce_b})
            return None
        if name == "push_register":
            self.push_tokens[command.device_id] = command.token
            return done()
        if name == "push_unregister":
            self.push_tokens.pop(command.device_id, None)
            return done()
        if name == "mailbox_put":
            box = self.mailboxes.setdefault(command.target_device_id, [])
            if len(box) >= 512:
                return done("mailbox_full")
            self.counter += 1
            item = {"item_id": bytes([self.counter]) + bytes(15), "from_device_id": command.from_device_id,
                    "box": command.box, "stored_at": self.now_ms // 1000,
                    "expires_at": self.now_ms // 1000 + command.expires_in}
            box.append(item)
            done(item_id=item["item_id"], expires_at=item["expires_at"])
            targets = [other for other in self.order if other.online and other.peer.device_id == command.target_device_id]
            for other in targets:
                other.server.offer_notification({"type": "mailbox_available", "pending_items": len(box)})
            if not targets and command.target_device_id in self.push_tokens:
                self.push_wakes += 1
            return None
        if name == "mailbox_fetch":
            box = self.mailboxes.get(command.device_id, [])
            items = box[:command.max_items]
            return done(items=items, more=len(box) > len(items))
        if name == "mailbox_ack":
            box = self.mailboxes.get(command.device_id, [])
            self.mailboxes[command.device_id] = [item for item in box if item["item_id"] not in command.item_ids]
            return done()
        return super().handle(connection, command)


class Version2FlowTests(unittest.TestCase):
    def setUp(self):
        self.fixture = load_fixture("control-flows.json")
        self.relay = Version2Relay(self.fixture)
        self.world = self.fixture["world"]

    def open_registered(self, name, list_key, wrapped_key, versions=(1, 2)):
        connection = self.relay.open(name, name, self.relay.client_account(list_key, wrapped_key), versions)
        self.assertTrue(connection.client.state().registered)
        return connection

    def test_pairing_with_qr_and_short_code(self):
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_1"))
        pc = self.open_registered("pc", "signed_list_1", "wrapped_for_pc")
        self.assertEqual(pc.last("hello_completed").protocol_version, 2)
        mac = relay.open("mac", "mac")
        mac.client.push_random(b"\xb0" * 32)                          # nonce_b
        mac.client.start_device_add(self.world["email"], relay.now_ms)
        relay.pump()
        mac.client.confirm_device_add(self.world["device_add_totp"], relay.now_ms)
        relay.pump()
        qr = mac.last("device_add_code_ready").pairing_qr
        self.assertEqual(len(qr), 107)
        requested = pc.last("device_add_requested")
        self.assertTrue(requested.commitment)
        pairing_id = requested.pairing_id
        with self.assertRaises(InvalidArgumentError):
            pc.client.approve_device_add(pairing_id, relay.now_ms)    # bez otevreni nejde
        pc.client.verify_pairing_qr(pairing_id, qr, relay.now_ms)
        pc.client.push_random(b"\xa0" * 32)                           # nonce_a
        pc.client.claim_device_add(pairing_id, relay.now_ms)
        relay.pump()
        sas_new, sas_old = mac.last("pairing_sas_ready"), pc.last("pairing_sas_ready")
        self.assertEqual(sas_new.pairing_sas, sas_old.pairing_sas)
        self.assertFalse(sas_new.approver)
        self.assertTrue(sas_old.approver)
        mac_keys = mac.peer.keys.describe()
        self.assertEqual(sas_new.pairing_sas, ref_sas(pairing_id, mac_keys.signing_key,
                                                      mac_keys.key_agreement_key, relay.bytes("user_public_key"),
                                                      b"\xa0" * 32, b"\xb0" * 32))
        mac.client.confirm_pairing_code(relay.now_ms)
        pc.client.push_random(relay.bytes("wrap_ephemeral_scalar"))
        pc.client.approve_device_add(pairing_id, relay.now_ms)
        relay.pump()
        self.assertIsNotNone(mac.last("device_add_completed"))
        for entry in pc.peer.log + mac.peer.log:
            self.assertNotIn(sas_new.pairing_sas, entry.message)        # kratky kod se nikdy neloguje

    def test_pairing_short_code_needs_confirm_pairing_sas(self):
        """Cesta bez QR: schvaleni projde az po confirm_pairing_sas (knihovna neveri jen aplikaci)."""
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_1"))
        pc = self.open_registered("pc", "signed_list_1", "wrapped_for_pc")
        mac = relay.open("mac", "mac")
        mac.client.push_random(b"\xb0" * 32)
        mac.client.start_device_add(self.world["email"], relay.now_ms)
        relay.pump()
        mac.client.confirm_device_add(self.world["device_add_totp"], relay.now_ms)
        relay.pump()
        pairing_id = pc.last("device_add_requested").pairing_id
        pc.client.push_random(b"\xa0" * 32)
        pc.client.claim_device_add(pairing_id, relay.now_ms)
        relay.pump()
        self.assertIsNotNone(pc.last("pairing_sas_ready"))
        with self.assertRaises(InvalidArgumentError):
            pc.client.approve_device_add(pairing_id, relay.now_ms)    # kod nikdo nepotvrdil
        pc.client.confirm_pairing_sas(pairing_id, relay.now_ms)
        mac.client.confirm_pairing_code(relay.now_ms)
        pc.client.push_random(relay.bytes("wrap_ephemeral_scalar"))
        pc.client.approve_device_add(pairing_id, relay.now_ms)
        relay.pump()
        self.assertIsNotNone(mac.last("device_add_completed"))

    def test_approve_retry_keeps_sas_confirmation_until_connection_ends(self):
        """Opakovani schvaleni (pairing.md kap. 3): po odmitnuti relay `unavailable` jde
        confirm_pairing_sas i approve_device_add zopakovat na stejnem spojeni; po konci spojeni je stav
        otevreni pryc (jen v pameti) a nove spojeni zadost uz neschvali."""
        import ithaca.ap.server as server
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_1"))
        pc = self.open_registered("pc", "signed_list_1", "wrapped_for_pc")
        mac = relay.open("mac", "mac")
        mac.client.push_random(b"\xb0" * 32)
        mac.client.start_device_add(self.world["email"], relay.now_ms)
        relay.pump()
        mac.client.confirm_device_add(self.world["device_add_totp"], relay.now_ms)
        relay.pump()
        pairing_id = pc.last("device_add_requested").pairing_id
        pc.client.push_random(b"\xa0" * 32)
        pc.client.claim_device_add(pairing_id, relay.now_ms)
        relay.pump()
        self.assertIsNotNone(pc.last("pairing_sas_ready"))
        pc.client.confirm_pairing_sas(pairing_id, relay.now_ms)
        mac.client.confirm_pairing_code(relay.now_ms)
        # 1) Relay schvaleni docasne odmitne: rozhodnuti neni odeslane, potvrzeni kodu plati dal.
        relay.override_next["approve_device_add"] = server.result("unavailable")
        pc.client.push_random(relay.bytes("wrap_ephemeral_scalar"))
        pc.client.approve_device_add(pairing_id, relay.now_ms)
        relay.pump()
        failed = pc.last("operation_failed")
        self.assertEqual((failed.operation, failed.error_code), ("device_add_approve", "unavailable"))
        pc.client.confirm_pairing_sas(pairing_id, relay.now_ms)        # opakovane potvrzeni = ok
        pc.client.push_random(relay.bytes("wrap_ephemeral_scalar"))
        pc.client.approve_device_add(pairing_id, relay.now_ms)
        relay.pump()
        self.assertIsNotNone(mac.last("device_add_completed"))
        # 2) Po rozhodnuti uz ani potvrzeni kodu nejde.
        with self.assertRaises(InvalidArgumentError):
            pc.client.confirm_pairing_sas(pairing_id, relay.now_ms)

    def test_sas_confirmation_does_not_survive_lost_connection(self):
        """Vypadek spojeni A po confirm_pairing_sas: na zavrenem automatu i na novem spojeni
        confirm_pairing_sas ani approve_device_add neprojde (stav otevreni je jen v pameti spojeni;
        fasada Device tu vraci Io, dokud spojeni nebezi). Zadost jde jen zamitnout nebo nechat vyprset."""
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_1"))
        pc = self.open_registered("pc", "signed_list_1", "wrapped_for_pc")
        mac = relay.open("mac", "mac")
        mac.client.push_random(b"\xb0" * 32)
        mac.client.start_device_add(self.world["email"], relay.now_ms)
        relay.pump()
        mac.client.confirm_device_add(self.world["device_add_totp"], relay.now_ms)
        relay.pump()
        pairing_id = pc.last("device_add_requested").pairing_id
        pc.client.push_random(b"\xa0" * 32)
        pc.client.claim_device_add(pairing_id, relay.now_ms)
        relay.pump()
        pc.client.confirm_pairing_sas(pairing_id, relay.now_ms)
        relay.drop(pc)
        with self.assertRaises(InvalidArgumentError):
            pc.client.confirm_pairing_sas(pairing_id, relay.now_ms)    # automat je zavreny
        again = self.open_registered("pc", "signed_list_1", "wrapped_for_pc")
        relay.pump()
        with self.assertRaises(InvalidArgumentError):
            again.client.confirm_pairing_sas(pairing_id, relay.now_ms)
        with self.assertRaises(InvalidArgumentError):
            again.client.approve_device_add(pairing_id, relay.now_ms)

    def test_require_pairing_commitment_rejects_v1_request(self):
        """GD2-1: volba require_pairing_commitment z JSON konfigurace odmitne zadost bez zavazku i na verzi 1."""
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_1"))
        pc = relay.open("pc", "pc", relay.client_account("signed_list_1", "wrapped_for_pc"), (1,),
                        {"require_pairing_commitment": True})
        self.assertTrue(pc.client.state().registered)
        mac = relay.open("mac", "mac", versions=(1,))
        mac.client.start_device_add(self.world["email"], relay.now_ms)
        relay.pump()
        mac.client.confirm_device_add(self.world["device_add_totp"], relay.now_ms)
        relay.pump()
        self.assertIsNone(pc.last("device_add_requested"))
        failed = [event for event in pc.events if event.event == "operation_failed"
                  and event.operation == "device_add_pending"]
        self.assertEqual(len(failed), 1)
        self.assertEqual(failed[0].error_code, "version_incompatible")

    def test_mailbox_and_push(self):
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_2"))
        pc = self.open_registered("pc", "signed_list_2", "wrapped_for_pc")
        mac = self.open_registered("mac", "signed_list_2", "wrapped_for_mac")
        mac.client.register_push("fcm", "fcm-secret-token", relay.now_ms)
        relay.pump()
        self.assertEqual(mac.last("push_registered").platform, "fcm")
        relay.drop(mac)
        # Box zapeceti primitivum seal_to_device (obsah a AAD jsou jen ukazka - tvar urcuje aplikace).
        mac_described = mac.peer.keys.describe()
        sealed = primitives.seal_to_device(b"zprava", b"aad", mac.peer.device_id, mac_described.key_agreement_key)
        pc.client.mailbox_put(mac.peer.device_id, sealed, 3600, relay.now_ms)
        relay.pump()
        stored = pc.last("mailbox_stored")
        self.assertEqual(stored.target_device_id, mac.peer.device_id)
        self.assertEqual(relay.push_wakes, 1)
        mac2 = relay.open("mac2", "mac", relay.client_account("signed_list_2", "wrapped_for_mac"))
        mac2.client.mailbox_fetch(64, relay.now_ms)
        relay.pump()
        fetched = mac2.last("mailbox_fetched")
        self.assertEqual([item.box for item in fetched["items"]], [sealed])
        self.assertEqual(primitives.open_from_device(mac.peer.keys, fetched["items"][0].box, b"aad"), b"zprava")
        self.assertFalse(fetched.more)
        mac2.client.mailbox_ack([fetched["items"][0].item_id], relay.now_ms)
        relay.pump()
        self.assertEqual(mac2.last("mailbox_acked").item_ids, [stored.item_id])
        self.assertEqual(relay.mailboxes[mac.peer.device_id], [])
        relay.override_next["mailbox_put"] = {"status": "mailbox_full"}
        pc.client.mailbox_put(mac.peer.device_id, b"x", 60, relay.now_ms)
        relay.pump()
        failed = pc.last("operation_failed")
        self.assertEqual((failed.operation, failed.error_code), ("mailbox_put", "mailbox_full"))
        for entry in relay.log + mac.peer.log:
            self.assertNotIn("fcm-secret-token", entry.message)          # token push se nikdy neloguje

    def test_version_1_peer(self):
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_1"))
        pc = self.open_registered("pc", "signed_list_1", "wrapped_for_pc", versions=(1,))
        self.assertEqual(pc.last("hello_completed").protocol_version, 1)
        with self.assertRaises(ApError) as raised:
            pc.client.mailbox_fetch(10, relay.now_ms)
        self.assertEqual(raised.exception.name, "Unsupported")


if __name__ == "__main__":
    unittest.main()
