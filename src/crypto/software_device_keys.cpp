// @component crypto
// @purpose   SoftwareDeviceKeys: klice zarizeni v pameti - nahodne, ze semena nebo ze serializace (testy, M1a).
// @depends   -
// @thread    any
#include <ithaca/crypto/software_device_keys.h>

#include <ithaca/crypto/hash.h>

#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

namespace ithaca::crypto {

namespace {

constexpr std::string_view kSigningLabel = "ithaca-crypto/software-device-keys/1/signing";
constexpr std::string_view kKeyAgreementLabel = "ithaca-crypto/software-device-keys/1/key-agreement";

// Klic P-256 ze semena: prvni kandidat z HKDF, ktery je platny skalar (viz hlavicka).
Result<P256KeyPair> deriveKeyPair(ByteView seed, std::string_view label) {
    std::vector<uint8_t> info(label.begin(), label.end());
    info.push_back(0);
    for (unsigned counter = 0; counter < 256; ++counter) {
        info.back() = static_cast<uint8_t>(counter);
        Result<SecretBytes> candidate = hkdfSha256(ByteView(), seed, info, kP256PrivateKeySize);
        if (!candidate.ok()) return candidate.error();
        Result<P256KeyPair> pair = p256KeyPairFromPrivateKey(candidate.value().view());
        if (pair.ok()) return pair;
        if (pair.error().code != ErrorCode::InvalidArgument) return pair.error();
    }
    return makeError(ErrorCode::Internal, "SoftwareDeviceKeys: no valid key derived from the seed");
}

}  // namespace

SoftwareDeviceKeys::SoftwareDeviceKeys(P256KeyPair signing, P256KeyPair key_agreement) noexcept
    : signing_(std::move(signing)), key_agreement_(std::move(key_agreement)) {}

Result<std::unique_ptr<SoftwareDeviceKeys>> SoftwareDeviceKeys::generate() {
    Result<P256KeyPair> signing = p256GenerateKeyPair();
    if (!signing.ok()) return signing.error();
    Result<P256KeyPair> key_agreement = p256GenerateKeyPair();
    if (!key_agreement.ok()) return key_agreement.error();
    return std::unique_ptr<SoftwareDeviceKeys>(new SoftwareDeviceKeys(signing.take(), key_agreement.take()));
}

Result<std::unique_ptr<SoftwareDeviceKeys>> SoftwareDeviceKeys::fromSeed(ByteView seed) {
    if (seed.empty()) return makeError(ErrorCode::InvalidArgument, "SoftwareDeviceKeys: seed is empty");
    Result<P256KeyPair> signing = deriveKeyPair(seed, kSigningLabel);
    if (!signing.ok()) return signing.error();
    Result<P256KeyPair> key_agreement = deriveKeyPair(seed, kKeyAgreementLabel);
    if (!key_agreement.ok()) return key_agreement.error();
    return std::unique_ptr<SoftwareDeviceKeys>(new SoftwareDeviceKeys(signing.take(), key_agreement.take()));
}

Result<std::unique_ptr<SoftwareDeviceKeys>> SoftwareDeviceKeys::fromSerialized(ByteView serialized) {
    if (serialized.size() != kSoftwareDeviceKeysSerializedSize) {
        return makeError(ErrorCode::InvalidArgument, "SoftwareDeviceKeys: serialized form must be 64 bytes");
    }
    Result<P256KeyPair> signing = p256KeyPairFromPrivateKey(serialized.first(kP256PrivateKeySize));
    if (!signing.ok()) return signing.error();
    Result<P256KeyPair> key_agreement = p256KeyPairFromPrivateKey(serialized.subspan(kP256PrivateKeySize));
    if (!key_agreement.ok()) return key_agreement.error();
    return std::unique_ptr<SoftwareDeviceKeys>(new SoftwareDeviceKeys(signing.take(), key_agreement.take()));
}

SecretBytes SoftwareDeviceKeys::serializeForTests() const {
    SecretBytes serialized(kSoftwareDeviceKeysSerializedSize);
    std::memcpy(serialized.data(), signing_.private_key.data(), kP256PrivateKeySize);
    std::memcpy(serialized.data() + kP256PrivateKeySize, key_agreement_.private_key.data(), kP256PrivateKeySize);
    return serialized;
}

Result<P256Signature> SoftwareDeviceKeys::sign(ByteView message) {
    return p256Sign(signing_.private_key.view(), message);
}

P256PublicKey SoftwareDeviceKeys::signingPublicKey() const { return signing_.public_key; }

Result<SecretBytes> SoftwareDeviceKeys::agree(ByteView peer_public_key) {
    return p256SharedSecret(key_agreement_.private_key.view(), peer_public_key);
}

P256PublicKey SoftwareDeviceKeys::keyAgreementPublicKey() const { return key_agreement_.public_key; }

}  // namespace ithaca::crypto
