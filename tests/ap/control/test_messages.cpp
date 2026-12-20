// @component ap_control-tests
// @purpose   Test kodeku ridicich zprav: kazdy priklad z messages.json se dekoduje a zakoduje zpet na stejne bajty; vadne priklady a meze se odmitnou.
// @depends   ap_control
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/control/messages.h>

#include <map>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::control;
using ap_test::hexBytes;
using ap_test::toHex;

namespace {

// Na ktery pozadavek odpovida priklad vysledku (pravidlo "{reply_to: request_id, result: X}").
MessageType requestOfResult(const std::string& rule) {
    static const std::map<std::string, MessageType> kRules = {
        {"hello_result", MessageType::Hello},
        {"register_result", MessageType::Register},
        {"register_confirm_result", MessageType::RegisterConfirm},
        {"empty_result", MessageType::AccountInit},
        {"device_add_request_result", MessageType::DeviceAddRequest},
        {"device_add_confirm_result", MessageType::DeviceAddConfirm},
        {"connect_result", MessageType::Connect},
    };
    for (const auto& [name, type] : kRules) {
        if (rule.find("result: " + name + "}") != std::string::npos) return type;
    }
    FAIL("unknown result rule: " << rule);
    return MessageType::Ping;
}

}  // namespace

TEST_CASE("ap_control messages: every example decodes and encodes back to the same bytes") {
    const io::Json fixture = ap_test::loadFixture("messages.json");
    size_t requests = 0, results = 0, errors = 0, notifications = 0;
    for (const io::Json& example : fixture.at("messages")) {
        const std::string name = example.at("name").get<std::string>();
        const std::string rule = example.at("rule").get<std::string>();
        CAPTURE(name);
        const std::vector<uint8_t> bytes = hexBytes(example.at("cbor"));
        const DecodedMessage message = decodeMessage(bytes);
        REQUIRE(message.failure == DecodeFailure::None);
        Result<std::vector<uint8_t>> encoded = makeError(ErrorCode::Internal, "not encoded");
        switch (*message.kind) {
            case MessageKind::Request:
                ++requests;
                CHECK(message.request_id == message.request.request_id);
                CHECK(std::string(messageTypeName(requestType(message.request.body))) == example.at("value").at("type").get<std::string>());
                encoded = encodeRequest(message.request);
                break;
            case MessageKind::Notification:
                ++notifications;
                CHECK(std::string(messageTypeName(notificationType(message.notification))) ==
                      example.at("value").at("type").get<std::string>());
                encoded = encodeNotification(message.notification);
                break;
            case MessageKind::Response:
                if (message.response.is_error) {
                    ++errors;
                    encoded = encodeError(message.response.reply_to, message.response.error);
                } else {
                    ++results;
                    const Result<ResultBody> result = decodeResult(requestOfResult(rule), message.response.result);
                    REQUIRE_MESSAGE(result.ok(), errorText(result.error()));
                    encoded = encodeResult(message.response.reply_to, result.value());
                }
                break;
        }
        REQUIRE_MESSAGE(encoded.ok(), errorText(encoded.error()));
        CHECK(toHex(encoded.value()) == toHex(bytes));
    }
    CHECK(requests == 12);
    CHECK(notifications == 12);
    CHECK(results == 11);
    CHECK(errors == 3);
}

TEST_CASE("ap_control messages: examples outside the schema are refused") {
    const io::Json fixture = ap_test::loadFixture("messages.json");
    REQUIRE(fixture.at("invalid").size() == 14);
    for (const io::Json& example : fixture.at("invalid")) {
        CAPTURE(example.at("description").get<std::string>());
        const DecodedMessage message = decodeMessage(hexBytes(example.at("cbor")));
        CHECK(message.failure != DecodeFailure::None);
    }
}

TEST_CASE("ap_control messages: failures keep what is needed for the reply") {
    const io::Json fixture = ap_test::loadFixture("messages.json");
    const auto invalid = [&](const char* description) {
        for (const io::Json& example : fixture.at("invalid")) {
            if (example.at("description").get<std::string>() == description) return decodeMessage(hexBytes(example.at("cbor")));
        }
        FAIL("invalid example not found: " << description);
        return DecodedMessage{};
    };
    SUBCASE("unknown type with request_id is answered with unknown_type") {
        const DecodedMessage message = invalid("neznamy type");
        CHECK(message.failure == DecodeFailure::UnknownType);
        CHECK(message.kind == MessageKind::Request);
        CHECK(message.request_id == 1u);
    }
    SUBCASE("request outside the schema keeps request_id") {
        const DecodedMessage message = invalid("totp_code s peti cislicemi");
        CHECK(message.failure == DecodeFailure::Invalid);
        CHECK(message.kind == MessageKind::Request);
        CHECK(message.request_id == 3u);
    }
    SUBCASE("response outside the schema has no request_id") {
        const DecodedMessage message = invalid("neznamy kod chyby");
        CHECK(message.failure == DecodeFailure::Invalid);
        CHECK_FALSE(message.request_id.has_value());
    }
    SUBCASE("bytes that are not CBOR") {
        const std::vector<uint8_t> garbage = {0xff, 0x00};
        CHECK(decodeMessage(garbage).failure == DecodeFailure::Invalid);
        CHECK(decodeMessage({}).failure == DecodeFailure::Invalid);
    }
    SUBCASE("message over the frame size") {
        const std::vector<uint8_t> large(kControlMessageMaxSize + 1, 0x00);
        CHECK(decodeMessage(large).failure == DecodeFailure::TooLarge);
    }
}

TEST_CASE("ap_control messages: the encoder refuses values outside the schema") {
    Request request;
    request.request_id = 1;
    SUBCASE("e-mail with a capital letter") {
        request.body = Register{"Tomas@example.test", "PC-pracovna", DeviceClass::Computer, "ap"};
        CHECK_FALSE(encodeRequest(request).ok());
        request.body = Register{lowercaseEmail("Tomas@example.test"), "PC-pracovna", DeviceClass::Computer, "ap"};
        CHECK(encodeRequest(request).ok());
    }
    SUBCASE("totp code") {
        request.body = RegisterConfirm{Id16{}, "49281"};
        CHECK_FALSE(encodeRequest(request).ok());
        request.body = RegisterConfirm{Id16{}, "492817"};
        CHECK(encodeRequest(request).ok());
    }
    SUBCASE("retry_after belongs to throttled and unavailable only") {
        CHECK_FALSE(encodeError(1, ErrorInfo{ProtocolError::Throttled, 0}).ok());
        CHECK(encodeError(1, ErrorInfo{ProtocolError::Throttled, 900}).ok());
        CHECK_FALSE(encodeError(1, ErrorInfo{ProtocolError::Unavailable, kRetryAfterMax + 1}).ok());
        CHECK_FALSE(encodeError(1, ErrorInfo{ProtocolError::BadCode, 5}).ok());
        CHECK(encodeError(1, ErrorInfo{ProtocolError::BadCode, 0}).ok());
    }
    SUBCASE("device_add_resolved: resolver exactly when not expired") {
        DeviceAddResolved resolved;
        resolved.outcome = DeviceAddOutcome::Expired;
        CHECK(encodeNotification(resolved).ok());
        resolved.resolved_by_device_id = DeviceId{};
        CHECK_FALSE(encodeNotification(resolved).ok());
        resolved.outcome = DeviceAddOutcome::Approved;
        CHECK(encodeNotification(resolved).ok());
        resolved.resolved_by_device_id.reset();
        CHECK_FALSE(encodeNotification(resolved).ok());
    }
    SUBCASE("text checks") {
        CHECK(validRealm("ap"));
        CHECK_FALSE(validRealm("Ap"));
        CHECK_FALSE(validRealm(""));
        CHECK(validEmail("tomas@example.test"));
        CHECK_FALSE(validEmail("tomas"));
        CHECK(validUserId("u_0123456789abcdef0123456789abcdef"));
        CHECK_FALSE(validUserId("u_0123456789ABCDEF0123456789abcdef"));
        CHECK(validApplication("shell"));
        CHECK_FALSE(validApplication("1x"));
        CHECK(validVersionText("1.0.0"));
        CHECK_FALSE(validVersionText("1.0"));
        CHECK(validClientAddress("2001:db8::24"));
        CHECK_FALSE(validClientAddress("relay.example.org"));
        CHECK(validLegNode("1"));
        CHECK_FALSE(validLegNode(""));
        CHECK(validRegistrationCode("7319"));
        CHECK_FALSE(validRegistrationCode("731"));
    }
}

TEST_CASE("ap_control messages: names of enumerations") {
    CHECK(std::string(messageTypeName(MessageType::DeviceAddApprove)) == "device_add_approve");
    CHECK(messageTypeFromName("incoming_session") == MessageType::IncomingSession);
    CHECK_FALSE(messageTypeFromName("hallo").has_value());
    CHECK(isRequestType(MessageType::Ping));
    CHECK_FALSE(isRequestType(MessageType::Bye));
    CHECK(std::string(protocolErrorName(ProtocolError::StaleList)) == "stale_list");
    CHECK(protocolErrorFromName("peer_offline") == ProtocolError::PeerOffline);
    CHECK(std::string(byeReasonName(ByeReason::Revoked)) == "revoked");
    CHECK(std::string(pendingStateName(PendingState::WaitingAccountInit)) == "waiting_account_init");
    CHECK(std::string(messageTypeName(MessageType::InviteCreate)) == "invite_create");
    CHECK(std::string(messageTypeName(MessageType::ContactRemove)) == "contact_remove");
    CHECK(std::string(messageTypeName(MessageType::InviteRequest)) == "invite_request");
    CHECK(std::string(messageTypeName(MessageType::InviteResult)) == "invite_result");
    CHECK(std::string(messageTypeName(MessageType::InviteCancelled)) == "invite_cancelled");
    CHECK(isRequestType(MessageType::InviteCreate));
    CHECK(isRequestType(MessageType::ContactRemove));
    CHECK_FALSE(isRequestType(MessageType::InviteRequest));
    CHECK(protocolErrorFromName("invite_invalid") == ProtocolError::InviteInvalid);
    CHECK(protocolErrorFromName("invite_expired") == ProtocolError::InviteExpired);
    CHECK(protocolErrorFromName("contact_limit") == ProtocolError::ContactLimit);
    CHECK(inviteOutcomeFromName("pending") == InviteOutcome::Pending);
    CHECK(inviteOutcomeFromName("done") == InviteOutcome::Done);
}

TEST_CASE("ap_control messages: invite_* and contact_remove roundtrip and 16 KiB box limit") {
    const InviteHandle handle = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
    const std::vector<uint8_t> small_box = {0xAA, 0xBB, 0xCC, 0xDD};
    const std::vector<uint8_t> max_box(kInviteBoxMaxBytes, 0x42);
    const std::vector<uint8_t> oversized_box(kInviteBoxMaxBytes + 1, 0x42);
    const std::string peer_user = "u_0123456789abcdef0123456789abcdef";

    auto roundtripRequest = [](const Request& req) {
        const Result<std::vector<uint8_t>> encoded = encodeRequest(req);
        REQUIRE_MESSAGE(encoded.ok(), errorText(encoded.error()));
        const DecodedMessage decoded = decodeMessage(encoded.value());
        REQUIRE(decoded.failure == DecodeFailure::None);
        REQUIRE(decoded.kind == MessageKind::Request);
        CHECK(decoded.request == req);
    };
    auto roundtripResult = [](MessageType req_type, const ResultBody& body) {
        const Result<std::vector<uint8_t>> encoded = encodeResult(7, body);
        REQUIRE_MESSAGE(encoded.ok(), errorText(encoded.error()));
        const DecodedMessage decoded = decodeMessage(encoded.value());
        REQUIRE(decoded.failure == DecodeFailure::None);
        REQUIRE(decoded.kind == MessageKind::Response);
        REQUIRE_FALSE(decoded.response.is_error);
        const Result<ResultBody> parsed = decodeResult(req_type, decoded.response.result);
        REQUIRE_MESSAGE(parsed.ok(), errorText(parsed.error()));
        CHECK(parsed.value() == body);
    };
    auto roundtripNotification = [](const Notification& notif) {
        const Result<std::vector<uint8_t>> encoded = encodeNotification(notif);
        REQUIRE_MESSAGE(encoded.ok(), errorText(encoded.error()));
        const DecodedMessage decoded = decodeMessage(encoded.value());
        REQUIRE(decoded.failure == DecodeFailure::None);
        REQUIRE(decoded.kind == MessageKind::Notification);
        CHECK(decoded.notification == notif);
    };

    SUBCASE("all 8 requests and their results roundtrip") {
        roundtripRequest(Request{1, InviteCreate{handle, small_box}});
        roundtripRequest(Request{2, InviteCreate{handle, max_box}});
        roundtripRequest(Request{3, InviteCancel{handle}});
        roundtripRequest(Request{4, InviteFetch{handle}});
        roundtripRequest(Request{5, InviteAccept{handle, small_box}});
        roundtripRequest(Request{6, InviteAccept{handle, max_box}});
        roundtripRequest(Request{7, InviteDone{handle}});
        roundtripRequest(Request{8, InviteReject{handle}});
        roundtripRequest(Request{9, InviteStatus{handle}});
        roundtripRequest(Request{10, ContactRemove{peer_user}});

        roundtripResult(MessageType::InviteCreate, InviteCreateResult{handle, 300});
        roundtripResult(MessageType::InviteCancel, EmptyResult{});
        roundtripResult(MessageType::InviteFetch, InviteFetchResult{max_box, 299});
        roundtripResult(MessageType::InviteAccept, InviteAcceptResult{300});
        roundtripResult(MessageType::InviteDone, EmptyResult{});
        roundtripResult(MessageType::InviteReject, EmptyResult{});
        roundtripResult(MessageType::InviteStatus, InviteStatusResult{InviteOutcome::Pending, 120});
        roundtripResult(MessageType::InviteStatus, InviteStatusResult{InviteOutcome::Done, 0});
        roundtripResult(MessageType::InviteStatus, InviteStatusResult{InviteOutcome::Rejected, 0});
        roundtripResult(MessageType::InviteStatus, InviteStatusResult{InviteOutcome::Expired, 0});
        roundtripResult(MessageType::ContactRemove, EmptyResult{});
    }

    SUBCASE("all 3 notifications roundtrip") {
        roundtripNotification(InviteRequest{handle, max_box, 300});
        roundtripNotification(InviteResult{handle, InviteOutcome::Done});
        roundtripNotification(InviteResult{handle, InviteOutcome::Rejected});
        roundtripNotification(InviteResult{handle, InviteOutcome::Expired});
        roundtripNotification(InviteCancelled{handle});
    }

    SUBCASE("box size bounds (0 and > 16384 B) and schema violations are rejected") {
        CHECK_FALSE(encodeRequest(Request{1, InviteCreate{handle, {}}}).ok());
        CHECK_FALSE(encodeRequest(Request{1, InviteCreate{handle, oversized_box}}).ok());
        CHECK_FALSE(encodeRequest(Request{1, InviteAccept{handle, {}}}).ok());
        CHECK_FALSE(encodeRequest(Request{1, InviteAccept{handle, oversized_box}}).ok());
        CHECK_FALSE(encodeRequest(Request{1, ContactRemove{"not_a_user"}}).ok());

        CHECK_FALSE(encodeResult(1, InviteFetchResult{{}, 300}).ok());
        CHECK_FALSE(encodeResult(1, InviteFetchResult{oversized_box, 300}).ok());
        CHECK_FALSE(encodeResult(1, InviteCreateResult{handle, 0}).ok());
        CHECK_FALSE(encodeResult(1, InviteStatusResult{InviteOutcome::Pending, 0}).ok());
        CHECK_FALSE(encodeNotification(InviteRequest{handle, oversized_box, 300}).ok());
        CHECK_FALSE(encodeNotification(InviteResult{handle, InviteOutcome::Pending}).ok());

        // Overeni prisneho dekodovani z raw CBOR s boxem > 16384 B.
        ap::codec::CborValue raw = ap::codec::CborValue::map();
        raw.set("type", ap::codec::CborValue::text("invite_create"));
        raw.set("request_id", ap::codec::CborValue::unsignedInteger(1));
        raw.set("handle", ap::codec::CborValue::bytes(handle));
        raw.set("box", ap::codec::CborValue::bytes(oversized_box));
        const DecodedMessage decoded = decodeMessage(ap::codec::encodeCbor(raw));
        CHECK(decoded.failure == DecodeFailure::Invalid);
    }
}

TEST_CASE("ap_control messages: group_edges_sync request and result roundtrip and bounds") {
    const std::string u1 = "u_0123456789abcdef0123456789abcdef";
    const std::string u2 = "u_fedcba9876543210fedcba9876543210";

    // Platny pozadavek remove=false s 2 cleny.
    Request sync_add{42, GroupEdgesSync{"grp_alpha-1", {u1, u2}, false}};
    const auto enc_add = encodeRequest(sync_add);
    REQUIRE_MESSAGE(enc_add.ok(), errorText(enc_add.error()));
    const DecodedMessage dec_add = decodeMessage(enc_add.value());
    REQUIRE(dec_add.failure == DecodeFailure::None);
    REQUIRE(dec_add.kind == MessageKind::Request);
    CHECK(dec_add.request == sync_add);

    // Platny pozadavek remove=true smi mit prazdne member_user_ids.
    Request sync_rm{43, GroupEdgesSync{"grp_alpha-1", {}, true}};
    const auto enc_rm = encodeRequest(sync_rm);
    REQUIRE_MESSAGE(enc_rm.ok(), errorText(enc_rm.error()));
    const DecodedMessage dec_rm = decodeMessage(enc_rm.value());
    REQUIRE(dec_rm.failure == DecodeFailure::None);
    CHECK(dec_rm.request == sync_rm);

    // Vysledek group_edges_sync_result.
    const auto enc_res = encodeResult(42, GroupEdgesSyncResult{});
    REQUIRE_MESSAGE(enc_res.ok(), errorText(enc_res.error()));
    const DecodedMessage dec_res = decodeMessage(enc_res.value());
    REQUIRE(dec_res.failure == DecodeFailure::None);
    REQUIRE(dec_res.kind == MessageKind::Response);
    const auto parsed_res = decodeResult(MessageType::GroupEdgesSync, dec_res.response.result);
    REQUIRE_MESSAGE(parsed_res.ok(), errorText(parsed_res.error()));
    CHECK(std::holds_alternative<GroupEdgesSyncResult>(parsed_res.value()));

    // Neplatne tvary: prazdne member_user_ids pri remove=false, > 32 clenu, spatne group_id, spatne user_id.
    CHECK_FALSE(encodeRequest(Request{1, GroupEdgesSync{"grp_1", {}, false}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, GroupEdgesSync{"", {u1}, false}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, GroupEdgesSync{"bad group", {u1}, false}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, GroupEdgesSync{std::string(65, 'g'), {u1}, false}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, GroupEdgesSync{"grp_1", {"bad_user"}, false}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, GroupEdgesSync{"grp_1", std::vector<std::string>(33, u1), false}}).ok());
}
