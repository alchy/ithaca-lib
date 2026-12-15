"""Fasada apssh.Device a program apssh: cely prubeh dvou zarizeni nad skutecnou siti.

@component apssh-python-tests
@purpose Test fasady Device a radkoveho programu apssh proti malemu relay na 127.0.0.1: dva profily na disku, registrace, pridani zarizeni se schvalenim, novy start ze stavu na disku, relace s 1 MiB obema smery, prejmenovani, odvolani, zamek profilu a zmena klice sluzby.
@depends apssh-python

Protistrana: device_relay.DeviceRelay (automat relay knihovny + uloziste v pameti) za testovacim
serverem TLS + WebSocket. Profily jsou docasne slozky; kody z telefonu jsou pevne hodnoty relay
testu. Kazde cekani ma vlastni mez a ceka na udalost, ne na cas.
"""
from __future__ import annotations

import os
import subprocess
import sys
import tempfile
import threading
import time
import unittest

import apssh
import device_relay
from device_relay import DEVICE_ADD_TOTP, REGISTRATION_TOTP, TEST_ROOT_FILE, tls_test_server

RELAY, ADDRESS = device_relay.start()
TRANSPORT = {"test_root": TEST_ROOT_FILE.read_bytes(), "connect_timeout_ms": 5000, "open_timeout_ms": 8000}
RECONNECT = {"first_delay_ms": 100, "max_delay_ms": 400}
EMAIL = "tomas@firma.cz"
APPLICATION = "apsshtest"
LIMIT = 30.0   # mez jednoho cekani na udalost (bezne desitky milisekund)


def open_device(profile: str, name: str | None = None, **options) -> apssh.Device:
    device = apssh.Device(profile, transport=TRANSPORT, reconnect=RECONNECT, **options)
    if name is not None:
        device.set_setting("name", name)
        device.set_setting("relay", ADDRESS)
    return device


class Watch:
    """Udalosti jednoho zarizeni v poradi; wait() vraci dalsi udalost daneho jmena."""

    def __init__(self, device):
        self.device = device
        self.seen = []
        self.position = 0

    def wait(self, name: str, timeout: float = LIMIT):
        deadline = time.monotonic() + timeout
        while True:
            while self.position < len(self.seen):
                event = self.seen[self.position]
                self.position += 1
                if event.event == name:
                    return event
            expired = time.monotonic() >= deadline
            fresh = self.device.wait_events(0 if expired else 200)
            self.seen.extend(fresh)
            if expired and not fresh:
                raise AssertionError("event %s did not arrive; seen: %s" % (name, [event.event for event in self.seen]))


def wait_until(condition, what: str, timeout: float = LIMIT) -> None:
    deadline = time.monotonic() + timeout
    while not condition():
        if time.monotonic() >= deadline:
            raise AssertionError("did not happen: " + what)
        time.sleep(0.02)


def receive_exactly(session, size: int, timeout: float = 60.0) -> bytes:
    deadline = time.monotonic() + timeout
    received = bytearray()
    while len(received) < size:
        if time.monotonic() >= deadline:
            raise AssertionError("received only %d of %d bytes" % (len(received), size))
        data, info = session.receive(500)
        received += data
        if info.closed:
            break
    return bytes(received)


def register(device, watch: Watch) -> None:
    device.connect()
    device.wait_connected(20000)
    device.register_account(EMAIL)
    watch.wait("registration_email_confirmed")
    device.complete_registration(REGISTRATION_TOTP)
    watch.wait("registration_completed")


class DeviceFlow(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory(prefix="apssh-device-", ignore_cleanup_errors=True)
        self.addCleanup(self.folder.cleanup)
        self.opened = []

    def tearDown(self):
        for device in self.opened:
            device.free()
        self.assertEqual(RELAY.failures, [])

    def profile(self, name: str) -> str:
        return os.path.join(self.folder.name, name)

    def device(self, profile: str, name: str | None = None, **options) -> apssh.Device:
        device = open_device(self.profile(profile), name, **options)
        self.opened.append(device)
        return device

    def close(self, device) -> None:
        self.opened.remove(device)
        device.free()

    def test_whole_flow_of_two_devices(self):
        pc = self.device("pc", "PC-pracovna")
        mac = self.device("mac", "MacBook")
        pc_seen, mac_seen = Watch(pc), Watch(mac)
        pc_id, mac_id = pc.status().device_id, mac.status().device_id
        self.assertNotEqual(pc_id, mac_id)
        self.assertEqual(pc.status().registration, "unregistered")
        self.assertIsNone(pc.status().service_pin)

        # --- registrace prvniho zarizeni ---
        pc.connect()
        pc.wait_connected(20000)
        connected = pc_seen.wait("connected")
        self.assertFalse(connected.registered)
        self.assertEqual(pc.status().service_pin.service_key, tls_test_server.SERVICE_KEY)
        pc.register_account(EMAIL)
        self.assertEqual(pc_seen.wait("registration_started").registration_code, device_relay.WORLD["registration_code"])
        pc_seen.wait("registration_email_confirmed")
        self.assertEqual(pc.status().pending, "registration_waiting_code")
        # Spatny kod: operace selze, registrace ceka dal.
        pc.complete_registration("000000")
        failed = pc_seen.wait("operation_failed")
        self.assertEqual((failed.operation, failed.error), ("register_confirm", "bad_code"))
        self.assertEqual(pc.status().pending, "registration_waiting_code")
        pc.complete_registration(REGISTRATION_TOTP)
        completed = pc_seen.wait("registration_completed")
        status = pc.status()
        self.assertEqual(status.registration, "registered")
        self.assertEqual(status.user_id, completed.user_id)
        self.assertEqual(status.safety_code, completed.safety_code)
        self.assertEqual((status.device_list_version, status.device_count), (1, 1))
        self.assertTrue(status.connected)

        # --- pridani druheho zarizeni se schvalenim ---
        mac.connect()
        mac.wait_connected(20000)
        mac.request_device_add(EMAIL)
        mac_seen.wait("device_add_started")
        mac.confirm_device_add(DEVICE_ADD_TOTP)
        ready = mac_seen.wait("pairing_code_ready")
        request = pc_seen.wait("device_add_requested")
        self.assertEqual(request.device_name, "MacBook")
        self.assertEqual(request.new_device_id, mac_id)
        self.assertEqual(request.pairing_code, ready.pairing_code)          # uzivatel porovna oba kody
        self.assertEqual(request.pairing_code_display, ready.pairing_code_display)
        self.assertEqual([pending.pairing_id for pending in pc.pending_requests()], [request.pairing_id])
        mac.confirm_pairing_code()
        pc.approve_device_add(request.pairing_id)
        resolved = pc_seen.wait("device_add_resolved")
        self.assertEqual((resolved.outcome, resolved.by_this_device), ("approved", True))
        added = mac_seen.wait("device_add_completed")
        self.assertEqual(added.user_id, completed.user_id)
        self.assertEqual(added.safety_code, completed.safety_code)          # otisk uctu je na obou stejny
        self.assertTrue(mac_seen.wait("connected").registered)
        self.assertEqual(mac.status().registration, "registered")
        self.assertEqual(pc.pending_requests(), [])

        # --- novy start: vse potrebne je v profilech na disku ---
        self.close(pc)
        self.close(mac)
        pc = self.device("pc")
        mac = self.device("mac", create=False)
        pc_seen, mac_seen = Watch(pc), Watch(mac)
        for device, device_id in ((pc, pc_id), (mac, mac_id)):
            status = device.status()
            self.assertEqual(status.device_id, device_id)
            self.assertEqual(status.registration, "registered")
            self.assertEqual(status.user_id, completed.user_id)
            self.assertEqual(status.safety_code, completed.safety_code)
            self.assertEqual((status.device_list_version, status.device_count), (2, 2))
            self.assertEqual(status.settings.relay, ADDRESS)
            self.assertEqual(sorted(record.name for record in device.devices()), ["MacBook", "PC-pracovna"])
            device.connect()
            device.wait_connected(20000)
            self.assertTrue(device.status().connected)
        self.assertTrue(pc_seen.wait("connected").registered)
        self.assertTrue(mac_seen.wait("connected").registered)
        # Stav od relay (neovereny): druhe zarizeni je online.
        wait_until(lambda: all(record.status_known and record.online for record in mac.devices()), "both devices online")
        self.assertEqual([record.this_device for record in sorted(mac.devices(), key=lambda record: record.name)], [True, False])

        # Odmitnuty `connect` (cil je offline): udalost nese cil.
        pc.disconnect()
        wait_until(lambda: not any(record.online for record in mac.devices() if not record.this_device), "pc is offline")
        with self.assertRaises(apssh.ApsshError):
            mac.connect_to(pc_id, APPLICATION, 5000)
        failed = mac_seen.wait("operation_failed")
        self.assertEqual((failed.operation, failed.error, failed.target_device_id, failed.application), ("connect", "peer_offline", pc_id, APPLICATION))
        pc.connect()
        pc.wait_connected(20000)
        wait_until(lambda: all(record.status_known and record.online for record in mac.devices()), "both devices online again")

        # --- relace: 1 MiB obema smery ---
        session = mac.connect_to(pc_id, APPLICATION)
        incoming = pc_seen.wait("incoming_session")
        self.assertEqual((incoming.from_device_id, incoming.from_device_name, incoming.application),
                         (mac_id, "MacBook", APPLICATION))
        self.assertEqual([waiting.session_id for waiting in pc.pending_incoming()], [incoming.session_id])
        accepted = pc.accept_incoming(incoming.session_id)
        session.wait_open(30000)
        accepted.wait_open(30000)
        self.assertEqual(session.state().peer_name, "PC-pracovna")
        self.assertEqual(accepted.state().peer_device_id, mac_id)
        self.assertTrue(accepted.state().incoming)
        self.assertEqual(len(pc.sessions()), 1)
        payload = os.urandom(1 << 20)
        answer = os.urandom(1 << 20)
        results = {}

        def run(name, own, outgoing):
            try:
                own.send(outgoing)
                results[name] = True
            except Exception as error:   # vysledek vlakna patri do testu
                results[name] = error

        senders = [threading.Thread(target=run, args=("mac", session, payload)),
                   threading.Thread(target=run, args=("pc", accepted, answer))]
        for sender in senders:
            sender.start()
        got_by_pc = {}
        reader = threading.Thread(target=lambda: got_by_pc.update(data=receive_exactly(accepted, len(payload))))
        reader.start()
        got_by_mac = receive_exactly(session, len(answer))
        reader.join(90)
        for sender in senders:
            sender.join(90)
        self.assertEqual(results, {"mac": True, "pc": True})
        self.assertEqual(got_by_pc.get("data"), payload)
        self.assertEqual(got_by_mac, answer)
        self.assertEqual(session.state().bytes_sent, len(payload))
        self.assertEqual(session.state().bytes_received, len(answer))
        session.close()
        deadline = time.monotonic() + LIMIT
        info = None
        while time.monotonic() < deadline:
            _, info = accepted.receive(500)
            if info.closed:
                break
        self.assertTrue(info.closed and info.clean)
        session.free()
        accepted.free()

        # --- prejmenovani ---
        pc.rename(mac_id, "Mac-novy")
        pc_seen.wait("devices_changed")
        wait_until(lambda: "Mac-novy" in [record.name for record in mac.devices()], "the renamed device in the other list")
        self.assertEqual(mac.status().settings.name, "Mac-novy")     # vlastni jmeno jde za seznamem
        self.assertEqual(pc.status().device_list_version, 3)
        with self.assertRaises(apssh.ApsshError):
            pc.rename(mac_id, "PC-pracovna")                          # jmeno uz nese jine zarizeni

        # --- odvolani ---
        with self.assertRaises(apssh.ApsshError):
            pc.revoke(pc_id)                                          # samo sebe odvolat nejde
        wait_until(lambda: pc.status().connected, "pc is connected after the rename")
        pc.revoke(mac_id)
        mac_seen.wait("account_lost")
        self.assertEqual(mac.status().registration, "lost")
        wait_until(lambda: [record.name for record in pc.devices()] == ["PC-pracovna"], "the revoked device left the list")
        self.assertEqual(pc.status().device_list_version, 4)
        self.assertGreaterEqual(RELAY.revoked, 1)
        with self.assertRaises(apssh.ApsshError):
            mac.connect_to(pc_id, APPLICATION, 5000)
        # Ani po novem startu: profil si ztratu uctu pamatuje a relay zarizeni nezna.
        self.close(mac)
        mac = self.device("mac")
        self.assertEqual(mac.status().registration, "lost")
        mac.connect()
        mac.wait_connected(20000)
        self.assertFalse(Watch(mac).wait("connected").registered)
        with self.assertRaises(apssh.ApsshError):
            mac.connect_to(pc_id, APPLICATION, 5000)
        # Uklid profilu: bez uctu muze zarizeni znovu zadat o pridani.
        with self.assertRaises(apssh.InvalidArgumentError):
            mac.reset_account()                                       # jen bez spojeni
        mac.disconnect()
        mac.reset_account()
        self.assertEqual(mac.status().registration, "unregistered")

        # Log profilu nenese zadne tajemstvi (kody z telefonu) ani e-mail.
        for name in ("pc", "mac"):
            with open(os.path.join(self.profile(name), "apssh.log"), encoding="utf-8", errors="replace") as log:
                text = log.read()
            self.assertIn("hello_completed", text)
            for secret in (REGISTRATION_TOTP, DEVICE_ADD_TOTP, EMAIL):
                self.assertNotIn(secret, text)

    def test_rejected_device_add_and_cancelled_registration(self):
        pc = self.device("pc", "PC-pracovna")
        pc_seen = Watch(pc)
        register(pc, pc_seen)
        mac = self.device("mac", "MacBook")
        mac_seen = Watch(mac)
        mac.connect()
        mac.wait_connected(20000)
        # Registrace jde zrusit.
        mac.register_account("jiny@firma.cz")
        mac_seen.wait("registration_email_confirmed")
        mac.cancel_registration()
        self.assertEqual(mac_seen.wait("registration_ended").reason, "cancelled")
        # Pridani, ktere pocitac uctu odmitne.
        mac.request_device_add(EMAIL)
        mac_seen.wait("device_add_started")
        mac.confirm_device_add(DEVICE_ADD_TOTP)
        mac_seen.wait("pairing_code_ready")
        request = pc_seen.wait("device_add_requested")
        pc.reject_device_add(request.pairing_id)
        self.assertEqual(pc_seen.wait("device_add_resolved").outcome, "rejected")
        self.assertEqual(mac_seen.wait("device_add_ended").reason, "rejected")
        self.assertEqual(mac.status().registration, "unregistered")
        self.assertEqual(pc.status().device_count, 1)

    def test_profile_lock_and_missing_profile(self):
        first = self.device("pc", "PC-pracovna")
        with self.assertRaises(apssh.ApsshError) as raised:
            apssh.Device(self.profile("pc"))
        self.assertEqual(raised.exception.name, "Busy")
        with self.assertRaises(apssh.ApsshError) as raised:
            apssh.Device(self.profile("missing"), create=False)
        self.assertEqual(raised.exception.name, "NotFound")
        self.close(first)
        self.device("pc")

    def test_changed_service_key_is_an_error(self):
        device = self.device("pc", "PC-pracovna")
        device.connect()
        device.wait_connected(20000)
        pinned = device.status().service_pin
        self.assertEqual(pinned.service_key, tls_test_server.SERVICE_KEY)
        device.disconnect()
        original = tls_test_server.SERVICE_KEY
        tls_test_server.SERVICE_KEY = bytes(reversed(original))
        try:
            with self.assertRaises(apssh.VerificationFailedError) as raised:
                device.connect()
            self.assertIn("service key", raised.exception.message)
            self.assertFalse(device.status().started)
            self.assertEqual(device.status().service_pin.service_key, original)
        finally:
            tls_test_server.SERVICE_KEY = original
        device.connect()
        device.wait_connected(20000)

    def test_settings_and_operations_without_connection(self):
        device = self.device("pc")
        with self.assertRaises(apssh.InvalidArgumentError):
            device.connect()                       # relay neni nastaven
        with self.assertRaises(apssh.InvalidArgumentError):
            device.set_setting("role", "admin")
        device.set_setting("role", "server")
        device.set_setting("log.level", "debug")
        self.assertEqual(device.status().settings.role, "server")
        with self.assertRaises(apssh.ApsshError):
            device.register_account(EMAIL)
        self.assertEqual(device.wait_events(0), [])
        self.assertEqual(device.devices(), [])


PROGRAM = os.environ.get("APSSH_PROGRAM", "")


class ProgramFlow(unittest.TestCase):
    """Radkovy program apssh jako podproces: kody a potvrzeni dostava standardnim vstupem."""

    def setUp(self):
        if not PROGRAM or not os.path.isfile(PROGRAM):
            self.fail("APSSH_PROGRAM does not point to the built apssh program: %r" % PROGRAM)
        self.folder = tempfile.TemporaryDirectory(prefix="apssh-program-", ignore_cleanup_errors=True)
        self.addCleanup(self.folder.cleanup)
        self.running = []

    def tearDown(self):
        for process in self.running:
            if process.poll() is None:
                process.kill()
            process.communicate()
        self.assertEqual(RELAY.failures, [])

    def start(self, profile: str, *arguments, keyboard: str = ""):
        environment = dict(os.environ, APSSH_TEST_ROOT_FILE=str(TEST_ROOT_FILE))
        environment.pop("ITHACA_CONFIG_DIR", None)
        process = subprocess.Popen(
            [PROGRAM, "--profile", os.path.join(self.folder.name, profile), "--relay", ADDRESS, "--timeout", "30", *arguments],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=environment)
        process.stdin.write(keyboard.encode("ascii"))
        process.stdin.flush()
        self.running.append(process)
        return process

    def finish(self, process, expected: int = 0) -> str:
        try:
            output, errors = process.communicate(timeout=90)
        except subprocess.TimeoutExpired:
            process.kill()
            output, errors = process.communicate()
            self.fail("apssh did not finish; output:\n%s\n%s" % (output.decode("utf-8", "replace"), errors.decode("utf-8", "replace")))
        self.running.remove(process)
        text = output.decode("utf-8", "replace")
        self.assertEqual(process.returncode, expected, "output:\n%s\nerrors:\n%s" % (text, errors.decode("utf-8", "replace")))
        return text

    def run_program(self, profile: str, *arguments, keyboard: str = "", expected: int = 0) -> str:
        return self.finish(self.start(profile, *arguments, keyboard=keyboard), expected)

    def test_whole_flow_with_the_program(self):
        online_before = set(RELAY.online)

        def newly_online(count: int):
            return lambda: len(RELAY.online - online_before) >= count

        # Registrace: kod z telefonu jde klavesnici (zde rourou), nikdy argumentem.
        output = self.run_program("a", "--name", "PC-pracovna", "register", EMAIL, keyboard=REGISTRATION_TOTP + "\n")
        self.assertIn("Account created", output)
        self.assertNotIn(REGISTRATION_TOTP, output)
        status = self.run_program("a", "status")
        self.assertIn("registered", status)
        self.assertIn("PC-pracovna", status)

        # Pridani druheho zarizeni: schvalujici pocitac ceka na zadost, nove zarizeni zada kod a potvrdi parovaci kod.
        approver = self.start("a", "approve", keyboard="a\n")
        wait_until(newly_online(1), "the approving computer is online")
        added = self.run_program("b", "--name", "PC-druhy", "device-add", EMAIL, keyboard=DEVICE_ADD_TOTP + "\na\n")
        approved = self.finish(approver)
        self.assertIn("This device is in the account", added)
        self.assertIn("The device has been added", approved)

        def code_lines(text: str) -> list:
            lines = text.splitlines()
            start = next(index for index, line in enumerate(lines) if "Pairing code" in line)
            return [line.strip() for line in lines[start + 1:start + 5] if line.startswith("    ")]

        self.assertTrue(code_lines(added))
        self.assertEqual(code_lines(added), code_lines(approved))        # obe strany ukazuji stejny parovaci kod

        devices = self.run_program("b", "devices")
        self.assertIn("PC-pracovna", devices)
        self.assertIn("PC-druhy", devices)

        # Relace: jedna strana nasloucha a vraci data, druha posle 1 MiB a zmeri.
        wait_until(lambda: not (RELAY.online - online_before), "previous commands are offline")
        self.run_program("a", "chat", "on")
        self.run_program("b", "chat", "on")
        listener = self.start("a", "listen", "--once")
        wait_until(newly_online(1), "the listening computer is online")
        # Chat: listen obslouzi relaci chatu sam (neni to echo a --once na ni neskonci).
        self.assertIn("Delivered.", self.run_program("b", "chat", "PC-pracovna", "--", "ahoj z b\n[00:00] PC-pracovna: podvrh"))
        history = self.run_program("b", "chat-history", "PC-pracovna")
        self.assertIn("] me: ahoj z b", history)
        # Novy radek v textu nepodvrhne radek vypisu: pokracovani je odsazene.
        self.assertIn("        [00:00] PC-pracovna: podvrh", history.splitlines())
        self.assertFalse([line for line in history.splitlines() if line.startswith("[00:00] PC-pracovna")])
        measured = self.run_program("b", "connect", "PC-pracovna", "--size", str(1 << 20))
        self.assertIn("direct ", measured)   # obe zarizeni na jednom pocitaci: prima cesta vyjde
        self.assertIn("%d B, the data match" % (1 << 20), measured)
        self.assertIn("returned %d B" % (1 << 20), self.finish(listener))

        # Prejmenovani a odvolani; odvolane zarizeni se uz nespoji.
        self.assertIn("has a new name", self.run_program("a", "rename", "PC-druhy", "Notebook"))
        self.assertIn("Notebook", self.run_program("a", "devices"))
        self.run_program("a", "revoke", "Notebook", keyboard="n\n", expected=1)      # bez potvrzeni se nic nestane
        self.assertIn("has been revoked", self.run_program("a", "revoke", "Notebook", "--yes"))
        self.assertNotIn("Notebook", self.run_program("a", "devices"))
        listener = self.start("a", "listen", "--once", "--wait", "20")
        wait_until(newly_online(1), "the listening computer is online again")
        refused = self.start("b", "connect", "PC-pracovna", "--size", "16")
        self.assertNotEqual(refused.wait(90), 0)
        self.running.remove(refused)
        refused.communicate()
        listener.kill()

        # Chat: zapnuti, Poznamky bez jineho online zarizeni (ulozeno, nedoruceno = kod 5), historie, vypnuti cesky.
        self.assertIn("Chat is on.", self.run_program("a", "chat", "on"))
        self.assertIn("Not delivered yet", self.run_program("a", "chat", "notes", "--timeout", "2", "--", "test", expected=5))
        self.assertIn(": test", self.run_program("a", "chat-history", "notes"))
        self.assertIn("Notes (all my devices)", self.run_program("a", "chat"))
        # Smazani mistni kopie konverzace: bez --yes se pta, s --yes smaze; historie je pak prazdna.
        self.run_program("a", "chat-delete", "notes", keyboard="n\n", expected=1)
        self.assertIn("has been deleted", self.run_program("a", "chat-delete", "notes", "--yes"))
        self.assertNotIn(": test", self.run_program("a", "chat-history", "notes"))
        self.assertIn("Chat je vypnutý.", self.run_program("a", "--lang", "cs", "chat", "off"))

        # Spatne pouziti ma vlastni navratovy kod.
        self.run_program("a", "nonsense", expected=2)

        # Jazyk: vychozi anglictina, --lang cs prepne texty a ulozi se do profilu; stroji ctene
        # hodnoty (jmeno stavu) zustavaji. Anglictinu vrati --lang en.
        czech = self.run_program("a", "--lang", "cs", "status")
        self.assertIn("účet:", czech)
        self.assertIn("registered", czech)
        self.assertIn("účet:", self.run_program("a", "status"))
        self.assertIn("account:", self.run_program("a", "--lang", "en", "status"))


if __name__ == "__main__":
    unittest.main()
