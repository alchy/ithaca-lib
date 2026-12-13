// @component crypto
// @purpose   SHA-256, HMAC-SHA256 a HKDF-SHA256 nad PSA Crypto.
// @depends   -
// @thread    any
#include <ithaca/crypto/hash.h>

#include "psa_support.h"

namespace ithaca::crypto {

namespace {

// Spolecny postup odvozeni klice PSA: nepovinna sul, tajemstvi, nepovinne info, vystup.
Result<SecretBytes> deriveBytes(psa_algorithm_t algorithm, const ByteView* salt, ByteView secret,
                                const ByteView* info, size_t length, const char* operation) {
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    SecretBytes output(length);
    psa_key_derivation_operation_t derivation = PSA_KEY_DERIVATION_OPERATION_INIT;
    psa_status_t status = psa_key_derivation_setup(&derivation, algorithm);
    if (status == PSA_SUCCESS && salt != nullptr) {
        status = psa_key_derivation_input_bytes(&derivation, PSA_KEY_DERIVATION_INPUT_SALT,
                                                detail::inputPointer(*salt), salt->size());
    }
    if (status == PSA_SUCCESS) {
        status = psa_key_derivation_input_bytes(&derivation, PSA_KEY_DERIVATION_INPUT_SECRET,
                                                detail::inputPointer(secret), secret.size());
    }
    if (status == PSA_SUCCESS && info != nullptr) {
        status = psa_key_derivation_input_bytes(&derivation, PSA_KEY_DERIVATION_INPUT_INFO,
                                                detail::inputPointer(*info), info->size());
    }
    if (status == PSA_SUCCESS) {
        status = psa_key_derivation_output_bytes(&derivation, output.data(), output.size());
    }
    psa_key_derivation_abort(&derivation);   // vynuluje mezivysledky
    if (status != PSA_SUCCESS) return detail::psaError(status, operation);
    return output;
}

bool validHkdfLength(size_t length) noexcept { return length >= 1 && length <= kHkdfSha256MaxLength; }

}  // namespace

Result<Sha256Digest> sha256(ByteView data) {
    detail::PsaSession session;
    if (!session.ok()) return session.error();
    Sha256Digest digest{};
    size_t length = 0;
    const psa_status_t status = psa_hash_compute(PSA_ALG_SHA_256, detail::inputPointer(data), data.size(),
                                                 digest.data(), digest.size(), &length);
    if (status != PSA_SUCCESS) return detail::psaError(status, "sha256");
    if (length != digest.size()) return detail::psaError(PSA_SUCCESS, "sha256");
    return digest;
}

Result<Sha256Digest> hmacSha256(ByteView key, ByteView data) {
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    // PSA neprijme klic nulove delky. HMAC kratsi klic doplnuje nulami na delku bloku, takze
    // prazdny klic da stejny vysledek jako klic z jednoho nuloveho bajtu (RFC 2104).
    static const uint8_t zero_key[1] = {0};
    const ByteView effective_key = key.empty() ? ByteView(zero_key, 1) : key;

    const psa_algorithm_t algorithm = PSA_ALG_HMAC(PSA_ALG_SHA_256);
    detail::PsaKey handle;
    psa_status_t status = detail::importKey(handle, PSA_KEY_TYPE_HMAC, 0, PSA_KEY_USAGE_SIGN_MESSAGE,
                                            algorithm, effective_key);
    if (status == PSA_ERROR_NOT_SUPPORTED) {
        return makeError(ErrorCode::InvalidArgument, "hmacSha256: key is too long");
    }
    if (status != PSA_SUCCESS) return detail::psaError(status, "hmacSha256 key");

    Sha256Digest digest{};
    size_t length = 0;
    status = psa_mac_compute(handle.id(), algorithm, detail::inputPointer(data), data.size(),
                             digest.data(), digest.size(), &length);
    if (status != PSA_SUCCESS) return detail::psaError(status, "hmacSha256");
    if (length != digest.size()) return detail::psaError(PSA_SUCCESS, "hmacSha256");
    return digest;
}

Result<SecretBytes> hkdfSha256(ByteView salt, ByteView input_key_material, ByteView info, size_t length) {
    if (!validHkdfLength(length)) {
        return makeError(ErrorCode::InvalidArgument, "hkdfSha256: invalid output length");
    }
    return deriveBytes(PSA_ALG_HKDF(PSA_ALG_SHA_256), &salt, input_key_material, &info, length, "hkdfSha256");
}

Result<SecretBytes> hkdfSha256Extract(ByteView salt, ByteView input_key_material) {
    return deriveBytes(PSA_ALG_HKDF_EXTRACT(PSA_ALG_SHA_256), &salt, input_key_material, nullptr, kSha256Size,
                       "hkdfSha256Extract");
}

Result<SecretBytes> hkdfSha256Expand(ByteView pseudorandom_key, ByteView info, size_t length) {
    if (pseudorandom_key.size() != kSha256Size) {
        return makeError(ErrorCode::InvalidArgument, "hkdfSha256Expand: pseudorandom key must be 32 bytes");
    }
    if (!validHkdfLength(length)) {
        return makeError(ErrorCode::InvalidArgument, "hkdfSha256Expand: invalid output length");
    }
    return deriveBytes(PSA_ALG_HKDF_EXPAND(PSA_ALG_SHA_256), nullptr, pseudorandom_key, &info, length,
                       "hkdfSha256Expand");
}

}  // namespace ithaca::crypto
