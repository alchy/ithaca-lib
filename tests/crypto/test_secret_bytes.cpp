// @component crypto-tests
// @purpose   Test SecretBytes (vznik, kopie, presun), secureZero, constantTimeEqual a nahody.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/random.h>
#include <ithaca/crypto/secret_bytes.h>

#include "crypto_test_util.h"

#include <array>
#include <utility>
#include <vector>

using namespace ithaca;
using crypto_test::bytesOf;
using crypto_test::repeated;

TEST_CASE("secureZero: prepise pamet nulami; prazdny vstup nevadi") {
    std::array<uint8_t, 16> buffer;
    buffer.fill(0xa5);
    crypto::secureZero(buffer.data(), buffer.size());
    for (const uint8_t byte : buffer) CHECK(byte == 0);

    crypto::secureZero(nullptr, 0);
    crypto::secureZero(buffer.data(), 0);
}

TEST_CASE("constantTimeEqual: shoda, rozdil v kazdem bajtu, ruzne delky") {
    const std::vector<uint8_t> left = bytesOf("0123456789abcdef");
    CHECK(crypto::constantTimeEqual(left, left));
    CHECK(crypto::constantTimeEqual(left, bytesOf("0123456789abcdef")));
    for (size_t i = 0; i < left.size(); ++i) {
        std::vector<uint8_t> right = left;
        right[i] ^= 0x80;
        CHECK_FALSE(crypto::constantTimeEqual(left, right));
    }
    CHECK_FALSE(crypto::constantTimeEqual(left, bytesOf("0123456789abcde")));
    CHECK_FALSE(crypto::constantTimeEqual(left, {}));
    CHECK(crypto::constantTimeEqual({}, {}));
}

TEST_CASE("SecretBytes: vznik, kopie dat, clone a presun") {
    crypto::SecretBytes empty;
    CHECK(empty.empty());
    CHECK(empty.size() == 0);
    CHECK(empty.view().empty());

    crypto::SecretBytes zeros(8);
    REQUIRE(zeros.size() == 8);
    for (const uint8_t byte : zeros.view()) CHECK(byte == 0);

    const std::vector<uint8_t> source = bytesOf("secret key");
    crypto::SecretBytes secret(source);
    CHECK(crypto::constantTimeEqual(secret.view(), source));
    CHECK(secret.data() != source.data());   // vlastni kopie

    crypto::SecretBytes copy = secret.clone();
    CHECK(crypto::constantTimeEqual(copy.view(), source));
    copy.mutableView()[0] ^= 0xff;
    CHECK(crypto::constantTimeEqual(secret.view(), source));   // clone je nezavisla kopie

    crypto::SecretBytes moved = std::move(secret);
    CHECK(crypto::constantTimeEqual(moved.view(), source));
    CHECK(secret.empty());   // NOLINT - stav po presunu je definovany: prazdne
    CHECK(secret.data() == nullptr);

    crypto::SecretBytes target(4);
    target = std::move(moved);
    CHECK(crypto::constantTimeEqual(target.view(), source));
    CHECK(moved.empty());   // NOLINT
}

TEST_CASE("randomBytes: vyplni vystup, dva vystupy se lisi, prazdny vystup je v poradku") {
    std::array<uint8_t, 32> first{};
    std::array<uint8_t, 32> second{};
    REQUIRE(crypto::randomBytes(first).ok());
    REQUIRE(crypto::randomBytes(second).ok());
    CHECK(first != second);
    CHECK(first != std::array<uint8_t, 32>{});

    CHECK(crypto::randomBytes({}).ok());

    // Velky vystup (vic nez jeden pozadavek generatoru).
    std::vector<uint8_t> large(5000, 0);
    REQUIRE(crypto::randomBytes(large).ok());
    size_t zeros = 0;
    for (const uint8_t byte : large) zeros += (byte == 0) ? 1 : 0;
    CHECK(zeros < 100);   // ocekavano kolem 20

    const auto secret = crypto::randomSecret(48);
    REQUIRE(secret.ok());
    CHECK(secret.value().size() == 48);
    CHECK(crypto::randomSecret(0).ok());
}
