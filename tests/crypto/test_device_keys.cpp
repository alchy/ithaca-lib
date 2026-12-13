// @component crypto-tests
// @purpose   Test portu DeviceKeys nad SoftwareDeviceKeys: podpis, dohoda, klice ze semena, serializace.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/software_device_keys.h>

#include "crypto_test_util.h"

#include <memory>
#include <vector>

using namespace ithaca;
using crypto_test::bytesOf;
using crypto_test::repeated;
using crypto_test::toHex;

namespace {

// Kod vrstev nad portem vidi jen rozhrani DeviceKeys.
std::unique_ptr<crypto::DeviceKeys> seededKeys(const char* seed) {
    auto keys = crypto::SoftwareDeviceKeys::fromSeed(bytesOf(seed));
    REQUIRE(keys.ok());
    return keys.take();
}

}  // namespace

TEST_CASE("DeviceKeys: podpis podpisovym klicem overi verejny klic z portu; dva podpisy jsou shodne") {
    const std::unique_ptr<crypto::DeviceKeys> keys = seededKeys("device-a");
    const std::vector<uint8_t> message = bytesOf("apssh/1 e2e" "init" "handshake hash");

    const auto first = keys->sign(message);
    const auto second = keys->sign(message);
    REQUIRE(first.ok());
    REQUIRE(second.ok());
    CHECK(first.value() == second.value());
    CHECK(crypto::p256Verify(keys->signingPublicKey(), message, first.value()).ok());

    // Dohodovy klic je jiny klic: podpis jim overit nejde.
    CHECK(keys->signingPublicKey() != keys->keyAgreementPublicKey());
    CHECK(crypto::p256Verify(keys->keyAgreementPublicKey(), message, first.value()).code ==
          ErrorCode::VerificationFailed);
}

TEST_CASE("DeviceKeys: agree da stejne tajemstvi jako protejsek s jednorazovym klicem") {
    const std::unique_ptr<crypto::DeviceKeys> keys = seededKeys("device-a");
    const auto ephemeral = crypto::p256GenerateKeyPair();
    REQUIRE(ephemeral.ok());

    const auto device_side = keys->agree(ephemeral.value().public_key);
    const auto sender_side = crypto::p256SharedSecret(ephemeral.value().private_key.view(), keys->keyAgreementPublicKey());
    REQUIRE(device_side.ok());
    REQUIRE(sender_side.ok());
    CHECK(device_side.value().size() == crypto::kP256SharedSecretSize);
    CHECK(toHex(device_side.value().view()) == toHex(sender_side.value().view()));

    // Neplatny bod protejsku.
    std::vector<uint8_t> off_curve(ephemeral.value().public_key.begin(), ephemeral.value().public_key.end());
    off_curve.back() ^= 0x01;
    CHECK(keys->agree(off_curve).error().code == ErrorCode::InvalidArgument);
    CHECK(keys->agree({}).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("SoftwareDeviceKeys::fromSeed: stejne semeno = stejne klice, jine semeno = jine klice") {
    const std::unique_ptr<crypto::DeviceKeys> first = seededKeys("device-a");
    const std::unique_ptr<crypto::DeviceKeys> again = seededKeys("device-a");
    const std::unique_ptr<crypto::DeviceKeys> other = seededKeys("device-b");

    CHECK(first->signingPublicKey() == again->signingPublicKey());
    CHECK(first->keyAgreementPublicKey() == again->keyAgreementPublicKey());
    CHECK(first->signingPublicKey() != other->signingPublicKey());
    CHECK(first->keyAgreementPublicKey() != other->keyAgreementPublicKey());

    CHECK(crypto::SoftwareDeviceKeys::fromSeed({}).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("SoftwareDeviceKeys::fromSeed: odvozeni odpovida popisu v hlavicce (HKDF, citac 0)") {
    const std::vector<uint8_t> seed = bytesOf("device-a");
    auto keys = crypto::SoftwareDeviceKeys::fromSeed(seed);
    REQUIRE(keys.ok());

    std::vector<uint8_t> signing_info = bytesOf("ithaca-crypto/software-device-keys/1/signing");
    signing_info.push_back(0x00);
    std::vector<uint8_t> agreement_info = bytesOf("ithaca-crypto/software-device-keys/1/key-agreement");
    agreement_info.push_back(0x00);
    const auto signing_private = crypto::hkdfSha256({}, seed, signing_info, 32);
    const auto agreement_private = crypto::hkdfSha256({}, seed, agreement_info, 32);
    REQUIRE(signing_private.ok());
    REQUIRE(agreement_private.ok());

    const auto signing = crypto::p256KeyPairFromPrivateKey(signing_private.value().view());
    const auto agreement = crypto::p256KeyPairFromPrivateKey(agreement_private.value().view());
    REQUIRE(signing.ok());
    REQUIRE(agreement.ok());
    CHECK(keys.value()->signingPublicKey() == signing.value().public_key);
    CHECK(keys.value()->keyAgreementPublicKey() == agreement.value().public_key);

    // Zlate vektory pro semeno "device-a" (spocitane nezavisle v Pythonu: HKDF ze standardni
    // knihovny + nasobeni bodu P-256). Zmena odvozeni by rozbila zlate vektory vrstev nad portem.
    CHECK(toHex(keys.value()->signingPublicKey()) ==
          "04ebd7ae26558873c0b6365942e86d8458c9d6a5c98d99f08fca3b63798284c9f3"
          "a5ed73ab8f01da54e0cb2d95ef99ede4d0a7c19cab977046eabbb960b289583c");
    CHECK(toHex(keys.value()->keyAgreementPublicKey()) ==
          "040a2727ccdac0358833af23a0bb1bfb855410abce008f1358eaaaec4850667e1a"
          "c697a6a5a1ce5da6df0e1927f19858b4ea68bd274ecd9739766f06a4426320ab");
}

TEST_CASE("SoftwareDeviceKeys: serializace pro testy a obnova") {
    auto generated = crypto::SoftwareDeviceKeys::generate();
    REQUIRE(generated.ok());
    const crypto::SecretBytes serialized = generated.value()->serializeForTests();
    REQUIRE(serialized.size() == crypto::kSoftwareDeviceKeysSerializedSize);

    auto restored = crypto::SoftwareDeviceKeys::fromSerialized(serialized.view());
    REQUIRE(restored.ok());
    CHECK(restored.value()->signingPublicKey() == generated.value()->signingPublicKey());
    CHECK(restored.value()->keyAgreementPublicKey() == generated.value()->keyAgreementPublicKey());

    const std::vector<uint8_t> message = bytesOf("message");
    const auto original_signature = generated.value()->sign(message);
    const auto restored_signature = restored.value()->sign(message);
    REQUIRE(original_signature.ok());
    REQUIRE(restored_signature.ok());
    CHECK(original_signature.value() == restored_signature.value());

    // Dve nahodne identity se lisi.
    auto another = crypto::SoftwareDeviceKeys::generate();
    REQUIRE(another.ok());
    CHECK(another.value()->signingPublicKey() != generated.value()->signingPublicKey());

    // Spatna delka a neplatny klic (same nuly).
    CHECK(crypto::SoftwareDeviceKeys::fromSerialized(repeated(0x01, 63)).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::SoftwareDeviceKeys::fromSerialized({}).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::SoftwareDeviceKeys::fromSerialized(repeated(0x00, 64)).error().code == ErrorCode::InvalidArgument);
}
