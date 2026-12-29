"""Formaty vrstev L2 a L4 protokolu ap pro referencni generator vektoru.

@component tools
@purpose Otisky, podpisy s kontextem, obaleni tajemstvi, seznam zarizeni a zprava logu podle docs/protocols/ap-*.md.
@depends -
"""

import hashlib

from cryptography.exceptions import InvalidSignature, InvalidTag
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature, encode_dss_signature
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from cryptography.hazmat.primitives.kdf.hkdf import HKDF

import ap_cbor

P256_ORDER = 0xFFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551

ROLE_DEVICE = b"ap-device/1"
ROLE_USER = b"ap-user/1"
ROLE_SERVICE = b"ap-service/1"
CONTEXT_PAIR = b"ap-pair/1"
CONTEXT_RELAY = b"ap/1 relay"
CONTEXT_E2E = b"ap/1 e2e"
CONTEXT_KEY_AGREEMENT = b"ap-ka/1"
CONTEXT_KEY_AGREEMENT_ACCOUNT = b"ap-ka/2"
CONTEXT_ADD_ACCOUNT = b"ap-add-account/1"
CONTEXT_LIST = b"ap-list/1"
CONTEXT_WRAP = b"ap-wrap/1"
CONTEXT_SEAL = b"ap-seal/1"
SEAL_VERSION = 1
SEAL_OVERHEAD = 1 + 65 + 16

PROTOCOL_VERSION = 1
MAXIMUM_FRAME_PLAINTEXT = 65519
REKEY_INTERVAL = 65536
MAXIMUM_DEVICES = 64
MAXIMUM_TIMESTAMP = (1 << 40) - 1  # schema `timestamp`
ZERO_HASH = bytes(32)


def sha256(data):
    return hashlib.sha256(data).digest()


# --- klice P-256 -------------------------------------------------------------------------------

def p256_private(scalar):
    return ec.derive_private_key(scalar, ec.SECP256R1())


def p256_public_bytes(private):
    """Verejny klic v nekomprimovanem tvaru SEC1 (65 B: 0x04, X, Y)."""
    return private.public_key().public_bytes(
        serialization.Encoding.X962, serialization.PublicFormat.UncompressedPoint)


def p256_load_public(data):
    """Vrati klic, nebo None, kdyz bajty nejsou platny nekomprimovany bod krivky."""
    if len(data) != 65 or data[0] != 0x04:
        return None
    try:
        return ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), bytes(data))
    except ValueError:
        return None


def ecdsa_sign(private, message):
    """ECDSA P-256 se SHA-256, deterministicky (RFC 6979), vystup r || s (64 B), kanonicky Low-S."""
    der = private.sign(message, ec.ECDSA(hashes.SHA256(), deterministic_signing=True))
    r, s = decode_dss_signature(der)
    if s > P256_ORDER // 2:
        s = P256_ORDER - s
    return r.to_bytes(32, "big") + s.to_bytes(32, "big")


def ecdsa_verify(public_bytes, message, signature):
    public = p256_load_public(public_bytes)
    if public is None or len(signature) != 64:
        return False
    r = int.from_bytes(signature[:32], "big")
    s = int.from_bytes(signature[32:], "big")
    if not (0 < r < P256_ORDER and 0 < s < P256_ORDER):
        return False
    try:
        public.verify(encode_dss_signature(r, s), message, ec.ECDSA(hashes.SHA256()))
        return True
    except InvalidSignature:
        return False


# --- otisky ------------------------------------------------------------------------------------

def fingerprint(role, key):
    return sha256(role + b"\x00" + key)


def fingerprint_display(digest):
    """64 hex znaku velkymi pismeny, 16 skupin po 4, 4 radky po 4 skupinach."""
    text = digest.hex().upper()
    groups = [text[i:i + 4] for i in range(0, 64, 4)]
    return "\n".join(" ".join(groups[i:i + 4]) for i in range(0, 16, 4))


def fingerprint_short(digest):
    text = digest.hex().upper()
    return text[:4] + "…" + text[-4:]


def pairing_code(signing_key, user_public_key):
    return sha256(CONTEXT_PAIR + b"\x00" + signing_key + user_public_key)


# --- parovaci kod se zavazkem (SAS) a QR (ap-messages.md, kap. 5.1) -----------------------------

def pairing_commit(signing_key, key_agreement_key, nonce_b):
    return sha256(b"ap-pair-commit/1" + signing_key + key_agreement_key + nonce_b)


def pairing_sas_digest(pairing_id, signing_key, key_agreement_key, user_public_key, nonce_a, nonce_b):
    return sha256(b"ap-pair-sas/1" + pairing_id + signing_key + key_agreement_key + user_public_key + nonce_a + nonce_b)


def pairing_sas_from_digest(digest):
    return "%06d" % (int.from_bytes(digest[:8], "big") % 1000000)


def pairing_qr_tag(pairing_id, signing_key, key_agreement_key, user_public_key, commit):
    return sha256(b"ap-pair-qr/1" + pairing_id + signing_key + key_agreement_key + user_public_key + commit)


def pairing_qr_text(pairing_id, tag):
    return "AP-PAIR:1:" + pairing_id.hex().upper() + ":" + tag.hex().upper()


# --- podpisy s kontextem -----------------------------------------------------------------------

def handshake_signature_input(context, role, handshake_hash):
    return context + b"\x00" + role + b"\x00" + handshake_hash


def key_agreement_signature_input(device_id, key_agreement_key):
    return CONTEXT_KEY_AGREEMENT + device_id + key_agreement_key


def key_agreement_signature_input_for_account(device_id, key_agreement_key, realm, user_id):
    """ap-ka/2: dohodovy klic vazany na ucet (realm, user_id); L(x) = delka 2 B big-endian + bajty.

    Referencni vystup pro generator vektoru: NEOVERUJE tvar realm a user_id ani delky klicu (to dela
    knihovna; zaporne vektory tak jde vyrobit i z neplatnych vstupu)."""
    return (CONTEXT_KEY_AGREEMENT_ACCOUNT + device_id + key_agreement_key
            + _prefixed(realm.encode("ascii")) + _prefixed(user_id.encode("ascii")))


def add_account_signature_input(pairing_id, nonce_a, nonce_b, signing_key, key_agreement_key, realm, user_id):
    """ap-add-account/1: ucet pro nove zarizeni B, podepisuje uzivatelsky klic (zarizeni A po SAS).

    Referencni vystup pro generator vektoru: NEOVERUJE tvar realm a user_id ani delky (to dela knihovna)."""
    return (CONTEXT_ADD_ACCOUNT + pairing_id + nonce_a + nonce_b + signing_key + key_agreement_key
            + _prefixed(realm.encode("ascii")) + _prefixed(user_id.encode("ascii")))


def e2e_prologue(initiator_device_id, responder_device_id, application=""):
    app_bytes = application.encode("utf-8") if isinstance(application, str) else application
    return (CONTEXT_E2E + b"\x00" + initiator_device_id + responder_device_id
            + b"\x00" + len(app_bytes).to_bytes(2, "big") + app_bytes)


def frame(ciphertext):
    """Ramec na drate: delka 2 bajty big-endian a zprava Noise."""
    return len(ciphertext).to_bytes(2, "big") + ciphertext


def auth_frame(signing_key, signature, protocol_versions):
    return ap_cbor.encode({
        "signing_key": signing_key, "signature": signature, "protocol_versions": protocol_versions})


def verify_auth_frame(plaintext, context, peer_role, handshake_hash, own_signing_key,
                      own_protocol_versions, expected_peer_device_id=None):
    """Kontroly overovaciho ramce v poradi z ap-protocol.md. Vraci (verdikt, device_id protejsku)."""
    try:
        value = ap_cbor.decode(plaintext)
    except ap_cbor.CborError:
        return "auth_frame_invalid", None
    if not isinstance(value, dict) or set(value) != {"signing_key", "signature", "protocol_versions"}:
        return "auth_frame_invalid", None
    signing_key, signature, versions = value["signing_key"], value["signature"], value["protocol_versions"]
    if not isinstance(signing_key, bytes) or p256_load_public(signing_key) is None:
        return "auth_frame_invalid", None
    if not isinstance(signature, bytes) or len(signature) != 64:
        return "auth_frame_invalid", None
    if not isinstance(versions, list) or not 1 <= len(versions) <= 8:
        return "auth_frame_invalid", None
    if any(isinstance(v, bool) or not isinstance(v, int) or not 1 <= v <= 65535 for v in versions):
        return "auth_frame_invalid", None
    if any(a >= b for a, b in zip(versions, versions[1:])):
        return "auth_frame_invalid", None
    if signing_key == own_signing_key:
        return "peer_is_self", None
    peer_device_id = fingerprint(ROLE_DEVICE, signing_key)
    if expected_peer_device_id is not None and peer_device_id != expected_peer_device_id:
        return "peer_mismatch", None
    if not ecdsa_verify(signing_key, handshake_signature_input(context, peer_role, handshake_hash), signature):
        return "signature_invalid", None
    common = set(versions) & set(own_protocol_versions)
    if not common or max(common) != PROTOCOL_VERSION:
        return "version_mismatch", None
    return "ok", peer_device_id


# --- obaleni tajemstvi -------------------------------------------------------------------------

def _prefixed(data):
    return len(data).to_bytes(2, "big") + data


def wrap_info(user_id, recipient_device_id, purpose, ephemeral_public_key, key_agreement_key):
    return (CONTEXT_WRAP + _prefixed(user_id.encode("ascii")) + _prefixed(recipient_device_id)
            + _prefixed(purpose.encode("ascii")) + _prefixed(ephemeral_public_key)
            + _prefixed(key_agreement_key))


def _wrap_key(shared_secret, info):
    return HKDF(algorithm=hashes.SHA256(), length=32, salt=None, info=info).derive(shared_secret)


def wrap_secret(secret, user_id, recipient_device_id, purpose, key_agreement_key, ephemeral_private):
    """Vraci (vystup, mezivysledky). Vystup = efemerni verejny klic (65) || sifrovy text || znacka (16)."""
    ephemeral_public_key = p256_public_bytes(ephemeral_private)
    shared_secret = ephemeral_private.exchange(ec.ECDH(), p256_load_public(key_agreement_key))
    info = wrap_info(user_id, recipient_device_id, purpose, ephemeral_public_key, key_agreement_key)
    key = _wrap_key(shared_secret, info)
    sealed = AESGCM(key).encrypt(bytes(12), secret, b"")
    return ephemeral_public_key + sealed, {"shared_secret": shared_secret, "info": info, "key": key}


def unwrap_secret(wrapped, user_id, recipient_device_id, purpose, key_agreement_private):
    """Vraci tajemstvi, nebo None, kdyz obal nejde otevrit."""
    if len(wrapped) < 65 + 16:
        return None
    ephemeral_public = p256_load_public(wrapped[:65])
    if ephemeral_public is None:
        return None
    shared_secret = key_agreement_private.exchange(ec.ECDH(), ephemeral_public)
    info = wrap_info(user_id, recipient_device_id, purpose, wrapped[:65], p256_public_bytes(key_agreement_private))
    try:
        return AESGCM(_wrap_key(shared_secret, info)).decrypt(bytes(12), wrapped[65:], b"")
    except InvalidTag:
        return None



# --- zapeceteni pro zarizeni (ap-protocol.md, kap. 8.1) --------------------------------------------

def seal_info(recipient_device_id, ephemeral_public_key, key_agreement_key):
    return (CONTEXT_SEAL + _prefixed(recipient_device_id) + _prefixed(ephemeral_public_key)
            + _prefixed(key_agreement_key))


def seal_to_device(plaintext, associated_data, recipient_device_id, key_agreement_key, ephemeral_private):
    """Vraci (vystup, mezivysledky). Vystup = 0x01 || E (65) || sifrovy text || znacka (16)."""
    ephemeral_public_key = p256_public_bytes(ephemeral_private)
    shared_secret = ephemeral_private.exchange(ec.ECDH(), p256_load_public(key_agreement_key))
    info = seal_info(recipient_device_id, ephemeral_public_key, key_agreement_key)
    key = _wrap_key(shared_secret, info)
    sealed = AESGCM(key).encrypt(bytes(12), plaintext, associated_data)
    output = bytes([SEAL_VERSION]) + ephemeral_public_key + sealed
    assert len(output) == len(plaintext) + SEAL_OVERHEAD
    return output, {"shared_secret": shared_secret, "info": info, "key": key}


def open_from_device(sealed, associated_data, recipient_device_id, key_agreement_private):
    """Vraci otevrena data, nebo None, kdyz zapeceteni nejde otevrit."""
    if len(sealed) < SEAL_OVERHEAD or sealed[0] != SEAL_VERSION:
        return None
    ephemeral_public_key = sealed[1:66]
    ephemeral_public = p256_load_public(ephemeral_public_key)
    if ephemeral_public is None:
        return None
    shared_secret = key_agreement_private.exchange(ec.ECDH(), ephemeral_public)
    info = seal_info(recipient_device_id, ephemeral_public_key, p256_public_bytes(key_agreement_private))
    try:
        return AESGCM(_wrap_key(shared_secret, info)).decrypt(bytes(12), sealed[66:], associated_data)
    except InvalidTag:
        return None

# --- seznam zarizeni ---------------------------------------------------------------------------

LIST_KEYS = {"version", "previous_list_hash", "user_id", "realm", "issued_at", "devices"}
DEVICE_KEYS = {"device_id", "name", "device_class", "signing_key", "key_agreement_key",
               "key_agreement_signature", "added_at"}


def device_entry(name, device_class, signing_private, key_agreement_private, added_at, realm, user_id):
    """Zaznam zarizeni pro seznam uctu (realm, user_id): podpis dohodoveho klice je ap-ka/2 pro tento ucet."""
    signing_key = p256_public_bytes(signing_private)
    key_agreement_key = p256_public_bytes(key_agreement_private)
    device_id = fingerprint(ROLE_DEVICE, signing_key)
    return {
        "device_id": device_id, "name": name, "device_class": device_class,
        "signing_key": signing_key, "key_agreement_key": key_agreement_key,
        "key_agreement_signature": ecdsa_sign(
            signing_private, key_agreement_signature_input_for_account(device_id, key_agreement_key, realm, user_id)),
        "added_at": added_at,
    }


def list_bytes(version, previous_list_hash, user_id, realm, issued_at, devices):
    return ap_cbor.encode({
        "version": version, "previous_list_hash": previous_list_hash, "user_id": user_id,
        "realm": realm, "issued_at": issued_at,
        "devices": sorted(devices, key=lambda device: device["device_id"]),
    })


def list_signature_input(encoded_list):
    return CONTEXT_LIST + encoded_list


def signed_list(encoded_list, user_private):
    """Obal [list_bytes, signature]."""
    return ap_cbor.encode([encoded_list, ecdsa_sign(user_private, list_signature_input(encoded_list))])


def _is_uint(value, maximum=(1 << 64) - 1):
    return isinstance(value, int) and not isinstance(value, bool) and 0 <= value <= maximum


def _valid_name(value):
    if not isinstance(value, str) or not 1 <= len(value.encode("utf-8")) <= 64:
        return False
    return all(ord(char) >= 0x20 and ord(char) != 0x7F for char in value)


def _valid_user_id(value):
    return (isinstance(value, str) and len(value) == 34 and value.startswith("u_")
            and all(char in "0123456789abcdef" for char in value[2:]))


def _valid_realm(value):
    return (isinstance(value, str) and 1 <= len(value) <= 32 and value[0] in "abcdefghijklmnopqrstuvwxyz"
            and all(char in "abcdefghijklmnopqrstuvwxyz0123456789-" for char in value))


def parse_list(encoded_list):
    """Prisne dekoduje a zkontroluje list_bytes; vraci mapu, nebo None (verdikt invalid)."""
    try:
        value = ap_cbor.decode(encoded_list)
    except ap_cbor.CborError:
        return None
    if not isinstance(value, dict) or set(value) != LIST_KEYS:
        return None
    if not _is_uint(value["version"], (1 << 32) - 1) or value["version"] < 1 \
            or not _is_uint(value["issued_at"], MAXIMUM_TIMESTAMP):
        return None
    previous = value["previous_list_hash"]
    if not isinstance(previous, bytes) or len(previous) != 32:
        return None
    # Verze 1 ma 32 nul a jen ona.
    if (value["version"] == 1) != (previous == ZERO_HASH):
        return None
    if not _valid_user_id(value["user_id"]) or not _valid_realm(value["realm"]):
        return None
    devices = value["devices"]
    if not isinstance(devices, list) or not 1 <= len(devices) <= MAXIMUM_DEVICES:
        return None
    previous_id = None
    for device in devices:
        if not isinstance(device, dict) or set(device) != DEVICE_KEYS:
            return None
        device_id, signing_key, agreement_key = device["device_id"], device["signing_key"], device["key_agreement_key"]
        if not all(isinstance(item, bytes) for item in (device_id, signing_key, agreement_key)):
            return None
        if p256_load_public(signing_key) is None or p256_load_public(agreement_key) is None:
            return None
        if device_id != fingerprint(ROLE_DEVICE, signing_key):
            return None
        if previous_id is not None and device_id <= previous_id:
            return None
        previous_id = device_id
        if not _valid_name(device["name"]) or device["device_class"] not in ("computer", "phone"):
            return None
        if not _is_uint(device["added_at"], MAXIMUM_TIMESTAMP):
            return None
        # ap-ka/2: podpis plati jen pro ucet seznamu (zaznam ciziho uctu = invalid).
        signature = device["key_agreement_signature"]
        if not isinstance(signature, bytes) or not ecdsa_verify(
                signing_key, key_agreement_signature_input_for_account(device_id, agreement_key, value["realm"],
                                                                       value["user_id"]), signature):
            return None
    return value


def accept_list(envelope, user_public_key, user_id, realm, current_list_bytes):
    """Pravidla prijeti seznamu (ap-registry.md). Vraci verdikt.

    accepted | unchanged | invalid | bad_signature | wrong_account | older | fork | broken_chain
    """
    try:
        value = ap_cbor.decode(envelope)
    except ap_cbor.CborError:
        return "invalid"
    if not isinstance(value, list) or len(value) != 2:
        return "invalid"
    encoded_list, signature = value
    if not isinstance(encoded_list, bytes) or not isinstance(signature, bytes) or len(signature) != 64:
        return "invalid"
    if not ecdsa_verify(user_public_key, list_signature_input(encoded_list), signature):
        return "bad_signature"
    new = parse_list(encoded_list)
    if new is None:
        return "invalid"
    if new["user_id"] != user_id or new["realm"] != realm:
        return "wrong_account"
    if current_list_bytes is None:
        return "accepted"
    current = ap_cbor.decode(current_list_bytes)
    if new["version"] < current["version"]:
        return "older"
    if new["version"] == current["version"]:
        return "unchanged" if encoded_list == current_list_bytes else "fork"
    if new["version"] == current["version"] + 1 and new["previous_list_hash"] != sha256(current_list_bytes):
        return "broken_chain"
    return "accepted"


# --- zprava logu --------------------------------------------------------------------------------

_SHORT_ESCAPES = {'"': '\\"', "\\": "\\\\", "\b": "\\b", "\f": "\\f", "\n": "\\n", "\r": "\\r", "\t": "\\t"}
MAXIMUM_LOG_TEXT = 64


def _json_text(value):
    output = ['"']
    for char in value:
        if char in _SHORT_ESCAPES:
            output.append(_SHORT_ESCAPES[char])
        elif ord(char) < 0x20:
            output.append("\\u%04x" % ord(char))
        else:
            output.append(char)
    output.append('"')
    return "".join(output)


def _json_value(value):
    if value is True:
        return "true"
    if value is False:
        return "false"
    if isinstance(value, int):
        return str(value)
    return _json_text(value[:MAXIMUM_LOG_TEXT])


def log_message(event, fields):
    """Zprava pro ithaca::log: kompaktni JSON {"event":...,pole v poradi katalogu}. fields = [(jmeno, hodnota)]."""
    pairs = [("event", event)] + list(fields)
    return "{" + ",".join(_json_text(name) + ":" + _json_value(value) for name, value in pairs) + "}"


def relay_line(timestamp_microseconds, level, channel, message):
    """Radek relay: za oteviraci zavorku zpravy se vlozi time (ms), level (malymi pismeny) a component."""
    head = [("time", timestamp_microseconds // 1000), ("level", level.lower()), ("component", channel)]
    return "{" + ",".join(_json_text(name) + ":" + _json_value(value) for name, value in head) + "," + message[1:] + "\n"


def email_hint(email):
    """Zkraceny e-mail do logu: prvni znak jmena, tri hvezdicky, zavinac a domena."""
    local, _, domain = email.lower().partition("@")
    return local[:1] + "***@" + domain
