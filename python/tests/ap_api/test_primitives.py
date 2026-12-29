"""Primitiva pod protokolem ap v Pythonu: vektory RFC, shoda C++ = Python a zlate vektory.

@component ap-python-tests
@purpose Test ithaca.ap.primitives: Base32 (RFC 4648), Crockford, Base45 (RFC 9285), HMAC-SHA1 (RFC 2202), HMAC-SHA512 (RFC 4231), BLAKE2b (RFC 7693), SHA-256 po castech, Argon2id (RFC 9106), zapeceteni pro zarizeni a soukromy soubor; vysledky knihovny porovna s base64, hashlib a hmac Pythonu.
@depends ap-python
"""
from __future__ import annotations

import base64
import hashlib
import hmac
import os
import sys
import tempfile
import unittest

import ithaca.ap.core as core
from ithaca import ap
from ithaca.ap import primitives as p
from flow_relay import load_fixture

# Opsano skriptem z textu RFC 2202, kap. 3: (klic, data, HMAC-SHA1) v hex.
RFC2202_SHA1 = [
    ("0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
     "4869205468657265",
     "b617318655057264e28bc0b6fb378c8ef146be00"),
    ("4a656665",
     "7768617420646f2079612077616e7420666f72206e6f7468696e673f",
     "effcdf6ae5eb2fa2d27416d5f184df9c259a7c79"),
    ("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd",
     "125d7342b9ac11cd91a39af48aa17b4f63f175d3"),
    ("0102030405060708090a0b0c0d0e0f10111213141516171819",
     "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd",
     "4c9007f4026250c6bc8414f9bf50c86c2d7235da"),
    ("0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c",
     "546573742057697468205472756e636174696f6e",
     "4c1a03424b55e07fe7f27be1d58bb9324a9a5a04"),
    ("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a65204b6579202d2048617368204b6579204669727374",
     "aa4ae5e15272d00e95705637ce8a3b55ed402112"),
    ("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a65204b657920616e64204c6172676572205468616e204f6e6520426c6f636b2d53697a652044617461",
     "e8e99d0f45237d786d6bbaa7965c7808bbff1a91"),
]
# Opsano skriptem z textu RFC 4231, kap. 4.2 - 4.8: (klic, data, HMAC-SHA512); pripad 5 je zkraceny na 128 bitu.
RFC4231_SHA512 = [
    ("0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
     "4869205468657265",
     "87aa7cdea5ef619d4ff0b4241a1d6cb02379f4e2ce4ec2787ad0b30545e17cdedaa833b7d6b8a702038b274eaea3f4e4be9d914eeb61f1702e696c203a126854"),
    ("4a656665",
     "7768617420646f2079612077616e7420666f72206e6f7468696e673f",
     "164b7a7bfcf819e2e395fbe73b56e0a387bd64222e831fd610270cd7ea2505549758bf75c05a994a6d034f65f8f0e6fdcaeab1a34d4a6b4b636e070a38bce737"),
    ("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd",
     "fa73b0089d56a284efb0f0756c890be9b1b5dbdd8ee81a3655f83e33b2279d39bf3e848279a722c806b485a47e67c807b946a337bee8942674278859e13292fb"),
    ("0102030405060708090a0b0c0d0e0f10111213141516171819",
     "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd",
     "b0ba465637458c6990e5a8c5f61d4af7e576d97ff94b872de76f8050361ee3dba91ca5c11aa25eb4d679275cc5788063a5f19741120c4f2de2adebeb10a298dd"),
    ("0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c",
     "546573742057697468205472756e636174696f6e",
     "415fad6271580a531d4179bc891d87a6"),
    ("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a65204b6579202d2048617368204b6579204669727374",
     "80b24263c7c1a3ebb71493c1dd7be8b49b46d1f41b4aeec1121b013783f8f3526b56d037e05f2598bd0fd2215d6a1e5295e64f73f63f0aec8b915a985d786598"),
    ("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "5468697320697320612074657374207573696e672061206c6172676572207468616e20626c6f636b2d73697a65206b657920616e642061206c6172676572207468616e20626c6f636b2d73697a6520646174612e20546865206b6579206e6565647320746f20626520686173686564206265666f7265206265696e6720757365642062792074686520484d414320616c676f726974686d2e",
     "e37b6a775dc87dbaa4dfa9f96e5e3ffddebd71f8867289865df5a32d20cdc944b6022cac3c4982b10d5eeb55c3e4de15134676fb6de0446065c97440fa8c6a58"),
]


class EncodingTests(unittest.TestCase):
    def test_base32_rfc4648(self):
        for plain, encoded in [(b"", ""), (b"f", "MY======"), (b"fo", "MZXQ===="), (b"foo", "MZXW6==="),
                               (b"foob", "MZXW6YQ="), (b"fooba", "MZXW6YTB"), (b"foobar", "MZXW6YTBOI======")]:
            self.assertEqual(p.base32_encode(plain), encoded)
            self.assertEqual(p.base32_decode(encoded), plain)
            self.assertEqual(p.base32_encode(plain, padding=False), encoded.rstrip("="))
            self.assertEqual(p.base32_decode(encoded.rstrip("="), padding=False), plain)

    def test_base32_is_strict(self):
        for bad, padding in [("my======", True), ("MZ======", True), ("MY", True), ("MY======", False),
                             ("MYA=====", True), ("MY=A====", True)]:
            with self.assertRaises(ap.FormatError, msg=bad):
                p.base32_decode(bad, padding=padding)

    def test_crockford(self):
        self.assertEqual(p.crockford_encode(b"foobar"), "CSQPYRK1E8")
        self.assertEqual(p.crockford_decode("CSQPYRK1E8"), b"foobar")
        self.assertEqual(p.crockford_decode("csqp-yrkI-e8", human=True), b"foobar")
        for bad, human in [("csqpyrk1e8", False), ("CSQPYRK1EU", True), ("ZZ", False), ("Z", False)]:
            with self.assertRaises(ap.FormatError, msg=bad):
                p.crockford_decode(bad, human=human)

    def test_base45_rfc9285(self):
        for plain, encoded in [(b"AB", "BB8"), (b"Hello!!", "%69 VD92EX0"), (b"base-45", "UJCLQE7W581"),
                               (b"ietf!", "QED8WEX0")]:
            self.assertEqual(p.base45_encode(plain), encoded)
            self.assertEqual(p.base45_decode(encoded), plain)
        self.assertEqual(p.base45_decode("FGW"), b"\xff\xff")
        for bad in ["GGW", "bb8", "B", "BB"]:
            with self.assertRaises(ap.FormatError, msg=bad):
                p.base45_decode(bad)

    def test_matches_python_base64_on_random_bytes(self):
        alphabet = str.maketrans("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567", "0123456789ABCDEFGHJKMNPQRSTVWXYZ")
        for size in range(0, 40):
            value = os.urandom(size)
            reference = base64.b32encode(value).decode("ascii")
            self.assertEqual(p.base32_encode(value), reference)
            self.assertEqual(p.crockford_encode(value), reference.rstrip("=").translate(alphabet))
            self.assertEqual(p.base45_decode(p.base45_encode(value)), value)


class HashTests(unittest.TestCase):
    def test_hmac_sha1_rfc2202(self):
        for key, message, mac in RFC2202_SHA1:
            self.assertEqual(p.hmac_sha1(bytes.fromhex(key), bytes.fromhex(message)).hex(), mac)

    def test_hmac_sha512_rfc4231(self):
        for key, message, mac in RFC4231_SHA512:
            self.assertTrue(p.hmac_sha512(bytes.fromhex(key), bytes.fromhex(message)).hex().startswith(mac))

    def test_blake2b_rfc7693(self):
        self.assertEqual(p.blake2b(b"abc").hex(),
                         "ba80a53f981c4d0d6a2797b69f12f6e94c212f14685ac4b74b12bb6fdbffa2d1"
                         "7d87c5392aab792dc252d5de4533cc9518d38aa8dbf1925ab92386edd4009923")
        with self.assertRaises(ap.InvalidArgumentError):
            p.blake2b(b"abc", output_size=65)

    def test_hashes_match_python(self):
        for size in (0, 1, 127, 128, 129, 4000):
            message, key = os.urandom(size), os.urandom(32)
            self.assertEqual(p.hmac_sha1(key, message), hmac.new(key, message, hashlib.sha1).digest())
            self.assertEqual(p.hmac_sha512(key, message), hmac.new(key, message, hashlib.sha512).digest())
            self.assertEqual(p.blake2b(message, 32), hashlib.blake2b(message, digest_size=32).digest())
            self.assertEqual(p.blake2b(message, 64, key=key), hashlib.blake2b(message, key=key).digest())
            with p.Sha256Stream() as stream:
                for offset in range(0, size, 1000):
                    stream.update(message[offset:offset + 1000])
                self.assertEqual(stream.finish(), hashlib.sha256(message).digest())
                with self.assertRaises(ap.InvalidArgumentError):
                    stream.finish()
                stream.reset()
                stream.update(message)
                self.assertEqual(stream.finish(), hashlib.sha256(message).digest())

    def test_argon2id_rfc9106(self):
        tag = p.argon2id(b"\x01" * 32, b"\x02" * 16, memory_kib=32, iterations=3, parallelism=4, output_size=32,
                         secret=b"\x03" * 8, associated_data=b"\x04" * 12)
        self.assertEqual(tag.hex(), "0d640df58d78766c08c037a34a8b53c9d01ef0452d75b65eb52520e96b01e659")
        with self.assertRaises(ap.InvalidArgumentError):
            p.argon2id(b"pin", b"short", memory_kib=64, iterations=1, parallelism=1)


class GoldenVectorTests(unittest.TestCase):
    """Stejne vektory jako C++ test test_ap_secure_primitives_vectors (zdroj: tools/ap/ap_primitives.py)."""

    def test_primitives_json(self):
        document = load_fixture("primitives.json")
        for item in document["encodings"]:
            value = bytes.fromhex(item["bytes"])
            self.assertEqual(p.base32_encode(value), item["base32"])
            self.assertEqual(p.crockford_encode(value), item["crockford"])
            self.assertEqual(p.base45_encode(value), item["base45"])
        for item in document["hashes"]:
            message, key = bytes.fromhex(item["message"]), bytes.fromhex(item["key"])
            self.assertEqual(p.hmac_sha1(key, message).hex(), item["hmac_sha1"])
            self.assertEqual(p.hmac_sha512(key, message).hex(), item["hmac_sha512"])
            self.assertEqual(p.blake2b(message, 64, key=key + key).hex(), item["blake2b_keyed_64"])
        for item in document["argon2id"]:
            key = p.argon2id(bytes.fromhex(item["password"]), bytes.fromhex(item["salt"]),
                             memory_kib=item["memory_kib"], iterations=item["iterations"],
                             parallelism=item["parallelism"], output_size=item["output_size"])
            self.assertEqual(key.hex(), item["key"])

    def test_seal_to_device_json(self):
        document = load_fixture("seal-to-device.json")
        self.assertEqual(p.SEAL_TO_DEVICE_OVERHEAD_BYTES, document["overhead"])

        def keys_of(device):
            return core.DeviceKeys.from_serialized(bytes.fromhex(device["signing_private_scalar"]
                                                                 + device["key_agreement_private_scalar"]))

        recipient = keys_of(document["recipient"])
        associated_data = bytes.fromhex(document["associated_data"])
        for item in document["items"]:
            opened = p.open_from_device(recipient, bytes.fromhex(item["sealed"]), associated_data)
            self.assertEqual(opened.hex(), item["plaintext"])
        devices = {document["recipient"]["name"]: recipient, document["other_device"]["name"]: keys_of(
            document["other_device"])}
        for item in document["negative"]:
            with self.assertRaises((ap.VerificationFailedError, ap.FormatError), msg=item["description"]):
                p.open_from_device(devices[item["recipient"]], bytes.fromhex(item["sealed"]),
                                   bytes.fromhex(item["associated_data"]))

    def test_verify_key_agreement_signature_before_seal(self):
        user_id = "u_0123456789abcdef0123456789abcdef"
        info = core.DeviceKeys.generate().describe_for_account("ap", user_id)
        p.verify_key_agreement_signature_for_account(info.signing_key, info.key_agreement_key, "ap", user_id,
                                                     info.key_agreement_signature)
        broken = bytes([info.key_agreement_signature[0] ^ 1]) + info.key_agreement_signature[1:]
        with self.assertRaises(ap.VerificationFailedError):
            p.verify_key_agreement_signature_for_account(info.signing_key, info.key_agreement_key, "ap", user_id, broken)
        other = core.DeviceKeys.generate().describe_for_account("ap", user_id)
        with self.assertRaises(ap.VerificationFailedError):
            p.verify_key_agreement_signature_for_account(info.signing_key, other.key_agreement_key, "ap", user_id,
                                                         info.key_agreement_signature)
        with self.assertRaises(ap.InvalidArgumentError):
            p.verify_key_agreement_signature_for_account(info.signing_key[:64], info.key_agreement_key, "ap", user_id,
                                                         info.key_agreement_signature)
        # Zastarale overeni bez uctu (ap-ka/1) neprijme nic, ani platny podpis pro ucet.
        with self.assertRaises(ap.VerificationFailedError):
            p.verify_key_agreement_signature(info.signing_key, info.key_agreement_key, info.key_agreement_signature)

    def test_key_agreement_signature_account_json(self):
        document = load_fixture("key-agreement-signature-account.json")
        for item in document["signatures"]:
            device = item["device"]
            keys = core.DeviceKeys.from_serialized(bytes.fromhex(device["signing_private_scalar"]
                                                                 + device["key_agreement_private_scalar"]))
            info = keys.describe_for_account(item["realm"], item["user_id"])
            self.assertEqual(info.key_agreement_signature.hex(), item["key_agreement_signature"])
            p.verify_key_agreement_signature_for_account(info.signing_key, info.key_agreement_key, item["realm"],
                                                         item["user_id"], info.key_agreement_signature)
        for item in document["negative"]:
            with self.assertRaises(ap.VerificationFailedError, msg=item["description"]):
                p.verify_key_agreement_signature_for_account(
                    bytes.fromhex(item["signing_key"]), bytes.fromhex(item["key_agreement_key"]), item["realm"],
                    item["user_id"], bytes.fromhex(item["key_agreement_signature"]))
        with self.assertRaises(ap.InvalidArgumentError):
            core.DeviceKeys.generate().describe_for_account("Ap", "u_" + "0" * 32)

    def test_add_account_signature_json(self):
        d = load_fixture("add-account-signature.json")
        binding = [bytes.fromhex(d[k]) for k in ("pairing_id", "nonce_a", "nonce_b", "signing_key", "key_agreement_key")]
        user_public_key = bytes.fromhex(d["user_public_key"])
        signature = p.sign_add_account(bytes.fromhex(d["user_private_scalar"]), *binding, d["realm"], d["user_id"])
        self.assertEqual(signature.hex(), d["signature"])
        p.verify_add_account(user_public_key, *binding, d["realm"], d["user_id"], signature)
        for item in d["negative"]:
            with self.assertRaises(ap.VerificationFailedError, msg=item["description"]):
                p.verify_add_account(user_public_key, *binding, item["realm"], item["user_id"],
                                     bytes.fromhex(item["signature"]))
        with self.assertRaises(ap.InvalidArgumentError):
            p.verify_add_account(user_public_key, binding[0][:15], *binding[1:], d["realm"], d["user_id"], signature)

    def test_seal_round_trip_sizes(self):
        keys = core.DeviceKeys.generate()
        info = keys.describe()
        for size in (0, 1, 32768 - p.SEAL_TO_DEVICE_OVERHEAD_BYTES):
            plaintext = os.urandom(size)
            sealed = p.seal_to_device(plaintext, b"aad", info.device_id, info.key_agreement_key)
            self.assertEqual(len(sealed), size + p.SEAL_TO_DEVICE_OVERHEAD_BYTES)
            self.assertEqual(p.open_from_device(keys, sealed, b"aad"), plaintext)
            with self.assertRaises(ap.VerificationFailedError):
                p.open_from_device(keys, sealed, b"other")


class PrivateFileTests(unittest.TestCase):
    def test_read_and_shred(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "key.bin")
            with open(os.open(path, os.O_WRONLY | os.O_CREAT, 0o600), "wb") as handle:
                handle.write(b"secret")
            os.chmod(path, 0o600)
            if sys.platform != "win32":
                self.assertEqual(p.read_private_file(path, 64), b"secret")
                with self.assertRaises(ap.FormatError):
                    p.read_private_file(path, 5)
                os.chmod(path, 0o644)
                with self.assertRaises(ap.ApError) as caught:
                    p.read_private_file(path, 64)
                self.assertEqual(caught.exception.code, 3)
                link = os.path.join(folder, "link.bin")
                os.symlink(path, link)
                with self.assertRaises(ap.ApError) as caught:
                    p.shred_file(link)
                self.assertEqual(caught.exception.code, 3)
                self.assertTrue(os.path.exists(path))
            p.shred_file(path)
            self.assertFalse(os.path.exists(path))
            with self.assertRaises(ap.ApError) as caught:
                p.read_private_file(path, 64)
            self.assertEqual(caught.exception.code, 2)


class SameDeviceNameTests(unittest.TestCase):
    """Pravidlo shody jmen zarizeni (od 10600); stejne vektory jako C++ test_device_list a test_ap_c."""

    def test_vectors_match_cpp(self):
        vectors = [("Office-PC", "office-pc", True), ("\u010cte\u010dka", "\u010dTE\u010cKA", True),
                   ("\u0178", "\u00ff", True), ("PC", "PC", True), ("PC", "PC2", False),
                   ("Stra\u00dfe", "STRASSE", False), ("\u03a9", "\u03c9", False)]
        for a, b, same in vectors:
            with self.subTest(a=a, b=b):
                self.assertEqual(core.same_device_name(a, b), same)

    def test_text_only(self):
        with self.assertRaises(TypeError):
            core.same_device_name(b"PC", "PC")   # bajty nejsou text (neplatne UTF-8 se z Pythonu predat neda)


class Pbkdf2Tests(unittest.TestCase):
    """PBKDF2-HMAC-SHA256 a PBKDF2-HMAC-SHA512 (od 11400) porovnane proti hashlib.pbkdf2_hmac."""

    def test_matches_hashlib(self):
        vectors = [
            (b"password", b"salt", 1, 32),
            (b"password", b"salt", 2, 32),
            (b"password", b"salt", 4096, 32),
            (b"passwordPASSWORDpassword", b"saltSALTsaltSALTsaltSALTsaltSALTsalt", 4096, 40),
            (b"pass\x00word", b"sa\x00lt", 100, 16),
            (b"", b"", 1, 32),
            (b"password", b"salt", 10, 64),
        ]
        for pwd, salt, iters, dklen in vectors:
            self.assertEqual(
                p.pbkdf2_hmac_sha256(pwd, salt, iters, dklen),
                hashlib.pbkdf2_hmac("sha256", pwd, salt, iters, dklen),
            )
            self.assertEqual(
                p.pbkdf2_hmac_sha512(pwd, salt, iters, dklen),
                hashlib.pbkdf2_hmac("sha512", pwd, salt, iters, dklen),
            )
        # Re-export na ithaca.ap.
        self.assertEqual(
            ap.pbkdf2_hmac_sha256(b"password", b"salt", 1, 32),
            hashlib.pbkdf2_hmac("sha256", b"password", b"salt", 1, 32),
        )
        self.assertEqual(
            ap.pbkdf2_hmac_sha512(b"password", b"salt", 1, 64),
            hashlib.pbkdf2_hmac("sha512", b"password", b"salt", 1, 64),
        )

    def test_invalid_arguments(self):
        for fn in (p.pbkdf2_hmac_sha256, p.pbkdf2_hmac_sha512):
            with self.assertRaises(ap.InvalidArgumentError):
                fn(b"p", b"s", 0, 32)
            with self.assertRaises(ap.InvalidArgumentError):
                fn(b"p", b"s", 10_000_001, 32)
            with self.assertRaises(ap.InvalidArgumentError):
                fn(b"p", b"s", 1, 0)
            with self.assertRaises(ap.InvalidArgumentError):
                fn(b"p", b"s", 1, 1025)


if __name__ == "__main__":
    unittest.main()
