// @component crypto-tests
// @purpose   Test X25519: vektory RFC 7748, nahodne pary, odmitnuti bodu maleho radu a kratkych vstupu.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/x25519.h>

#include "crypto_test_util.h"

#include <vector>

using namespace ithaca;
using crypto_test::fromHex;
using crypto_test::repeated;
using crypto_test::toHex;

TEST_CASE("x25519: RFC 7748, kap. 6.1 (Alice a Bob)") {
    const std::vector<uint8_t> alice_private = fromHex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a");
    const std::vector<uint8_t> bob_private = fromHex("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb");

    const auto alice = crypto::x25519KeyPairFromPrivateKey(alice_private);
    const auto bob = crypto::x25519KeyPairFromPrivateKey(bob_private);
    REQUIRE(alice.ok());
    REQUIRE(bob.ok());
    CHECK(toHex(alice.value().public_key) == "8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a");
    CHECK(toHex(bob.value().public_key) == "de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f");
    CHECK(toHex(alice.value().private_key.view()) == toHex(alice_private));

    const auto shared_alice = crypto::x25519SharedSecret(alice_private, bob.value().public_key);
    const auto shared_bob = crypto::x25519SharedSecret(bob_private, alice.value().public_key);
    REQUIRE(shared_alice.ok());
    REQUIRE(shared_bob.ok());
    CHECK(toHex(shared_alice.value().view()) == "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742");
    CHECK(toHex(shared_bob.value().view()) == toHex(shared_alice.value().view()));
}

TEST_CASE("x25519: RFC 7748, kap. 5.2 (funkce X25519 na zadanem skalaru a souradnici u)") {
    const auto first = crypto::x25519SharedSecret(
        fromHex("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4"),
        fromHex("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c"));
    REQUIRE(first.ok());
    CHECK(toHex(first.value().view()) == "c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552");

    // Druhy vektor ma v souradnici u nastaveny nejvyssi bit - podle RFC se musi ignorovat.
    const auto second = crypto::x25519SharedSecret(
        fromHex("4b66e9d4d1b4673c5ad22691957d6af5c11b6421e0ea01d42ca4169e7918ba0d"),
        fromHex("e5210f12786811d3f4b7959d0538ae2c31dbe7106fc03c3efc4cd549c715a493"));
    REQUIRE(second.ok());
    CHECK(toHex(second.value().view()) == "95cbde9476e8907d7aade45cb4b873f88b595a68799fa152e6f8f7647aac7957");
}

TEST_CASE("x25519: nahodne pary se shodnou na tajemstvi a lisi se od sebe") {
    const auto first = crypto::x25519GenerateKeyPair();
    const auto second = crypto::x25519GenerateKeyPair();
    REQUIRE(first.ok());
    REQUIRE(second.ok());
    CHECK(first.value().private_key.size() == crypto::kX25519KeySize);
    CHECK(toHex(first.value().public_key) != toHex(second.value().public_key));

    // Verejny klic odpovida soukromemu.
    const auto again = crypto::x25519KeyPairFromPrivateKey(first.value().private_key.view());
    REQUIRE(again.ok());
    CHECK(toHex(again.value().public_key) == toHex(first.value().public_key));

    const auto shared_first = crypto::x25519SharedSecret(first.value().private_key.view(), second.value().public_key);
    const auto shared_second = crypto::x25519SharedSecret(second.value().private_key.view(), first.value().public_key);
    REQUIRE(shared_first.ok());
    REQUIRE(shared_second.ok());
    CHECK(shared_first.value().size() == crypto::kX25519KeySize);
    CHECK(toHex(shared_first.value().view()) == toHex(shared_second.value().view()));
}

TEST_CASE("x25519: body maleho radu (nulovy vysledek) se odmitaji") {
    const std::vector<uint8_t> private_key = fromHex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a");
    // Body maleho radu z RFC 7748 kap. 6.1 / seznamu "small order points": u = 0, u = 1,
    // bod radu 8, p - 1, p a p + 1.
    const char* low_order_points[] = {
        "0000000000000000000000000000000000000000000000000000000000000000",
        "0100000000000000000000000000000000000000000000000000000000000000",
        "e0eb7a7c3b41b8ae1656e3faf19fc46ada098deb9c32b1fd866205165f49b800",
        "5f9c95bca3508c24b1d0b1559c83ef5b04445cc4581c8e86d8224eddd09f1157",
        "ecffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f",
        "edffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f",
        "eeffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f",
    };
    for (const char* point : low_order_points) {
        CAPTURE(point);
        const auto shared = crypto::x25519SharedSecret(private_key, fromHex(point));
        REQUIRE_FALSE(shared.ok());
        CHECK(shared.error().code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("x25519: kratke a dlouhe klice hlasi InvalidArgument") {
    const std::vector<uint8_t> good = repeated(0x42, 32);
    CHECK(crypto::x25519KeyPairFromPrivateKey(repeated(0x42, 31)).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::x25519KeyPairFromPrivateKey({}).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::x25519SharedSecret(repeated(0x42, 33), good).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::x25519SharedSecret(good, repeated(0x42, 31)).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::x25519SharedSecret(good, {}).error().code == ErrorCode::InvalidArgument);
}
