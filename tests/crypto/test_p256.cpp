// @component crypto-tests
// @purpose   Test P-256: deterministicky ECDSA (RFC 6979 A.2.5), ECDH (RFC 5903), validace bodu, negativni pripady.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/p256.h>

#include "crypto_test_util.h"

#include <string>
#include <vector>

using namespace ithaca;
using crypto_test::bytesOf;
using crypto_test::fromHex;
using crypto_test::repeated;
using crypto_test::toHex;

namespace {

// Klic z RFC 6979, priloha A.2.5.
const char* kRfc6979PrivateKey = "c9afa9d845ba75166b5c215767b1d6934e50c3db36e89b127b8a622b120f6721";
const char* kRfc6979PublicKey =
    "04"
    "60fed4ba255a9d31c961eb74c6356d68c049b8923b61fa6ce669622e60f29fb6"
    "7903fe1008b8bc99a41ae9e95628bc64f2f1b20c2d7e9f5177a3c294d4462299";

// Rad krivky n (big-endian) a n - 1.
const char* kOrder = "ffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551";
const char* kOrderMinusOne = "ffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632550";

}  // namespace

TEST_CASE("p256: verejny klic ze soukromeho (RFC 6979 A.2.5)") {
    const auto pair = crypto::p256KeyPairFromPrivateKey(fromHex(kRfc6979PrivateKey));
    REQUIRE(pair.ok());
    CHECK(toHex(pair.value().public_key) == kRfc6979PublicKey);
    CHECK(toHex(pair.value().private_key.view()) == kRfc6979PrivateKey);
}

TEST_CASE("p256Sign: deterministicky ECDSA-SHA256, RFC 6979 A.2.5 (zpravy \"sample\" a \"test\")") {
    const std::vector<uint8_t> private_key = fromHex(kRfc6979PrivateKey);
    const std::vector<uint8_t> public_key = fromHex(kRfc6979PublicKey);

    const auto sample = crypto::p256Sign(private_key, bytesOf("sample"));
    REQUIRE(sample.ok());
    // RFC 6979 A.2.5 ma pro "sample" s > n/2; p256Sign vraci vzdy kanonicky Low-S (n - s).
    CHECK(toHex(sample.value()) ==
          "efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
          "0834e36ad29a83bf2bc9385e491d6099c8fdf9d1ed67aa7ea5f51f93782857a9");
    CHECK(crypto::p256Verify(public_key, bytesOf("sample"), sample.value()).ok());

    const auto test = crypto::p256Sign(private_key, bytesOf("test"));
    REQUIRE(test.ok());
    CHECK(toHex(test.value()) ==
          "f1abb023518351cd71d881567b1ea663ed3efcf6c5132b354f28d3b0b7d38367"
          "019f4113742a2b14bd25926b49c649155f267e60d3814b4c0cc84250e46f0083");
    CHECK(crypto::p256Verify(public_key, bytesOf("test"), test.value()).ok());
}

TEST_CASE("p256Sign: dva podpisy teze zpravy jsou bajtove shodne; jina zprava da jiny podpis") {
    const auto pair = crypto::p256GenerateKeyPair();
    REQUIRE(pair.ok());
    const std::vector<uint8_t> message = bytesOf("ap-list/1 example bytes");

    const auto first = crypto::p256Sign(pair.value().private_key.view(), message);
    const auto second = crypto::p256Sign(pair.value().private_key.view(), message);
    REQUIRE(first.ok());
    REQUIRE(second.ok());
    CHECK(first.value() == second.value());
    CHECK(crypto::p256Verify(pair.value().public_key, message, first.value()).ok());

    const auto other = crypto::p256Sign(pair.value().private_key.view(), bytesOf("ap-list/1 example byteS"));
    REQUIRE(other.ok());
    CHECK(other.value() != first.value());

    // Prazdna zprava je platny vstup.
    const auto empty = crypto::p256Sign(pair.value().private_key.view(), {});
    REQUIRE(empty.ok());
    CHECK(crypto::p256Verify(pair.value().public_key, {}, empty.value()).ok());
}

TEST_CASE("p256Verify: pozmeneny podpis, zprava nebo jiny klic = VerificationFailed") {
    const std::vector<uint8_t> private_key = fromHex(kRfc6979PrivateKey);
    const std::vector<uint8_t> public_key = fromHex(kRfc6979PublicKey);
    const std::vector<uint8_t> message = bytesOf("sample");
    const auto signature = crypto::p256Sign(private_key, message);
    REQUIRE(signature.ok());

    // Kazdy bajt podpisu (r i s).
    for (size_t i = 0; i < signature.value().size(); ++i) {
        crypto::P256Signature tampered = signature.value();
        tampered[i] ^= 0x01;
        const Status status = crypto::p256Verify(public_key, message, tampered);
        REQUIRE_FALSE(status.ok());
        CHECK(status.code == ErrorCode::VerificationFailed);
    }

    CHECK(crypto::p256Verify(public_key, bytesOf("Sample"), signature.value()).code == ErrorCode::VerificationFailed);
    CHECK(crypto::p256Verify(public_key, {}, signature.value()).code == ErrorCode::VerificationFailed);

    const auto other = crypto::p256GenerateKeyPair();
    REQUIRE(other.ok());
    CHECK(crypto::p256Verify(other.value().public_key, message, signature.value()).code ==
          ErrorCode::VerificationFailed);

    // r = 0, s = 0 a r = n, s = n nejsou platne podpisy.
    CHECK_FALSE(crypto::p256Verify(public_key, message, repeated(0x00, 64)).ok());
    std::vector<uint8_t> order_twice = fromHex(kOrder);
    const std::vector<uint8_t> order = fromHex(kOrder);
    order_twice.insert(order_twice.end(), order.begin(), order.end());
    CHECK_FALSE(crypto::p256Verify(public_key, message, order_twice).ok());
}

TEST_CASE("p256Verify: podpis jine delky nez 64 bajtu a neplatny klic hlasi InvalidArgument") {
    const std::vector<uint8_t> public_key = fromHex(kRfc6979PublicKey);
    const std::vector<uint8_t> message = bytesOf("sample");
    CHECK(crypto::p256Verify(public_key, message, repeated(0x01, 63)).code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256Verify(public_key, message, repeated(0x01, 65)).code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256Verify(public_key, message, {}).code == ErrorCode::InvalidArgument);
    // Podpis v DER (jak ho davaji jine knihovny) se neprijima.
    CHECK(crypto::p256Verify(public_key, message, repeated(0x30, 70)).code == ErrorCode::InvalidArgument);

    CHECK(crypto::p256Verify(repeated(0x04, 64), message, repeated(0x01, 64)).code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256Verify({}, message, repeated(0x01, 64)).code == ErrorCode::InvalidArgument);
}

TEST_CASE("p256ParsePublicKey: platny bod projde, neplatne tvary a body mimo krivku ne") {
    const std::vector<uint8_t> valid = fromHex(kRfc6979PublicKey);
    const auto parsed = crypto::p256ParsePublicKey(valid);
    REQUIRE(parsed.ok());
    CHECK(toHex(parsed.value()) == kRfc6979PublicKey);

    // Bod mimo krivku: zmeneny posledni bajt souradnice Y.
    std::vector<uint8_t> off_curve = valid;
    off_curve.back() ^= 0x01;
    CHECK(crypto::p256ParsePublicKey(off_curve).error().code == ErrorCode::InvalidArgument);

    // Souradnice (0, 0) na krivce nelezi; same 0xff jsou mimo rozsah telesa.
    std::vector<uint8_t> zero_point = repeated(0x00, 65);
    zero_point[0] = 0x04;
    CHECK(crypto::p256ParsePublicKey(zero_point).error().code == ErrorCode::InvalidArgument);
    std::vector<uint8_t> out_of_field = repeated(0xff, 65);
    out_of_field[0] = 0x04;
    CHECK(crypto::p256ParsePublicKey(out_of_field).error().code == ErrorCode::InvalidArgument);

    // Komprimovany tvar (33 bajtu) a hybridni predpona se neprijimaji, i kdyz souradnice X je platna.
    std::vector<uint8_t> compressed(valid.begin(), valid.begin() + 33);
    compressed[0] = 0x03;
    CHECK(crypto::p256ParsePublicKey(compressed).error().code == ErrorCode::InvalidArgument);
    std::vector<uint8_t> hybrid = valid;
    hybrid[0] = 0x07;
    CHECK(crypto::p256ParsePublicKey(hybrid).error().code == ErrorCode::InvalidArgument);

    // Kratke a dlouhe vstupy; bod v nekonecnu (jediny bajt 0x00).
    CHECK(crypto::p256ParsePublicKey({}).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256ParsePublicKey(repeated(0x00, 1)).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256ParsePublicKey(std::vector<uint8_t>(valid.begin(), valid.end() - 1)).error().code ==
          ErrorCode::InvalidArgument);
    std::vector<uint8_t> too_long = valid;
    too_long.push_back(0x00);
    CHECK(crypto::p256ParsePublicKey(too_long).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("p256KeyPairFromPrivateKey: skalar mimo rozsah 1 .. n-1 a spatna delka = InvalidArgument") {
    CHECK(crypto::p256KeyPairFromPrivateKey(repeated(0x00, 32)).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256KeyPairFromPrivateKey(fromHex(kOrder)).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256KeyPairFromPrivateKey(repeated(0xff, 32)).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256KeyPairFromPrivateKey(fromHex(kOrderMinusOne)).ok());
    CHECK(crypto::p256KeyPairFromPrivateKey(repeated(0x01, 31)).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256KeyPairFromPrivateKey(repeated(0x01, 33)).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256KeyPairFromPrivateKey({}).error().code == ErrorCode::InvalidArgument);

    CHECK(crypto::p256Sign(repeated(0x00, 32), bytesOf("x")).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256Sign(repeated(0x01, 16), bytesOf("x")).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("p256SharedSecret: ECDH podle RFC 5903, kap. 8.1") {
    const std::vector<uint8_t> initiator_private =
        fromHex("c88f01f510d9ac3f70a292daa2316de544e9aab8afe84049c62a9c57862d1433");
    const std::vector<uint8_t> responder_private =
        fromHex("c6ef9c5d78ae012a011164acb397ce2088685d8f06bf9be0b283ab46476bee53");
    const std::string initiator_public =
        "04"
        "dad0b65394221cf9b051e1feca5787d098dfe637fc90b9ef945d0c3772581180"
        "5271a0461cdb8252d61f1c456fa3e59ab1f45b33accf5f58389e0577b8990bb3";
    const std::string responder_public =
        "04"
        "d12dfb5289c8d4f81208b70270398c342296970a0bccb74c736fc7554494bf63"
        "56fbf3ca366cc23e8157854c13c58d6aac23f046ada30f8353e74f33039872ab";

    const auto initiator = crypto::p256KeyPairFromPrivateKey(initiator_private);
    const auto responder = crypto::p256KeyPairFromPrivateKey(responder_private);
    REQUIRE(initiator.ok());
    REQUIRE(responder.ok());
    CHECK(toHex(initiator.value().public_key) == initiator_public);
    CHECK(toHex(responder.value().public_key) == responder_public);

    const auto shared_initiator = crypto::p256SharedSecret(initiator_private, responder.value().public_key);
    const auto shared_responder = crypto::p256SharedSecret(responder_private, initiator.value().public_key);
    REQUIRE(shared_initiator.ok());
    REQUIRE(shared_responder.ok());
    CHECK(toHex(shared_initiator.value().view()) == "d6840f6b42f6edafd13116e0e12565202fef8e9ece7dce03812464d04b9442de");
    CHECK(toHex(shared_responder.value().view()) == toHex(shared_initiator.value().view()));
}

TEST_CASE("p256SharedSecret: neplatny bod protejsku a spatne delky = InvalidArgument") {
    const std::vector<uint8_t> private_key = fromHex(kRfc6979PrivateKey);
    const std::vector<uint8_t> valid = fromHex(kRfc6979PublicKey);

    std::vector<uint8_t> off_curve = valid;
    off_curve[40] ^= 0x80;
    CHECK(crypto::p256SharedSecret(private_key, off_curve).error().code == ErrorCode::InvalidArgument);

    std::vector<uint8_t> zero_point = repeated(0x00, 65);
    zero_point[0] = 0x04;
    CHECK(crypto::p256SharedSecret(private_key, zero_point).error().code == ErrorCode::InvalidArgument);

    std::vector<uint8_t> compressed(valid.begin(), valid.begin() + 33);
    compressed[0] = 0x02;
    CHECK(crypto::p256SharedSecret(private_key, compressed).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256SharedSecret(private_key, {}).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256SharedSecret(repeated(0x01, 31), valid).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::p256SharedSecret(repeated(0x00, 32), valid).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("p256GenerateKeyPair: nahodne pary jsou ruzne a klice maji spravny tvar") {
    const auto first = crypto::p256GenerateKeyPair();
    const auto second = crypto::p256GenerateKeyPair();
    REQUIRE(first.ok());
    REQUIRE(second.ok());
    CHECK(first.value().private_key.size() == crypto::kP256PrivateKeySize);
    CHECK(first.value().public_key[0] == 0x04);
    CHECK(first.value().public_key != second.value().public_key);
    CHECK(crypto::p256ParsePublicKey(first.value().public_key).ok());

    const auto again = crypto::p256KeyPairFromPrivateKey(first.value().private_key.view());
    REQUIRE(again.ok());
    CHECK(again.value().public_key == first.value().public_key);
}

TEST_CASE("p256NormalizeLowS: High-S se prevede na n - s, Low-S zustane, 0 a >= n se odmitnou") {
    const std::vector<uint8_t> public_key = fromHex(kRfc6979PublicKey);
    // Surovy podpis RFC 6979 A.2.5 pro "sample" s High-S.
    const std::vector<uint8_t> high_s_vec =
        fromHex("efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
                "f7cb1c942d657c41d436c7a1b6e29f65f3e900dbb9aff4064dc4ab2f843acda8");
    crypto::P256Signature high_s{};
    std::copy(high_s_vec.begin(), high_s_vec.end(), high_s.begin());

    const auto normalized = crypto::p256NormalizeLowS(high_s);
    REQUIRE(normalized.ok());
    CHECK(toHex(normalized.value()) ==
          "efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
          "0834e36ad29a83bf2bc9385e491d6099c8fdf9d1ed67aa7ea5f51f93782857a9");
    CHECK(crypto::p256Verify(public_key, bytesOf("sample"), normalized.value()).ok());

    // Opakovana normalizace Low-S podpisu nic nezmeni.
    const auto idempotent = crypto::p256NormalizeLowS(normalized.value());
    REQUIRE(idempotent.ok());
    CHECK(idempotent.value() == normalized.value());

    // Prisne overeni Low-S (I-04): matematicky platne High-S dvojce (r, n - s) musi p256Verify odmitnout!
    const Status high_s_status = crypto::p256Verify(public_key, bytesOf("sample"), high_s);
    REQUIRE_FALSE(high_s_status.ok());
    CHECK(high_s_status.code == ErrorCode::VerificationFailed);

    // Neplatne skalary r/s: 0 a >= n -> VerificationFailed.
    crypto::P256Signature zero_r = normalized.value();
    std::fill(zero_r.begin(), zero_r.begin() + 32, 0x00);
    CHECK(crypto::p256NormalizeLowS(zero_r).error().code == ErrorCode::VerificationFailed);

    crypto::P256Signature zero_s = normalized.value();
    std::fill(zero_s.begin() + 32, zero_s.end(), 0x00);
    CHECK(crypto::p256NormalizeLowS(zero_s).error().code == ErrorCode::VerificationFailed);

    const std::vector<uint8_t> order = fromHex(kOrder);
    crypto::P256Signature r_eq_n = normalized.value();
    std::copy(order.begin(), order.end(), r_eq_n.begin());
    CHECK(crypto::p256NormalizeLowS(r_eq_n).error().code == ErrorCode::VerificationFailed);

    crypto::P256Signature s_eq_n = normalized.value();
    std::copy(order.begin(), order.end(), s_eq_n.begin() + 32);
    CHECK(crypto::p256NormalizeLowS(s_eq_n).error().code == ErrorCode::VerificationFailed);
}

TEST_CASE("p256DerToRaw64LowS: prisny ASN.1 DER parser vcetne Low-S normalizace a zamitnuti odchylek") {
    auto encodeDerInt = [](const std::vector<uint8_t>& raw32) {
        size_t first = 0;
        while (first + 1 < raw32.size() && raw32[first] == 0x00) ++first;
        std::vector<uint8_t> body(raw32.begin() + static_cast<std::ptrdiff_t>(first), raw32.end());
        if ((body[0] & 0x80u) != 0) body.insert(body.begin(), 0x00);
        std::vector<uint8_t> out = {0x02, static_cast<uint8_t>(body.size())};
        out.insert(out.end(), body.begin(), body.end());
        return out;
    };
    auto encodeDerSig = [&](const std::vector<uint8_t>& r32, const std::vector<uint8_t>& s32) {
        const std::vector<uint8_t> ir = encodeDerInt(r32);
        const std::vector<uint8_t> is = encodeDerInt(s32);
        std::vector<uint8_t> seq = {0x30, static_cast<uint8_t>(ir.size() + is.size())};
        seq.insert(seq.end(), ir.begin(), ir.end());
        seq.insert(seq.end(), is.begin(), is.end());
        return seq;
    };

    // 1. High-S podpis z RFC 6979 A.2.5 v DER (oba r i s maji MSB >= 0x80 -> 33B INTEGER s uvodni nulou).
    const std::vector<uint8_t> r_sample = fromHex("efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716");
    const std::vector<uint8_t> s_sample_high = fromHex("f7cb1c942d657c41d436c7a1b6e29f65f3e900dbb9aff4064dc4ab2f843acda8");
    const std::vector<uint8_t> der_sample = encodeDerSig(r_sample, s_sample_high);
    const auto parsed_sample = crypto::p256DerToRaw64LowS(der_sample);
    REQUIRE(parsed_sample.ok());
    CHECK(toHex(parsed_sample.value()) ==
          "efd48b2aacb6a8fd1140dd9cd45e81d69d2c877b56aaf991c34d0ea84eaf3716"
          "0834e36ad29a83bf2bc9385e491d6099c8fdf9d1ed67aa7ea5f51f93782857a9");

    // 2. Kratke kladne hodnoty r = 1, s = 2 (1B INTEGER -> doplneno zleva nulami na 32 B).
    std::vector<uint8_t> r_small(32, 0), s_small(32, 0);
    r_small[31] = 0x01;
    s_small[31] = 0x02;
    const std::vector<uint8_t> der_small = encodeDerSig(r_small, s_small);
    const auto parsed_small = crypto::p256DerToRaw64LowS(der_small);
    REQUIRE(parsed_small.ok());
    CHECK(parsed_small.value()[31] == 0x01);
    CHECK(parsed_small.value()[63] == 0x02);

    // 3. Trailing bajt za SEQUENCE -> Format.
    std::vector<uint8_t> trailing = der_sample;
    trailing.push_back(0x00);
    CHECK(crypto::p256DerToRaw64LowS(trailing).error().code == ErrorCode::Format);

    // 4. Overlong zero padding (0x02 0x02 0x00 0x01) -> Format.
    const std::vector<uint8_t> overlong = {0x30, 0x07, 0x02, 0x02, 0x00, 0x01, 0x02, 0x01, 0x02};
    CHECK(crypto::p256DerToRaw64LowS(overlong).error().code == ErrorCode::Format);

    // 5. Zaporne cislo (MSB = 1 bez uvodni 0x00) -> Format.
    const std::vector<uint8_t> negative = {0x30, 0x06, 0x02, 0x01, 0x80, 0x02, 0x01, 0x01};
    CHECK(crypto::p256DerToRaw64LowS(negative).error().code == ErrorCode::Format);

    // 6. Long-form delka (0x81 ...) -> Format.
    std::vector<uint8_t> long_len = {0x30, 0x81, der_sample[1]};
    long_len.insert(long_len.end(), der_sample.begin() + 2, der_sample.end());
    CHECK(crypto::p256DerToRaw64LowS(long_len).error().code == ErrorCode::Format);

    // 7. Spatny tag nebo nulovy skalar -> Format / VerificationFailed.
    const std::vector<uint8_t> zero_int = {0x30, 0x06, 0x02, 0x01, 0x00, 0x02, 0x01, 0x01};
    CHECK(crypto::p256DerToRaw64LowS(zero_int).error().code == ErrorCode::VerificationFailed);
    CHECK(crypto::p256DerToRaw64LowS({}).error().code == ErrorCode::Format);
}

TEST_CASE("p256Verify: prisne vynuceni Low-S (1 <= s <= n/2) odmitne kazde tvarne High-S dvojce (r, n - s)") {
    const std::vector<uint8_t> order = fromHex(kOrder);
    const std::vector<uint8_t> half_order_plus_one =
        fromHex("7fffffff800000007fffffffffffffffde737d56d38bcf4279dce5617e3192a9");

    const auto pair = crypto::p256GenerateKeyPair();
    REQUIRE(pair.ok());
    const std::vector<uint8_t> message = bytesOf("strict low-s verification test message");

    const auto low_s_sig = crypto::p256Sign(pair.value().private_key.view(), message);
    REQUIRE(low_s_sig.ok());
    CHECK(crypto::p256Verify(pair.value().public_key, message, low_s_sig.value()).ok());

    // Vypocitej tvarne High-S dvojce: high_s = (r, n - s) > n / 2.
    crypto::P256Signature malleable_high_s = low_s_sig.value();
    uint32_t borrow = 0;
    for (size_t i = 32; i-- > 0;) {
        const uint32_t diff =
            static_cast<uint32_t>(order[i]) - static_cast<uint32_t>(low_s_sig.value()[32 + i]) - borrow;
        malleable_high_s[32 + i] = static_cast<uint8_t>(diff & 0xFFu);
        borrow = (diff >> 8) & 1u;
    }
    CHECK(borrow == 0);
    CHECK(malleable_high_s != low_s_sig.value());

    // High-S dvojce neprojde p256Verify, ale po p256NormalizeLowS da zpet puvodni kanonicky podpis.
    const Status rejected = crypto::p256Verify(pair.value().public_key, message, malleable_high_s);
    CHECK_FALSE(rejected.ok());
    CHECK(rejected.code == ErrorCode::VerificationFailed);

    const auto recovered = crypto::p256NormalizeLowS(malleable_high_s);
    REQUIRE(recovered.ok());
    CHECK(recovered.value() == low_s_sig.value());
    CHECK(crypto::p256Verify(pair.value().public_key, message, recovered.value()).ok());

    // Hranice s = n/2 + 1 se okamzite odmitne s VerificationFailed.
    crypto::P256Signature boundary_high = low_s_sig.value();
    std::copy(half_order_plus_one.begin(), half_order_plus_one.end(), boundary_high.begin() + 32);
    CHECK(crypto::p256Verify(pair.value().public_key, message, boundary_high).code ==
          ErrorCode::VerificationFailed);
}
