"""Fasada ap.Device: cely prubeh dvou zarizeni nad skutecnou siti.

@component ap-python-tests
@purpose Test fasady Device proti malemu relay na 127.0.0.1: dva profily na disku, registrace, pridani zarizeni se schvalenim, novy start ze stavu na disku, relace s 1 MiB obema smery, prejmenovani, odvolani, zamek profilu a zmena klice sluzby.
@depends ap-python

Protistrana: device_relay.DeviceRelay (automat relay knihovny + uloziste v pameti) za testovacim
serverem TLS + WebSocket. Profily jsou docasne slozky; kody z telefonu jsou pevne hodnoty relay
testu. Kazde cekani ma vlastni mez a ceka na udalost, ne na cas.
"""
from __future__ import annotations

import os
import sys
import tempfile
import threading
import time
import unittest

from ithaca import ap
import ithaca.ap.core as ap_core
import device_relay
from device_relay import DEVICE_ADD_TOTP, REGISTRATION_TOTP, TEST_ROOT_FILE, tls_test_server

RELAY, ADDRESS = device_relay.start()
TRANSPORT = {"test_root": TEST_ROOT_FILE.read_bytes(), "connect_timeout_ms": 5000, "open_timeout_ms": 8000}
RECONNECT = {"first_delay_ms": 100, "max_delay_ms": 400}
EMAIL = "tomas@firma.cz"
APPLICATION = "aptest"
LIMIT = 30.0   # mez jednoho cekani na udalost (bezne desitky milisekund)
VERSION4 = [1, 2, 3, 4]   # pridani zarizeni jde jen ve verzi 4 (vychozi ap.Device nabizi jen verzi 1)


def open_device(profile: str, name: str | None = None, **options) -> ap.Device:
    device = ap.Device(profile, transport=TRANSPORT, reconnect=RECONNECT, **options)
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


def open_and_approve(pc, pc_seen: Watch, mac, mac_seen: Watch, pairing_id: bytes) -> None:
    """Verze 4: pocitac uctu zadost otevre, oba ukazou stejny kratky kod, uzivatel ho potvrdi na obou a
    pocitac schvali (knihovna posle ucet novemu zarizeni, pocka na jeho podpis ap-ka/2 a pak schvali)."""
    pc.claim_device_add(pairing_id)
    sas_approver, sas_new = pc_seen.wait("pairing_sas_ready"), mac_seen.wait("pairing_sas_ready")
    assert sas_approver.pairing_sas == sas_new.pairing_sas, "short pairing codes differ"
    pc.confirm_pairing_sas(pairing_id)
    mac.confirm_pairing_code()
    pc.approve_device_add(pairing_id)


def register(device, watch: Watch) -> None:
    device.connect()
    device.wait_connected(20000)
    device.register_account(EMAIL)
    watch.wait("registration_email_confirmed")
    device.complete_registration(REGISTRATION_TOTP)
    watch.wait("registration_completed")


class DeviceFlow(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory(prefix="ap-device-", ignore_cleanup_errors=True)
        self.addCleanup(self.folder.cleanup)
        self.opened = []

    def tearDown(self):
        for device in self.opened:
            device.free()
        self.assertEqual(RELAY.failures, [])

    def profile(self, name: str) -> str:
        return os.path.join(self.folder.name, name)

    def device(self, profile: str, name: str | None = None, **options) -> ap.Device:
        device = open_device(self.profile(profile), name, **options)
        self.opened.append(device)
        return device

    def close(self, device) -> None:
        self.opened.remove(device)
        device.free()

    def test_whole_flow_of_two_devices(self):
        pc = self.device("pc", "PC-pracovna", protocol_versions=VERSION4)
        mac = self.device("mac", "MacBook", protocol_versions=VERSION4)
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
        # Klic uctu: 65 B nekomprimovany, jeho otisk je safety_code.
        user_key = pc.self_user_key()
        self.assertEqual((len(user_key), user_key[0]), (65, 4))
        self.assertEqual(ap_core.fingerprint("user", user_key), status.safety_code)
        # Drzeny podepsany seznam (od 10400): neprazdne bajty, po pridani zarizeni nova verze.
        first_list = pc.signed_device_list()
        self.assertGreater(len(first_list), 0)

        # --- pridani druheho zarizeni se schvalenim ---
        mac.connect()
        mac.wait_connected(20000)
        self.assertIsNone(mac.status().pairing_id)            # zadna vlastni zadost
        mac.request_device_add(EMAIL)
        mac_seen.wait("device_add_started")
        own_pairing_id = mac.status().pairing_id              # od 10400: B zna id sve zadosti
        self.assertEqual(len(own_pairing_id), 16)
        mac.confirm_device_add(DEVICE_ADD_TOTP)
        ready = mac_seen.wait("pairing_code_ready")
        request = pc_seen.wait("device_add_requested")
        self.assertEqual(request.pairing_id, own_pairing_id)  # A i B mluvi o tez zadosti
        self.assertEqual(mac.status().pairing_id, own_pairing_id)
        self.assertEqual(request.device_name, "MacBook")
        self.assertEqual(request.new_device_id, mac_id)
        self.assertEqual(request.pairing_code, ready.pairing_code)          # uzivatel porovna oba kody
        self.assertEqual(request.pairing_code_display, ready.pairing_code_display)
        self.assertEqual([pending.pairing_id for pending in pc.pending_requests()], [request.pairing_id])
        open_and_approve(pc, pc_seen, mac, mac_seen, request.pairing_id)
        resolved = pc_seen.wait("device_add_resolved")
        self.assertEqual((resolved.outcome, resolved.by_this_device), ("approved", True))
        added = mac_seen.wait("device_add_completed")
        self.assertEqual(added.pairing_id, own_pairing_id)     # od 10400: udalost nese id zadosti
        self.assertEqual(added.user_id, completed.user_id)
        self.assertEqual(added.safety_code, completed.safety_code)          # otisk uctu je na obou stejny
        self.assertEqual(mac.self_user_key(), pc.self_user_key())            # klic uctu je na obou stejny
        self.assertTrue(mac_seen.wait("connected").registered)
        self.assertEqual(mac.status().registration, "registered")
        self.assertIsNone(mac.status().pairing_id)            # pridani skoncilo
        self.assertEqual(pc.pending_requests(), [])
        wait_until(lambda: mac.signed_device_list() == pc.signed_device_list(), "both hold the same list")
        self.assertNotEqual(pc.signed_device_list(), first_list)

        # --- novy start: vse potrebne je v profilech na disku ---
        self.close(pc)
        self.close(mac)
        pc = self.device("pc")
        mac = self.device("mac", create=False)
        self.assertFalse(pc.profile_created())
        self.assertFalse(mac.profile_created())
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
            for record in device.devices():
                self.assertIsInstance(record.signing_key, bytes)
                self.assertEqual(len(record.signing_key), 65)
                self.assertEqual(record.signing_key[0], 0x04)
                self.assertIsInstance(record.key_agreement_key, bytes)
                self.assertEqual(len(record.key_agreement_key), 65)
                self.assertEqual(record.key_agreement_key[0], 0x04)
                self.assertIsInstance(record.key_agreement_signature, bytes)
                self.assertEqual(len(record.key_agreement_signature), 64)
            device.connect()
            device.wait_connected(20000)
            self.assertTrue(device.status().connected)
        self.assertTrue(pc_seen.wait("connected").registered)
        self.assertTrue(mac_seen.wait("connected").registered)
        # Stav od relay (neovereny): druhe zarizeni je online.
        wait_until(lambda: all(record.status_known and record.online for record in mac.devices()), "both devices online")
        self.assertEqual([record.this_device for record in sorted(mac.devices(), key=lambda record: record.name)], [True, False])

        # Zapeceteni boxu schranky klici z overeneho seznamu uctu a otevreni klici profilu cile.
        box = pc.seal_to_device(mac_id, b"zprava", b"aad")
        self.assertEqual(len(box), len(b"zprava") + 82)
        self.assertEqual(mac.open_from_device(box, b"aad"), b"zprava")
        with self.assertRaises(ap.VerificationFailedError):
            mac.open_from_device(box, b"jina aad")
        with self.assertRaises(ap.VerificationFailedError):
            pc.open_from_device(box, b"aad")                     # box je pro mac
        with self.assertRaises(ap.NotFoundError):
            pc.seal_to_device(bytes(32), b"zprava", b"aad")      # cil mimo seznam i kontakty
        with self.assertRaises(ap.InvalidArgumentError):
            mac.open_from_device(b"kratke", b"aad")

        # Odmitnuty `connect` (cil je offline): udalost nese cil.
        pc.disconnect()
        wait_until(lambda: not any(record.online for record in mac.devices() if not record.this_device), "pc is offline")
        with self.assertRaises(ap.ApError):
            mac.connect_to(pc_id, APPLICATION, 5000)
        failed = mac_seen.wait("operation_failed")
        self.assertEqual((failed.operation, failed.error, failed.target_device_id, failed.application), ("connect", "peer_offline", pc_id, APPLICATION))
        with self.assertRaises(ap.PeerOfflineError) as offline:
            mac.connect_to(pc_id, APPLICATION, 5000)
        self.assertEqual(offline.exception.retry_after, 0)               # retry_after jen u limitu a vypadku
        mac_seen.wait("operation_failed")
        pc.connect()
        pc.wait_connected(20000)
        wait_until(lambda: all(record.status_known and record.online for record in mac.devices()), "both devices online again")

        # Odmitnuty `connect` limitem nebo vypadkem relay: chyba nese duvod a retry_after (od 10900).
        # Jadro relay u open_session throttled nepripousti; prekroceny limit hlasi jako unavailable.
        for status, retry_after in (("unavailable", 42), ("unavailable", 7)):
            RELAY.open_session_refusal = (status, retry_after)
            try:
                with self.assertRaises(ap.ApError) as refused:
                    mac.connect_to(pc_id, APPLICATION, 5000)
            finally:
                RELAY.open_session_refusal = None
            self.assertEqual((refused.exception.name, refused.exception.failure, refused.exception.retry_after),
                             ("Busy", status, retry_after))
            failed = mac_seen.wait("operation_failed")
            self.assertEqual((failed.operation, failed.error, failed.retry_after), ("connect", status, retry_after))
        RELAY.open_session_refusal = ("unavailable", 42)
        try:
            with self.assertRaises(ap.ApError) as older:
                mac.connect_to(pc_id, APPLICATION, 5000, with_retry_after=False)   # ap_device_connect_to_failure
        finally:
            RELAY.open_session_refusal = None
        self.assertEqual((older.exception.failure, older.exception.retry_after), ("unavailable", 0))
        mac_seen.wait("operation_failed")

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

        # --- probuzeni relace (wake): zapamatuje se pred receive a prerusi cekani jineho vlakna ---
        _, idle = accepted.receive(0)
        self.assertFalse(idle.woken)
        accepted.wake()
        accepted.wake()
        data, info = accepted.receive(-1)   # bez meze: nesmi uviznout
        self.assertTrue(info.woken)
        self.assertEqual(data, b"")
        self.assertFalse(info.closed)
        self.assertFalse(accepted.receive(0)[1].woken)
        woke = {}
        waiter = threading.Thread(target=lambda: woke.update(info=accepted.receive(-1)[1]))
        waiter.start()
        time.sleep(0.1)
        accepted.wake()
        waiter.join(LIMIT)
        self.assertFalse(waiter.is_alive())
        self.assertTrue(woke["info"].woken)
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
        with self.assertRaises(ap.ApError):
            pc.rename(mac_id, "PC-pracovna")                          # jmeno uz nese jine zarizeni

        # --- odvolani ---
        with self.assertRaises(ap.ApError):
            pc.revoke(pc_id)                                          # samo sebe odvolat nejde
        wait_until(lambda: pc.status().connected, "pc is connected after the rename")
        pc.revoke(mac_id)
        mac_seen.wait("account_lost")
        self.assertEqual(mac.status().registration, "lost")
        wait_until(lambda: [record.name for record in pc.devices()] == ["PC-pracovna"], "the revoked device left the list")
        self.assertEqual(pc.status().device_list_version, 4)
        self.assertGreaterEqual(RELAY.revoked, 1)
        with self.assertRaises(ap.ApError):
            mac.connect_to(pc_id, APPLICATION, 5000)
        # Ani po novem startu: profil si ztratu uctu pamatuje a relay zarizeni nezna.
        self.close(mac)
        mac = self.device("mac")
        self.assertEqual(mac.status().registration, "lost")
        mac.connect()
        mac.wait_connected(20000)
        self.assertFalse(Watch(mac).wait("connected").registered)
        with self.assertRaises(ap.ApError):
            mac.connect_to(pc_id, APPLICATION, 5000)
        # Uklid profilu: bez uctu muze zarizeni znovu zadat o pridani.
        with self.assertRaises(ap.InvalidArgumentError):
            mac.reset_account()                                       # jen bez spojeni
        mac.disconnect()
        mac.reset_account()
        self.assertEqual(mac.status().registration, "unregistered")

        # Obnova uctu (registrace teze adresy = reset u relay) vytvori NOVY klic uctu; stary se
        # nikdy neobnovuje (account_init klic vzdy losuje znovu).
        old_user_key = pc.self_user_key()
        register(mac, Watch(mac))
        self.assertEqual(mac.status().registration, "registered")
        self.assertNotEqual(mac.self_user_key(), old_user_key)

        # Log profilu nenese zadne tajemstvi (kody z telefonu) ani e-mail.
        for name in ("pc", "mac"):
            with open(os.path.join(self.profile(name), "ap.log"), encoding="utf-8", errors="replace") as log:
                text = log.read()
            self.assertIn("hello_completed", text)
            for secret in (REGISTRATION_TOTP, DEVICE_ADD_TOTP, EMAIL):
                self.assertNotIn(secret, text)

    def test_rejected_device_add_and_cancelled_registration(self):
        pc = self.device("pc", "PC-pracovna", protocol_versions=VERSION4)
        pc_seen = Watch(pc)
        register(pc, pc_seen)
        mac = self.device("mac", "MacBook", protocol_versions=VERSION4)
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

    def test_device_add_ended_detail_tells_user_discard(self):
        # Od 11200: device_add_ended nese detail (discard_reason automatu); zruseni uzivatelem = not_confirmed.
        pc = self.device("pc", "PC-pracovna", protocol_versions=VERSION4)
        register(pc, Watch(pc))
        mac = self.device("mac", "MacBook", protocol_versions=VERSION4)
        mac_seen = Watch(mac)
        mac.connect()
        mac.wait_connected(20000)
        mac.request_device_add(EMAIL)
        mac_seen.wait("device_add_started")
        mac.discard_device_add()
        ended = mac_seen.wait("device_add_ended")
        self.assertEqual((ended.reason, ended.detail), ("discarded", "not_confirmed"))

    def test_link_loss_ends_device_add_once(self):
        # Od 11100: nonce_b zavazku zna jen spojeni, ktere zadost poslalo. Konec spojeni ukonci rozpracovane
        # pridani hned (commitment_lost) a po novem pripojeni se tyz konec nehlasi znovu; nova zadost jde hned.
        pc = self.device("pc", "PC-pracovna", protocol_versions=VERSION4)
        pc_seen = Watch(pc)
        register(pc, pc_seen)
        mac = self.device("mac", "MacBook", protocol_versions=VERSION4)
        mac_seen = Watch(mac)
        mac.connect()
        mac.wait_connected(20000)
        mac.request_device_add(EMAIL)
        started = mac_seen.wait("device_add_started")
        own_pairing_id = mac.status().pairing_id
        self.assertEqual(started.pairing_id, own_pairing_id)
        mac.confirm_device_add(DEVICE_ADD_TOTP)
        mac_seen.wait("pairing_code_ready")
        mac.disconnect()
        ended = mac_seen.wait("device_add_ended")
        self.assertEqual((ended.reason, ended.pairing_id), ("commitment_lost", own_pairing_id))
        self.assertEqual(mac.status().pending, "none")
        mac.connect()
        mac.wait_connected(20000)
        mac_seen.wait("connected")
        time.sleep(0.5)
        mac_seen.seen.extend(mac.wait_events(200))
        later = [event.event for event in mac_seen.seen[mac_seen.position:]]
        self.assertNotIn("device_add_ended", later)
        # Nova zadost projde (zadny zbytek stare operace).
        mac.request_device_add(EMAIL)
        self.assertNotEqual(mac_seen.wait("device_add_started").pairing_id, own_pairing_id)

    def test_link_loss_end_not_repeated_by_rejected_hello(self):
        # Jedno pridani = jeden konec: po link_closed (commitment_lost) fasada nehlasi ani `rejected`,
        # ktery nove spojeni vyda z `hello.pending` pro totez pridani.
        pc = self.device("pc", "PC-pracovna", protocol_versions=VERSION4)
        register(pc, Watch(pc))
        mac = self.device("mac", "MacBook", protocol_versions=VERSION4)
        mac_seen = Watch(mac)
        mac.connect()
        mac.wait_connected(20000)
        mac.request_device_add(EMAIL)
        mac_seen.wait("device_add_started")
        own_pairing_id = mac.status().pairing_id
        mac.disconnect()
        ended = mac_seen.wait("device_add_ended")
        self.assertEqual((ended.reason, ended.pairing_id), ("commitment_lost", own_pairing_id))
        pairing = RELAY.pairings[bytes(own_pairing_id)]   # testovaci relay zadost po vypadku drzi
        pairing["state"] = "rejected"   # mezitim zamitnuto; relay ho v `hello` jeste hlasi
        RELAY.hello_reports_rejected = True
        self.addCleanup(setattr, RELAY, "hello_reports_rejected", False)
        mac.connect()
        mac.wait_connected(20000)
        mac_seen.wait("connected")
        time.sleep(0.5)
        mac_seen.seen.extend(mac.wait_events(200))
        later = [event.event for event in mac_seen.seen[mac_seen.position:]]
        self.assertNotIn("device_add_ended", later)

    def test_link_loss_does_not_hide_end_of_other_add(self):
        # Potlaceni po link_closed plati jen pro totez pridani: konec zadosti s jinym pairing_id se hlasi.
        pc = self.device("pc", "PC-pracovna", protocol_versions=VERSION4)
        register(pc, Watch(pc))
        mac = self.device("mac", "MacBook", protocol_versions=VERSION4)
        mac_seen = Watch(mac)
        mac.connect()
        mac.wait_connected(20000)
        mac.request_device_add(EMAIL)
        mac_seen.wait("device_add_started")
        own_pairing_id = bytes(mac.status().pairing_id)
        mac.disconnect()
        mac_seen.wait("device_add_ended")
        pairing = RELAY.pairings.pop(own_pairing_id)
        other_id = os.urandom(16)
        pairing["id"] = other_id
        pairing["state"] = "rejected"
        RELAY.pairings[other_id] = pairing   # relay hlasi v `hello` jinou zadost tehoz zarizeni
        RELAY.hello_reports_rejected = True
        self.addCleanup(setattr, RELAY, "hello_reports_rejected", False)
        mac.connect()
        mac.wait_connected(20000)
        ended = mac_seen.wait("device_add_ended")
        self.assertEqual((ended.reason, bytes(ended.pairing_id)), ("rejected", other_id))

    def test_registration_gone_after_outage_ends_expired(self):
        # Od 11100: registraci, kterou relay po vypadku v odpovedi na `hello` uz nehlasi, fasada ukonci
        # (registration_ended expired); jinak by aplikace cekala na kod navzdy.
        pc = self.device("pc", "PC-pracovna")
        seen = Watch(pc)
        pc.connect()
        pc.wait_connected(20000)
        pc.register_account(EMAIL)
        seen.wait("registration_email_confirmed")
        self.assertEqual(pc.status().pending, "registration_waiting_code")
        device_id = pc.status().device_id
        pc.disconnect()
        for key in [key for key in list(RELAY.registrations) if key in (device_id, device_id.hex())]:
            RELAY.registrations.pop(key, None)   # relay registraci mezitim zahodil (vyprsela)
        pc.connect()
        pc.wait_connected(20000)
        self.assertEqual(seen.wait("registration_ended").reason, "expired")
        self.assertEqual(pc.status().pending, "none")

    def test_peer_offline_keeps_device_add_waiting_for_code(self):
        # Regrese: po `peer_offline` na device_add_confirm hlasila fasada pending "none", zatimco
        # automat dal cekal na kod. Podle pairing.md (tabulka stavu B) zadost zustava a jde potvrdit znovu.
        pc = self.device("pc", "PC-pracovna", protocol_versions=VERSION4)
        pc_seen = Watch(pc)
        register(pc, pc_seen)
        pc_id = pc.status().device_id
        pc.disconnect()
        wait_until(lambda: pc_id not in RELAY.online, "pc is offline at the relay")
        mac = self.device("mac", "MacBook", protocol_versions=VERSION4)
        mac_seen = Watch(mac)
        mac.connect()
        mac.wait_connected(20000)
        mac.request_device_add(EMAIL)
        mac_seen.wait("device_add_started")
        mac.confirm_device_add(DEVICE_ADD_TOTP)
        failed = mac_seen.wait("operation_failed")
        self.assertEqual((failed.operation, failed.error), ("device_add_confirm", "peer_offline"))
        own_pairing_id = mac.status().pairing_id
        self.assertEqual(len(own_pairing_id), 16)
        self.assertEqual(failed.request_ref, own_pairing_id)   # od 10400: id odmitnuteho pozadavku
        self.assertEqual(mac.status().pending, "device_add_waiting_code")
        # Pocitac uctu je zase online: stejne potvrzeni (novy TOTP) na tomtez spojeni projde.
        pc.connect()
        pc.wait_connected(20000)
        pc_seen.wait("connected")
        mac.confirm_device_add(DEVICE_ADD_TOTP)
        mac_seen.wait("pairing_code_ready")
        self.assertEqual(mac.status().pending, "device_add_waiting_pairing")
        request = pc_seen.wait("device_add_requested")
        self.assertEqual(request.pairing_id, own_pairing_id)
        # Restart B: od verze 2 zna nonce_b zavazku jen spojeni, ktere zadost zalozilo. Zadost obnovena
        # z `hello.pending` je neoveritelna, knihovna ji zahodi (commitment_lost) a uzivatel zacne znovu.
        self.close(mac)
        mac = self.device("mac", create=False, protocol_versions=VERSION4)
        mac_seen = Watch(mac)
        self.assertIsNone(mac.status().pairing_id)              # bez spojeni ho knihovna nezna
        mac.connect()
        mac.wait_connected(20000)
        ended = mac_seen.wait("device_add_ended")
        self.assertEqual((ended.reason, ended.pairing_id), ("commitment_lost", own_pairing_id))
        self.assertEqual(mac.status().pending, "none")
        self.assertIsNone(mac.status().pairing_id)
        # Zahozenou zadost pocitac uctu zamitne (nic se nezapise).
        pc.reject_device_add(request.pairing_id)
        self.assertEqual(pc_seen.wait("device_add_resolved").outcome, "rejected")
        self.assertEqual(pc.status().device_count, 1)

    def test_profile_lock_and_missing_profile(self):
        first = self.device("pc", "PC-pracovna")
        with self.assertRaises(ap.ApError) as raised:
            ap.Device(self.profile("pc"))
        self.assertEqual(raised.exception.name, "Busy")
        with self.assertRaises(ap.ApError) as raised:
            ap.Device(self.profile("missing"), create=False)
        self.assertEqual(raised.exception.name, "NotFound")
        self.close(first)
        self.device("pc")

    def test_changed_service_key_is_an_error(self):
        device = self.device("pc", "PC-pracovna")
        device.connect()
        device.wait_connected(20000)
        self.assertEqual(device.gateway_state, "connected_primary")
        pinned = device.status().service_pin
        self.assertEqual(pinned.service_key, tls_test_server.SERVICE_KEY)
        device.disconnect()
        original = tls_test_server.SERVICE_KEY
        tls_test_server.SERVICE_KEY = bytes(reversed(original))
        try:
            with self.assertRaises(ap.VerificationFailedError) as raised:
                device.connect()
            self.assertIn("service key", raised.exception.message)
            self.assertFalse(device.status().started)
            self.assertEqual(device.gateway_state, "pin_mismatch_mitm")
            self.assertEqual(device.status().service_pin.service_key, original)
        finally:
            tls_test_server.SERVICE_KEY = original
        device.connect()
        device.wait_connected(20000)
        self.assertEqual(device.gateway_state, "connected_primary")

    def test_own_device_name_before_registration(self):
        device = self.device("pc", "PC-stary")
        watch = Watch(device)
        # Bez spojeni: jen nastaveni profilu (od pristiho connect).
        device.set_own_device_name("PC-mezi")
        self.assertEqual(device.status().settings.name, "PC-mezi")
        with self.assertRaises(ap.InvalidArgumentError):
            device.set_own_device_name("")
        self.assertEqual(device.status().settings.name, "PC-mezi")
        device.connect()
        device.wait_connected(20000)
        watch.wait("connected")
        # Za behu spojeni (set_setting("name") by tu skoncil InvalidArgument): ponese ho registrace.
        device.set_own_device_name("PC-novy")
        self.assertEqual(device.status().settings.name, "PC-novy")
        device.register_account(EMAIL)
        watch.wait("registration_email_confirmed")
        # Registrace bezi: jmeno se odmitne a nastaveni profilu zustava.
        with self.assertRaises(ap.InvalidArgumentError):
            device.set_own_device_name("PC-pozde")
        self.assertEqual(device.status().settings.name, "PC-novy")
        device.complete_registration(REGISTRATION_TOTP)
        watch.wait("registration_completed")
        self.assertEqual([record.name for record in device.devices()], ["PC-novy"])
        with self.assertRaises(ap.InvalidArgumentError):
            device.set_own_device_name("PC-jiny")      # s uctem jen rename()
        self.assertEqual(device.status().settings.name, "PC-novy")

    def test_settings_and_operations_without_connection(self):
        device = self.device("pc")
        self.assertTrue(device.profile_created())
        with self.assertRaises(ap.NotFoundError):
            device.self_user_key()                 # profil jeste nema ucet
        with self.assertRaises(ap.NotFoundError):
            device.signed_device_list()
        # Volba aplikace "zustat odpojen" (od 10400): jen true/false, ulozi se do profilu.
        self.assertFalse(device.status().settings["connection.user_disconnected"])
        device.set_setting("connection.user_disconnected", "true")
        self.assertTrue(device.status().settings["connection.user_disconnected"])
        with self.assertRaises(ap.InvalidArgumentError):
            device.set_setting("connection.user_disconnected", "yes")
        self.assertEqual(device.gateway_state, "unconfigured")
        self.assertFalse(device.invisible)
        device.set_invisible(True)
        self.assertTrue(device.invisible)
        with self.assertRaises(ap.InvalidArgumentError):
            device.connect()                       # relay neni nastaven
        with self.assertRaises(ap.InvalidArgumentError):
            device.set_setting("role", "admin")
        device.set_setting("role", "server")
        device.set_setting("log.level", "debug")
        self.assertEqual(device.status().settings.role, "server")
        with self.assertRaises(ap.ApError):
            device.register_account(EMAIL)
        self.assertEqual(device.wait_events(0), [])
        self.assertEqual(device.devices(), [])

    def test_seal_to_contact_needs_signed_key_agreement_key(self):
        """GD2-10: zapeceti kontaktu jen s podpisem dohodoveho klice overenym pro ucet kontaktu (ap-ka/2, JSON)."""
        import ithaca.ap.core as core
        device = self.device("pc")
        contact_keys = core.DeviceKeys.generate()
        other_keys = core.DeviceKeys.generate()
        user_id = "u_0123456789abcdef0123456789abcdef"
        contact = contact_keys.describe_for_account("ap", user_id)
        other = other_keys.describe_for_account("ap", user_id)
        record = {"device_id": contact.device_id, "signing_key": contact.signing_key,
                  "key_agreement_key": contact.key_agreement_key, "user_fp": bytes(32)}
        device.set_contact_peers([record])
        with self.assertRaises(ap.NotFoundError):
            device.seal_to_device(contact.device_id, b"zprava", b"aad")         # podpis chybi
        device.set_contact_peers([dict(record, key_agreement_signature=contact.key_agreement_signature)])
        with self.assertRaises(ap.NotFoundError):
            device.seal_to_device(contact.device_id, b"zprava", b"aad")         # chybi ucet kontaktu
        record = dict(record, realm="ap", user_id=user_id)
        squatted = contact_keys.describe_for_account("ap", "u_ffffffffffffffffffffffffffffffff")
        device.set_contact_peers([dict(record, key_agreement_signature=squatted.key_agreement_signature)])
        with self.assertRaises(ap.VerificationFailedError):
            device.seal_to_device(contact.device_id, b"zprava", b"aad")         # podpis pro jiny ucet
        device.set_contact_peers([dict(record, key_agreement_signature=other.key_agreement_signature)])
        with self.assertRaises(ap.VerificationFailedError):
            device.seal_to_device(contact.device_id, b"zprava", b"aad")         # podpis jineho klice
        device.set_contact_peers([dict(record, key_agreement_signature=contact.key_agreement_signature)])
        box = device.seal_to_device(contact.device_id, b"zprava", b"aad")
        self.assertEqual(len(box), len(b"zprava") + 82)
        contact_keys.free()
        other_keys.free()

    def test_context_managers_hardware_keys_group_edges_contacts_and_revocation_cutoff(self):
        # Ciste Python P-256 primitivum (bez cizich balicku) pro zive end-to-end overeni ap.HardwareKeys.
        p_mod = 0xFFFFFFFF00000001000000000000000000000000FFFFFFFFFFFFFFFFFFFFFFFF
        n_ord = 0xFFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551
        a_coef = p_mod - 3
        gx = 0x6B17D1F2E12C4247F8BCE6E563A440F277037D812DEB33A0F4A13945D898C296
        gy = 0x4FE342E2FE1A7F9B8EE7EB4A7C0F9E162BCE33576B315ECECBB6406837BF51F5

        def pt_add(p1, p2):
            if p1 is None:
                return p2
            if p2 is None:
                return p1
            x1, y1 = p1
            x2, y2 = p2
            if x1 == x2 and (y1 + y2) % p_mod == 0:
                return None
            if x1 == x2 and y1 == y2:
                lam = (3 * x1 * x1 + a_coef) * pow(2 * y1, -1, p_mod) % p_mod
            else:
                lam = (y2 - y1) * pow(x2 - x1, -1, p_mod) % p_mod
            x3 = (lam * lam - x1 - x2) % p_mod
            y3 = (lam * (x1 - x3) - y1) % p_mod
            return (x3, y3)

        def pt_mul(k_scalar, pt):
            res, cur = None, pt
            while k_scalar:
                if k_scalar & 1:
                    res = pt_add(res, cur)
                cur = pt_add(cur, cur)
                k_scalar >>= 1
            return res

        import hashlib
        import ithaca.ap.core as core

        sig_d = 0x2198A1C3E579B02468ACE13579BDF02468ACE13579BDF02468ACE13579BDF024 % (n_ord - 1) + 1
        ka_d = 0x32A9B2D4F68AC13579BDF2468ACE013579BDF2468ACE013579BDF2468ACE0135 % (n_ord - 1) + 1
        sx, sy = pt_mul(sig_d, (gx, gy))
        kx, ky = pt_mul(ka_d, (gx, gy))
        sig_pub = b"\x04" + sx.to_bytes(32, "big") + sy.to_bytes(32, "big")
        ka_pub = b"\x04" + kx.to_bytes(32, "big") + ky.to_bytes(32, "big")

        def py_sign(msg: bytes) -> bytes:
            z = int.from_bytes(hashlib.sha256(msg).digest(), "big")
            nonce = int.from_bytes(hashlib.sha256(sig_d.to_bytes(32, "big") + msg).digest(), "big") % (n_ord - 1) + 1
            rx, _ = pt_mul(nonce, (gx, gy))
            r_val = rx % n_ord
            s_val = pow(nonce, -1, n_ord) * (z + r_val * sig_d) % n_ord
            # Zamerne vratime High-S, aby se overila i C++ Low-S normalizace.
            if s_val <= n_ord // 2:
                s_val = n_ord - s_val
            return r_val.to_bytes(32, "big") + s_val.to_bytes(32, "big")

        def py_agree(peer_pub: bytes) -> bytes:
            px = int.from_bytes(peer_pub[1:33], "big")
            py = int.from_bytes(peer_pub[33:65], "big")
            shared_x, _ = pt_mul(ka_d, (px, py))
            return shared_x.to_bytes(32, "big")

        deleted = []
        hw = ap.HardwareKeys(sig_pub, ka_pub, py_sign, py_agree, key_store_name="py_se",
                             delete_keys=lambda: deleted.append(1))
        hw_dir = self.profile("hw_pc")
        mac_dir = self.profile("sw_mac")
        contact_dir = self.profile("contact_bob")
        sec_key = bytes([0x77]) * 32

        live_before = len(core._LIVE_HARDWARE_BINDINGS)
        with ap.Device(profile=hw_dir, log=False, transport=TRANSPORT, reconnect=RECONNECT,
                       contact_applications=["chat"], invisible=True,
                       primary_service_key_pin=tls_test_server.SERVICE_KEY,
                       require_service_key_pin=True,
                       secondary_relay={"relay": "backup.example.org:8443", "service_key": sec_key},
                       hardware_keys=hw, protocol_versions=VERSION4) as pc:
            pc_watch = Watch(pc)
            self.assertEqual(pc.status().key_store, "py_se")
            self.assertTrue(pc.invisible)
            # REV-HIGH-01: druhy pokus o otevreni zamceneho profilu s HardwareKeys selze s Busy a nic neuvolni dvakrat!
            with self.assertRaises(ap.ApError) as busy_err:
                ap.Device(profile=hw_dir, log=False, hardware_keys=hw)
            self.assertEqual(busy_err.exception.name, "Busy")
            self.assertEqual(len(core._LIVE_HARDWARE_BINDINGS), live_before + 1)

            pc.set_secondary_relay(None)
            pc.set_setting("name", "HW-PC")
            pc.set_setting("relay", ADDRESS)
            pc.connect()
            pc.wait_connected(20000)
            self.assertEqual(pc.gateway_state, "connected_primary")

            # Registrace HW-PC (pouzit vlastni e-mail, aby neresetoval ucet jineho testu).
            hw_email = "hw_test@firma.cz"
            pc.register_account(hw_email)
            pc_watch.wait("registration_email_confirmed")
            pc.complete_registration(REGISTRATION_TOTP)
            reg_done = pc_watch.wait("registration_completed")

            # GroupEdgesSync add + remove.
            peer_uid = "u_" + "ab" * 16
            pc.group_edges_sync("team-alpha", [peer_uid], remove=False)
            synced_add = pc_watch.wait("group_edges_synced")
            self.assertEqual((synced_add.group_id, synced_add.remove), ("team-alpha", False))
            self.assertEqual(RELAY.group_edges[(reg_done.user_id, "team-alpha")], [peer_uid])
            pc.group_edges_sync("team-alpha", [], remove=True)
            synced_rm = pc_watch.wait("group_edges_synced")
            self.assertTrue(synced_rm.remove)
            self.assertNotIn((reg_done.user_id, "team-alpha"), RELAY.group_edges)
            # Odmitnuti nese priznak remove odmitnuteho pozadavku (od 10500).
            for remove in (False, True):
                pc.group_edges_sync("refused-team", [] if remove else [peer_uid], remove=remove)
                refused = pc_watch.wait("operation_failed")
                self.assertEqual((refused.operation, refused.error, refused.remove), ("group_edges_sync", "not_allowed", remove))
                self.assertEqual(refused.request_ref, b"refused-team")

            # Pridani druheho zarizeni (mac) a aktivni relace s with blokem + okamzite odriznuti pri revoke!
            with ap.Device(profile=mac_dir, log=False, transport=TRANSPORT, reconnect=RECONNECT,
                           contact_applications=["chat"], protocol_versions=VERSION4) as mac:
                mac_watch = Watch(mac)
                mac.set_setting("name", "Mac-2")
                mac.set_setting("relay", ADDRESS)
                mac.connect()
                mac.wait_connected(20000)
                mac.request_device_add(hw_email)
                mac_watch.wait("device_add_started")
                mac.confirm_device_add(DEVICE_ADD_TOTP)
                mac_watch.wait("pairing_code_ready")
                req = pc_watch.wait("device_add_requested")
                open_and_approve(pc, pc_watch, mac, mac_watch, req.pairing_id)
                mac_watch.wait("device_add_completed")
                mac_id = mac.status().device_id
                # pc prevezme seznam az z vysledku device_add_approve (muze prijit po udalosti na mac).
                wait_until(lambda: mac_id in [record.device_id for record in pc.devices()], "mac in the list of pc")

                # 1. Context manager `with pc.connect_to(...) as caller:`
                with pc.connect_to(mac_id, "notes", 20000) as caller:
                    inc = mac_watch.wait("incoming_session")
                    with mac.accept_incoming(inc.session_id) as target:
                        caller.wait_open(20000)
                        target.wait_open(20000)
                        caller.send(b"hello-ctx")
                        chunk, _ = target.receive(5000)
                        self.assertEqual(chunk, b"hello-ctx")

                # 2. Druha aktivni relace zustane otevrena a revoke(mac_id) ji OKAMZITE zavre!
                caller2 = pc.connect_to(mac_id, "notes", 20000)
                inc2 = mac_watch.wait("incoming_session")
                target2 = mac.accept_incoming(inc2.session_id)
                try:
                    caller2.wait_open(20000)
                    target2.wait_open(20000)
                    caller2.send(b"before-revoke")
                    got, info = target2.receive(5000)
                    self.assertEqual(got, b"before-revoke")
                    self.assertFalse(info.closed)

                    pc.revoke(mac_id)
                    # Aktivni relace na strane PC musi okamzite skoncit (closed=True) a zmizet z pc.sessions().
                    _, closed_info = caller2.receive(5000)
                    self.assertTrue(closed_info.closed)
                    self.assertEqual(pc.sessions(), [])
                    mac_watch.wait("account_lost")
                    _, target_closed = target2.receive(5000)
                    self.assertTrue(target_closed.closed)
                    self.assertEqual(mac.sessions(), [])
                finally:
                    caller2.free()
                    target2.free()

            # 3. set_contact_peers a meziuctova relace "chat" s cizim uctem Bob.
            with ap.Device(profile=contact_dir, log=False, transport=TRANSPORT, reconnect=RECONNECT,
                           contact_applications=["chat"]) as bob:
                bob_watch = Watch(bob)
                bob.set_setting("name", "Bob-PC")
                bob.set_setting("relay", ADDRESS)
                bob.connect()
                bob.wait_connected(20000)
                bob.register_account("bob@firma.cz")
                bob_watch.wait("registration_email_confirmed")
                bob.complete_registration(REGISTRATION_TOTP)
                bob_watch.wait("registration_completed")

                bob_acc = RELAY.accounts[bob.status().user_id]
                bob_entry = core.describe_device_list(bob_acc["signed_list"]).devices[0]
                pc_acc = RELAY.accounts[pc.status().user_id]
                pc_entry = core.describe_device_list(pc_acc["signed_list"]).devices[0]

                pc.set_contact_peers([{
                    "device_id": bob_entry.device_id,
                    "signing_key": bob_entry.signing_key,
                    "key_agreement_key": bob_entry.key_agreement_key,
                    "user_fp": core.fingerprint("user", bob_acc["user_public_key"]),
                }])
                bob.set_contact_peers([{
                    "device_id": pc_entry.device_id,
                    "signing_key": pc_entry.signing_key,
                    "key_agreement_key": pc_entry.key_agreement_key,
                    "user_fp": core.fingerprint("user", pc_acc["user_public_key"]),
                }])

                with pc.connect_to(bob_entry.device_id, "chat", 20000) as c_sess:
                    b_inc = bob_watch.wait("incoming_session")
                    with bob.accept_incoming(b_inc.session_id) as b_sess:
                        c_sess.wait_open(20000)
                        b_sess.wait_open(20000)
                        c_sess.send(b"ahoj-bobe")
                        msg, _ = b_sess.receive(5000)
                        self.assertEqual(msg, b"ahoj-bobe")

            pc.delete_hardware_keys()
            self.assertEqual(len(deleted), 1)
        self.assertEqual(len(core._LIVE_HARDWARE_BINDINGS), live_before)


    def _registered(self, name: str, email: str, versions: list):
        device = self.device(name, name, protocol_versions=versions)
        watch = Watch(device)
        device.connect()
        device.wait_connected(20000)
        device.register_account(email)
        watch.wait("registration_email_confirmed")
        device.complete_registration(REGISTRATION_TOTP)
        completed = watch.wait("registration_completed")
        return device, watch, completed.user_id

    def test_invite_events_carry_peer_account_on_version_4(self):
        # Verze 4: invite_fetched nese ucet tvurce a invite_request_received ucet prijemce podle relay;
        # pod verzi 4 pole chybi.
        anna, anna_watch, anna_id = self._registered("inv4-anna", "anna_v4@firma.cz", VERSION4)
        bert, bert_watch, bert_id = self._registered("inv4-bert", "bert_v4@firma.cz", VERSION4)
        handle = os.urandom(8)
        anna.invite_create(handle, b"box-a")
        anna_watch.wait("invite_created")
        bert.invite_fetch(handle)
        fetched = bert_watch.wait("invite_fetched")
        self.assertEqual(fetched.box, b"box-a")
        self.assertEqual(fetched.peer_user_id, anna_id)
        bert.invite_accept(handle, b"box-b")
        bert_watch.wait("invite_accepted")
        self.assertEqual(anna_watch.wait("invite_request_received").peer_user_id, bert_id)

        carl, carl_watch, _ = self._registered("inv3-carl", "carl_v3@firma.cz", [1, 2, 3])
        other = os.urandom(8)
        anna.invite_create(other, b"box-a2")
        anna_watch.wait("invite_created")
        carl.invite_fetch(other)
        self.assertNotIn("peer_user_id", carl_watch.wait("invite_fetched"))

    def test_invite_result_box_and_contact_account_reset_need_version_3(self):
        # Verze 3 ridicich zprav: box vysledku pozvanky (invite_done -> invite_result / invite_status)
        # a oznameni contact_account_reset. Zarizeni ve verzi 2 ani jedno nedostane.
        anna, anna_watch, anna_id = self._registered("inv-anna", "anna_v3@firma.cz", [1, 2, 3])
        bert, bert_watch, bert_id = self._registered("inv-bert", "bert_v3@firma.cz", [1, 2, 3])
        handle, result_box = os.urandom(8), b"commitment-reveal" * 4

        anna.invite_create(handle, b"box-a")
        anna_watch.wait("invite_created")
        bert.invite_fetch(handle)
        self.assertEqual(bert_watch.wait("invite_fetched").box, b"box-a")
        bert.invite_accept(handle, b"box-b")
        bert_watch.wait("invite_accepted")
        self.assertEqual(anna_watch.wait("invite_request_received").box, b"box-b")
        with self.assertRaises(ap.ApError):
            anna.invite_done(handle, b"")                     # prazdny box
        with self.assertRaises(ap.ApError):
            anna.invite_done(handle, b"x" * 257)              # nad strop 256 B
        anna.invite_done(handle, result_box)
        anna_watch.wait("invite_completed")
        result = bert_watch.wait("invite_result_received")
        self.assertEqual((result.outcome, result.box), ("done", result_box))
        bert.invite_status(handle)                            # zaloha po obnoveni spojeni
        status = bert_watch.wait("invite_status_received")
        self.assertEqual((status.outcome, status.box), ("done", result_box))

        # Zarizeni ve verzi 2: box poslat nejde a contact_account_reset mu relay neposle (ceka dal).
        carl, carl_watch, carl_id = self._registered("inv-carl", "carl_v2@firma.cz", [1, 2])
        with self.assertRaises(ap.ApError):
            carl.invite_done(os.urandom(8), result_box)       # verze 3 nevyjednana
        RELAY.pending_resets[carl_id] = [anna_id]
        carl.disconnect()
        carl.connect()
        carl.wait_connected(20000)
        # session_ready (a tedy pokus o doruceni) relay vyridi pred odpovedi na hello.
        self.assertEqual(RELAY.pending_resets[carl_id], [anna_id])

        # Zarizeni ve verzi 3 ho dostane pri pristim spojeni, jednou.
        RELAY.pending_resets[bert_id] = [anna_id]
        bert.disconnect()
        bert.connect()
        bert.wait_connected(20000)
        self.assertEqual(bert_watch.wait("contact_account_reset").user_id, anna_id)
        self.assertEqual(RELAY.pending_resets[bert_id], [])


if __name__ == "__main__":
    unittest.main()
