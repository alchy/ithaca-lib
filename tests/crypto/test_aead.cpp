// @component crypto-tests
// @purpose   Test AEAD: ChaCha20-Poly1305 (RFC 8439), AES-256-GCM (vektory NIST / McGrew-Viega), pozmenena data.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/aead.h>

#include "crypto_test_util.h"

#include <atomic>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace ithaca;
using crypto::AeadAlgorithm;
using crypto_test::bytesOf;
using crypto_test::fromHex;
using crypto_test::repeated;
using crypto_test::toHex;

namespace {

// Jeden znamy vektor: seal musi dat presne ocekavane bajty a open je musi vratit zpet.
void checkVector(AeadAlgorithm algorithm, const std::vector<uint8_t>& key, const std::vector<uint8_t>& nonce,
                 const std::vector<uint8_t>& associated_data, const std::vector<uint8_t>& plaintext,
                 const std::string& expected_ciphertext_and_tag) {
    const auto sealed = crypto::aeadSeal(algorithm, key, nonce, associated_data, plaintext);
    REQUIRE(sealed.ok());
    CHECK(toHex(sealed.value()) == expected_ciphertext_and_tag);

    const auto opened = crypto::aeadOpen(algorithm, key, nonce, associated_data, sealed.value());
    REQUIRE(opened.ok());
    CHECK(toHex(opened.value().view()) == toHex(plaintext));
}

}  // namespace

TEST_CASE("ChaCha20-Poly1305: RFC 8439, kap. 2.8.2") {
    const std::vector<uint8_t> key = fromHex("808182838485868788898a8b8c8d8e8f909192939495969798999a9b9c9d9e9f");
    const std::vector<uint8_t> nonce = fromHex("070000004041424344454647");
    const std::vector<uint8_t> associated_data = fromHex("50515253c0c1c2c3c4c5c6c7");
    const std::vector<uint8_t> plaintext = bytesOf(
        "Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the future, "
        "sunscreen would be it.");
    checkVector(AeadAlgorithm::ChaCha20Poly1305, key, nonce, associated_data, plaintext,
                "d31a8d34648e60db7b86afbc53ef7ec2a4aded51296e08fea9e2b5a736ee62d6"
                "3dbea45e8ca9671282fafb69da92728b1a71de0a9e060b2905d6a5b67ecd3b36"
                "92ddbd7f2d778b8c9803aee328091b58fab324e4fad675945585808b4831d7bc"
                "3ff4def08e4b7a9de576d26586cec64b6116"
                "1ae10b594f09e26a7e902ecbd0600691");
}

TEST_CASE("AES-256-GCM: vektory ze specifikace GCM (pripady 13, 14 a 16)") {
    const std::vector<uint8_t> zero_key = repeated(0x00, 32);
    const std::vector<uint8_t> zero_nonce = repeated(0x00, 12);
    // 13: prazdny text, jen znacka.
    checkVector(AeadAlgorithm::Aes256Gcm, zero_key, zero_nonce, {}, {}, "530f8afbc74536b9a963b4f1c4cb738b");
    // 14: jeden nulovy blok.
    checkVector(AeadAlgorithm::Aes256Gcm, zero_key, zero_nonce, {}, repeated(0x00, 16),
                "cea7403d4d606b6e074ec5d3baf39d18"
                "d0d1c8a799996bf0265b98b5d48ab919");
    // 16: text 60 bajtu a pridruzena data.
    checkVector(AeadAlgorithm::Aes256Gcm,
                fromHex("feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308"),
                fromHex("cafebabefacedbaddecaf888"),
                fromHex("feedfacedeadbeeffeedfacedeadbeefabaddad2"),
                fromHex("d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
                        "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39"),
                "522dc1f099567d07f47f37a32a84427d643a8cdcbfe5c0c97598a2bd2555d1aa"
                "8cb08e48590dbb3da7b08b1056828838c5f61e6393ba7a0abcc9f662"
                "76fc6ece0f4e1768cddf8853bb2d551b");
}

TEST_CASE("AEAD: pozmeneny sifrovy text, znacka, pridruzena data, nonce nebo klic = VerificationFailed") {
    for (const AeadAlgorithm algorithm : {AeadAlgorithm::ChaCha20Poly1305, AeadAlgorithm::Aes256Gcm}) {
        const std::vector<uint8_t> key = repeated(0x11, 32);
        const std::vector<uint8_t> nonce = repeated(0x22, 12);
        const std::vector<uint8_t> associated_data = bytesOf("header");
        const std::vector<uint8_t> plaintext = bytesOf("secret message");

        const auto sealed = crypto::aeadSeal(algorithm, key, nonce, associated_data, plaintext);
        REQUIRE(sealed.ok());
        REQUIRE(sealed.value().size() == plaintext.size() + crypto::kAeadTagSize);
        REQUIRE(crypto::aeadOpen(algorithm, key, nonce, associated_data, sealed.value()).ok());

        // Kazdy jednotlivy bajt vystupu (sifrovy text i znacka) je chraneny.
        for (size_t i = 0; i < sealed.value().size(); ++i) {
            std::vector<uint8_t> tampered = sealed.value();
            tampered[i] ^= 0x01;
            const auto opened = crypto::aeadOpen(algorithm, key, nonce, associated_data, tampered);
            REQUIRE_FALSE(opened.ok());
            CHECK(opened.error().code == ErrorCode::VerificationFailed);
        }

        CHECK(crypto::aeadOpen(algorithm, key, nonce, bytesOf("headeR"), sealed.value()).error().code ==
              ErrorCode::VerificationFailed);
        CHECK(crypto::aeadOpen(algorithm, key, nonce, {}, sealed.value()).error().code ==
              ErrorCode::VerificationFailed);
        CHECK(crypto::aeadOpen(algorithm, key, repeated(0x23, 12), associated_data, sealed.value()).error().code ==
              ErrorCode::VerificationFailed);
        CHECK(crypto::aeadOpen(algorithm, repeated(0x12, 32), nonce, associated_data, sealed.value()).error().code ==
              ErrorCode::VerificationFailed);

        // Useknuty vstup (chybi konec znacky).
        std::vector<uint8_t> truncated = sealed.value();
        truncated.pop_back();
        CHECK(crypto::aeadOpen(algorithm, key, nonce, associated_data, truncated).error().code ==
              ErrorCode::VerificationFailed);
    }
}

TEST_CASE("AEAD: sifrovy text jednoho algoritmu druhy algoritmus neotevre") {
    const std::vector<uint8_t> key = repeated(0x11, 32);
    const std::vector<uint8_t> nonce = repeated(0x22, 12);
    const auto sealed = crypto::aeadSeal(AeadAlgorithm::ChaCha20Poly1305, key, nonce, {}, bytesOf("text"));
    REQUIRE(sealed.ok());
    CHECK(crypto::aeadOpen(AeadAlgorithm::Aes256Gcm, key, nonce, {}, sealed.value()).error().code ==
          ErrorCode::VerificationFailed);
}

TEST_CASE("AEAD: kratke a spatne dlouhe vstupy hlasi InvalidArgument") {
    const std::vector<uint8_t> key = repeated(0x11, 32);
    const std::vector<uint8_t> nonce = repeated(0x22, 12);
    for (const AeadAlgorithm algorithm : {AeadAlgorithm::ChaCha20Poly1305, AeadAlgorithm::Aes256Gcm}) {
        CHECK(crypto::aeadSeal(algorithm, repeated(0x11, 16), nonce, {}, {}).error().code == ErrorCode::InvalidArgument);
        CHECK(crypto::aeadSeal(algorithm, repeated(0x11, 33), nonce, {}, {}).error().code == ErrorCode::InvalidArgument);
        CHECK(crypto::aeadSeal(algorithm, key, repeated(0x22, 8), {}, {}).error().code == ErrorCode::InvalidArgument);
        CHECK(crypto::aeadSeal(algorithm, key, {}, {}, {}).error().code == ErrorCode::InvalidArgument);

        CHECK(crypto::aeadOpen(algorithm, key, nonce, {}, {}).error().code == ErrorCode::InvalidArgument);
        CHECK(crypto::aeadOpen(algorithm, key, nonce, {}, repeated(0x00, 15)).error().code == ErrorCode::InvalidArgument);
        CHECK(crypto::aeadOpen(algorithm, repeated(0x11, 31), nonce, {}, repeated(0x00, 16)).error().code ==
              ErrorCode::InvalidArgument);
        CHECK(crypto::aeadOpen(algorithm, key, repeated(0x22, 13), {}, repeated(0x00, 16)).error().code ==
              ErrorCode::InvalidArgument);
    }
}

TEST_CASE("AEAD: prazdny text s pridruzenymi daty (jen overeni)") {
    const std::vector<uint8_t> key = repeated(0x11, 32);
    const std::vector<uint8_t> nonce = repeated(0x22, 12);
    for (const AeadAlgorithm algorithm : {AeadAlgorithm::ChaCha20Poly1305, AeadAlgorithm::Aes256Gcm}) {
        const auto sealed = crypto::aeadSeal(algorithm, key, nonce, bytesOf("only authenticated"), {});
        REQUIRE(sealed.ok());
        CHECK(sealed.value().size() == crypto::kAeadTagSize);
        const auto opened = crypto::aeadOpen(algorithm, key, nonce, bytesOf("only authenticated"), sealed.value());
        REQUIRE(opened.ok());
        CHECK(opened.value().empty());
    }
}

TEST_CASE("AeadCipher: predem rozvrzeny klic a soubezny beh bez globalniho zamku PSA (L-06)") {
    for (const AeadAlgorithm algorithm : {AeadAlgorithm::ChaCha20Poly1305, AeadAlgorithm::Aes256Gcm}) {
        const std::vector<uint8_t> key = repeated(0x42, 32);
        auto cipher = crypto::AeadCipher::create(algorithm, key);
        REQUIRE(cipher.ok());
        CHECK(cipher.value().algorithm() == algorithm);

        for (uint8_t seq = 0; seq < 8; ++seq) {
            std::vector<uint8_t> nonce = repeated(0x00, 12);
            nonce[11] = seq;
            const std::vector<uint8_t> aad = {0xAA, seq};
            const std::vector<uint8_t> msg = bytesOf("packet-" + std::to_string(seq));

            const auto ct = cipher.value().seal(nonce, aad, msg);
            REQUIRE(ct.ok());
            const auto ref_ct = crypto::aeadSeal(algorithm, key, nonce, aad, msg);
            REQUIRE(ref_ct.ok());
            CHECK(ct.value() == ref_ct.value());

            const auto pt = cipher.value().open(nonce, aad, ct.value());
            REQUIRE(pt.ok());
            CHECK(toHex(pt.value().view()) == toHex(msg));
        }

        // Presun zneplatni puvodni objekt.
        crypto::AeadCipher moved = std::move(cipher.value());
        CHECK(cipher.value().seal(repeated(0x01, 12), {}, {}).error().code == ErrorCode::InvalidArgument);
        CHECK(moved.seal(repeated(0x01, 12), {}, bytesOf("ok")).ok());
    }

    // Soubezne sifrovani a desifrovani z vice vlaken (AES-256-GCM i ChaCha20-Poly1305 paralelne).
    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&, t]() {
            const AeadAlgorithm alg = (t % 2 == 0) ? AeadAlgorithm::Aes256Gcm : AeadAlgorithm::ChaCha20Poly1305;
            const std::vector<uint8_t> key = repeated(static_cast<uint8_t>(0x10 + t), 32);
            auto session = crypto::AeadCipher::create(alg, key);
            if (!session.ok()) {
                ++failures;
                return;
            }
            for (int i = 0; i < 64; ++i) {
                std::vector<uint8_t> nonce = repeated(0, 12);
                nonce[0] = static_cast<uint8_t>(t);
                nonce[11] = static_cast<uint8_t>(i);
                const std::vector<uint8_t> msg = repeated(static_cast<uint8_t>(i), 256);
                const auto ct = session.value().seal(nonce, nonce, msg);
                if (!ct.ok()) {
                    ++failures;
                    return;
                }
                const auto pt = crypto::aeadOpen(alg, key, nonce, nonce, ct.value());
                if (!pt.ok() || !crypto::constantTimeEqual(pt.value().view(), msg)) {
                    ++failures;
                    return;
                }
            }
        });
    }
    for (auto& th : threads) th.join();
    CHECK(failures.load() == 0);
}
