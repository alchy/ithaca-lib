"""Noise NN a NK pro referencni generator vektoru apssh.

@component tools
@purpose Noise rev. 34 (NN, NK; 25519, ChaChaPoly, SHA256) psany primo podle specifikace, jen pro vektory.
@depends -
"""

import hashlib
import hmac

from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.x25519 import X25519PrivateKey, X25519PublicKey
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305

HASH_LENGTH = 32
DH_LENGTH = 32
TAG_LENGTH = 16
MAXIMUM_NONCE = (1 << 64) - 1

# Vzory: seznam zprav, kazda je seznam tokenu. Predzprava NK: staticky klic odpovidajiciho.
PATTERNS = {
    "NN": [["e"], ["e", "ee"]],
    "NK": [["e", "es"], ["e", "ee"]],
}


def x25519_public(private):
    key = X25519PrivateKey.from_private_bytes(private)
    return key.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)


def x25519(private, public):
    key = X25519PrivateKey.from_private_bytes(private)
    return key.exchange(X25519PublicKey.from_public_bytes(public))


def hkdf2(chaining_key, input_key_material):
    """HKDF ze specifikace Noise se dvema vystupy."""
    temp_key = hmac.new(chaining_key, input_key_material, hashlib.sha256).digest()
    output1 = hmac.new(temp_key, b"\x01", hashlib.sha256).digest()
    output2 = hmac.new(temp_key, output1 + b"\x02", hashlib.sha256).digest()
    return output1, output2


def nonce_bytes(counter):
    # ChaChaPoly: 4 nulove bajty a citac 64 bitu little-endian.
    return b"\x00\x00\x00\x00" + counter.to_bytes(8, "little")


class CipherState:
    def __init__(self, key=None):
        self.key = key
        self.nonce = 0

    def encrypt(self, associated_data, plaintext):
        if self.key is None:
            return plaintext
        output = ChaCha20Poly1305(self.key).encrypt(nonce_bytes(self.nonce), plaintext, associated_data)
        self.nonce += 1
        return output

    def decrypt(self, associated_data, ciphertext):
        if self.key is None:
            return ciphertext
        output = ChaCha20Poly1305(self.key).decrypt(nonce_bytes(self.nonce), ciphertext, associated_data)
        self.nonce += 1
        return output

    def rekey(self):
        # REKEY(k) = prvnich 32 bajtu ENCRYPT(k, 2^64-1, prazdna AD, 32 nul); citac se nemeni.
        self.key = ChaCha20Poly1305(self.key).encrypt(nonce_bytes(MAXIMUM_NONCE), bytes(32), b"")[:32]


class SymmetricState:
    def __init__(self, protocol_name):
        name = protocol_name.encode("ascii")
        self.hash = name.ljust(HASH_LENGTH, b"\x00") if len(name) <= HASH_LENGTH else hashlib.sha256(name).digest()
        self.chaining_key = self.hash
        self.cipher = CipherState()

    def mix_key(self, input_key_material):
        self.chaining_key, temp_key = hkdf2(self.chaining_key, input_key_material)
        self.cipher = CipherState(temp_key)

    def mix_hash(self, data):
        self.hash = hashlib.sha256(self.hash + data).digest()

    def encrypt_and_hash(self, plaintext):
        ciphertext = self.cipher.encrypt(self.hash, plaintext)
        self.mix_hash(ciphertext)
        return ciphertext

    def decrypt_and_hash(self, ciphertext):
        plaintext = self.cipher.decrypt(self.hash, ciphertext)
        self.mix_hash(ciphertext)
        return plaintext

    def split(self):
        key1, key2 = hkdf2(self.chaining_key, b"")
        return CipherState(key1), CipherState(key2)


class HandshakeState:
    """Jedna strana handshaku. Efemerni klic se predava zvenku (pevny ve vektorech)."""

    def __init__(self, pattern, initiator, prologue, ephemeral_private, static_private=None, remote_static=None):
        self.protocol_name = "Noise_%s_25519_ChaChaPoly_SHA256" % pattern
        self.messages = list(PATTERNS[pattern])
        self.initiator = initiator
        self.symmetric = SymmetricState(self.protocol_name)
        self.symmetric.mix_hash(prologue)
        self.ephemeral_private = ephemeral_private
        self.static_private = static_private
        self.remote_static = remote_static
        self.remote_ephemeral = None
        if pattern == "NK":
            # Predzprava "<- s": obe strany primichaji staticky verejny klic odpovidajiciho.
            self.symmetric.mix_hash(remote_static if initiator else x25519_public(static_private))
        self.step = 0

    def _dh(self, token):
        if token == "ee":
            return x25519(self.ephemeral_private, self.remote_ephemeral)
        # "es": efemerni klic iniciatora a staticky klic odpovidajiciho.
        if self.initiator:
            return x25519(self.ephemeral_private, self.remote_static)
        return x25519(self.static_private, self.remote_ephemeral)

    def write_message(self, payload=b""):
        output = b""
        for token in self.messages[self.step]:
            if token == "e":
                public = x25519_public(self.ephemeral_private)
                output += public
                self.symmetric.mix_hash(public)
            else:
                self.symmetric.mix_key(self._dh(token))
        output += self.symmetric.encrypt_and_hash(payload)
        self.step += 1
        return output

    def read_message(self, message):
        position = 0
        for token in self.messages[self.step]:
            if token == "e":
                self.remote_ephemeral = message[position:position + DH_LENGTH]
                position += DH_LENGTH
                self.symmetric.mix_hash(self.remote_ephemeral)
            else:
                self.symmetric.mix_key(self._dh(token))
        payload = self.symmetric.decrypt_and_hash(message[position:])
        self.step += 1
        return payload

    def finished(self):
        return self.step == len(self.messages)

    def split(self):
        """Vrati (sifra iniciator -> odpovidajici, sifra odpovidajici -> iniciator)."""
        return self.symmetric.split()

    @property
    def handshake_hash(self):
        return self.symmetric.hash
