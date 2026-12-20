// @component crypto
// @purpose   Zamek a inicializace PSA Crypto, prevod stavu PSA na ErrorCode, drzitel klice.
// @depends   -
// @thread    any
#include "psa_support.h"

#include <mbedtls/build_info.h>

#include <string>

#if defined(MBEDTLS_THREADING_C)
#include "ithaca_mbedtls_threading.h"
#endif

namespace ithaca::crypto::detail {

namespace {

std::mutex& psaMutex() {
    static std::mutex mutex;
    return mutex;
}

// Stav inicializace; cte a meni se jen pod zamkem psaMutex().
bool g_initialized = false;

}  // namespace

PsaSession::PsaSession() : lock_(psaMutex()) {
    if (g_initialized) return;
#if defined(MBEDTLS_THREADING_C)
    // Doplnek konfigurace od aplikace zapnul zamky mbedTLS (sdili ji dalsi cizi knihovna) a mbedTLS
    // je musi dostat pred prvnim pouzitim. Bez doplnku se tato vetev neprelozi.
    ithaca_mbedtls_threading_setup();
#endif
    // psa_crypto_init je idempotentni; po neuspechu se pri dalsim volani zkusi znovu.
    const psa_status_t status = psa_crypto_init();
    if (status != PSA_SUCCESS) {
        error_ = psaError(status, "psa_crypto_init");
        return;
    }
    g_initialized = true;
}

Error psaError(psa_status_t status, const char* operation) {
    ErrorCode   code = ErrorCode::Internal;
    const char* reason = "internal error";
    switch (status) {
        case PSA_SUCCESS:
            reason = "unexpected result";
            break;
        case PSA_ERROR_INVALID_SIGNATURE:
            code = ErrorCode::VerificationFailed;
            reason = "verification failed";
            break;
        case PSA_ERROR_INVALID_ARGUMENT:
        case PSA_ERROR_INVALID_PADDING:
            code = ErrorCode::InvalidArgument;
            reason = "invalid argument";
            break;
        case PSA_ERROR_NOT_SUPPORTED:
            code = ErrorCode::Unsupported;
            reason = "not supported";
            break;
        case PSA_ERROR_INSUFFICIENT_ENTROPY:
            reason = "insufficient entropy";
            break;
        case PSA_ERROR_INSUFFICIENT_MEMORY:
            reason = "insufficient memory";
            break;
        default:
            break;
    }
    return makeError(code, std::string(operation) + ": " + reason + " (PSA status " + std::to_string(status) + ")");
}

PsaKey::~PsaKey() { reset(); }

PsaKey::PsaKey(PsaKey&& other) noexcept : id_(other.id_) { other.id_ = 0; }

PsaKey& PsaKey::operator=(PsaKey&& other) noexcept {
    if (this != &other) {
        reset();
        id_ = other.id_;
        other.id_ = 0;
    }
    return *this;
}

void PsaKey::reset() noexcept {
    if (id_ != 0) {
        (void)psa_destroy_key(id_);
        id_ = 0;
    }
}

psa_status_t importKey(PsaKey& key, psa_key_type_t type, size_t bits, psa_key_usage_t usage,
                       psa_algorithm_t algorithm, ByteView data) {
    key.reset();
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, type);
    if (bits != 0) psa_set_key_bits(&attributes, bits);
    psa_set_key_usage_flags(&attributes, usage);
    psa_set_key_algorithm(&attributes, algorithm);
    const psa_status_t status = psa_import_key(&attributes, inputPointer(data), data.size(), key.out());
    psa_reset_key_attributes(&attributes);
    return status;
}

const uint8_t* inputPointer(ByteView data) noexcept {
    static const uint8_t empty = 0;
    return data.empty() ? &empty : data.data();
}

}  // namespace ithaca::crypto::detail
