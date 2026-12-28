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
from flow_relay import load_fixture
from pairing_relay import PairingRelay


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


# --- toky verze 2 a 4 pres ap.core.ControlClient a ap.server.ControlServer -------------------------
# Pridani zarizeni jde jen ve verzi 4 (ucet zapeceteny pro nove zarizeni, podpis ap-ka/2); relay je
# pairing_relay.PairingRelay.

class Version2FlowTests(unittest.TestCase):
    def setUp(self):
        self.fixture = load_fixture("control-flows.json")
        self.relay = PairingRelay(self.fixture)
        self.world = self.fixture["world"]

    def open_registered(self, name, list_key, wrapped_key, versions=(1, 2, 3, 4)):
        connection = self.relay.open(name, name, self.relay.client_account(list_key, wrapped_key), versions)
        self.assertTrue(connection.client.state().registered)
        return connection

    def test_pairing_with_qr_and_short_code(self):
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_1"))
        pc = self.open_registered("pc", "signed_list_1", "wrapped_for_pc")
        self.assertEqual(pc.last("hello_completed").protocol_version, 4)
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
        pc.client.push_random(relay.bytes("wrap_ephemeral_scalar") * 2)    # zapeceteni uctu + obaleni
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
        pc.client.push_random(relay.bytes("wrap_ephemeral_scalar") * 2)    # zapeceteni uctu + obaleni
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
        pc.client.push_random(relay.bytes("wrap_ephemeral_scalar") * 2)    # zapeceteni uctu + obaleni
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
        """GD2-1: volba require_pairing_commitment z JSON konfigurace odmitne zadost bez zavazku i na verzi 1.
        Nove zarizeni pod verzi 4 zadost poslat nesmi, proto ji tu relay posle schvalujicimu zarizeni sam
        (device_add_pending bez zavazku na spojeni verze 1)."""
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_1"))
        pc = relay.open("pc", "pc", relay.client_account("signed_list_1", "wrapped_for_pc"), (1,),
                        {"require_pairing_commitment": True})
        self.assertTrue(pc.client.state().registered)
        self.assertEqual(pc.last("hello_completed").protocol_version, 1)
        mac_keys = relay.peers["mac"].keys.describe()
        pairing_id = relay.bytes("pairing_id")
        now = relay.now_ms // 1000
        relay._notify(pc, {"type": "device_add_pending", "pairing_id": pairing_id, "device_name": "MacBook",
                           "device_class": "computer", "signing_key": mac_keys.signing_key,
                           "key_agreement_key": mac_keys.key_agreement_key,
                           # Verze 1 podpis vyzaduje; plati-li, uz se nezkouma (zavazek se kontroluje driv).
                           "key_agreement_signature": b"\x01" * 64, "requested_at": now,
                           "expires_at": now + 300, "client_address": "127.0.0.1"})
        relay.pump()
        self.assertIsNone(pc.last("device_add_requested"))
        failed = [event for event in pc.events if event.event == "operation_failed"
                  and event.operation == "device_add_pending"]
        self.assertEqual(len(failed), 1)
        self.assertEqual(failed[0].error_code, "version_incompatible")
        self.assertEqual(relay.commands.count("reject_device_add"), 1)    # zadost zamitnuta bez dotazu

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
