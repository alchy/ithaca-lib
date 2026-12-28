// @component ap_secure-tests
// @purpose   Test podpisu vazanych na ucet proti zlatym vektorum: dohodovy klic ap-ka/2 a podpis uctu pri pridani zarizeni (ap-add-account/1), formaty realm/user_id a oddeleni kontextu uzivatelskeho klice.
// @depends   ap_secure, crypto
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/p256.h>

#include <string>
#include <string_view>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::secure;
using ap_test::hexArray;
using ap_test::hexBytes;
using ap_test::toHex;

namespace {

constexpr std::string_view kRealm = "ap";
constexpr std::string_view kUserId = "u_0123456789abcdef0123456789abcdef";

AddAccountBinding bindingOf(const io::Json& fixture) {
    AddAccountBinding binding;
    binding.pairing_id = hexArray<16>(fixture.at("pairing_id"));
    binding.nonce_a = hexArray<32>(fixture.at("nonce_a"));
    binding.nonce_b = hexArray<32>(fixture.at("nonce_b"));
    binding.signing_key = hexArray<65>(fixture.at("signing_key"));
    binding.key_agreement_key = hexArray<65>(fixture.at("key_agreement_key"));
    return binding;
}

bool startsWith(const std::vector<uint8_t>& bytes, std::string_view prefix) {
    return bytes.size() >= prefix.size() && std::equal(prefix.begin(), prefix.end(), bytes.begin());
}

}  // namespace

TEST_CASE("zlate vektory key-agreement-signature-account.json: zprava ap-ka/2, podpis a overeni pro ucet") {
    const io::Json fixture = ap_test::loadFixture("key-agreement-signature-account.json");
    REQUIRE(fixture.at("signatures").size() == 2);
    for (const io::Json& item : fixture.at("signatures")) {
        const io::Json& device = item.at("device");
        CAPTURE(device.at("name").get<std::string>());
        auto keys = ap_test::deviceKeys(device);
        const std::string realm = item.at("realm").get<std::string>();
        const std::string user_id = item.at("user_id").get<std::string>();

        const Result<std::vector<uint8_t>> message = keyAgreementSignatureInputForAccount(
            hexArray<32>(device.at("device_id")), hexArray<65>(device.at("key_agreement_key")), realm, user_id);
        REQUIRE(message.ok());
        CHECK(message.value().size() == 7 + 32 + 65 + 2 + realm.size() + 2 + user_id.size());
        CHECK(toHex(message.value()) == item.at("message").get<std::string>());

        const Result<crypto::P256Signature> signature = signKeyAgreementKeyForAccount(*keys, realm, user_id);
        REQUIRE(signature.ok());
        CHECK(toHex(signature.value()) == item.at("key_agreement_signature").get<std::string>());
        CHECK(verifyKeyAgreementSignatureForAccount(keys->signingPublicKey(), keys->keyAgreementPublicKey(), realm, user_id,
                                                    signature.value())
                  .ok());
    }
    REQUIRE(fixture.at("negative").size() == 4);
    for (const io::Json& item : fixture.at("negative")) {
        CAPTURE(item.at("description").get<std::string>());
        const Status status = verifyKeyAgreementSignatureForAccount(
            hexArray<65>(item.at("signing_key")), hexArray<65>(item.at("key_agreement_key")),
            item.at("realm").get<std::string>(), item.at("user_id").get<std::string>(),
            hexArray<64>(item.at("key_agreement_signature")));
        CHECK_FALSE(status.ok());
        CHECK(status.code == ErrorCode::VerificationFailed);
    }
}

TEST_CASE("zlate vektory add-account-signature.json: zprava ap-add-account/1, podpis uzivatelskym klicem a overeni") {
    const io::Json fixture = ap_test::loadFixture("add-account-signature.json");
    const AddAccountBinding binding = bindingOf(fixture);
    const std::string realm = fixture.at("realm").get<std::string>();
    const std::string user_id = fixture.at("user_id").get<std::string>();
    const crypto::P256PublicKey user_public_key = hexArray<65>(fixture.at("user_public_key"));

    const Result<std::vector<uint8_t>> message = addAccountSignatureInput(binding, realm, user_id);
    REQUIRE(message.ok());
    CHECK(message.value().size() == 16 + 16 + 32 + 32 + 65 + 65 + 2 + realm.size() + 2 + user_id.size());
    CHECK(toHex(message.value()) == fixture.at("message").get<std::string>());

    const std::vector<uint8_t> user_private = hexBytes(fixture.at("user_private_scalar"));
    const Result<crypto::P256Signature> signature = signAddAccount(user_private, binding, realm, user_id);
    REQUIRE(signature.ok());
    CHECK(toHex(signature.value()) == fixture.at("signature").get<std::string>());
    CHECK(verifyAddAccount(user_public_key, binding, realm, user_id, signature.value()).ok());

    REQUIRE(fixture.at("negative").size() == 3);
    for (const io::Json& item : fixture.at("negative")) {
        CAPTURE(item.at("description").get<std::string>());
        const Status status = verifyAddAccount(user_public_key, binding, item.at("realm").get<std::string>(),
                                               item.at("user_id").get<std::string>(), hexArray<64>(item.at("signature")));
        CHECK_FALSE(status.ok());
        CHECK(status.code == ErrorCode::VerificationFailed);
    }
}

TEST_CASE("ap-add-account/1: kazda zmena udaju parovani podpis zneplatni") {
    const io::Json fixture = ap_test::loadFixture("add-account-signature.json");
    const AddAccountBinding binding = bindingOf(fixture);
    const crypto::P256PublicKey user_public_key = hexArray<65>(fixture.at("user_public_key"));
    const crypto::P256Signature signature = hexArray<64>(fixture.at("signature"));
    const std::string realm = fixture.at("realm").get<std::string>();
    const std::string user_id = fixture.at("user_id").get<std::string>();

    auto changed = [&](auto mutate) {
        AddAccountBinding other = binding;
        mutate(other);
        const Status status = verifyAddAccount(user_public_key, other, realm, user_id, signature);
        return !status.ok() && status.code == ErrorCode::VerificationFailed;
    };
    CHECK(changed([](AddAccountBinding& b) { b.pairing_id[0] ^= 1; }));
    CHECK(changed([](AddAccountBinding& b) { b.nonce_a[31] ^= 1; }));
    CHECK(changed([](AddAccountBinding& b) { b.nonce_b[0] ^= 1; }));
    CHECK(changed([](AddAccountBinding& b) { std::swap(b.signing_key, b.key_agreement_key); }));

    // Klic uzivatele mimo krivku = InvalidArgument (ne VerificationFailed).
    crypto::P256PublicKey off_curve = user_public_key;
    off_curve[64] ^= 0x01;
    const Status invalid_key = verifyAddAccount(off_curve, binding, realm, user_id, signature);
    CHECK_FALSE(invalid_key.ok());
    CHECK(invalid_key.code == ErrorCode::InvalidArgument);
}

TEST_CASE("realm a user_id mimo format = InvalidArgument pred podpisem i overenim") {
    const DeviceId device_id{};
    const crypto::P256PublicKey key{};
    for (const std::string_view realm : {"", "Ap", "1ap", "a_b", "abcdefghijklmnopqrstuvwxyz0123456"}) {
        CAPTURE(realm);
        CHECK(keyAgreementSignatureInputForAccount(device_id, key, realm, kUserId).error().code == ErrorCode::InvalidArgument);
        CHECK(addAccountSignatureInput({}, realm, kUserId).error().code == ErrorCode::InvalidArgument);
    }
    for (const std::string_view user_id :
         {"", "u_0123", "x_0123456789abcdef0123456789abcdef", "u_0123456789ABCDEF0123456789abcdef",
          "u_0123456789abcdef0123456789abcdef0"}) {
        CAPTURE(user_id);
        CHECK(keyAgreementSignatureInputForAccount(device_id, key, kRealm, user_id).error().code == ErrorCode::InvalidArgument);
        CHECK(addAccountSignatureInput({}, kRealm, user_id).error().code == ErrorCode::InvalidArgument);
    }
    CHECK(keyAgreementSignatureInputForAccount(device_id, key, "a", kUserId).ok());
    CHECK(keyAgreementSignatureInputForAccount(device_id, key, "abcdefghijklmnopqrstuvwxyz012345", kUserId).ok());
}

TEST_CASE("kontexty podpisu: ap-ka/2 neni ap-ka/1 a uzivatelsky klic podepisuje jen ap-list/1 a ap-add-account/1") {
    const DeviceId device_id{};
    const crypto::P256PublicKey key{};
    const Result<std::vector<uint8_t>> account = keyAgreementSignatureInputForAccount(device_id, key, kRealm, kUserId);
    REQUIRE(account.ok());
    CHECK(startsWith(account.value(), "ap-ka/2"));
    CHECK_FALSE(startsWith(account.value(), "ap-ka/1"));
    CHECK(account.value() != keyAgreementSignatureInput(device_id, key));

    // Kontexty uzivatelskeho klice nesmi byt jeden predponou druheho (jinak by sel podpis jednoho
    // ucelu vydavat za druhy). "ap-list/1" je kontext seznamu zarizeni (identity/device_list.h).
    const Result<std::vector<uint8_t>> add = addAccountSignatureInput({}, kRealm, kUserId);
    REQUIRE(add.ok());
    constexpr std::string_view kList = "ap-list/1";
    constexpr std::string_view kAdd = "ap-add-account/1";
    CHECK(startsWith(add.value(), kAdd));
    CHECK_FALSE(startsWith(add.value(), kList));
    CHECK(kList.substr(0, std::min(kList.size(), kAdd.size())) != kAdd.substr(0, std::min(kList.size(), kAdd.size())));
}
