"""Toky ridiciho spojeni pres API Pythonu.

@component apssh-python-tests
@purpose Test registrace, pridani zarizeni a spojeni: apssh.core.ControlClient proti apssh.server.ControlServer v pameti, bajty zprav a log proti control-flows.json.
@depends apssh-python
"""
from __future__ import annotations

import unittest

import apssh
import apssh.core as core
import apssh.server as server
from flow_relay import TestRelay, expected_flow, load_fixture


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

    def start_device_add(self, name: str):
        relay = self.relay
        device = relay.open(name, name)
        device.client.start_device_add(self.world["email"], relay.now_ms)
        relay.pump()
        self.assertIsNotNone(device.last("device_add_created"))
        device.client.confirm_device_add(self.world["device_add_totp"], relay.now_ms)
        relay.pump()
        self.assertIsNotNone(device.last("device_add_code_ready"))
        return device

    def test_registration(self):
        relay, world = self.relay, self.world
        pc = relay.open("pc", "pc")
        self.assertEqual(pc.last("hello_completed").device_state, "unregistered")
        pc.client.start_registration(world["email"], relay.now_ms)
        relay.pump()
        self.assertEqual(pc.last("registration_created").registration_code, world["registration_code"])
        relay.confirm_email(pc)
        self.assertIsNotNone(pc.last("registration_email_confirmed"))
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
        self.assertEqual(relay.commands, ["lookup_device", "session_ready", "start_registration", "verify_registration_code",
                                          "verify_registration_code", "create_account"])
        self.check_flow("registration")

    def test_device_add_approved(self):
        relay, world = self.relay, self.world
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
        relay.at(560)
        mac.client.confirm_pairing_code(relay.now_ms)
        relay.at(600)
        pc.client.push_random(relay.bytes("wrap_ephemeral_scalar"))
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
        pc.client.connect(mac.peer.device_id, "apssh", relay.now_ms)
        relay.pump()
        accepted = pc.last("connect_accepted")
        self.assertEqual(accepted.session_id.hex(), world["session_id"])
        self.assertEqual(accepted.session_token.hex(), world["caller_token"])
        self.assertEqual(accepted.target_device_id, mac.peer.device_id)
        incoming = mac.last("incoming_session_received")
        self.assertEqual(incoming.from_device_id, pc.peer.device_id)
        self.assertEqual(incoming.session_token.hex(), world["target_token"])
        # Cil mimo seznam a vlastni zarizeni automat odmitne bez zpravy.
        for target, application in ((relay.peers["notebook"].device_id, "apssh"), (pc.peer.device_id, "apssh"),
                                    (mac.peer.device_id, "Apssh")):
            with self.assertRaises(apssh.InvalidArgumentError):
                pc.client.connect(target, application, relay.now_ms)
        mac.client.close()
        relay.pump()
        self.assertEqual(mac.client.state().close_reason, "local")
        self.assertEqual(mac.server.state().close_reason, "bye_shutdown")
        pc.client.connect(mac.peer.device_id, "apssh", relay.now_ms)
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
        with self.assertRaises(apssh.InvalidArgumentError):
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


if __name__ == "__main__":
    unittest.main()
