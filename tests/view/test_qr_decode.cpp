// @component view-tests
// @purpose   Test dekoderu QR: nezavisle matice (vsechny ECC, rezimy, masky, verze 1..20), oprava chyb, cizi a poskozeny vstup, snimek kamery.
// @depends   view, core
#include <doctest.h>

#include "qr_decode_fixtures.h"

#include <ithaca/core/result.h>
#include <ithaca/view/qr_code.h>
#include <ithaca/view/qr_decode.h>

#include <cmath>
#include <cstdint>
#include <ostream>   // MSVC: vypis std::string v CHECK potrebuje uplny std::ostream
#include <random>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::view;

namespace {

std::vector<uint8_t> modulesOf(const qr_fixtures::Case& c, int& size) {
    size = 17 + 4 * c.version;
    std::vector<uint8_t> modules(static_cast<size_t>(size) * static_cast<size_t>(size));
    for (size_t i = 0; i < modules.size(); ++i) modules[i] = c.rows[i] == '1' ? 1u : 0u;
    return modules;
}

// RGBA snimek: matice s tichou zonou, `scale` px na modul, svetle pozadi.
std::vector<uint8_t> renderRgba(const std::vector<uint8_t>& modules, int size, int scale, int& side) {
    const int quiet = 4;
    side = (size + 2 * quiet) * scale;
    std::vector<uint8_t> rgba(static_cast<size_t>(side) * static_cast<size_t>(side) * 4u, 235u);
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            const int mx = x / scale - quiet;
            const int my = y / scale - quiet;
            const bool dark = mx >= 0 && my >= 0 && mx < size && my < size && modules[static_cast<size_t>(my * size + mx)] != 0;
            uint8_t* px = &rgba[(static_cast<size_t>(y) * static_cast<size_t>(side) + static_cast<size_t>(x)) * 4u];
            px[0] = px[1] = px[2] = dark ? 25u : 235u;
            px[3] = 255u;
        }
    }
    return rgba;
}

}  // namespace

TEST_CASE("qr_decode: nezavisle matice (segno) - vsechny ECC L/M/Q/H, rezimy, masky a verze 1..20") {
    for (const qr_fixtures::Case& c : qr_fixtures::kCases) {
        CAPTURE(c.version);
        CAPTURE(c.ecc);
        CAPTURE(c.mask);
        CAPTURE(std::string(c.mode));
        int                        size = 0;
        const std::vector<uint8_t> modules = modulesOf(c, size);
        const Result<std::string>  decoded = decodeQrModules(modules.data(), size);
        REQUIRE(decoded.ok());
        CHECK(decoded.value() == c.payload);
    }
}

TEST_CASE("qr_decode: Reed-Solomon opravi poskozene moduly (ECC H, verze 5), prilis mnoho chyb = VerificationFailed nebo Format") {
    const qr_fixtures::Case* h5 = nullptr;
    for (const qr_fixtures::Case& c : qr_fixtures::kCases) {
        if (c.version == 5 && c.ecc == 'H') h5 = &c;
    }
    REQUIRE(h5 != nullptr);
    int                  size = 0;
    std::vector<uint8_t> modules = modulesOf(*h5, size);
    // Par prevracenych modulu v datove oblasti (vpravo dole, mimo findery).
    for (int i = 0; i < 6; ++i) modules[static_cast<size_t>((size - 1 - i) * size + (size - 1 - (i % 3)))] ^= 1u;
    const Result<std::string> repaired = decodeQrModules(modules.data(), size);
    REQUIRE(repaired.ok());
    CHECK(repaired.value() == h5->payload);

    // Polovina datove oblasti prevracena: nesmi vratit cizi text.
    for (int y = 10; y < size; ++y) {
        for (int x = 10; x < size; ++x) modules[static_cast<size_t>(y * size + x)] ^= 1u;
    }
    const Result<std::string> broken = decodeQrModules(modules.data(), size);
    CHECK_FALSE(broken.ok());
}

TEST_CASE("qr_decode: chybne rozmery a ukazatele jsou InvalidArgument") {
    std::vector<uint8_t> buffer(200u * 200u * 4u, 255u);
    CHECK(decodeQrModules(nullptr, 21).error().code == ErrorCode::InvalidArgument);
    for (int size : {0, 20, 22, 99, 101, -21}) {
        CAPTURE(size);
        CHECK(decodeQrModules(buffer.data(), size).error().code == ErrorCode::InvalidArgument);
    }
    CHECK(decodeQrImageRgba(nullptr, 100, 100).error().code == ErrorCode::InvalidArgument);
    CHECK(decodeQrImageRgba(buffer.data(), 20, 100).error().code == ErrorCode::InvalidArgument);
    CHECK(decodeQrImageRgba(buffer.data(), 100, 100, 399).error().code == ErrorCode::InvalidArgument);
    CHECK(decodeQrImageRgba(buffer.data(), kQrMaxImageSide + 1, 100).error().code == ErrorCode::InvalidArgument);
    CHECK(decodeQrImageRgba(buffer.data(), 100, 1 << 30).error().code == ErrorCode::InvalidArgument);
    CHECK(decodeQrImageGrayscale(buffer.data(), 100, 100, 99).error().code == ErrorCode::InvalidArgument);
    QrMatrix malformed;
    malformed.size = 21;
    malformed.modules.assign(10, 0);
    CHECK(decodeQrMatrix(malformed).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("qr_decode: prazdny, nahodny a sachovnicovy obraz = chyba, nikdy pad") {
    std::vector<uint8_t> blank(300u * 300u, 255u);
    CHECK(decodeQrImageGrayscale(blank.data(), 300, 300).error().code == ErrorCode::NotFound);

    std::mt19937         rng(1234);
    std::vector<uint8_t> noise(300u * 300u);
    for (int round = 0; round < 5; ++round) {
        for (uint8_t& v : noise) v = static_cast<uint8_t>(rng());
        CHECK_FALSE(decodeQrImageGrayscale(noise.data(), 300, 300).ok());
    }
    // Sachovnice 7 px: mnoho falesnych kandidatu finderu.
    std::vector<uint8_t> board(512u * 512u);
    for (int y = 0; y < 512; ++y) {
        for (int x = 0; x < 512; ++x) board[static_cast<size_t>(y * 512 + x)] = ((x / 7 + y / 7) % 2) != 0 ? 0u : 255u;
    }
    CHECK_FALSE(decodeQrImageGrayscale(board.data(), 512, 512).ok());
}

TEST_CASE("qr_decode: nahodne a mutovane matice vsech verzi vraci chybu nebo text, nikdy pad (ASan/UBSan)") {
    std::mt19937 rng(99);
    for (int version = 1; version <= 20; ++version) {
        const int            size = 17 + 4 * version;
        std::vector<uint8_t> modules(static_cast<size_t>(size) * static_cast<size_t>(size));
        for (int round = 0; round < 20; ++round) {
            for (uint8_t& v : modules) v = static_cast<uint8_t>(rng() & 1u);
            const Result<std::string> result = decodeQrModules(modules.data(), size);
            if (!result.ok()) CHECK(result.error().code != ErrorCode::Internal);
        }
    }
    for (const qr_fixtures::Case& c : qr_fixtures::kCases) {
        int                  size = 0;
        std::vector<uint8_t> modules = modulesOf(c, size);
        for (int round = 0; round < 30; ++round) {
            std::vector<uint8_t> mutated = modules;
            const int            flips = 1 + static_cast<int>(rng() % 60u);
            for (int i = 0; i < flips; ++i) mutated[rng() % mutated.size()] ^= 1u;
            const Result<std::string> result = decodeQrModules(mutated.data(), size);
            if (!result.ok()) CHECK(result.error().code != ErrorCode::Internal);
        }
    }
}

TEST_CASE("qr_decode: text chyby neobsahuje dekodovana data (tajemstvi TOTP)") {
    const qr_fixtures::Case& otp = qr_fixtures::kCases[0];
    int                      size = 0;
    std::vector<uint8_t>     modules = modulesOf(otp, size);
    std::mt19937             rng(5);
    for (int round = 0; round < 200; ++round) {
        std::vector<uint8_t> mutated = modules;
        for (int i = 0; i < 40; ++i) mutated[rng() % mutated.size()] ^= 1u;
        const Result<std::string> result = decodeQrModules(mutated.data(), size);
        if (!result.ok()) CHECK(result.error().message.find("JBSWY3DP") == std::string::npos);
    }
}

TEST_CASE("qr_decode: snimek RGBA (vlastni koder i segno) se precte, i s krokem radku vetsim nez sirka") {
    const Result<QrMatrix> encoded = encodeQrCode("otpauth://totp/Example:bob?secret=GEZDGNBVGY3TQOJQ&issuer=Example", QrEcc::Medium);
    REQUIRE(encoded.ok());
    int                        side = 0;
    const std::vector<uint8_t> rgba = renderRgba(encoded.value().modules, encoded.value().size, 6, side);
    const Result<std::string>  own = decodeQrImageRgba(rgba.data(), side, side);
    REQUIRE(own.ok());
    CHECK(own.value() == "otpauth://totp/Example:bob?secret=GEZDGNBVGY3TQOJQ&issuer=Example");

    const qr_fixtures::Case& otp_h = qr_fixtures::kCases[1];
    int                      size = 0;
    const std::vector<uint8_t> modules = modulesOf(otp_h, size);
    const std::vector<uint8_t> image = renderRgba(modules, size, 5, side);
    // Stejny obraz v bufferu s 16 bajty vyplne na konci kazdeho radku.
    const size_t         stride = static_cast<size_t>(side) * 4u + 16u;
    std::vector<uint8_t> padded(stride * static_cast<size_t>(side), 0u);
    for (int y = 0; y < side; ++y) {
        std::copy_n(&image[static_cast<size_t>(y) * static_cast<size_t>(side) * 4u], static_cast<size_t>(side) * 4u, &padded[static_cast<size_t>(y) * stride]);
    }
    const Result<std::string> decoded = decodeQrImageRgba(padded.data(), side, side, static_cast<int>(stride));
    REQUIRE(decoded.ok());
    CHECK(decoded.value() == otp_h.payload);
}

TEST_CASE("qr_decode: nakloneny snimek s nerovnomernym osvetlenim (z WIP testu)") {
    const std::string      uri = "otpauth://totp/Gateway%20example.test:admin%40example.test?secret=JBSWY3DPEHPK3PXP&issuer=example.test&digits=6&period=30";
    const Result<QrMatrix> enc = encodeQrCode(uri, QrEcc::Medium);
    REQUIRE(enc.ok());
    const int            w = 420;
    const int            h = 420;
    std::vector<uint8_t> rgba(static_cast<size_t>(w * h * 4), 238u);
    const QrMatrix&      qr = enc.value();
    const double         quiet = 4.0;
    const double         total = static_cast<double>(qr.size) + 2.0 * quiet;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const double nx = (static_cast<double>(x) - 50.0) / 315.0;
            const double ny = (static_cast<double>(y) - 48.0) / (310.0 + 0.06 * (x - 210));
            const int    mx = static_cast<int>(std::floor(nx * total - quiet));
            const int    my = static_cast<int>(std::floor(ny * total - quiet));
            const bool   dark = mx >= 0 && mx < qr.size && my >= 0 && my < qr.size && qr.module(mx, my);
            const int    bias = (x + y) / 28;
            const auto   lum = static_cast<uint8_t>(dark ? 20 + bias : std::min(238, 210 + bias));
            uint8_t*     px = &rgba[static_cast<size_t>((y * w + x) * 4)];
            px[0] = px[1] = px[2] = lum;
            px[3] = 255u;
        }
    }
    const Result<std::string> decoded = decodeQrImageRgba(rgba.data(), w, h);
    REQUIRE(decoded.ok());
    CHECK(decoded.value() == uri);
}
