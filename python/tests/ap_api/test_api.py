"""Rozhrani balicku ap proti hlavicce C API a vektorum.

@component ap-python-tests
@purpose Test shody seznamu funkci ap_c.h s balickem ap, volby knihovny (use_library), udalosti logu proti log-events.json, otisku, klicu a prevodu chyb na vyjimky.
@depends python-core, ap-python
"""
from __future__ import annotations

import re
import shutil
import subprocess
import sys
import unittest
from pathlib import Path

from ithaca import ap
import ithaca.ap.core as core
import ithaca.ap.server as server
from ithaca.ap import _native
from flow_relay import load_fixture


class UseLibraryTests(unittest.TestCase):
    def test_same_library_again_is_fine_other_library_is_refused(self):
        ap.use_library(_native.LIBRARY_PATH)
        with self.assertRaises(ap.LibraryNotFoundError):
            ap.use_library(Path(_native.LIBRARY_PATH).parent / "jina-knihovna")

    def test_chosen_library_wins_in_a_fresh_process(self):
        code = ("import os, sys; os.environ['AP_LIBRARY'] = 'neexistuje'; from ithaca import ap; "
                "ap.use_library(sys.argv[1]); from ithaca.ap import _native; print(_native.LIBRARY_PATH)")
        result = subprocess.run([sys.executable, "-c", code, str(_native.LIBRARY_PATH)], capture_output=True,
                                text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(Path(result.stdout.strip()).resolve(), Path(_native.LIBRARY_PATH).resolve())


class ApiSurfaceTests(unittest.TestCase):
    def setUp(self):
        self.header = _native.HEADER_PATH.read_text(encoding="utf-8")
        self.declared = _native.function_names(self.header)

    def test_header_declares_each_function_once(self):
        self.assertGreater(len(self.declared), 50)
        self.assertEqual(len(self.declared), len(set(self.declared)))
        # Kazda deklarace funkce v casti pro cffi nese makro exportu.
        body = _native.declarations(self.header)
        self.assertEqual(sorted(set(re.findall(r"\b(ap_\w+)\s*\(", body))), sorted(self.declared))

    def test_library_exports_every_declared_function(self):
        for name in self.declared:
            self.assertTrue(callable(getattr(_native.lib, name)), name)
        self.assertEqual(core.API_VERSION, _native.lib.AP_API_VERSION)

    def test_python_package_uses_exactly_the_declared_functions(self):
        used = set()
        for source in sorted(Path(ap.__file__).resolve().parent.glob("*.py")):
            used |= set(re.findall(r"\blib\.(ap_\w+)", source.read_text(encoding="utf-8")))
        self.assertEqual(sorted(used), sorted(self.declared))

    def test_library_exports_nothing_else(self):
        tool = shutil.which("nm")
        if sys.platform == "win32" or tool is None:
            self.skipTest("the export list is read with nm (Linux, macOS)")
        command = [tool, "-gU", str(_native.LIBRARY_PATH)] if sys.platform == "darwin" else \
                  [tool, "-D", "--defined-only", str(_native.LIBRARY_PATH)]
        listing = subprocess.run(command, capture_output=True, text=True, check=True)
        exported = {line.split()[-1].split("@")[0] for line in listing.stdout.splitlines() if line.strip()}
        if sys.platform == "darwin":
            exported = {name[1:] if name.startswith("_") else name for name in exported}
        # Symboly, ktere do kazde sdilene knihovny dava linker sam.
        exported -= {"_init", "_fini", "_edata", "_end", "__bss_start"}
        self.assertEqual(sorted(exported), sorted(self.declared))

    def test_commands_and_statuses_match_the_core(self):
        # Jadro prijme kazdy stav vysledku, ktery balicek nabizi (neznamy prikaz -> InvalidArgument s jinym textem).
        connection = server.create_relay_core(core.generate_service_key()).create_connection("198.51.100.24", 0)
        for status in server.STATUSES:
            with self.assertRaises(ap.InvalidArgumentError) as raised:
                connection.complete(999, server.result(status), 0)
            self.assertNotIn("status", str(raised.exception), status)
        with self.assertRaises(ap.InvalidArgumentError) as raised:
            connection.complete(999, {"status": "done"}, 0)
        self.assertIn("status", str(raised.exception))


class LogEventTests(unittest.TestCase):
    def setUp(self):
        self.fixture = load_fixture("log-events.json")

    def test_catalog_equals_the_fixture(self):
        self.assertEqual(core.event_catalog(), self.fixture["events"])

    def test_every_event_encodes_to_the_fixture_message(self):
        for event, example in zip(self.fixture["events"], self.fixture["examples"]):
            message = __import__("json").loads(example["message"])
            fields = {}
            for field in event["fields"]:
                value = message[field["name"]]
                fields[field["name"]] = bytes.fromhex(value) if field["type"] in ("id16", "id32", "fingerprint") else value
            encoded = core.encode_event(event["event"], fields)
            self.assertEqual(dict(encoded), {key: example[key] for key in ("channel", "level", "message")}, event["event"])
            if "relay_line" in example:
                line = core.relay_line(example["timestamp_us"], example["level"], example["channel"], example["message"])
                self.assertEqual(line, example["relay_line"], event["event"])

    def test_email_hint(self):
        for example in self.fixture["email_hint"]:
            self.assertEqual(core.email_hint(example["email"]), example["email_hint"])

    def test_app_catalog_mirror_of_the_protocol_catalog_gives_the_same_bytes(self):
        # Katalog aplikace se stejnymi udalostmi (kanal mimo "ap.*") da bajtove tytez zpravy jako C++.
        mirror = {"enums": self.fixture["enums"],
                  "events": [dict(event, channel="mirror." + event["channel"]) for event in self.fixture["events"]]}
        with core.AppEventCatalog(mirror) as catalog:
            for event, example in zip(self.fixture["events"], self.fixture["examples"]):
                message = __import__("json").loads(example["message"])
                fields = {}
                for field in event["fields"]:
                    value = message[field["name"]]
                    fields[field["name"]] = bytes.fromhex(value) if field["type"] in ("id16", "id32", "fingerprint") else value
                encoded = catalog.encode(event["event"], fields)
                self.assertEqual(encoded.message, example["message"], event["event"])
                self.assertEqual((encoded.channel, encoded.level), ("mirror." + example["channel"], example["level"]))

    def test_missing_text_field_is_empty_and_other_types_are_required(self):
        # Pole typu text smi chybet ("" = nezname): pole pridane do katalogu nerozbije starsiho volajiciho.
        common = {"realm": "konzole", "node": "1", "device_id": b"", "user_id": "spravce",
                  "client_address": "203.0.113.7", "outcome": "ok", "setting": "slots_total", "value": "5"}
        old = core.encode_event("write", common)
        new = core.encode_event("write", dict(common, target_realm="firma"))
        self.assertIn('"target_realm":"","setting":"slots_total","value":"5"}', old.message)
        self.assertIn('"target_realm":"firma","setting":"slots_total","value":"5"}', new.message)
        for missing in ("setting", "device_id"):   # vycet a id chybet nesmeji
            fields = dict(common)
            del fields[missing]
            with self.assertRaises(ap.InvalidArgumentError):
                core.encode_event("write", fields)

    def test_wrong_fields_are_errors(self):
        with self.assertRaises(ap.InvalidArgumentError):
            core.encode_event("no_such_event", {})
        with self.assertRaises(ap.InvalidArgumentError):
            core.encode_event("control_connecting", {"relay": "relay.example.org:443"})   # chybi cislo `attempt`
        with self.assertRaises(ap.InvalidArgumentError):
            core.encode_event("control_connecting", {"relay": "relay.example.org:443", "attempt": 1, "password": "x"})


class HelperTests(unittest.TestCase):
    def setUp(self):
        self.world = load_fixture("control-flows.json")["world"]

    def test_device_keys(self):
        described = self.world["devices"]["pc"]
        serialized = bytes.fromhex(described["signing_private_scalar"]) + bytes.fromhex(described["key_agreement_private_scalar"])
        with core.DeviceKeys.from_serialized(serialized) as keys:
            self.assertEqual(keys.serialize_for_tests(), serialized)
            public = keys.describe()
            self.assertEqual(public.signing_key.hex(), described["signing_key"])
            self.assertEqual(public.key_agreement_key.hex(), described["key_agreement_key"])
            self.assertEqual(public.device_id.hex(), described["device_id"])
            self.assertEqual(core.fingerprint("device", public.signing_key), public.device_id)
        with self.assertRaises(ValueError):
            keys.describe()   # po uvolneni
        fresh = core.DeviceKeys.generate()
        self.assertNotEqual(fresh.describe().device_id, public.device_id)
        with self.assertRaises(ap.InvalidArgumentError):
            core.DeviceKeys.from_serialized(b"short")

    def test_service_key_and_fingerprints(self):
        private_key = bytes.fromhex(self.world["service_private_key"])
        public_key = core.service_public_key(private_key)
        self.assertEqual(public_key.hex(), self.world["service_key"])
        self.assertEqual(server.create_relay_core(private_key).service_public_key(), public_key)
        self.assertEqual(len(core.generate_service_key()), 32)
        value = core.fingerprint("service", public_key)
        self.assertEqual(core.fingerprint_text(value, "hex"), value.hex().upper())
        self.assertTrue(value.hex().upper().startswith(core.fingerprint_text(value, "short").replace("-", "").replace(" ", "")[:4]))
        self.assertNotEqual(core.fingerprint_text(value, "display"), "")
        self.assertEqual(len(core.fingerprint("user", bytes.fromhex(self.world["user_public_key"]))), 32)
        with self.assertRaises(ap.InvalidArgumentError):
            core.fingerprint("relay", public_key)
        with self.assertRaises(ap.InvalidArgumentError):
            core.fingerprint_text(b"\x00" * 31)

    def test_device_list(self):
        described = core.describe_device_list(bytes.fromhex(self.world["signed_list_2"]))
        self.assertEqual((described.version, described.user_id, described.realm), (2, self.world["user_id"], self.world["realm"]))
        # Seznam je serazeny podle device_id.
        self.assertEqual(sorted(device.name for device in described.devices), ["MacBook", "PC-pracovna"])
        ids = [device.device_id.hex() for device in described.devices]
        self.assertEqual(ids, sorted(ids))
        self.assertIn(self.world["devices"]["pc"]["device_id"], ids)
        first = core.describe_device_list(bytes.fromhex(self.world["signed_list_1"]))
        self.assertEqual(described.previous_list_hash, first.list_hash)
        with self.assertRaises(ap.ApError) as raised:
            core.describe_device_list(b"\x00\x01")
        self.assertEqual(raised.exception.name, "Format")

    def test_errors_carry_code_name_and_text(self):
        with self.assertRaises(ap.InvalidArgumentError) as raised:
            core.ControlClient({"realm": "ap"}, core.DeviceKeys.generate(), 0)
        self.assertEqual((raised.exception.code, raised.exception.name), (1, "InvalidArgument"))
        self.assertIn("service_key", str(raised.exception))
        with self.assertRaises(ap.InvalidArgumentError) as raised:
            server.ControlServer({"service_private_key": b"\x01" * 32, "node": "1", "client_address": "198.51.100.24",
                                  "color": "red"}, 0)
        self.assertIn("color", str(raised.exception))
        with self.assertRaises(TypeError):
            core.email_hint(b"tomas@firma.cz")

    def test_garbage_from_the_network_closes_the_connection(self):
        connection = server.create_relay_core(bytes.fromhex(self.world["service_private_key"])).create_connection(
            "198.51.100.24", 1000)
        with self.assertRaises(ap.FormatError):
            connection.receive(b"\x00" * 200, 1000)
        self.assertEqual([(command.command, command.reason) for command in connection.take_commands()],
                         [("close_transport", "handshake_failed")])
        state = connection.state()
        self.assertTrue(state.closed)
        self.assertFalse(state.authenticated)
        self.assertEqual(state.device_id, b"")
        self.assertEqual([(entry.channel, entry.level) for entry in connection.take_log()], [("ap.relay", "WARNING")])
        self.assertEqual(connection.take_log(), [])

    def test_bytes_keys_der_to_raw64_last_error_info_and_hardware_keys(self):
        # 1. _native.decode prevadi "handle" i "box" z hex na bytes.
        decoded = _native.decode({"handle": "0102030405060708", "box": "deadbeef"})
        self.assertEqual(decoded.handle, bytes.fromhex("0102030405060708"))
        self.assertEqual(decoded.box, bytes.fromhex("deadbeef"))

        # 2. p256_der_to_raw64: High-S DER -> kanonicky 64B Low-S; neplatny DER -> FormatError + last_error_info().
        der_high_s = bytes.fromhex(
            "3046022100efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
            "022100f7cb1c942d657c41d436c7a1b6e29f65f3e900dbb9aff4064dc4ab2f843acda8"
        )
        expected_low_s = bytes.fromhex(
            "efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
            "0834e36ad29a83bf2bc9385e491d6099c8fdf9d1ed67aa7ea5f51f93782857a9"
        )
        self.assertEqual(ap.p256_der_to_raw64(der_high_s), expected_low_s)
        with self.assertRaises(ap.FormatError):
            ap.p256_der_to_raw64(b"\x30\x06\x02\x01\x80\x02\x01\x01")
        err = ap.last_error_info()
        self.assertEqual(err.error_name, "Format")
        self.assertEqual(err.category, "format")
        self.assertTrue(err.detail)

        # 3. HardwareKeys adapter: Low-S normalizace v C++, delete_hardware() a uvolneni vazby bez uniku pameti.
        pc = self.world["devices"]["pc"]
        serialized_pc = bytes.fromhex(pc["signing_private_scalar"]) + bytes.fromhex(pc["key_agreement_private_scalar"])
        with core.DeviceKeys.from_serialized(serialized_pc) as ref_keys:
            low_ka_sig = ref_keys.describe_for_account("ap", self.world["user_id"]).key_agreement_signature
        p256_order = 0xFFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551
        r_bytes, s_low = low_ka_sig[:32], int.from_bytes(low_ka_sig[32:], "big")
        high_ka_sig = r_bytes + (p256_order - s_low).to_bytes(32, "big")

        deleted_calls = []
        live_before = len(core._LIVE_HARDWARE_BINDINGS)
        hw = ap.HardwareKeys(
            signing_public_key=bytes.fromhex(pc["signing_key"]),
            agreement_public_key=lambda: bytes.fromhex(pc["key_agreement_key"]),
            sign=lambda _msg: high_ka_sig,
            agree=lambda _peer: b"\x11" * 32,
            key_store_name="test_tpm",
            delete_keys=lambda: deleted_calls.append(True),
        )
        with core.DeviceKeys.from_callbacks(hw) as keys:
            self.assertEqual(len(core._LIVE_HARDWARE_BINDINGS), live_before + 1)
            desc = keys.describe_for_account("ap", self.world["user_id"])
            self.assertEqual(desc.device_id.hex(), pc["device_id"])
            self.assertEqual(desc.key_agreement_signature, low_ka_sig)
            self.assertFalse(hasattr(keys.describe(), "key_agreement_signature"))   # od 10800 bez podpisu
            keys.delete_hardware()
            self.assertEqual(len(deleted_calls), 1)
        self.assertEqual(len(core._LIVE_HARDWARE_BINDINGS), live_before)

        # Selhani pri vytvareni (neplatny verejny klic) nesmi nechat zive vazby v _LIVE_HARDWARE_BINDINGS.
        bad_hw = ap.HardwareKeys(b"\x04" + b"\x00" * 64, bytes.fromhex(pc["key_agreement_key"]),
                                 lambda _msg: low_ka_sig, lambda _peer: b"\x11" * 32)
        with self.assertRaises(ap.InvalidArgumentError):
            core.DeviceKeys.from_callbacks(bad_hw)
        self.assertEqual(len(core._LIVE_HARDWARE_BINDINGS), live_before)


if __name__ == "__main__":
    unittest.main()


class AppEventCatalogTests(unittest.TestCase):
    """Konformita C++ = Python nad app-events.json (tytez zpravy kontroluje test_ap_events_encode)."""

    def setUp(self):
        self.fixture = load_fixture("app-events.json")
        self.types = {event["event"]: {field["name"]: field["type"] for field in event["fields"]}
                      for event in self.fixture["catalog"]["events"]}

    def values(self, event: str, fields: dict) -> dict:
        types = self.types.get(event, {})
        return {name: bytes.fromhex(value) if types.get(name) in ("id16", "id32", "fingerprint") else value
                for name, value in fields.items()}

    def test_golden_messages(self):
        with core.AppEventCatalog(self.fixture["catalog"]) as catalog:
            for case in self.fixture["cases"]:
                encoded = catalog.encode(case["event"], self.values(case["event"], case["fields"]))
                self.assertEqual(dict(encoded), {key: case[key] for key in ("channel", "level", "message")}, case["event"])
            self.assertEqual(catalog.encode("app_grant_changed", self.values("app_grant_changed", {
                "peer_device_id": "CD" * 32, "side": "left", "granted": True, "valid_for": 1,
                "note": core.email_hint("Tomas@Firma.cz")})).message.split('"note":')[1], '"t***@firma.cz"}')

    def test_invalid_values(self):
        with core.AppEventCatalog(self.fixture["catalog"]) as catalog:
            for case in self.fixture["invalid_values"]:
                with self.assertRaises(ap.InvalidArgumentError, msg=case["description"]):
                    catalog.encode(case["event"], self.values(case["event"], case["fields"]))

    def test_invalid_catalogs(self):
        for case in self.fixture["invalid_catalogs"]:
            with self.assertRaises(ap.InvalidArgumentError, msg=case["description"]):
                core.AppEventCatalog(case["catalog"])
        with self.assertRaises(ap.InvalidArgumentError):
            core.AppEventCatalog({"events": [], "unknown": 1})

    def test_closed_catalog(self):
        catalog = core.AppEventCatalog(self.fixture["catalog"])
        catalog.free()
        with self.assertRaises(ValueError):
            catalog.encode("app_started", {})
