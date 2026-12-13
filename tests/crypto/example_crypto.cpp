// @component crypto-tests
// @purpose   Prekladany priklad ze stranky docs/api/crypto.md: obaleni tajemstvi pro zarizeni a podpis.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/random.h>
#include <ithaca/crypto/software_device_keys.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

using namespace ithaca;

namespace {

crypto::ByteView bytesOf(std::string_view text) {
    return crypto::ByteView(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

// --- zacatek prikladu (docs/api/crypto.md) ---

// Odesilatel zamkne tajemstvi pro zarizeni: jednorazovy klic P-256 + dohodovy klic prijemce.
struct Wrapped {
    crypto::P256PublicKey ephemeral_key{};
    std::array<uint8_t, crypto::kAeadNonceSize> nonce{};
    std::vector<uint8_t> ciphertext_and_tag;
};

Result<Wrapped> wrapFor(const crypto::P256PublicKey& recipient_key, crypto::ByteView secret) {
    auto ephemeral = crypto::p256GenerateKeyPair();
    if (!ephemeral.ok()) return ephemeral.error();
    auto shared = crypto::p256SharedSecret(ephemeral.value().private_key.view(), recipient_key);
    if (!shared.ok()) return shared.error();
    // Vystup ECDH neni klic: vzdy pres HKDF s popisem ucelu.
    auto key = crypto::hkdfSha256({}, shared.value().view(), bytesOf("example-wrap/1"), crypto::kAeadKeySize);
    if (!key.ok()) return key.error();

    Wrapped wrapped;
    wrapped.ephemeral_key = ephemeral.value().public_key;
    Status random = crypto::randomBytes(wrapped.nonce);
    if (!random.ok()) return random;
    auto sealed = crypto::aeadSeal(crypto::AeadAlgorithm::Aes256Gcm, key.value().view(), wrapped.nonce,
                                   wrapped.ephemeral_key, secret);
    if (!sealed.ok()) return sealed.error();
    wrapped.ciphertext_and_tag = sealed.take();
    return wrapped;
}

// Prijemce odemkne pres port DeviceKeys - soukromy klic z "cipu" nevyjde.
Result<crypto::SecretBytes> unwrap(crypto::DeviceKeys& device, const Wrapped& wrapped) {
    auto shared = device.agree(wrapped.ephemeral_key);
    if (!shared.ok()) return shared.error();
    auto key = crypto::hkdfSha256({}, shared.value().view(), bytesOf("example-wrap/1"), crypto::kAeadKeySize);
    if (!key.ok()) return key.error();
    return crypto::aeadOpen(crypto::AeadAlgorithm::Aes256Gcm, key.value().view(), wrapped.nonce,
                            wrapped.ephemeral_key, wrapped.ciphertext_and_tag);
}

// --- konec prikladu ---

}  // namespace

TEST_CASE("priklad: obaleni tajemstvi pro zarizeni a podpis identitou zarizeni") {
    auto created = crypto::SoftwareDeviceKeys::generate();   // v testech; skutecny cip prijde pozdeji
    REQUIRE(created.ok());
    std::unique_ptr<crypto::DeviceKeys> device = created.take();

    const auto wrapped = wrapFor(device->keyAgreementPublicKey(), bytesOf("user key bytes"));
    REQUIRE(wrapped.ok());
    const auto secret = unwrap(*device, wrapped.value());
    REQUIRE(secret.ok());
    CHECK(crypto::constantTimeEqual(secret.value().view(), bytesOf("user key bytes")));

    // Pozmenena obalka se neotevre.
    Wrapped tampered = wrapped.value();
    tampered.ciphertext_and_tag[0] ^= 0x01;
    CHECK(unwrap(*device, tampered).error().code == ErrorCode::VerificationFailed);

    // Podpis identitou zarizeni; overuje kdokoli s verejnym klicem.
    const auto signature = device->sign(bytesOf("apssh/1 e2e" "init" "handshake hash"));
    REQUIRE(signature.ok());
    CHECK(crypto::p256Verify(device->signingPublicKey(), bytesOf("apssh/1 e2e" "init" "handshake hash"),
                             signature.value()).ok());
}
