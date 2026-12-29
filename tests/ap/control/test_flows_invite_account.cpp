// @component ap_control-tests
// @purpose   Test uctu protejsku pozvanky (verze 4): pole peer_user_id ve vysledku invite_fetch a v oznameni invite_request - kodek, povinnost na relay a v klientovi verze 4, vynechani a ignorovani pod verzi 4.
// @depends   -
#include <doctest.h>

#include "control_client_test_access.h"
#include "control_test_relay.h"

#include <string>
#include <vector>

using namespace control_test;
using ithaca::ap::codec::CborValue;

namespace {

const InviteHandle kHandle = {1, 2, 3, 4, 5, 6, 7, 8};
const std::string  kPeer = "u_00112233445566778899aabbccddeeff";

const std::vector<uint16_t> kV4 = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox,
                                   kControlProtocolVersionInviteNotices, kControlProtocolVersionAccountBinding};
const std::vector<uint16_t> kV3 = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox,
                                   kControlProtocolVersionInviteNotices};

struct Scenario {
    io::Json  fixture = ap_test::loadFixture("control-flows.json");
    TestRelay relay{fixture};

    Scenario(std::vector<uint16_t> client, std::vector<uint16_t> server) {
        relay.client_versions = std::move(client);
        relay.server_versions = std::move(server);
        relay.addAccount(relay.bytes("signed_list_1"));
    }
    Connection& pc() {
        Connection& connection = relay.open("pc", "pc", relay.clientAccount(relay.bytes("signed_list_1"), relay.bytes("wrapped_for_pc")));
        REQUIRE(connection.client->isRegistered());
        return connection;
    }
};

// Vysledek invite_fetch v obalu odpovedi (telo az pres decodeResult).
Result<ResultBody> fetchResult(const CborValue& body) {
    CborValue map = CborValue::map();
    map.set("reply_to", CborValue::unsignedInteger(3));
    map.set("result", body);
    const DecodedMessage decoded = decodeMessage(ithaca::ap::codec::encodeCbor(map));
    if (decoded.failure != DecodeFailure::None) return makeError(ErrorCode::Format, "envelope");
    return decodeResult(MessageType::InviteFetch, decoded.response.result);
}

CborValue fetchBody() {
    CborValue body = CborValue::map();
    body.set("box", CborValue::bytes(std::vector<uint8_t>(16, 0x42)));
    body.set("expires_in", CborValue::unsignedInteger(300));
    return body;
}

}  // namespace

TEST_CASE("invite peer account: kodek - peer_user_id je volitelny a projde beze zmeny") {
    const Result<ResultBody> without = fetchResult(fetchBody());
    REQUIRE(without.ok());
    CHECK_FALSE(std::get<InviteFetchResult>(without.value()).peer_user_id.has_value());

    CborValue with = fetchBody();
    with.set("peer_user_id", CborValue::text(kPeer));
    const Result<ResultBody> decoded = fetchResult(with);
    REQUIRE(decoded.ok());
    CHECK(std::get<InviteFetchResult>(decoded.value()).peer_user_id == kPeer);

    // Vysledek bez pole ma stejne bajty jako pred verzi 4.
    const Result<std::vector<uint8_t>> plain = encodeResult(3, InviteFetchResult{{1, 2}, 300, std::nullopt});
    REQUIRE(plain.ok());
    CborValue expected = CborValue::map();
    expected.set("reply_to", CborValue::unsignedInteger(3));
    CborValue expected_body = CborValue::map();
    expected_body.set("box", CborValue::bytes(std::vector<uint8_t>{1, 2}));
    expected_body.set("expires_in", CborValue::unsignedInteger(300));
    expected.set("result", expected_body);
    CHECK(plain.value() == ithaca::ap::codec::encodeCbor(expected));

    InviteRequest request{kHandle, std::vector<uint8_t>(16, 7), 300, kPeer};
    const Result<std::vector<uint8_t>> encoded = encodeNotification(request);
    REQUIRE(encoded.ok());
    const DecodedMessage message = decodeMessage(encoded.value());
    REQUIRE(message.failure == DecodeFailure::None);
    CHECK(std::get<InviteRequest>(message.notification) == request);
}

TEST_CASE("invite peer account: kodek - peer_user_id mimo tvar u_ + 32 hex neprojde") {
    for (const std::string& bad : {std::string(), std::string("u_alice"), std::string("u_00112233445566778899AABBCCDDEEFF"),
                                   kPeer + "0"}) {
        CborValue body = fetchBody();
        body.set("peer_user_id", CborValue::text(bad));
        CHECK_FALSE(fetchResult(body).ok());
        CHECK_FALSE(encodeResult(1, InviteFetchResult{{1}, 300, bad}).ok());
        CHECK_FALSE(encodeNotification(InviteRequest{kHandle, {1}, 300, bad}).ok());
    }
    CborValue number = fetchBody();
    number.set("peer_user_id", CborValue::unsignedInteger(5));
    CHECK_FALSE(fetchResult(number).ok());
}

TEST_CASE("invite peer account: verze 4 - relay posle ucet tvurce i prijemce, klient ho preda v udalosti") {
    Scenario s(kV4, kV4);
    Connection& pc = s.pc();
    REQUIRE(pc.client->protocolVersion() == kControlProtocolVersionAccountBinding);

    REQUIRE(pc.client->fetchInvite(kHandle, s.relay.now_ms).ok());
    s.relay.pump();
    CHECK(s.relay.invite_fetch_refusals.empty());
    const InviteFetched* fetched = pc.last<InviteFetched>();
    REQUIRE(fetched != nullptr);
    CHECK(fetched->peer_user_id == kPeer);
    CHECK(fetched->box == s.relay.invite_fetch_box);

    REQUIRE(pc.server->notify(InviteRequest{kHandle, std::vector<uint8_t>(16, 9), 300, kPeer}).ok());
    s.relay.pump();
    const InviteRequestReceived* request = pc.last<InviteRequestReceived>();
    REQUIRE(request != nullptr);
    CHECK(request->peer_user_id == kPeer);
}

TEST_CASE("invite peer account: verze 4 - relay bez platneho uctu vysledek ani oznameni neposle") {
    // Kazda hodnota zvlast: odmitnuty vysledek nechava prikaz otevreny a dalsi by cekal ve fronte.
    for (const std::string& bad : {std::string(), std::string("u_alice")}) {
        Scenario s(kV4, kV4);
        Connection& pc = s.pc();
        s.relay.invite_peer_user_id = bad;
        REQUIRE(pc.client->fetchInvite(kHandle, s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(s.relay.invite_fetch_refusals.size() == 1);
        CHECK(pc.last<InviteFetched>() == nullptr);
    }
    Scenario s(kV4, kV4);
    Connection& pc = s.pc();
    CHECK_FALSE(pc.server->notify(InviteRequest{kHandle, std::vector<uint8_t>(16, 9), 300, std::nullopt}).ok());
    CHECK_FALSE(pc.server->notify(InviteRequest{kHandle, std::vector<uint8_t>(16, 9), 300, std::string("u_alice")}).ok());
    CHECK_FALSE(pc.server->notify(InviteRequest{kHandle, std::vector<uint8_t>(16, 9), 300,
                                                std::string("u_00112233445566778899AABBCCDDEEFF")}).ok());
    const Result<bool> offered = pc.server->offerNotification(InviteRequest{kHandle, std::vector<uint8_t>(16, 9), 300, std::nullopt});
    CHECK_FALSE(offered.ok());
    s.relay.pump();
    CHECK(pc.last<InviteRequestReceived>() == nullptr);
}

TEST_CASE("invite peer account: klient verze 4 odmitne vysledek i oznameni bez uctu protejsku") {
    SUBCASE("vysledek invite_fetch") {
        Scenario s(kV4, kV4);
        Connection& pc = s.pc();
        ControlClientTestAccess::fetchResult(*pc.client, kHandle, InviteFetchResult{{1, 2, 3}, 300, std::nullopt},
                                             s.relay.now_ms);
        s.relay.pump();
        CHECK(pc.last<InviteFetched>() == nullptr);
        CHECK(pc.client->closeReason() == CloseReason::ProtocolViolation);
    }
    SUBCASE("oznameni invite_request") {
        Scenario s(kV4, kV4);
        Connection& pc = s.pc();
        ControlClientTestAccess::notification(*pc.client, InviteRequest{kHandle, {1, 2, 3}, 300, std::nullopt},
                                              s.relay.now_ms);
        s.relay.pump();
        CHECK(pc.last<InviteRequestReceived>() == nullptr);
        CHECK(pc.client->closeReason() == CloseReason::ProtocolViolation);
    }
}

TEST_CASE("invite peer account: pod verzi 4 se ucet neposle a klient ho ignoruje") {
    SUBCASE("relay verze 4, klient verze 3: pole se vynecha") {
        Scenario s(kV3, kV4);
        Connection& pc = s.pc();
        REQUIRE(pc.client->protocolVersion() == kControlProtocolVersionInviteNotices);
        REQUIRE(pc.client->fetchInvite(kHandle, s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(s.relay.invite_fetch_refusals.empty());
        REQUIRE(pc.last<InviteFetched>() != nullptr);
        CHECK(pc.last<InviteFetched>()->peer_user_id.empty());

        // Relay na spojeni verze 3 ucet nevyzaduje; kdyz ho preda, nedostane se ke klientovi.
        s.relay.invite_peer_user_id.clear();
        REQUIRE(pc.client->fetchInvite(kHandle, s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(s.relay.invite_fetch_refusals.empty());
        REQUIRE(pc.server->notify(InviteRequest{kHandle, std::vector<uint8_t>(16, 9), 300, kPeer}).ok());
        REQUIRE(pc.server->notify(InviteRequest{kHandle, std::vector<uint8_t>(16, 9), 300, std::nullopt}).ok());
        s.relay.pump();
        REQUIRE(pc.last<InviteRequestReceived>() != nullptr);
        CHECK(pc.last<InviteRequestReceived>()->peer_user_id.empty());
        CHECK(pc.client->state() != ControlClient::State::Closed);
    }
    SUBCASE("relay, ktery gating nedodrzi: klient verze 3 pole ignoruje") {
        Scenario s(kV3, kV3);
        Connection& pc = s.pc();
        ControlClientTestAccess::fetchResult(*pc.client, kHandle, InviteFetchResult{{1, 2, 3}, 300, kPeer},
                                             s.relay.now_ms);
        ControlClientTestAccess::notification(*pc.client, InviteRequest{kHandle, {1, 2, 3}, 300, kPeer}, s.relay.now_ms);
        s.relay.pump();
        REQUIRE(pc.last<InviteFetched>() != nullptr);
        CHECK(pc.last<InviteFetched>()->peer_user_id.empty());
        REQUIRE(pc.last<InviteRequestReceived>() != nullptr);
        CHECK(pc.last<InviteRequestReceived>()->peer_user_id.empty());
    }
}
