"""Referencni vektory primitiv pod protokolem ap: kodovani textu, hashe, HMAC a Argon2id.

@component tools
@purpose Z pevnych seminek vyrobi vektory Base32, Crockford, Base45, BLAKE2b, HMAC-SHA1/512, SHA-256 a Argon2id nezavislymi implementacemi Pythonu.
@depends -

Nezavisle implementace: base64 (Base32 RFC 4648), hashlib (BLAKE2b, SHA-256), hmac a cryptography
(Argon2id nad OpenSSL). Crockford je prevod abecedy vystupu base64.b32encode (stejne poradi bitu)
a Base45 je primy prepis RFC 9285, kap. 4. Neni to implementace pro provoz.
"""

import base64
import hashlib
import hmac

from cryptography.hazmat.primitives.kdf.argon2 import Argon2id

_RFC4648 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"
_CROCKFORD = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"
_BASE45 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:"


def base32(data, padding=True):
    text = base64.b32encode(data).decode("ascii")
    return text if padding else text.rstrip("=")


def crockford(data):
    return base32(data, padding=False).translate(str.maketrans(_RFC4648, _CROCKFORD))


def base45(data):
    out = []
    for index in range(0, len(data) - 1, 2):
        value = data[index] * 256 + data[index + 1]
        out += [_BASE45[value % 45], _BASE45[value // 45 % 45], _BASE45[value // 2025]]
    if len(data) % 2:
        out += [_BASE45[data[-1] % 45], _BASE45[data[-1] // 45]]
    return "".join(out)


def argon2id(password, salt, memory_kib, iterations, parallelism, length, secret=b"", associated_data=b""):
    return Argon2id(salt=salt, length=length, iterations=iterations, lanes=parallelism, memory_cost=memory_kib,
                    secret=secret or None, ad=associated_data or None).derive(password)


def build(seed):
    """Dokument vektoru; `seed(label)` vraci 32 pevnych bajtu."""
    def stream(label, size):
        out = b""
        counter = 0
        while len(out) < size:
            out += seed("%s %d" % (label, counter))
            counter += 1
        return out[:size]

    encodings = []
    for size in (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 16, 20, 32, 33):
        value = stream("encoding", size)
        encodings.append({"bytes": value.hex(), "base32": base32(value), "base32_unpadded": base32(value, False),
                          "crockford": crockford(value), "base45": base45(value)})

    hashes = []
    for size in (0, 1, 64, 128, 129, 1000):
        message = stream("hash message", size)
        key = seed("hash key %d" % size)
        hashes.append({
            "message": message.hex(),
            "key": key.hex(),
            "sha256": hashlib.sha256(message).hexdigest(),
            "blake2b_64": hashlib.blake2b(message).hexdigest(),
            "blake2b_32": hashlib.blake2b(message, digest_size=32).hexdigest(),
            "blake2b_keyed_64": hashlib.blake2b(message, key=key + key).hexdigest(),
            "blake2b_keyed_20": hashlib.blake2b(message, digest_size=20, key=key[:16]).hexdigest(),
            "hmac_sha1": hmac.new(key, message, hashlib.sha1).hexdigest(),
            "hmac_sha512": hmac.new(key, message, hashlib.sha512).hexdigest(),
        })

    kdf = []
    for memory_kib, iterations, parallelism, length in ((19456, 2, 1, 32), (65536, 3, 4, 32), (64, 1, 2, 64)):
        password = seed("argon2id password %d" % memory_kib)[:12]
        salt = seed("argon2id salt %d" % memory_kib)[:16]
        kdf.append({"password": password.hex(), "salt": salt.hex(), "memory_kib": memory_kib,
                    "iterations": iterations, "parallelism": parallelism, "output_size": length,
                    "key": argon2id(password, salt, memory_kib, iterations, parallelism, length).hex()})

    return {
        "description": "Primitiva pod protokolem ap (komponenty core a crypto): Base32 RFC 4648, Crockford Base32 "
                       "(poradi bitu RFC 4648), Base45 RFC 9285, SHA-256, BLAKE2b RFC 7693, HMAC-SHA1/512 a "
                       "Argon2id RFC 9106 z nezavislych implementaci Pythonu (base64, hashlib, hmac, cryptography).",
        "fields": {
            "encodings": "bajty a jejich zapis: base32 (s vyplni '='), base32_unpadded, crockford, base45",
            "hashes": "zprava, klic 32 B a vysledky; blake2b_keyed_64 ma klic 64 B (klic || klic), "
                      "blake2b_keyed_20 klic 16 B (prvnich 16 B klice)",
            "argon2id": "heslo, sul, parametry (memory_kib, iterations, parallelism) a klic output_size B; "
                        "19456/2/1 a 65536/3/4 jsou parametry, ktere pouzivaji aplikace",
        },
        "encodings": encodings,
        "hashes": hashes,
        "argon2id": kdf,
    }


def self_tests():
    """Vektory z RFC; vraci seznam chyb."""
    errors = []
    if base32(b"foobar") != "MZXW6YTBOI======":
        errors.append("Base32 neodpovida RFC 4648, kap. 10")
    for value, expected in ((b"AB", "BB8"), (b"Hello!!", "%69 VD92EX0"), (b"base-45", "UJCLQE7W581"),
                            (b"ietf!", "QED8WEX0")):
        if base45(value) != expected:
            errors.append("Base45 neodpovida RFC 9285, kap. 4.3: %r" % value)
    tag = argon2id(b"\x01" * 32, b"\x02" * 16, 32, 3, 4, 32, b"\x03" * 8, b"\x04" * 12)
    if tag.hex() != "0d640df58d78766c08c037a34a8b53c9d01ef0452d75b65eb52520e96b01e659":
        errors.append("Argon2id neodpovida RFC 9106, kap. 5.3")
    return errors
