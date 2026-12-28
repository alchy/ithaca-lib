// @component ap_secure-tests
// @purpose   Test obaleni tajemstvi: zlate bajty obalu, soubor s obalenym uzivatelskym klicem, zaporne vektory a povinna kontrola user_public_key.
// @depends   ap_secure, crypto
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/secret_wrap.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/p256.h>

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
    io::Json    json = ap_test::loadFixture("secret-wrap.json");
    const io::Json& wrap = json.at("wrap");
    const io::Json& file = json.at("user_key_wrapped_file");
    std::string user_id = wrap.at("user_id").get<std::string>();
};

// Port nahody, ktery vyda prave jednorazovy skalar z vektoru.
QueuedRandomSource randomWith(const io::Json& scalar) {
    QueuedRandomSource random;
    random.push(hexBytes(scalar));
    return random;
}

// Klice zarizeni podle device_id ze zaporneho vektoru (MacBook nebo PC-pracovna).
std::unique_ptr<crypto::SoftwareDeviceKeys> keysFor(const Fixture& fixture, const std::string& device_id) {
    for (const io::Json* device : {&fixture.wrap.at("recipient"), &fixture.file.at("recipient")}) {
        if (device->at("device_id").get<std::string>() == device_id) return ap_test::deviceKeys(*device);
    }
    FAIL("unknown device in the vector");
    return nullptr;
}

}  // namespace

TEST_CASE("zlaty vektor: obal pro MacBook je bajtove shodny a prijemce ho otevre") {
    const Fixture fixture;
    const io::Json& recipient = fixture.wrap.at("recipient");
    QueuedRandomSource random = randomWith(fixture.wrap.at("ephemeral_private_scalar"));
    const std::vector<uint8_t> secret = hexBytes(fixture.wrap.at("secret"));

    const Result<std::vector<uint8_t>> wrapped =
        wrapSecret(secret, fixture.user_id, hexArray<32>(recipient.at("device_id")), fixture.wrap.at("purpose").get<std::string>(),
                   hexArray<65>(recipient.at("key_agreement_key")), &random);
    REQUIRE_MESSAGE(wrapped.ok(), errorText(wrapped.error()));
    CHECK(toHex(wrapped.value()) == fixture.wrap.at("wrapped").get<std::string>());
    CHECK(wrapped.value().size() == kWrappedUserKeySize);
    CHECK(toHex(ByteView(wrapped.value()).first(65)) == fixture.wrap.at("ephemeral_public_key").get<std::string>());
    CHECK(random.remaining() == 0);

    auto keys = ap_test::deviceKeys(recipient);
    const Result<crypto::SecretBytes> opened = unwrapSecret(wrapped.value(), fixture.user_id, "user-key", *keys);
    REQUIRE(opened.ok());
    CHECK(toHex(opened.value().view()) == fixture.wrap.at("secret").get<std::string>());
}

TEST_CASE("zlaty vektor: soubor s obalenym uzivatelskym klicem (obal pro vlastni dohodovy klic)") {
    const Fixture fixture;
    const io::Json& recipient = fixture.file.at("recipient");
    auto keys = ap_test::deviceKeys(recipient);
    const crypto::P256PublicKey user_public_key = hexArray<65>(fixture.file.at("user_public_key"));
    const Result<crypto::P256Signature> signature = signKeyAgreementKeyForAccount(*keys, "ap", fixture.user_id);
    REQUIRE(signature.ok());

    QueuedRandomSource random = randomWith(fixture.file.at("ephemeral_private_scalar"));
    const Result<std::vector<uint8_t>> wrapped =
        wrapUserKey(hexBytes(fixture.file.at("secret")), "ap", fixture.user_id, keys->signingPublicKey(),
                    keys->keyAgreementPublicKey(), signature.value(), &random);
    REQUIRE_MESSAGE(wrapped.ok(), errorText(wrapped.error()));
    CHECK(toHex(wrapped.value()) == fixture.file.at("wrapped").get<std::string>());

    const Result<crypto::SecretBytes> opened = unwrapUserKey(wrapped.value(), fixture.user_id, *keys, user_public_key);
    REQUIRE(opened.ok());
    CHECK(toHex(opened.value().view()) == fixture.file.at("secret").get<std::string>());
}

TEST_CASE("zaporne vektory: obal se neotevre (znacka, ucel, user_id, jine zarizeni)") {
    const Fixture fixture;
    REQUIRE(fixture.json.at("negative").size() == 4);
    for (const io::Json& item : fixture.json.at("negative")) {
        CAPTURE(item.at("description").get<std::string>());
        auto keys = keysFor(fixture, item.at("recipient_device_id").get<std::string>());
        REQUIRE(keys != nullptr);
        const Result<crypto::SecretBytes> opened = unwrapSecret(hexBytes(item.at("wrapped")), item.at("user_id").get<std::string>(),
                                                                item.at("purpose").get<std::string>(), *keys);
        CHECK(opened.ok() == item.at("opens").get<bool>());
        CHECK(opened.error().code == ErrorCode::VerificationFailed);
    }
}

TEST_CASE("unwrapUserKey: klic se prijme jen pri shode s user_public_key, ktery zarizeni zna") {
    const Fixture fixture;
    auto keys = ap_test::deviceKeys(fixture.wrap.at("recipient"));
    const std::vector<uint8_t> golden = hexBytes(fixture.wrap.at("wrapped"));
    const crypto::P256PublicKey user_public_key = hexArray<65>(fixture.file.at("user_public_key"));
    REQUIRE(unwrapUserKey(golden, fixture.user_id, *keys, user_public_key).ok());

    // Relay (nebo kdokoli, kdo zna dohodovy klic) umi vyrobit platny obal s jinym klicem:
    // obal se otevre, ale klic neodpovida znamemu user_public_key -> odmitnout.
    const auto attacker_key = crypto::p256GenerateKeyPair();
    REQUIRE(attacker_key.ok());
    const Result<std::vector<uint8_t>> forged =
        wrapSecret(attacker_key.value().private_key.view(), fixture.user_id, hexArray<32>(fixture.wrap.at("recipient").at("device_id")),
                   kWrapPurposeUserKey, keys->keyAgreementPublicKey());
    REQUIRE(forged.ok());
    REQUIRE(unwrapSecret(forged.value(), fixture.user_id, kWrapPurposeUserKey, *keys).ok());
    CHECK(unwrapUserKey(forged.value(), fixture.user_id, *keys, user_public_key).error().code == ErrorCode::VerificationFailed);

    // Tajemstvi, ktere neni platny skalar P-256 (32 nul).
    const Result<std::vector<uint8_t>> zero =
        wrapSecret(std::vector<uint8_t>(32, 0), fixture.user_id, hexArray<32>(fixture.wrap.at("recipient").at("device_id")),
                   kWrapPurposeUserKey, keys->keyAgreementPublicKey());
    REQUIRE(zero.ok());
    CHECK(unwrapUserKey(zero.value(), fixture.user_id, *keys, user_public_key).error().code == ErrorCode::VerificationFailed);

    // Spatna delka obalu.
    std::vector<uint8_t> longer = golden;
    longer.push_back(0);
    CHECK(unwrapUserKey(longer, fixture.user_id, *keys, user_public_key).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("wrapUserKey: obaluje se jen na dohodovy klic s podpisem platnym pro ucet (ap-ka/2)") {
    const Fixture fixture;
    auto recipient = ap_test::deviceKeys(fixture.wrap.at("recipient"));
    auto other = ap_test::deviceKeys(fixture.file.at("recipient"));
    const std::vector<uint8_t> secret = hexBytes(fixture.wrap.at("secret"));
    const crypto::P256Signature valid = signKeyAgreementKeyForAccount(*recipient, "ap", fixture.user_id).value();
    const crypto::P256PublicKey& signing = recipient->signingPublicKey();
    const crypto::P256PublicKey& agreement = recipient->keyAgreementPublicKey();

    CHECK(wrapUserKey(secret, "ap", fixture.user_id, signing, agreement, valid).ok());
    // Podvrzeny dohodovy klic (napr. od relay) s podpisem, ktery k nemu nepatri.
    CHECK(wrapUserKey(secret, "ap", fixture.user_id, signing, other->keyAgreementPublicKey(), valid).error().code ==
          ErrorCode::VerificationFailed);
    crypto::P256Signature broken = valid;
    broken[5] ^= 0x01;
    CHECK(wrapUserKey(secret, "ap", fixture.user_id, signing, agreement, broken).error().code == ErrorCode::VerificationFailed);
    // Podpis pro jiny ucet (squat) ani podpis bez uctu (ap-ka/1) neprojde.
    CHECK(wrapUserKey(secret, "ap", "u_00000000000000000000000000000000", signing, agreement, valid).error().code ==
          ErrorCode::VerificationFailed);
    CHECK(wrapUserKey(secret, "jiny", fixture.user_id, signing, agreement, valid).error().code == ErrorCode::VerificationFailed);
    const crypto::P256Signature old_format = signKeyAgreementKey(*recipient).value();
    CHECK(wrapUserKey(secret, "ap", fixture.user_id, signing, agreement, old_format).error().code ==
          ErrorCode::VerificationFailed);
    CHECK(wrapUserKey(std::vector<uint8_t>(31, 1), "ap", fixture.user_id, signing, agreement, valid).error().code ==
          ErrorCode::InvalidArgument);
    // Tvar uctu mimo format = InvalidArgument (chyba volajiciho, ne podvrh).
    CHECK(wrapUserKey(secret, "Ap", fixture.user_id, signing, agreement, valid).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("wrapUserKey bez realm (zastarale): vzdy VerificationFailed, nic se neobali") {
    const Fixture fixture;
    auto recipient = ap_test::deviceKeys(fixture.wrap.at("recipient"));
    const std::vector<uint8_t> secret = hexBytes(fixture.wrap.at("secret"));
    for (const crypto::P256Signature& signature : {signKeyAgreementKey(*recipient).value(),
                                                   signKeyAgreementKeyForAccount(*recipient, "ap", fixture.user_id).value()}) {
        const Result<std::vector<uint8_t>> wrapped = wrapUserKey(secret, fixture.user_id, recipient->signingPublicKey(),
                                                                 recipient->keyAgreementPublicKey(), signature);
        REQUIRE_FALSE(wrapped.ok());
        CHECK(wrapped.error().code == ErrorCode::VerificationFailed);
    }
    // I pri spatne delce klice je chyba stejna (zastarala funkce nic nekontroluje ani neobali).
    const Result<std::vector<uint8_t>> short_key =
        wrapUserKey(std::vector<uint8_t>(31, 1), fixture.user_id, recipient->signingPublicKey(),
                    recipient->keyAgreementPublicKey(), signKeyAgreementKey(*recipient).value());
    REQUIRE_FALSE(short_key.ok());
    CHECK(short_key.error().code == ErrorCode::VerificationFailed);
}

TEST_CASE("wrapSecret / unwrapSecret: meze, ucel a nahoda") {
    const Fixture fixture;
    auto keys = ap_test::deviceKeys(fixture.wrap.at("recipient"));
    const DeviceId device_id = hexArray<32>(fixture.wrap.at("recipient").at("device_id"));
    const crypto::P256PublicKey key = keys->keyAgreementPublicKey();
    const std::vector<uint8_t> secret = {1, 2, 3};

    SUBCASE("kazdy obal ma jiny jednorazovy klic; oba se otevrou") {
        const std::vector<uint8_t> first = wrapSecret(secret, fixture.user_id, device_id, "vault", key).value();
        const std::vector<uint8_t> second = wrapSecret(secret, fixture.user_id, device_id, "vault", key).value();
        CHECK(first != second);
        CHECK(first.size() == kWrapOverhead + secret.size());
        CHECK(toHex(unwrapSecret(first, fixture.user_id, "vault", *keys).value().view()) == "010203");
        CHECK(toHex(unwrapSecret(second, fixture.user_id, "vault", *keys).value().view()) == "010203");
    }
    SUBCASE("velikost tajemstvi 1 .. 4015 B") {
        CHECK(wrapSecret({}, fixture.user_id, device_id, "vault", key).error().code == ErrorCode::InvalidArgument);
        const Result<std::vector<uint8_t>> largest = wrapSecret(std::vector<uint8_t>(4015, 7), fixture.user_id, device_id, "vault", key);
        REQUIRE(largest.ok());
        CHECK(largest.value().size() == kWrappedSecretMaxSize);
        CHECK(unwrapSecret(largest.value(), fixture.user_id, "vault", *keys).ok());
        CHECK(wrapSecret(std::vector<uint8_t>(4016, 7), fixture.user_id, device_id, "vault", key).error().code ==
              ErrorCode::InvalidArgument);
        CHECK(unwrapSecret(std::vector<uint8_t>(81, 4), fixture.user_id, "vault", *keys).error().code == ErrorCode::InvalidArgument);
        CHECK(unwrapSecret(std::vector<uint8_t>(4097, 4), fixture.user_id, "vault", *keys).error().code == ErrorCode::InvalidArgument);
    }
    SUBCASE("ucel: 1 az 64 znaku [a-z0-9./-]") {
        CHECK(wrapSecret(secret, fixture.user_id, device_id, "", key).error().code == ErrorCode::InvalidArgument);
        CHECK(wrapSecret(secret, fixture.user_id, device_id, "User-Key", key).error().code == ErrorCode::InvalidArgument);
        CHECK(wrapSecret(secret, fixture.user_id, device_id, "user key", key).error().code == ErrorCode::InvalidArgument);
        CHECK(wrapSecret(secret, fixture.user_id, device_id, std::string(65, 'a'), key).error().code == ErrorCode::InvalidArgument);
        CHECK(wrapSecret(secret, fixture.user_id, device_id, std::string(64, 'a'), key).ok());
        CHECK(wrapSecret(secret, fixture.user_id, device_id, "vault/2.x-test", key).ok());
        CHECK(wrapSecret(secret, "", device_id, "vault", key).error().code == ErrorCode::InvalidArgument);
        const std::vector<uint8_t> wrapped = wrapSecret(secret, fixture.user_id, device_id, "vault", key).value();
        CHECK(unwrapSecret(wrapped, fixture.user_id, "Vault", *keys).error().code == ErrorCode::InvalidArgument);
    }
    SUBCASE("dohodovy klic, ktery neni bod krivky, a vadny jednorazovy klic v obalu") {
        crypto::P256PublicKey not_a_point{};
        not_a_point[0] = 0x04;
        CHECK_FALSE(wrapSecret(secret, fixture.user_id, device_id, "vault", not_a_point).ok());
        std::vector<uint8_t> wrapped = wrapSecret(secret, fixture.user_id, device_id, "vault", key).value();
        wrapped[10] ^= 0x01;   // jednorazovy verejny klic uz neni na krivce (nebo je jiny)
        CHECK(unwrapSecret(wrapped, fixture.user_id, "vault", *keys).error().code == ErrorCode::VerificationFailed);
    }
    SUBCASE("port nahody: neplatny skalar se zahodi a vezme se dalsi; vycerpany zdroj je chyba") {
        QueuedRandomSource random;
        random.push(std::vector<uint8_t>(32, 0x00));   // 0 neni platny skalar
        random.push(std::vector<uint8_t>(32, 0xFF));   // vetsi nez rad krivky
        random.push(hexBytes(fixture.wrap.at("ephemeral_private_scalar")));
        const Result<std::vector<uint8_t>> wrapped = wrapSecret(hexBytes(fixture.wrap.at("secret")), fixture.user_id, device_id, "user-key", key, &random);
        REQUIRE(wrapped.ok());
        CHECK(toHex(wrapped.value()) == fixture.wrap.at("wrapped").get<std::string>());
        QueuedRandomSource empty;
        CHECK_FALSE(wrapSecret(secret, fixture.user_id, device_id, "vault", key, &empty).ok());
    }
}
