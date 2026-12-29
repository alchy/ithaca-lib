// @component crypto
// @purpose   Implementace adapteru crypto::DeviceKeys nad C tabulkou ap_device_keys_callbacks.
// @depends   -
// @thread    any
#include <ithaca/crypto/c_device_keys.h>

#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/secret_bytes.h>

#include <array>
#include <atomic>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

namespace ithaca::crypto {

namespace {

Error invalid(const char* message) { return makeError(ErrorCode::InvalidArgument, message); }

class CallbackDeviceKeys final : public DeviceKeys {
public:
    static Result<std::shared_ptr<CallbackDeviceKeys>> create(const ap_device_keys_callbacks* callbacks) {
        if (callbacks == nullptr) return invalid("callbacks is NULL");
        if (callbacks->signing_public_key == nullptr || callbacks->agreement_public_key == nullptr ||
            callbacks->sign == nullptr || callbacks->agree == nullptr) {
            return invalid("signing_public_key, agreement_public_key, sign and agree callbacks are required");
        }
        std::array<uint8_t, kP256PublicKeySize> signing_raw{};
        const int32_t sig_rc = callbacks->signing_public_key(callbacks->user_data, signing_raw.data(), signing_raw.size());
        if (sig_rc != AP_OK) {
            return makeError(ErrorCode::Device, "external device keys signing_public_key callback failed");
        }
        const Result<P256PublicKey> signing_key = p256ParsePublicKey(signing_raw);
        if (!signing_key.ok()) return signing_key.error();

        std::array<uint8_t, kP256PublicKeySize> agree_raw{};
        const int32_t agree_rc = callbacks->agreement_public_key(callbacks->user_data, agree_raw.data(), agree_raw.size());
        if (agree_rc != AP_OK) {
            return makeError(ErrorCode::Device, "external device keys agreement_public_key callback failed");
        }
        const Result<P256PublicKey> agree_key = p256ParsePublicKey(agree_raw);
        if (!agree_key.ok()) return agree_key.error();

        std::string store_name = "external";
        if (callbacks->key_store_name != nullptr) {
            const char* name = callbacks->key_store_name(callbacks->user_data);
            if (name != nullptr && name[0] != '\0') store_name = name;
        }
        return std::shared_ptr<CallbackDeviceKeys>(
            new CallbackDeviceKeys(*callbacks, signing_key.value(), agree_key.value(), std::move(store_name)));
    }

    ~CallbackDeviceKeys() override {
        if (armed_.load(std::memory_order_acquire) && callbacks_.destroy != nullptr) {
            callbacks_.destroy(callbacks_.user_data);
        }
        secureZero(&callbacks_, sizeof(callbacks_));
    }

    void arm() noexcept { armed_.store(true, std::memory_order_release); }

    const std::string& keyStoreName() const noexcept { return key_store_name_; }

    Result<P256Signature> sign(ByteView message) override {
        P256Signature signature{};
        struct WipeGuard {
            uint8_t* ptr;
            size_t   len;
            ~WipeGuard() { secureZero(ptr, len); }
        } wipe_sig{signature.data(), signature.size()};

        const uint8_t dummy = 0;
        const uint8_t* ptr = message.empty() ? &dummy : message.data();
        const int32_t rc = callbacks_.sign(callbacks_.user_data, ptr, message.size(), signature.data(), signature.size());
        if (rc != AP_OK) {
            return makeError(ErrorCode::Device, "external device keys sign callback failed");
        }
        Result<P256Signature> normalized = p256NormalizeLowS(signature);
        if (!normalized.ok()) return normalized.error();
        return normalized.take();
    }

    P256PublicKey signingPublicKey() const override { return signing_public_key_; }

    Result<SecretBytes> agree(ByteView peer_public_key) override {
        if (peer_public_key.size() != kP256PublicKeySize) {
            return invalid("peer_public_key must be 65 bytes");
        }
        const Result<P256PublicKey> validated = p256ParsePublicKey(peer_public_key);
        if (!validated.ok()) return validated.error();

        SecretBytes secret(kP256SharedSecretSize);
        std::array<uint8_t, kP256SharedSecretSize> raw_secret{};
        struct WipeGuard {
            uint8_t* ptr;
            size_t   len;
            ~WipeGuard() { secureZero(ptr, len); }
        } wipe_raw{raw_secret.data(), raw_secret.size()};

        const int32_t rc = callbacks_.agree(callbacks_.user_data, peer_public_key.data(), peer_public_key.size(),
                                            raw_secret.data(), raw_secret.size());
        if (rc != AP_OK) {
            return makeError(ErrorCode::Device, "external device keys agree callback failed");
        }
        static constexpr std::array<uint8_t, kP256SharedSecretSize> kZero32{};
        if (constantTimeEqual(raw_secret, kZero32)) {
            return makeError(ErrorCode::Device, "external device keys agree returned all-zero secret");
        }
        std::memcpy(secret.mutableView().data(), raw_secret.data(), raw_secret.size());
        return secret;
    }

    P256PublicKey keyAgreementPublicKey() const override { return agreement_public_key_; }

    Status deleteStoredKeys() override {
        if (callbacks_.delete_keys == nullptr) {
            return makeError(ErrorCode::Unsupported, "external device keys do not support delete_keys");
        }
        const int32_t rc = callbacks_.delete_keys(callbacks_.user_data);
        if (rc == AP_OK) return okStatus();
        const ErrorCode mapped =
            (rc >= 1 && rc <= static_cast<int32_t>(ErrorCode::VerificationFailed)) ? static_cast<ErrorCode>(rc)
                                                                                    : ErrorCode::Device;
        return makeError(mapped, "external device keys delete_keys callback failed");
    }

private:
    CallbackDeviceKeys(ap_device_keys_callbacks callbacks, P256PublicKey signing_public_key,
                       P256PublicKey agreement_public_key, std::string key_store_name)
        : callbacks_(callbacks),
          signing_public_key_(signing_public_key),
          agreement_public_key_(agreement_public_key),
          key_store_name_(std::move(key_store_name)) {}

    ap_device_keys_callbacks callbacks_{};
    P256PublicKey            signing_public_key_{};
    P256PublicKey            agreement_public_key_{};
    std::string              key_store_name_;
    std::atomic<bool>        armed_{false};
};

}  // namespace

Result<std::shared_ptr<DeviceKeys>> makeCallbackDeviceKeys(const ap_device_keys_callbacks* callbacks,
                                                           std::string& out_key_store_name,
                                                           std::function<void()>& out_arm) {
    auto created = CallbackDeviceKeys::create(callbacks);
    if (!created.ok()) return created.error();
    std::shared_ptr<CallbackDeviceKeys> ptr = created.take();
    out_key_store_name = ptr->keyStoreName();
    // weak_ptr: drzeni `out_arm` ve vnejsim rozsahu nesmi prodlouzit zivotnost adapteru.
    std::weak_ptr<CallbackDeviceKeys> weak = ptr;
    out_arm = [weak]() noexcept {
        if (const std::shared_ptr<CallbackDeviceKeys> live = weak.lock()) live->arm();
    };
    return std::static_pointer_cast<DeviceKeys>(std::move(ptr));
}

}  // namespace ithaca::crypto
