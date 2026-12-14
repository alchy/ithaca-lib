// @component apssh_secure-tests
// @purpose   Test overovaciho ramce a ramce stavu seznamu: zlate bajty, kontroly 1-5 v zavaznem poradi (auth_frame_checks) a odmitani vadnych tvaru.
// @depends   apssh_secure, apssh_codec
#include <doctest.h>

#include "../support/apssh_test_util.h"

#include <ithaca/apssh/codec/cbor.h>
#include <ithaca/apssh/secure/auth_frame.h>
#include <ithaca/apssh/secure/fingerprint.h>
#include <ithaca/apssh/secure/signatures.h>

#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::apssh::secure;
using apssh::codec::CborValue;
using apssh_test::hexArray;
using apssh_test::hexBytes;
using apssh_test::toHex;

namespace {

const std::vector<uint16_t> kOwnVersions = {kProtocolVersion};

struct Scenario {
    io::Json              fixture = apssh_test::loadFixture("noise-nn.json");
    HandshakeHash         hash = hexArray<32>(fixture.at("handshake_hash"));
    crypto::P256PublicKey initiator_key = hexArray<65>(fixture.at("initiator").at("signing_key"));
    crypto::P256PublicKey responder_key = hexArray<65>(fixture.at("responder").at("signing_key"));
    DeviceId              initiator_id = hexArray<32>(fixture.at("initiator").at("device_id"));
    DeviceId              responder_id = hexArray<32>(fixture.at("responder").at("device_id"));

    // Ocekavani cile (MacBook): ramec posila volajici (init), ma to byt PC-pracovna.
    AuthFrameExpectation responderExpectation() const {
        AuthFrameExpectation expectation;
        expectation.envelope = Envelope::EndToEnd;
        expectation.peer_role = HandshakeRole::Initiator;
        expectation.handshake_hash = hash;
        expectation.own_protocol_versions = kOwnVersions;
        expectation.own_signing_key = &responder_key;
        expectation.expected_peer_device_id = &initiator_id;
        return expectation;
    }
};

// Podepsany ramec volajiciho s danymi verzemi (platny podpis, role init).
std::vector<uint8_t> signedFrame(const Scenario& scenario, std::vector<uint16_t> versions, Envelope envelope = Envelope::EndToEnd,
                                 HandshakeRole role = HandshakeRole::Initiator) {
    auto keys = apssh_test::deviceKeys(scenario.fixture.at("initiator"));
    AuthFrame frame;
    frame.signing_key = keys->signingPublicKey();
    frame.signature = keys->sign(handshakeSignatureInput(envelope, role, scenario.hash)).value();
    frame.protocol_versions = std::move(versions);
    return encodeAuthFrame(frame).value();
}

}  // namespace

TEST_CASE("overovaci ramec: zlate bajty obou stran apssh obalu i obalu relay") {
    const Scenario scenario;
    for (const char* side : {"initiator", "responder"}) {
        CAPTURE(side);
        const io::Json& golden = scenario.fixture.at(std::string(side) + "_auth_frame");
        auto keys = apssh_test::deviceKeys(scenario.fixture.at(side));
        const HandshakeRole role = std::string(side) == "initiator" ? HandshakeRole::Initiator : HandshakeRole::Responder;
        const std::vector<uint8_t> input = handshakeSignatureInput(Envelope::EndToEnd, role, scenario.hash);
        CHECK(toHex(input) == golden.at("signature_input").get<std::string>());
        AuthFrame frame;
        frame.signing_key = keys->signingPublicKey();
        frame.signature = keys->sign(input).value();
        frame.protocol_versions = {1};
        CHECK(toHex(frame.signature) == golden.at("signature").get<std::string>());
        const Result<std::vector<uint8_t>> encoded = encodeAuthFrame(frame);
        REQUIRE(encoded.ok());
        CHECK(toHex(encoded.value()) == golden.at("plaintext").get<std::string>());

        const Result<AuthFrame> decoded = decodeAuthFrame(encoded.value());
        REQUIRE(decoded.ok());
        CHECK(decoded.value().signing_key == frame.signing_key);
        CHECK(decoded.value().signature == frame.signature);
        CHECK(decoded.value().protocol_versions == std::vector<uint16_t>{1});
    }

    const io::Json relay = apssh_test::loadFixture("noise-nk.json");
    const io::Json& golden = relay.at("auth_frame");
    auto keys = apssh_test::deviceKeys(golden.at("device"));
    const HandshakeHash hash = hexArray<32>(relay.at("handshake_hash"));
    const std::vector<uint8_t> input = handshakeSignatureInput(Envelope::Relay, HandshakeRole::Initiator, hash);
    CHECK(toHex(input) == golden.at("signature_input").get<std::string>());
    AuthFrame frame;
    frame.signing_key = keys->signingPublicKey();
    frame.signature = keys->sign(input).value();
    frame.protocol_versions = {1};
    CHECK(toHex(encodeAuthFrame(frame).value()) == golden.at("plaintext").get<std::string>());

    // Relay: kontroly 1, 4 a 5 - bez ocekavaneho protejsku a bez vlastniho podpisoveho klice.
    AuthFrameExpectation expectation;
    expectation.envelope = Envelope::Relay;
    expectation.peer_role = HandshakeRole::Initiator;
    expectation.handshake_hash = hash;
    expectation.own_protocol_versions = kOwnVersions;
    const Result<AuthFrameVerdict> verdict = checkAuthFrame(hexBytes(golden.at("plaintext")), expectation);
    REQUIRE(verdict.ok());
    CHECK(verdict.value().failure == HandshakeFailure::None);
    CHECK(toHex(verdict.value().peer_device_id) == golden.at("device_id").get<std::string>());
}

TEST_CASE("zlate vektory auth_frame_checks: verdikt kontrol na cili v zavaznem poradi") {
    const Scenario scenario;
    const io::Json& checks = scenario.fixture.at("auth_frame_checks");
    REQUIRE(checks.size() == 8);
    for (const io::Json& check : checks) {
        CAPTURE(check.at("description").get<std::string>());
        const Result<AuthFrameVerdict> verdict = checkAuthFrame(hexBytes(check.at("plaintext")), scenario.responderExpectation());
        REQUIRE(verdict.ok());
        const std::string expected = check.at("verdict").get<std::string>();
        if (expected == "ok") {
            CHECK(verdict.value().failure == HandshakeFailure::None);
            CHECK(verdict.value().peer_device_id == scenario.initiator_id);
            CHECK(verdict.value().frame.signing_key == scenario.initiator_key);
        } else {
            CHECK(std::string(handshakeFailureName(verdict.value().failure)) == expected);
        }
    }
}

TEST_CASE("poradi kontrol: drivejsi kontrola ma prednost pred pozdejsi") {
    const Scenario scenario;
    const std::vector<uint8_t> valid = signedFrame(scenario, {1});

    SUBCASE("kontrola 3 pred 4: cizi zarizeni s neplatnym podpisem je peer_mismatch") {
        AuthFrameExpectation expectation = scenario.responderExpectation();
        expectation.expected_peer_device_id = &scenario.responder_id;
        expectation.own_signing_key = nullptr;
        std::vector<uint8_t> broken = valid;
        // Podpis je prvni hodnota mapy: a3 69 "signature" 58 40 <64 B>.
        broken[13 + 10] ^= 0x01;
        CHECK(checkAuthFrame(broken, expectation).value().failure == HandshakeFailure::PeerMismatch);
    }
    SUBCASE("kontrola 2 pred 3 a 4: vlastni klic s neplatnym podpisem je peer_is_self") {
        AuthFrameExpectation expectation = scenario.responderExpectation();
        expectation.own_signing_key = &scenario.initiator_key;
        std::vector<uint8_t> broken = valid;
        broken[13 + 10] ^= 0x01;
        CHECK(checkAuthFrame(broken, expectation).value().failure == HandshakeFailure::PeerIsSelf);
    }
    SUBCASE("kontrola 4 pred 5: neplatny podpis a zadna spolecna verze je signature_invalid") {
        const std::vector<uint8_t> wrong_role = signedFrame(scenario, {2}, Envelope::EndToEnd, HandshakeRole::Responder);
        CHECK(checkAuthFrame(wrong_role, scenario.responderExpectation()).value().failure == HandshakeFailure::SignatureInvalid);
    }
    SUBCASE("podpis nad jinym hashem handshaku neplati") {
        AuthFrameExpectation expectation = scenario.responderExpectation();
        expectation.handshake_hash[0] ^= 0x01;
        CHECK(checkAuthFrame(valid, expectation).value().failure == HandshakeFailure::SignatureInvalid);
    }
    SUBCASE("kontrola 5: verze z prologu (1) musi byt nejvyssi spolecna") {
        CHECK(checkAuthFrame(signedFrame(scenario, {2, 3}), scenario.responderExpectation()).value().failure ==
              HandshakeFailure::VersionMismatch);
        // Obe strany umi 1 i 2: nejvyssi spolecna je 2, ne verze z prologu.
        const std::vector<uint16_t> both = {1, 2};
        AuthFrameExpectation expectation = scenario.responderExpectation();
        expectation.own_protocol_versions = both;
        CHECK(checkAuthFrame(signedFrame(scenario, {1, 2}), expectation).value().failure == HandshakeFailure::VersionMismatch);
        // Protejsek umi i vyssi verzi, ktera spolecna neni: v poradku.
        CHECK(checkAuthFrame(signedFrame(scenario, {1, 7}), scenario.responderExpectation()).value().failure ==
              HandshakeFailure::None);
    }
}

TEST_CASE("kontrola 1: ramec mimo schema je auth_frame_invalid") {
    const Scenario scenario;
    const AuthFrameExpectation expectation = scenario.responderExpectation();
    const auto failureOf = [&](const CborValue& value) {
        return checkAuthFrame(apssh::codec::encodeCbor(value), expectation).value().failure;
    };
    const auto frameWith = [&](const CborValue& key, const CborValue& signature, const CborValue& versions) {
        CborValue map = CborValue::map();
        map.set("signing_key", key);
        map.set("signature", signature);
        map.set("protocol_versions", versions);
        return map;
    };
    const auto versionArray = [](std::initializer_list<uint64_t> values) {
        CborValue array = CborValue::array();
        for (const uint64_t value : values) array.append(CborValue::unsignedInteger(value));
        return array;
    };
    const CborValue key = CborValue::bytes(scenario.initiator_key);
    const CborValue signature = CborValue::bytes(std::vector<uint8_t>(64, 1));

    CHECK(failureOf(frameWith(key, signature, versionArray({1}))) == HandshakeFailure::SignatureInvalid);   // tvar je v poradku
    CHECK(failureOf(frameWith(CborValue::bytes(std::vector<uint8_t>(64, 4)), signature, versionArray({1}))) ==
          HandshakeFailure::AuthFrameInvalid);
    CHECK(failureOf(frameWith(CborValue::bytes(std::vector<uint8_t>(65, 4)), signature, versionArray({1}))) ==
          HandshakeFailure::AuthFrameInvalid);   // 65 B, ale neni to bod krivky
    CHECK(failureOf(frameWith(key, CborValue::bytes(std::vector<uint8_t>(63, 1)), versionArray({1}))) ==
          HandshakeFailure::AuthFrameInvalid);
    CHECK(failureOf(frameWith(key, CborValue::text("podpis"), versionArray({1}))) == HandshakeFailure::AuthFrameInvalid);
    CHECK(failureOf(frameWith(key, signature, versionArray({}))) == HandshakeFailure::AuthFrameInvalid);
    CHECK(failureOf(frameWith(key, signature, versionArray({0}))) == HandshakeFailure::AuthFrameInvalid);
    CHECK(failureOf(frameWith(key, signature, versionArray({65536}))) == HandshakeFailure::AuthFrameInvalid);
    CHECK(failureOf(frameWith(key, signature, versionArray({2, 1}))) == HandshakeFailure::AuthFrameInvalid);
    CHECK(failureOf(frameWith(key, signature, versionArray({1, 1}))) == HandshakeFailure::AuthFrameInvalid);
    CHECK(failureOf(frameWith(key, signature, versionArray({1, 2, 3, 4, 5, 6, 7, 8, 9}))) == HandshakeFailure::AuthFrameInvalid);
    CHECK(failureOf(frameWith(key, signature, CborValue::unsignedInteger(1))) == HandshakeFailure::AuthFrameInvalid);

    CborValue missing = CborValue::map();
    missing.set("signing_key", key);
    missing.set("signature", signature);
    CHECK(failureOf(missing) == HandshakeFailure::AuthFrameInvalid);
    CHECK(failureOf(CborValue::array()) == HandshakeFailure::AuthFrameInvalid);
    CHECK(checkAuthFrame({}, expectation).value().failure == HandshakeFailure::AuthFrameInvalid);
    std::vector<uint8_t> trailing = signedFrame(scenario, {1});
    trailing.push_back(0x00);
    CHECK(checkAuthFrame(trailing, expectation).value().failure == HandshakeFailure::AuthFrameInvalid);

    // Koder odmitne ramec, ktery by prijemce neprijal.
    AuthFrame frame;
    frame.signing_key = scenario.initiator_key;
    frame.protocol_versions = {};
    CHECK(encodeAuthFrame(frame).error().code == ErrorCode::InvalidArgument);
    frame.protocol_versions = {3, 2};
    CHECK(encodeAuthFrame(frame).error().code == ErrorCode::InvalidArgument);
    CHECK(validProtocolVersions(std::vector<uint16_t>{1, 2, 65535}));
    CHECK_FALSE(validProtocolVersions(std::vector<uint16_t>{0}));
}

TEST_CASE("list_state_frame: zlate bajty a odmitani vadnych tvaru") {
    const io::Json messages = apssh_test::loadFixture("messages.json");
    bool found = false;
    for (const io::Json& frame : messages.at("frames")) {
        if (frame.at("name").get<std::string>() != "list_state_frame") continue;
        found = true;
        ListState state;
        state.version = frame.at("value").at("device_list_version").get<uint32_t>();
        state.hash = hexArray<32>(frame.at("value").at("device_list_hash"));
        const Result<std::vector<uint8_t>> encoded = encodeListStateFrame(state);
        REQUIRE(encoded.ok());
        CHECK(toHex(encoded.value()) == frame.at("cbor").get<std::string>());
        const Result<ListState> decoded = decodeListStateFrame(encoded.value());
        REQUIRE(decoded.ok());
        CHECK(decoded.value() == state);
    }
    CHECK(found);

    // Ramce stavu ze scenare apssh obalu: volajici drzi verzi 3, cil verzi 2.
    const io::Json nn = apssh_test::loadFixture("noise-nn.json");
    const io::Json lists = apssh_test::loadFixture("device-list.json");
    const Result<ListState> initiator_state = decodeListStateFrame(hexBytes(nn.at("frames").at(2).at("plaintext")));
    const Result<ListState> responder_state = decodeListStateFrame(hexBytes(nn.at("frames").at(3).at("plaintext")));
    REQUIRE(initiator_state.ok());
    REQUIRE(responder_state.ok());
    CHECK(initiator_state.value().version == 3);
    CHECK(toHex(initiator_state.value().hash) == lists.at("chain").at(2).at("list_hash").get<std::string>());
    CHECK(responder_state.value().version == 2);
    CHECK(toHex(responder_state.value().hash) == lists.at("chain").at(1).at("list_hash").get<std::string>());

    CHECK(encodeListStateFrame(ListState{}).error().code == ErrorCode::InvalidArgument);   // verze 0 neexistuje
    const auto decodeError = [](const CborValue& value) { return decodeListStateFrame(apssh::codec::encodeCbor(value)).error().code; };
    CborValue zero = CborValue::map();
    zero.set("device_list_version", CborValue::unsignedInteger(0));
    zero.set("device_list_hash", CborValue::bytes(std::vector<uint8_t>(32, 1)));
    CHECK(decodeError(zero) == ErrorCode::Format);
    CborValue large = CborValue::map();
    large.set("device_list_version", CborValue::unsignedInteger(4294967296ull));
    large.set("device_list_hash", CborValue::bytes(std::vector<uint8_t>(32, 1)));
    CHECK(decodeError(large) == ErrorCode::Format);
    CborValue short_hash = CborValue::map();
    short_hash.set("device_list_version", CborValue::unsignedInteger(1));
    short_hash.set("device_list_hash", CborValue::bytes(std::vector<uint8_t>(31, 1)));
    CHECK(decodeError(short_hash) == ErrorCode::Format);
    CborValue extra = CborValue::map();
    extra.set("device_list_version", CborValue::unsignedInteger(1));
    extra.set("device_list_hash", CborValue::bytes(std::vector<uint8_t>(32, 1)));
    extra.set("comment", CborValue::text("x"));
    CHECK(decodeError(extra) == ErrorCode::Format);
    CHECK(decodeListStateFrame({}).error().code == ErrorCode::Format);
}
