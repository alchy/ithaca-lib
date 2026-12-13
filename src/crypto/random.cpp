// @component crypto
// @purpose   Bezpecna nahoda z generatoru PSA Crypto (CTR-DRBG nad entropii systemu).
// @depends   -
// @thread    any
#include <ithaca/crypto/random.h>

#include "psa_support.h"

namespace ithaca::crypto {

Status randomBytes(std::span<uint8_t> output) {
    if (output.empty()) return okStatus();
    detail::PsaSession session;
    if (!session.ok()) return session.error();
    const psa_status_t status = psa_generate_random(output.data(), output.size());
    if (status != PSA_SUCCESS) {
        secureZero(output.data(), output.size());
        return detail::psaError(status, "randomBytes");
    }
    return okStatus();
}

Result<SecretBytes> randomSecret(size_t size) {
    SecretBytes secret(size);
    Status status = randomBytes(secret.mutableView());
    if (!status.ok()) return status;
    return secret;
}

}  // namespace ithaca::crypto
