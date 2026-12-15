"""Zlate vektory osobni pozvanky do kontaktu (kod, klice, boxy, balik, kod bezpecnosti).

@component tools
@purpose Nezavisle (knihovna cryptography) spocita kod pozvanky, klice K_a a K_b, boxy, balik CBOR a kod bezpecnosti dvojice pro tests/fixtures/ap/contact-invite.json.
@depends -

Format: include/ithaca/ap/identity/contact_invite.h a docs/protocols/ap-messages.md, kap. 8. Knihovna zna
jen genericky `label` (cast `info` HKDF); vektory pouzivaji label `demo`.
"""

import hashlib

from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from cryptography.hazmat.primitives.kdf.hkdf import HKDF

import ap_cbor as cbor
import ap_formats as fmt

ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"
LABEL = "demo"
CODE_CHARS = 41


def checksum(handle, secret):
    """Prvnich 10 bitu SHA-256("invite-code/1" || 0x00 || h || k)."""
    digest = hashlib.sha256(b"invite-code/1\x00" + handle + secret).digest()
    return (digest[0] << 2) | (digest[1] >> 6)


def code_bits(handle, secret):
    value = int.from_bytes(handle + secret, "big") << 10 | checksum(handle, secret)
    return value << 3          # 205 bitu, nadbytecne tri jsou nulove


def format_code(handle, secret):
    value = code_bits(handle, secret)
    chars = [ALPHABET[(value >> (5 * (CODE_CHARS - 1 - index))) & 31] for index in range(CODE_CHARS)]
    return "-".join("".join(chars[index:index + 4]) for index in range(0, CODE_CHARS, 4))


def parse_code(text):
    """Referencni rozbor: vraci (handle, secret), nebo None."""
    digits = []
    for char in text:
        if char in "- \t\r\n":
            continue
        char = char.upper()
        char = {"O": "0", "I": "1", "L": "1"}.get(char, char)
        if char not in ALPHABET:
            return None
        digits.append(ALPHABET.index(char))
    if len(digits) != CODE_CHARS:
        return None
    value = 0
    for digit in digits:
        value = value << 5 | digit
    if value & 7:
        return None
    value >>= 3
    given = value & 1023
    raw = (value >> 10).to_bytes(24, "big")
    handle, secret = raw[:8], raw[8:]
    return (handle, secret) if checksum(handle, secret) == given else None


def direction_key(direction, handle, secret, box_a=None):
    info = (LABEL + "-invite-" + direction + "/1").encode("ascii") + handle
    if box_a is not None:
        info += hashlib.sha256(box_a).digest()
    return HKDF(algorithm=hashes.SHA256(), length=32, salt=bytes(32), info=info).derive(secret)


def seal(key, nonce, bundle):
    return nonce + AESGCM(key).encrypt(nonce, bundle, b"")


def bundle_cbor(user_public_key, signed_list, name):
    return cbor.encode({"v": 1, "user_public_key": user_public_key, "signed_device_list": signed_list, "name": name})


def security_code(first, second):
    low, high = sorted([first, second])
    return low[:16] + high[:16]


def build(w, seed):
    """Dokument contact-invite.json. `seed(label)` = pevne seminko ze generate.py."""
    handle, secret = seed("invite handle")[:8], seed("invite secret")[:16]
    nonce_a, nonce_b = seed("invite nonce a")[:12], seed("invite nonce b")[:12]
    signed_a = w.signed2
    signed_b = w.signed3
    other_private, _ = None, None
    user_b = fmt.p256_public_bytes(w.other_user_private)
    bundle_a = bundle_cbor(w.user_public_key, signed_a, "Jana")
    bundle_b = bundle_cbor(user_b, signed_b, "Tomáš")
    key_a = direction_key("a", handle, secret)
    box_a = seal(key_a, nonce_a, bundle_a)
    key_b = direction_key("b", handle, secret, box_a)
    box_b = seal(key_b, nonce_b, bundle_b)
    fp_a = fmt.fingerprint(fmt.ROLE_USER, w.user_public_key)
    fp_b = fmt.fingerprint(fmt.ROLE_USER, user_b)
    code = security_code(fp_a, fp_b)
    text = format_code(handle, secret)
    assert parse_code(text) == (handle, secret)
    bad_checksum = list(text)
    bad_checksum[0] = ALPHABET[(ALPHABET.index(bad_checksum[0]) + 1) % 32]
    padded = (code_bits(handle, secret) | 1)          # jeden z nadbytecnych bitu nastaven
    padded_chars = "".join(ALPHABET[(padded >> (5 * (CODE_CHARS - 1 - index))) & 31] for index in range(CODE_CHARS))
    return {
        "description": "Osobni pozvanka do kontaktu: kod, klice K_a a K_b, boxy, balik a kod bezpecnosti dvojice "
                       "(include/ithaca/ap/identity/contact_invite.h). Label `demo`.",
        "fields": {
            "handle": "uchyt h, 8 B (hex)", "secret": "tajemstvi k, 16 B (hex)",
            "code": "kod: 41 znaku Crockford base32 po 4 oddelenych pomlckou", "compact": "kod bez pomlcek a malymi pismeny",
            "checksum": "kontrolni soucet c, 10 bitu: prvnich 10 bitu SHA-256(\"invite-code/1\" || 0x00 || h || k)",
            "key_a": "K_a = HKDF-SHA256(salt = 32 x 0, ikm = k, info = label || \"-invite-a/1\" || h)",
            "key_b": "K_b = HKDF-SHA256(salt = 32 x 0, ikm = k, info = label || \"-invite-b/1\" || h || SHA-256(box_a))",
            "box_a / box_b": "nonce 12 B || AES-256-GCM(K, nonce, aad = \"\", bundle) vcetne znacky",
            "bundle_a / bundle_b": "deterministicke CBOR {v, user_public_key, signed_device_list, name}",
            "security_code": "min(fpA, fpB)[0..16] || max(fpA, fpB)[0..16]; fp = otisk uzivatelskeho klice",
        },
        "label": LABEL,
        "handle": handle.hex(), "secret": secret.hex(), "code": text,
        "compact": text.replace("-", "").lower(),
        "checksum": checksum(handle, secret),
        "invalid_codes": [
            {"description": "preklep v prvnim znaku (neshodny kontrolni soucet)", "code": "".join(bad_checksum)},
            {"description": "nenulovy nadbytecny bit", "code": "".join(padded_chars)},
            {"description": "kratky kod", "code": text[:-1]},
            {"description": "znak mimo abecedu (U)", "code": "U" + text[1:]},
            {"description": "prazdny text", "code": ""},
        ],
        "key_a": key_a.hex(), "key_b": key_b.hex(),
        "nonce_a": nonce_a.hex(), "nonce_b": nonce_b.hex(),
        "bundle_a": {"user_public_key": w.user_public_key.hex(), "signed_device_list": signed_a.hex(),
                     "name": "Jana", "cbor": bundle_a.hex()},
        "bundle_b": {"user_public_key": user_b.hex(), "signed_device_list": signed_b.hex(),
                     "name": "Tomáš", "cbor": bundle_b.hex()},
        "box_a": box_a.hex(), "box_b": box_b.hex(),
        "invalid_bundles": [
            {"description": "neznamy klic", "cbor": cbor.encode(
                {"v": 1, "user_public_key": w.user_public_key, "signed_device_list": signed_a, "name": "Jana",
                 "created_at": 1}).hex()},
            {"description": "verze 2", "cbor": cbor.encode(
                {"v": 2, "user_public_key": w.user_public_key, "signed_device_list": signed_a, "name": "Jana"}).hex()},
            {"description": "klic neni bod krivky", "cbor": cbor.encode(
                {"v": 1, "user_public_key": b"\x04" + bytes(64), "signed_device_list": signed_a, "name": "Jana"}).hex()},
            {"description": "prazdne jmeno", "cbor": cbor.encode(
                {"v": 1, "user_public_key": w.user_public_key, "signed_device_list": signed_a, "name": ""}).hex()},
            {"description": "jmeno s ridicim znakem", "cbor": cbor.encode(
                {"v": 1, "user_public_key": w.user_public_key, "signed_device_list": signed_a, "name": "a\nb"}).hex()},
            {"description": "jmeno pres 64 B", "cbor": cbor.encode(
                {"v": 1, "user_public_key": w.user_public_key, "signed_device_list": signed_a, "name": "x" * 65}).hex()},
            {"description": "nekanonicke poradi klicu", "cbor": (b"\xa4\x64name\x64Jana\x61v\x01"
                                                                  + cbor.encode("user_public_key")
                                                                  + cbor.encode(w.user_public_key)
                                                                  + cbor.encode("signed_device_list")
                                                                  + cbor.encode(signed_a)).hex()},
        ],
        "fingerprint_a": fp_a.hex(), "fingerprint_b": fp_b.hex(),
        "security_code": code.hex(),
        "security_code_display": fmt.fingerprint_display(code),
    }
