// @component crypto-tests
// @purpose   Test SHA-256 (FIPS 180-4), HMAC-SHA256 (RFC 4231) a HKDF-SHA256 (RFC 5869) na znamych vektorech.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>

#include "crypto_test_util.h"

#include <string>
#include <vector>

using namespace ithaca;
using crypto_test::bytesOf;
using crypto_test::fromHex;
using crypto_test::repeated;
using crypto_test::toHex;

namespace {

std::string sha256Hex(const std::vector<uint8_t>& data) {
    const auto digest = crypto::sha256(data);
    REQUIRE(digest.ok());
    return toHex(digest.value());
}

std::string hmacHex(const std::vector<uint8_t>& key, const std::vector<uint8_t>& data) {
    const auto digest = crypto::hmacSha256(key, data);
    REQUIRE(digest.ok());
    return toHex(digest.value());
}

}  // namespace

TEST_CASE("sha256: zname vektory (FIPS 180-4)") {
    CHECK(sha256Hex({}) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256Hex(bytesOf("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256Hex(bytesOf("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")) ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    // Milion znaku 'a' (vic bloku).
    CHECK(sha256Hex(repeated('a', 1000000)) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST_CASE("hmacSha256: RFC 4231, pripady 1-4, 6 a 7") {
    CHECK(hmacHex(repeated(0x0b, 20), bytesOf("Hi There")) ==
          "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
    CHECK(hmacHex(bytesOf("Jefe"), bytesOf("what do ya want for nothing?")) ==
          "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
    CHECK(hmacHex(repeated(0xaa, 20), repeated(0xdd, 50)) ==
          "773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe");
    CHECK(hmacHex(fromHex("0102030405060708090a0b0c0d0e0f10111213141516171819"), repeated(0xcd, 50)) ==
          "82558a389a443c0ea4cc819899f2083a85f0faa3e578f8077a2e3ff46729665b");
    // Klic delsi nez blok (131 bajtu) se nejdriv hashuje.
    CHECK(hmacHex(repeated(0xaa, 131), bytesOf("Test Using Larger Than Block-Size Key - Hash Key First")) ==
          "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
    CHECK(hmacHex(repeated(0xaa, 131),
                  bytesOf("This is a test using a larger than block-size key and a larger than block-size data. "
                          "The key needs to be hashed before being used by the HMAC algorithm.")) ==
          "9b09ffa71b942fcb27635fbcd5b0e944bfdc63644f0713938a7f51535c3a35e2");
}

TEST_CASE("hmacSha256: prazdny klic a prazdna data; prilis dlouhy klic je chyba") {
    CHECK(hmacHex({}, {}) == "b613679a0814d9ec772f95d778c35fc5ff1697c493715653c6c712144292c5ad");
    // Prazdny klic = klic ze samych nul (HMAC doplnuje nulami na delku bloku).
    CHECK(hmacHex({}, bytesOf("abc")) == hmacHex(repeated(0x00, 64), bytesOf("abc")));

    const auto too_long = crypto::hmacSha256(repeated(0x01, 9000), bytesOf("abc"));
    REQUIRE_FALSE(too_long.ok());
    CHECK(too_long.error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("hkdfSha256: RFC 5869, pripad 1 (extract, expand i oboji najednou)") {
    const std::vector<uint8_t> ikm = repeated(0x0b, 22);
    const std::vector<uint8_t> salt = fromHex("000102030405060708090a0b0c");
    const std::vector<uint8_t> info = fromHex("f0f1f2f3f4f5f6f7f8f9");
    const std::string okm = "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865";

    const auto whole = crypto::hkdfSha256(salt, ikm, info, 42);
    REQUIRE(whole.ok());
    CHECK(toHex(whole.value().view()) == okm);

    const auto prk = crypto::hkdfSha256Extract(salt, ikm);
    REQUIRE(prk.ok());
    CHECK(toHex(prk.value().view()) == "077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5");

    const auto expanded = crypto::hkdfSha256Expand(prk.value().view(), info, 42);
    REQUIRE(expanded.ok());
    CHECK(toHex(expanded.value().view()) == okm);
}

TEST_CASE("hkdfSha256: RFC 5869, pripad 2 (dlouhe vstupy, 82 bajtu vystupu)") {
    std::vector<uint8_t> ikm, salt, info;
    for (int i = 0x00; i <= 0x4f; ++i) ikm.push_back(static_cast<uint8_t>(i));
    for (int i = 0x60; i <= 0xaf; ++i) salt.push_back(static_cast<uint8_t>(i));
    for (int i = 0xb0; i <= 0xff; ++i) info.push_back(static_cast<uint8_t>(i));

    const auto okm = crypto::hkdfSha256(salt, ikm, info, 82);
    REQUIRE(okm.ok());
    CHECK(toHex(okm.value().view()) ==
          "b11e398dc80327a1c8e7f78c596a49344f012eda2d4efad8a050cc4c19afa97c59045a99cac7827271cb41c65e590e09"
          "da3275600c2f09b8367793a9aca3db71cc30c58179ec3e87c14c01d5c1f3434f1d87");
}

TEST_CASE("hkdfSha256: RFC 5869, pripad 3 (prazdna sul a info)") {
    const std::vector<uint8_t> ikm = repeated(0x0b, 22);
    const auto okm = crypto::hkdfSha256({}, ikm, {}, 42);
    REQUIRE(okm.ok());
    CHECK(toHex(okm.value().view()) ==
          "8da4e775a563c18f715f802a063c5a31b8a11f5c5ee1879ec3454e5f3c738d2d9d201395faa4b61a96c8");

    const auto prk = crypto::hkdfSha256Extract({}, ikm);
    REQUIRE(prk.ok());
    CHECK(toHex(prk.value().view()) == "19ef24a32c717b167f33a91d6f648bdf96596776afdb6377ac434c1c293ccb04");
}

TEST_CASE("hkdfSha256: neplatne delky hlasi InvalidArgument") {
    const std::vector<uint8_t> ikm = repeated(0x0b, 22);
    CHECK(crypto::hkdfSha256({}, ikm, {}, 0).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::hkdfSha256({}, ikm, {}, crypto::kHkdfSha256MaxLength + 1).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::hkdfSha256({}, ikm, {}, crypto::kHkdfSha256MaxLength).ok());

    // Expand chce PRK presne 32 bajtu.
    CHECK(crypto::hkdfSha256Expand(repeated(0x01, 31), {}, 32).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::hkdfSha256Expand(repeated(0x01, 32), {}, 0).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::hkdfSha256Expand(repeated(0x01, 32), {}, 64).ok());
}
