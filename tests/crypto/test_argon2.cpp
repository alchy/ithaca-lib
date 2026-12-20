// @component crypto-tests
// @purpose   Test Argon2id: oficialni vektor RFC 9106, kap. 5.3 (tajemstvi, pridruzena data, 4 drahy), shoda argon2id a argon2idWithSecret, meze parametru.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/argon2.h>

#include "crypto_test_util.h"

#include <vector>

using namespace ithaca;
using crypto_test::toHex;

namespace {

crypto::SecretBytes filled(size_t size, uint8_t value) {
    return crypto::SecretBytes(std::vector<uint8_t>(size, value));
}

}  // namespace

TEST_CASE("argon2id: RFC 9106 kap. 5.3") {
    // Password[32] = 01.., Salt[16] = 02.., Secret[8] = 03.., Associated data[12] = 04..;
    // 32 KiB, 3 pruchody, 4 drahy, tag 32 B.
    const crypto::SecretBytes password = filled(32, 0x01);
    const std::vector<uint8_t> salt(16, 0x02);
    const crypto::SecretBytes secret = filled(8, 0x03);
    const std::vector<uint8_t> associated_data(12, 0x04);
    const auto tag = crypto::argon2idWithSecret(password, salt, secret, associated_data, {32, 3, 4}, 32);
    REQUIRE(tag.ok());
    CHECK(toHex(tag.value().view()) == "0d640df58d78766c08c037a34a8b53c9d01ef0452d75b65eb52520e96b01e659");
}

TEST_CASE("argon2id: prazdne tajemstvi a data = argon2id bez nich; vstupy meni vysledek") {
    const crypto::SecretBytes password = filled(10, 0x41);
    const std::vector<uint8_t> salt(16, 0x07);
    const auto plain = crypto::argon2id(password, salt, {64, 1, 2}, 32);
    const auto with_empty = crypto::argon2idWithSecret(password, salt, crypto::SecretBytes(), {}, {64, 1, 2}, 32);
    REQUIRE(plain.ok());
    REQUIRE(with_empty.ok());
    CHECK(toHex(plain.value().view()) == toHex(with_empty.value().view()));

    const auto other_salt = crypto::argon2id(password, std::vector<uint8_t>(16, 0x08), {64, 1, 2}, 32);
    const auto other_lanes = crypto::argon2id(password, salt, {64, 1, 1}, 32);
    REQUIRE(other_salt.ok());
    REQUIRE(other_lanes.ok());
    CHECK(toHex(other_salt.value().view()) != toHex(plain.value().view()));
    CHECK(toHex(other_lanes.value().view()) != toHex(plain.value().view()));
    CHECK(crypto::argon2id(crypto::SecretBytes(), salt, {64, 1, 1}, 16).ok());   // prazdne heslo smi byt
}

TEST_CASE("argon2id: meze parametru (InvalidArgument pred alokaci)") {
    const crypto::SecretBytes password = filled(8, 0x01);
    const std::vector<uint8_t> salt(16, 0x02);
    CHECK(crypto::argon2id(password, std::vector<uint8_t>(7, 0x02), {64, 1, 1}, 32).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::argon2id(password, salt, {64, 0, 1}, 32).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::argon2id(password, salt, {64, 1, 0}, 32).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::argon2id(password, salt, {31, 1, 4}, 32).error().code == ErrorCode::InvalidArgument);   // < 8 * p
    CHECK(crypto::argon2id(password, salt, {crypto::kArgon2MaxMemoryKib + 1, 1, 1}, 32).error().code ==
          ErrorCode::InvalidArgument);
    CHECK(crypto::argon2id(password, salt, {64, crypto::kArgon2MaxIterations + 1, 1}, 32).error().code ==
          ErrorCode::InvalidArgument);
    CHECK(crypto::argon2id(password, salt, {64 * 256, 1, 256}, 32).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::argon2id(password, salt, {64, 1, 1}, 3).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::argon2id(password, salt, {64, 1, 1}, 1025).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::argon2id(password, salt, {64, 1, 1}, 4).ok());
}

TEST_CASE("argon2id GD1-7: parametry z ulozeneho zaznamu se overi proti mezim aplikace") {
    const crypto::Argon2Params minimum{19456, 2, 1};
    const crypto::Argon2Params maximum{262144, 8, 4};
    CHECK(crypto::validateArgon2Params({65536, 3, 4}, minimum, maximum).ok());
    CHECK(crypto::validateArgon2Params(minimum, minimum, maximum).ok());
    CHECK(crypto::validateArgon2Params(maximum, minimum, maximum).ok());
    // Podvrzeny zaznam: 4 GiB (DoS) nebo snizena cena (levnejsi hruba sila na offline kopii).
    CHECK(crypto::validateArgon2Params({crypto::kArgon2MaxMemoryKib, 3, 4}, minimum, maximum).code == ErrorCode::InvalidArgument);
    CHECK(crypto::validateArgon2Params({8, 1, 1}, minimum, maximum).code == ErrorCode::InvalidArgument);
    CHECK(crypto::validateArgon2Params({65536, 1, 4}, minimum, maximum).code == ErrorCode::InvalidArgument);
    CHECK(crypto::validateArgon2Params({65536, 3, 5}, minimum, maximum).code == ErrorCode::InvalidArgument);
    // Meze knihovny plati i pri volnejsich mezich aplikace; minimum nad maximem je chyba volajiciho.
    CHECK(crypto::validateArgon2Params({8, 1, 4}, {0, 0, 0}, {UINT32_MAX, UINT32_MAX, UINT32_MAX}).code == ErrorCode::InvalidArgument);
    CHECK(crypto::validateArgon2Params({65536, 3, 4}, maximum, minimum).code == ErrorCode::InvalidArgument);
}
