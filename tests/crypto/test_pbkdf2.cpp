// @component crypto-tests
// @purpose   Test PBKDF2-HMAC-SHA256 a PBKDF2-HMAC-SHA512 (crypto/pbkdf2.h): RFC 6070 / 8018 vektory, hranice parametru a soubezny beh bez PSA zamku.
// @depends   crypto, core
#include <doctest.h>

#include "crypto_test_util.h"

#include <ithaca/core/result.h>
#include <ithaca/crypto/pbkdf2.h>

#include <string>
#include <thread>
#include <vector>

using namespace ithaca;
using crypto_test::bytesOf;
using crypto_test::toHex;

TEST_CASE("pbkdf2: PBKDF2-HMAC-SHA256 znamy vektory (RFC 6070 / 8018)") {
    const auto v1 = crypto::pbkdf2HmacSha256(bytesOf("password"), bytesOf("salt"), 1, 32);
    REQUIRE(v1.ok());
    CHECK(toHex(v1.value().view()) == "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b");

    const auto v2 = crypto::pbkdf2HmacSha256(bytesOf("password"), bytesOf("salt"), 2, 32);
    REQUIRE(v2.ok());
    CHECK(toHex(v2.value().view()) == "ae4d0c95af6b46d32d0adff928f06dd02a303f8ef3c251dfd6e2d85a95474c43");

    const auto v3 = crypto::pbkdf2HmacSha256(bytesOf("password"), bytesOf("salt"), 4096, 32);
    REQUIRE(v3.ok());
    CHECK(toHex(v3.value().view()) == "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a");

    const auto v4 = crypto::pbkdf2HmacSha256(
        bytesOf("passwordPASSWORDpassword"), bytesOf("saltSALTsaltSALTsaltSALTsaltSALTsalt"), 4096, 40);
    REQUIRE(v4.ok());
    CHECK(toHex(v4.value().view()) ==
          "348c89dbcbd32b2f32d814b8116e84cf2b17347ebc1800181c4e2a1fb8dd53e1c635518c7dac47e9");

    // Vlozene nulove bajty v hesle a soli.
    const std::vector<uint8_t> pwd_nul = {'p', 'a', 's', 's', 0x00, 'w', 'o', 'r', 'd'};
    const std::vector<uint8_t> salt_nul = {'s', 'a', 0x00, 'l', 't'};
    const auto v5 = crypto::pbkdf2HmacSha256(pwd_nul, salt_nul, 4096, 16);
    REQUIRE(v5.ok());
    CHECK(toHex(v5.value().view()) == "89b69d0516f829893c696226650a8687");

    // Prazdne heslo a prazdna sul.
    const auto v_empty = crypto::pbkdf2HmacSha256({}, {}, 1, 32);
    REQUIRE(v_empty.ok());
    CHECK(toHex(v_empty.value().view()) == "f7ce0b653d2d72a4108cf5abe912ffdd777616dbbb27a70e8204f3ae2d0f6fad");

    // Vice bloku (64 B).
    const auto v64 = crypto::pbkdf2HmacSha256(bytesOf("password"), bytesOf("salt"), 4096, 64);
    REQUIRE(v64.ok());
    CHECK(toHex(v64.value().view()) ==
          "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a"
          "f7ad98c1b458ce3fd74ca35beba3cda7b8d1038d6a87071b918f837405f3fe77");
}

TEST_CASE("pbkdf2: PBKDF2-HMAC-SHA512 znamy vektory (RFC 8018)") {
    const auto v1 = crypto::pbkdf2HmacSha512(bytesOf("password"), bytesOf("salt"), 1, 32);
    REQUIRE(v1.ok());
    CHECK(toHex(v1.value().view()) == "867f70cf1ade02cff3752599a3a53dc4af34c7a669815ae5d513554e1c8cf252");

    const auto v2 = crypto::pbkdf2HmacSha512(bytesOf("password"), bytesOf("salt"), 2, 32);
    REQUIRE(v2.ok());
    CHECK(toHex(v2.value().view()) == "e1d9c16aa681708a45f5c7c4e215ceb66e011a2e9f0040713f18aefdb866d53c");

    const auto v3 = crypto::pbkdf2HmacSha512(bytesOf("password"), bytesOf("salt"), 4096, 64);
    REQUIRE(v3.ok());
    CHECK(toHex(v3.value().view()) ==
          "d197b1b33db0143e018b12f3d1d1479e6cdebdcc97c5c0f87f6902e072f457b5"
          "143f30602641b3d55cd335988cb36b84376060ecd532e039b742a239434af2d5");

    const auto v4 = crypto::pbkdf2HmacSha512(
        bytesOf("passwordPASSWORDpassword"), bytesOf("saltSALTsaltSALTsaltSALTsaltSALTsalt"), 4096, 40);
    REQUIRE(v4.ok());
    CHECK(toHex(v4.value().view()) ==
          "8c0511f4c6e597c6ac6315d8f0362e225f3c501495ba23b868c005174dc4ee71115b59f9e60cd953");

    const auto v_empty = crypto::pbkdf2HmacSha512({}, {}, 1, 32);
    REQUIRE(v_empty.ok());
    CHECK(toHex(v_empty.value().view()) == "6d2ecbbbfb2e6dcd7056faf9af6aa06eae594391db983279a6bf27e0eb228614");
}

TEST_CASE("pbkdf2: odmitnuti parametru mimo povolene meze a soubezne volani") {
    const auto pwd = bytesOf("password");
    const auto salt = bytesOf("salt");

    CHECK(crypto::pbkdf2HmacSha256(pwd, salt, 0, 32).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::pbkdf2HmacSha256(pwd, salt, crypto::kPbkdf2MaxIterations + 1, 32).error().code ==
          ErrorCode::InvalidArgument);
    CHECK(crypto::pbkdf2HmacSha256(pwd, salt, 1, 0).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::pbkdf2HmacSha256(pwd, salt, 1, crypto::kPbkdf2MaxOutputSize + 1).error().code ==
          ErrorCode::InvalidArgument);

    CHECK(crypto::pbkdf2HmacSha512(pwd, salt, 0, 32).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::pbkdf2HmacSha512(pwd, salt, crypto::kPbkdf2MaxIterations + 1, 32).error().code ==
          ErrorCode::InvalidArgument);
    CHECK(crypto::pbkdf2HmacSha512(pwd, salt, 1, 0).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::pbkdf2HmacSha512(pwd, salt, 1, crypto::kPbkdf2MaxOutputSize + 1).error().code ==
          ErrorCode::InvalidArgument);

    // Soubezne volani z vice vlaken musi byt bez zavodovych podminek.
    std::string out_a;
    std::string out_b;
    std::thread t1([&]() {
        const auto r = crypto::pbkdf2HmacSha256(pwd, salt, 2000, 32);
        if (r.ok()) out_a = toHex(r.value().view());
    });
    std::thread t2([&]() {
        const auto r = crypto::pbkdf2HmacSha512(pwd, salt, 2000, 32);
        if (r.ok()) out_b = toHex(r.value().view());
    });
    t1.join();
    t2.join();
    CHECK(out_a.size() == 64);
    CHECK(out_b.size() == 64);
}
