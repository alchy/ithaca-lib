// @component crypto
// @purpose   X25519 nad PSA Crypto: par klicu a sdilene tajemstvi s odmitnutim nuloveho vysledku.
// @depends   -
// @thread    any
#include <ithaca/crypto/x25519.h>

#include "psa_support.h"

namespace ithaca::crypto {

namespace {

constexpr psa_key_type_t kKeyPairType = PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_MONTGOMERY);
constexpr size_t         kKeyBits = 255;

// Vyveze verejny klic z klice v pameti PSA.
psa_status_t exportPublicKey(const detail::PsaKey& key, X25519PublicKey& public_key) {
    size_t length = 0;
    const psa_status_t status = psa_export_public_key(key.id(), public_key.data(), public_key.size(), &length);
    if (status == PSA_SUCCESS && length != public_key.size()) return PSA_ERROR_GENERIC_ERROR;
    return status;
}

}  // namespace

Result<X25519KeyPair> x25519GenerateKeyPair() {
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, kKeyPairType);
    psa_set_key_bits(&attributes, kKeyBits);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_EXPORT);
    detail::PsaKey handle;
    psa_status_t status = psa_generate_key(&attributes, handle.out());
    if (status != PSA_SUCCESS) return detail::psaError(status, "x25519GenerateKeyPair");

    X25519KeyPair pair;
    pair.private_key = SecretBytes(kX25519KeySize);
    size_t length = 0;
    status = psa_export_key(handle.id(), pair.private_key.data(), pair.private_key.size(), &length);
    if (status != PSA_SUCCESS) return detail::psaError(status, "x25519GenerateKeyPair export");
    if (length != kX25519KeySize) return detail::psaError(PSA_SUCCESS, "x25519GenerateKeyPair export");
    status = exportPublicKey(handle, pair.public_key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "x25519GenerateKeyPair public key");
    return pair;
}

Result<X25519KeyPair> x25519KeyPairFromPrivateKey(ByteView private_key) {
    if (private_key.size() != kX25519KeySize) {
        return makeError(ErrorCode::InvalidArgument, "x25519KeyPairFromPrivateKey: private key must be 32 bytes");
    }
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    detail::PsaKey handle;
    psa_status_t status = detail::importKey(handle, kKeyPairType, kKeyBits, PSA_KEY_USAGE_EXPORT, PSA_ALG_NONE,
                                            private_key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "x25519KeyPairFromPrivateKey");

    X25519KeyPair pair;
    pair.private_key = SecretBytes(private_key);
    status = exportPublicKey(handle, pair.public_key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "x25519KeyPairFromPrivateKey public key");
    return pair;
}

Result<SecretBytes> x25519SharedSecret(ByteView private_key, ByteView peer_public_key) {
    if (private_key.size() != kX25519KeySize || peer_public_key.size() != kX25519KeySize) {
        return makeError(ErrorCode::InvalidArgument, "x25519SharedSecret: keys must be 32 bytes");
    }
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    detail::PsaKey handle;
    psa_status_t status = detail::importKey(handle, kKeyPairType, kKeyBits, PSA_KEY_USAGE_DERIVE, PSA_ALG_ECDH,
                                            private_key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "x25519SharedSecret key");

    SecretBytes secret(kX25519KeySize);
    size_t length = 0;
    status = psa_raw_key_agreement(PSA_ALG_ECDH, handle.id(), peer_public_key.data(), peer_public_key.size(),
                                   secret.data(), secret.size(), &length);
    if (status != PSA_SUCCESS) return detail::psaError(status, "x25519SharedSecret");
    if (length != kX25519KeySize) return detail::psaError(PSA_SUCCESS, "x25519SharedSecret");

    // RFC 7748, kap. 6.1: nulovy vysledek znamena bod maleho radu - tajemstvi by neslo z klicu.
    // Kontrola v konstantnim case (mbedTLS takove body odmita uz samo; tohle je pojistka).
    static const uint8_t zeros[kX25519KeySize] = {};
    if (constantTimeEqual(secret.view(), ByteView(zeros, sizeof zeros))) {
        return makeError(ErrorCode::InvalidArgument, "x25519SharedSecret: peer public key is a low-order point");
    }
    return secret;
}

}  // namespace ithaca::crypto
