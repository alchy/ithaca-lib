// @component ap_control-tests
// @purpose   Test kodeku zprav verze 3: box vysledku pozvanky (invite_done, invite_result, vysledek invite_status) a oznameni contact_account_reset; puvodni typy si drzi jmena i hodnoty a zprava bez boxu se koduje stejne jako ve verzi 2.
// @depends   ap_control
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/control/messages.h>

#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::control;
using ithaca::ap::codec::CborValue;

namespace {

InviteHandle handleOf(uint8_t value) {
    InviteHandle handle{};
    handle.fill(value);
    return handle;
}

DecodeFailure decodeRaw(const CborValue& value) { return decodeMessage(ap::codec::encodeCbor(value)).failure; }

CborValue bytesValue(size_t size) { return CborValue::bytes(std::vector<uint8_t>(size, 0x42)); }

// Vysledek invite_status v obalu odpovedi (dekodovani tela az pres decodeResult).
Result<ResultBody> statusResult(const CborValue& body) {
    CborValue map = CborValue::map();
    map.set("reply_to", CborValue::unsignedInteger(3));
    map.set("result", body);
    const DecodedMessage decoded = decodeMessage(ap::codec::encodeCbor(map));
    if (decoded.failure != DecodeFailure::None) return makeError(ErrorCode::Format, "envelope");
    return decodeResult(MessageType::InviteStatus, decoded.response.result);
}

}  // namespace

TEST_CASE("verze 3: novy typ je na konci a puvodni hodnoty se nemeni") {
    CHECK(static_cast<int>(MessageType::MailboxAvailable) == 42);
    CHECK(static_cast<int>(MessageType::ContactAccountReset) == 43);
    CHECK(std::string(messageTypeName(MessageType::ContactAccountReset)) == "contact_account_reset");
    CHECK(messageTypeFromName("contact_account_reset") == MessageType::ContactAccountReset);
    CHECK(isVersion2Type(MessageType::ContactAccountReset));
    CHECK(isVersion3Type(MessageType::ContactAccountReset));
    CHECK_FALSE(isRequestType(MessageType::ContactAccountReset));
    for (int index = 0; index <= static_cast<int>(MessageType::MailboxAvailable); ++index) {
        CHECK_FALSE(isVersion3Type(static_cast<MessageType>(index)));
    }
    CHECK(notificationType(Notification{ContactAccountReset{}}) == MessageType::ContactAccountReset);
    CHECK(kControlProtocolVersionInviteNotices == 3);
    CHECK(kInviteResultBoxMaxBytes == 256);
}

TEST_CASE("verze 3: invite_done bez boxu ma stejne bajty jako ve verzi 2, s boxem se vrati beze zmeny") {
    Request plain{7, InviteDone{handleOf(0x11)}};
    const Result<std::vector<uint8_t>> encoded = encodeRequest(plain);
    REQUIRE(encoded.ok());
    CborValue expected = CborValue::map();
    expected.set("type", CborValue::text("invite_done"));
    expected.set("request_id", CborValue::unsignedInteger(7));
    expected.set("handle", CborValue::bytes(std::vector<uint8_t>(8, 0x11)));
    CHECK(encoded.value() == ap::codec::encodeCbor(expected));

    for (const size_t size : {size_t{1}, size_t{100}, kInviteResultBoxMaxBytes}) {
        InviteDone done{handleOf(0x22), std::vector<uint8_t>(size, 0x33)};
        const Result<std::vector<uint8_t>> with_box = encodeRequest(Request{8, done});
        REQUIRE(with_box.ok());
        const DecodedMessage decoded = decodeMessage(with_box.value());
        REQUIRE(decoded.failure == DecodeFailure::None);
        CHECK(decoded.request == Request{8, done});
    }
}

TEST_CASE("verze 3: box vysledku mimo 1..256 B nejde zakodovat ani dekodovat") {
    for (const size_t size : {size_t{0}, kInviteResultBoxMaxBytes + 1}) {
        CHECK_FALSE(encodeRequest(Request{1, InviteDone{handleOf(1), std::vector<uint8_t>(size, 1)}}).ok());
        CHECK_FALSE(encodeNotification(InviteResult{handleOf(1), InviteOutcome::Done, std::vector<uint8_t>(size, 1)}).ok());
        CHECK_FALSE(encodeResult(1, InviteStatusResult{InviteOutcome::Done, 0, std::vector<uint8_t>(size, 1)}).ok());

        CborValue request = CborValue::map();
        request.set("type", CborValue::text("invite_done"));
        request.set("request_id", CborValue::unsignedInteger(1));
        request.set("handle", bytesValue(8));
        request.set("box", bytesValue(size));
        CHECK(decodeRaw(request) == DecodeFailure::Invalid);
    }
    CborValue text_box = CborValue::map();
    text_box.set("type", CborValue::text("invite_result"));
    text_box.set("handle", bytesValue(8));
    text_box.set("outcome", CborValue::text("done"));
    text_box.set("box", CborValue::text("box"));
    CHECK(decodeRaw(text_box) == DecodeFailure::Invalid);
}

TEST_CASE("verze 3: box vysledku patri jen k vysledku done") {
    const std::vector<uint8_t> box(16, 0x5C);
    const InviteResult done{handleOf(2), InviteOutcome::Done, box};
    const Result<std::vector<uint8_t>> encoded = encodeNotification(done);
    REQUIRE(encoded.ok());
    const DecodedMessage decoded = decodeMessage(encoded.value());
    REQUIRE(decoded.failure == DecodeFailure::None);
    CHECK(decoded.notification == Notification{done});

    for (const InviteOutcome outcome : {InviteOutcome::Rejected, InviteOutcome::Expired}) {
        CHECK_FALSE(encodeNotification(InviteResult{handleOf(2), outcome, box}).ok());
        CHECK_FALSE(encodeResult(1, InviteStatusResult{outcome, 0, box}).ok());
    }
    CHECK_FALSE(encodeResult(1, InviteStatusResult{InviteOutcome::Pending, 60, box}).ok());

    const InviteStatusResult status{InviteOutcome::Done, 0, box};
    const Result<std::vector<uint8_t>> status_bytes = encodeResult(3, status);
    REQUIRE(status_bytes.ok());
    CborValue body = CborValue::map();
    body.set("outcome", CborValue::text("done"));
    body.set("box", CborValue::bytes(box));
    const Result<ResultBody> parsed = statusResult(body);
    REQUIRE(parsed.ok());
    CHECK(parsed.value() == ResultBody{status});

    CborValue rejected = CborValue::map();
    rejected.set("outcome", CborValue::text("rejected"));
    rejected.set("box", CborValue::bytes(box));
    CHECK_FALSE(statusResult(rejected).ok());

    // Bez boxu zustava vysledek i oznameni ve tvaru verze 2.
    const Result<std::vector<uint8_t>> plain = encodeNotification(InviteResult{handleOf(2), InviteOutcome::Done});
    REQUIRE(plain.ok());
    CborValue expected = CborValue::map();
    expected.set("type", CborValue::text("invite_result"));
    expected.set("handle", CborValue::bytes(std::vector<uint8_t>(8, 2)));
    expected.set("outcome", CborValue::text("done"));
    CHECK(plain.value() == ap::codec::encodeCbor(expected));
}

TEST_CASE("verze 3: contact_account_reset nese jen platne user_id") {
    const ContactAccountReset reset{"u_" + std::string(32, 'a')};
    const Result<std::vector<uint8_t>> encoded = encodeNotification(reset);
    REQUIRE(encoded.ok());
    const DecodedMessage decoded = decodeMessage(encoded.value());
    REQUIRE(decoded.failure == DecodeFailure::None);
    REQUIRE(decoded.kind == MessageKind::Notification);
    CHECK(decoded.notification == Notification{reset});

    for (const std::string& bad : {std::string(), std::string("u_ABC"), "x_" + std::string(32, 'a')}) {
        CHECK_FALSE(encodeNotification(ContactAccountReset{bad}).ok());
    }
    CborValue extra = CborValue::map();
    extra.set("type", CborValue::text("contact_account_reset"));
    extra.set("user_id", CborValue::text("u_" + std::string(32, 'b')));
    extra.set("user_fp", bytesValue(32));   // novy klic relay nikdy nenese
    CHECK(decodeRaw(extra) == DecodeFailure::Invalid);
}
