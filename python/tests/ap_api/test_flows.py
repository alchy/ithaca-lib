"""Toky ridiciho spojeni pres API Pythonu.

@component ap-python-tests
@purpose Test vsech jedenacti toku z control-flows.json (registrace, pridani zarizeni ve verzi 4, spojeni, vypadek): ap.core.ControlClient proti ap.server.ControlServer v pameti, bajty zprav a log proti vektoru.
@depends python-core, ap-python
"""
from __future__ import annotations

import unittest

from ithaca import ap
import ithaca.ap.core as core
import ithaca.ap.server as server
from flow_relay import TestRelay, expected_flow, load_fixture
from pairing_relay import PairingRelay


class FlowTests(unittest.TestCase):
    maxDiff = None

    def setUp(self):
        self.fixture = load_fixture("control-flows.json")
        self.relay = TestRelay(self.fixture)
        self.world = self.fixture["world"]

    def check_flow(self, name: str) -> None:
        expected, actual = expected_flow(self.fixture, name), self.relay.snapshot()
        self.assertEqual(sorted(actual["connections"]), sorted(expected["connections"]))
        for connection, messages in expected["connections"].items():
            self.assertEqual(actual["connections"][connection], messages, connection)
        self.assertEqual(sorted(actual["log"]), sorted(expected["log"]))
        for writer, entries in expected["log"].items():
            self.assertEqual(actual["log"][writer], entries, writer)

    def open_registered(self, name: str, list_key: str, wrapped_key: str):
        connection = self.relay.open(name, name, self.relay.client_account(list_key, wrapped_key))
        self.assertEqual(connection.last("hello_completed").device_state, "registered")
        self.assertTrue(connection.client.state().registered)
        return connection

    def version4(self) -> PairingRelay:
        """Toky pridani zarizeni: vsechna spojeni i relay verze 1-4 (pridani zarizeni jen ve verzi 4)."""
        self.relay = PairingRelay(self.fixture)
        return self.relay

    def claim(self, approver, device, pairing_key: str, nonce_a_key: str = "nonce_a") -> None:
        """Schvalujici pocitac zadost otevre (nonce_a ze sveta); obe strany pak ukazuji stejny kratky kod."""
        relay = self.relay
        approver.client.push_random(relay.bytes(nonce_a_key))
        approver.client.claim_device_add(relay.bytes(pairing_key), relay.now_ms)
        relay.pump()
        self.assertEqual(approver.last("pairing_sas_ready").pairing_sas, device.last("pairing_sas_ready").pairing_sas)

    def start_device_add(self, name: str, nonce_b_key: str = "nonce_b"):
        relay = self.relay
        device = relay.open(name, name)
        device.client.push_random(relay.bytes(nonce_b_key))
        device.client.start_device_add(self.world["email"], relay.now_ms)
        relay.pump()
        self.assertIsNotNone(device.last("device_add_created"))
        device.client.confirm_device_add(self.world["device_add_totp"], relay.now_ms)
        relay.pump()
        self.assertIsNotNone(device.last("device_add_code_ready"))
        return device

    def start_registration(self):
        relay = self.relay
        pc = relay.open("pc", "pc")
        self.assertEqual(pc.last("hello_completed").device_state, "unregistered")
        self.assertEqual(pc.last("hello_completed").pending_id, b"")
        pc.client.start_registration(self.world["email"], relay.now_ms)
        relay.pump()
        return pc

    def test_every_flow_of_the_fixture_has_a_test(self):
        tested = {"registration", "registration_reset", "registration_expired", "registration_cancelled",
                  "registration_throttled", "device_add_approved", "device_add_rejected", "device_add_expired",
                  "device_add_two_computers_stale_list", "connect", "pending_after_outage"}
        self.assertEqual({flow["name"] for flow in self.fixture["flows"]}, tested)

    def test_registration(self):
        self.registration(reset=False)

    def test_registration_reset(self):
        self.registration(reset=True)

    def test_registration_expired(self):
        relay = self.relay
        pc = self.start_registration()
        relay.expire_registration(pc)
        self.assertIsNotNone(pc.last("registration_expired"))
        with self.assertRaises(ap.InvalidArgumentError):
            pc.client.confirm_registration(self.world["registration_totp"], relay.now_ms)
        self.check_flow("registration_expired")

    def test_registration_cancelled(self):
        relay = self.relay
        pc = self.start_registration()
        pc.client.cancel_registration(relay.now_ms)
        relay.pump()
        self.assertIsNotNone(pc.last("registration_cancelled"))
        self.assertNotIn(pc.peer.device_id, relay.registrations)
        self.check_flow("registration_cancelled")

    def test_registration_throttled(self):
        self.relay.override_next["start_registration"] = server.result("throttled", retry_after=900,
                                                                      limit="registration_email")
        pc = self.start_registration()
        failed = pc.last("operation_failed")
        self.assertEqual((failed.operation, failed.error_code, failed.retry_after), ("register", "throttled", 900))
        self.check_flow("registration_throttled")

    def test_device_add_rejected(self):
        relay = self.version4()
        relay.add_account(relay.bytes("signed_list_1"))
        relay.at(500)
        pc = self.open_registered("pc", "signed_list_1", "wrapped_for_pc")
        relay.at(540)
        mac = self.start_device_add("mac")
        relay.at(600)
        pc.client.reject_device_add(relay.bytes("pairing_id"), relay.now_ms)
        relay.pump()
        self.assertFalse(pc.last("device_add_decided").approved)
        self.assertEqual(mac.last("device_add_ended").end, "rejected")
        self.assertFalse(mac.client.state().registered)
        self.check_flow("device_add_rejected")

    def test_device_add_expired(self):
        relay = self.version4()
        relay.add_account(relay.bytes("signed_list_1"))
        relay.at(500)
        pc = self.open_registered("pc", "signed_list_1", "wrapped_for_pc")
        relay.at(540)
        mac = self.start_device_add("mac")
        relay.at(841)
        relay.expire_pairing(relay.bytes("pairing_id"))
        self.assertEqual(mac.last("device_add_ended").end, "expired")
        resolved = pc.last("device_add_resolved_elsewhere")
        self.assertEqual(resolved.outcome, "expired")
        self.assertFalse(resolved.resolved_by_device_id)
        with self.assertRaises(ap.InvalidArgumentError):   # zadost uz automat nezna
            pc.client.approve_device_add(relay.bytes("pairing_id"), relay.now_ms)
        self.check_flow("device_add_expired")

    def test_device_add_two_computers_stale_list(self):
        relay = self.version4()
        relay.add_account(relay.bytes("signed_list_2"))
        relay.at(86000)
        pc = self.open_registered("pc", "signed_list_2", "wrapped_for_pc")
        mac = self.open_registered("mac", "signed_list_2", "wrapped_for_mac")
        relay.at(86340)
        notebook = self.start_device_add("notebook")
        relay.at(86350)
        phone = self.start_device_add("phone", "nonce_b_2")
        for computer in (pc, mac):
            self.assertEqual(sum(1 for event in computer.events if event.event == "device_add_requested"), 2)

        # PC otevre zadost Notebooku, MacBook zadost telefonu; druhy pocitac dostane device_add_claimed.
        relay.at(86360)
        self.claim(pc, notebook, "pairing_id")
        self.assertIsNotNone(mac.last("device_add_claimed_elsewhere"))
        relay.at(86370)
        self.claim(mac, phone, "pairing_id_2", "nonce_a_2")
        self.assertIsNotNone(pc.last("device_add_claimed_elsewhere"))
        relay.at(86380)
        pc.client.confirm_pairing_sas(relay.bytes("pairing_id"), relay.now_ms)
        mac.client.confirm_pairing_sas(relay.bytes("pairing_id_2"), relay.now_ms)

        relay.hold = True
        relay.at(86400)
        pc.client.push_random(relay.bytes("account_seal_ephemeral_scalar") + relay.bytes("notebook_wrap_ephemeral_scalar"))
        pc.client.approve_device_add(relay.bytes("pairing_id"), relay.now_ms)
        relay.pump()
        self.assertIsNotNone(pc.last("device_add_decided"))
        relay.at(86410)
        mac.client.push_random(relay.bytes("account_seal_ephemeral_scalar_2"))
        mac.client.approve_device_add(relay.bytes("pairing_id_2"), relay.now_ms)
        relay.pump()
        # stale_list automat vyridi sam: ceka na device_list_update, uzivatele se znovu nepta.
        self.assertIsNone(mac.last("device_add_decided"))
        self.assertIsNone(mac.last("operation_failed"))

        relay.at(86420)
        relay.release()
        self.assertEqual(mac.last("device_add_decided").pairing_id, relay.bytes("pairing_id_2"))
        self.assertEqual(mac.client.state().device_list_version, 4)
        self.assertEqual(pc.client.state().device_list_version, 4)
        self.assertEqual(mac.last("device_add_resolved_elsewhere").resolved_by_device_id, pc.peer.device_id)

        relay.at(86500)
        notebook.client.confirm_pairing_code(relay.now_ms)
        relay.pump()
        relay.at(86510)
        phone.client.confirm_pairing_code(relay.now_ms)
        relay.pump()
        self.assertEqual(len(notebook.last("device_add_completed").wrapped_user_key), 113)
        self.assertEqual(notebook.client.state().device_list_version, 4)
        self.assertEqual(phone.last("device_add_completed").wrapped_user_key, b"")
        self.assertTrue(phone.client.state().registered)
        stored = core.describe_device_list(relay.accounts[self.world["user_id"]]["signed_list"])
        self.assertEqual((stored.version, len(stored.devices)), (4, 4))
        self.check_flow("device_add_two_computers_stale_list")

    def test_pending_after_outage(self):
        relay = self.version4()
        relay.add_account(relay.bytes("signed_list_1"))
        relay.at(500)
        pc = self.open_registered("pc", "signed_list_1", "wrapped_for_pc")
        relay.at(540)
        mac = self.start_device_add("mac")
        relay.at(550)
        self.claim(pc, mac, "pairing_id")
        relay.at(560)
        mac.client.confirm_pairing_code(relay.now_ms)
        pc.client.confirm_pairing_sas(relay.bytes("pairing_id"), relay.now_ms)
        # MacBook podepise dohodovy klic pro ucet, PC schvali; vysledek MacBooku relay doruci az po vypadku.
        relay.hold = True
        relay.at(600)
        pc.client.push_random(relay.bytes("account_seal_ephemeral_scalar") + relay.bytes("wrap_ephemeral_scalar"))
        pc.client.approve_device_add(relay.bytes("pairing_id"), relay.now_ms)
        relay.pump()
        self.assertTrue(pc.last("device_add_decided").approved)
        relay.drop(mac)
        self.assertEqual(mac.client.state().close_reason, "network")
        relay.release()
        self.assertIsNone(mac.last("device_add_completed"))

        # Nove spojeni nezna nonce_b ani podpis tohoto parovani: schvalenou zadost z pending zahodi.
        relay.at(660)
        again = relay.open("mac-2", "mac")
        hello = again.last("hello_completed")
        self.assertEqual(hello.device_state, "unregistered")
        self.assertEqual(hello.pending.state, "approved")
        # Id rozpracovane operace: `pending_id` jsou bajty jako ostatni id; `pending.id` zustava hex text.
        self.assertEqual(hello.pending_id, relay.bytes("pairing_id"))
        self.assertEqual(hello.pending.id, self.world["pairing_id"])
        ended = again.last("device_add_ended")
        self.assertEqual((ended.end, ended.discard_reason), ("discarded", "commitment_lost"))
        self.assertIsNone(again.last("device_add_completed"))
        self.assertFalse(again.client.state().registered)
        self.assertEqual(again.server.state().device_state, "unregistered")
        self.check_flow("pending_after_outage")

    def registration(self, reset: bool):
        relay, world = self.relay, self.world
        relay.account_reset = reset
        pc = self.start_registration()
        self.assertEqual(pc.last("registration_created").registration_code, world["registration_code"])
        relay.confirm_email(pc)
        self.assertIsNotNone(pc.last("registration_email_confirmed"))
        if not reset:
            pc.client.confirm_registration(world["wrong_totp"], relay.now_ms)
            relay.pump()
            failed = pc.last("operation_failed")
            self.assertEqual((failed.operation, failed.error_code), ("register_confirm", "bad_code"))
        # Nahoda automatu: uzivatelsky klic a jednorazovy klic obaleni pro vlastni zarizeni.
        pc.client.push_random(relay.bytes("user_private_scalar") + relay.bytes("self_wrap_ephemeral_scalar"))
        pc.client.confirm_registration(world["registration_totp"], relay.now_ms)
        relay.pump()
        completed = pc.last("registration_completed")
        self.assertEqual(completed.user_id, world["user_id"])
        self.assertEqual(completed.signed_device_list.hex(), world["signed_list_1"])
        self.assertEqual(completed.wrapped_user_key.hex(), world["wrapped_for_pc"])
        self.assertEqual(completed.user_public_key.hex(), world["user_public_key"])
        self.assertTrue(pc.client.state().registered)
        self.assertEqual(pc.server.state().device_state, "registered")
        self.assertEqual(relay.accounts[world["user_id"]]["signed_list"].hex(), world["signed_list_1"])
        expected = ["lookup_device", "session_ready", "start_registration", "verify_registration_code", "create_account"]
        if not reset:
            expected.insert(3, "verify_registration_code")
        self.assertEqual(relay.commands, expected)
        self.check_flow("registration_reset" if reset else "registration")

    def test_device_add_approved(self):
        relay, world = self.version4(), self.world
        relay.add_account(relay.bytes("signed_list_1"))
        relay.at(500)
        pc = self.open_registered("pc", "signed_list_1", "wrapped_for_pc")
        relay.at(540)
        mac = self.start_device_add("mac")
        requested = pc.last("device_add_requested")
        self.assertEqual(requested.device_name, "MacBook")
        self.assertEqual(requested.new_device_id, mac.peer.device_id)
        # Obe zarizeni ukazuji stejny parovaci kod; stejny da i pomocna funkce.
        self.assertEqual(requested.pairing_code, mac.last("device_add_code_ready").pairing_code)
        self.assertEqual(requested.pairing_code,
                         core.pairing_code(mac.peer.keys.describe().signing_key, relay.bytes("user_public_key")))
        relay.at(550)
        self.claim(pc, mac, "pairing_id")
        relay.at(560)
        mac.client.confirm_pairing_code(relay.now_ms)
        pc.client.confirm_pairing_sas(relay.bytes("pairing_id"), relay.now_ms)
        relay.at(600)
        # Verze 4: nejdriv zapeceteny ucet pro MacBook, po jeho podpisu (ap-ka/2) obaleni klice a schvaleni.
        pc.client.push_random(relay.bytes("account_seal_ephemeral_scalar") + relay.bytes("wrap_ephemeral_scalar"))
        pc.client.approve_device_add(relay.bytes("pairing_id"), relay.now_ms)
        relay.pump()
        self.assertTrue(pc.last("device_add_decided").approved)
        self.assertEqual(pc.last("device_list_changed").version, 2)
        completed = mac.last("device_add_completed")
        self.assertEqual(completed.signed_device_list.hex(), world["signed_list_2"])
        self.assertEqual(completed.wrapped_user_key.hex(), world["wrapped_for_mac"])
        self.assertTrue(mac.client.state().registered)
        self.assertEqual(mac.server.state().device_state, "registered")
        self.assertNotIn(relay.bytes("pairing_id"), relay.pairings)
        self.check_flow("device_add_approved")

    def test_connect(self):
        relay, world = self.relay, self.world
        relay.add_account(relay.bytes("signed_list_2"))
        relay.at(700)
        pc = self.open_registered("pc", "signed_list_2", "wrapped_for_pc")
        mac = self.open_registered("mac", "signed_list_2", "wrapped_for_mac")
        pc.client.connect(mac.peer.device_id, "shell", relay.now_ms)
        relay.pump()
        accepted = pc.last("connect_accepted")
        self.assertEqual(accepted.session_id.hex(), world["session_id"])
        self.assertEqual(accepted.session_token.hex(), world["caller_token"])
        self.assertEqual(accepted.target_device_id, mac.peer.device_id)
        incoming = mac.last("incoming_session_received")
        self.assertEqual(incoming.from_device_id, pc.peer.device_id)
        self.assertEqual(incoming.session_token.hex(), world["target_token"])
        # Cil mimo seznam a vlastni zarizeni automat odmitne bez zpravy.
        for target, application in ((relay.peers["notebook"].device_id, "shell"), (pc.peer.device_id, "shell"),
                                    (mac.peer.device_id, "Ap")):
            with self.assertRaises(ap.InvalidArgumentError):
                pc.client.connect(target, application, relay.now_ms)
        mac.client.close()
        relay.pump()
        self.assertEqual(mac.client.state().close_reason, "local")
        self.assertEqual(mac.server.state().close_reason, "bye_shutdown")
        pc.client.connect(mac.peer.device_id, "shell", relay.now_ms)
        relay.pump()
        failed = pc.last("operation_failed")
        self.assertEqual((failed.operation, failed.error_code), ("connect", "peer_offline"))
        self.check_flow("connect")

    def test_operation_never_ends_without_the_result_of_the_relay(self):
        relay = self.relay
        pc = relay.open("pc", "pc")
        pc.client.start_registration(self.world["email"], relay.now_ms)
        pc.server.receive(pc.client.take_output(), relay.now_ms)
        commands = pc.server.take_commands()
        self.assertEqual([command.command for command in commands], ["start_registration"])
        self.assertTrue(commands[0].awaits_result)
        self.assertEqual(commands[0].email, self.world["email"])
        self.assertEqual(pc.server.take_output(), b"")   # bez vysledku relay zarizeni nic nedostane
        with self.assertRaises(ap.InvalidArgumentError):
            pc.server.complete(commands[0].id + 1000, server.result("ok"), relay.now_ms)
        pc.server.complete(commands[0].id, server.result("throttled", retry_after=900, limit="registration_email"),
                           relay.now_ms)
        pc.client.receive(pc.server.take_output(), relay.now_ms)
        failed = pc.client.take_events()[-1]
        self.assertEqual((failed.event, failed.error_code, failed.retry_after), ("operation_failed", "throttled", 900))
        with self.assertRaises(ValueError):
            server.result("done")
        with self.assertRaises(ValueError):
            server.result("ok", token=b"")

    def test_own_device_name_before_registration(self):
        relay = self.relay
        pc = relay.open("pc", "pc")
        with self.assertRaises(ap.InvalidArgumentError):
            pc.client.set_own_device_name("", relay.now_ms)
        pc.client.set_own_device_name("PC-nove", relay.now_ms)    # nove hello
        pc.client.start_registration(self.world["email"], relay.now_ms)
        pc.server.receive(pc.client.take_output(), relay.now_ms)
        commands = pc.server.take_commands()
        self.assertEqual(commands[0].command, "lookup_device")      # hello s novym jmenem
        with self.assertRaises(ap.InvalidArgumentError):
            pc.client.set_own_device_name("PC-jine", relay.now_ms)  # registrace uz bezi

    def test_log_time_is_the_time_of_the_call(self):
        relay = self.relay
        relay.at(500)
        pc = relay.open("pc", "pc")
        self.assertTrue(pc.peer.log and relay.log)
        self.assertEqual({entry.timestamp_us for entry in pc.peer.log + relay.log}, {relay.now_ms * 1000})
        # Volani bez casu (konec transportu) nese cas posledniho volani, ktere cas predalo.
        relay.at(520)
        pc.server.tick(relay.now_ms)
        pc.server.transport_closed("network")
        closing = pc.server.take_log()
        self.assertIn('"event":"disconnect"', closing[-1].message)
        self.assertEqual({entry.timestamp_us for entry in closing}, {relay.now_ms * 1000})

    def test_calls_with_their_own_time(self):
        """Volani, ktera driv cas nebrala, ho umi dostat: zaznam logu pak nese cas sveho volani."""
        relay = self.relay
        relay.at(500)
        pc = relay.open("pc", "pc")
        pc.client.take_log()
        pc.server.take_log()
        later = relay.seconds(900)
        expired = {"type": "register_expired", "registration_id": relay.bytes("registration_id")}
        self.assertIs(pc.server.offer_notification(expired, later), True)
        pc.server.notify(expired, later + 1)
        pc.server.close("shutdown", later + 2)
        stamps = [entry.timestamp_us for entry in pc.server.take_log()]
        self.assertTrue(stamps)
        self.assertEqual(stamps[-1], (later + 2) * 1000)
        self.assertTrue(all(later * 1000 <= stamp <= (later + 2) * 1000 for stamp in stamps), stamps)

        # Zarizeni: konec transportu uprostred handshaku zapise relay_handshake_failed s casem volani.
        peer = relay.peers["mac"]
        client = core.ControlClient({"service_key": relay.bytes("service_key"), "realm": self.world["realm"],
                                     "device_info": peer.info}, peer.keys, relay.now_ms)
        client.take_log()
        client.transport_closed("network", later + 5)
        log = client.take_log()
        self.assertIn('"event":"relay_handshake_failed"', log[-1].message)
        self.assertEqual({entry.timestamp_us for entry in log}, {(later + 5) * 1000})

        mac = relay.open("mac", "mac")
        mac.client.take_log()
        mac.server.take_log()
        mac.client.close(later + 10)
        self.assertLessEqual({entry.timestamp_us for entry in mac.client.take_log()}, {(later + 10) * 1000})
        self.assertEqual(mac.client.state().close_reason, "local")
        mac.server.transport_closed("peer", later + 11)
        closing = mac.server.take_log()
        self.assertIn('"event":"disconnect"', closing[-1].message)
        self.assertEqual(closing[-1].timestamp_us, (later + 11) * 1000)

    def test_rename_and_revoke_a_device(self):
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_2"))
        pc = self.open_registered("pc", "signed_list_2", "wrapped_for_pc")
        mac = self.open_registered("mac", "signed_list_2", "wrapped_for_mac")
        version = pc.client.state().device_list_version
        pc.client.rename_device(mac.peer.device_id, "Mac-novy", relay.now_ms)
        relay.pump()
        changed = pc.last("device_list_changed")
        self.assertEqual(changed.version, version + 1)
        self.assertEqual(relay.accounts[self.world["user_id"]]["signed_list"], changed.signed_device_list)
        described = core.describe_device_list(mac.last("device_list_changed").signed_device_list)
        self.assertIn("Mac-novy", [device.name for device in described.devices])
        with self.assertRaises(ap.InvalidArgumentError):
            pc.client.revoke_device(pc.peer.device_id, relay.now_ms)        # samo sebe ne
        with self.assertRaises(ap.ApError):
            pc.client.rename_device(bytes(32), "X", relay.now_ms)           # nezname zarizeni
        pc.client.revoke_device(mac.peer.device_id, relay.now_ms)
        relay.pump()
        described = core.describe_device_list(pc.last("device_list_changed").signed_device_list)
        self.assertEqual(described.version, version + 2)
        self.assertEqual([device.device_id for device in described.devices], [pc.peer.device_id])
        self.assertEqual(relay.accounts[self.world["user_id"]]["devices"], [pc.peer.device_id])

    def test_device_list_change_waits_for_the_relay(self):
        """Seznam po zmene plati az po potvrzeni relay; soubezna zmena dostane stale_list a lze ji zopakovat."""
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_2"))
        pc = self.open_registered("pc", "signed_list_2", "wrapped_for_pc")
        mac = self.open_registered("mac", "signed_list_2", "wrapped_for_mac")
        version = pc.client.state().device_list_version
        pc.client.rename_device(mac.peer.device_id, "Mac-od-pc", relay.now_ms)
        self.assertEqual(pc.client.state().device_list_version, version)        # jeste neplati
        with self.assertRaises(ap.InvalidArgumentError):
            pc.client.rename_device(mac.peer.device_id, "Mac-jine", relay.now_ms)   # ceka na verdikt
        mac.client.rename_device(mac.peer.device_id, "Mac-sam", relay.now_ms)
        relay.pump()
        self.assertIsNone(pc.last("operation_failed"))
        self.assertEqual(pc.last("device_list_changed").version, version + 1)
        failed = mac.last("operation_failed")
        self.assertEqual((failed.operation, failed.error_code), ("hello", "stale_list"))
        self.assertEqual(mac.client.state().device_list_version, version + 1)
        held = relay.accounts[self.world["user_id"]]["signed_list"]
        self.assertEqual(mac.last("device_list_changed").signed_device_list, held)
        mac.client.rename_device(mac.peer.device_id, "Mac-sam", relay.now_ms)   # znovu nad drzenym seznamem
        relay.pump()
        self.assertEqual(mac.client.state().device_list_version, version + 2)

    def test_device_list_change_without_verdict(self):
        """Bez verdiktu relay (konec spojeni) prijde operation_failed unavailable a drzeny seznam zustava."""
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_2"))
        pc = self.open_registered("pc", "signed_list_2", "wrapped_for_pc")
        mac = self.open_registered("mac", "signed_list_2", "wrapped_for_mac")
        version = pc.client.state().device_list_version
        pc.client.revoke_device(mac.peer.device_id, relay.now_ms)
        relay.drop(pc)
        failed = pc.last("operation_failed")
        self.assertEqual((failed.operation, failed.error_code), ("hello", "unavailable"))
        self.assertEqual(pc.events[-1].event, "connection_closed")
        self.assertEqual(pc.client.state().device_list_version, version)
        self.assertIsNone(pc.last("device_list_changed"))

    def test_offer_notification_returns_whether_it_was_sent(self):
        relay = self.relay
        pc = relay.open("pc", "pc")
        expired = {"type": "register_expired", "registration_id": relay.bytes("registration_id")}
        resolved = {"type": "device_add_resolved", "pairing_id": relay.bytes("pairing_id"), "outcome": "expired"}
        # Neregistrovanemu zarizeni oznameni pro registrovana nepatri: False bez vyjimky; notify() ji hlasi dal.
        self.assertIs(pc.server.offer_notification(resolved), False)
        with self.assertRaises(ap.InvalidArgumentError):
            pc.server.notify(resolved)
        self.assertIs(pc.server.offer_notification(expired), True)
        self.assertTrue(pc.server.take_output())
        with self.assertRaises(ap.ApError):          # vadne oznameni zustava chybou
            pc.server.offer_notification({"type": "nonsense"})
        pc.server.transport_closed("protocol")
        self.assertEqual(pc.server.state().close_reason, "protocol_error")
        self.assertIn('"reason":"protocol_error"', pc.server.take_log()[-1].message)
        self.assertIs(pc.server.offer_notification(expired), False)   # po konci spojeni
        pc.client.transport_closed("protocol")
        self.assertEqual(pc.client.state().close_reason, "protocol_error")

    def test_discard_device_add_with_the_time_of_the_call(self):
        relay = self.version4()
        relay.add_account(relay.bytes("signed_list_1"))
        relay.at(500)
        self.open_registered("pc", "signed_list_1", "wrapped_for_pc")
        relay.at(540)
        mac = self.start_device_add("mac")
        mac.client.take_log()
        relay.at(550)
        mac.client.discard_device_add(relay.now_ms)
        log = mac.client.take_log()
        self.assertIn('"event":"device_add_discarded"', log[-1].message)
        self.assertIn('"reason":"not_confirmed"', log[-1].message)
        self.assertEqual(log[-1].timestamp_us, relay.now_ms * 1000)
        self.assertEqual(mac.client.take_events()[-1].end, "discarded")
        with self.assertRaises(ap.InvalidArgumentError):
            mac.client.discard_device_add()


if __name__ == "__main__":
    unittest.main()
