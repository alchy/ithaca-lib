"""Referencni generator zlatych vektoru protokolu ap.

@component tools
@purpose Z pevnych seminek vyrobi zlate vektory ap (tests/fixtures/ap) a s --check overi ulozene soubory a schema CDDL.
@depends -

Pouziti (z korene ithaca-lib, Python s balicky z tools/ap/requirements.txt):
    python tools/ap/generate.py            zapise vektory a tabulky katalogu logu
    python tools/ap/generate.py --check    nic nezapisuje; overi vlastni testy, ulozene soubory a CDDL

Neni to implementace protokolu pro provoz - jen nezavisla krizova kontrola formatu.
"""

import argparse
import base64
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import ap_cbor as cbor  # noqa: E402
import ap_cddl as cddl  # noqa: E402
import ap_flows as flows  # noqa: E402
import ap_formats as fmt  # noqa: E402
import ap_log_catalog as catalog  # noqa: E402
import ap_noise as noise  # noqa: E402
import ap_primitives as primitives  # noqa: E402

ROOT = HERE.parent.parent
FIXTURES = ROOT / "tests" / "fixtures" / "ap"
CDDL_FILE = ROOT / "docs" / "protocols" / "ap-messages.cddl"
LOG_DOCUMENT = ROOT / "docs" / "protocols" / "ap-log-events.md"
BEGIN_MARK = "<!-- BEGIN katalog (generuje tools/ap/generate.py) -->"
END_MARK = "<!-- END katalog -->"

SEED_PREFIX = b"ap-test-vector/1 "
TIME = 1797120000  # 2026-12-13 00:00:00 UTC
REALM = "ap"
EMAIL = "tomas@firma.cz"
RELAY = "relay.example.org:443"


def seed(label):
    """Pevne seminko: SHA-256("ap-test-vector/1 " || popisek)."""
    return fmt.sha256(SEED_PREFIX + label.encode("ascii"))


def p256_seed_key(label):
    """Soukromy klic P-256: (seminko jako cislo big-endian mod (n - 1)) + 1."""
    scalar = int.from_bytes(seed(label), "big") % (fmt.P256_ORDER - 1) + 1
    return fmt.p256_private(scalar), scalar


def hexa(data):
    return bytes(data).hex()


def user_id_of_world():
    """user_id uctu sveta vektoru (World.user_id)."""
    return "u_" + seed("user id")[:16].hex()


class Device:
    def __init__(self, label, name, device_class="computer"):
        self.label = label
        self.name = name
        self.device_class = device_class
        self.signing_private, self.signing_scalar = p256_seed_key(label + " signing key")
        self.agreement_private, self.agreement_scalar = p256_seed_key(label + " key agreement key")
        self.signing_key = fmt.p256_public_bytes(self.signing_private)
        self.key_agreement_key = fmt.p256_public_bytes(self.agreement_private)
        self.device_id = fmt.fingerprint(fmt.ROLE_DEVICE, self.signing_key)
        # Stary podpis bez uctu (ap-ka/1): od verze rozhrani 10800 ho odmita kazdy overovatel.
        self.key_agreement_signature_v1 = fmt.ecdsa_sign(
            self.signing_private, fmt.key_agreement_signature_input(self.device_id, self.key_agreement_key))
        # Podpis pro ucet vektoru (ap-ka/2, realm REALM a user_id uctu sveta).
        self.key_agreement_signature = self.signature_for(REALM, user_id_of_world())

    def signature_for(self, realm, user_id):
        return fmt.ecdsa_sign(self.signing_private, fmt.key_agreement_signature_input_for_account(
            self.device_id, self.key_agreement_key, realm, user_id))

    def entry(self, added_at, user_id=None, realm=REALM):
        return fmt.device_entry(self.name, self.device_class, self.signing_private, self.agreement_private, added_at,
                                realm, user_id or user_id_of_world())

    def info(self, role="both"):
        account = {"PC-pracovna": ".\\tomas", "MacBook": "tomas", "Notebook": "MicrosoftAccount\\tomas@firma.cz"}
        system = {"PC-pracovna": "Windows 11 26100", "MacBook": "macOS 26.1", "Notebook": "Windows 11 26100"}
        return {"device_name": self.name, "device_class": self.device_class, "role": role,
                "os_account": account[self.name], "os_version": system[self.name], "ap_version": "1.0.0"}

    def describe(self):
        return {
            "name": self.name,
            "seed_signing_key": self.label + " signing key",
            "seed_key_agreement_key": self.label + " key agreement key",
            "signing_private_scalar": "%064x" % self.signing_scalar,
            "key_agreement_private_scalar": "%064x" % self.agreement_scalar,
            "signing_key": hexa(self.signing_key),
            "key_agreement_key": hexa(self.key_agreement_key),
            "device_id": hexa(self.device_id),
        }


class World:
    """Vsechny pevne hodnoty, ze kterych vektory vznikaji."""

    def __init__(self):
        self.pc = Device("device PC-pracovna", "PC-pracovna")
        self.mac = Device("device MacBook", "MacBook")
        self.notebook = Device("device Notebook", "Notebook")
        self.stranger = Device("device stranger", "Notebook")
        self.user_private, self.user_scalar = p256_seed_key("user key")
        self.user_public_key = fmt.p256_public_bytes(self.user_private)
        self.other_user_private, _ = p256_seed_key("other user key")
        self.user_id = user_id_of_world()
        self.other_user_id = "u_" + seed("other user id")[:16].hex()
        self.service_private = seed("service key")
        self.service_key = noise.x25519_public(self.service_private)
        self.registration_id = seed("registration id")[:16]
        self.pairing_id = seed("pairing id")[:16]
        self.session_id = seed("session id")[:16]
        self.caller_token = seed("session token caller")
        self.target_token = seed("session token target")
        # Retez seznamu: verze 1 (PC), 2 (+ MacBook), 3 (+ Notebook).
        self.list1 = self.make_list(1, fmt.ZERO_HASH, TIME, [self.pc.entry(TIME)])
        self.list2 = self.make_list(2, fmt.sha256(self.list1), TIME + 600,
                                    [self.pc.entry(TIME), self.mac.entry(TIME + 600)])
        self.list3 = self.make_list(3, fmt.sha256(self.list2), TIME + 86400,
                                    [self.pc.entry(TIME), self.mac.entry(TIME + 600),
                                     self.notebook.entry(TIME + 86400)])
        self.signed1 = fmt.signed_list(self.list1, self.user_private)
        self.signed2 = fmt.signed_list(self.list2, self.user_private)
        self.signed3 = fmt.signed_list(self.list3, self.user_private)
        self.wrap_ephemeral, self.wrap_ephemeral_scalar = p256_seed_key("wrap ephemeral key")
        self.user_secret = self.user_scalar.to_bytes(32, "big")
        self.wrapped_for_mac, self.wrap_details = fmt.wrap_secret(
            self.user_secret, self.user_id, self.mac.device_id, "user-key", self.mac.key_agreement_key,
            self.wrap_ephemeral)

    def make_list(self, version, previous, issued_at, devices, user_id=None, realm=REALM):
        return fmt.list_bytes(version, previous, user_id or self.user_id, realm, issued_at, devices)


# --- otisky a podpisy ----------------------------------------------------------------------------

def build_fingerprints(w):
    def item(name, role, key):
        digest = fmt.fingerprint(role, key)
        return {"name": name, "role": role.decode("ascii"), "key": hexa(key),
                "hash_input": hexa(role + b"\x00" + key), "fingerprint": hexa(digest),
                "display": fmt.fingerprint_display(digest), "short": fmt.fingerprint_short(digest)}

    code = fmt.pairing_code(w.mac.signing_key, w.user_public_key)
    return {
        "description": "Otisky klicu SHA-256(role || 0x00 || klic) a parovaci kod "
                       "SHA-256(\"ap-pair/1\" || 0x00 || signing_key || user_public_key). ap-protocol.md, kap. 2.",
        "fields": {
            "role": "predpona druhu klice (ASCII)",
            "key": "verejny klic: P-256 nekomprimovany SEC1 (65 B), X25519 surovy (32 B)",
            "hash_input": "presne bajty, ktere se hashuji",
            "fingerprint": "SHA-256 (32 B); u zarizeni je to device_id",
            "display": "zobrazeni: 64 hex velkymi pismeny, 16 skupin po 4, 4 radky (oddelovac radku LF)",
            "short": "zkraceny popisek (prvni 4 a posledni 4 znaky, mezi nimi U+2026); nikdy k porovnani",
            "same_key_other_role": "stejne bajty klice v jine roli daji jiny otisk",
        },
        "fingerprints": [
            item("device PC-pracovna", fmt.ROLE_DEVICE, w.pc.signing_key),
            item("device MacBook", fmt.ROLE_DEVICE, w.mac.signing_key),
            item("user (kod bezpecnosti)", fmt.ROLE_USER, w.user_public_key),
            item("service", fmt.ROLE_SERVICE, w.service_key),
        ],
        "same_key_other_role": item("klic PC-pracovna jako uzivatelsky", fmt.ROLE_USER, w.pc.signing_key),
        "pairing_code": {
            "signing_key": hexa(w.mac.signing_key),
            "user_public_key": hexa(w.user_public_key),
            "hash_input": hexa(fmt.CONTEXT_PAIR + b"\x00" + w.mac.signing_key + w.user_public_key),
            "pairing_code": hexa(code),
            "display": fmt.fingerprint_display(code),
        },
    }


def build_pairing_sas(w):
    nonce_a = seed("pairing nonce a")
    nonce_b = seed("pairing nonce b")
    b = w.mac
    commit = fmt.pairing_commit(b.signing_key, b.key_agreement_key, nonce_b)
    digest = fmt.pairing_sas_digest(w.pairing_id, b.signing_key, b.key_agreement_key, w.user_public_key, nonce_a, nonce_b)
    tag = fmt.pairing_qr_tag(w.pairing_id, b.signing_key, b.key_agreement_key, w.user_public_key, commit)
    return {
        "description": "Parovaci kod se zavazkem (S05 bod 9): zavazek noveho zarizeni, SAS (6 cislic) a text QR. "
                       "ap-messages.md, kap. 5.1; rozbor hrozeb docs/ap/pairing.md.",
        "fields": {
            "commit": "SHA-256(\"ap-pair-commit/1\" || signing_key || key_agreement_key || nonce_b)",
            "sas_digest": "SHA-256(\"ap-pair-sas/1\" || pairing_id || signing_key || key_agreement_key || "
                          "user_public_key || nonce_a || nonce_b)",
            "pairing_sas": "prvnich 8 B sas_digest jako u64 big-endian mod 1 000 000, 6 cislic s nulami",
            "qr_tag": "SHA-256(\"ap-pair-qr/1\" || pairing_id || signing_key || key_agreement_key || "
                      "user_public_key || commit)",
            "qr_text": "\"AP-PAIR:1:\" + hex(pairing_id) + \":\" + hex(qr_tag), hex velkymi pismeny",
        },
        "pairing_id": hexa(w.pairing_id),
        "signing_key": hexa(b.signing_key),
        "key_agreement_key": hexa(b.key_agreement_key),
        "user_public_key": hexa(w.user_public_key),
        "nonce_a": hexa(nonce_a),
        "nonce_b": hexa(nonce_b),
        "commit": hexa(commit),
        "sas_digest": hexa(digest),
        "pairing_sas": fmt.pairing_sas_from_digest(digest),
        "qr_tag": hexa(tag),
        "qr_text": fmt.pairing_qr_text(w.pairing_id, tag),
    }


def build_key_agreement(w):
    def item(device):
        message = fmt.key_agreement_signature_input(device.device_id, device.key_agreement_key)
        return {"device": device.describe(), "message": hexa(message),
                "key_agreement_signature": hexa(device.key_agreement_signature_v1), "valid": False}

    forged = fmt.ecdsa_sign(w.stranger.signing_private,
                            fmt.key_agreement_signature_input(w.mac.device_id, w.mac.key_agreement_key))
    swapped = fmt.ecdsa_sign(w.mac.signing_private,
                             fmt.key_agreement_signature_input(w.mac.device_id, w.stranger.key_agreement_key))
    return {
        "description": "STARY tvar ap-ka/1 = ECDSA-P256-SHA256(\"ap-ka/1\" || device_id || key_agreement_key) "
                       "podpisovym klicem zarizeni. Od verze rozhrani 10800 ho kazdy overovatel odmita (i spravne "
                       "spocitany podpis = valid false); platny je jen ap-ka/2 vazany na ucet "
                       "(key-agreement-signature-account.json). ap-protocol.md, kap. 3.",
        "fields": {
            "device": "klice zarizeni (soukrome skalary jen pro test; v provozu jsou v cipu)",
            "message": "presne podepisovane bajty (10 + 32 + 65 B)",
            "key_agreement_signature": "r || s (64 B); zde deterministicky podle RFC 6979, cip podepisuje nahodne - "
                                       "implementace podpis jen overuje",
            "valid": "ocekavany vysledek overeni klicem signing_key zarizeni (vzdy false: ap-ka/1 uz neplati)",
        },
        "signatures": [item(w.pc), item(w.mac)],
        "negative": [
            {"description": "podpis ciziho klice nad dohodovym klicem MacBooku",
             "signing_key": hexa(w.mac.signing_key), "device_id": hexa(w.mac.device_id),
             "key_agreement_key": hexa(w.mac.key_agreement_key), "key_agreement_signature": hexa(forged),
             "valid": False},
            {"description": "platny podpis MacBooku, ale nad jinym dohodovym klicem",
             "signing_key": hexa(w.mac.signing_key), "device_id": hexa(w.mac.device_id),
             "key_agreement_key": hexa(w.mac.key_agreement_key), "key_agreement_signature": hexa(swapped),
             "valid": False},
        ],
    }


def build_key_agreement_account(w):
    def item(device):
        message = fmt.key_agreement_signature_input_for_account(device.device_id, device.key_agreement_key,
                                                                REALM, w.user_id)
        return {"device": device.describe(), "realm": REALM, "user_id": w.user_id, "message": hexa(message),
                "key_agreement_signature": hexa(fmt.ecdsa_sign(device.signing_private, message)), "valid": True}

    def signed(device, realm, user_id):
        return fmt.ecdsa_sign(device.signing_private,
                              fmt.key_agreement_signature_input_for_account(device.device_id, device.key_agreement_key,
                                                                            realm, user_id))

    def negative(description, signature, realm=REALM, user_id=None):
        return {"description": description, "signing_key": hexa(w.mac.signing_key),
                "key_agreement_key": hexa(w.mac.key_agreement_key), "realm": realm, "user_id": user_id or w.user_id,
                "key_agreement_signature": hexa(signature), "valid": False}

    return {
        "description": "key_agreement_signature ap-ka/2 = ECDSA-P256-SHA256(\"ap-ka/2\" || device_id || "
                       "key_agreement_key || L(realm) || L(user_id)) podpisovym klicem zarizeni; L = delka 2 B "
                       "big-endian + ASCII. ap-protocol.md, kap. 3.",
        "fields": {
            "device": "klice zarizeni (soukrome skalary jen pro test; v provozu jsou v cipu)",
            "realm": "realm uctu ([a-z][a-z0-9-]{0,31})",
            "user_id": "user_id uctu (\"u_\" + 32 hex)",
            "message": "presne podepisovane bajty (7 + 32 + 65 + 2 + realm + 2 + 34 B)",
            "key_agreement_signature": "r || s (64 B); deterministicky podle RFC 6979, cip podepisuje nahodne",
            "valid": "ocekavany vysledek overeni klicem signing_key zarizeni pro dany ucet",
        },
        "signatures": [item(w.pc), item(w.mac)],
        "negative": [
            negative("podpis MacBooku pro jiny user_id, overeni pro user_id uctu",
                     signed(w.mac, REALM, w.other_user_id)),
            negative("podpis MacBooku pro jiny realm, overeni pro realm uctu", signed(w.mac, "other", w.user_id)),
            negative("starsi podpis ap-ka/1 (bez uctu)", w.mac.key_agreement_signature_v1),
            negative("podpis ciziho klice pro ucet", fmt.ecdsa_sign(
                w.stranger.signing_private,
                fmt.key_agreement_signature_input_for_account(w.mac.device_id, w.mac.key_agreement_key, REALM,
                                                              w.user_id))),
        ],
    }


def build_add_account(w):
    nonce_a = seed("pairing nonce a")
    nonce_b = seed("pairing nonce b")
    device = w.mac

    def message(realm, user_id, pairing_id=None):
        return fmt.add_account_signature_input(pairing_id or w.pairing_id, nonce_a, nonce_b, device.signing_key,
                                               device.key_agreement_key, realm, user_id)

    valid = message(REALM, w.user_id)

    def negative(description, signature, user_id=None):
        return {"description": description, "realm": REALM, "user_id": user_id or w.user_id,
                "signature": hexa(signature), "valid": False}

    return {
        "description": "Podpis uctu pri pridani zarizeni = ECDSA-P256-SHA256(\"ap-add-account/1\" || pairing_id || "
                       "nonce_a || nonce_b || signing_key || key_agreement_key || L(realm) || L(user_id)) "
                       "soukromym klicem uzivatele; klice jsou noveho zarizeni B. ap-protocol.md, kap. 3.",
        "fields": {
            "user_public_key": "verejny klic uzivatele (65 B), ktery vstoupil do SAS",
            "pairing_id": "16 B", "nonce_a": "32 B (z device_add_challenged)", "nonce_b": "32 B (B)",
            "signing_key": "podpisovy klic B (65 B)", "key_agreement_key": "dohodovy klic B (65 B)",
            "message": "presne podepisovane bajty (16 + 16 + 32 + 32 + 65 + 65 + 2 + realm + 2 + 34 B)",
            "signature": "r || s (64 B), deterministicky podle RFC 6979",
        },
        "user_public_key": hexa(w.user_public_key), "user_private_scalar": "%064x" % w.user_scalar,
        "pairing_id": hexa(w.pairing_id), "nonce_a": hexa(nonce_a), "nonce_b": hexa(nonce_b),
        "signing_key": hexa(device.signing_key), "key_agreement_key": hexa(device.key_agreement_key),
        "realm": REALM, "user_id": w.user_id, "message": hexa(valid),
        "signature": hexa(fmt.ecdsa_sign(w.user_private, valid)),
        "negative": [
            negative("podpis jineho uzivatele", fmt.ecdsa_sign(w.other_user_private, valid)),
            negative("podpis pro jiny user_id, overeni pro user_id uctu",
                     fmt.ecdsa_sign(w.user_private, message(REALM, w.other_user_id))),
            negative("podpis pro jine parovani (pairing_id)",
                     fmt.ecdsa_sign(w.user_private, message(REALM, w.user_id, seed("other pairing id")[:16]))),
        ],
    }


# --- Noise ---------------------------------------------------------------------------------------

def transport(cipher, plaintext):
    """Zasifruje ramec; vraci popis s citacem, sifrovym textem a bajty na drate."""
    counter = cipher.nonce
    ciphertext = cipher.encrypt(b"", plaintext)
    return {"nonce": counter, "plaintext": hexa(plaintext), "ciphertext": hexa(ciphertext),
            "wire": hexa(fmt.frame(ciphertext))}


NOISE_FIELDS = {
    "protocol_name": "jmeno sady Noise (32 B ASCII = pocatecni h)",
    "prologue": "presne bajty prologu",
    "handshake_messages": "zpravy handshaku (payload prazdny) a jejich bajty na drate s delkou 2 B big-endian",
    "handshake_hash": "h po posledni zprave handshaku (32 B) - vstupuje do podpisu",
    "key_initiator_to_responder": "klic sifry pro smer iniciator -> odpovidajici (prvni vystup Split)",
    "key_responder_to_initiator": "klic sifry pro opacny smer (druhy vystup Split)",
    "nonce": "citac Noise ramce v danem smeru (nonce ChaChaPoly = 4 nuly || citac 8 B little-endian)",
    "plaintext": "otevreny text ramce",
    "ciphertext": "sifrovy text se znackou 16 B (AD prazdna)",
    "wire": "bajty na drate: delka sifroveho textu 2 B big-endian || sifrovy text",
    "signature_input": "presne podepisovane bajty: kontext || 0x00 || role || 0x00 || h",
    "verdict": "ocekavany vysledek kontrol overovaciho ramce",
}


def run_handshake(pattern, prologue, initiator_ephemeral, responder_ephemeral, static_private=None):
    remote_static = noise.x25519_public(static_private) if static_private else None
    initiator = noise.HandshakeState(pattern, True, prologue, initiator_ephemeral, remote_static=remote_static)
    responder = noise.HandshakeState(pattern, False, prologue, responder_ephemeral, static_private=static_private)
    message1 = initiator.write_message()
    assert responder.read_message(message1) == b""
    message2 = responder.write_message()
    assert initiator.read_message(message2) == b""
    assert initiator.handshake_hash == responder.handshake_hash
    return initiator, message1, message2


def build_noise_nk(w, messages):
    prologue = fmt.CONTEXT_RELAY
    initiator_ephemeral = seed("relay envelope initiator ephemeral")
    responder_ephemeral = seed("relay envelope responder ephemeral")
    state, message1, message2 = run_handshake("NK", prologue, initiator_ephemeral, responder_ephemeral, w.service_private)
    handshake_hash = state.handshake_hash
    to_relay, to_device = state.split()
    keys = (to_relay.key, to_device.key)
    signature_input = fmt.handshake_signature_input(fmt.CONTEXT_RELAY, b"init", handshake_hash)
    signature = fmt.ecdsa_sign(w.pc.signing_private, signature_input)
    auth = fmt.auth_frame(w.pc.signing_key, signature, [1])
    verdict, peer = fmt.verify_auth_frame(auth, fmt.CONTEXT_RELAY, b"init", handshake_hash, None, [1])
    frames = [
        dict(direction="device_to_relay", content="auth_frame", **transport(to_relay, auth)),
        dict(direction="device_to_relay", content="hello", **transport(to_relay, messages["hello_registered"])),
        dict(direction="relay_to_device", content="hello result",
             **transport(to_device, messages["hello_result_registered"])),
        dict(direction="relay_to_device", content="device_list_update",
             **transport(to_device, messages["device_list_update"])),
        dict(direction="device_to_relay", content="ping", **transport(to_relay, messages["ping"])),
        dict(direction="relay_to_device", content="ping result", **transport(to_device, messages["empty_result"])),
    ]
    # Rekey: po ramci s citacem 65535 se klic smeru nahradi; ramec 65536 uz jde novym klicem.
    rekeyed = noise.CipherState(keys[0])
    rekeyed.rekey()
    rekeyed.nonce = fmt.REKEY_INTERVAL
    return {
        "description": "Obal relay: Noise_NK_25519_ChaChaPoly_SHA256, zarizeni PC-pracovna -> relay; overovaci "
                       "ramec, ridici zpravy a vymena klice. ap-protocol.md, kap. 4 a 6.",
        "fields": dict(NOISE_FIELDS, rekey="vymena klice smeru zarizeni -> relay po 65 536 ramcich: REKEY podle "
                                           "Noise, citac bezi dal"),
        "protocol_name": state.protocol_name,
        "prologue": hexa(prologue),
        "service_private_key": hexa(w.service_private),
        "service_key": hexa(w.service_key),
        "initiator_ephemeral_private_key": hexa(initiator_ephemeral),
        "initiator_ephemeral_public_key": hexa(noise.x25519_public(initiator_ephemeral)),
        "responder_ephemeral_private_key": hexa(responder_ephemeral),
        "responder_ephemeral_public_key": hexa(noise.x25519_public(responder_ephemeral)),
        "handshake_messages": [
            {"direction": "device_to_relay", "message": hexa(message1), "wire": hexa(fmt.frame(message1))},
            {"direction": "relay_to_device", "message": hexa(message2), "wire": hexa(fmt.frame(message2))},
        ],
        "handshake_hash": hexa(handshake_hash),
        "key_initiator_to_responder": hexa(keys[0]),
        "key_responder_to_initiator": hexa(keys[1]),
        "auth_frame": {
            "device": w.pc.describe(),
            "signature_input": hexa(signature_input),
            "signature": hexa(signature),
            "protocol_versions": [1],
            "plaintext": hexa(auth),
            "verdict": verdict,
            "device_id": hexa(peer),
        },
        "frames": frames,
        "rekey": {
            "key_before": hexa(keys[0]),
            "key_after": hexa(rekeyed.key),
            "frame": dict(direction="device_to_relay", content="ping", **transport(rekeyed, messages["ping"])),
        },
    }


def build_noise_nn(w):
    caller, target = w.pc, w.mac
    prologue = fmt.e2e_prologue(caller.device_id, target.device_id)
    initiator_ephemeral = seed("ap envelope initiator ephemeral")
    responder_ephemeral = seed("ap envelope responder ephemeral")
    state, message1, message2 = run_handshake("NN", prologue, initiator_ephemeral, responder_ephemeral)
    handshake_hash = state.handshake_hash
    to_target, to_caller = state.split()
    keys = (to_target.key, to_caller.key)

    def signed(device, context, role):
        data = fmt.handshake_signature_input(context, role, handshake_hash)
        return data, fmt.ecdsa_sign(device.signing_private, data)

    init_input, init_signature = signed(caller, fmt.CONTEXT_E2E, b"init")
    resp_input, resp_signature = signed(target, fmt.CONTEXT_E2E, b"resp")
    init_auth = fmt.auth_frame(caller.signing_key, init_signature, [1])
    resp_auth = fmt.auth_frame(target.signing_key, resp_signature, [1])

    def check(plaintext, by, peer_role, expected):
        verdict, _ = fmt.verify_auth_frame(plaintext, fmt.CONTEXT_E2E, peer_role, handshake_hash,
                                           by.signing_key, [1], expected.device_id)
        return verdict

    caller_state = cbor.encode({"device_list_version": 3, "device_list_hash": fmt.sha256(w.list3)})
    target_state = cbor.encode({"device_list_version": 2, "device_list_hash": fmt.sha256(w.list2)})
    banner = b"SSH-2.0-libssh_0.11.1\r\n"
    frames = [
        dict(direction="initiator_to_responder", content="auth_frame", **transport(to_target, init_auth)),
        dict(direction="responder_to_initiator", content="auth_frame", **transport(to_caller, resp_auth)),
        dict(direction="initiator_to_responder", content="list_state_frame", **transport(to_target, caller_state)),
        dict(direction="responder_to_initiator", content="list_state_frame", **transport(to_caller, target_state)),
        dict(direction="initiator_to_responder", content="signed_device_list (verze 3)",
             **transport(to_target, w.signed3)),
        dict(direction="initiator_to_responder", content="data (SSH)", **transport(to_target, banner)),
        dict(direction="responder_to_initiator", content="data (SSH)", **transport(to_caller, banner)),
        dict(direction="initiator_to_responder", content="data (SSH)", **transport(to_target, bytes(range(32)))),
    ]
    # Radne zavreni (kap. 5.5): zaviraci ramec = prazdny otevreny text, na drate 0x0010 || znacka.
    closing = dict(direction="responder_to_initiator", content="closing_frame", **transport(to_caller, b""))
    assert len(bytes.fromhex(closing["wire"])) == 18 and closing["wire"].startswith("0010")

    # Negativni pripady overovaciho ramce; overuje vzdy cil (MacBook), ktery ceka volajiciho (PC-pracovna).
    wrong_role = fmt.auth_frame(caller.signing_key, signed(caller, fmt.CONTEXT_E2E, b"resp")[1], [1])
    wrong_context = fmt.auth_frame(caller.signing_key, signed(caller, fmt.CONTEXT_RELAY, b"init")[1], [1])
    stranger = fmt.auth_frame(w.stranger.signing_key, signed(w.stranger, fmt.CONTEXT_E2E, b"init")[1], [1])
    newer_only = fmt.auth_frame(caller.signing_key, init_signature, [2])
    unknown_field = cbor.encode({"signing_key": caller.signing_key, "signature": init_signature,
                                 "protocol_versions": [1], "comment": "x"})
    # Nekanonicky tvar: stejne pary, ale klice v poradi signing_key, signature, protocol_versions.
    non_canonical = b"\xa3" + b"".join(
        cbor.encode(key) + cbor.encode(value) for key, value in
        (("signing_key", caller.signing_key), ("signature", init_signature), ("protocol_versions", [1])))
    cases = [
        ("ok", "platny ramec volajiciho", init_auth),
        ("signature_invalid", "podpis s roli resp misto init", wrong_role),
        ("signature_invalid", "podpis s kontextem obalu relay", wrong_context),
        ("peer_is_self", "cili se vratil jeho vlastni ramec (odraz)", resp_auth),
        ("peer_mismatch", "platny podpis jineho zarizeni, nez je v prologu", stranger),
        ("version_mismatch", "protejsek neumi verzi z prologu", newer_only),
        ("auth_frame_invalid", "nezname pole", unknown_field),
        ("auth_frame_invalid", "klice mapy v nekanonickem poradi", non_canonical),
    ]
    negative = []
    for expected, description, plaintext in cases:
        verdict = check(plaintext, target, b"init", caller)
        assert verdict == expected, (description, verdict)
        negative.append({"description": description, "plaintext": hexa(plaintext), "verdict": verdict})

    assert check(resp_auth, caller, b"resp", target) == "ok"
    sync = fmt.accept_list(w.signed3, w.user_public_key, w.user_id, REALM, w.list2)
    return {
        "description": "ap obal: Noise_NN_25519_ChaChaPoly_SHA256, PC-pracovna (volajici, init) -> MacBook "
                       "(cil, resp); overovaci ramce, vymena stavu seznamu, data. ap-protocol.md, kap. 5 a 6.",
        "fields": dict(NOISE_FIELDS,
                       auth_frame_checks="kontroly overovaciho ramce na cili (MacBook): ceka roli init a zarizeni "
                                         "PC-pracovna; verdict v poradi kontrol z ap-protocol.md",
                       list_sync_verdict="vysledek pravidel prijeti seznamu verze 3 na cili, ktery drzi verzi 2",
                       closing_frame="zaviraci ramec cile po ramcich z `frames` (kap. 5.5): prazdny otevreny text, "
                                     "zprava Noise je jen znacka 16 B; citac pokracuje"),
        "protocol_name": state.protocol_name,
        "initiator": caller.describe(),
        "responder": target.describe(),
        "prologue": hexa(prologue),
        "initiator_ephemeral_private_key": hexa(initiator_ephemeral),
        "initiator_ephemeral_public_key": hexa(noise.x25519_public(initiator_ephemeral)),
        "responder_ephemeral_private_key": hexa(responder_ephemeral),
        "responder_ephemeral_public_key": hexa(noise.x25519_public(responder_ephemeral)),
        "handshake_messages": [
            {"direction": "initiator_to_responder", "message": hexa(message1), "wire": hexa(fmt.frame(message1))},
            {"direction": "responder_to_initiator", "message": hexa(message2), "wire": hexa(fmt.frame(message2))},
        ],
        "handshake_hash": hexa(handshake_hash),
        "key_initiator_to_responder": hexa(keys[0]),
        "key_responder_to_initiator": hexa(keys[1]),
        "initiator_auth_frame": {"signature_input": hexa(init_input), "signature": hexa(init_signature),
                                 "protocol_versions": [1], "plaintext": hexa(init_auth), "verdict": "ok"},
        "responder_auth_frame": {"signature_input": hexa(resp_input), "signature": hexa(resp_signature),
                                 "protocol_versions": [1], "plaintext": hexa(resp_auth), "verdict": "ok"},
        "frames": frames,
        "closing_frame": closing,
        "list_sync_verdict": sync,
        "auth_frame_checks": negative,
    }


def build_handshake_signatures(w, nk, nn):
    def item(context, role, device, handshake_hash, note):
        data = fmt.handshake_signature_input(context, role, handshake_hash)
        return {"context": context.decode("ascii"), "role": role.decode("ascii"), "note": note,
                "signing_key": hexa(device.signing_key),
                "signing_private_scalar": "%064x" % device.signing_scalar,
                "handshake_hash": hexa(handshake_hash), "signature_input": hexa(data),
                "signature": hexa(fmt.ecdsa_sign(device.signing_private, data))}

    relay_hash = bytes.fromhex(nk["handshake_hash"])
    e2e_hash = bytes.fromhex(nn["handshake_hash"])
    return {
        "description": "Podpisy handshaku: ECDSA-P256-SHA256(kontext || 0x00 || role || 0x00 || h), r || s 64 B. "
                       "ap-protocol.md, kap. 3.",
        "fields": {
            "context": "ASCII kontext obalu",
            "role": "role podepisujiciho v handshaku (ASCII)",
            "handshake_hash": "konecny hash handshaku Noise (z noise-nk.json / noise-nn.json)",
            "signature_input": "presne podepisovane bajty",
            "signature": "r || s; zde deterministicky podle RFC 6979, cip podepisuje nahodne - implementace "
                         "podpis jen overuje",
            "note": "kdo podpis v protokolu posila",
        },
        "signatures": [
            item(fmt.CONTEXT_RELAY, b"init", w.pc, relay_hash, "zarizeni v obalu relay"),
            item(fmt.CONTEXT_RELAY, b"resp", w.pc, relay_hash,
                 "v protokolu se neposila (relay nepodepisuje); jen vektor formatu"),
            item(fmt.CONTEXT_E2E, b"init", w.pc, e2e_hash, "volajici v ap obalu"),
            item(fmt.CONTEXT_E2E, b"resp", w.mac, e2e_hash, "cil v ap obalu"),
        ],
    }


# Verejne vektory Noise (cacophony, vectors/cacophony.txt): vstupy a ocekavane sifrove texty.
PUBLIC_NOISE = [
    {
        "protocol_name": "Noise_NN_25519_ChaChaPoly_SHA256",
        "prologue": "4a6f686e2047616c74",
        "initiator_ephemeral_private_key": "893e28b9dc6ca8d611ab664754b8ceb7bac5117349a4439a6b0569da977c464a",
        "responder_ephemeral_private_key": "bbdb4cdbd309f1a1f2e1456967fe288cadd6f712d65dc7b7793d5e63da6b375b",
        "payloads": ["4c756477696720766f6e204d69736573", "4d757272617920526f746862617264", "462e20412e20486179656b",
                     "4361726c204d656e676572", "4a65616e2d426170746973746520536179",
                     "457567656e2042f6686d20766f6e2042617765726b"],
    },
    {
        "protocol_name": "Noise_NK_25519_ChaChaPoly_SHA256",
        "prologue": "4a6f686e2047616c74",
        "initiator_ephemeral_private_key": "893e28b9dc6ca8d611ab664754b8ceb7bac5117349a4439a6b0569da977c464a",
        "responder_ephemeral_private_key": "bbdb4cdbd309f1a1f2e1456967fe288cadd6f712d65dc7b7793d5e63da6b375b",
        "responder_static_private_key": "4a3acbfdb163dec651dfa3194dece676d437029c62a408b4c5ea9114246e4893",
        "payloads": ["4c756477696720766f6e204d69736573", "4d757272617920526f746862617264", "462e20412e20486179656b",
                     "4361726c204d656e676572", "4a65616e2d426170746973746520536179",
                     "457567656e2042f6686d20766f6e2042617765726b"],
        "expected_handshake_hash": "2efa38a9c7c93ac98f3a097af25c2f58b9e7673787717bc27e98827118c2c1a5",
        "expected_ciphertexts": [
            "ca35def5ae56cec33dc2036731ab14896bc4c75dbb07a61f879f8e3afa4c79448134d00711fdb390a0d178fa008f6d47"
            "d2891e5ea18ae136c3b4c23ac384efb0",
            "95ebc60d2b1fa672c1f46a8aa265ef51bfe38e7ccb39ec5be34069f1448088438ea16e3701bc0d77744f117bee22451c"
            "9afa7f4cdbbcff00c04a8ee0913c88",
            "a62de29ce27cb80245d440d986ed816c156e9d757d7008df2198b0",
            "174a35f11c689f4530d7208618e0564ae12f2f50ba8eb4df5382ff",
            "337e475ebb8eae60f91974c4e455a5af38d1d8628d1803b160d60442874b0a1777",
            "047e80e060b7bb08b53c5a23dfe9920cae135b9d1dc6302fc475003062723700366346ac9d",
        ],
    },
]


def run_public_noise(vector):
    pattern = vector["protocol_name"].split("_")[1]
    static = bytes.fromhex(vector["responder_static_private_key"]) if pattern == "NK" else None
    prologue = bytes.fromhex(vector["prologue"])
    initiator = noise.HandshakeState(pattern, True, prologue,
                                     bytes.fromhex(vector["initiator_ephemeral_private_key"]),
                                     remote_static=noise.x25519_public(static) if static else None)
    responder = noise.HandshakeState(pattern, False, prologue,
                                     bytes.fromhex(vector["responder_ephemeral_private_key"]), static_private=static)
    ciphertexts = []
    ciphers = None
    for index, payload in enumerate(bytes.fromhex(item) for item in vector["payloads"]):
        if index < 2:
            writer, reader = (initiator, responder) if index == 0 else (responder, initiator)
            ciphertexts.append(writer.write_message(payload))
            assert reader.read_message(ciphertexts[-1]) == payload
            if index == 1:
                ciphers = initiator.split()
        else:
            ciphertexts.append(ciphers[index % 2].encrypt(b"", payload))
    return initiator.handshake_hash, ciphertexts


def build_noise_public():
    vectors = []
    for vector in PUBLIC_NOISE:
        handshake_hash, ciphertexts = run_public_noise(vector)
        item = {key: value for key, value in vector.items() if not key.startswith("expected_")}
        item["handshake_hash"] = hexa(handshake_hash)
        item["ciphertexts"] = [hexa(ciphertext) for ciphertext in ciphertexts]
        vectors.append(item)
    return {
        "description": "Verejne testovaci vektory Noise pro NN a NK (25519, ChaChaPoly, SHA256) z projektu cacophony "
                       "(https://github.com/haskell-cryptography/cacophony, vectors/cacophony.txt) - kontrola "
                       "samotneho Noise bez formatu ap. Na rozdil od ap nesou payload i zpravy handshaku.",
        "fields": {
            "payloads": "otevrene texty zprav v poradi: 2 zpravy handshaku, pak ramce stridave od iniciatora",
            "ciphertexts": "zpravy Noise (bez delkoveho prefixu ap)",
            "handshake_hash": "h po handshaku",
        },
        "vectors": vectors,
    }


# --- obaleni tajemstvi ---------------------------------------------------------------------------

def build_secret_wrap(w):
    details = w.wrap_details
    wrapped = w.wrapped_for_mac
    flipped = wrapped[:-1] + bytes([wrapped[-1] ^ 1])
    self_ephemeral, self_scalar = p256_seed_key("self wrap ephemeral key")
    self_wrapped, _ = fmt.wrap_secret(w.user_secret, w.user_id, w.pc.device_id, "user-key",
                                      w.pc.key_agreement_key, self_ephemeral)

    def opened(blob, user_id, device, purpose):
        return fmt.unwrap_secret(blob, user_id, device.device_id, purpose, device.agreement_private)

    assert opened(wrapped, w.user_id, w.mac, "user-key") == w.user_secret
    assert opened(self_wrapped, w.user_id, w.pc, "user-key") == w.user_secret
    negative = []
    for description, blob, user_id, device, purpose in [
        ("zmeneny posledni bajt znacky", flipped, w.user_id, w.mac, "user-key"),
        ("jiny ucel", wrapped, w.user_id, w.mac, "vault"),
        ("jine user_id", wrapped, w.other_user_id, w.mac, "user-key"),
        ("jine zarizeni (jiny dohodovy klic i device_id)", wrapped, w.user_id, w.pc, "user-key"),
    ]:
        assert opened(blob, user_id, device, purpose) is None
        negative.append({"description": description, "wrapped": hexa(blob), "user_id": user_id,
                         "recipient_device_id": hexa(device.device_id), "purpose": purpose,
                         "key_agreement_private_scalar": "%064x" % device.agreement_scalar, "opens": False})
    return {
        "description": "Obaleni tajemstvi: jednorazovy P-256 + dohodovy klic prijemce (ECDH), HKDF-SHA256, "
                       "AES-256-GCM. ap-protocol.md, kap. 8. Tajemstvim je uzivatelsky klic (skalar 32 B).",
        "fields": {
            "secret": "otevrene tajemstvi",
            "user_id": "ASCII",
            "purpose": "ucel (ASCII)",
            "ephemeral_private_scalar": "jednorazovy soukromy klic odesilatele (pevny jen ve vektoru)",
            "shared_secret": "ECDH: souradnice X spolecneho bodu (32 B)",
            "info": "info pro HKDF: \"ap-wrap/1\" a pet slozek, kazda s delkou 2 B big-endian",
            "key": "klic AES-256-GCM = HKDF-SHA256(sul prazdna, IKM = shared_secret, info, 32 B)",
            "wrapped": "vystup: efemerni verejny klic (65 B) || sifrovy text || znacka (16 B); nonce 12 nul, AAD prazdna",
            "opens": "zda prijemce obal otevre",
            "user_key_wrapped_file": "obsah souboru ap.user_key.wrapped na PC-pracovna (obal pro vlastni dohodovy klic)",
        },
        "wrap": {
            "secret": hexa(w.user_secret),
            "user_id": w.user_id,
            "recipient": w.mac.describe(),
            "purpose": "user-key",
            "ephemeral_private_scalar": "%064x" % w.wrap_ephemeral_scalar,
            "ephemeral_public_key": hexa(wrapped[:65]),
            "shared_secret": hexa(details["shared_secret"]),
            "info": hexa(details["info"]),
            "key": hexa(details["key"]),
            "wrapped": hexa(wrapped),
            "opens": True,
        },
        "user_key_wrapped_file": {
            "secret": hexa(w.user_secret),
            "user_public_key": hexa(w.user_public_key),
            "user_id": w.user_id,
            "recipient": w.pc.describe(),
            "purpose": "user-key",
            "ephemeral_private_scalar": "%064x" % self_scalar,
            "wrapped": hexa(self_wrapped),
            "opens": True,
        },
        "negative": negative,
    }



def build_seal_to_device(w):
    """Zapeceteni pro zarizeni (ap-protocol.md, kap. 8.1): prijemce MacBook, AAD = popisek || id odesilatele."""
    associated_data = b"example-mailbox/1" + w.pc.device_id
    items = []
    for size in (0, 1, 100):
        plaintext = (seed("seal plaintext") * 4)[:size]
        ephemeral, scalar = p256_seed_key("seal ephemeral key %d" % size)
        sealed, details = fmt.seal_to_device(plaintext, associated_data, w.mac.device_id, w.mac.key_agreement_key,
                                             ephemeral)
        assert fmt.open_from_device(sealed, associated_data, w.mac.device_id, w.mac.agreement_private) == plaintext
        items.append({"plaintext": hexa(plaintext), "ephemeral_private_scalar": "%064x" % scalar,
                      "shared_secret": hexa(details["shared_secret"]), "info": hexa(details["info"]),
                      "key": hexa(details["key"]), "sealed": hexa(sealed), "opens": True})
    sealed = bytes.fromhex(items[2]["sealed"])
    invalid_point = sealed[:1] + bytes([0x04]) + bytes(64) + sealed[66:]
    negative = []
    for description, blob, data, device in [
        ("zmeneny posledni bajt znacky", sealed[:-1] + bytes([sealed[-1] ^ 1]), associated_data, w.mac),
        ("jina pridruzena data", sealed, associated_data + b"x", w.mac),
        ("jiny prijemce (PC-pracovna)", sealed, associated_data, w.pc),
        ("neznama verze", bytes([2]) + sealed[1:], associated_data, w.mac),
        ("jednorazovy klic neni bod krivky", invalid_point, associated_data, w.mac),
    ]:
        assert fmt.open_from_device(blob, data, device.device_id, device.agreement_private) is None
        negative.append({"description": description, "sealed": hexa(blob), "associated_data": hexa(data),
                         "recipient": device.name, "opens": False})
    return {
        "description": "Zapeceteni dat pro jedno zarizeni: verze 0x01, jednorazovy P-256 + dohodovy klic prijemce "
                       "(ECDH), HKDF-SHA256 s info \"ap-seal/1\", AES-256-GCM s pridruzenymi daty volajiciho. "
                       "ap-protocol.md, kap. 8.1. Rezie je vzdy 82 B.",
        "fields": {
            "overhead": "velikost(sealed) - velikost(plaintext)",
            "recipient": "zarizeni prijemce (pevne klice ze seminek)",
            "associated_data": "AAD: \"example-mailbox/1\" || device_id odesilatele (PC-pracovna)",
            "ephemeral_private_scalar": "jednorazovy soukromy klic odesilatele (pevny jen ve vektoru)",
            "info": "info pro HKDF: \"ap-seal/1\" || L(device_id prijemce) || L(E) || L(key_agreement_key)",
            "key": "klic AES-256-GCM = HKDF-SHA256(sul prazdna, IKM = shared_secret, info, 32 B)",
            "sealed": "0x01 || E (65 B) || sifrovy text || znacka (16 B); nonce 12 nul",
            "negative": "zapeceteni, ktera se nesmi otevrit (recipient = jmeno zarizeni)",
        },
        "overhead": fmt.SEAL_OVERHEAD,
        "recipient": w.mac.describe(),
        "other_device": w.pc.describe(),
        "associated_data": hexa(associated_data),
        "items": items,
        "negative": negative,
    }

# --- seznam zarizeni -----------------------------------------------------------------------------

def readable(value):
    """CBOR hodnota pro cloveka: bajty jako hex text."""
    if isinstance(value, bytes):
        return hexa(value)
    if isinstance(value, list):
        return [readable(item) for item in value]
    if isinstance(value, dict):
        return {key: readable(item) for key, item in value.items()}
    return value


def raw_map(pairs):
    """Mapa CBOR s pary presne v danem poradi (i nekanonicka, i s opakovanim)."""
    return bytes([0xA0 | len(pairs)]) + b"".join(cbor.encode(key) + value for key, value in pairs)


def build_device_list(w):
    def chain_item(name, encoded, signed):
        return {"name": name, "list": readable(cbor.decode(encoded)), "list_bytes": hexa(encoded),
                "list_hash": hexa(fmt.sha256(encoded)), "signature_input": hexa(fmt.list_signature_input(encoded)),
                "signature": hexa(cbor.decode(signed)[1]), "signed_device_list": hexa(signed)}

    def envelope(encoded, private=None):
        return fmt.signed_list(encoded, private or w.user_private)

    def flip(signed):
        encoded, signature = cbor.decode(signed)
        return cbor.encode([encoded, signature[:-1] + bytes([signature[-1] ^ 1])])

    entries2 = [w.pc.entry(TIME), w.mac.entry(TIME + 600)]
    decoded1 = cbor.decode(w.list1)
    # Poradi klicu podle kanonickeho razeni: realm, devices, user_id, version, issued_at, previous_list_hash.
    canonical_pairs = [(key, cbor.encode(decoded1[key])) for key in
                       ("realm", "devices", "user_id", "version", "issued_at", "previous_list_hash")]
    assert raw_map(canonical_pairs) == w.list1
    reordered = raw_map(canonical_pairs[::-1])
    long_integer = raw_map([(key, b"\x18\x01" if key == "version" else value) for key, value in canonical_pairs])
    duplicate = raw_map(canonical_pairs + [canonical_pairs[-1]])
    unknown = cbor.encode(dict(decoded1, comment="x"))
    unsorted_devices = cbor.encode(dict(cbor.decode(w.list2), devices=sorted(
        entries2, key=lambda device: device["device_id"], reverse=True)))
    wrong_id = dict(w.mac.entry(TIME + 600), device_id=w.stranger.device_id)
    bad_id = w.make_list(2, fmt.sha256(w.list1), TIME + 600, [w.pc.entry(TIME), wrong_id])
    bad_agreement = dict(w.mac.entry(TIME + 600), key_agreement_key=w.stranger.key_agreement_key)
    bad_ka = w.make_list(2, fmt.sha256(w.list1), TIME + 600, [w.pc.entry(TIME), bad_agreement])
    broken = w.make_list(2, fmt.sha256(b"jiny seznam"), TIME + 600, entries2)
    fork = w.make_list(1, fmt.ZERO_HASH, TIME + 1, [w.pc.entry(TIME)])
    zero_previous = w.make_list(2, fmt.ZERO_HASH, TIME + 600, entries2)
    # Seznamy jineho uctu: zaznamy podepsane pro ten ucet (verdikt urci ucet seznamu, ne zaznamy).
    other_account = w.make_list(2, fmt.sha256(w.list1), TIME + 600,
                                [w.pc.entry(TIME, user_id=w.other_user_id), w.mac.entry(TIME + 600, user_id=w.other_user_id)],
                                user_id=w.other_user_id)
    other_realm = w.make_list(2, fmt.sha256(w.list1), TIME + 600,
                              [w.pc.entry(TIME, realm="test"), w.mac.entry(TIME + 600, realm="test")], realm="test")
    # Squat: ucet zaradi do sveho seznamu zaznam zarizeni podepsany pro jiny ucet (ap-ka/2 nesedi).
    squat = w.make_list(2, fmt.sha256(w.list1), TIME + 600,
                        [w.pc.entry(TIME), w.mac.entry(TIME + 600, user_id=w.other_user_id)])
    old_format = dict(w.mac.entry(TIME + 600), key_agreement_signature=w.mac.key_agreement_signature_v1)
    old_ka = w.make_list(2, fmt.sha256(w.list1), TIME + 600, [w.pc.entry(TIME), old_format])
    late_issue = w.make_list(1, fmt.ZERO_HASH, fmt.MAXIMUM_TIMESTAMP + 1, [w.pc.entry(TIME)])
    late_entry = w.make_list(1, fmt.ZERO_HASH, TIME, [w.pc.entry(fmt.MAXIMUM_TIMESTAMP + 1)])
    three = cbor.encode([w.list2, cbor.decode(w.signed2)[1], b""])
    trailing = w.signed2 + b"\x00"

    cases = [
        ("accepted", "prvni seznam (zarizeni zadny nedrzi)", None, w.signed1),
        ("accepted", "verze 2 navazuje na verzi 1", "version_1", w.signed2),
        ("accepted", "verze 3 navazuje na verzi 2", "version_2", w.signed3),
        ("accepted", "verze 3 pri drzene verzi 1: mezera, retez nejde overit, staci podpis", "version_1", w.signed3),
        ("unchanged", "stejna verze se shodnymi bajty", "version_2", w.signed2),
        ("older", "nizsi verze", "version_2", w.signed1),
        ("fork", "stejna verze s jinymi bajty (jine issued_at)", "version_1", envelope(fork)),
        ("broken_chain", "verze 2 s previous_list_hash, ktery nenavazuje na drzenou verzi 1", "version_1",
         envelope(broken)),
        ("bad_signature", "zmeneny posledni bajt podpisu", "version_1", flip(w.signed2)),
        ("bad_signature", "podepsano jinym uzivatelskym klicem", "version_1",
         envelope(w.list2, w.other_user_private)),
        ("wrong_account", "jine user_id", "version_1", envelope(other_account)),
        ("wrong_account", "jiny realm", "version_1", envelope(other_realm)),
        ("invalid", "nekanonicke CBOR: klice mapy v obracenem poradi (podpis plati)", None, envelope(reordered)),
        ("invalid", "nekanonicke CBOR: version zapsana delsim tvarem 0x18 0x01 (podpis plati)", None,
         envelope(long_integer)),
        ("invalid", "opakovany klic previous_list_hash", None, envelope(duplicate)),
        ("invalid", "nezname pole comment", None, envelope(unknown)),
        ("invalid", "devices nejsou serazene podle device_id", "version_1", envelope(unsorted_devices)),
        ("invalid", "device_id neodpovida otisku signing_key", "version_1", envelope(bad_id)),
        ("invalid", "key_agreement_signature neplati pro key_agreement_key", "version_1", envelope(bad_ka)),
        ("invalid", "zaznam s podpisem bez uctu (ap-ka/1)", "version_1", envelope(old_ka)),
        ("invalid", "zaznam zarizeni podepsany pro jiny ucet (squat)", "version_1", envelope(squat)),
        ("invalid", "verze 2 s previous_list_hash ze samych nul", "version_1", envelope(zero_previous)),
        ("invalid", "issued_at nad mezi 2^40 - 1", None, envelope(late_issue)),
        ("invalid", "added_at nad mezi 2^40 - 1", None, envelope(late_entry)),
        ("invalid", "obal ma tri prvky", "version_1", three),
        ("invalid", "za obalem je bajt navic", "version_1", trailing),
    ]
    current = {None: None, "version_1": w.list1, "version_2": w.list2}
    listed = []
    for expected, description, held, signed in cases:
        verdict = fmt.accept_list(signed, w.user_public_key, w.user_id, REALM, current[held])
        assert verdict == expected, (description, verdict)
        listed.append({"description": description, "held_list": held, "signed_device_list": hexa(signed),
                       "verdict": verdict})
    return {
        "description": "Seznam zarizeni: deterministicke CBOR, podpis uzivatelskym klicem (ECDSA P-256, RFC 6979) nad "
                       "\"ap-list/1\" || list_bytes, retez previous_list_hash a pravidla prijeti. ap-registry.md.",
        "fields": {
            "user_private_scalar": "soukromy uzivatelsky klic (jen pro test)",
            "list": "obsah seznamu citelne (bajty jako hex); zavazne jsou list_bytes",
            "list_bytes": "deterministicke CBOR seznamu - jen tyto bajty se podepisuji, hashuji a porovnavaji",
            "list_hash": "SHA-256(list_bytes) = previous_list_hash dalsi verze",
            "signature_input": "presne podepisovane bajty",
            "signature": "r || s (64 B), RFC 6979 - podpis teze verze je vzdy bajtove shodny",
            "signed_device_list": "obal [list_bytes, signature] (CBOR); tak se seznam posila i uklada",
            "held_list": "seznam, ktery prijemce drzi (null = zadny)",
            "verdict": "vysledek pravidel prijeti: accepted, unchanged, invalid, bad_signature, wrong_account, "
                       "older, fork, broken_chain",
        },
        "user_id": w.user_id,
        "realm": REALM,
        "user_private_scalar": "%064x" % w.user_scalar,
        "user_public_key": hexa(w.user_public_key),
        "chain": [chain_item("version_1", w.list1, w.signed1), chain_item("version_2", w.list2, w.signed2),
                  chain_item("version_3", w.list3, w.signed3)],
        "cases": listed,
    }


# --- ridici zpravy -------------------------------------------------------------------------------

def response(rule):
    return "{reply_to: request_id, result: %s}" % rule


def build_message_values(w):
    """Priklady zprav: (jmeno, pravidlo CDDL, smer, hodnota)."""
    registration = w.registration_id
    pairing = w.pairing_id
    pending_key = {"type": "device_add_pending", "pairing_id": pairing, "device_name": w.mac.name,
                   "device_class": "computer", "signing_key": w.mac.signing_key,
                   "key_agreement_key": w.mac.key_agreement_key,
                   "key_agreement_signature": w.mac.key_agreement_signature, "requested_at": TIME + 540,
                   "expires_at": TIME + 840, "client_address": "203.0.113.7"}
    status = [
        {"device_id": w.pc.device_id, "online": True, "device_info": w.pc.info(),
         "recent_addresses": [{"address": "198.51.100.24", "seen_at": TIME + 700},
                              {"address": "2001:db8::24", "seen_at": TIME}]},
        {"device_id": w.mac.device_id, "online": False, "device_info": w.mac.info("client"),
         "recent_addresses": []},
    ]
    return [
        ("hello_unregistered", "hello", "device_to_relay",
         {"type": "hello", "request_id": 1, "realm": REALM, "protocol_versions": [1], "device_info": w.pc.info()}),
        ("hello_registered", "hello", "device_to_relay",
         {"type": "hello", "request_id": 1, "realm": REALM, "protocol_versions": [1], "device_info": w.pc.info(),
          "device_list": cbor.decode(w.signed2)}),
        ("hello_result_unregistered", response("hello_result"), "relay_to_device",
         {"reply_to": 1, "result": {"device_state": "unregistered", "protocol_version": 1}}),
        ("hello_result_registered", response("hello_result"), "relay_to_device",
         {"reply_to": 1, "result": {"device_state": "registered", "user_id": w.user_id, "protocol_version": 1}}),
        ("hello_result_pending_registration", response("hello_result"), "relay_to_device",
         {"reply_to": 1, "result": {"device_state": "unregistered", "protocol_version": 1, "pending": {
             "kind": "registration", "id": registration, "state": "waiting_code", "expires_at": TIME + 300}}}),
        ("hello_result_pending_account_init", response("hello_result"), "relay_to_device",
         {"reply_to": 1, "result": {"device_state": "unregistered", "protocol_version": 1, "pending": {
             "kind": "registration", "id": registration, "state": "waiting_account_init",
             "expires_at": TIME + 300, "user_id": w.user_id}}}),
        ("hello_result_pending_device_add_approved", response("hello_result"), "relay_to_device",
         {"reply_to": 1, "result": {"device_state": "unregistered", "protocol_version": 1, "pending": {
             "kind": "device_add", "id": pairing, "state": "approved", "expires_at": TIME + 840,
             "user_public_key": w.user_public_key, "device_list": cbor.decode(w.signed2),
             "wrapped_user_key": w.wrapped_for_mac}}}),
        ("register", "register", "device_to_relay",
         {"type": "register", "request_id": 2, "email": EMAIL, "device_name": w.pc.name,
          "device_class": "computer", "realm": REALM}),
        ("register_result", response("register_result"), "relay_to_device",
         {"reply_to": 2, "result": {"registration_id": registration, "registration_code": "7319",
                                    "expires_at": TIME + 1800}}),
        ("register_email_confirmed", "register_email_confirmed", "relay_to_device",
         {"type": "register_email_confirmed", "registration_id": registration, "expires_at": TIME + 300}),
        ("register_expired", "register_expired", "relay_to_device",
         {"type": "register_expired", "registration_id": registration}),
        ("register_confirm", "register_confirm", "device_to_relay",
         {"type": "register_confirm", "request_id": 3, "registration_id": registration, "totp_code": "492817"}),
        ("register_confirm_result", response("register_confirm_result"), "relay_to_device",
         {"reply_to": 3, "result": {"user_id": w.user_id}}),
        ("account_init", "account_init", "device_to_relay",
         {"type": "account_init", "request_id": 4, "user_public_key": w.user_public_key,
          "device_list": cbor.decode(w.signed1)}),
        ("empty_result", response("empty_result"), "both", {"reply_to": 4, "result": {}}),
        ("register_cancel", "register_cancel", "device_to_relay",
         {"type": "register_cancel", "request_id": 5, "registration_id": registration}),
        ("device_add_request", "device_add_request", "device_to_relay",
         {"type": "device_add_request", "request_id": 2, "email": EMAIL, "device_name": w.mac.name,
          "device_class": "computer", "key_agreement_key": w.mac.key_agreement_key,
          "key_agreement_signature": w.mac.key_agreement_signature}),
        ("device_add_request_result", response("device_add_request_result"), "relay_to_device",
         {"reply_to": 2, "result": {"pairing_id": pairing, "expires_at": TIME + 840}}),
        ("device_add_confirm", "device_add_confirm", "device_to_relay",
         {"type": "device_add_confirm", "request_id": 3, "pairing_id": pairing, "totp_code": "305561"}),
        ("device_add_confirm_result", response("device_add_confirm_result"), "relay_to_device",
         {"reply_to": 3, "result": {"user_public_key": w.user_public_key}}),
        ("device_add_pending", "device_add_pending", "relay_to_device", pending_key),
        ("device_add_pending_replaces", "device_add_pending", "relay_to_device",
         dict(pending_key, replaces_device_id=w.stranger.device_id)),
        ("device_add_approve", "device_add_approve", "device_to_relay",
         {"type": "device_add_approve", "request_id": 6, "pairing_id": pairing,
          "device_list": cbor.decode(w.signed2), "wrapped_user_key": w.wrapped_for_mac}),
        ("device_add_reject", "device_add_reject", "device_to_relay",
         {"type": "device_add_reject", "request_id": 6, "pairing_id": pairing}),
        ("device_add_result_approved", "device_add_result", "relay_to_device",
         {"type": "device_add_result", "pairing_id": pairing, "outcome": "approved",
          "device_list": cbor.decode(w.signed2), "wrapped_user_key": w.wrapped_for_mac}),
        ("device_add_result_rejected", "device_add_result", "relay_to_device",
         {"type": "device_add_result", "pairing_id": pairing, "outcome": "rejected"}),
        ("device_add_resolved", "device_add_resolved", "relay_to_device",
         {"type": "device_add_resolved", "pairing_id": pairing, "outcome": "approved",
          "resolved_by_device_id": w.pc.device_id}),
        ("device_add_resolved_expired", "device_add_resolved", "relay_to_device",
         {"type": "device_add_resolved", "pairing_id": pairing, "outcome": "expired"}),
        ("connect", "connect", "device_to_relay",
         {"type": "connect", "request_id": 7, "target_device_id": w.mac.device_id, "application": "shell"}),
        ("connect_result", response("connect_result"), "relay_to_device",
         {"reply_to": 7, "result": {"session_id": w.session_id, "session_token": w.caller_token, "leg_node": "1"}}),
        ("incoming_session", "incoming_session", "relay_to_device",
         {"type": "incoming_session", "session_id": w.session_id, "from_device_id": w.pc.device_id,
          "application": "shell", "session_token": w.target_token, "leg_node": "1"}),
        ("device_list_update", "device_list_update", "relay_to_device",
         {"type": "device_list_update", "device_list": cbor.decode(w.signed2)}),
        ("devices_status", "devices_status", "relay_to_device", {"type": "devices_status", "devices": status}),
        ("ping", "ping", "both", {"type": "ping", "request_id": 8}),
        ("bye", "bye", "both", {"type": "bye", "reason": "replaced"}),
        ("error_bad_code", "response_error", "relay_to_device", {"reply_to": 3, "error": {"code": "bad_code"}}),
        ("error_throttled", "response_error", "relay_to_device",
         {"reply_to": 3, "error": {"code": "throttled", "retry_after": 900}}),
        ("error_unavailable", "response_error", "relay_to_device",
         {"reply_to": 7, "error": {"code": "unavailable", "retry_after": 5}}),
    ]


def build_version2_values(w):
    """Priklady zprav verze 2 (parovani se zavazkem, push, schranka): (jmeno, pravidlo CDDL, smer, hodnota)."""
    pairing = w.pairing_id
    nonce_a, nonce_b = seed("pairing nonce_a"), seed("pairing nonce_b")
    commit = fmt.pairing_commit(w.mac.signing_key, w.mac.key_agreement_key, nonce_b)
    item_id = seed("mailbox item")[:16]
    box = seed("mailbox box") * 4
    request = {"type": "device_add_request", "request_id": 2, "email": EMAIL, "device_name": w.mac.name,
               "device_class": "computer", "key_agreement_key": w.mac.key_agreement_key,
               "key_agreement_signature": w.mac.key_agreement_signature, "commit": commit}
    pending = {"type": "device_add_pending", "pairing_id": pairing, "device_name": w.mac.name,
               "device_class": "computer", "signing_key": w.mac.signing_key,
               "key_agreement_key": w.mac.key_agreement_key,
               "key_agreement_signature": w.mac.key_agreement_signature, "requested_at": TIME + 540,
               "expires_at": TIME + 840, "client_address": "203.0.113.7", "commit": commit}
    item = {"item_id": item_id, "from_device_id": w.pc.device_id, "box": box, "stored_at": TIME + 600,
            "expires_at": TIME + 4200}
    return [
        ("device_add_request_commit", "device_add_request", "device_to_relay", request),
        ("device_add_pending_commit", "device_add_pending", "relay_to_device", pending),
        ("device_add_challenge", "device_add_challenge", "device_to_relay",
         {"type": "device_add_challenge", "request_id": 7, "pairing_id": pairing, "nonce_a": nonce_a}),
        ("device_add_challenged", "device_add_challenged", "relay_to_device",
         {"type": "device_add_challenged", "pairing_id": pairing, "nonce_a": nonce_a}),
        ("device_add_reveal", "device_add_reveal", "device_to_relay",
         {"type": "device_add_reveal", "request_id": 4, "pairing_id": pairing, "nonce_b": nonce_b}),
        ("device_add_revealed", "device_add_revealed", "relay_to_device",
         {"type": "device_add_revealed", "pairing_id": pairing, "nonce_b": nonce_b}),
        ("device_add_claimed", "device_add_claimed", "relay_to_device",
         {"type": "device_add_claimed", "pairing_id": pairing, "claimed_by_device_id": w.pc.device_id}),
        ("push_register", "push_register", "device_to_relay",
         {"type": "push_register", "request_id": 9, "platform": "apns", "token": "0f3a9c2b7d41e8a6"}),
        ("push_unregister", "push_unregister", "device_to_relay", {"type": "push_unregister", "request_id": 10}),
        ("mailbox_put", "mailbox_put", "device_to_relay",
         {"type": "mailbox_put", "request_id": 11, "target_device_id": w.mac.device_id, "box": box,
          "expires_in": 3600}),
        ("mailbox_put_result", response("mailbox_put_result"), "relay_to_device",
         {"reply_to": 11, "result": {"item_id": item_id, "expires_at": TIME + 4200}}),
        ("mailbox_fetch", "mailbox_fetch", "device_to_relay", {"type": "mailbox_fetch", "request_id": 12, "max_items": 64}),
        ("mailbox_fetch_result", response("mailbox_fetch_result"), "relay_to_device",
         {"reply_to": 12, "result": {"items": [item], "more": False}}),
        ("mailbox_ack", "mailbox_ack", "device_to_relay",
         {"type": "mailbox_ack", "request_id": 13, "item_ids": [item_id]}),
        ("mailbox_available", "mailbox_available", "relay_to_device", {"type": "mailbox_available", "pending_items": 1}),
        ("error_mailbox_full", "response_error", "relay_to_device", {"reply_to": 11, "error": {"code": "mailbox_full"}}),
    ] + build_version4_values(w)


def add_account_sealed(w):
    """Verze 4: ucet zapeceteny schvalujicim PC pro MacBook (obsah, associated_data, vystup)."""
    nonce_a, nonce_b = seed("pairing nonce_a"), seed("pairing nonce_b")
    user_sig = fmt.ecdsa_sign(w.user_private, fmt.add_account_signature_input(
        w.pairing_id, nonce_a, nonce_b, w.mac.signing_key, w.mac.key_agreement_key, REALM, w.user_id))
    payload = cbor.encode({"realm": REALM, "user_id": w.user_id, "nonce_a": nonce_a, "user_sig": user_sig})
    associated_data = b"ap-add-account/1" + w.pairing_id
    ephemeral, _ = p256_seed_key("add account seal ephemeral key")
    sealed, _ = fmt.seal_to_device(payload, associated_data, w.mac.device_id, w.mac.key_agreement_key, ephemeral)
    return payload, associated_data, sealed


def build_version4_values(w):
    """Priklady zprav verze 4 (pridani zarizeni vazane na ucet)."""
    pairing = w.pairing_id
    nonce_b = seed("pairing nonce_b")
    commit = fmt.pairing_commit(w.mac.signing_key, w.mac.key_agreement_key, nonce_b)
    _, _, sealed = add_account_sealed(w)
    return [
        ("device_add_request_v4", "device_add_request", "device_to_relay",
         {"type": "device_add_request", "request_id": 2, "email": EMAIL, "device_name": w.mac.name,
          "device_class": "computer", "key_agreement_key": w.mac.key_agreement_key, "commit": commit}),
        ("device_add_pending_v4", "device_add_pending", "relay_to_device",
         {"type": "device_add_pending", "pairing_id": pairing, "device_name": w.mac.name, "device_class": "computer",
          "signing_key": w.mac.signing_key, "key_agreement_key": w.mac.key_agreement_key,
          "requested_at": TIME + 540, "expires_at": TIME + 840, "client_address": "203.0.113.7", "commit": commit}),
        ("device_add_account", "device_add_account", "device_to_relay",
         {"type": "device_add_account", "request_id": 8, "pairing_id": pairing, "sealed": sealed}),
        ("device_add_account_delivered", "device_add_account_delivered", "relay_to_device",
         {"type": "device_add_account_delivered", "pairing_id": pairing, "sealed": sealed}),
        ("device_add_signed", "device_add_signed", "device_to_relay",
         {"type": "device_add_signed", "request_id": 5, "pairing_id": pairing,
          "key_agreement_signature": w.mac.key_agreement_signature}),
        ("device_add_signature", "device_add_signature", "relay_to_device",
         {"type": "device_add_signature", "pairing_id": pairing,
          "key_agreement_signature": w.mac.key_agreement_signature}),
    ]


def build_invalid_values(w):
    """Priklady, ktere schema musi odmitnout: (popis, pravidlo, hodnota)."""
    hello = {"type": "hello", "request_id": 1, "realm": REALM, "protocol_versions": [1], "device_info": w.pc.info()}
    return [
        ("nezname pole", "message", dict(hello, comment="x")),
        ("chybi povinne pole device_info", "message",
         {key: value for key, value in hello.items() if key != "device_info"}),
        ("neznamy type", "message", {"type": "hallo", "request_id": 1}),
        ("e-mail s velkym pismenem", "message",
         {"type": "device_add_request", "request_id": 2, "email": "Tomas@firma.cz", "device_name": w.mac.name,
          "device_class": "computer", "key_agreement_key": w.mac.key_agreement_key,
          "key_agreement_signature": w.mac.key_agreement_signature}),
        ("totp_code s peti cislicemi", "message",
         {"type": "register_confirm", "request_id": 3, "registration_id": w.registration_id, "totp_code": "49281"}),
        ("pairing_id kratsi nez 16 bajtu", "message",
         {"type": "device_add_reject", "request_id": 6, "pairing_id": w.pairing_id[:15]}),
        ("throttled bez retry_after", "message", {"reply_to": 3, "error": {"code": "throttled"}}),
        ("bad_code s retry_after", "message", {"reply_to": 3, "error": {"code": "bad_code", "retry_after": 900}}),
        ("neznamy kod chyby", "message", {"reply_to": 3, "error": {"code": "forbidden"}}),
        ("device_add_result rejected se seznamem", "message",
         {"type": "device_add_result", "pairing_id": w.pairing_id, "outcome": "rejected",
          "device_list": cbor.decode(w.signed2)}),
        ("device_add_resolved expired s resolved_by_device_id", "message",
         {"type": "device_add_resolved", "pairing_id": w.pairing_id, "outcome": "expired",
          "resolved_by_device_id": w.pc.device_id}),
        ("device_add_resolved approved bez resolved_by_device_id", "message",
         {"type": "device_add_resolved", "pairing_id": w.pairing_id, "outcome": "approved"}),
        ("prazdne protocol_versions", "message", dict(hello, protocol_versions=[])),
        ("device_class mimo vycet", "message", dict(hello, device_info=dict(w.pc.info(), device_class="tablet"))),
    ]


def build_messages(w):
    examples = []
    encoded = {}
    for name, rule, direction, value in build_message_values(w):
        data = cbor.encode(value)
        encoded[name] = data
        examples.append({"name": name, "rule": rule, "direction": direction, "value": readable(value),
                         "cbor": hexa(data)})
    frames = [
        {"name": "auth_frame", "rule": "auth_frame", "value": None},
        {"name": "list_state_frame", "rule": "list_state_frame",
         "value": {"device_list_version": 2, "device_list_hash": fmt.sha256(w.list2)}},
        {"name": "signed_device_list", "rule": "signed_device_list", "value": cbor.decode(w.signed2)},
    ]
    frames[0]["value"] = {"signing_key": w.pc.signing_key, "signature": w.pc.key_agreement_signature,
                          "protocol_versions": [1]}
    for item in frames:
        item["cbor"] = hexa(cbor.encode(item["value"]))
        item["value"] = readable(item["value"])
    frames[0]["note"] = "jen tvar; platny podpis je v noise-nk.json a noise-nn.json"
    public = [
        {"name": "compat_response", "rule": "compat_response",
         "request": "GET /ap/v1/compat?client_version=1.0.0",
         "json": {"compatible": True, "relay_version": "1.0.0", "minimum_client_version": "1.0.0",
                  "service_key": base64.b64encode(w.service_key).decode("ascii")}},
        {"name": "realms_response", "rule": "realms_response", "request": "GET /ap/v1/realms",
         "json": [{"name": "ap", "slots_total": 256, "slots_free": 255, "locked": False}]},
    ]
    invalid = [{"description": description, "rule": rule, "value": readable(value), "cbor": hexa(cbor.encode(value))}
               for description, rule, value in build_invalid_values(w)]
    version_2 = []
    for name, rule, direction, value in build_version2_values(w):
        version_2.append({"name": name, "rule": rule, "direction": direction, "value": readable(value),
                          "cbor": hexa(cbor.encode(value))})
    document = {
        "description": "Priklad kazde ridici zpravy v deterministickem CBOR, overeny proti "
                       "docs/protocols/ap-messages.cddl; priklady ramcu L2, verejneho API (JSON) a zprav, ktere "
                       "schema musi odmitnout.",
        "fields": {
            "rule": "pravidlo CDDL, proti kteremu se priklad overuje (a vzdy i proti pravidlu message)",
            "direction": "kdo zpravu posila",
            "value": "obsah citelne (bajty jako hex text)",
            "cbor": "zprava na drate (otevreny text ramce obalu relay)",
            "json": "telo odpovedi verejneho API",
            "version_2": "priklady zprav verze 2 (posilaji se jen po spojeni, ktere vyjednalo verzi 2)",
        },
        "messages": examples,
        "frames": frames,
        "public_api": public,
        "invalid": invalid,
        "version_2": version_2,
    }
    return document, encoded


# --- log -----------------------------------------------------------------------------------------

def log_samples(w):
    upper = lambda data: bytes(data).hex().upper()  # noqa: E731
    return {
        "relay": RELAY, "proxy": "none", "attempt": 1, "delay_seconds": 2, "leg_node": "1", "node": "1", "realm": REALM,
        "session_id": upper(w.session_id), "registration_id": upper(w.registration_id),
        "pairing_id": upper(w.pairing_id), "device_id": upper(w.pc.device_id),
        "peer_device_id": upper(w.mac.device_id), "target_device_id": upper(w.mac.device_id),
        "from_device_id": upper(w.pc.device_id), "new_device_id": upper(w.mac.device_id),
        "replaced_device_id": "", "resolved_by_device_id": upper(w.pc.device_id),
        "service_key_fingerprint": upper(fmt.fingerprint(fmt.ROLE_SERVICE, w.service_key)),
        "user_key_fingerprint": upper(fmt.fingerprint(fmt.ROLE_USER, w.user_public_key)),
        "list_hash": upper(fmt.sha256(w.list2)), "version": 2, "device_list_version": 2, "device_count": 2,
        "online_count": 1, "own_version": 3, "peer_version": 2, "protocol_version": 1, "user_id": w.user_id,
        "email_hint": fmt.email_hint(EMAIL), "expires_at": TIME + 300, "blocked_until": TIME + 900,
        "retry_after": 0, "application": "shell", "client_address": "203.0.113.7", "client_version": "1.0.0",
        "relay_version": "1.0.0", "ap_version": "1.0.0", "os_version": "Windows 11 26100", "compatible": True,
        "channel": 0, "channel_type": "session", "exit_status": 0, "attempts_left": 2, "value": "512",
        "bytes_to_target": 18250, "bytes_to_caller": 921334, "target_realm": "firma", "clean": True,
        "by_peer": False, "messages_sent": 3, "messages_received": 2, "quarantined": False,
        "address": "direct 192.0.2.7:50028", "detail": "no probe was answered within 4000 ms",
        "claimed_by_device_id": upper(w.pc.device_id), "item_id": upper(seed("mailbox item")[:16]), "size": 812,
        "count": 3, "more": False, "pending_items": 3, "request_id": 7,
    }


# Hodnoty vyctu pro priklad, kde prvni hodnota vyctu nedava smysl.
LOG_ENUM_SAMPLES = {
    ("hello_completed", "device_state"): "registered", ("hello_completed", "pending_kind"): "",
    ("hello_completed", "pending_state"): "", ("connect", "device_state"): "registered",
    ("registration_failed", "error_code"): "bad_code", ("device_add_failed", "error_code"): "bad_code",
    ("device_add_failed", "step"): "confirm", ("registration_failed", "step"): "confirm",
    ("connect_failed", "error_code"): "peer_offline", ("hello_failed", "error_code"): "realm_unknown",
    ("hello_rejected", "error_code"): "realm_unknown", ("device_add_approve_failed", "error_code"): "stale_list",
    ("device_list_accepted", "source"): "relay", ("device_list_unchanged", "source"): "relay",
    ("device_list_rejected", "source"): "relay", ("device_list_rejected", "reason"): "fork",
    ("device_list_state_exchanged", "action"): "send", ("e2e_handshake_failed", "reason"): "signature_invalid",
    ("relay_handshake_failed", "reason"): "decrypt_failed", ("relay_handshake_rejected", "reason"): "decrypt_failed",
    ("leg_rejected", "reason"): "token_invalid",
    ("control_disconnected", "reason"): "network", ("disconnect", "reason"): "peer",
    ("leg_closed", "reason"): "local", ("session_close", "reason"): "local",
    ("control_connect_failed", "reason"): "tcp", ("leg_connect_failed", "reason"): "tcp",
    ("e2e_closed", "reason"): "peer", ("direct_path_not_used", "reason"): "no_path",
    ("device_list_refused", "reason"): "older", ("register", "step"): "confirm", ("device_add", "step"): "confirm",
    ("mailbox_failed", "error_code"): "mailbox_full", ("mailbox_failed", "operation"): "mailbox_put",
    ("push_wake", "reason"): "mailbox",
}


def build_app_events():
    """Katalog udalosti aplikace (ithaca::ap::events::EventCatalog, ap_app_catalog_*, core.AppEventCatalog).

    Zpravy sklada referencni koder fmt.log_message (stejna pravidla jako log-events.json); C++ i Python
    je musi dat bajtove stejne. Jmena udalosti a kanalu jsou jen ukazka (zadna aplikace).
    """
    cd, ab = "CD" * 32, "AB" * 16
    catalog_events = [
        {"event": "app_started", "level": "INFO", "channel": "app.core", "fields": []},
        {"event": "app_grant_changed", "level": "WARNING", "channel": "app.access", "fields": [
            {"name": "peer_device_id", "type": "id32"}, {"name": "side", "type": "enum:side"},
            {"name": "granted", "type": "boolean"}, {"name": "valid_for", "type": "seconds"},
            {"name": "note", "type": "text"}]},
        {"event": "app_user_seen", "level": "DEBUG", "channel": "app.core", "fields": [
            {"name": "email_hint", "type": "text"}, {"name": "session_id", "type": "id16"},
            {"name": "count", "type": "integer"}, {"name": "user_fp", "type": "fingerprint"}]},
    ]
    by_name = {event["event"]: event for event in catalog_events}
    values = [
        ("app_started", {}),
        ("app_grant_changed", {"peer_device_id": cd, "side": "left", "granted": True, "valid_for": 28800,
                               "note": "Tom\u00e1\u0161\u016fv \"po\u010d\u00edta\u010d\" C:\\Users"}),
        ("app_grant_changed", {"peer_device_id": "", "side": "right", "granted": False, "valid_for": 0,
                               "note": "x" * 70}),
        ("app_user_seen", {"email_hint": fmt.email_hint("Tomas@Firma.cz"), "session_id": ab,
                           "count": 18446744073709551615, "user_fp": cd}),
    ]
    cases = []
    for name, fields in values:
        event = by_name[name]
        ordered = [(field["name"], fields[field["name"]]) for field in event["fields"]]
        cases.append({"event": name, "fields": fields, "channel": event["channel"], "level": event["level"],
                      "message": fmt.log_message(name, ordered)})

    def single(fields, enums=None):
        catalog = {"events": [{"event": "a", "level": "INFO", "channel": "app.x", "fields": fields}]}
        if enums is not None:
            catalog = {"enums": enums, **catalog}
        return catalog

    plain = {"event": "a", "level": "INFO", "channel": "app.x", "fields": []}
    return {
        "description": "Katalog udalosti aplikace: tentyz koder jako katalog protokolu. C++ (test_ap_events_encode) "
                       "i Python (test_api) musi dat bajtove tytez zpravy. Jmena udalosti a kanalu jsou jen ukazka.",
        "catalog": {"enums": {"side": ["left", "right"]}, "events": catalog_events},
        "cases": cases,
        "invalid_values": [
            {"description": "hodnota mimo vycet", "event": "app_grant_changed",
             "fields": {"peer_device_id": cd, "side": "middle", "granted": True, "valid_for": 1, "note": ""}},
            {"description": "id spatne delky", "event": "app_grant_changed",
             "fields": {"peer_device_id": ab, "side": "left", "granted": True, "valid_for": 1, "note": ""}},
            {"description": "chybi pole jineho typu nez text", "event": "app_user_seen",
             "fields": {"email_hint": "", "session_id": ab, "user_fp": cd}},
            {"description": "pole navic", "event": "app_started", "fields": {"extra": 1}},
            {"description": "udalost mimo katalog", "event": "app_unknown", "fields": {}},
        ],
        "invalid_catalogs": [
            {"description": "kanal protokolu", "catalog": {"events": [dict(plain, channel="ap.secure")]}},
            {"description": "dve udalosti se stejnym jmenem", "catalog": {"events": [plain, plain]}},
            {"description": "dve pole se stejnym jmenem",
             "catalog": single([{"name": "n", "type": "text"}, {"name": "n", "type": "integer"}])},
            {"description": "pole se jmenem event", "catalog": single([{"name": "event", "type": "text"}])},
            {"description": "neznamy vycet", "catalog": single([{"name": "s", "type": "enum:none"}])},
            {"description": "prazdny vycet", "catalog": single([{"name": "s", "type": "enum:e"}], {"e": []})},
            {"description": "neznamy typ", "catalog": single([{"name": "s", "type": "float"}])},
            {"description": "neznama uroven", "catalog": {"events": [dict(plain, level="LOUD")]}},
            {"description": "prazdne jmeno udalosti", "catalog": {"events": [dict(plain, event="")]}},
        ],
    }


def build_log(w):
    samples = log_samples(w)
    examples = []
    timestamp = TIME * 1000000
    for index, event in enumerate(catalog.events()):
        fields = []
        for field in event["fields"]:
            name, kind = field["name"], field["type"]
            if kind.startswith("enum:"):
                value = LOG_ENUM_SAMPLES.get((event["event"], name), catalog.ENUMS[kind[5:]][0])
            else:
                value = samples[name]
            fields.append((name, value))
        message = fmt.log_message(event["event"], fields)
        item = {"channel": event["channel"], "level": event["level"], "message": message}
        if event["channel"] in ("ap.relay", "ap.audit"):
            item["timestamp_us"] = timestamp + index * 1000
            item["relay_line"] = fmt.relay_line(item["timestamp_us"], event["level"], event["channel"], message)
        examples.append(item)
    encoding = []
    for description, fields in [
        ("uvozovka, zpetne lomitko a znaky mimo ASCII (UTF-8 primo)",
         [("relay", "relay.example.org:443"), ("value", "Tom\u00e1\u0161\u016fv \"po\u010d\u00edta\u010d\" C:\\Users")]),
        ("ridici znaky: kratke sekvence a \\u00xx malymi pismeny, U+007F primo",
         [("value", "a\tb\nc\rd\be\ff\u0001g\u001fh\u007fi")]),
        ("cisla a logicke hodnoty", [("attempt", 0), ("exit_status", 4294967295), ("compatible", False)]),
        ("text delsi nez 64 znaku Unicode se zkrati na prvnich 64", [("value", "\u017e" * 100)]),
        ("znak mimo zakladni rovinu (U+1F600) jde primo, bez nahradnich paru", [("value", "\U0001F600")]),
    ]:
        encoding.append({
            "description": description, "event": "encoding_example",
            "fields": [{"name": name, "value": value} for name, value in fields],
            "message": fmt.log_message("encoding_example", fields)})
    return {
        "description": "Deterministicky log udalosti nad ithaca::log: katalog (strojove citelny) a zlata posloupnost "
                       "(kanal, uroven, zprava) s jednou zpravou pro kazdou udalost. ap-log-events.md.",
        "fields": {
            "levels": "pouzite urovne loggeru (severity_to_string)",
            "channels": "kanaly loggeru (LogEntry.topic)",
            "enums": "vycty hodnot (\"\" = neni znamo / netyka se)",
            "events": "katalog: jmeno, uroven, kanal a pole v zavaznem poradi; typy text, integer, boolean, "
                      "seconds, id16, id32, fingerprint, enum:<vycet>",
            "examples": "pro kazdou udalost v poradi katalogu: kanal, uroven a zprava (LogEntry.message, bez konce "
                        "radku); u udalosti relay i cas loggeru a z nej odvozeny radek relay vcetne LF",
            "maximum_message_bytes": "nejdelsi mozna zprava katalogu v bajtech UTF-8 (pole na nejvetsich delkach)",
            "email_hint": "zkraceni e-mailu",
            "encoding_examples": "pravidla serializace na hodnotach; udalost encoding_example v katalogu neni",
        },
        "levels": catalog.LEVELS,
        "channels": catalog.CHANNELS,
        "enums": catalog.ENUMS,
        "events": catalog.events(),
        "maximum_message_bytes": max(maximum_message_bytes(event) for event in catalog.events()),
        "email_hint": [{"email": email, "email_hint": fmt.email_hint(email)}
                       for email in (EMAIL, "a@example.org", "jana.novakova@relay.example.org")],
        "examples": examples,
        "encoding_examples": encoding,
    }


def maximum_message_bytes(event):
    """Nejdelsi mozna zprava udalosti: texty 64 znaku po 6 bajtech (\\u00xx), cisla 20 cislic."""
    total = len('{"event":""}') + len(event["event"])
    for field in event["fields"]:
        kind = field["type"]
        if kind.startswith("enum:"):
            size = 2 + max(len(value) for value in catalog.ENUMS[kind[5:]])
        else:
            size = {"text": 2 + 6 * fmt.MAXIMUM_LOG_TEXT, "integer": 20, "seconds": 20, "boolean": 5,
                    "id16": 34, "id32": 66, "fingerprint": 66}[kind]
        total += len(',"":') + len(field["name"]) + size
    return total


# --- sestaveni, zapis a kontrola -----------------------------------------------------------------

def build_all():
    w = World()
    messages, encoded = build_messages(w)
    nk = build_noise_nk(w, encoded)
    nn = build_noise_nn(w)
    return {
        "fingerprints.json": build_fingerprints(w),
        "key-agreement-signature.json": build_key_agreement(w),
        "key-agreement-signature-account.json": build_key_agreement_account(w),
        "add-account-signature.json": build_add_account(w),
        "pairing-sas.json": build_pairing_sas(w),
        "handshake-signatures.json": build_handshake_signatures(w, nk, nn),
        "noise-public.json": build_noise_public(),
        "noise-nk.json": nk,
        "noise-nn.json": nn,
        "secret-wrap.json": build_secret_wrap(w),
        "seal-to-device.json": build_seal_to_device(w),
        "primitives.json": primitives.build(seed),
        "device-list.json": build_device_list(w),
        "messages.json": messages,
        "log-events.json": build_log(w),
        "app-events.json": build_app_events(),
        "control-flows.json": flows.build(w, sys.modules[__name__]),
    }


def render(document):
    return json.dumps(document, ensure_ascii=False, indent=2) + "\n"


def log_document_with_tables(text):
    start, end = text.find(BEGIN_MARK), text.find(END_MARK)
    if start < 0 or end < 0:
        return None
    return text[:start + len(BEGIN_MARK)] + "\n\n" + catalog.markdown_tables() + "\n" + text[end:]


def read_text(path):
    return path.read_text(encoding="utf-8").replace("\r\n", "\n")


def self_tests():
    """Kontroly nezavisle na ulozenych souborech. Vraci seznam chyb."""
    errors = []
    # RFC 6979, A.2.5: P-256, SHA-256, zprava "sample" (s normalizovano na Low-S: n - s).
    key = fmt.p256_private(0xC9AFA9D845BA75166B5C215767B1D6934E50C3DB36E89B127B8A622B120F6721)
    expected = ("efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
                "0834e36ad29a83bf2bc9385e491d6099c8fdf9d1ed67aa7ea5f51f93782857a9")
    if fmt.ecdsa_sign(key, b"sample").hex() != expected:
        errors.append("podpis neodpovida vektoru RFC 6979 A.2.5 (Low-S)")
    # Vektory RFC pro primitiva (Base32, Base45, Argon2id).
    errors += primitives.self_tests()
    # Verejne vektory Noise.
    for vector in PUBLIC_NOISE:
        handshake_hash, ciphertexts = run_public_noise(vector)
        if "expected_handshake_hash" in vector and handshake_hash.hex() != vector["expected_handshake_hash"]:
            errors.append("Noise %s: jiny hash handshaku" % vector["protocol_name"])
        if "expected_ciphertexts" in vector and [c.hex() for c in ciphertexts] != vector["expected_ciphertexts"]:
            errors.append("Noise %s: jine sifrove texty" % vector["protocol_name"])
    return errors


def cross_checks(documents):
    """Krizove kontroly proti cbor2, modulu json a CDDL. Vraci seznam chyb."""
    try:
        import cbor2
    except ImportError:
        cbor2 = None
    try:
        import pycddl
    except ImportError:
        pycddl = None

    errors = []
    messages = documents["messages.json"]

    # Vlastni koder = kanonicky koder cbor2 (nezavisla implementace, je-li nainstalovana).
    for item in messages["messages"] + messages["frames"]:
        data = bytes.fromhex(item["cbor"])
        if cbor2 is not None and cbor2.dumps(cbor2.loads(data), canonical=True) != data:
            errors.append("zprava %s neni v kanonickem tvaru podle cbor2" % item["name"])
        if cbor.encode(cbor.decode(data)) != data:
            errors.append("zprava %s neprojde vlastnim prisnym dekoderem" % item["name"])
    for item in documents["device-list.json"]["chain"]:
        data = bytes.fromhex(item["list_bytes"])
        if cbor2 is not None and cbor2.dumps(cbor2.loads(data), canonical=True) != data:
            errors.append("seznam %s neni v kanonickem tvaru podle cbor2" % item["name"])
        if cbor.encode(cbor.decode(data)) != data:
            errors.append("seznam %s neprojde vlastnim prisnym dekoderem" % item["name"])

    # Schema CDDL: vlastni prisny validator podmnoziny (ap_cddl) a nezavisle knihovna cddl (pycddl).
    # pycddl 0.6 neumi .cbor uvnitr pole, .regexp bere jako hledani a u voleb map prehlizi klice navic;
    # proto dostava schema s ukotvenymi vyrazy a bez .cbor a slouzi jen pro kladne priklady.
    schema_text = read_text(CDDL_FILE)
    schema = cddl.Schema(schema_text)
    loose_text = re.sub(r'\.regexp "([^"]*)"', r'.regexp "^(\1)$"', schema_text).replace(
        "bstr .cbor device_list", "bstr")

    def valid(rule, data):
        own = schema.valid(rule, cbor.decode(data))
        if pycddl is not None:
            try:
                pycddl.Schema("start = %s\n%s" % (rule, loose_text)).validate_cbor(data)
                other = True
            except pycddl.ValidationError:
                other = False
            if own and not other:
                errors.append("validatory se neshodnou na pravidlu %s" % rule)
        return own

    for item in messages["messages"]:
        data = bytes.fromhex(item["cbor"])
        for rule in (item["rule"], "message"):
            if not valid(rule, data):
                errors.append("zprava %s neodpovida pravidlu CDDL %s" % (item["name"], rule))
    for item in messages["version_2"]:
        data = bytes.fromhex(item["cbor"])
        for rule in (item["rule"], "message"):
            if not valid(rule, data):
                errors.append("zprava verze 2 %s neodpovida pravidlu CDDL %s" % (item["name"], rule))
    for item in messages["frames"]:
        if not valid(item["rule"], bytes.fromhex(item["cbor"])):
            errors.append("ramec %s neodpovida pravidlu CDDL %s" % (item["name"], item["rule"]))
    for item in messages["public_api"]:
        if not valid(item["rule"], cbor.encode(item["json"])):
            errors.append("odpoved %s neodpovida pravidlu CDDL %s" % (item["name"], item["rule"]))
    for item in messages["invalid"]:
        if valid(item["rule"], bytes.fromhex(item["cbor"])):
            errors.append("schema melo odmitnout: %s" % item["description"])
    for item in documents["device-list.json"]["chain"]:
        if not valid("signed_device_list", bytes.fromhex(item["signed_device_list"])):
            errors.append("seznam %s neodpovida pravidlu CDDL signed_device_list" % item["name"])
        if not valid("device_list", bytes.fromhex(item["list_bytes"])):
            errors.append("seznam %s neodpovida pravidlu CDDL device_list" % item["name"])
    checked = set()
    for flow in documents["control-flows.json"]["flows"]:
        for connection, items in flow["connections"].items():
            for index, item in enumerate(items):
                if item["cbor"] in checked:
                    continue
                checked.add(item["cbor"])
                if not valid("message", bytes.fromhex(item["cbor"])):
                    errors.append("tok %s, spojeni %s, zprava %d neodpovida pravidlu CDDL message" % (
                        flow["name"], connection, index))
    for name in ("noise-nk.json", "noise-nn.json"):
        for frame in documents[name]["frames"]:
            if frame["content"] in ("auth_frame", "list_state_frame"):
                if not valid(frame["content"], bytes.fromhex(frame["plaintext"])):
                    errors.append("%s: ramec %s neodpovida CDDL" % (name, frame["content"]))

    # Zpravy logu: vlastni koder = json.dumps bez mezer a bez prevodu do ASCII; poradi klicu podle katalogu.
    log = documents["log-events.json"]
    by_name = {event["event"]: event for event in log["events"]}
    if len(by_name) != len(log["events"]):
        errors.append("katalog logu ma dve udalosti stejneho jmena")
    for item in log["examples"] + log["encoding_examples"]:
        message = item["message"]
        parsed = json.loads(message)
        if json.dumps(parsed, ensure_ascii=False, separators=(",", ":")) != message:
            errors.append("zprava logu se lisi od json.dumps: %s" % message[:80])
        if "relay_line" in item:
            line = json.loads(item["relay_line"])
            if list(line)[:3] != ["time", "level", "component"] or item["relay_line"][-1] != "\n":
                errors.append("radek relay nema tvar time, level, component: %s" % message[:80])
            if {key: value for key, value in line.items() if key not in ("time", "level", "component")} != parsed:
                errors.append("radek relay nenese pole zpravy: %s" % message[:80])
        event = by_name.get(parsed["event"])
        if event is None:
            continue
        if list(parsed) != ["event"] + [field["name"] for field in event["fields"]]:
            errors.append("zprava udalosti %s nema pole v poradi katalogu" % parsed["event"])
        if item["level"] != event["level"] or item["channel"] != event["channel"]:
            errors.append("zprava udalosti %s ma jinou uroven nebo kanal" % parsed["event"])
        for field in event["fields"]:
            value, kind = parsed[field["name"]], field["type"]
            ok = {
                "text": isinstance(value, str), "boolean": isinstance(value, bool),
                "integer": isinstance(value, int) and not isinstance(value, bool),
                "seconds": isinstance(value, int) and not isinstance(value, bool),
            }.get(kind)
            if kind in ("id16", "id32", "fingerprint"):
                length = 32 if kind == "id16" else 64
                ok = value == "" or (len(value) == length and all(char in "0123456789ABCDEF" for char in value))
            if kind.startswith("enum:"):
                ok = value in log["enums"][kind[5:]]
            if not ok:
                errors.append("udalost %s: pole %s nema typ %s" % (parsed["event"], field["name"], kind))
    for event in log["events"]:
        if event["level"] not in log["levels"] or event["channel"] not in log["channels"]:
            errors.append("udalost %s ma neznamou uroven nebo kanal" % event["event"])
        if len(event["channel"]) > 31:
            errors.append("kanal udalosti %s je delsi nez 31 znaku" % event["event"])
    return errors


def main():
    parser = argparse.ArgumentParser(description="Zlate vektory protokolu ap.")
    parser.add_argument("--check", action="store_true", help="nic nezapisuje; overi ulozene vektory a schema")
    arguments = parser.parse_args()

    errors = self_tests()
    documents = build_all()
    errors += cross_checks(documents)

    if arguments.check:
        for name, document in documents.items():
            path = FIXTURES / name
            if not path.is_file():
                errors.append("chybi %s" % path.relative_to(ROOT).as_posix())
            elif read_text(path) != render(document):
                errors.append("%s se lisi od vystupu generatoru" % path.relative_to(ROOT).as_posix())
        extra = sorted(set(p.name for p in FIXTURES.glob("*.json")) - set(documents)) if FIXTURES.is_dir() else []
        errors += ["soubor navic: tests/fixtures/ap/%s" % name for name in extra]
        text = read_text(LOG_DOCUMENT) if LOG_DOCUMENT.is_file() else ""
        if log_document_with_tables(text) != text:
            errors.append("tabulky v docs/protocols/ap-log-events.md neodpovidaji katalogu")
    elif not errors:
        FIXTURES.mkdir(parents=True, exist_ok=True)
        for name, document in documents.items():
            with (FIXTURES / name).open("w", encoding="utf-8", newline="\n") as handle:
                handle.write(render(document))
        if LOG_DOCUMENT.is_file():
            updated = log_document_with_tables(read_text(LOG_DOCUMENT))
            if updated is None:
                errors.append("v docs/protocols/ap-log-events.md chybi znacky katalogu")
            else:
                with LOG_DOCUMENT.open("w", encoding="utf-8", newline="\n") as handle:
                    handle.write(updated)

    for error in errors:
        print("CHYBA: " + error)
    if errors:
        return 1
    count = sum(len(document.get("messages", [])) for document in documents.values())
    print("%s: %d souboru vektoru, %d zprav proti CDDL, %d udalosti logu - v poradku" % (
        "kontrola" if arguments.check else "zapsano", len(documents), count,
        len(documents["log-events.json"]["events"])))
    return 0


if __name__ == "__main__":
    sys.exit(main())
