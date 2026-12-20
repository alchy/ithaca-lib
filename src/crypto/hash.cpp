// @component crypto
// @purpose   SHA-256 (i po castech), HMAC-SHA1/256/512 a HKDF-SHA256 nad PSA Crypto.
// @depends   -
// @thread    any
#include <ithaca/crypto/hash.h>

#include "psa_support.h"

#include <array>
#include <new>
#include <string>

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

// HMAC nad zvolenym hashem PSA (doplnky hmacSha1 a hmacSha512; hmacSha256 ma vlastni kod beze zmeny).
template <size_t DigestSize>
Result<std::array<uint8_t, DigestSize>> hmacCompute(psa_algorithm_t hash_algorithm, ByteView key, ByteView data,
                                                    const char* operation) {
    detail::PsaSession session;
    if (!session.ok()) return session.error();

    // Prazdny klic = jeden nulovy bajt (PSA nulovou delku neprijme; HMAC klic doplni nulami).
    static const uint8_t zero_key[1] = {0};
    const ByteView effective_key = key.empty() ? ByteView(zero_key, 1) : key;

    const psa_algorithm_t algorithm = PSA_ALG_HMAC(hash_algorithm);
    detail::PsaKey handle;
    psa_status_t status = detail::importKey(handle, PSA_KEY_TYPE_HMAC, 0, PSA_KEY_USAGE_SIGN_MESSAGE,
                                            algorithm, effective_key);
    if (status == PSA_ERROR_NOT_SUPPORTED) {
        return makeError(ErrorCode::InvalidArgument, std::string(operation) + ": key is too long");
    }
    if (status != PSA_SUCCESS) return detail::psaError(status, operation);

    std::array<uint8_t, DigestSize> digest{};
    size_t length = 0;
    status = psa_mac_compute(handle.id(), algorithm, detail::inputPointer(data), data.size(),
                             digest.data(), digest.size(), &length);
    if (status != PSA_SUCCESS) return detail::psaError(status, operation);
    if (length != digest.size()) return detail::psaError(PSA_SUCCESS, operation);
    return digest;
}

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

Result<Sha1Digest> hmacSha1(ByteView key, ByteView data) {
    return hmacCompute<kSha1Size>(PSA_ALG_SHA_1, key, data, "hmacSha1");
}

Result<Sha512Digest> hmacSha512(ByteView key, ByteView data) {
    return hmacCompute<kSha512Size>(PSA_ALG_SHA_512, key, data, "hmacSha512");
}

// --- Sha256Stream ---------------------------------------------------------------------------------

struct Sha256Stream::State {
    psa_hash_operation_t operation = PSA_HASH_OPERATION_INIT;
    bool                 started = false;    // psa_hash_setup probehl
    bool                 finished = false;   // finish() uz byl zavolan

    // Zrusi rozpracovanou operaci PSA (vynuluje jeji stav). Volat pod zamkem komponenty.
    void abortLocked() noexcept {
        if (started) psa_hash_abort(&operation);
        operation = PSA_HASH_OPERATION_INIT;
        started = false;
    }
};

Sha256Stream::Sha256Stream() : state_(std::make_unique<State>()) {}

Sha256Stream::~Sha256Stream() {
    if (state_ && state_->started) {
        detail::PsaSession session;
        state_->abortLocked();
    }
}

Sha256Stream::Sha256Stream(Sha256Stream&& other) noexcept : state_(std::move(other.state_)) {}

Sha256Stream& Sha256Stream::operator=(Sha256Stream&& other) noexcept {
    if (this != &other) {
        if (state_ && state_->started) {
            detail::PsaSession session;
            state_->abortLocked();
        }
        state_ = std::move(other.state_);
    }
    return *this;
}

Status Sha256Stream::update(ByteView data) {
    if (!state_ || state_->finished) {
        return makeError(ErrorCode::InvalidArgument, "Sha256Stream: update after finish (call reset first)");
    }
    detail::PsaSession session;
    if (!session.ok()) return session.error();
    psa_status_t status = PSA_SUCCESS;
    if (!state_->started) {
        status = psa_hash_setup(&state_->operation, PSA_ALG_SHA_256);
        if (status != PSA_SUCCESS) return detail::psaError(status, "Sha256Stream setup");
        state_->started = true;
    }
    status = psa_hash_update(&state_->operation, detail::inputPointer(data), data.size());
    if (status != PSA_SUCCESS) {
        // Operace PSA je po chybe neplatna: proud se ukonci, aby nevznikl otisk jen casti dat.
        state_->abortLocked();
        state_->finished = true;
        return detail::psaError(status, "Sha256Stream update");
    }
    return okStatus();
}

Result<Sha256Digest> Sha256Stream::finish() {
    if (!state_ || state_->finished) {
        return makeError(ErrorCode::InvalidArgument, "Sha256Stream: finish called twice (call reset first)");
    }
    detail::PsaSession session;
    if (!session.ok()) return session.error();
    state_->finished = true;
    psa_status_t status = PSA_SUCCESS;
    if (!state_->started) {
        status = psa_hash_setup(&state_->operation, PSA_ALG_SHA_256);
        if (status != PSA_SUCCESS) return detail::psaError(status, "Sha256Stream setup");
        state_->started = true;
    }
    Sha256Digest digest{};
    size_t length = 0;
    status = psa_hash_finish(&state_->operation, digest.data(), digest.size(), &length);
    state_->abortLocked();
    if (status != PSA_SUCCESS) return detail::psaError(status, "Sha256Stream finish");
    if (length != digest.size()) return detail::psaError(PSA_SUCCESS, "Sha256Stream finish");
    return digest;
}

void Sha256Stream::reset() noexcept {
    if (!state_) {
        // Objekt, ze ktereho se presouvalo: novy stav (alokace mala; pri nedostatku pameti zustane
        // objekt ukonceny a update/finish vrati InvalidArgument).
        state_.reset(new (std::nothrow) State());
        return;
    }
    if (state_->started) {
        detail::PsaSession session;
        state_->abortLocked();
    }
    state_->finished = false;
}

}  // namespace ithaca::crypto
