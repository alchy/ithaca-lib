// @component apssh_control-tests
// @purpose   Test kodeku ridicich zprav: kazdy priklad z messages.json se dekoduje a zakoduje zpet na stejne bajty; vadne priklady a meze se odmitnou.
// @depends   apssh_control
#include <doctest.h>

#include "../support/apssh_test_util.h"

#include <ithaca/apssh/control/messages.h>

#include <map>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::apssh::control;
using apssh_test::hexBytes;
using apssh_test::toHex;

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

TEST_CASE("apssh_control messages: every example decodes and encodes back to the same bytes") {
    const io::Json fixture = apssh_test::loadFixture("messages.json");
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

TEST_CASE("apssh_control messages: examples outside the schema are refused") {
    const io::Json fixture = apssh_test::loadFixture("messages.json");
    REQUIRE(fixture.at("invalid").size() == 14);
    for (const io::Json& example : fixture.at("invalid")) {
        CAPTURE(example.at("description").get<std::string>());
        const DecodedMessage message = decodeMessage(hexBytes(example.at("cbor")));
        CHECK(message.failure != DecodeFailure::None);
    }
}

TEST_CASE("apssh_control messages: failures keep what is needed for the reply") {
    const io::Json fixture = apssh_test::loadFixture("messages.json");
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

TEST_CASE("apssh_control messages: the encoder refuses values outside the schema") {
    Request request;
    request.request_id = 1;
    SUBCASE("e-mail with a capital letter") {
        request.body = Register{"Tomas@firma.cz", "PC-pracovna", DeviceClass::Computer, "apssh"};
        CHECK_FALSE(encodeRequest(request).ok());
        request.body = Register{lowercaseEmail("Tomas@firma.cz"), "PC-pracovna", DeviceClass::Computer, "apssh"};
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
        CHECK(validRealm("apssh"));
        CHECK_FALSE(validRealm("Apssh"));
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

TEST_CASE("apssh_control messages: names of enumerations") {
    CHECK(std::string(messageTypeName(MessageType::DeviceAddApprove)) == "device_add_approve");
    CHECK(messageTypeFromName("incoming_session") == MessageType::IncomingSession);
    CHECK_FALSE(messageTypeFromName("hallo").has_value());
    CHECK(isRequestType(MessageType::Ping));
    CHECK_FALSE(isRequestType(MessageType::Bye));
    CHECK(std::string(protocolErrorName(ProtocolError::StaleList)) == "stale_list");
    CHECK(protocolErrorFromName("peer_offline") == ProtocolError::PeerOffline);
    CHECK(std::string(byeReasonName(ByeReason::Revoked)) == "revoked");
    CHECK(std::string(pendingStateName(PendingState::WaitingAccountInit)) == "waiting_account_init");
}
