// @component ap_secure
// @purpose   Implementace zapeceteni pro jedno zarizeni (ECDH P-256, HKDF-SHA256, AES-256-GCM s pridruzenymi daty).
// @depends   crypto
// @thread    any
//
// Vlastni kryptografie tu neni: sklada primitiva komponenty crypto podle ap-protocol.md, kap. 8.1.
#include <ithaca/ap/secure/seal.h>

#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/crypto/hash.h>

#include <array>
#include <string_view>

namespace ithaca::ap::secure {

namespace {

constexpr std::string_view kSealContext = "ap-seal/1";
constexpr int kEphemeralAttempts = 8;   // nahodnych 32 B je platny skalar P-256 prakticky vzdy napoprve

// L(x) = delka x jako 2 B big-endian || x (x ma vzdy nejvys 65 B).
void appendPrefixed(std::vector<uint8_t>& out, ByteView data) {
    out.push_back(static_cast<uint8_t>(data.size() >> 8));
    out.push_back(static_cast<uint8_t>(data.size() & 0xFF));
    out.insert(out.end(), data.begin(), data.end());
}

std::vector<uint8_t> sealInfo(const DeviceId& recipient_device_id, ByteView ephemeral_public_key,
                              ByteView key_agreement_key) {
    std::vector<uint8_t> info(kSealContext.begin(), kSealContext.end());
    appendPrefixed(info, recipient_device_id);
    appendPrefixed(info, ephemeral_public_key);
    appendPrefixed(info, key_agreement_key);
    return info;
}

Result<crypto::SecretBytes> sealKey(ByteView shared_secret, ByteView info) {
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

Result<std::vector<uint8_t>> sealToDevice(ByteView plaintext, ByteView associated_data, const DeviceId& recipient_device_id,
                                          const crypto::P256PublicKey& recipient_key_agreement_key, RandomSource* random) {
    if (plaintext.size() > kSealToDeviceMaxPlaintextBytes) {
        return makeError(ErrorCode::InvalidArgument, "data to seal must have at most 16 MiB");
    }
    if (!crypto::p256ParsePublicKey(recipient_key_agreement_key).ok()) {
        return makeError(ErrorCode::InvalidArgument, "seal: key agreement key is not a valid P-256 point");
    }
    Result<crypto::P256KeyPair> ephemeral = ephemeralKeyPair(random != nullptr ? *random : systemRandomSource());
    if (!ephemeral.ok()) return ephemeral.error();
    const Result<crypto::SecretBytes> shared =
        crypto::p256SharedSecret(ephemeral.value().private_key.view(), recipient_key_agreement_key);
    if (!shared.ok()) return shared.error();
    const std::vector<uint8_t> info =
        sealInfo(recipient_device_id, ephemeral.value().public_key, recipient_key_agreement_key);
    const Result<crypto::SecretBytes> key = sealKey(shared.value().view(), info);
    if (!key.ok()) return key.error();

    const std::array<uint8_t, crypto::kAeadNonceSize> nonce{};   // klic je jednorazovy, nonce pevny
    const Result<std::vector<uint8_t>> encrypted =
        crypto::aeadSeal(crypto::AeadAlgorithm::Aes256Gcm, key.value().view(), nonce, associated_data, plaintext);
    if (!encrypted.ok()) return encrypted.error();

    std::vector<uint8_t> sealed;
    sealed.reserve(plaintext.size() + kSealToDeviceOverheadBytes);
    sealed.push_back(kSealToDeviceVersion);
    sealed.insert(sealed.end(), ephemeral.value().public_key.begin(), ephemeral.value().public_key.end());
    sealed.insert(sealed.end(), encrypted.value().begin(), encrypted.value().end());
    if (sealed.size() != plaintext.size() + kSealToDeviceOverheadBytes) {
        return makeError(ErrorCode::Internal, "seal: unexpected output size");
    }
    return sealed;
}

Result<crypto::SecretBytes> openFromDevice(ByteView sealed, ByteView associated_data, crypto::DeviceKeys& device_keys) {
    if (sealed.size() < kSealToDeviceOverheadBytes ||
        sealed.size() > kSealToDeviceMaxPlaintextBytes + kSealToDeviceOverheadBytes) {
        return makeError(ErrorCode::InvalidArgument, "sealed data must have 82 bytes to 16 MiB + 82 bytes");
    }
    if (sealed[0] != kSealToDeviceVersion) return makeError(ErrorCode::Format, "sealed data: unknown version");

    const ByteView ephemeral_public_key = sealed.subspan(1, crypto::kP256PublicKeySize);
    // Jednorazovy klic musi byt platny bod; jinak se zapeceteni zahodi.
    if (!crypto::p256ParsePublicKey(ephemeral_public_key).ok()) {
        return makeError(ErrorCode::VerificationFailed, "sealed data: ephemeral key is not a valid P-256 point");
    }
    const Result<DeviceId> device_id = deviceIdOf(device_keys.signingPublicKey());
    if (!device_id.ok()) return device_id.error();
    const Result<crypto::SecretBytes> shared = device_keys.agree(ephemeral_public_key);
    if (!shared.ok()) return shared.error();
    const std::vector<uint8_t> info = sealInfo(device_id.value(), ephemeral_public_key, device_keys.keyAgreementPublicKey());
    const Result<crypto::SecretBytes> key = sealKey(shared.value().view(), info);
    if (!key.ok()) return key.error();

    const std::array<uint8_t, crypto::kAeadNonceSize> nonce{};
    return crypto::aeadOpen(crypto::AeadAlgorithm::Aes256Gcm, key.value().view(), nonce, associated_data,
                            sealed.subspan(1 + crypto::kP256PublicKeySize));
}

}  // namespace ithaca::ap::secure
