// @component ap_secure
// @purpose   Implementace obaleni tajemstvi (ECDH P-256, HKDF-SHA256, AES-256-GCM) a obaleneho uzivatelskeho klice.
// @depends   crypto
// @thread    any
#include <ithaca/ap/secure/secret_wrap.h>

#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/hash.h>

#include <array>

namespace ithaca::ap::secure {

namespace {

constexpr std::string_view kWrapContext = "ap-wrap/1";
constexpr size_t kPurposeMaxSize = 64;
constexpr size_t kUserIdMaxSize = 255;
constexpr int kEphemeralAttempts = 8;   // nahodnych 32 B je platny skalar P-256 prakticky vzdy napoprve

bool validPurpose(std::string_view purpose) noexcept {
    if (purpose.empty() || purpose.size() > kPurposeMaxSize) return false;
    for (const char c : purpose) {
        const bool allowed = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '/' || c == '-';
        if (!allowed) return false;
    }
    return true;
}

// user_id je ASCII bez ridicich znaku (tvar hlida schema zprav; tady jen to, co potrebuje info).
bool validUserId(std::string_view user_id) noexcept {
    if (user_id.empty() || user_id.size() > kUserIdMaxSize) return false;
    for (const char c : user_id) {
        if (c < 0x21 || c > 0x7E) return false;
    }
    return true;
}

// L(x) = delka x jako 2 B big-endian || x.
void appendPrefixed(std::vector<uint8_t>& out, ByteView data) {
    out.push_back(static_cast<uint8_t>(data.size() >> 8));
    out.push_back(static_cast<uint8_t>(data.size() & 0xFF));
    out.insert(out.end(), data.begin(), data.end());
}

ByteView bytesOf(std::string_view text) noexcept {
    return ByteView(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

std::vector<uint8_t> wrapInfo(std::string_view user_id, const DeviceId& recipient_device_id, std::string_view purpose,
                              ByteView ephemeral_public_key, const crypto::P256PublicKey& key_agreement_key) {
    std::vector<uint8_t> info(kWrapContext.begin(), kWrapContext.end());
    appendPrefixed(info, bytesOf(user_id));
    appendPrefixed(info, recipient_device_id);
    appendPrefixed(info, bytesOf(purpose));
    appendPrefixed(info, ephemeral_public_key);
    appendPrefixed(info, key_agreement_key);
    return info;
}

Result<crypto::SecretBytes> wrapKey(ByteView shared_secret, ByteView info) {
    return crypto::hkdfSha256(ByteView(), shared_secret, info, crypto::kAeadKeySize);
}

// Jednorazovy par P-256 z portu nahody.
Result<crypto::P256KeyPair> ephemeralKeyPair(RandomSource& random) {
    for (int attempt = 0; attempt < kEphemeralAttempts; ++attempt) {
        crypto::SecretBytes scalar(crypto::kP256PrivateKeySize);
        const Status status = random.fill(scalar.mutableView());
        if (!status.ok()) return status;
        Result<crypto::P256KeyPair> pair = crypto::p256KeyPairFromPrivateKey(scalar.view());
        if (pair.ok() || pair.error().code != ErrorCode::InvalidArgument) return pair;
    }
    return makeError(ErrorCode::Internal, "random source did not give a valid P-256 scalar");
}

}  // namespace

Result<std::vector<uint8_t>> wrapSecret(ByteView secret, std::string_view user_id, const DeviceId& recipient_device_id,
                                        std::string_view purpose, const crypto::P256PublicKey& key_agreement_key,
                                        RandomSource* random) {
    if (secret.empty() || secret.size() > kWrappedSecretMaxSize - kWrapOverhead) {
        return makeError(ErrorCode::InvalidArgument, "secret to wrap must have 1 to 4015 bytes");
    }
    if (!validPurpose(purpose)) return makeError(ErrorCode::InvalidArgument, "wrap purpose must be 1 to 64 characters [a-z0-9./-]");
    if (!validUserId(user_id)) return makeError(ErrorCode::InvalidArgument, "wrap user_id must be printable ASCII");

    Result<crypto::P256KeyPair> ephemeral = ephemeralKeyPair(random != nullptr ? *random : systemRandomSource());
    if (!ephemeral.ok()) return ephemeral.error();
    const Result<crypto::SecretBytes> shared =
        crypto::p256SharedSecret(ephemeral.value().private_key.view(), key_agreement_key);
    if (!shared.ok()) return shared.error();
    const std::vector<uint8_t> info =
        wrapInfo(user_id, recipient_device_id, purpose, ephemeral.value().public_key, key_agreement_key);
    const Result<crypto::SecretBytes> key = wrapKey(shared.value().view(), info);
    if (!key.ok()) return key.error();

    const std::array<uint8_t, crypto::kAeadNonceSize> nonce{};   // klic je jednorazovy, nonce pevny
    const Result<std::vector<uint8_t>> sealed =
        crypto::aeadSeal(crypto::AeadAlgorithm::Aes256Gcm, key.value().view(), nonce, ByteView(), secret);
    if (!sealed.ok()) return sealed.error();

    std::vector<uint8_t> wrapped(ephemeral.value().public_key.begin(), ephemeral.value().public_key.end());
    wrapped.insert(wrapped.end(), sealed.value().begin(), sealed.value().end());
    return wrapped;
}

Result<crypto::SecretBytes> unwrapSecret(ByteView wrapped, std::string_view user_id, std::string_view purpose,
                                         crypto::DeviceKeys& device_keys) {
    if (wrapped.size() < kWrapOverhead + 1 || wrapped.size() > kWrappedSecretMaxSize) {
        return makeError(ErrorCode::InvalidArgument, "wrapped secret must have 82 to 4096 bytes");
    }
    if (!validPurpose(purpose)) return makeError(ErrorCode::InvalidArgument, "wrap purpose must be 1 to 64 characters [a-z0-9./-]");
    if (!validUserId(user_id)) return makeError(ErrorCode::InvalidArgument, "wrap user_id must be printable ASCII");

    const ByteView ephemeral_public_key = wrapped.first(crypto::kP256PublicKeySize);
    // Jednorazovy klic musi byt platny bod; jinak se obal zahodi.
    if (!crypto::p256ParsePublicKey(ephemeral_public_key).ok()) {
        return makeError(ErrorCode::VerificationFailed, "wrapped secret: ephemeral key is not a valid P-256 point");
    }
    const Result<DeviceId> device_id = deviceIdOf(device_keys.signingPublicKey());
    if (!device_id.ok()) return device_id.error();
    const Result<crypto::SecretBytes> shared = device_keys.agree(ephemeral_public_key);
    if (!shared.ok()) return shared.error();
    const std::vector<uint8_t> info =
        wrapInfo(user_id, device_id.value(), purpose, ephemeral_public_key, device_keys.keyAgreementPublicKey());
    const Result<crypto::SecretBytes> key = wrapKey(shared.value().view(), info);
    if (!key.ok()) return key.error();

    const std::array<uint8_t, crypto::kAeadNonceSize> nonce{};
    return crypto::aeadOpen(crypto::AeadAlgorithm::Aes256Gcm, key.value().view(), nonce, ByteView(),
                            wrapped.subspan(crypto::kP256PublicKeySize));
}

Result<std::vector<uint8_t>> wrapUserKey(ByteView user_private_key, std::string_view realm, std::string_view user_id,
                                         const crypto::P256PublicKey& recipient_signing_key,
                                         const crypto::P256PublicKey& recipient_key_agreement_key,
                                         const crypto::P256Signature& recipient_key_agreement_signature,
                                         RandomSource* random) {
    if (user_private_key.size() != crypto::kP256PrivateKeySize) {
        return makeError(ErrorCode::InvalidArgument, "user private key must have 32 bytes");
    }
    // Obaluje se jen na dohodovy klic s podpisem platnym pro tento ucet (ap-ka/2).
    const Status signature = verifyKeyAgreementSignatureForAccount(recipient_signing_key, recipient_key_agreement_key,
                                                                   realm, user_id, recipient_key_agreement_signature);
    if (!signature.ok()) {
        if (signature.code == ErrorCode::Internal || signature.code == ErrorCode::InvalidArgument) return signature;
        return makeError(ErrorCode::VerificationFailed, "recipient key_agreement_signature is not valid for the account");
    }
    const Result<DeviceId> device_id = deviceIdOf(recipient_signing_key);
    if (!device_id.ok()) return device_id.error();
    return wrapSecret(user_private_key, user_id, device_id.value(), kWrapPurposeUserKey, recipient_key_agreement_key, random);
}

Result<std::vector<uint8_t>> wrapUserKey(ByteView user_private_key, std::string_view user_id,
                                         const crypto::P256PublicKey& recipient_signing_key,
                                         const crypto::P256PublicKey& recipient_key_agreement_key,
                                         const crypto::P256Signature& recipient_key_agreement_signature,
                                         RandomSource* random) {
    if (user_private_key.size() != crypto::kP256PrivateKeySize) {
        return makeError(ErrorCode::InvalidArgument, "user private key must have 32 bytes");
    }
    // Obaluje se jen na dohodovy klic s overenym podpisem prijemce.
    const Status signature =
        verifyKeyAgreementSignature(recipient_signing_key, recipient_key_agreement_key, recipient_key_agreement_signature);
    if (!signature.ok()) {
        if (signature.code == ErrorCode::Internal) return signature;
        return makeError(ErrorCode::VerificationFailed, "recipient key_agreement_signature is not valid");
    }
    const Result<DeviceId> device_id = deviceIdOf(recipient_signing_key);
    if (!device_id.ok()) return device_id.error();
    return wrapSecret(user_private_key, user_id, device_id.value(), kWrapPurposeUserKey, recipient_key_agreement_key, random);
}

Result<crypto::SecretBytes> unwrapUserKey(ByteView wrapped_user_key, std::string_view user_id,
                                          crypto::DeviceKeys& device_keys,
                                          const crypto::P256PublicKey& expected_user_public_key) {
    if (wrapped_user_key.size() != kWrappedUserKeySize) {
        return makeError(ErrorCode::InvalidArgument, "wrapped user key must have 113 bytes");
    }
    Result<crypto::SecretBytes> secret = unwrapSecret(wrapped_user_key, user_id, kWrapPurposeUserKey, device_keys);
    if (!secret.ok()) return secret;
    // Obal nerika, kdo ho vyrobil: klic se prijme jen pri shode s user_public_key, ktery zarizeni zna.
    const Result<crypto::P256KeyPair> pair = crypto::p256KeyPairFromPrivateKey(secret.value().view());
    if (!pair.ok()) {
        if (pair.error().code == ErrorCode::Internal) return pair.error();
        return makeError(ErrorCode::VerificationFailed, "unwrapped user key is not a valid P-256 scalar");
    }
    if (!crypto::constantTimeEqual(pair.value().public_key, expected_user_public_key)) {
        return makeError(ErrorCode::VerificationFailed, "unwrapped user key does not match the known user_public_key");
    }
    return secret;
}

}  // namespace ithaca::ap::secure
