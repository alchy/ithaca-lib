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
        {"invite_create_result", MessageType::InviteCreate},
        {"invite_fetch_result", MessageType::InviteFetch},
        {"invite_accept_result", MessageType::InviteAccept},
        {"invite_status_result", MessageType::InviteStatus},
        {"contact_list_result", MessageType::ContactList},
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
    CHECK(requests == 21);
    CHECK(notifications == 16);
    CHECK(results == 18);
    CHECK(errors == 7);
}

TEST_CASE("ap_control messages: examples outside the schema are refused") {
    const io::Json fixture = ap_test::loadFixture("messages.json");
    REQUIRE(fixture.at("invalid").size() == 24);
    for (const io::Json& example : fixture.at("invalid")) {
        CAPTURE(example.at("description").get<std::string>());
        const DecodedMessage message = decodeMessage(hexBytes(example.at("cbor")));
        if (message.failure == DecodeFailure::None && message.kind == MessageKind::Response && !message.response.is_error) {
            // Vysledek nenese typ: o schema rozhoduje az to, na co odpovida. Spatny vysledek nesmi projit u zadneho
            // pozadavku, ktery nevraci prazdny vysledek.
            const MessageType typed[] = {MessageType::InviteCreate, MessageType::InviteAccept, MessageType::InviteStatus};
            bool refused = false;
            for (const MessageType type : typed) refused = refused || !decodeResult(type, message.response.result).ok();
            CHECK(refused);
            continue;
        }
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
        request.body = Register{"Tomas@firma.cz", "PC-pracovna", DeviceClass::Computer, "ap"};
        CHECK_FALSE(encodeRequest(request).ok());
        request.body = Register{lowercaseEmail("Tomas@firma.cz"), "PC-pracovna", DeviceClass::Computer, "ap"};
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
    SUBCASE("invitation: box and expires_in limits") {
        InviteCreate create;
        create.box.assign(kInviteBoxMin - 1, 0);
        request.body = create;
        CHECK_FALSE(encodeRequest(request).ok());
        create.box.assign(kInviteBoxMin, 0);
        request.body = create;
        CHECK(encodeRequest(request).ok());
        create.box.assign(kInviteBoxMax + 1, 0);
        request.body = create;
        CHECK_FALSE(encodeRequest(request).ok());
        CHECK_FALSE(encodeResult(1, InviteCreateResult{0}).ok());
        CHECK_FALSE(encodeResult(1, InviteCreateResult{kInviteWindowSeconds + 1}).ok());
        CHECK(encodeResult(1, InviteCreateResult{kInviteWindowSeconds}).ok());
        CHECK_FALSE(encodeNotification(InviteRequest{InviteHandle{}, std::vector<uint8_t>(kInviteBoxMin, 1), 0}).ok());
    }
    SUBCASE("invitation: status result carries expires_in exactly when waiting") {
        CHECK_FALSE(encodeResult(1, InviteStatusResult{InviteState::Waiting, 0}).ok());
        CHECK(encodeResult(1, InviteStatusResult{InviteState::Waiting, 5}).ok());
        // expires_in u ukonceneho stavu se nekoduje (hodnota se ignoruje), vysledek je platny a kratky
        CHECK(encodeResult(1, InviteStatusResult{InviteState::Done, 0}).ok());
    }
    SUBCASE("invitation: contact list is limited to 512 entries") {
        ContactListResult list;
        for (size_t index = 0; index < kContactsMax; ++index) list.contacts.push_back({"u_0123456789abcdef0123456789abcdef", 1});
        CHECK(encodeResult(1, list).ok());
        list.contacts.push_back({"u_0123456789abcdef0123456789abcdef", 1});
        CHECK_FALSE(encodeResult(1, list).ok());
    }
    SUBCASE("text checks") {
        CHECK(validRealm("ap"));
        CHECK_FALSE(validRealm("Ap"));
        CHECK_FALSE(validRealm(""));
        CHECK(validEmail("tomas@firma.cz"));
        CHECK_FALSE(validEmail("tomas"));
        CHECK(validUserId("u_0123456789abcdef0123456789abcdef"));
        CHECK_FALSE(validUserId("u_0123456789ABCDEF0123456789abcdef"));
        CHECK(validApplication("apssh"));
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
    CHECK(std::string(messageTypeName(MessageType::InviteAccept)) == "invite_accept");
    CHECK(messageTypeFromName("invite_result") == MessageType::InviteResult);
    CHECK(isRequestType(MessageType::ContactList));
    CHECK_FALSE(isRequestType(MessageType::InviteRequest));
    CHECK(protocolErrorFromName("contact_limit") == ProtocolError::ContactLimit);
    CHECK(std::string(protocolErrorName(ProtocolError::DeviceLimit)) == "device_limit");
}
