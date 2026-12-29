// @component crypto-tests
// @purpose   Test sans-I/O strankoveho a chunkovaneho AEAD kodeku (crypto/aead_pages.h): HKDF podklice, AAD vazba, deterministicke nonce a nulovani pri chybe.
// @depends   crypto, core
#include <doctest.h>

#include "crypto_test_util.h"

#include <ithaca/core/result.h>
#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/aead_pages.h>
#include <ithaca/crypto/hash.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

using namespace ithaca;
using crypto_test::bytesOf;
using crypto_test::fromHex;
using crypto_test::toHex;

TEST_CASE("aead_pages: deriveAeadSubkey odpovida HKDF-SHA256 s nulovou soli a info = domain") {
    const std::vector<uint8_t> master(32, 0x42);
    const std::string domain = "test-db-page/2";
    const auto subkey = crypto::deriveAeadSubkey(master, domain);
    REQUIRE(subkey.ok());
    CHECK(subkey.value().size() == crypto::kAeadKeySize);

    const std::vector<uint8_t> info(domain.begin(), domain.end());
    const auto expected_empty_salt = crypto::hkdfSha256({}, master, info, 32);
    REQUIRE(expected_empty_salt.ok());
    const std::array<uint8_t, 32> zero_salt{};
    const auto expected_zero_salt = crypto::hkdfSha256(zero_salt, master, info, 32);
    REQUIRE(expected_zero_salt.ok());
    CHECK(toHex(subkey.value().view()) == toHex(expected_empty_salt.value().view()));
    CHECK(toHex(subkey.value().view()) == toHex(expected_zero_salt.value().view()));

    // Ruzne domeny musi dat ruzne klice.
    const auto other = crypto::deriveAeadSubkey(master, "test-blob/2");
    REQUIRE(other.ok());
    CHECK(toHex(subkey.value().view()) != toHex(other.value().view()));

    // Prazdne vstupy jsou chyba.
    CHECK(crypto::deriveAeadSubkey({}, domain).error().code == ErrorCode::InvalidArgument);
    CHECK(crypto::deriveAeadSubkey(master, "").error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("aead_pages: strankove AEAD roundtrip, presny format AAD a ochrana proti zamene") {
    const std::array<uint8_t, 32> key = {
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f,
        0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f,
    };
    const std::vector<uint8_t> page(4096, 0xA5);
    const std::string domain = "storage-db-page/2";
    const uint8_t role = 0x01;
    const uint64_t page_index = 0x0102030405060708ULL;

    for (const crypto::AeadAlgorithm alg : {crypto::AeadAlgorithm::Aes256Gcm, crypto::AeadAlgorithm::ChaCha20Poly1305}) {
        const auto sealed = crypto::sealAeadPage(key, domain, role, page_index, page, alg);
        REQUIRE(sealed.ok());
        CHECK(sealed.value().size() == page.size() + crypto::kAeadRecordOverhead);

        // Overeni presneho formatu [12 B nonce][ct][16 B tag] a AAD = domain || 0x00 || role || be64(page_index).
        std::vector<uint8_t> expected_aad(domain.begin(), domain.end());
        expected_aad.push_back(0x00);
        expected_aad.push_back(role);
        for (int shift = 56; shift >= 0; shift -= 8) {
            expected_aad.push_back(static_cast<uint8_t>((page_index >> shift) & 0xFFu));
        }
        const crypto::ByteView record = sealed.value();
        const auto direct = crypto::aeadOpen(alg, key, record.first(12), expected_aad, record.subspan(12));
        REQUIRE(direct.ok());
        CHECK(std::vector<uint8_t>(direct.value().view().begin(), direct.value().view().end()) == page);

        // Otevreni pres openAeadPageInto.
        std::vector<uint8_t> out(page.size(), 0xCC);
        REQUIRE(crypto::openAeadPageInto(key, domain, role, page_index, record, out, alg).ok());
        CHECK(out == page);

        // Zamena page_index, role, domain nebo klic -> VerificationFailed a vynulovani out.
        std::fill(out.begin(), out.end(), 0xEE);
        CHECK(crypto::openAeadPageInto(key, domain, role, page_index + 1, record, out, alg).code == ErrorCode::VerificationFailed);
        CHECK(out == std::vector<uint8_t>(page.size(), 0x00));

        std::fill(out.begin(), out.end(), 0xEE);
        CHECK(crypto::openAeadPageInto(key, domain, static_cast<uint8_t>(role + 1), page_index, record, out, alg).code ==
              ErrorCode::VerificationFailed);
        CHECK(out == std::vector<uint8_t>(page.size(), 0x00));

        std::fill(out.begin(), out.end(), 0xEE);
        CHECK(crypto::openAeadPageInto(key, "other-domain/2", role, page_index, record, out, alg).code ==
              ErrorCode::VerificationFailed);
        CHECK(out == std::vector<uint8_t>(page.size(), 0x00));

        std::vector<uint8_t> tampered = sealed.value();
        tampered[20] ^= 0x01;
        std::fill(out.begin(), out.end(), 0xEE);
        CHECK(crypto::openAeadPageInto(key, domain, role, page_index, tampered, out, alg).code == ErrorCode::VerificationFailed);
        CHECK(out == std::vector<uint8_t>(page.size(), 0x00));
    }

    // Neplatna velikost vystupu a kratky vstup -> InvalidArgument a vynulovani out.
    std::vector<uint8_t> out(16, 0xFF);
    const std::vector<uint8_t> short_rec(crypto::kAeadRecordOverhead - 1, 0x01);
    CHECK(crypto::openAeadPageInto(key, domain, role, 0, short_rec, out).code == ErrorCode::InvalidArgument);
    CHECK(out == std::vector<uint8_t>(16, 0x00));

    const auto empty_sealed = crypto::sealAeadPage(key, domain, role, 0, {});
    REQUIRE(empty_sealed.ok());
    CHECK(empty_sealed.value().size() == crypto::kAeadRecordOverhead);
    std::vector<uint8_t> empty_out;
    CHECK(crypto::openAeadPageInto(key, domain, role, 0, empty_sealed.value(), empty_out).ok());
}

TEST_CASE("aead_pages: deriveChunkNonce a chunkovane AEAD (nahodne i deterministicke nonce)") {
    const std::array<uint8_t, 12> base = {0xAA, 0xBB, 0xCC, 0xDD, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44};
    const auto n0 = crypto::deriveChunkNonce(base, 0);
    CHECK(n0 == base);
    const auto n1 = crypto::deriveChunkNonce(base, 1);
    CHECK(n1[0] == 0xAA);
    CHECK(n1[3] == 0xDD);
    CHECK(n1[11] == (0x44 ^ 0x01));
    const auto n_big = crypto::deriveChunkNonce(base, 0x0102030405060708ULL);
    CHECK(n_big == std::array<uint8_t, 12>{0xAA, 0xBB, 0xCC, 0xDD, 0x01, 0x02, 0x03, 0x04,
                                           0x11 ^ 0x05, 0x22 ^ 0x06, 0x33 ^ 0x07, 0x44 ^ 0x08});

    const std::array<uint8_t, 32> key{};
    const std::vector<uint8_t> ctx = bytesOf("blob-id-1234");
    const std::vector<uint8_t> plain = bytesOf("chunk payload data");

    // Varianta 1: nahodny nonce v zaznamu.
    const auto sealed = crypto::sealAeadChunk(key, "blob-chunk/1", ctx, 7, false, plain);
    REQUIRE(sealed.ok());
    CHECK(sealed.value().size() == plain.size() + crypto::kAeadRecordOverhead);

    const auto opened = crypto::openAeadChunk(key, "blob-chunk/1", ctx, 7, false, sealed.value());
    REQUIRE(opened.ok());
    CHECK(std::vector<uint8_t>(opened.value().view().begin(), opened.value().view().end()) == plain);

    // Zamena is_final, chunk_index, context_id -> VerificationFailed.
    CHECK(crypto::openAeadChunk(key, "blob-chunk/1", ctx, 7, true, sealed.value()).error().code ==
          ErrorCode::VerificationFailed);
    CHECK(crypto::openAeadChunk(key, "blob-chunk/1", ctx, 8, false, sealed.value()).error().code ==
          ErrorCode::VerificationFailed);
    CHECK(crypto::openAeadChunk(key, "blob-chunk/1", bytesOf("other-id"), 7, false, sealed.value()).error().code ==
          ErrorCode::VerificationFailed);

    // Varianta 2: externi deterministicky nonce (vystup jen [ct][16 B tag]).
    const auto nonce = crypto::deriveChunkNonce(base, 42);
    const auto det_sealed = crypto::sealAeadChunkWithNonce(key, nonce, "backup/1", ctx, 42, true, plain);
    REQUIRE(det_sealed.ok());
    CHECK(det_sealed.value().size() == plain.size() + crypto::kAeadTagSize);

    const auto det_opened = crypto::openAeadChunkWithNonce(key, nonce, "backup/1", ctx, 42, true, det_sealed.value());
    REQUIRE(det_opened.ok());
    CHECK(std::vector<uint8_t>(det_opened.value().view().begin(), det_opened.value().view().end()) == plain);
    CHECK(crypto::openAeadChunkWithNonce(key, nonce, "backup/1", ctx, 42, false, det_sealed.value()).error().code ==
          ErrorCode::VerificationFailed);

    // Spatna delka nonce / klice -> InvalidArgument.
    const std::array<uint8_t, 8> bad_nonce{};
    CHECK(crypto::sealAeadChunkWithNonce(key, bad_nonce, "backup/1", ctx, 0, true, plain).error().code ==
          ErrorCode::InvalidArgument);
    CHECK(crypto::openAeadChunkWithNonce(key, bad_nonce, "backup/1", ctx, 0, true, det_sealed.value()).error().code ==
          ErrorCode::InvalidArgument);
}
