// @component crypto
// @purpose   P-256 nad PSA Crypto: par klicu, deterministicky ECDSA-SHA256 (r||s), overeni, ECDH, validace bodu.
// @depends   -
// @thread    any
#include <ithaca/crypto/p256.h>

#include "psa_support.h"

#include <algorithm>

namespace ithaca::crypto {

namespace {

constexpr psa_key_type_t kKeyPairType = PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1);
constexpr psa_key_type_t kPublicKeyType = PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1);
constexpr size_t         kKeyBits = 256;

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
    return signature;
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
