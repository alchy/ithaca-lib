"""Relace mezi dvema zarizenimi pres API Pythonu.

@component ap-python-tests
@purpose Test relace mezi zarizenimi: cely retez registrace -> pridani zarizeni -> connect -> incoming_session -> dve ap.core.DeviceSession pres hloupou rouru -> vymena dat; zaporne pripady.
@depends python-core, ap-python
"""
from __future__ import annotations

import unittest

from ithaca import ap
import ithaca.ap.core as core
from flow_relay import load_fixture
from pairing_relay import PairingRelay

MEBIBYTE = 1024 * 1024
TOKEN_INVALID, PAIR_TIMEOUT, MESSAGE_TOO_BIG = 4001, 4002, 1009
CLOSE_REASONS = {TOKEN_INVALID: "token_invalid", PAIR_TIMEOUT: "pair_timeout"}


class LegPipe:
    """Hloupa roura misto relay (ap-protocol.md, kap. 7): prvni zprava kazde nohy je presne
    32 B tokenu; roura tokeny sparuje a dal jen preleva bajty. Do sparovani drzi nejvys 4 KiB;
    vic = zavreni kodem 1009 (jako skutecny relay; zarizeni to vidi jako konec nohy "peer")."""

    def __init__(self, caller_token: bytes, target_token: bytes):
        self.tokens = [caller_token, target_token]
        self.arrived = [False, False]
        self.closed = [0, 0]
        self.queues = [b"", b""]      # bajty cekajici na stranu 0 / 1
        self.seen = b""               # vse, co rourou proslo za tokeny (to, co vidi relay)

    def message(self, side: int, data: bytes) -> int:
        """Zprava od strany `side`; vraci kod zavreni nohy nebo 0."""
        if self.closed[side]:
            return self.closed[side]
        if not self.arrived[side]:
            if data != self.tokens[side]:
                self.closed[side] = TOKEN_INVALID
                return TOKEN_INVALID
            self.arrived[side] = True
            return 0
        if not all(self.arrived) and len(self.queues[1 - side]) + len(data) > 4096:
            self.closed[side] = MESSAGE_TOO_BIG
            return MESSAGE_TOO_BIG
        self.queues[1 - side] += data
        self.seen += data
        return 0

    def deliver(self, side: int) -> bytes:
        if not all(self.arrived):
            return b""
        data, self.queues[side] = self.queues[side], b""
        return data


class Side:
    def __init__(self, session: core.DeviceSession):
        self.session = session
        self.events = []
        self.received = b""
        self.log = []

    def collect(self) -> None:
        self.events += self.session.take_events()
        self.received += self.session.take_received()
        self.log += self.session.take_log()

    def last(self, event: str):
        for item in reversed(self.events):
            if item.event == event:
                return item
        return None

    def names(self) -> list:
        return [item.event for item in self.events]


def pump(pipe: LegPipe, sides: list, now_ms: int, tamper=None) -> None:
    """Prenasi bajty obema smery, dokud je co. Kazdy vystup relace = jedna zprava roury."""
    moved = True
    while moved:
        moved = False
        for index, side in enumerate(sides):
            if side is None:
                continue
            while True:
                data = side.session.take_output()
                if not data:
                    break
                moved = True
                code = pipe.message(index, data)
                if code:
                    side.session.transport_closed(CLOSE_REASONS[code])
            side.collect()
        for index, side in enumerate(sides):
            if side is None:
                continue
            data = pipe.deliver(index)
            if not data:
                continue
            moved = True
            if tamper is not None:
                data = tamper(index, data)
            try:
                side.session.receive(data, now_ms)
            except ap.ApError:
                pass   # relace chybu sama zapsala a zavrela se; test se pta na udalosti
            side.collect()


def pattern(size: int, salt: int) -> bytes:
    block = bytes((index * 31 + salt) & 0xFF for index in range(4099))
    return (block * (size // len(block) + 1))[:size]


class SessionTests(unittest.TestCase):
    maxDiff = None

    def setUp(self):
        self.fixture = load_fixture("control-flows.json")
        self.world = self.fixture["world"]
        self.relay = PairingRelay(self.fixture)

    # --- pomocne ---
    def account(self, list_key: str) -> dict:
        return {"user_id": self.world["user_id"], "user_public_key": self.relay.bytes("user_public_key"),
                "realm": self.world["realm"], "signed_device_list": self.relay.bytes(list_key)}

    def config(self, role: str, own: str, peer: str, list_key: str = "signed_list_2", **extra) -> tuple:
        relay = self.relay
        config = {"role": role, "session_id": relay.bytes("session_id"),
                  "session_token": relay.bytes("caller_token" if role == "caller" else "target_token"),
                  "peer_device_id": relay.peers[peer].device_id, "leg_node": "1", "account": self.account(list_key)}
        config.update(extra)
        return config, relay.peers[own].keys

    def direct(self, caller_list: str = "signed_list_2", target_list: str = "signed_list_2", caller: str = "pc",
               target: str = "mac"):
        """Dve relace primo z konfigurace (bez ridiciho spojeni)."""
        now = self.relay.now_ms
        sides = [Side(core.DeviceSession(*self.config("caller", caller, target, caller_list), now)),
                 Side(core.DeviceSession(*self.config("target", target, caller, target_list), now))]
        return LegPipe(self.relay.bytes("caller_token"), self.relay.bytes("target_token")), sides

    # --- cely retez ---
    def test_registration_device_add_connect_and_data_over_two_sessions(self):
        relay, world = self.relay, self.world
        # 1. Registrace prvniho zarizeni (PC).
        pc = relay.open("pc", "pc")
        pc.client.start_registration(world["email"], relay.now_ms)
        relay.pump()
        relay.confirm_email(pc)
        # Automaty testu berou nahodu z fronty (vektory): uzivatelsky klic a klice obaleni.
        pc.client.push_random(relay.bytes("user_private_scalar") + relay.bytes("self_wrap_ephemeral_scalar"))
        pc.client.confirm_registration(world["registration_totp"], relay.now_ms)
        relay.pump()
        self.assertIsNotNone(pc.last("registration_completed"))
        # 2. Pridani druheho zarizeni (MacBook): kod z telefonu, parovaci kod na obou, schvaleni.
        # Verze 4: zadost se zavazkem, kratky kod na obou, ucet zapeceteny pro MacBook a jeho podpis ap-ka/2.
        mac = relay.open("mac", "mac")
        relay.request_device_add(mac)
        requested = pc.last("device_add_requested")
        self.assertEqual(requested.pairing_code, mac.last("device_add_code_ready").pairing_code)
        pairing_id = relay.open_and_confirm(pc, mac)
        self.assertEqual(pc.last("pairing_sas_ready").pairing_sas, mac.last("pairing_sas_ready").pairing_sas)
        relay.approve(pc, pairing_id)
        self.assertEqual(relay.commands.count("device_add_signed"), 1)
        self.assertIsNotNone(mac.last("device_add_completed"))
        self.assertTrue(mac.client.state().registered)
        self.assertEqual(pc.client.state().device_list_version, 2)
        # 3. connect -> vysledek volajicimu, incoming_session cili.
        pc.client.connect(mac.peer.device_id, "shell", relay.now_ms)
        relay.pump()
        accepted, incoming = pc.last("connect_accepted"), mac.last("incoming_session_received")
        self.assertEqual(accepted.session_id, incoming.session_id)
        self.assertNotEqual(accepted.session_token, incoming.session_token)
        # 4. Obe relace jednim krokem z udalosti automatu.
        now = relay.now_ms
        caller, target = Side(pc.client.open_session(accepted, now)), Side(mac.client.open_session(incoming, now))
        self.assertEqual(caller.session.state().role, "caller")
        self.assertEqual(target.session.state().role, "target")
        self.assertEqual(caller.session.state().peer_device_id, mac.peer.device_id)
        self.assertEqual(target.session.state().leg_node, incoming.leg_node)
        self.assertEqual(caller.session.next_wake_ms(), now + 30001)
        # Prvni vystup je presne token nohy (prvni binarni zprava WebSocketu), nic dalsiho.
        pipe = LegPipe(accepted.session_token, incoming.session_token)
        first = caller.session.take_output()
        self.assertEqual(first, accepted.session_token)
        self.assertEqual(pipe.message(0, first), 0)
        with self.assertRaises(ap.InvalidArgumentError):
            caller.session.send(b"drive nez je protejsek overeny")
        pump(pipe, [caller, target], now)
        self.assertEqual(caller.names(), ["session_opened"])
        self.assertEqual(target.names(), ["session_opened"])
        self.assertEqual(caller.last("session_opened").peer_device_id, mac.peer.device_id)
        self.assertEqual(target.last("session_opened").peer_device_id, pc.peer.device_id)
        self.assertEqual(caller.session.state().state, "open")
        self.assertEqual(caller.session.next_wake_ms(), 0)
        # 5. Vymena dat: 1 MiB kazdym smerem.
        to_target, to_caller = pattern(MEBIBYTE, 7), pattern(MEBIBYTE, 91)
        for start in range(0, MEBIBYTE, 200_000):
            caller.session.send(to_target[start:start + 200_000])
            target.session.send(to_caller[start:start + 200_000])
            pump(pipe, [caller, target], now)
        self.assertEqual(target.received, to_target)
        self.assertEqual(caller.received, to_caller)
        self.assertEqual(caller.session.state().bytes_sent, MEBIBYTE)
        self.assertEqual(target.session.state().bytes_received, MEBIBYTE)
        # Relay (roura) vidi jen sifru.
        self.assertNotIn(to_target[:64], pipe.seen)
        self.assertNotIn(to_caller[:64], pipe.seen)
        # 6. Radne zavreni: protejsek ho rozezna od utnuti.
        caller.session.close()
        pump(pipe, [caller, target], now)
        self.assertEqual((caller.last("session_closed").reason, caller.last("session_closed").clean), ("local", True))
        self.assertEqual((target.last("session_closed").reason, target.last("session_closed").clean), ("peer", True))
        self.assertEqual(target.session.state().state, "closed")
        # Log relace: udalosti katalogu s casem volani; token v nem neni.
        messages = [entry.message for entry in target.log]
        self.assertTrue(messages[0].startswith('{"event":"e2e_handshake_started"'))
        self.assertTrue(any(message.startswith('{"event":"e2e_handshake_completed"') for message in messages))
        self.assertTrue(messages[-1].endswith('"reason":"peer","clean":true}'))
        self.assertEqual({entry.timestamp_us for entry in target.log}, {now * 1000})
        self.assertFalse(any(incoming.session_token.hex() in message.lower() for message in messages))
        # Relace na automatu ridiciho spojeni nezavisi: prezije jeho konec i uvolneni.
        third = Side(pc.client.open_session(accepted, now))
        pc.client.close()
        pc.client.free()
        self.assertEqual(third.session.take_output(), accepted.session_token)

    def test_newer_list_arrives_inside_the_envelope_and_goes_to_the_control_automaton(self):
        relay = self.relay
        relay.add_account(relay.bytes("signed_list_2"))
        relay.at(700)
        # PC drzi jeste verzi 1 (relay novy seznam zadrzel); MacBook z verze 2 ho vola.
        pipe, (caller, target) = self.direct(caller="mac", target="pc", target_list="signed_list_1")
        pump(pipe, [caller, target], relay.now_ms)
        self.assertEqual(target.names(), ["device_list_changed", "session_opened"])
        changed = target.last("device_list_changed")
        self.assertEqual((changed.version, changed.signed_device_list), (2, relay.bytes("signed_list_2")))
        self.assertEqual(target.session.state().device_list_version, 2)
        # Vrstva nad relaci seznam preda automatu ridiciho spojeni (ten drzel verzi 1).
        pc = relay.open("pc", "pc", relay.client_account("signed_list_1", "wrapped_for_pc"))
        del pc.events[:]
        relay.hold = True   # (relay by jinak poslal device_list_update sam)
        pc.client.accept_peer_device_list(changed.signed_device_list, relay.now_ms)
        relay.pump()
        self.assertEqual(pc.client.state().device_list_version, 2)

    # --- zaporne pripady ---
    def test_device_outside_the_list_is_refused(self):
        # Notebook drzi seznam uctu, ale neni v nem (verze 2 zna jen PC a MacBook).
        pipe, (caller, target) = self.direct(caller="notebook", target="mac")
        pump(pipe, [caller, target], self.relay.now_ms)
        failed = target.last("session_failed")
        self.assertEqual((failed.reason, failed.transport_reason), ("peer_unknown", "none"))
        self.assertIsNone(target.last("session_opened"))
        self.assertEqual(target.session.state().state, "closed")
        self.assertTrue(any('"reason":"peer_unknown"' in entry.message for entry in target.log))

    def test_session_with_itself_and_bad_configuration(self):
        now = self.relay.now_ms
        with self.assertRaises(ap.VerificationFailedError):
            core.DeviceSession(*self.config("caller", "pc", "pc"), now)
        with self.assertRaises(ap.InvalidArgumentError):
            core.DeviceSession(*self.config("observer", "pc", "mac"), now)
        config, keys = self.config("caller", "pc", "mac")
        config["account"]["signed_device_list"] = b"\x01\x02"
        with self.assertRaises(ap.InvalidArgumentError):
            core.DeviceSession(config, keys, now)
        with self.assertRaises(ap.InvalidArgumentError):
            core.DeviceSession(*self.config("caller", "pc", "mac", password="x"), now)

    def test_changed_byte(self):
        now = self.relay.now_ms
        pipe, sides = self.direct()
        pump(pipe, sides, now)
        sides[0].session.send(pattern(1000, 3))

        def flip(side, data):
            return data[:500] + bytes([data[500] ^ 0x80]) + data[501:] if side == 1 else data

        pump(pipe, sides, now, tamper=flip)
        closed = sides[1].last("session_closed")
        self.assertEqual((closed.reason, closed.clean), ("decrypt_failed", False))
        self.assertEqual(sides[1].received, b"")

    def test_changed_byte_during_the_handshake(self):
        now = self.relay.now_ms
        pipe, sides = self.direct()
        done = []

        def flip(side, data):
            if side == 0 and not done:
                done.append(True)
                return data[:-1] + bytes([data[-1] ^ 0x01])
            return data

        pump(pipe, sides, now, tamper=flip)
        self.assertEqual(sides[0].last("session_failed").reason, "decrypt_failed")
        self.assertIsNone(sides[0].last("session_opened"))

    def test_replayed_frame(self):
        now = self.relay.now_ms
        pipe, sides = self.direct()
        pump(pipe, sides, now)
        frames = []

        def record(side, data):
            if side == 1:
                frames.append(data)
            return data

        sides[0].session.send(b"jednou")
        pump(pipe, sides, now, tamper=record)
        self.assertEqual(sides[1].received, b"jednou")
        with self.assertRaises(ap.VerificationFailedError):
            sides[1].session.receive(frames[0], now)
        sides[1].collect()
        self.assertEqual(sides[1].last("session_closed").reason, "decrypt_failed")
        self.assertEqual(sides[1].received, b"jednou")
        sides[1].session.receive(frames[0], now)   # po konci relace se bajty zahazuji bez chyby

    def test_wrong_token(self):
        now = self.relay.now_ms
        config, keys = self.config("caller", "pc", "mac")
        config["session_token"] = bytes(32)
        caller = Side(core.DeviceSession(config, keys, now))
        target = Side(core.DeviceSession(*self.config("target", "mac", "pc"), now))
        pipe = LegPipe(self.relay.bytes("caller_token"), self.relay.bytes("target_token"))
        pump(pipe, [caller, target], now)
        failed = caller.last("session_failed")
        self.assertEqual((failed.reason, failed.transport_reason), ("closed", "token_invalid"))
        self.assertEqual(target.session.state().state, "handshake")   # cil ceka do sve meze

    def test_time_limit(self):
        now = self.relay.now_ms
        caller = Side(core.DeviceSession(*self.config("caller", "pc", "mac"), now))
        pipe = LegPipe(self.relay.bytes("caller_token"), self.relay.bytes("target_token"))
        pump(pipe, [caller, None], now)
        caller.session.tick(now + 30000)
        self.assertEqual(caller.session.state().state, "handshake")
        caller.session.tick(now + 30001)
        caller.collect()
        self.assertEqual(caller.last("session_failed").reason, "timeout")
        self.assertEqual(caller.session.next_wake_ms(), 0)
        self.assertEqual(caller.log[-1].timestamp_us, (now + 30001) * 1000)
        # Relay muze byt rychlejsi: druha noha neprisla (kod 4002).
        other = Side(core.DeviceSession(*self.config("caller", "pc", "mac"), now))
        other.session.transport_closed("pair_timeout")
        other.collect()
        failed = other.last("session_failed")
        self.assertEqual((failed.reason, failed.transport_reason), ("closed", "pair_timeout"))
        # Mez jde zkratit stejnou cestou jako ostatni casy.
        quick = core.DeviceSession(*self.config("caller", "pc", "mac", timing={"handshake_timeout_ms": 500}), now)
        self.assertEqual(quick.next_wake_ms(), now + 501)
        with self.assertRaises(ap.InvalidArgumentError):
            other.session.transport_closed("nonsense")

    def test_truncation_is_not_a_clean_close(self):
        now = self.relay.now_ms
        pipe, sides = self.direct()
        pump(pipe, sides, now)
        sides[0].session.send(b"abc")
        pump(pipe, sides, now)
        sides[1].session.transport_closed("peer")
        sides[1].collect()
        closed = sides[1].last("session_closed")
        self.assertEqual((closed.reason, closed.clean), ("peer", False))
        self.assertEqual(sides[1].received, b"abc")

    def test_output_in_pieces_for_the_leg(self):
        """Kdo vede nohu sam, bere vystup po kusech do 64 KiB (vetsi zpravu relay zavre kodem 1009)."""
        now = self.relay.now_ms
        caller = core.DeviceSession(*self.config("caller", "pc", "mac"), now)
        target = core.DeviceSession(*self.config("target", "mac", "pc"), now)
        limit = core.MAX_LEG_MESSAGE_SIZE
        self.assertEqual(limit, 65536)
        # Token je vzdy sam a cely - i kdyz za nim uz ceka zprava handshaku a i s malou mezi.
        self.assertEqual(caller.take_output(16), self.relay.bytes("caller_token"))
        self.assertEqual(target.take_output(limit), self.relay.bytes("target_token"))

        def move(source, sink) -> list:
            sizes = []
            while True:
                piece = source.take_output(limit)
                if not piece:
                    return sizes
                sizes.append(len(piece))
                sink.receive(piece, now)

        for _ in range(4):
            move(caller, target)
            move(target, caller)
        self.assertEqual((caller.state().state, target.state().state), ("open", "open"))
        payload = pattern(300000, 7)
        caller.send(payload)
        sizes = move(caller, target)
        self.assertGreaterEqual(len(sizes), 5)
        self.assertTrue(all(0 < size <= limit for size in sizes), sizes)
        self.assertEqual(target.take_received(), payload)
        # Deleni je jen deleni proudu: cast muze byt libovolne mala, obsah se nemeni.
        target.send(payload[:1000])
        pieces = []
        while True:
            piece = target.take_output(7)
            if not piece:
                break
            pieces.append(piece)
            caller.receive(piece, now)
        self.assertTrue(all(len(piece) <= 7 for piece in pieces))
        self.assertEqual(caller.take_received(), payload[:1000])

    def test_close_and_transport_end_with_the_time_of_the_call(self):
        now = self.relay.now_ms
        pipe, sides = self.direct()
        pump(pipe, sides, now)
        for side in sides:
            side.session.take_log()
        sides[0].session.close(now + 7000)
        self.assertEqual({entry.timestamp_us for entry in sides[0].session.take_log()}, {(now + 7000) * 1000})
        sides[1].session.transport_closed("network", now + 9000)
        log = sides[1].session.take_log()
        self.assertTrue(log)
        self.assertEqual({entry.timestamp_us for entry in log}, {(now + 9000) * 1000})

    def test_open_session_needs_the_right_event_and_a_registered_device(self):
        relay = self.relay
        pc = relay.open("pc", "pc")
        event = {"event": "connect_accepted", "target_device_id": relay.peers["mac"].device_id,
                 "session_id": relay.bytes("session_id"), "session_token": relay.bytes("caller_token"), "leg_node": "1"}
        with self.assertRaises(ap.InvalidArgumentError):
            pc.client.open_session(event, relay.now_ms)          # neregistrovane zarizeni
        with self.assertRaises(ap.InvalidArgumentError):
            pc.client.open_session(pc.last("hello_completed"), relay.now_ms)
        with self.assertRaises(ap.InvalidArgumentError):
            pc.client.accept_peer_device_list(relay.bytes("signed_list_2"), relay.now_ms)


if __name__ == "__main__":
    unittest.main()
