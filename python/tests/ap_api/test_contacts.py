"""Relace mezi ucty pres fasadu ap.Device: registr kontaktu, spojeni po hrane a prichozi relace od kontaktu.

@component ap-python-tests
@purpose Test relace mezi zarizenimi dvou uctu: pripnuti klice a seznamu kontaktu, connect_contact, incoming_session s peer_user_id, otisk klice protejsku, odmitnuti cizince a aplikace mimo contact_applications
@depends ap-python

Dva profily dvou ruznych uctu (kazdy jina e-mailova adresa) proti DeviceRelay; hranu mezi ucty plni test do
DeviceRelay.edges (to dela skutecny relay po pozvance). Klic a seznam kontaktu bere test z uloziste relay
testu - aplikace je ma z baliku pozvanky.
"""
from __future__ import annotations

import os
import tempfile
import unittest

from ithaca import ap
import device_relay
from device_relay import REGISTRATION_TOTP
from test_device import ADDRESS, LIMIT, RELAY, Watch, open_device, receive_exactly

CHAT = "chat"


def register_as(device, watch: Watch, email: str) -> str:
    device.connect()
    device.wait_connected(20000)
    device.register_account(email)
    watch.wait("registration_email_confirmed")
    device.complete_registration(REGISTRATION_TOTP)
    watch.wait("registration_completed")
    return device.status().user_id


class ContactSessions(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory(prefix="ap-contacts-", ignore_cleanup_errors=True)
        self.addCleanup(self.folder.cleanup)
        self.opened = []
        self.addCleanup(RELAY.edges.clear)

    def tearDown(self):
        for device in self.opened:
            device.free()
        self.assertEqual(RELAY.failures, [])

    def device(self, name: str, **options) -> ap.Device:
        device = open_device(os.path.join(self.folder.name, name), name, **options)
        self.opened.append(device)
        return device

    def pair(self, applications=(CHAT,), bob_applications=(CHAT,)):
        """Alice a Bob, kazdy jiny ucet, navzajem pripnuti a hrana; vraci (alice, bob, watche, user_id)."""
        alice = self.device("alice", contact_applications=list(applications))
        bob = self.device("bob", contact_applications=list(bob_applications))
        a_seen, b_seen = Watch(alice), Watch(bob)
        a_user = register_as(alice, a_seen, "alice@firma.cz")
        b_user = register_as(bob, b_seen, "bob@firma.cz")
        for owner, other_user in ((alice, b_user), (bob, a_user)):
            account = RELAY.accounts[other_user]
            record = owner.directory_pin(account["user_public_key"], account["signed_list"])
            self.assertEqual(record.user_id, other_user)
        RELAY.edges.add(frozenset((a_user, b_user)))
        return alice, bob, a_seen, b_seen, a_user, b_user

    def test_session_between_accounts_carries_the_peer_account(self):
        alice, bob, a_seen, b_seen, a_user, b_user = self.pair()
        self.assertEqual(len(alice.directory()), 1)
        bob_id = bob.status().device_id
        with alice.connect_contact(bob_id, CHAT, 15000) as caller:
            incoming = b_seen.wait("incoming_session")
            self.assertEqual(incoming.peer_user_id, a_user)
            self.assertEqual(incoming.application, CHAT)
            with bob.accept_incoming(incoming.session_id) as target:
                caller.wait_open(int(LIMIT * 1000))
                target.wait_open(int(LIMIT * 1000))
                caller_state, target_state = caller.state(), target.state()
                self.assertEqual(caller_state.peer_user_id, b_user)
                self.assertFalse(caller_state.peer_own_account)
                self.assertEqual(target_state.peer_user_id, a_user)
                self.assertEqual(caller_state.peer_user_fp, alice.directory()[0].user_fp)
                caller.send(b"hello contact")
                self.assertEqual(receive_exactly(target, 13), b"hello contact")
                target.send(b"reply")
                self.assertEqual(receive_exactly(caller, 5), b"reply")

    def test_a_contact_is_refused_when_the_application_is_not_enabled(self):
        alice, bob, a_seen, b_seen, a_user, b_user = self.pair(bob_applications=())
        bob_id = bob.status().device_id
        with self.assertRaises(ap.ApError):
            alice.connect_contact(bob_id, "other", 5000)   # alice: aplikace neni povolena (InvalidArgument)
        # Bob nema contact_applications: relay incoming_session pusti, zarizeni ho odmitne (not_contact) a noha neprijde.
        with alice.connect_contact(bob_id, CHAT, 5000) as caller:
            with self.assertRaises(ap.ApError):
                caller.wait_open(3000)
        self.assertFalse([event for event in b_seen.seen if event.event == "incoming_session"])

    def test_unknown_device_and_missing_edge(self):
        alice, bob, a_seen, b_seen, a_user, b_user = self.pair()
        bob_id = bob.status().device_id
        RELAY.edges.clear()
        with self.assertRaises(ap.ApError):
            alice.connect_contact(bob_id, CHAT, 5000)   # relay: bez hrany not_allowed
        RELAY.edges.add(frozenset((a_user, b_user)))
        self.assertTrue(alice.directory_remove(b_user))
        with self.assertRaises(ap.InvalidArgumentError):
            alice.connect_contact(bob_id, CHAT, 5000)   # zarizeni uz neni v registru
        self.assertFalse(alice.directory_remove(b_user))

    def test_directory_verdicts(self):
        alice, bob, a_seen, b_seen, a_user, b_user = self.pair()
        account = RELAY.accounts[b_user]
        self.assertEqual(alice.directory_update(b_user, account["signed_list"]), "unchanged")
        with self.assertRaises(ap.ApError):
            alice.directory_pin(RELAY.accounts[a_user]["user_public_key"], account["signed_list"])


if __name__ == "__main__":
    unittest.main()
