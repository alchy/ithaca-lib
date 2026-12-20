// @component ap_secure-tests
// @purpose   Konformita C++ = Python pro primitiva: Base32, Crockford, Base45, SHA-256 (najednou i po castech), BLAKE2b, HMAC-SHA1/512 a Argon2id proti vektorum z nezavislych implementaci Pythonu (tests/fixtures/ap/primitives.json).
// @depends   core, crypto
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/core/base32.h>
#include <ithaca/core/base45.h>
#include <ithaca/crypto/argon2.h>
#include <ithaca/crypto/blake2b.h>
#include <ithaca/crypto/hash.h>

#include <string>
#include <vector>

using namespace ithaca;
using ap_test::hexBytes;
using ap_test::toHex;
using crypto::ByteView;

TEST_CASE("primitiva: kodovani textu = Python (base64, prepis RFC 9285)") {
    const io::Json json = ap_test::loadFixture("primitives.json");
    for (const io::Json& item : json.at("encodings")) {
        const std::vector<uint8_t> bytes = hexBytes(item.at("bytes"));
        CHECK(core::base32Encode(bytes) == item.at("base32").get<std::string>());
        CHECK(core::base32Encode(bytes, core::Base32Padding::None) == item.at("base32_unpadded").get<std::string>());
        CHECK(core::crockfordEncode(bytes) == item.at("crockford").get<std::string>());
        CHECK(core::base45Encode(bytes) == item.at("base45").get<std::string>());
        CHECK(core::base32Decode(item.at("base32").get<std::string>()).value() == bytes);
        CHECK(core::base32Decode(item.at("base32_unpadded").get<std::string>(), core::Base32Padding::None).value() == bytes);
        CHECK(core::crockfordDecode(item.at("crockford").get<std::string>()).value() == bytes);
        CHECK(core::base45Decode(item.at("base45").get<std::string>()).value() == bytes);
    }
}

TEST_CASE("primitiva: hashe a HMAC = Python (hashlib, hmac)") {
    const io::Json json = ap_test::loadFixture("primitives.json");
    for (const io::Json& item : json.at("hashes")) {
        const std::vector<uint8_t> message = hexBytes(item.at("message"));
        const std::vector<uint8_t> key = hexBytes(item.at("key"));
        std::vector<uint8_t> key64 = key;
        key64.insert(key64.end(), key.begin(), key.end());
        const std::vector<uint8_t> key16(key.begin(), key.begin() + 16);

        CHECK(toHex(crypto::sha256(message).value()) == item.at("sha256").get<std::string>());
        crypto::Sha256Stream stream;
        for (size_t offset = 0; offset < message.size(); offset += 7) {
            REQUIRE(stream.update(ByteView(message).subspan(offset, std::min<size_t>(7, message.size() - offset))).ok());
        }
        CHECK(toHex(stream.finish().value()) == item.at("sha256").get<std::string>());
        CHECK(toHex(crypto::blake2b(message).value()) == item.at("blake2b_64").get<std::string>());
        CHECK(toHex(crypto::blake2b(message, 32).value()) == item.at("blake2b_32").get<std::string>());
        CHECK(toHex(crypto::blake2bKeyed(key64, message).value()) == item.at("blake2b_keyed_64").get<std::string>());
        CHECK(toHex(crypto::blake2bKeyed(key16, message, 20).value()) == item.at("blake2b_keyed_20").get<std::string>());
        CHECK(toHex(crypto::hmacSha1(key, message).value()) == item.at("hmac_sha1").get<std::string>());
        CHECK(toHex(crypto::hmacSha512(key, message).value()) == item.at("hmac_sha512").get<std::string>());
    }
}

TEST_CASE("primitiva: Argon2id = Python (cryptography nad OpenSSL), vcetne parametru aplikaci") {
    const io::Json json = ap_test::loadFixture("primitives.json");
    for (const io::Json& item : json.at("argon2id")) {
        const crypto::SecretBytes password(hexBytes(item.at("password")));
        const crypto::Argon2Params params{item.at("memory_kib").get<uint32_t>(), item.at("iterations").get<uint32_t>(),
                                          item.at("parallelism").get<uint32_t>()};
        const auto key = crypto::argon2id(password, hexBytes(item.at("salt")), params, item.at("output_size").get<size_t>());
        REQUIRE_MESSAGE(key.ok(), errorText(key.error()));
        CHECK(toHex(key.value().view()) == item.at("key").get<std::string>());
    }
}
