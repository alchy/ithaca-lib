// @component crypto-tests
// @purpose   Test BLAKE2b: vektor RFC 7693 (priloha A) a samotest RFC 7693 (priloha E: bez klice i s klicem, delky 20-64 B), negativni pripady.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/blake2b.h>

#include "crypto_test_util.h"

#include <cstdint>
#include <vector>

using namespace ithaca;
using crypto_test::bytesOf;
using crypto_test::toHex;

namespace {

// RFC 7693, priloha E: deterministicka posloupnost (Fibonacci) pro samotest.
std::vector<uint8_t> selftestSequence(size_t size, uint32_t seed) {
    std::vector<uint8_t> out(size);
    uint32_t a = 0xDEAD4BADu * seed;
    uint32_t b = 1;
    for (size_t index = 0; index < size; ++index) {
        const uint32_t t = a + b;
        a = b;
        b = t;
        out[index] = static_cast<uint8_t>((t >> 24) & 0xFF);
    }
    return out;
}

}  // namespace

TEST_CASE("blake2b: RFC 7693 priloha A - BLAKE2b-512(\"abc\")") {
    const auto digest = crypto::blake2b(bytesOf("abc"));
    REQUIRE(digest.ok());
    CHECK(toHex(digest.value()) ==
          "ba80a53f981c4d0d6a2797b69f12f6e94c212f14685ac4b74b12bb6fdbffa2d1"
          "7d87c5392aab792dc252d5de4533cc9518d38aa8dbf1925ab92386edd4009923");
}

TEST_CASE("blake2b: RFC 7693 priloha E - samotest (hash hashu bez klice i s klicem)") {
    // Puvodni samotest pridava vysledky do jednoho streamu BLAKE2b-256; stejny vysledek da hash
    // jejich spojeni najednou.
    const size_t output_sizes[] = {20, 32, 48, 64};
    const size_t input_sizes[] = {0, 3, 128, 129, 255, 1024};
    std::vector<uint8_t> all;
    for (const size_t output_size : output_sizes) {
        for (const size_t input_size : input_sizes) {
            const std::vector<uint8_t> input = selftestSequence(input_size, static_cast<uint32_t>(input_size));
            const auto plain = crypto::blake2b(input, output_size);
            REQUIRE(plain.ok());
            all.insert(all.end(), plain.value().begin(), plain.value().end());
            const std::vector<uint8_t> key = selftestSequence(output_size, static_cast<uint32_t>(output_size));
            const auto keyed = crypto::blake2bKeyed(key, input, output_size);
            REQUIRE(keyed.ok());
            all.insert(all.end(), keyed.value().begin(), keyed.value().end());
        }
    }
    const auto grand = crypto::blake2b(all, 32);
    REQUIRE(grand.ok());
    CHECK(toHex(grand.value()) == "c23a7800d98123bd10f506c61e29da5603d763b8bbad2e737f5e765a7bccd475");
}

TEST_CASE("blake2b: prazdny klic = bez klice, delka je soucasti parametru") {
    const auto plain = crypto::blake2b(bytesOf("abc"), 32);
    const auto keyed = crypto::blake2bKeyed({}, bytesOf("abc"), 32);
    const auto longer = crypto::blake2b(bytesOf("abc"), 64);
    REQUIRE(plain.ok());
    REQUIRE(keyed.ok());
    REQUIRE(longer.ok());
    CHECK(plain.value() == keyed.value());
    CHECK(std::vector<uint8_t>(longer.value().begin(), longer.value().begin() + 32) != plain.value());
}

TEST_CASE("blake2b: spatne delky jsou InvalidArgument") {
    CHECK(crypto::blake2b(bytesOf("abc"), 0).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::blake2b(bytesOf("abc"), 65).error().code == ErrorCode::InvalidArgument);
    const std::vector<uint8_t> long_key(65, 1);
    CHECK(crypto::blake2bKeyed(long_key, bytesOf("abc"), 32).error().code == ErrorCode::InvalidArgument);
    const std::vector<uint8_t> max_key(64, 1);
    CHECK(crypto::blake2bKeyed(max_key, bytesOf("abc"), 1).ok());
}
