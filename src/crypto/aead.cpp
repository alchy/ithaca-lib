// @component crypto
// @purpose   AEAD ChaCha20-Poly1305 a AES-256-GCM bez globalniho zamku PSA, s hygienou klicovych bufferu.
// @depends   -
// @thread    any
#include <ithaca/crypto/aead.h>

#include "psa_support.h"

#include <mbedtls/chachapoly.h>
#include <mbedtls/gcm.h>

#include <mutex>
#include <string>
#include <utility>

namespace ithaca::crypto {

namespace {

// Jednorazove zahreje detekci instrukci procesoru (AES-NI / ARMv8 Crypto Extensions) v mbedTLS,
// aby nasledna soubezna volani mbedtls_gcm_setkey bez zamku nikdy nezavodila na statickem priznaku.
void ensureHardwareFeaturesDetected() noexcept {
    static std::once_flag once;
    std::call_once(once, []() noexcept {
        static const uint8_t zero_key[kAeadKeySize] = {};
        mbedtls_gcm_context ctx;
        mbedtls_gcm_init(&ctx);
        (void)mbedtls_gcm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, zero_key, 256);
        mbedtls_gcm_free(&ctx);
        secureZero(&ctx, sizeof(ctx));
    });
}

Status checkKeySize(ByteView key, const char* operation) {
    if (key.size() != kAeadKeySize) {
        return makeError(ErrorCode::InvalidArgument, std::string(operation) + ": key must be 32 bytes");
    }
    return okStatus();
}

Status checkNonceSize(ByteView nonce, const char* operation) {
    if (nonce.size() != kAeadNonceSize) {
        return makeError(ErrorCode::InvalidArgument, std::string(operation) + ": nonce must be 12 bytes");
    }
    return okStatus();
}

// RAII drzitel rozvrzeneho klice AES-256-GCM; pri zaniku uvolni a vynuluje cely kontext na zasobniku/halde.
class ScopedGcmContext {
public:
    ScopedGcmContext() noexcept {
        ensureHardwareFeaturesDetected();
        mbedtls_gcm_init(&ctx_);
    }
    ~ScopedGcmContext() {
        mbedtls_gcm_free(&ctx_);
        secureZero(&ctx_, sizeof(ctx_));
    }
    ScopedGcmContext(const ScopedGcmContext&) = delete;
    ScopedGcmContext& operator=(const ScopedGcmContext&) = delete;

    Status setKey(ByteView key, const char* operation) {
        const int rc = mbedtls_gcm_setkey(&ctx_, MBEDTLS_CIPHER_ID_AES, key.data(), 256);
        if (rc != 0) {
            return makeError(ErrorCode::Internal,
                             std::string(operation) + ": mbedtls_gcm_setkey failed (" + std::to_string(rc) + ")");
        }
        return okStatus();
    }

    Result<std::vector<uint8_t>> seal(ByteView nonce, ByteView associated_data, ByteView plaintext,
                                      const char* operation) {
        std::vector<uint8_t> output(plaintext.size() + kAeadTagSize);
        uint8_t              empty_out = 0;
        uint8_t*             ct_ptr = plaintext.empty() ? &empty_out : output.data();
        uint8_t*             tag_ptr = output.data() + plaintext.size();
        const int rc = mbedtls_gcm_crypt_and_tag(
            &ctx_, MBEDTLS_GCM_ENCRYPT, plaintext.size(),
            nonce.data(), nonce.size(),
            detail::inputPointer(associated_data), associated_data.size(),
            detail::inputPointer(plaintext), ct_ptr,
            kAeadTagSize, tag_ptr);
        secureZero(&empty_out, sizeof(empty_out));
        if (rc != 0) {
            secureZero(output.data(), output.size());
            return makeError(ErrorCode::Internal,
                             std::string(operation) + ": AES-256-GCM encrypt failed (" + std::to_string(rc) + ")");
        }
        return output;
    }

    Result<SecretBytes> open(ByteView nonce, ByteView associated_data, ByteView ciphertext_and_tag,
                             const char* operation) {
        const size_t   plaintext_size = ciphertext_and_tag.size() - kAeadTagSize;
        SecretBytes    output(plaintext_size);
        uint8_t        empty_out = 0;
        const uint8_t* ct_ptr = plaintext_size == 0 ? detail::inputPointer(ByteView()) : ciphertext_and_tag.data();
        const uint8_t* tag_ptr = ciphertext_and_tag.data() + plaintext_size;
        uint8_t*       pt_ptr = plaintext_size == 0 ? &empty_out : output.data();
        const int rc = mbedtls_gcm_auth_decrypt(
            &ctx_, plaintext_size,
            nonce.data(), nonce.size(),
            detail::inputPointer(associated_data), associated_data.size(),
            tag_ptr, kAeadTagSize,
            ct_ptr, pt_ptr);
        secureZero(&empty_out, sizeof(empty_out));
        if (rc == MBEDTLS_ERR_GCM_AUTH_FAILED) {
            return makeError(ErrorCode::VerificationFailed, std::string(operation) + ": verification failed");
        }
        if (rc != 0) {
            return makeError(ErrorCode::Internal,
                             std::string(operation) + ": AES-256-GCM decrypt failed (" + std::to_string(rc) + ")");
        }
        return output;
    }

private:
    mbedtls_gcm_context ctx_{};
};

// RAII drzitel klice ChaCha20-Poly1305; pri zaniku uvolni a vynuluje cely kontext.
class ScopedChaChaPolyContext {
public:
    ScopedChaChaPolyContext() noexcept { mbedtls_chachapoly_init(&ctx_); }
    ~ScopedChaChaPolyContext() {
        mbedtls_chachapoly_free(&ctx_);
        secureZero(&ctx_, sizeof(ctx_));
    }
    ScopedChaChaPolyContext(const ScopedChaChaPolyContext&) = delete;
    ScopedChaChaPolyContext& operator=(const ScopedChaChaPolyContext&) = delete;

    Status setKey(ByteView key, const char* operation) {
        const int rc = mbedtls_chachapoly_setkey(&ctx_, key.data());
        if (rc != 0) {
            return makeError(ErrorCode::Internal,
                             std::string(operation) + ": mbedtls_chachapoly_setkey failed (" + std::to_string(rc) + ")");
        }
        return okStatus();
    }

    Result<std::vector<uint8_t>> seal(ByteView nonce, ByteView associated_data, ByteView plaintext,
                                      const char* operation) {
        std::vector<uint8_t> output(plaintext.size() + kAeadTagSize);
        uint8_t              empty_out = 0;
        uint8_t*             ct_ptr = plaintext.empty() ? &empty_out : output.data();
        uint8_t*             tag_ptr = output.data() + plaintext.size();
        const int rc = mbedtls_chachapoly_encrypt_and_tag(
            &ctx_, plaintext.size(), nonce.data(),
            detail::inputPointer(associated_data), associated_data.size(),
            detail::inputPointer(plaintext), ct_ptr, tag_ptr);
        secureZero(&empty_out, sizeof(empty_out));
        if (rc != 0) {
            secureZero(output.data(), output.size());
            return makeError(ErrorCode::Internal,
                             std::string(operation) + ": ChaCha20-Poly1305 encrypt failed (" + std::to_string(rc) + ")");
        }
        return output;
    }

    Result<SecretBytes> open(ByteView nonce, ByteView associated_data, ByteView ciphertext_and_tag,
                             const char* operation) {
        const size_t   plaintext_size = ciphertext_and_tag.size() - kAeadTagSize;
        SecretBytes    output(plaintext_size);
        uint8_t        empty_out = 0;
        const uint8_t* ct_ptr = plaintext_size == 0 ? detail::inputPointer(ByteView()) : ciphertext_and_tag.data();
        const uint8_t* tag_ptr = ciphertext_and_tag.data() + plaintext_size;
        uint8_t*       pt_ptr = plaintext_size == 0 ? &empty_out : output.data();
        const int rc = mbedtls_chachapoly_auth_decrypt(
            &ctx_, plaintext_size, nonce.data(),
            detail::inputPointer(associated_data), associated_data.size(),
            tag_ptr, ct_ptr, pt_ptr);
        secureZero(&empty_out, sizeof(empty_out));
        if (rc == MBEDTLS_ERR_CHACHAPOLY_AUTH_FAILED) {
            return makeError(ErrorCode::VerificationFailed, std::string(operation) + ": verification failed");
        }
        if (rc != 0) {
            return makeError(ErrorCode::Internal,
                             std::string(operation) + ": ChaCha20-Poly1305 decrypt failed (" + std::to_string(rc) + ")");
        }
        return output;
    }

private:
    mbedtls_chachapoly_context ctx_{};
};

}  // namespace

struct AeadCipher::Impl {
    std::unique_ptr<ScopedGcmContext>        gcm;
    std::unique_ptr<ScopedChaChaPolyContext> chacha;
};

AeadCipher::AeadCipher(AeadAlgorithm algorithm, std::unique_ptr<Impl> impl) noexcept
    : algorithm_(algorithm), impl_(std::move(impl)) {}

AeadCipher::~AeadCipher() = default;
AeadCipher::AeadCipher(AeadCipher&& other) noexcept = default;
AeadCipher& AeadCipher::operator=(AeadCipher&& other) noexcept = default;

Result<AeadCipher> AeadCipher::create(AeadAlgorithm algorithm, ByteView key) {
    Status key_ok = checkKeySize(key, "AeadCipher::create");
    if (!key_ok.ok()) return key_ok;

    auto impl = std::make_unique<Impl>();
    if (algorithm == AeadAlgorithm::Aes256Gcm) {
        impl->gcm = std::make_unique<ScopedGcmContext>();
        Status st = impl->gcm->setKey(key, "AeadCipher::create");
        if (!st.ok()) return st;
    } else {
        impl->chacha = std::make_unique<ScopedChaChaPolyContext>();
        Status st = impl->chacha->setKey(key, "AeadCipher::create");
        if (!st.ok()) return st;
    }
    return AeadCipher(algorithm, std::move(impl));
}

Result<std::vector<uint8_t>> AeadCipher::seal(ByteView nonce, ByteView associated_data, ByteView plaintext) {
    if (!impl_) return makeError(ErrorCode::InvalidArgument, "AeadCipher::seal: moved-from cipher");
    Status nonce_ok = checkNonceSize(nonce, "AeadCipher::seal");
    if (!nonce_ok.ok()) return nonce_ok;
    if (algorithm_ == AeadAlgorithm::Aes256Gcm) {
        return impl_->gcm->seal(nonce, associated_data, plaintext, "AeadCipher::seal");
    }
    return impl_->chacha->seal(nonce, associated_data, plaintext, "AeadCipher::seal");
}

Result<SecretBytes> AeadCipher::open(ByteView nonce, ByteView associated_data, ByteView ciphertext_and_tag) {
    if (!impl_) return makeError(ErrorCode::InvalidArgument, "AeadCipher::open: moved-from cipher");
    Status nonce_ok = checkNonceSize(nonce, "AeadCipher::open");
    if (!nonce_ok.ok()) return nonce_ok;
    if (ciphertext_and_tag.size() < kAeadTagSize) {
        return makeError(ErrorCode::InvalidArgument, "AeadCipher::open: input is shorter than the tag");
    }
    if (algorithm_ == AeadAlgorithm::Aes256Gcm) {
        return impl_->gcm->open(nonce, associated_data, ciphertext_and_tag, "AeadCipher::open");
    }
    return impl_->chacha->open(nonce, associated_data, ciphertext_and_tag, "AeadCipher::open");
}

Result<std::vector<uint8_t>> aeadSeal(AeadAlgorithm algorithm, ByteView key, ByteView nonce,
                                      ByteView associated_data, ByteView plaintext) {
    Status key_ok = checkKeySize(key, "aeadSeal");
    if (!key_ok.ok()) return key_ok;
    Status nonce_ok = checkNonceSize(nonce, "aeadSeal");
    if (!nonce_ok.ok()) return nonce_ok;

    if (algorithm == AeadAlgorithm::Aes256Gcm) {
        ScopedGcmContext ctx;
        Status st = ctx.setKey(key, "aeadSeal");
        if (!st.ok()) return st;
        return ctx.seal(nonce, associated_data, plaintext, "aeadSeal");
    }
    ScopedChaChaPolyContext ctx;
    Status st = ctx.setKey(key, "aeadSeal");
    if (!st.ok()) return st;
    return ctx.seal(nonce, associated_data, plaintext, "aeadSeal");
}

Result<SecretBytes> aeadOpen(AeadAlgorithm algorithm, ByteView key, ByteView nonce,
                             ByteView associated_data, ByteView ciphertext_and_tag) {
    Status key_ok = checkKeySize(key, "aeadOpen");
    if (!key_ok.ok()) return key_ok;
    Status nonce_ok = checkNonceSize(nonce, "aeadOpen");
    if (!nonce_ok.ok()) return nonce_ok;
    if (ciphertext_and_tag.size() < kAeadTagSize) {
        return makeError(ErrorCode::InvalidArgument, "aeadOpen: input is shorter than the tag");
    }

    if (algorithm == AeadAlgorithm::Aes256Gcm) {
        ScopedGcmContext ctx;
        Status st = ctx.setKey(key, "aeadOpen");
        if (!st.ok()) return st;
        return ctx.open(nonce, associated_data, ciphertext_and_tag, "aeadOpen");
    }
    ScopedChaChaPolyContext ctx;
    Status st = ctx.setKey(key, "aeadOpen");
    if (!st.ok()) return st;
    return ctx.open(nonce, associated_data, ciphertext_and_tag, "aeadOpen");
}

}  // namespace ithaca::crypto
