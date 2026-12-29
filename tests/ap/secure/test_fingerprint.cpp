// @component ap_secure-tests
// @purpose   Test otisku, parovaciho kodu, podpisu handshaku a podpisu dohodoveho klice proti zlatym vektorum.
// @depends   ap_secure, crypto
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/p256.h>

#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::secure;
using ap_test::hexArray;
using ap_test::hexBytes;
using ap_test::toHex;

namespace {

Result<Fingerprint> fingerprintFor(const io::Json& item) {
    const std::string role = item.at("role").get<std::string>();
    if (role == "ap-device/1") return deviceIdOf(hexArray<65>(item.at("key")));
    if (role == "ap-user/1") return userKeyFingerprint(hexArray<65>(item.at("key")));
    REQUIRE(role == "ap-service/1");
    return serviceKeyFingerprint(hexArray<32>(item.at("key")));
}

}  // namespace

TEST_CASE("zlate vektory fingerprints.json: otisky, zobrazeni, zkraceny popisek, parovaci kod") {
    const io::Json fixture = ap_test::loadFixture("fingerprints.json");
    REQUIRE(fixture.at("fingerprints").size() == 4);
    std::vector<io::Json> items(fixture.at("fingerprints").begin(), fixture.at("fingerprints").end());
    items.push_back(fixture.at("same_key_other_role"));
    for (const io::Json& item : items) {
        CAPTURE(item.at("name").get<std::string>());
        const Result<Fingerprint> fingerprint = fingerprintFor(item);
        REQUIRE(fingerprint.ok());
        CHECK(toHex(fingerprint.value()) == item.at("fingerprint").get<std::string>());
        CHECK(fingerprintDisplay(fingerprint.value()) == item.at("display").get<std::string>());
        CHECK(fingerprintShort(fingerprint.value()) == item.at("short").get<std::string>());
        // Do logu: 64 hex velkymi pismeny bez mezer = zobrazeni bez oddelovacu.
        std::string compact = item.at("display").get<std::string>();
        std::erase_if(compact, [](char c) { return c == ' ' || c == '\n'; });
        CHECK(fingerprintHex(fingerprint.value()) == compact);
    }
    // Stejne bajty klice v jine roli daji jiny otisk.
    CHECK(fixture.at("same_key_other_role").at("key") == fixture.at("fingerprints").at(0).at("key"));
    CHECK(fixture.at("same_key_other_role").at("fingerprint") != fixture.at("fingerprints").at(0).at("fingerprint"));

    const io::Json& pairing = fixture.at("pairing_code");
    const Result<Fingerprint> code = pairingCode(hexArray<65>(pairing.at("signing_key")), hexArray<65>(pairing.at("user_public_key")));
    REQUIRE(code.ok());
    CHECK(toHex(code.value()) == pairing.at("pairing_code").get<std::string>());
    CHECK(fingerprintDisplay(code.value()) == pairing.at("display").get<std::string>());
    // Kod zavisi na obou klicich a na jejich poradi.
    const Result<Fingerprint> swapped = pairingCode(hexArray<65>(pairing.at("user_public_key")), hexArray<65>(pairing.at("signing_key")));
    REQUIRE(swapped.ok());
    CHECK(swapped.value() != code.value());
}

TEST_CASE("zlate vektory handshake-signatures.json: podepisovane bajty, podpis a overeni") {
    const io::Json fixture = ap_test::loadFixture("handshake-signatures.json");
    REQUIRE(fixture.at("signatures").size() == 4);
    for (const io::Json& item : fixture.at("signatures")) {
        const std::string context = item.at("context").get<std::string>();
        const std::string role_name = item.at("role").get<std::string>();
        CAPTURE(context);
        CAPTURE(role_name);
        const Envelope envelope = context == "ap/1 relay" ? Envelope::Relay : Envelope::EndToEnd;
        REQUIRE((envelope == Envelope::Relay || context == "ap/1 e2e"));
        const HandshakeRole role = role_name == "init" ? HandshakeRole::Initiator : HandshakeRole::Responder;
        CHECK(std::string(handshakeRoleName(role)) == role_name);

        const std::vector<uint8_t> input = handshakeSignatureInput(envelope, role, hexArray<32>(item.at("handshake_hash")));
        CHECK(toHex(input) == item.at("signature_input").get<std::string>());
        const auto signature = crypto::p256Sign(hexBytes(item.at("signing_private_scalar")), input);
        REQUIRE(signature.ok());
        CHECK(toHex(signature.value()) == item.at("signature").get<std::string>());
        CHECK(crypto::p256Verify(hexBytes(item.at("signing_key")), input, hexBytes(item.at("signature"))).ok());

        // Podpis neplati pro druhou roli ani pro druhy obal (kontext oddeluje ucely).
        const HandshakeRole other_role = role == HandshakeRole::Initiator ? HandshakeRole::Responder : HandshakeRole::Initiator;
        const Envelope other_envelope = envelope == Envelope::Relay ? Envelope::EndToEnd : Envelope::Relay;
        CHECK(crypto::p256Verify(hexBytes(item.at("signing_key")),
                                 handshakeSignatureInput(envelope, other_role, hexArray<32>(item.at("handshake_hash"))),
                                 hexBytes(item.at("signature")))
                  .code == ErrorCode::VerificationFailed);
        CHECK(crypto::p256Verify(hexBytes(item.at("signing_key")),
                                 handshakeSignatureInput(other_envelope, role, hexArray<32>(item.at("handshake_hash"))),
                                 hexBytes(item.at("signature")))
                  .code == ErrorCode::VerificationFailed);
    }
}

TEST_CASE("zlate vektory key-agreement-signature.json: stary format ap-ka/1 neprojde ap-ka/2") {
    const io::Json fixture = ap_test::loadFixture("key-agreement-signature.json");
    constexpr std::string_view kRealm = "ap";
    constexpr std::string_view kUserId = "u_00000000000000000000000000000000";
    REQUIRE(fixture.at("signatures").size() == 2);
    for (const io::Json& item : fixture.at("signatures")) {
        const io::Json& device = item.at("device");
        CAPTURE(device.at("name").get<std::string>());
        auto keys = ap_test::deviceKeys(device);
        CHECK(toHex(keys->signingPublicKey()) == device.at("signing_key").get<std::string>());
        CHECK(toHex(keys->keyAgreementPublicKey()) == device.at("key_agreement_key").get<std::string>());

        const std::vector<uint8_t> message =
            keyAgreementSignatureInput(hexArray<32>(device.at("device_id")), hexArray<65>(device.at("key_agreement_key")));
        CHECK(message.size() == 7 + 32 + 65);
        CHECK(toHex(message) == item.at("message").get<std::string>());

        const Result<crypto::P256Signature> old_signature = signKeyAgreementKey(*keys);
        REQUIRE(old_signature.ok());
        CHECK(toHex(old_signature.value()) == item.at("key_agreement_signature").get<std::string>());
        // ap-ka/1 uz neplati: overeni vazane na ucet (ap-ka/2) ho odmitne jako VerificationFailed.
        const Status old_verified = verifyKeyAgreementSignatureForAccount(
            keys->signingPublicKey(), keys->keyAgreementPublicKey(), kRealm, kUserId, old_signature.value());
        CHECK(old_verified.ok() == item.at("valid").get<bool>());
        CHECK(old_verified.code == ErrorCode::VerificationFailed);

        // Podpis vazany na ucet (ap-ka/2) projde jen pro dany ucet.
        const Result<crypto::P256Signature> account_sig = signKeyAgreementKeyForAccount(*keys, kRealm, kUserId);
        REQUIRE(account_sig.ok());
        CHECK(verifyKeyAgreementSignatureForAccount(keys->signingPublicKey(), keys->keyAgreementPublicKey(), kRealm,
                                                    kUserId, account_sig.value())
                  .ok());
    }
    REQUIRE(fixture.at("negative").size() == 2);
    for (const io::Json& item : fixture.at("negative")) {
        CAPTURE(item.at("description").get<std::string>());
        const Status status = verifyKeyAgreementSignatureForAccount(
            hexArray<65>(item.at("signing_key")), hexArray<65>(item.at("key_agreement_key")), kRealm, kUserId,
            hexArray<64>(item.at("key_agreement_signature")));
        CHECK(status.ok() == item.at("valid").get<bool>());
        CHECK(status.code == ErrorCode::VerificationFailed);
    }
}
