"""Spojeni nad skutecnou siti pres API Pythonu.

@component ap-python-tests
@purpose Test funkci nad siti: compat, ap.core.Connection proti automatu relay za testovacim serverem TLS + WebSocket na 127.0.0.1, relace dvou zarizeni pres datovou nohu, asyncio, overeni certifikatu.
@depends python-core, ap-python, ap_transport-tests

Protistrana: tests/ap/transport/tls_test_server.py (jen standardni knihovna) bezi ve vlakne
tohoto procesu; ridici spojeni za nim obsluhuje automat relay z ap.server (trida Backend).
Zarizeni mluvi skutecnym WebSocketem pres TLS; testovacimu korenovemu certifikatu veri volbou
transportu `test_root` (jen pro testy). Nic nejde mimo 127.0.0.1.
"""
from __future__ import annotations

import asyncio
import os
import sys
import threading
import time
import unittest
from pathlib import Path

from ithaca import ap
import ithaca.ap.core as core
import ithaca.ap.server as server
from flow_relay import FIXTURE_DIR, load_fixture

sys.path.insert(0, str(FIXTURE_DIR.parent.parent / "ap" / "transport"))
import tls_test_server  # noqa: E402

TEST_ROOT = (FIXTURE_DIR / "tls" / "test-root.pem").read_bytes()
WORLD = load_fixture("control-flows.json")["world"]


def now_ms() -> int:
    return int(time.time() * 1000)


class Backend:
    """Automat relay za testovacim serverem: jedno spojeni = jeden ap.server.ControlServer.

    Bezi cely ve vlakne testovaciho serveru (asyncio); test z nej cte jen pocitadla."""

    def __init__(self):
        self.relay = server.create_relay_core(bytes.fromhex(WORLD["service_private_key"]), WORLD["node"])
        self.online = {}          # device_id -> (automat, websocket)
        self.failures = []
        self.connections = 0

    def _account_of(self, device_id: bytes):
        known = [bytes.fromhex(WORLD["devices"][name]["device_id"]) for name in ("pc", "mac")]
        if device_id not in known:
            return None
        return {"user_id": WORLD["user_id"], "user_public_key": bytes.fromhex(WORLD["user_public_key"]),
                "signed_device_list": bytes.fromhex(WORLD["signed_list_2"])}

    async def __call__(self, websocket) -> None:
        self.connections += 1
        automaton = self.relay.create_connection("127.0.0.1", now_ms())
        device_id = b""
        try:
            while True:
                kind, payload = await websocket.receive()
                if kind != "binary":
                    automaton.transport_closed("peer" if kind == "close" else "network")
                    if kind == "close":
                        await websocket.close(1000)
                    return
                automaton.receive(payload, now_ms())
                # Vyrizeny prikaz muze vydat dalsi (lookup_device -> session_ready): dokud nejake jsou.
                commands = automaton.take_commands()
                while commands:
                    for command in commands:
                        device_id = automaton.state().device_id
                        self._handle(automaton, websocket, device_id, command)
                    commands = automaton.take_commands()
                self._flush(automaton, websocket)
                if automaton.state().closed:
                    await websocket.close(1000)
                    return
        except Exception as error:   # chyba obsluhy patri do vysledku testu, ne do vlakna serveru
            self.failures.append(repr(error))
            websocket.abort()
        finally:
            if self.online.get(device_id, (None, None))[0] is automaton:
                del self.online[device_id]

    @staticmethod
    def _flush(automaton, websocket) -> None:
        output = automaton.take_output()
        if output:
            websocket.send_binary(output)

    def _handle(self, automaton, websocket, device_id: bytes, command) -> None:
        name = command.command
        fields = {}
        status = "ok"
        if name == "lookup_device":
            account = self._account_of(device_id)
            if account is not None:
                fields["account"] = account
        elif name == "session_ready":
            self.online[device_id] = (automaton, websocket)
        elif name == "start_registration":
            fields = {"id": bytes.fromhex(WORLD["registration_id"]), "registration_code": WORLD["registration_code"],
                      "expires_at": now_ms() // 1000 + 1800}
        elif name == "open_session":
            target = self.online.get(command.target_device_id)
            if target is None:
                status = "peer_offline"
            else:
                fields = {"id": bytes.fromhex(WORLD["session_id"]), "session_token": bytes.fromhex(WORLD["caller_token"]),
                          "leg_node": WORLD["leg_node"]}
                automaton.complete(command.id, server.result(status, **fields), now_ms())
                target[0].notify({"type": "incoming_session", "session_id": bytes.fromhex(WORLD["session_id"]),
                                  "from_device_id": device_id, "application": command.application,
                                  "session_token": bytes.fromhex(WORLD["target_token"]), "leg_node": WORLD["leg_node"]})
                self._flush(*target)
                return
        if command.awaits_result:
            automaton.complete(command.id, server.result(status, **fields), now_ms())


BACKEND = Backend()
PORTS = tls_test_server.start_in_thread(BACKEND)


def relay(port_name: str = "good") -> str:
    return "127.0.0.1:%d" % PORTS[port_name]


TRANSPORT = {"test_root": TEST_ROOT, "connect_timeout_ms": 5000, "open_timeout_ms": 8000}


def device_keys(name: str) -> core.DeviceKeys:
    described = WORLD["devices"][name]
    return core.DeviceKeys.from_serialized(
        bytes.fromhex(described["signing_private_scalar"]) + bytes.fromhex(described["key_agreement_private_scalar"]))


def device_config(name: str, registered: bool) -> dict:
    config = {"relay": relay(), "transport": TRANSPORT, "service_key": bytes.fromhex(WORLD["service_key"]),
              "realm": WORLD["realm"], "device_info": WORLD["devices"][name]["device_info"],
              "reconnect": {"first_delay_ms": 100, "max_delay_ms": 400}}
    if registered:
        config["account"] = {"user_id": WORLD["user_id"], "user_public_key": bytes.fromhex(WORLD["user_public_key"]),
                             "signed_device_list": bytes.fromhex(WORLD["signed_list_2"]),
                             "wrapped_user_key": bytes.fromhex(WORLD["wrapped_for_" + name])}
    return config


def wait_event(connection, name: str, seen: list, timeout: float = 10.0):
    """Ceka na udalost daneho jmena; vse prijate pridava do `seen`."""
    deadline = time.monotonic() + timeout
    checked = 0
    while True:
        for event in seen[checked:]:
            if event.event == name:
                return event
        checked = len(seen)
        expired = time.monotonic() >= deadline
        fresh = connection.wait_events(0 if expired else 200)
        seen.extend(fresh)
        if expired and not fresh:
            raise AssertionError("event %s did not arrive; seen: %s" % (name, [event.event for event in seen]))


def collect(session, log: dict, done, timeout: float = 20.0) -> None:
    """Sbira udalosti a data relace, dokud `done()` nerekne dost."""
    deadline = time.monotonic() + timeout
    while not done():
        if time.monotonic() >= deadline:
            raise AssertionError("session did not get there; events: %s" % [event.event for event in log["events"]])
        events, received = session.wait(100)
        log["events"].extend(events)
        log["data"] += received


def has_event(log: dict, name: str) -> bool:
    return any(event.event == name for event in log["events"])


class CompatTests(unittest.TestCase):
    def test_compat_returns_the_service_key(self):
        answer = core.compat(relay(), "0.1.0", TRANSPORT)
        self.assertTrue(answer.compatible)
        self.assertEqual(answer.relay_version, "0.1.0")
        self.assertEqual(answer.minimum_client_version, "0.1.0")
        self.assertEqual(answer.service_key, tls_test_server.SERVICE_KEY)
        self.assertFalse(core.compat(relay(), "0.0.1", TRANSPORT).compatible)

    def test_certificate_is_verified(self):
        with self.assertRaises(ap.VerificationFailedError):
            core.compat(relay("wrong_name"), "0.1.0", TRANSPORT)
        with self.assertRaises(ap.VerificationFailedError):
            core.compat(relay("expired"), "0.1.0", TRANSPORT)
        # Bez `test_root` plati uloziste systemu: testovaci autoritu nezna.
        with self.assertRaises(ap.VerificationFailedError):
            core.compat(relay(), "0.1.0", {"open_timeout_ms": 8000})
        with self.assertRaises(ap.VerificationFailedError):
            core.compat(relay(), "0.1.0")

    def test_errors(self):
        with self.assertRaises(ap.InvalidArgumentError):
            core.compat(relay(), "1.2", TRANSPORT)
        with self.assertRaises(ap.InvalidArgumentError):
            core.compat("https://relay.example.org", "0.1.0", TRANSPORT)
        with self.assertRaises(ap.InvalidArgumentError):
            core.compat(relay(), "0.1.0", {"no_verify": True})          # vypnout overeni nejde - klic neexistuje
        with self.assertRaises(ap.FormatError):
            core.compat(relay(), "0.1.0", {"test_root": b"not a certificate"})
        with self.assertRaises(ap.ApError) as raised:
            core.compat(relay(), "9.9.9", TRANSPORT)
        self.assertEqual(raised.exception.name, "Busy")
        with self.assertRaises(ap.ApError) as raised:
            core.compat(relay("refused"), "0.1.0", TRANSPORT)
        self.assertEqual(raised.exception.name, "Io")


class ConnectionTests(unittest.TestCase):
    def test_hello_registration_and_close(self):
        with core.Connection(device_config("notebook", False), device_keys("notebook")) as connection:
            seen = []
            hello = wait_event(connection, "hello_completed", seen)
            self.assertEqual(hello.device_state, "unregistered")
            self.assertEqual([event.event for event in seen[:2]], ["link_connecting", "link_opened"])
            self.assertEqual(seen[0].attempt, 1)
            self.assertIn("TLSv1.3", seen[1].description)

            state = connection.state()
            self.assertEqual(state.relay, relay())
            self.assertEqual(state.link, "open")
            self.assertEqual(state.state, "ready")
            self.assertFalse(state.registered)
            self.assertEqual(state.device_id, bytes.fromhex(WORLD["devices"]["notebook"]["device_id"]))

            connection.start_registration(WORLD["email"])
            created = wait_event(connection, "registration_created", seen)
            self.assertEqual(created.registration_code, WORLD["registration_code"])
            self.assertEqual(created.registration_id, bytes.fromhex(WORLD["registration_id"]))
            with self.assertRaises(ap.ApError):
                connection.connect(bytes(32), "ssh")          # neregistrovane zarizeni se spojit nemuze

            connection.close()
            wait_event(connection, "connection_stopped", seen, timeout=0)
            closed = [event for event in seen if event.event == "connection_closed"]
            self.assertEqual(closed[-1].reason, "local")
            self.assertEqual(connection.state().link, "stopped")
            with self.assertRaises(ap.ApError) as raised:
                connection.send_hello()
            self.assertEqual(raised.exception.name, "Io")

            log = connection.take_log()
            messages = [record.message for record in log]
            for event in ("control_connecting", "control_connected", "hello_completed", "control_disconnected"):
                self.assertTrue(any(message.startswith('{"event":"%s"' % event) for message in messages), event)
            self.assertTrue(all(record.channel.startswith("ap.") for record in log))
            self.assertGreater(log[0].timestamp_us, 1_600_000_000_000_000)      # systemove hodiny
            self.assertEqual(connection.take_log(), [])
        self.assertEqual(BACKEND.failures, [])

    def test_configuration_errors(self):
        keys = device_keys("pc")
        config = device_config("pc", False)
        for change in ({"relay": None}, {"relay": "wss://relay.example.org"}, {"random": b"\x00" * 32},
                       {"record_messages": True}, {"transport": {"verify": False}}, {"unknown": 1},
                       {"reconnect": {"first_delay_ms": 0}}):
            with self.subTest(change=change), self.assertRaises(ap.InvalidArgumentError):
                core.Connection({**config, **change}, keys)

    def test_unreachable_relay_retries_and_closes_at_once(self):
        config = {**device_config("pc", True), "relay": relay("refused")}
        with core.Connection(config, device_keys("pc")) as connection:
            seen = []
            failed = wait_event(connection, "link_connect_failed", seen)
            self.assertEqual(failed.reason, "tcp")
            self.assertEqual(wait_event(connection, "retry_scheduled", seen).attempt, 2)
            started = time.monotonic()
            connection.close()
            self.assertLess(time.monotonic() - started, 4.0)

    def test_asyncio_wait(self):
        async def scenario():
            with core.Connection(device_config("pc", True), device_keys("pc")) as connection:
                seen = []
                ticks = 0
                while not any(event.event == "hello_completed" for event in seen):
                    waiting = asyncio.ensure_future(connection.wait_events_async(200))
                    while not waiting.done():            # smycka udalosti behem cekani bezi dal
                        await asyncio.sleep(0.001)
                        ticks += 1
                    seen.extend(waiting.result())
                connection.close()
                return seen, ticks
        seen, ticks = asyncio.run(asyncio.wait_for(scenario(), 20))
        hello = [event for event in seen if event.event == "hello_completed"][0]
        self.assertEqual(hello.device_state, "registered")
        self.assertGreater(ticks, 0)


class SessionTests(unittest.TestCase):
    def test_two_devices_exchange_data_over_the_leg(self):
        pc_keys, mac_keys = device_keys("pc"), device_keys("mac")
        with core.Connection(device_config("pc", True), pc_keys) as pc, \
             core.Connection(device_config("mac", True), mac_keys) as mac:
            pc_seen, mac_seen = [], []
            self.assertEqual(wait_event(pc, "hello_completed", pc_seen).device_state, "registered")
            self.assertEqual(wait_event(mac, "hello_completed", mac_seen).device_state, "registered")
            self.assertEqual(pc.state().device_list_version, 2)

            mac_id = bytes.fromhex(WORLD["devices"]["mac"]["device_id"])
            pc.connect(mac_id, "ssh")
            accepted = wait_event(pc, "connect_accepted", pc_seen)
            incoming = wait_event(mac, "incoming_session_received", mac_seen)
            self.assertEqual(incoming.application, "ssh")

            with pc.open_session(accepted) as caller, mac.open_session(incoming) as target:
                caller_log = {"events": [], "data": b""}
                target_log = {"events": [], "data": b""}
                with self.assertRaises(ap.InvalidArgumentError):
                    caller.send(b"too early")
                collect(caller, caller_log, lambda: has_event(caller_log, "session_opened"))
                collect(target, target_log, lambda: has_event(target_log, "session_opened"))
                opened = [event for event in caller_log["events"] if event.event == "session_opened"][0]
                self.assertEqual(opened.peer_device_id, mac_id)
                self.assertEqual(caller.state().role, "caller")
                self.assertEqual(target.state().state, "open")
                self.assertEqual(caller.state().leg_node, WORLD["leg_node"])

                to_target = bytes(index * 7 % 251 for index in range(300_000))
                to_caller = bytes(index * 3 % 241 for index in range(70_000))
                caller.send(to_target)
                target.send(to_caller)
                collect(target, target_log, lambda: len(target_log["data"]) >= len(to_target))
                collect(caller, caller_log, lambda: len(caller_log["data"]) >= len(to_caller))
                self.assertEqual(target_log["data"], to_target)
                self.assertEqual(caller_log["data"], to_caller)
                self.assertEqual(target.state().bytes_received, len(to_target))

                # asyncio: odeslani a cekani v pomocnem vlakne.
                async def ping_pong():
                    await caller.send_async(b"ping")
                    received = b""
                    while len(received) < 4:
                        _events, chunk = await target.wait_async(200)
                        received += chunk
                    return received
                self.assertEqual(asyncio.run(asyncio.wait_for(ping_pong(), 20)), b"ping")

                # wake: zapamatuje se pred wait a prerusi wait(-1) jineho vlakna.
                target.wake()
                events, chunk = target.wait(-1)
                self.assertEqual([event.event for event in events][-1:], ["woken"])
                self.assertEqual(chunk, b"")
                self.assertNotIn("woken", [event.event for event in target.wait(0)[0]])
                woke = {}
                waiter = threading.Thread(target=lambda: woke.update(events=target.wait(-1)[0]))
                waiter.start()
                time.sleep(0.1)
                target.wake()
                waiter.join(20)
                self.assertFalse(waiter.is_alive())
                self.assertIn("woken", [event.event for event in woke["events"]])

                caller.close()
                collect(target, target_log, lambda: has_event(target_log, "connection_stopped"))
                closed = [event for event in target_log["events"] if event.event == "session_closed"][0]
                self.assertTrue(closed.clean)
                self.assertEqual(closed.reason, "peer")
                self.assertTrue(target.state().stopped)
                with self.assertRaises(ap.ApError):
                    caller.send(b"after close")
                messages = [record.message for record in caller.take_log()]
                for event in ("leg_connecting", "leg_connected", "e2e_handshake_completed", "leg_closed"):
                    self.assertTrue(any(message.startswith('{"event":"%s"' % event) for message in messages), event)
        self.assertEqual(BACKEND.failures, [])

    def test_leg_close_codes(self):
        with core.Connection(device_config("pc", True), device_keys("pc")) as pc:
            wait_event(pc, "hello_completed", [])
            base = {"event": "connect_accepted", "target_device_id": bytes.fromhex(WORLD["devices"]["mac"]["device_id"]),
                    "session_id": bytes.fromhex(WORLD["session_id"])}
            cases = (({"session_token": b"\xEE" * 32, "leg_node": "rejected"}, 4001, "token_invalid"),
                     ({"session_token": bytes.fromhex(WORLD["caller_token"]), "leg_node": "lonely"}, 4002, "pair_timeout"))
            for fields, code, reason in cases:
                with self.subTest(code=code), pc.open_session({**base, **fields}) as session:
                    log = {"events": [], "data": b""}
                    collect(session, log, lambda: has_event(log, "connection_stopped"))
                    closed = [event for event in log["events"] if event.event == "link_closed"][0]
                    self.assertEqual(closed.code, code)
                    self.assertEqual(closed.reason, reason)
                    failed = [event for event in log["events"] if event.event == "session_failed"][0]
                    self.assertEqual(failed.transport_reason, reason)
            # Uzel nohy od relay se overuje driv, nez se pouzije v adrese.
            with self.assertRaises(ap.InvalidArgumentError):
                pc.open_session({**base, "session_token": bytes(32), "leg_node": "../control"})


if __name__ == "__main__":
    unittest.main()
