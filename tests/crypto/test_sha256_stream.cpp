// @component crypto-tests
// @purpose   Test Sha256Stream: shoda s sha256() pri libovolnem deleni dat (FIPS 180-4 vektory), dvojity finish, reset a presun.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>

#include "crypto_test_util.h"

#include <string>
#include <utility>
#include <vector>

using namespace ithaca;
using crypto_test::bytesOf;
using crypto_test::toHex;

namespace {

std::string streamHex(const std::vector<uint8_t>& data, size_t chunk) {
    crypto::Sha256Stream stream;
    for (size_t offset = 0; offset < data.size(); offset += chunk) {
        const size_t size = std::min(chunk, data.size() - offset);
        REQUIRE(stream.update(crypto::ByteView(data.data() + offset, size)).ok());
    }
    const auto digest = stream.finish();
    REQUIRE(digest.ok());
    return toHex(digest.value());
}

}  // namespace

TEST_CASE("Sha256Stream: FIPS 180-4 vektory po castech") {
    CHECK(streamHex({}, 1) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(streamHex(bytesOf("abc"), 1) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const std::vector<uint8_t> two_blocks = bytesOf("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
    for (const size_t chunk : {1u, 3u, 55u, 56u, 64u, 1000u}) {
        CHECK(streamHex(two_blocks, chunk) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    }
}

TEST_CASE("Sha256Stream: shoda s sha256() na 1 MiB po ruznych castech") {
    std::vector<uint8_t> data(1 << 20);
    for (size_t index = 0; index < data.size(); ++index) data[index] = static_cast<uint8_t>(index * 31 + 7);
    const auto once = crypto::sha256(data);
    REQUIRE(once.ok());
    for (const size_t chunk : {4096u, 49152u, 65537u}) CHECK(streamHex(data, chunk) == toHex(once.value()));
}

TEST_CASE("Sha256Stream: po finish je ukonceny, reset zacne znovu") {
    crypto::Sha256Stream stream;
    REQUIRE(stream.update(bytesOf("ab")).ok());
    REQUIRE(stream.finish().ok());
    CHECK(stream.finish().error().code == ErrorCode::InvalidArgument);
    CHECK(stream.update(bytesOf("c")).code == ErrorCode::InvalidArgument);
    stream.reset();
    REQUIRE(stream.update(bytesOf("abc")).ok());
    const auto digest = stream.finish();
    REQUIRE(digest.ok());
    CHECK(toHex(digest.value()) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST_CASE("Sha256Stream: reset uprostred zahodi rozpracovana data; presun preda stav") {
    crypto::Sha256Stream stream;
    REQUIRE(stream.update(bytesOf("zahodit")).ok());
    stream.reset();
    REQUIRE(stream.update(bytesOf("a")).ok());
    crypto::Sha256Stream moved(std::move(stream));
    REQUIRE(moved.update(bytesOf("bc")).ok());
    const auto digest = moved.finish();
    REQUIRE(digest.ok());
    CHECK(toHex(digest.value()) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    // Objekt, ze ktereho se presouvalo, je ukonceny, dokud se nezavola reset().
    CHECK(stream.update(bytesOf("a")).code == ErrorCode::InvalidArgument);
    stream.reset();
    REQUIRE(stream.update(bytesOf("abc")).ok());
    CHECK(toHex(stream.finish().value()) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}
