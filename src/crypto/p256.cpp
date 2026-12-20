// @component crypto
// @purpose   P-256 nad PSA Crypto: par klicu, deterministicky ECDSA-SHA256 (r||s), overeni, ECDH, validace bodu.
// @depends   -
// @thread    any
#include <ithaca/crypto/p256.h>

#include "psa_support.h"

#include <algorithm>
#include <cstring>

namespace ithaca::crypto {

namespace {

constexpr psa_key_type_t kKeyPairType = PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1);
constexpr psa_key_type_t kPublicKeyType = PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1);
constexpr size_t         kKeyBits = 256;

// Rad krivky secp256r1 (n) a polovina radu (n / 2) ve velkem endianu.
constexpr std::array<uint8_t, 32> kP256Order = {
    0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xBC, 0xE6, 0xFA, 0xAD, 0xA7, 0x17, 0x9E, 0x84, 0xF3, 0xB9, 0xCA, 0xC2, 0xFC, 0x63, 0x25, 0x51,
};
constexpr std::array<uint8_t, 32> kP256HalfOrder = {
    0x7F, 0xFF, 0xFF, 0xFF, 0x80, 0x00, 0x00, 0x00, 0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xDE, 0x73, 0x7D, 0x56, 0xD3, 0x8B, 0xCF, 0x42, 0x79, 0xDC, 0xE5, 0x61, 0x7E, 0x31, 0x92, 0xA8,
};

bool isZero32(const uint8_t* bytes) noexcept {
    uint8_t acc = 0;
    for (size_t i = 0; i < 32; ++i) acc |= bytes[i];
    return acc == 0;
}

// Porovnani a < b pro 256bitova cisla big-endian v konstantnim case.
bool lessThan32(const uint8_t* left, const uint8_t* right) noexcept {
    uint32_t borrow = 0;
    for (size_t i = 32; i-- > 0;) {
        const uint32_t diff = static_cast<uint32_t>(left[i]) - static_cast<uint32_t>(right[i]) - borrow;
        borrow = (diff >> 8) & 1u;
    }
    return borrow != 0;
}

bool parseDerScalar32(ByteView der, size_t& pos, uint8_t* out32) noexcept {
    if (pos + 3 > der.size() || der[pos] != 0x02) return false;
    const uint8_t len = der[pos + 1];
    if (len == 0 || (len & 0x80u) != 0) return false;
    pos += 2;
    if (pos + len > der.size()) return false;
    // Zaporne cislo nebo nadbytecne uvodni nuly nejsou platny DER kladneho celeho cisla.
    if ((der[pos] & 0x80u) != 0) return false;
    if (len > 1 && der[pos] == 0x00 && (der[pos + 1] & 0x80u) == 0) return false;
    ByteView magnitude = der.subspan(pos, len);
    pos += len;
    if (magnitude.size() > 1 && magnitude[0] == 0x00) magnitude = magnitude.subspan(1);
    if (magnitude.size() > 32) return false;
    std::memset(out32, 0, 32);
    std::memcpy(out32 + (32 - magnitude.size()), magnitude.data(), magnitude.size());
    return true;
}

// Podepisuje se deterministicky (RFC 6979); overeni je pro oba druhy podpisu stejne.
constexpr psa_algorithm_t kSignAlgorithm = PSA_ALG_DETERMINISTIC_ECDSA(PSA_ALG_SHA_256);
constexpr psa_algorithm_t kVerifyAlgorithm = PSA_ALG_ECDSA(PSA_ALG_SHA_256);

// Tvar nekomprimovaneho bodu SEC1; komprimovane a hybridni tvary se neprijimaji.
bool hasUncompressedShape(ByteView encoded) noexcept {
    return encoded.size() == kP256PublicKeySize && encoded[0] == 0x04;
}

// Nahraje verejny klic; PSA pri tom overi, ze bod lezi na krivce.
psa_status_t importPublicKey(detail::PsaKey& key, psa_key_usage_t usage, psa_algorithm_t algorithm,
                             ByteView encoded) {
    if (!hasUncompressedShape(encoded)) return PSA_ERROR_INVALID_ARGUMENT;
    return detail::importKey(key, kPublicKeyType, kKeyBits, usage, algorithm, encoded);
}

psa_status_t exportPublicKey(const detail::PsaKey& key, P256PublicKey& public_key) {
    size_t length = 0;
    const psa_status_t status = psa_export_public_key(key.id(), public_key.data(), public_key.size(), &length);
    if (status == PSA_SUCCESS && length != public_key.size()) return PSA_ERROR_GENERIC_ERROR;
    return status;
}

}  // namespace

Result<P256KeyPair> p256GenerateKeyPair() {
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, kKeyPairType);
    psa_set_key_bits(&attributes, kKeyBits);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_EXPORT);
    detail::PsaKey handle;
    psa_status_t status = psa_generate_key(&attributes, handle.out());
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256GenerateKeyPair");

    P256KeyPair pair;
    pair.private_key = SecretBytes(kP256PrivateKeySize);
    size_t length = 0;
    status = psa_export_key(handle.id(), pair.private_key.data(), pair.private_key.size(), &length);
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256GenerateKeyPair export");
    if (length != kP256PrivateKeySize) return detail::psaError(PSA_SUCCESS, "p256GenerateKeyPair export");
    status = exportPublicKey(handle, pair.public_key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256GenerateKeyPair public key");
    return pair;
}

Result<P256KeyPair> p256KeyPairFromPrivateKey(ByteView private_key) {
    if (private_key.size() != kP256PrivateKeySize) {
        return makeError(ErrorCode::InvalidArgument, "p256KeyPairFromPrivateKey: private key must be 32 bytes");
    }
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    detail::PsaKey handle;
    psa_status_t status = detail::importKey(handle, kKeyPairType, kKeyBits, PSA_KEY_USAGE_EXPORT, PSA_ALG_NONE,
                                            private_key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256KeyPairFromPrivateKey");

    P256KeyPair pair;
    pair.private_key = SecretBytes(private_key);
    status = exportPublicKey(handle, pair.public_key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256KeyPairFromPrivateKey public key");
    return pair;
}

Result<P256PublicKey> p256ParsePublicKey(ByteView encoded) {
    if (!hasUncompressedShape(encoded)) {
        return makeError(ErrorCode::InvalidArgument,
                         "p256ParsePublicKey: expected 65 bytes of uncompressed SEC1 (0x04 || X || Y)");
    }
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    detail::PsaKey handle;
    const psa_status_t status = importPublicKey(handle, PSA_KEY_USAGE_VERIFY_MESSAGE, kVerifyAlgorithm, encoded);
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256ParsePublicKey");

    P256PublicKey public_key{};
    std::copy(encoded.begin(), encoded.end(), public_key.begin());
    return public_key;
}

Result<P256Signature> p256Sign(ByteView private_key, ByteView message) {
    if (private_key.size() != kP256PrivateKeySize) {
        return makeError(ErrorCode::InvalidArgument, "p256Sign: private key must be 32 bytes");
    }
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    detail::PsaKey handle;
    psa_status_t status = detail::importKey(handle, kKeyPairType, kKeyBits, PSA_KEY_USAGE_SIGN_MESSAGE,
                                            kSignAlgorithm, private_key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256Sign key");

    P256Signature signature{};
    size_t length = 0;
    status = psa_sign_message(handle.id(), kSignAlgorithm, detail::inputPointer(message), message.size(),
                              signature.data(), signature.size(), &length);
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256Sign");
    if (length != signature.size()) return detail::psaError(PSA_SUCCESS, "p256Sign");
    return p256NormalizeLowS(signature);
}

Result<P256Signature> p256NormalizeLowS(const P256Signature& signature) {
    const uint8_t* r = signature.data();
    const uint8_t* s = signature.data() + 32;
    const bool r_valid = !isZero32(r) && lessThan32(r, kP256Order.data());
    const bool s_valid = !isZero32(s) && lessThan32(s, kP256Order.data());
    if (!r_valid || !s_valid) {
        return makeError(ErrorCode::VerificationFailed, "p256NormalizeLowS: r or s out of range 1..n-1");
    }
    std::array<uint8_t, 32> n_minus_s{};
    uint32_t borrow = 0;
    for (size_t i = 32; i-- > 0;) {
        const uint32_t diff = static_cast<uint32_t>(kP256Order[i]) - static_cast<uint32_t>(s[i]) - borrow;
        n_minus_s[i] = static_cast<uint8_t>(diff & 0xFFu);
        borrow = (diff >> 8) & 1u;
    }
    const uint8_t mask = lessThan32(kP256HalfOrder.data(), s) ? 0xFFu : 0x00u;
    P256Signature normalized = signature;
    for (size_t i = 0; i < 32; ++i) {
        normalized[32 + i] = static_cast<uint8_t>((normalized[32 + i] & ~mask) | (n_minus_s[i] & mask));
    }
    secureZero(n_minus_s.data(), n_minus_s.size());
    return normalized;
}

Result<P256Signature> p256DerToRaw64LowS(ByteView der_signature) {
    if (der_signature.size() < 8 || der_signature[0] != 0x30) {
        return makeError(ErrorCode::Format, "p256DerToRaw64LowS: expected ASN.1 DER SEQUENCE");
    }
    const uint8_t seq_len = der_signature[1];
    if ((seq_len & 0x80u) != 0 || der_signature.size() != 2u + static_cast<size_t>(seq_len)) {
        return makeError(ErrorCode::Format, "p256DerToRaw64LowS: invalid DER SEQUENCE length or trailing bytes");
    }
    size_t pos = 2;
    P256Signature raw{};
    if (!parseDerScalar32(der_signature, pos, raw.data()) ||
        !parseDerScalar32(der_signature, pos, raw.data() + 32) ||
        pos != der_signature.size()) {
        return makeError(ErrorCode::Format, "p256DerToRaw64LowS: invalid DER INTEGER encoding");
    }
    return p256NormalizeLowS(raw);
}

Status p256Verify(ByteView public_key, ByteView message, ByteView signature) {
    if (signature.size() != kP256SignatureSize) {
        return makeError(ErrorCode::InvalidArgument, "p256Verify: signature must be 64 bytes (r || s)");
    }
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    detail::PsaKey handle;
    psa_status_t status = importPublicKey(handle, PSA_KEY_USAGE_VERIFY_MESSAGE, kVerifyAlgorithm, public_key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256Verify public key");

    const uint8_t* r = signature.data();
    const uint8_t* s = signature.data() + 32;
    const bool r_valid = !isZero32(r) && lessThan32(r, kP256Order.data());
    const bool s_low = !isZero32(s) && !lessThan32(kP256HalfOrder.data(), s);
    if (!r_valid || !s_low) {
        return makeError(ErrorCode::VerificationFailed,
                         "p256Verify: non-canonical signature (expected 1 <= r < n and 1 <= s <= n/2)");
    }

    status = psa_verify_message(handle.id(), kVerifyAlgorithm, detail::inputPointer(message), message.size(),
                                signature.data(), signature.size());
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256Verify");
    return okStatus();
}

Result<SecretBytes> p256SharedSecret(ByteView private_key, ByteView peer_public_key) {
    if (private_key.size() != kP256PrivateKeySize) {
        return makeError(ErrorCode::InvalidArgument, "p256SharedSecret: private key must be 32 bytes");
    }
    if (!hasUncompressedShape(peer_public_key)) {
        return makeError(ErrorCode::InvalidArgument,
                         "p256SharedSecret: peer public key must be 65 bytes of uncompressed SEC1");
    }
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    detail::PsaKey handle;
    psa_status_t status = detail::importKey(handle, kKeyPairType, kKeyBits, PSA_KEY_USAGE_DERIVE, PSA_ALG_ECDH,
                                            private_key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256SharedSecret key");

    // PSA verejny klic protejsku pred vypoctem overi: bod mimo krivku = PSA_ERROR_INVALID_ARGUMENT.
    SecretBytes secret(kP256SharedSecretSize);
    size_t length = 0;
    status = psa_raw_key_agreement(PSA_ALG_ECDH, handle.id(), peer_public_key.data(), peer_public_key.size(),
                                   secret.data(), secret.size(), &length);
    if (status != PSA_SUCCESS) return detail::psaError(status, "p256SharedSecret");
    if (length != kP256SharedSecretSize) return detail::psaError(PSA_SUCCESS, "p256SharedSecret");
    return secret;
}

}  // namespace ithaca::crypto
