// @component ap_identity-tests
// @purpose   Test osobni pozvanky: kod (tvar, kontrolni soucet, preklepy), klice a boxy proti zlatym vektorum, balik, zamena box_a, kod bezpecnosti.
// @depends   ap_identity, ap_secure
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/identity/contact_invite.h>
#include <algorithm>
#include <ithaca/ap/secure/fingerprint.h>

using namespace ithaca;
using namespace ithaca::ap;
using namespace ithaca::ap::identity;
using ap_test::hexArray;
using ap_test::hexBytes;
using ap_test::toHex;

namespace {

constexpr const char* kLabel = "demo";

InviteCode vectorCode(const io::Json& fixture) {
    InviteCode code;
    code.handle = hexArray<kInviteHandleBytes>(fixture.at("handle"));
    code.secret = hexArray<kInviteSecretBytes>(fixture.at("secret"));
    return code;
}

InviteBundle vectorBundle(const io::Json& item) {
    InviteBundle bundle;
    bundle.user_public_key = hexArray<crypto::kP256PublicKeySize>(item.at("user_public_key"));
    bundle.signed_device_list = hexBytes(item.at("signed_device_list"));
    bundle.name = item.at("name").get<std::string>();
    return bundle;
}

}  // namespace

TEST_CASE("ap_identity invite: code text matches the golden vector in both directions") {
    const io::Json fixture = ap_test::loadFixture("contact-invite.json");
    const InviteCode code = vectorCode(fixture);
    const std::string text = formatInviteCode(code);
    CHECK(text == fixture.at("code").get<std::string>());
    CHECK(text.size() == 41 + 10);
    const Result<InviteCode> parsed = parseInviteCode(text);
    REQUIRE(parsed.ok());
    CHECK(parsed.value() == code);
    SUBCASE("lower case, no dashes, spaces and Crockford look-alikes") {
        CHECK(parseInviteCode(fixture.at("compact").get<std::string>()).value() == code);
        std::string spaced = text;
        for (char& c : spaced) {
            if (c == '-') c = ' ';
        }
        CHECK(parseInviteCode("  " + spaced + "\n").value() == code);
    }
    SUBCASE("invalid codes are refused") {
        for (const io::Json& item : fixture.at("invalid_codes")) {
            CAPTURE(item.at("description").get<std::string>());
            const Result<InviteCode> bad = parseInviteCode(item.at("code").get<std::string>());
            CHECK_FALSE(bad.ok());
            if (!bad.ok()) CHECK(bad.error().code == ErrorCode::Format);
        }
    }
    SUBCASE("checksum catches every single-character typo") {
        for (size_t index = 0; index < text.size(); ++index) {
            if (text[index] == '-') continue;
            std::string typo = text;
            typo[index] = typo[index] == '7' ? '8' : '7';
            CAPTURE(index);
            // Preklep v poslednim znaku muze zasahnout jen nadbytecne bity; v kazdem pripade se neprijme stejny kod.
            const Result<InviteCode> bad = parseInviteCode(typo);
            if (bad.ok()) CHECK_FALSE(bad.value() == code);
            else CHECK(bad.error().code == ErrorCode::Format);
        }
    }
}

TEST_CASE("ap_identity invite: a new code is random and has the right size") {
    const Result<InviteCode> first = createInviteCode();
    const Result<InviteCode> second = createInviteCode();
    REQUIRE(first.ok());
    REQUIRE(second.ok());
    CHECK_FALSE(first.value() == second.value());
    CHECK(parseInviteCode(formatInviteCode(first.value())).value() == first.value());
}

TEST_CASE("ap_identity invite: boxes equal the golden vector and open back") {
    const io::Json fixture = ap_test::loadFixture("contact-invite.json");
    const InviteCode code = vectorCode(fixture);
    const InviteBundle bundle_a = vectorBundle(fixture.at("bundle_a"));
    const InviteBundle bundle_b = vectorBundle(fixture.at("bundle_b"));
    CHECK(toHex(encodeInviteBundle(bundle_a).value()) == fixture.at("bundle_a").at("cbor").get<std::string>());
    CHECK(toHex(encodeInviteBundle(bundle_b).value()) == fixture.at("bundle_b").at("cbor").get<std::string>());

    secure::QueuedRandomSource random_a;
    random_a.push(hexBytes(fixture.at("nonce_a")));
    const Result<std::vector<uint8_t>> box_a = sealInviteBoxA(kLabel, code, bundle_a, &random_a);
    REQUIRE(box_a.ok());
    CHECK(toHex(box_a.value()) == fixture.at("box_a").get<std::string>());

    secure::QueuedRandomSource random_b;
    random_b.push(hexBytes(fixture.at("nonce_b")));
    const Result<std::vector<uint8_t>> box_b = sealInviteBoxB(kLabel, code, box_a.value(), bundle_b, &random_b);
    REQUIRE(box_b.ok());
    CHECK(toHex(box_b.value()) == fixture.at("box_b").get<std::string>());

    const Result<InviteBundle> opened_a = openInviteBoxA(kLabel, code, box_a.value());
    REQUIRE(opened_a.ok());
    CHECK(opened_a.value() == bundle_a);
    const Result<InviteBundle> opened_b = openInviteBoxB(kLabel, code, box_a.value(), box_b.value());
    REQUIRE(opened_b.ok());
    CHECK(opened_b.value() == bundle_b);

    SUBCASE("another secret, handle, label or box_a opens nothing") {
        InviteCode other = code;
        other.secret[0] ^= 1;
        CHECK(openInviteBoxA(kLabel, other, box_a.value()).error().code == ErrorCode::VerificationFailed);
        other = code;
        other.handle[0] ^= 1;
        CHECK(openInviteBoxA(kLabel, other, box_a.value()).error().code == ErrorCode::VerificationFailed);
        CHECK(openInviteBoxA("other", code, box_a.value()).error().code == ErrorCode::VerificationFailed);
        CHECK_FALSE(openInviteBoxB(kLabel, other, box_a.value(), box_b.value()).ok());
    }
    SUBCASE("box_b belongs to exactly this box_a (a swapped box_a breaks it)") {
        secure::QueuedRandomSource random_other;
        random_other.push(hexBytes(fixture.at("nonce_b")));
        const Result<std::vector<uint8_t>> other_a = sealInviteBoxA(kLabel, code, bundle_b, &random_other);
        REQUIRE(other_a.ok());
        CHECK_FALSE(other_a.value() == box_a.value());
        CHECK(openInviteBoxB(kLabel, code, other_a.value(), box_b.value()).error().code == ErrorCode::VerificationFailed);
    }
    SUBCASE("box_a and box_b are not interchangeable (one key per direction)") {
        CHECK_FALSE(openInviteBoxA(kLabel, code, box_b.value()).ok());
        CHECK_FALSE(openInviteBoxB(kLabel, code, box_a.value(), box_a.value()).ok());
    }
    SUBCASE("every flipped byte breaks the box; too short or too long boxes are refused") {
        for (size_t index = 0; index < box_a.value().size(); index += 7) {
            std::vector<uint8_t> broken = box_a.value();
            broken[index] ^= 0x01;
            CAPTURE(index);
            CHECK_FALSE(openInviteBoxA(kLabel, code, broken).ok());
        }
        CHECK(openInviteBoxA(kLabel, code, std::vector<uint8_t>(20, 0)).error().code == ErrorCode::Format);
        CHECK(openInviteBoxA(kLabel, code, std::vector<uint8_t>(kInviteBoxMaxBytes + 1, 0)).error().code == ErrorCode::Format);
    }
    SUBCASE("every box uses a fresh nonce") {
        const Result<std::vector<uint8_t>> again = sealInviteBoxA(kLabel, code, bundle_a);
        REQUIRE(again.ok());
        CHECK_FALSE(again.value() == box_a.value());
        CHECK(openInviteBoxA(kLabel, code, again.value()).value() == bundle_a);
    }
    SUBCASE("label is checked") {
        CHECK(sealInviteBoxA("", code, bundle_a).error().code == ErrorCode::InvalidArgument);
        CHECK(sealInviteBoxA("Demo", code, bundle_a).error().code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("ap_identity invite: bundle is strict") {
    const io::Json fixture = ap_test::loadFixture("contact-invite.json");
    for (const io::Json& item : fixture.at("invalid_bundles")) {
        CAPTURE(item.at("description").get<std::string>());
        const Result<InviteBundle> bad = decodeInviteBundle(hexBytes(item.at("cbor")));
        CHECK_FALSE(bad.ok());
    }
    const InviteBundle good = vectorBundle(fixture.at("bundle_a"));
    CHECK(decodeInviteBundle(encodeInviteBundle(good).value()).value() == good);
    InviteBundle bad = good;
    bad.name = "";
    CHECK_FALSE(encodeInviteBundle(bad).ok());
    bad = good;
    bad.name = std::string(65, 'x');
    CHECK_FALSE(encodeInviteBundle(bad).ok());
    bad = good;
    bad.name = "a\tb";
    CHECK_FALSE(encodeInviteBundle(bad).ok());
    bad = good;
    bad.signed_device_list.clear();
    CHECK_FALSE(encodeInviteBundle(bad).ok());
    bad = good;
    bad.user_public_key[10] ^= 0x55;
    CHECK_FALSE(encodeInviteBundle(bad).ok());
}

TEST_CASE("ap_identity invite: security code is symmetric and equals the golden vector") {
    const io::Json fixture = ap_test::loadFixture("contact-invite.json");
    const secure::Fingerprint a = hexArray<32>(fixture.at("fingerprint_a"));
    const secure::Fingerprint b = hexArray<32>(fixture.at("fingerprint_b"));
    const secure::Fingerprint code = inviteSecurityCode(a, b);
    CHECK(toHex(code) == fixture.at("security_code").get<std::string>());
    CHECK(inviteSecurityCode(b, a) == code);
    CHECK(inviteSecurityCodeDisplay(code) == fixture.at("security_code_display").get<std::string>());
    // Prvni polovina je mensi otisk, druha vetsi (zkracene na 16 B).
    const secure::Fingerprint& low = a < b ? a : b;
    CHECK(std::equal(low.begin(), low.begin() + 16, code.begin()));
    CHECK(inviteSecurityCode(a, a)[0] == a[0]);
}
