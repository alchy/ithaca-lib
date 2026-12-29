"""Shoda Pythonu s C++ u doplnku S19 body 17-20: soukroma slozka, tajemstvi a klice v ulozisti OS, pin z DNS TXT.

@component ap-python-tests
@purpose Konformni test ithaca.ap.platform a novych voleb ap.Device (verify_dns_pin, key_store) proti stejnym vektorum jako testy C++ (tests/ap/connection/test_dns_pin.cpp, tests/crypto_platform, tests/io).
@depends python-core, ap-python

Sit se nevola: dotaz DNS jen pro lokalni jmena (skipped_local). Uloziste OS se zkousi jen tam,
kde je (macOS Keychain, Windows DPAPI); na Linuxu jen bez sbernice D-Bus (souborova zaloha linux_file);
jinde se overuje, ze knihovna vrati Unsupported a nic nezalozi.
"""
from __future__ import annotations

import hashlib
import os
import stat
import sys
import tempfile
import unittest
import uuid
from pathlib import Path

from ithaca import ap
from ithaca.ap import platform

# Linux (doplnek add/linux-keys): uloziste je (Secret Service, jinak soubor "linux_file"), ale testy
# skutecny trezor nepouzivaji; testy OS uloziste bezi jen na macOS a Windows. Na Linuxu se uloziste
# zkousi jen bez sbernice D-Bus relace (pak je jiste souborova zaloha a zadny trezor), viz LinuxFileTests.
LINUX = sys.platform.startswith("linux")
SUPPORTED = (not LINUX) and platform.secret_backend() != "unsupported"
UNSUPPORTED_PLATFORM = (not LINUX) and not SUPPORTED
# Testy se skutecnym ulozistem OS (macOS Keychain, Windows DPAPI) jen na vyzadani; bezny beh do nej nezapisuje.
OS_KEYSTORE = os.environ.get("ITHACA_TEST_OS_KEYSTORE") == "1"
OS_KEYSTORE_SKIP = ("uloziste OS jen na vyzadani (ITHACA_TEST_OS_KEYSTORE=1)" if SUPPORTED
                    else "Linux: skutecny trezor se nepouziva (LinuxFileTests)" if LINUX else "uloziste OS neni")


def no_session_bus() -> bool:
    if os.environ.get("DBUS_SESSION_BUS_ADDRESS"):
        return False
    runtime = os.environ.get("XDG_RUNTIME_DIR")
    return not (runtime and os.path.exists(os.path.join(runtime, "bus")))


def unique(tag: str) -> str:
    return "ithaca.test.%s.%s" % (tag, uuid.uuid4().hex[:12])


def sample_key(seed: int) -> bytes:
    return bytes((seed + i * 7) & 0xFF for i in range(32))


def service_fingerprint(key: bytes) -> bytes:
    return ap.core.fingerprint("service", key)


class PrivateDirectoryTests(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.TemporaryDirectory(prefix="ap-private-dir-")
        self.addCleanup(self.root.cleanup)

    def test_creates_nested_owner_only_directory_and_is_idempotent(self):
        target = Path(self.root.name) / "a" / "b"
        platform.ensure_private_directory(target)
        platform.ensure_private_directory(str(target) + os.sep)
        self.assertTrue(platform.is_private_directory(target))
        if sys.platform != "win32":
            self.assertEqual(stat.S_IMODE(target.stat().st_mode), 0o700)

    @unittest.skipIf(sys.platform == "win32", "POSIX prava")
    def test_tightens_loose_permissions(self):
        target = Path(self.root.name) / "loose"
        target.mkdir(mode=0o755)
        os.chmod(target, 0o755)
        self.assertFalse(platform.is_private_directory(target))
        platform.ensure_private_directory(target)
        self.assertEqual(stat.S_IMODE(target.stat().st_mode), 0o700)

    @unittest.skipIf(sys.platform == "win32", "symbolicke odkazy bez opravneni")
    def test_symlink_and_file_are_refused(self):
        real = Path(self.root.name) / "real"
        real.mkdir(mode=0o755)
        os.chmod(real, 0o755)
        link = Path(self.root.name) / "link"
        link.symlink_to(real, target_is_directory=True)
        with self.assertRaises(ap.ApError) as raised:
            platform.ensure_private_directory(link)
        self.assertEqual(raised.exception.name, "Io")
        self.assertEqual(stat.S_IMODE(real.stat().st_mode), 0o755)   # cil odkazu se nezmenil
        self.assertFalse(platform.is_private_directory(link))
        regular = Path(self.root.name) / "file"
        regular.write_bytes(b"x")
        with self.assertRaises(ap.ApError):
            platform.ensure_private_directory(regular)

    def test_empty_and_missing_paths(self):
        with self.assertRaises(ap.InvalidArgumentError):
            platform.ensure_private_directory("")
        with self.assertRaises(ap.ApError) as raised:
            platform.is_private_directory(Path(self.root.name) / "missing")
        self.assertEqual(raised.exception.name, "NotFound")


class SecretStoreTests(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.TemporaryDirectory(prefix="ap-secret-")
        self.addCleanup(self.root.cleanup)
        self.service = unique("pss")
        self.dir = Path(self.root.name) / "profile"

    def test_backend_name_matches_platform(self):
        if LINUX:
            # Linux: trezor Secret Service, nebo bez nej souborova zaloha; bez sbernice vzdy soubor.
            expected_linux = {"linux_file"} if no_session_bus() else {"linux_keyring", "linux_file"}
            self.assertIn(platform.secret_backend(), expected_linux)
            return
        expected = {"darwin": "macos_keychain", "win32": "windows_dpapi"}.get(sys.platform, "unsupported")
        self.assertEqual(platform.secret_backend(), expected)

    def test_invalid_arguments_on_every_platform(self):
        with self.assertRaises(ap.InvalidArgumentError):
            platform.load_or_create_secret("", "acc", self.dir)
        with self.assertRaises(ap.InvalidArgumentError):
            platform.load_or_create_secret(self.service, "acc", "")
        with self.assertRaises(ap.InvalidArgumentError):
            platform.load_or_create_secret(self.service, "acc", self.dir, platform.MAX_SECRET_SIZE + 1)
        with self.assertRaises(ap.InvalidArgumentError):
            platform.store_secret(self.service, "acc", self.dir, b"")

    @unittest.skipUnless(UNSUPPORTED_PLATFORM, "uloziste OS je k dispozici")
    def test_unsupported_creates_nothing(self):
        with self.assertRaises(ap.ApError) as raised:
            platform.load_or_create_secret(self.service, "acc", self.dir)
        self.assertEqual(raised.exception.name, "Unsupported")
        self.assertFalse(self.dir.exists())

    @unittest.skipUnless(SUPPORTED and OS_KEYSTORE, OS_KEYSTORE_SKIP)
    def test_create_load_store_delete(self):
        self.addCleanup(platform.delete_secret, self.service, "acc", self.dir)
        first = platform.load_or_create_secret(self.service, "acc", self.dir)
        self.assertEqual(len(first), platform.DEFAULT_SECRET_SIZE)
        self.assertEqual(platform.load_or_create_secret(self.service, "acc", self.dir), first)
        self.assertEqual(platform.load_secret(self.service, "acc", self.dir), first)
        with self.assertRaises(ap.FormatError):
            platform.load_or_create_secret(self.service, "acc", self.dir, 16)
        self.assertEqual(platform.load_secret(self.service, "acc", self.dir), first)   # neprepsano
        # Tajemstvi nesmi lezet ve slozce v otevrenem tvaru.
        for path in self.dir.rglob("*"):
            if path.is_file():
                self.assertNotIn(first, path.read_bytes())
        replacement = bytes(range(48))
        platform.store_secret(self.service, "acc", self.dir, replacement)
        self.assertEqual(platform.load_secret(self.service, "acc", self.dir), replacement)
        platform.delete_secret(self.service, "acc", self.dir)
        platform.delete_secret(self.service, "acc", self.dir)
        with self.assertRaises(ap.ApError) as raised:
            platform.load_secret(self.service, "acc", self.dir)
        self.assertEqual(raised.exception.name, "NotFound")


class PlatformDeviceKeysTests(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.TemporaryDirectory(prefix="ap-pdk-")
        self.addCleanup(self.root.cleanup)
        self.service = unique("pdk")
        self.dir = Path(self.root.name) / "profile"

    def test_invalid_options(self):
        with self.assertRaises(ap.InvalidArgumentError):
            platform.PlatformDeviceKeys.open("", self.dir)
        with self.assertRaises(ap.InvalidArgumentError):
            platform.PlatformDeviceKeys.open(self.service, "")

    @unittest.skipUnless(UNSUPPORTED_PLATFORM, "uloziste OS je k dispozici")
    def test_unsupported_never_falls_back_to_software_keys(self):
        with self.assertRaises(ap.ApError) as raised:
            platform.PlatformDeviceKeys.open(self.service, self.dir)
        self.assertEqual(raised.exception.name, "Unsupported")

    @unittest.skipUnless(SUPPORTED and OS_KEYSTORE, OS_KEYSTORE_SKIP)
    def test_open_reopen_delete(self):
        self.addCleanup(platform.PlatformDeviceKeys.delete, self.service, self.dir)
        with platform.PlatformDeviceKeys.open(self.service, self.dir, use_hardware=False) as keys:
            self.assertTrue(keys.created)
            self.assertIn(keys.store_kind, ("macos_keychain", "windows_cng"))
            self.assertIn(keys.storage, ("keychain", "file"))
            self.assertIn("use_hardware=false", keys.fallback_reason)
            first = keys.describe()
            self.assertEqual(len(first.signing_key), 65)
            with self.assertRaises(ap.ApError):
                keys.serialize_for_tests()   # soukrome klice knihovnu neopousti
        self.assertTrue(platform.is_private_directory(self.dir))
        with platform.PlatformDeviceKeys.open(self.service, self.dir, create=False) as again:
            self.assertFalse(again.created)
            self.assertEqual(again.fallback_reason, "")
            self.assertEqual(again.describe().signing_key, first.signing_key)
        platform.PlatformDeviceKeys.delete(self.service, self.dir)
        with self.assertRaises(ap.ApError) as raised:
            platform.PlatformDeviceKeys.open(self.service, self.dir, create=False)
        self.assertEqual(raised.exception.name, "NotFound")

    def test_device_key_store_option(self):
        with self.assertRaises(ap.InvalidArgumentError):
            ap.Device(str(self.dir), key_store="tpm")
        with self.assertRaises(ap.InvalidArgumentError):
            ap.Device(None, key_store="platform")
        if LINUX:
            return   # Linux: viz LinuxFileTests (skutecny trezor se v testech nepouziva)
        if not SUPPORTED:
            with self.assertRaises(ap.ApError) as raised:
                ap.Device(str(self.dir), key_store="platform")
            self.assertEqual(raised.exception.name, "Unsupported")
            return
        if not OS_KEYSTORE:
            self.skipTest(OS_KEYSTORE_SKIP)   # dal se zapisuje do uloziste OS (sluzba ithaca.ap)
        self.addCleanup(platform.PlatformDeviceKeys.delete, "ithaca.ap", self.dir)
        with ap.Device(str(self.dir), key_store="platform", log=False) as device:
            self.assertIn(device.status().key_store, ("macos_secure_enclave", "macos_keychain", "windows_tpm", "windows_cng"))


@unittest.skipUnless(LINUX and no_session_bus(), "jen Linux bez sbernice D-Bus relace (zadny trezor)")
class LinuxFileTests(unittest.TestCase):
    """Linux bez trezoru: klice a tajemstvi v souboru profilu (linux_file), prava 0600 a 0700."""

    def setUp(self):
        self.root = tempfile.TemporaryDirectory(prefix="ap-linux-file-")
        self.addCleanup(self.root.cleanup)
        self.service = unique("linux")
        self.dir = Path(self.root.name) / "profile"

    def test_backend_name(self):
        self.assertEqual(platform.secret_backend(), "linux_file")

    def test_device_keys_fall_back_to_file_with_reason(self):
        self.addCleanup(platform.PlatformDeviceKeys.delete, self.service, self.dir)
        with platform.PlatformDeviceKeys.open(self.service, self.dir) as keys:
            self.assertTrue(keys.created)
            self.assertEqual(keys.store_kind, "linux_file")
            self.assertEqual(keys.storage, "file")
            self.assertIn("linux_keyring", keys.fallback_reason)
            first = keys.describe()
        key_files = list(self.dir.glob("*.key"))
        self.assertEqual(len(key_files), 1)
        self.assertEqual(stat.S_IMODE(key_files[0].stat().st_mode), 0o600)
        self.assertEqual(stat.S_IMODE(self.dir.stat().st_mode), 0o700)
        with platform.PlatformDeviceKeys.open(self.service, self.dir, create=False) as again:
            self.assertEqual(again.describe().signing_key, first.signing_key)
        platform.PlatformDeviceKeys.delete(self.service, self.dir)
        self.assertEqual(list(self.dir.glob("*.key")), [])

    def test_allow_software_file_false_refuses_file_fallback(self):
        with self.assertRaises(ap.ApError) as raised:
            platform.PlatformDeviceKeys.open(self.service, self.dir, allow_software_file=False)
        self.assertEqual(raised.exception.name, "Unsupported")
        self.assertEqual(list(self.dir.glob("*.key")), [])

    def test_secret_in_private_file(self):
        self.addCleanup(platform.delete_secret, self.service, "acc", self.dir)
        first = platform.load_or_create_secret(self.service, "acc", self.dir)
        self.assertEqual(platform.load_secret(self.service, "acc", self.dir), first)
        files = list(self.dir.glob("*.bin"))
        self.assertEqual(len(files), 1)
        self.assertEqual(stat.S_IMODE(files[0].stat().st_mode), 0o600)
        os.chmod(files[0], 0o644)
        with self.assertRaises(ap.ApError) as raised:
            platform.load_secret(self.service, "acc", self.dir)
        self.assertEqual(raised.exception.name, "VerificationFailed")
        os.chmod(files[0], 0o600)
        platform.delete_secret(self.service, "acc", self.dir)
        with self.assertRaises(ap.ApError) as raised:
            platform.load_secret(self.service, "acc", self.dir)
        self.assertEqual(raised.exception.name, "NotFound")


class DnsPinTests(unittest.TestCase):
    """Stejne vektory jako tests/ap/connection/test_dns_pin.cpp."""

    def test_txt_record_forms(self):
        key = sample_key(0x21)
        fp = service_fingerprint(key)
        for txt, has_fp in (("v=ap1; key=%s; fp=%s" % (key.hex(), fp.hex()), True),
                            ("  V=AP1 ; KEY=%s ; " % key.hex().upper(), False),
                            ("\"v=ap1; key=%s; fp=%s\"" % (key.hex(), fp.hex().upper()), True),
                            ("\"v=ap1; \" \"key=%s\" \"%s; \" \"fp=%s\"" % (key.hex()[:32], key.hex()[32:], fp.hex()), True)):
            with self.subTest(txt=txt):
                record = platform.parse_dns_txt_pin(txt)
                self.assertEqual(record.service_key, key)
                self.assertEqual(record.fingerprint, fp if has_fp else None)

    def test_foreign_and_broken_records(self):
        key = sample_key(0x42)
        fp = service_fingerprint(key)
        for foreign in ("", "   ", "\"\"", "v=spf1 include:_spf.example.org ~all", "v=ap2; key=" + "1" * 64):
            with self.subTest(foreign=foreign):
                self.assertIsNone(platform.parse_dns_txt_pin(foreign))
        for broken in ("v=ap1; key=" + "0" * 64, "v=ap1", "v=ap1;", "v=ap1 key=" + key.hex(), "v=ap1; key=1234",
                       "v=ap1; key=%s; key=%s" % (key.hex(), key.hex()), "\"v=ap1; key=" + key.hex()):
            with self.subTest(broken=broken):
                with self.assertRaises(ap.FormatError):
                    platform.parse_dns_txt_pin(broken)
        forged = bytearray(fp)
        forged[31] ^= 1
        with self.assertRaises(ap.VerificationFailedError):
            platform.parse_dns_txt_pin("v=ap1; key=%s; fp=%s" % (key.hex(), bytes(forged).hex()))

    def test_public_hostnames(self):
        for name in ("", "localhost", "127.0.0.1", "[::1]", "relay.local", "relay.example.test", "bad.invalid",
                     "relay.example", "relay.example.org:443", "a..b.example.org"):
            with self.subTest(name=name):
                self.assertFalse(platform.is_public_dns_hostname(name))
        self.assertTrue(platform.is_public_dns_hostname("Relay.Example.Org."))

    def test_doh_responses(self):
        key1, key2 = sample_key(0x10), sample_key(0x90)
        fqdn = "_ap.relay.example.org"
        found = platform.parse_doh_pin_response(
            ('{"Status":0,"AD":true,"Answer":[{"name":"_ap.relay.example.org","type":16,"data":"\\"v=spf1 -all\\""},'
             '{"name":"_ap.relay.example.org.","type":16,"data":"\\"v=ap1; \\" \\"key=%s\\""}]}' % key1.hex()).encode(), fqdn, "cloudflare-dns.com")
        self.assertEqual(found.status, "found")
        self.assertTrue(found.dnssec_authenticated)
        self.assertEqual(found.service_key, key1)
        self.assertEqual(found.fingerprint, service_fingerprint(key1))
        conflict = platform.parse_doh_pin_response(
            ('{"Status":0,"Answer":[{"name":"_ap.relay.example.org","type":16,"data":"v=ap1; key=%s"},'
             '{"name":"_ap.relay.example.org","type":16,"data":"v=ap1; key=%s"}]}'
             % (key1.hex(), key2.hex())).encode(), fqdn, "dns.google")
        self.assertEqual(conflict.status, "invalid_record")
        self.assertIsNone(conflict.service_key)
        self.assertEqual(platform.parse_doh_pin_response(b'{"Status":3}', fqdn, "x").status, "not_found")
        self.assertEqual(platform.parse_doh_pin_response(b'{"Status":2}', fqdn, "x").status, "unavailable")
        self.assertEqual(platform.parse_doh_pin_response(b"not json", fqdn, "x").status, "unavailable")
        truncated = ('{"Status":0,"TC":true,"Answer":[{"name":"%s","type":16,"data":"v=ap1; key=%s"}]}'
                     % (fqdn, key1.hex())).encode()
        self.assertEqual(platform.parse_doh_pin_response(truncated, fqdn, "x").status, "unavailable")
        foreign = ('{"Status":0,"Answer":[{"name":"_ap.evil.example.org","type":16,"data":"v=ap1; key=%s"}]}'
                   % key1.hex()).encode()
        self.assertEqual(platform.parse_doh_pin_response(foreign, fqdn, "x").status, "not_found")

    def test_lookup_skips_local_names_without_network(self):
        local = platform.lookup_dns_pin("Relay.Example.Test")
        self.assertEqual((local.status, local.fqdn, local.source), ("skipped_local", "_ap.relay.example.test", "local"))
        self.assertEqual(platform.lookup_dns_pin("127.0.0.1", {"connect_timeout_ms": 1000}).status, "skipped_local")

    def test_device_verify_dns_pin_refuses_tofu(self):
        with tempfile.TemporaryDirectory(prefix="ap-dns-device-") as profile:
            with ap.Device(profile, verify_dns_pin=True, log=False) as device:
                device.set_setting("relay", "127.0.0.1:9")
                with self.assertRaises(ap.ApError) as raised:
                    device.connect()
                self.assertEqual(raised.exception.name, "NotFound")
                status = device.status()
                self.assertEqual(status.dns_pin, "skipped_local")
                self.assertIsNone(status.service_pin)
                self.assertFalse(status.primary_pin_mismatch)
            with ap.Device(profile, log=False) as plain:
                self.assertIsNone(plain.status().dns_pin)
                self.assertEqual(plain.status().pin_source, "none")


if __name__ == "__main__":
    unittest.main()
