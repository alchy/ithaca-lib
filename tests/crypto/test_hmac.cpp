// @component crypto-tests
// @purpose   Test HMAC-SHA1 (RFC 2202, vsech 7 pripadu) a HMAC-SHA512 (RFC 4231, vsech 7 pripadu; pripad 5 zkraceny na 128 bitu).
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>

#include "crypto_test_util.h"

#include <string>
#include <vector>

using namespace ithaca;
using crypto_test::fromHex;
using crypto_test::toHex;

namespace {

struct HmacVector {
    const char* key;
    const char* data;
    const char* mac;   // hex; u RFC 4231 pripadu 5 jen prvnich 128 bitu
};

// Opsano skriptem primo z textu RFC 2202, kap. 3 (a overeno modulem hmac Pythonu).
const HmacVector kRfc2202Sha1[] = {
    {"0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
     "4869205468657265",
     "b617318655057264e28bc0b6fb378c8ef146be00"},  // test_case 1
    {"4a656665",
     "7768617420646f2079612077616e7420666f72206e6f7468696e673f",
     "effcdf6ae5eb2fa2d27416d5f184df9c259a7c79"},  // test_case 2
    {"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd",
     "125d7342b9ac11cd91a39af48aa17b4f63f175d3"},  // test_case 3
    {"0102030405060708090a0b0c0d0e0f10111213141516171819",
     "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd",
     "4c9007f4026250c6bc8414f9bf50c86c2d7235da"},  // test_case 4
    {"0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c",
     "546573742057697468205472756e636174696f6e",
     "4c1a03424b55e07fe7f27be1d58bb9324a9a5a04"},  // test_case 5
    {"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a65204b6579202d2048617368204b6579204669727374",
     "aa4ae5e15272d00e95705637ce8a3b55ed402112"},  // test_case 6
    {"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a65204b657920616e64204c6172676572205468616e204f6e6520426c6f636b2d53697a652044617461",
     "e8e99d0f45237d786d6bbaa7965c7808bbff1a91"},  // test_case 7
};

// Opsano skriptem primo z textu RFC 4231, kap. 4.2 - 4.8 (a overeno modulem hmac Pythonu).
const HmacVector kRfc4231Sha512[] = {
    {"0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
     "4869205468657265",
     "87aa7cdea5ef619d4ff0b4241a1d6cb02379f4e2ce4ec2787ad0b30545e17cdedaa833b7d6b8a702038b274eaea3f4e4be9d914eeb61f1702e696c203a126854"},  // Test Case 1
    {"4a656665",
     "7768617420646f2079612077616e7420666f72206e6f7468696e673f",
     "164b7a7bfcf819e2e395fbe73b56e0a387bd64222e831fd610270cd7ea2505549758bf75c05a994a6d034f65f8f0e6fdcaeab1a34d4a6b4b636e070a38bce737"},  // Test Case 2
    {"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd",
     "fa73b0089d56a284efb0f0756c890be9b1b5dbdd8ee81a3655f83e33b2279d39bf3e848279a722c806b485a47e67c807b946a337bee8942674278859e13292fb"},  // Test Case 3
    {"0102030405060708090a0b0c0d0e0f10111213141516171819",
     "cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd",
     "b0ba465637458c6990e5a8c5f61d4af7e576d97ff94b872de76f8050361ee3dba91ca5c11aa25eb4d679275cc5788063a5f19741120c4f2de2adebeb10a298dd"},  // Test Case 4
    {"0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c0c",
     "546573742057697468205472756e636174696f6e",
     "415fad6271580a531d4179bc891d87a6"},  // Test Case 5
    {"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "54657374205573696e67204c6172676572205468616e20426c6f636b2d53697a65204b6579202d2048617368204b6579204669727374",
     "80b24263c7c1a3ebb71493c1dd7be8b49b46d1f41b4aeec1121b013783f8f3526b56d037e05f2598bd0fd2215d6a1e5295e64f73f63f0aec8b915a985d786598"},  // Test Case 6
    {"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
     "5468697320697320612074657374207573696e672061206c6172676572207468616e20626c6f636b2d73697a65206b657920616e642061206c6172676572207468616e20626c6f636b2d73697a6520646174612e20546865206b6579206e6565647320746f20626520686173686564206265666f7265206265696e6720757365642062792074686520484d414320616c676f726974686d2e",
     "e37b6a775dc87dbaa4dfa9f96e5e3ffddebd71f8867289865df5a32d20cdc944b6022cac3c4982b10d5eeb55c3e4de15134676fb6de0446065c97440fa8c6a58"},  // Test Case 7
};

}  // namespace

TEST_CASE("hmacSha1: RFC 2202") {
    for (const HmacVector& vector : kRfc2202Sha1) {
        const auto mac = crypto::hmacSha1(fromHex(vector.key), fromHex(vector.data));
        REQUIRE(mac.ok());
        CHECK(toHex(mac.value()) == vector.mac);
    }
}

TEST_CASE("hmacSha512: RFC 4231") {
    for (const HmacVector& vector : kRfc4231Sha512) {
        const auto mac = crypto::hmacSha512(fromHex(vector.key), fromHex(vector.data));
        REQUIRE(mac.ok());
        const std::string expected = vector.mac;
        CHECK(toHex(mac.value()).substr(0, expected.size()) == expected);
    }
}

TEST_CASE("hmac: prazdny klic = jeden nulovy bajt (RFC 2104 doplneni nulami)") {
    const std::vector<uint8_t> data = {'a', 'b', 'c'};
    const auto empty1 = crypto::hmacSha1({}, data);
    const auto zero1 = crypto::hmacSha1(std::vector<uint8_t>{0}, data);
    REQUIRE(empty1.ok());
    REQUIRE(zero1.ok());
    CHECK(empty1.value() == zero1.value());
    const auto empty512 = crypto::hmacSha512({}, data);
    const auto zero512 = crypto::hmacSha512(std::vector<uint8_t>{0}, data);
    REQUIRE(empty512.ok());
    REQUIRE(zero512.ok());
    CHECK(empty512.value() == zero512.value());
}

TEST_CASE("hmac: prilis dlouhy klic je InvalidArgument") {
    const std::vector<uint8_t> key(8192, 0x11);
    const auto sha1 = crypto::hmacSha1(key, {});
    REQUIRE_FALSE(sha1.ok());
    CHECK(sha1.error().code == ErrorCode::InvalidArgument);
    const auto sha512 = crypto::hmacSha512(key, {});
    REQUIRE_FALSE(sha512.ok());
    CHECK(sha512.error().code == ErrorCode::InvalidArgument);
}
