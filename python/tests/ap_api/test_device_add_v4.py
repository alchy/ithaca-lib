"""Pridani zarizeni vazane na ucet (verze 4 ridicich zprav) pres API Pythonu.

@component ap-python-tests
@purpose Toky verze 4 pres ap.core.ControlClient a ap.server: nove zarizeni podepise dohodovy klic (ap-ka/2) jen pro ucet s platnym user_sig, schvalujici zarizeni prijme jen podpis pro vlastni ucet a pod verzi 4 pridani zarizeni nejde.
@depends python-core, ap-python

Relay je pairing_relay.PairingRelay; zlovolny relay podvrhne zapeceteny ucet (account_rewrite)
nebo podpis noveho zarizeni (signature_override). Overuji jen automaty knihovny.
"""
from __future__ import annotations

import unittest

from ithaca import ap
from ithaca.ap import primitives
from flow_relay import load_fixture
from pairing_relay import PairingRelay

ADD_ACCOUNT_TAG = b"ap-add-account/1"     # associated data zapeceteneho uctu = tag || pairing_id
OTHER_USER_ID = "u_" + "ab" * 16          # cizi ucet, ktery relay zkusi podstrcit


def ended(connection):
    return [event for event in connection.events if event.event == "device_add_ended"]


class Version4FlowTests(unittest.TestCase):
    def setUp(self):
        self.fixture = load_fixture("control-flows.json")
        self.world = self.fixture["world"]
        self.relay = PairingRelay(self.fixture)
        self.relay.add_account(self.relay.bytes("signed_list_1"))
        self.pc = self.relay.open("pc", "pc", self.relay.client_account("signed_list_1", "wrapped_for_pc"))
        self.assertTrue(self.pc.client.state().registered)
        self.assertEqual(self.pc.last("hello_completed").protocol_version, 4)

    def start(self):
        """Nove zarizeni (mac) pozada o pridani, pc zadost otevre a oba potvrdi kratky kod."""
        relay = self.relay
        mac = relay.open("mac", "mac")
        relay.request_device_add(mac)
        pairing_id = relay.open_and_confirm(self.pc, mac)
        return mac, pairing_id

    def test_whole_flow_signs_for_the_account_of_the_approver(self):
        """Kontrola sestavy: ucet dojde zapeceteny, podpis ap-ka/2 plati pro ucet pc a mac je pridany."""
        relay = self.relay
        mac, pairing_id = self.start()
        relay.approve(self.pc, pairing_id)
        version4 = [name for name in relay.commands if name in ("device_add_account", "device_add_signed")]
        self.assertEqual(version4, ["device_add_account", "device_add_signed"])
        self.assertIsNotNone(mac.last("device_add_completed"))
        mac_keys = mac.peer.keys.describe()
        primitives.verify_key_agreement_signature_for_account(
            mac_keys.signing_key, mac_keys.key_agreement_key, self.world["realm"], self.world["user_id"],
            relay.signatures[pairing_id])
        self.assertIn(mac.peer.device_id, relay.accounts[self.world["user_id"]]["devices"])

    def test_new_device_refuses_account_forged_by_relay(self):
        """(a) Relay podvrhne zapeceteny ucet s jinym user_id (realm i nonce_a sedi, user_sig ne): nove
        zarizeni nic nepodepise (zadny device_add_signed) a pridani zahodi s duvodem account_invalid."""
        relay = self.relay
        mac, pairing_id = self.start()
        mac_keys = mac.peer.keys.describe()
        forged = []

        def rewrite(rewritten_pairing_id, sealed):
            associated = ADD_ACCOUNT_TAG + rewritten_pairing_id
            plaintext = primitives.open_from_device(mac.peer.keys, sealed, associated)
            own_user_id = self.world["user_id"].encode()
            self.assertEqual(len(own_user_id), len(OTHER_USER_ID))
            self.assertEqual(plaintext.count(own_user_id), 1)
            changed = plaintext.replace(own_user_id, OTHER_USER_ID.encode())
            forged.append(changed)
            return primitives.seal_to_device(changed, associated, mac.peer.device_id, mac_keys.key_agreement_key)

        relay.account_rewrite = rewrite
        relay.approve(self.pc, pairing_id)
        self.assertEqual(len(forged), 1)
        self.assertIn("device_add_account", relay.commands)
        # Nove zarizeni nic nepodepise (druhou vrstvu, kontrolu podpisu automatem relay, tak test nepotrebuje).
        self.assertFalse(any('"device_add_key_signed"' in entry.message for entry in mac.peer.log))
        self.assertNotIn("device_add_signed", relay.commands)
        self.assertEqual(relay.signatures, {})
        self.assertEqual([(event.end, event.discard_reason) for event in ended(mac)],
                         [("discarded", "account_invalid")])
        self.assertIsNone(mac.last("device_add_completed"))
        self.assertFalse(mac.client.state().registered)
        self.assertNotIn("approve_device_add", relay.commands)
        self.assertEqual(relay.accounts[self.world["user_id"]]["devices"], [self.pc.peer.device_id])

    def test_approver_rejects_signature_for_another_account(self):
        """(b) Relay doruci pc podpis ap-ka/2 noveho zarizeni pro jiny ucet: pc zadost zamitne
        (reject_device_add, zadne approve_device_add) a seznam uctu se nezmeni."""
        relay = self.relay
        mac, pairing_id = self.start()
        relay.signature_override = mac.peer.keys.describe_for_account(
            self.world["realm"], OTHER_USER_ID).key_agreement_signature
        held_list = relay.accounts[self.world["user_id"]]["signed_list"]
        relay.approve(self.pc, pairing_id)
        self.assertIn("device_add_signed", relay.commands)
        self.assertEqual(relay.commands.count("reject_device_add"), 1)
        self.assertNotIn("approve_device_add", relay.commands)
        self.assertTrue(any("key_agreement_signature_invalid" in entry.message for entry in self.pc.peer.log))
        self.assertTrue(any("device_add_signature_forged" in entry.message for entry in self.pc.peer.log))
        invalid = [event for event in self.pc.events if event.event == "pairing_signature_invalid"]
        self.assertEqual([event.pairing_id for event in invalid], [pairing_id])     # od 11300, jednou
        self.assertEqual([event.end for event in ended(mac)], ["rejected"])
        self.assertFalse(mac.client.state().registered)
        self.assertEqual(relay.accounts[self.world["user_id"]]["signed_list"], held_list)
        self.assertEqual(self.pc.client.state().device_list_version, 1)

    def test_device_add_needs_version_4(self):
        """(c) Spojeni pod verzi 4 (zarizeni nebo relay nabizi nejvys 3): start_device_add vyhodi
        Unsupported a k relay nic neodejde. Odpoved relay `version_incompatible` na device_add_request pod
        verzi 4 overuje C++ (test_server.cpp): klient knihovny takovy pozadavek vubec neposle."""
        relay = self.relay
        for name, client_versions, server_versions in (("mac-v3", (1, 2, 3), None),
                                                       ("mac-relay-v3", (1, 2, 3, 4), (1, 2, 3)),
                                                       ("mac-v1", (1,), None)):
            mac = relay.open(name, "mac", versions=client_versions, server_versions=server_versions)
            self.assertLess(mac.last("hello_completed").protocol_version, 4, name)
            with self.assertRaises(ap.ApError) as raised:
                mac.client.start_device_add(self.world["email"], relay.now_ms)
            self.assertEqual(raised.exception.name, "Unsupported", name)
            self.assertIsInstance(raised.exception, ap.UnsupportedError, name)
            self.assertEqual(raised.exception.code, 5, name)
            relay.pump()
            self.assertNotIn("start_device_add", relay.commands, name)
            self.assertIsNone(mac.last("device_add_created"), name)
            relay.drop(mac)


if __name__ == "__main__":
    unittest.main()
