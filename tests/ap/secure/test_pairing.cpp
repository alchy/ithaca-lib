// @component ap_secure-tests
// @purpose   Test parovaciho kodu se zavazkem: zavazek, SAS (6 cislic), text QR a jeho overeni proti zlatemu vektoru pairing-sas.json.
// @depends   ap_secure
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/secure/pairing.h>

#include <string>

using namespace ithaca;
using namespace ithaca::ap::secure;
using ap_test::hexArray;
using ap_test::toHex;

namespace {

struct Vector {
    PairingId             pairing_id{};
    crypto::P256PublicKey signing_key{};
    crypto::P256PublicKey key_agreement_key{};
    crypto::P256PublicKey user_public_key{};
    PairingNonce          nonce_a{};
    PairingNonce          nonce_b{};
    io::Json              json;
};

Vector loadVector() {
    Vector v;
    v.json = ap_test::loadFixture("pairing-sas.json");
    v.pairing_id = hexArray<16>(v.json.at("pairing_id"));
    v.signing_key = hexArray<65>(v.json.at("signing_key"));
    v.key_agreement_key = hexArray<65>(v.json.at("key_agreement_key"));
    v.user_public_key = hexArray<65>(v.json.at("user_public_key"));
    v.nonce_a = hexArray<32>(v.json.at("nonce_a"));
    v.nonce_b = hexArray<32>(v.json.at("nonce_b"));
    return v;
}

}  // namespace

TEST_CASE("zlaty vektor pairing-sas.json: zavazek, SAS digest, 6 cislic, znacka a text QR") {
    const Vector v = loadVector();
    const Result<PairingCommit> commit = pairingCommit(v.signing_key, v.key_agreement_key, v.nonce_b);
    REQUIRE(commit.ok());
    CHECK(toHex(commit.value()) == v.json.at("commit").get<std::string>());
    CHECK(verifyPairingCommit(commit.value(), v.signing_key, v.key_agreement_key, v.nonce_b).ok());

    const Result<crypto::Sha256Digest> digest =
        pairingSasDigest(v.pairing_id, v.signing_key, v.key_agreement_key, v.user_public_key, v.nonce_a, v.nonce_b);
    REQUIRE(digest.ok());
    CHECK(toHex(digest.value()) == v.json.at("sas_digest").get<std::string>());
    const Result<std::string> sas = pairingSas(v.pairing_id, v.signing_key, v.key_agreement_key, v.user_public_key, v.nonce_a, v.nonce_b);
    REQUIRE(sas.ok());
    CHECK(sas.value() == v.json.at("pairing_sas").get<std::string>());
    CHECK(validPairingSas(sas.value()));
    CHECK(pairingSasDisplay(sas.value()) == sas.value().substr(0, 3) + " " + sas.value().substr(3));

    const Result<crypto::Sha256Digest> tag =
        pairingQrTag(v.pairing_id, v.signing_key, v.key_agreement_key, v.user_public_key, commit.value());
    REQUIRE(tag.ok());
    CHECK(toHex(tag.value()) == v.json.at("qr_tag").get<std::string>());
    const Result<std::string> text = pairingQrText(v.pairing_id, v.signing_key, v.key_agreement_key, v.user_public_key, commit.value());
    REQUIRE(text.ok());
    CHECK(text.value() == v.json.at("qr_text").get<std::string>());
    CHECK(text.value().size() == kPairingQrTextSize);
    // Jen znaky alfanumerickeho rezimu QR (0-9, A-Z, ':' a '-').
    for (const char c : text.value()) {
        CHECK(((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || c == ':' || c == '-'));
    }
}

TEST_CASE("SAS: vedouci nuly a mod 1 000 000") {
    crypto::Sha256Digest digest{};
    CHECK(pairingSasFromDigest(digest) == "000000");
    digest[7] = 42;   // u64 = 42
    CHECK(pairingSasFromDigest(digest) == "000042");
    digest.fill(0xFF);   // 2^64 - 1 mod 10^6 = 551615
    CHECK(pairingSasFromDigest(digest) == "551615");
    CHECK_FALSE(validPairingSas("12345"));
    CHECK_FALSE(validPairingSas("12345a"));
    CHECK(pairingSasDisplay("abc") == "abc");
}

TEST_CASE("zavazek: jiny nonce nebo jiny klic = VerificationFailed") {
    const Vector v = loadVector();
    const PairingCommit commit = pairingCommit(v.signing_key, v.key_agreement_key, v.nonce_b).value();
    PairingNonce other_nonce = v.nonce_b;
    other_nonce[0] ^= 1;
    CHECK(verifyPairingCommit(commit, v.signing_key, v.key_agreement_key, other_nonce).code == ErrorCode::VerificationFailed);
    CHECK(verifyPairingCommit(commit, v.user_public_key, v.key_agreement_key, v.nonce_b).code == ErrorCode::VerificationFailed);
}

TEST_CASE("QR: prisne cteni a overeni proti zadosti") {
    const Vector v = loadVector();
    const PairingCommit commit = pairingCommit(v.signing_key, v.key_agreement_key, v.nonce_b).value();
    const std::string text = v.json.at("qr_text").get<std::string>();

    const Result<PairingQr> parsed = parsePairingQr(text);
    REQUIRE(parsed.ok());
    CHECK(parsed.value().version == 1);
    CHECK(parsed.value().pairing_id == v.pairing_id);
    CHECK(verifyPairingQr(text, v.pairing_id, v.signing_key, v.key_agreement_key, v.user_public_key, commit).ok());

    // Relay podstrcil jiny uzivatelsky klic (B ho videl jinak nez A): neshoda.
    CHECK(verifyPairingQr(text, v.pairing_id, v.signing_key, v.key_agreement_key, v.signing_key, commit).code ==
          ErrorCode::VerificationFailed);
    // Jiny dohodovy klic nebo jiny zavazek: neshoda.
    CHECK(verifyPairingQr(text, v.pairing_id, v.signing_key, v.user_public_key, v.user_public_key, commit).code ==
          ErrorCode::VerificationFailed);
    PairingCommit other_commit = commit;
    other_commit[31] ^= 0x80;
    CHECK(verifyPairingQr(text, v.pairing_id, v.signing_key, v.key_agreement_key, v.user_public_key, other_commit).code ==
          ErrorCode::VerificationFailed);
    // Jina zadost.
    PairingId other_id = v.pairing_id;
    other_id[0] ^= 1;
    CHECK(verifyPairingQr(text, other_id, v.signing_key, v.key_agreement_key, v.user_public_key, commit).code ==
          ErrorCode::InvalidArgument);

    // Kanonicky tvar: mala pismena, mezery, delka, jina verze, cizi text.
    std::string lower = text;
    lower[20] = static_cast<char>(lower[20] >= 'A' && lower[20] <= 'F' ? lower[20] + 32 : lower[20]);
    if (lower != text) CHECK(parsePairingQr(lower).error().code == ErrorCode::Format);
    CHECK(parsePairingQr(text + " ").error().code == ErrorCode::Format);
    CHECK(parsePairingQr(text.substr(0, text.size() - 1)).error().code == ErrorCode::Format);
    std::string v2 = text;
    v2[8] = '2';
    CHECK(parsePairingQr(v2).error().code == ErrorCode::Unsupported);
    std::string v01 = text;
    v01.replace(8, 1, "01");
    CHECK(parsePairingQr(v01).error().code == ErrorCode::Format);
    CHECK(parsePairingQr("otpauth://totp/x").error().code == ErrorCode::Format);
    CHECK(parsePairingQr("").error().code == ErrorCode::Format);
    std::string bad_separator = text;
    bad_separator[42] = '-';
    CHECK(parsePairingQr(bad_separator).error().code == ErrorCode::Format);

    // pairingQrTextFromTag dava stejny text jako pairingQrText.
    CHECK(pairingQrTextFromTag(parsed.value().pairing_id, parsed.value().tag) == text);
}
