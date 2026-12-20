// @component ap_control-tests
// @purpose   Test kodeku zprav verze 2: parovani se zavazkem (commit, challenge, reveal, claimed), offline schranka a push, nove chyby; puvodni typy si drzi jmena i hodnoty.
// @depends   ap_control
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/control/messages.h>

#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::control;

namespace {

void roundtripRequest(const Request& request) {
    const Result<std::vector<uint8_t>> encoded = encodeRequest(request);
    REQUIRE_MESSAGE(encoded.ok(), errorText(encoded.error()));
    const DecodedMessage decoded = decodeMessage(encoded.value());
    REQUIRE(decoded.failure == DecodeFailure::None);
    REQUIRE(decoded.kind == MessageKind::Request);
    CHECK(decoded.request == request);
}

void roundtripResult(MessageType request_type, const ResultBody& body) {
    const Result<std::vector<uint8_t>> encoded = encodeResult(9, body);
    REQUIRE_MESSAGE(encoded.ok(), errorText(encoded.error()));
    const DecodedMessage decoded = decodeMessage(encoded.value());
    REQUIRE(decoded.failure == DecodeFailure::None);
    REQUIRE(decoded.kind == MessageKind::Response);
    const Result<ResultBody> parsed = decodeResult(request_type, decoded.response.result);
    REQUIRE_MESSAGE(parsed.ok(), errorText(parsed.error()));
    CHECK(parsed.value() == body);
}

void roundtripNotification(const Notification& notification) {
    const Result<std::vector<uint8_t>> encoded = encodeNotification(notification);
    REQUIRE_MESSAGE(encoded.ok(), errorText(encoded.error()));
    const DecodedMessage decoded = decodeMessage(encoded.value());
    REQUIRE(decoded.failure == DecodeFailure::None);
    REQUIRE(decoded.kind == MessageKind::Notification);
    CHECK(decoded.notification == notification);
}

template <size_t N>
std::array<uint8_t, N> filled(uint8_t value) {
    std::array<uint8_t, N> out{};
    out.fill(value);
    return out;
}

DecodeFailure decodeRaw(const ap::codec::CborValue& value) { return decodeMessage(ap::codec::encodeCbor(value)).failure; }

}  // namespace

TEST_CASE("verze 2: puvodni typy a chyby maji stejna jmena i ciselne hodnoty, nove jsou na konci") {
    CHECK(static_cast<int>(MessageType::GroupEdgesSync) == 19);
    CHECK(static_cast<int>(MessageType::RegisterEmailConfirmed) == 20);
    CHECK(static_cast<int>(MessageType::InviteCancelled) == 31);
    CHECK(static_cast<int>(MessageType::DeviceAddChallenge) == 32);
    CHECK(static_cast<int>(ProtocolError::ContactLimit) == 16);
    CHECK(static_cast<int>(ProtocolError::MailboxFull) == 17);
    for (int index = 0; index <= static_cast<int>(MessageType::InviteCancelled); ++index) {
        const auto type = static_cast<MessageType>(index);
        CHECK_FALSE(isVersion2Type(type));
        CHECK(messageTypeFromName(messageTypeName(type)) == type);
        CHECK(isRequestType(type) == (index <= static_cast<int>(MessageType::GroupEdgesSync)));
    }
    const MessageType requests[] = {MessageType::DeviceAddChallenge, MessageType::DeviceAddReveal, MessageType::PushRegister,
                                    MessageType::PushUnregister,     MessageType::MailboxPut,      MessageType::MailboxFetch,
                                    MessageType::MailboxAck};
    for (const MessageType type : requests) {
        CHECK(isVersion2Type(type));
        CHECK(isRequestType(type));
    }
    const MessageType notifications[] = {MessageType::DeviceAddChallenged, MessageType::DeviceAddRevealed,
                                         MessageType::DeviceAddClaimed, MessageType::MailboxAvailable};
    for (const MessageType type : notifications) {
        CHECK(isVersion2Type(type));
        CHECK_FALSE(isRequestType(type));
    }
    CHECK(std::string(messageTypeName(MessageType::DeviceAddChallenge)) == "device_add_challenge");
    CHECK(std::string(messageTypeName(MessageType::DeviceAddReveal)) == "device_add_reveal");
    CHECK(std::string(messageTypeName(MessageType::MailboxAvailable)) == "mailbox_available");
    CHECK(requestType(RequestBody{MailboxAck{}}) == MessageType::MailboxAck);
    CHECK(requestType(RequestBody{GroupEdgesSync{}}) == MessageType::GroupEdgesSync);
    CHECK(notificationType(Notification{InviteCancelled{}}) == MessageType::InviteCancelled);
    CHECK(notificationType(Notification{DeviceAddClaimed{}}) == MessageType::DeviceAddClaimed);
    CHECK(std::string(protocolErrorName(ProtocolError::MailboxFull)) == "mailbox_full");
    CHECK(protocolErrorFromName("group_limit") == ProtocolError::GroupLimit);
    CHECK(protocolErrorFromName("group_member_limit") == ProtocolError::GroupMemberLimit);
    CHECK(pushPlatformFromName("apns") == PushPlatform::Apns);
    CHECK_FALSE(pushPlatformFromName("gcm").has_value());
}

TEST_CASE("verze 2: parovani se zavazkem - commit, challenge, reveal, challenged, revealed, claimed") {
    const Id16 pairing = filled<16>(0x5A);
    DeviceAddRequest request{"tomas@firma.cz", "MacBook", DeviceClass::Computer, filled<65>(0x04), filled<64>(0x11), std::nullopt};
    roundtripRequest(Request{1, request});   // verze 1: bez zavazku
    request.commit = filled<32>(0xC0);
    roundtripRequest(Request{2, request});
    roundtripRequest(Request{3, DeviceAddChallenge{pairing, filled<32>(0xA1)}});
    roundtripRequest(Request{4, DeviceAddReveal{pairing, filled<32>(0xB2)}});
    roundtripResult(MessageType::DeviceAddChallenge, EmptyResult{});
    roundtripResult(MessageType::DeviceAddReveal, EmptyResult{});

    DeviceAddPending pending;
    pending.pairing_id = pairing;
    pending.device_name = "MacBook";
    pending.signing_key = filled<65>(0x04);
    pending.key_agreement_key = filled<65>(0x04);
    pending.key_agreement_signature = filled<64>(0x22);
    pending.requested_at = 1700000000;
    pending.expires_at = 1700000300;
    pending.client_address = "203.0.113.7";
    roundtripNotification(pending);
    pending.commit = filled<32>(0xC0);
    roundtripNotification(pending);
    roundtripNotification(DeviceAddChallenged{pairing, filled<32>(0xA1)});
    roundtripNotification(DeviceAddRevealed{pairing, filled<32>(0xB2)});
    roundtripNotification(DeviceAddClaimed{pairing, filled<32>(0xDD)});

    // Zavazek jine delky nez 32 B = invalid.
    ap::codec::CborValue raw = ap::codec::CborValue::map();
    raw.set("type", ap::codec::CborValue::text("device_add_reveal"));
    raw.set("request_id", ap::codec::CborValue::unsignedInteger(5));
    raw.set("pairing_id", ap::codec::CborValue::bytes(pairing));
    raw.set("nonce_b", ap::codec::CborValue::bytes(std::vector<uint8_t>(31, 1)));
    CHECK(decodeRaw(raw) == DecodeFailure::Invalid);
    // Neznamy klic = invalid.
    raw.set("nonce_b", ap::codec::CborValue::bytes(filled<32>(1)));
    raw.set("nonce", ap::codec::CborValue::bytes(filled<32>(1)));
    CHECK(decodeRaw(raw) == DecodeFailure::Invalid);
    // Pozadavkove jmeno jako oznameni (bez request_id) = invalid.
    ap::codec::CborValue as_notification = ap::codec::CborValue::map();
    as_notification.set("type", ap::codec::CborValue::text("device_add_challenge"));
    as_notification.set("pairing_id", ap::codec::CborValue::bytes(pairing));
    as_notification.set("nonce_a", ap::codec::CborValue::bytes(filled<32>(1)));
    CHECK(decodeRaw(as_notification) == DecodeFailure::Invalid);
}

TEST_CASE("verze 2: push a offline schranka - tvary, meze a strankovani") {
    const DeviceId target = filled<32>(0x77);
    const std::vector<uint8_t> max_box(kMailboxBoxMaxBytes, 0x42);
    roundtripRequest(Request{1, PushRegister{PushPlatform::Fcm, "fcm-token:APA91b-xyz_123"}});
    roundtripRequest(Request{2, PushRegister{PushPlatform::Apns, std::string(64, 'a')}});
    roundtripRequest(Request{3, PushUnregister{}});
    roundtripRequest(Request{4, MailboxPut{target, {1, 2, 3}, 60}});
    roundtripRequest(Request{5, MailboxPut{target, max_box, kMailboxExpiresInMax}});
    roundtripRequest(Request{6, MailboxFetch{1}});
    roundtripRequest(Request{7, MailboxFetch{static_cast<uint32_t>(kMailboxFetchMaxItems)}});
    roundtripRequest(Request{8, MailboxAck{{filled<16>(1), filled<16>(2)}}});
    roundtripResult(MessageType::PushRegister, EmptyResult{});
    roundtripResult(MessageType::PushUnregister, EmptyResult{});
    roundtripResult(MessageType::MailboxAck, EmptyResult{});
    roundtripResult(MessageType::MailboxPut, MailboxPutResult{filled<16>(9), 1700000600});
    roundtripResult(MessageType::MailboxFetch, MailboxFetchResult{{}, false});
    roundtripResult(MessageType::MailboxFetch,
                    MailboxFetchResult{{MailboxItem{filled<16>(1), target, {9, 9}, 1700000000, 1700000600},
                                        MailboxItem{filled<16>(2), target, max_box, 1700000001, 1700000601}},
                                       true});
    roundtripNotification(MailboxAvailable{3});

    CHECK_FALSE(encodeRequest(Request{1, PushRegister{PushPlatform::Fcm, ""}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, PushRegister{PushPlatform::Fcm, "with space"}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, PushRegister{PushPlatform::Fcm, std::string(kPushTokenMaxBytes + 1, 'a')}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, MailboxPut{target, {}, 60}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, MailboxPut{target, std::vector<uint8_t>(kMailboxBoxMaxBytes + 1, 0), 60}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, MailboxPut{target, {1}, 0}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, MailboxPut{target, {1}, kMailboxExpiresInMax + 1}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, MailboxFetch{0}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, MailboxFetch{static_cast<uint32_t>(kMailboxFetchMaxItems + 1)}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, MailboxAck{}}).ok());
    CHECK_FALSE(encodeRequest(Request{1, MailboxAck{{filled<16>(1), filled<16>(1)}}}).ok());   // opakovane id
    CHECK_FALSE(encodeRequest(Request{1, MailboxAck{std::vector<MailboxItemId>(kMailboxAckMaxItems + 1, filled<16>(1))}}).ok());
    CHECK_FALSE(encodeNotification(MailboxAvailable{0}).ok());
    CHECK_FALSE(encodeNotification(MailboxAvailable{static_cast<uint32_t>(kMailboxMaxItemsPerDevice + 1)}).ok());
    // Dve plne polozky se do jedne zpravy nevejdou (relay strankuje, ControlServer orezava).
    CHECK_FALSE(encodeResult(1, MailboxFetchResult{{MailboxItem{filled<16>(1), target, max_box, 1, 2},
                                                    MailboxItem{filled<16>(2), target, max_box, 1, 2}},
                                                   true})
                     .ok());
    // Nove chyby jdou zakodovat i dekodovat.
    for (const ProtocolError code : {ProtocolError::MailboxFull, ProtocolError::GroupLimit, ProtocolError::GroupMemberLimit}) {
        const Result<std::vector<uint8_t>> encoded = encodeError(3, ErrorInfo{code, 0});
        REQUIRE(encoded.ok());
        const DecodedMessage decoded = decodeMessage(encoded.value());
        REQUIRE(decoded.failure == DecodeFailure::None);
        CHECK(decoded.response.error.code == code);
    }
}

TEST_CASE("ap_control messages v2: kazdy priklad verze 2 z messages.json se dekoduje a zakoduje zpet na stejne bajty") {
    const io::Json fixture = ap_test::loadFixture("messages.json");
    size_t checked = 0;
    for (const io::Json& example : fixture.at("version_2")) {
        const std::string name = example.at("name").get<std::string>();
        const std::string rule = example.at("rule").get<std::string>();
        CAPTURE(name);
        const std::vector<uint8_t> bytes = ap_test::hexBytes(example.at("cbor"));
        const DecodedMessage message = decodeMessage(bytes);
        REQUIRE(message.failure == DecodeFailure::None);
        Result<std::vector<uint8_t>> encoded = makeError(ErrorCode::Internal, "not encoded");
        switch (*message.kind) {
            case MessageKind::Request:
                encoded = encodeRequest(message.request);
                break;
            case MessageKind::Notification:
                encoded = encodeNotification(message.notification);
                break;
            case MessageKind::Response:
                if (message.response.is_error) {
                    encoded = encodeError(message.response.reply_to, message.response.error);
                } else {
                    const MessageType type = rule.find("mailbox_put_result") != std::string::npos ? MessageType::MailboxPut
                                                                                                   : MessageType::MailboxFetch;
                    const Result<ResultBody> result = decodeResult(type, message.response.result);
                    REQUIRE_MESSAGE(result.ok(), errorText(result.error()));
                    encoded = encodeResult(message.response.reply_to, result.value());
                }
                break;
        }
        REQUIRE_MESSAGE(encoded.ok(), errorText(encoded.error()));
        CHECK(ap_test::toHex(encoded.value()) == ap_test::toHex(bytes));
        ++checked;
    }
    CHECK(checked == 16);
}
