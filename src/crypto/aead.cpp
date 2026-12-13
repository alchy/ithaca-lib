// @component crypto
// @purpose   AEAD ChaCha20-Poly1305 a AES-256-GCM nad PSA Crypto (seal / open).
// @depends   -
// @thread    any
#include <ithaca/crypto/aead.h>

#include "psa_support.h"

#include <string>

namespace ithaca::crypto {

namespace {

struct AeadParameters {
    psa_key_type_t  key_type;
    psa_algorithm_t algorithm;
};

AeadParameters parametersOf(AeadAlgorithm algorithm) noexcept {
    if (algorithm == AeadAlgorithm::Aes256Gcm) return {PSA_KEY_TYPE_AES, PSA_ALG_GCM};
    return {PSA_KEY_TYPE_CHACHA20, PSA_ALG_CHACHA20_POLY1305};
}

Status checkSizes(ByteView key, ByteView nonce, const char* operation) {
    if (key.size() != kAeadKeySize) {
        return makeError(ErrorCode::InvalidArgument, std::string(operation) + ": key must be 32 bytes");
    }
    if (nonce.size() != kAeadNonceSize) {
        return makeError(ErrorCode::InvalidArgument, std::string(operation) + ": nonce must be 12 bytes");
    }
    return okStatus();
}

}  // namespace

Result<std::vector<uint8_t>> aeadSeal(AeadAlgorithm algorithm, ByteView key, ByteView nonce,
                                      ByteView associated_data, ByteView plaintext) {
    Status sizes = checkSizes(key, nonce, "aeadSeal");
    if (!sizes.ok()) return sizes;
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    const AeadParameters parameters = parametersOf(algorithm);
    detail::PsaKey handle;
    psa_status_t status = detail::importKey(handle, parameters.key_type, 0, PSA_KEY_USAGE_ENCRYPT,
                                            parameters.algorithm, key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "aeadSeal key");

    std::vector<uint8_t> output(plaintext.size() + kAeadTagSize);
    size_t length = 0;
    status = psa_aead_encrypt(handle.id(), parameters.algorithm, nonce.data(), nonce.size(),
                              detail::inputPointer(associated_data), associated_data.size(),
                              detail::inputPointer(plaintext), plaintext.size(),
                              output.data(), output.size(), &length);
    if (status != PSA_SUCCESS) return detail::psaError(status, "aeadSeal");
    if (length != output.size()) return detail::psaError(PSA_SUCCESS, "aeadSeal");
    return output;
}

Result<SecretBytes> aeadOpen(AeadAlgorithm algorithm, ByteView key, ByteView nonce,
                             ByteView associated_data, ByteView ciphertext_and_tag) {
    Status sizes = checkSizes(key, nonce, "aeadOpen");
    if (!sizes.ok()) return sizes;
    if (ciphertext_and_tag.size() < kAeadTagSize) {
        return makeError(ErrorCode::InvalidArgument, "aeadOpen: input is shorter than the tag");
    }
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    const AeadParameters parameters = parametersOf(algorithm);
    detail::PsaKey handle;
    psa_status_t status = detail::importKey(handle, parameters.key_type, 0, PSA_KEY_USAGE_DECRYPT,
                                            parameters.algorithm, key);
    if (status != PSA_SUCCESS) return detail::psaError(status, "aeadOpen key");

    const size_t plaintext_size = ciphertext_and_tag.size() - kAeadTagSize;
    SecretBytes  output(plaintext_size);
    uint8_t      empty_output = 0;   // PSA chce platnou adresu i pro prazdny vystup
    size_t       length = 0;
    status = psa_aead_decrypt(handle.id(), parameters.algorithm, nonce.data(), nonce.size(),
                              detail::inputPointer(associated_data), associated_data.size(),
                              ciphertext_and_tag.data(), ciphertext_and_tag.size(),
                              plaintext_size == 0 ? &empty_output : output.data(), plaintext_size, &length);
    if (status != PSA_SUCCESS) return detail::psaError(status, "aeadOpen");
    if (length != plaintext_size) return detail::psaError(PSA_SUCCESS, "aeadOpen");
    return output;
}

}  // namespace ithaca::crypto
