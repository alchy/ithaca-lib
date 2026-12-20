// @component ap_secure-tests
// @purpose   Test zapeceteni pro zarizeni: zlate bajty z referencniho generatoru (Python), rezie 82 B pro 0 B, 1 B a 32768 - 82 B, zaporne vektory a vzdy novy jednorazovy klic.
// @depends   ap_secure, crypto
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/seal.h>
#include <ithaca/crypto/software_device_keys.h>

#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::secure;
using ap_test::hexArray;
using ap_test::hexBytes;
using ap_test::toHex;

namespace {

struct Fixture {
    io::Json        json = ap_test::loadFixture("seal-to-device.json");
    const io::Json& recipient = json.at("recipient");
    const io::Json& other = json.at("other_device");
    std::vector<uint8_t> associated_data = hexBytes(json.at("associated_data"));
};

}  // namespace

TEST_CASE("zapeceteni: rezie je konstanta 82 B a odpovida vektoru") {
    const Fixture fixture;
    CHECK(kSealToDeviceOverheadBytes == 82);
    CHECK(fixture.json.at("overhead").get<size_t>() == kSealToDeviceOverheadBytes);
}

TEST_CASE("zlaty vektor: zapeceteni je bajtove shodne s referenci Pythonu a prijemce ho otevre") {
    const Fixture fixture;
    auto keys = ap_test::deviceKeys(fixture.recipient);
    for (const io::Json& item : fixture.json.at("items")) {
        QueuedRandomSource random;
        random.push(hexBytes(item.at("ephemeral_private_scalar")));
        const std::vector<uint8_t> plaintext = hexBytes(item.at("plaintext"));
        const Result<std::vector<uint8_t>> sealed =
            sealToDevice(plaintext, fixture.associated_data, hexArray<32>(fixture.recipient.at("device_id")),
                         hexArray<65>(fixture.recipient.at("key_agreement_key")), &random);
        REQUIRE_MESSAGE(sealed.ok(), errorText(sealed.error()));
        CHECK(toHex(sealed.value()) == item.at("sealed").get<std::string>());
        CHECK(sealed.value().size() == plaintext.size() + kSealToDeviceOverheadBytes);
        CHECK(random.remaining() == 0);

        const Result<crypto::SecretBytes> opened = openFromDevice(sealed.value(), fixture.associated_data, *keys);
        REQUIRE(opened.ok());
        CHECK(toHex(opened.value().view()) == item.at("plaintext").get<std::string>());
    }
}

TEST_CASE("zlaty vektor: zaporne pripady se neotevrou") {
    const Fixture fixture;
    for (const io::Json& item : fixture.json.at("negative")) {
        const io::Json& device = item.at("recipient").get<std::string>() == fixture.recipient.at("name").get<std::string>()
                                     ? fixture.recipient
                                     : fixture.other;
        auto keys = ap_test::deviceKeys(device);
        const Result<crypto::SecretBytes> opened =
            openFromDevice(hexBytes(item.at("sealed")), hexBytes(item.at("associated_data")), *keys);
        INFO(item.at("description").get<std::string>());
        REQUIRE_FALSE(opened.ok());
        const ErrorCode code = opened.error().code;
        CHECK((code == ErrorCode::VerificationFailed || code == ErrorCode::Format));
    }
}

TEST_CASE("zapeceteni: velikosti 0 B, 1 B a 32768 - 82 B; pokazde novy jednorazovy klic") {
    auto keys = crypto::SoftwareDeviceKeys::generate();
    REQUIRE(keys.ok());
    const Result<DeviceId> device_id = deviceIdOf(keys.value()->signingPublicKey());
    REQUIRE(device_id.ok());
    const std::vector<uint8_t> aad = ap_test::bytesOf("aad");
    for (const size_t size : {size_t{0}, size_t{1}, size_t{32768 - kSealToDeviceOverheadBytes}}) {
        const std::vector<uint8_t> plaintext(size, 0x5A);
        const auto first = sealToDevice(plaintext, aad, device_id.value(), keys.value()->keyAgreementPublicKey());
        const auto second = sealToDevice(plaintext, aad, device_id.value(), keys.value()->keyAgreementPublicKey());
        REQUIRE(first.ok());
        REQUIRE(second.ok());
        CHECK(first.value().size() == size + kSealToDeviceOverheadBytes);
        CHECK(first.value() != second.value());   // jiny jednorazovy klic
        const auto opened = openFromDevice(first.value(), aad, *keys.value());
        REQUIRE(opened.ok());
        CHECK(std::vector<uint8_t>(opened.value().view().begin(), opened.value().view().end()) == plaintext);
    }
}

TEST_CASE("zapeceteni: spatne vstupy") {
    auto keys = crypto::SoftwareDeviceKeys::generate();
    REQUIRE(keys.ok());
    const Result<DeviceId> device_id = deviceIdOf(keys.value()->signingPublicKey());
    REQUIRE(device_id.ok());
    // Vstup kratsi nez rezie.
    const std::vector<uint8_t> short_input(kSealToDeviceOverheadBytes - 1, 0x01);
    CHECK(openFromDevice(short_input, {}, *keys.value()).error().code == ErrorCode::InvalidArgument);
    // Dohodovy klic, ktery neni bod krivky.
    crypto::P256PublicKey invalid{};
    invalid[0] = 0x04;
    CHECK(sealToDevice({}, {}, device_id.value(), invalid).error().code == ErrorCode::InvalidArgument);
    // Data nad mez.
    const std::vector<uint8_t> huge(kSealToDeviceMaxPlaintextBytes + 1, 0);
    CHECK(sealToDevice(huge, {}, device_id.value(), keys.value()->keyAgreementPublicKey()).error().code ==
          ErrorCode::InvalidArgument);
    // Jiny prijemce (stejny dohodovy klic, jine device_id v info).
    DeviceId other_id = device_id.value();
    other_id[0] ^= 1;
    const auto sealed = sealToDevice(ap_test::bytesOf("x"), {}, other_id, keys.value()->keyAgreementPublicKey());
    REQUIRE(sealed.ok());
    CHECK(openFromDevice(sealed.value(), {}, *keys.value()).error().code == ErrorCode::VerificationFailed);
}
