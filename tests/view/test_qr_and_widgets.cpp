// @component view-tests
// @purpose   Unit testy ISO/IEC 18004 QR koderu (findery, timing, format/version BCH, Reed-Solomon syndromy, limity az ~800 B), vykresleni QR, DiagnosticBanner a StepHeader.
// @depends   testkit, view
#include <doctest.h>

#include <ithaca/testkit/probe_canvas.h>
#include <ithaca/testkit/recording_ui.h>
#include <ithaca/view/qr_code.h>
#include <ithaca/view/qr_decode.h>
#include <ithaca/view/widgets_ext.h>

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::view;

namespace {

// Overi 7x7 finder pattern se separatorem na levem hornim rohu (ox, oy).
void checkFinderAt(const QrMatrix& qr, int ox, int oy) {
    for (int dy = -1; dy <= 7; ++dy) {
        for (int dx = -1; dx <= 7; ++dx) {
            const int x = ox + dx;
            const int y = oy + dy;
            if (x < 0 || y < 0 || x >= qr.size || y >= qr.size) continue;
            if (dx == -1 || dx == 7 || dy == -1 || dy == 7) {
                // Bily separator kolem finderu.
                CHECK_FALSE(qr.module(x, y));
            } else {
                const int dist = std::max(std::abs(dx - 3), std::abs(dy - 3));
                const bool expected_dark = (dist != 2);
                CHECK(qr.module(x, y) == expected_dark);
            }
        }
    }
}

// Precte 15 bitu Format Information z obou kopii v matici.
void readFormatCopies(const QrMatrix& qr, uint32_t& copy1, uint32_t& copy2) {
    copy1 = 0;
    copy2 = 0;
    auto set_bit = [](uint32_t& target, int bit, bool on) {
        if (on) target |= (1u << bit);
    };
    for (int i = 0; i <= 5; ++i) set_bit(copy1, i, qr.module(8, i));
    set_bit(copy1, 6, qr.module(8, 7));
    set_bit(copy1, 7, qr.module(8, 8));
    set_bit(copy1, 8, qr.module(7, 8));
    for (int i = 9; i < 15; ++i) set_bit(copy1, i, qr.module(14 - i, 8));

    for (int i = 0; i < 8; ++i) set_bit(copy2, i, qr.module(qr.size - 1 - i, 8));
    for (int i = 8; i < 15; ++i) set_bit(copy2, i, qr.module(8, qr.size - 15 + i));
}

}  // namespace

TEST_CASE("qr_code: finder patterny, timing patterny, dark module a format info BCH") {
    const Result<QrMatrix> res = encodeQrCode("https://example.org/pair?code=123456", QrEcc::Medium);
    REQUIRE_MESSAGE(res.ok(), errorText(res.error()));
    const QrMatrix& qr = res.value();

    CHECK(qr.version == 3);
    CHECK(qr.size == 29);
    CHECK(qr.mask >= 0);
    CHECK(qr.mask <= 7);
    CHECK(qr.ecc == QrEcc::Medium);

    // 3 finder patterny + bile separatory.
    checkFinderAt(qr, 0, 0);
    checkFinderAt(qr, qr.size - 7, 0);
    checkFinderAt(qr, 0, qr.size - 7);

    // Timing patterny mezi separatory (8 .. size - 9).
    for (int i = 8; i <= qr.size - 9; ++i) {
        const bool expected = (i % 2 == 0);
        CHECK(qr.module(i, 6) == expected);
        CHECK(qr.module(6, i) == expected);
    }

    // Dark module na (8, 4*V + 9) == (8, size - 8).
    CHECK(qr.module(8, qr.size - 8));

    // Obe kopie 15bitove Format Information se shodou BCH(15, 5).
    uint32_t fmt1 = 0;
    uint32_t fmt2 = 0;
    readFormatCopies(qr, fmt1, fmt2);
    CHECK(fmt1 == fmt2);
    const uint32_t unmasked = fmt1 ^ 0x5412u;
    const uint32_t data5 = (unmasked >> 10) & 0x1Fu;
    // Level M ma format ECC bity 00, dolni 3 bity jsou cislo masky.
    CHECK((data5 >> 3) == 0u);
    CHECK(static_cast<int>(data5 & 0x7u) == qr.mask);

    // Kontrola delitelnosti BCH polynomem 0x537.
    uint32_t rem = unmasked;
    for (int b = 14; b >= 10; --b) {
        if ((rem >> b) & 1u) rem ^= (0x537u << (b - 10));
    }
    CHECK(rem == 0u);
}

TEST_CASE("qr_code: odmaskovani bitu, Reed-Solomon syndromy == 0 a dekodovani Byte mode payloadu") {
    const std::string original = "ITHACA-QR-2026";   // 14 B -> vejde se presne do Verze 1 Medium!
    const Result<QrMatrix> res = encodeQrCode(original, QrEcc::Medium);
    REQUIRE(res.ok());
    const QrMatrix& qr = res.value();
    REQUIRE(qr.version == 1);
    REQUIRE(qr.size == 21);

    // Zrekonstruujeme masku funkcnich modulu verze 1 a vycteme 26 kodovych slov z matice.
    detail::QrBuilder fn(1, QrEcc::Medium);
    fn.drawFunctionPatterns();

    std::vector<uint8_t> extracted(26, 0);
    size_t bit_idx = 0;
    bool upward = true;
    for (int right = qr.size - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < qr.size; ++vert) {
            const int y = upward ? (qr.size - 1 - vert) : vert;
            for (int j = 0; j < 2; ++j) {
                const int x = right - j;
                const size_t idx = static_cast<size_t>(y * qr.size + x);
                if (fn.is_function[idx] != 0) continue;
                bool dark = qr.module(x, y);
                bool invert = false;
                switch (qr.mask) {
                    case 0: invert = (x + y) % 2 == 0; break;
                    case 1: invert = y % 2 == 0; break;
                    case 2: invert = x % 3 == 0; break;
                    case 3: invert = (x + y) % 3 == 0; break;
                    case 4: invert = (y / 2 + x / 3) % 2 == 0; break;
                    case 5: invert = (x * y) % 2 + (x * y) % 3 == 0; break;
                    case 6: invert = ((x * y) % 2 + (x * y) % 3) % 2 == 0; break;
                    case 7: invert = ((x + y) % 2 + (x * y) % 3) % 2 == 0; break;
                }
                if (invert) dark = !dark;
                if (dark && bit_idx < extracted.size() * 8) {
                    extracted[bit_idx >> 3] |= static_cast<uint8_t>(1u << (7 - (bit_idx & 7)));
                }
                ++bit_idx;
            }
        }
        upward = !upward;
    }
    CHECK(bit_idx == 26 * 8);

    // Overeni Reed-Solomon: vsech 10 syndromu v korenech alpha^0 .. alpha^9 musi byt 0!
    uint8_t root = 1;
    for (int s = 0; s < 10; ++s) {
        uint8_t syndrome = 0;
        for (uint8_t cw : extracted) {
            syndrome = detail::qrGfMul(syndrome, root) ^ cw;
        }
        CHECK(syndrome == 0u);
        root = detail::qrGfMul(root, 0x02);
    }

    // Dekodovani Byte mode bitoveho proudu: 4 bity mode (0100), 8 bitu delka (14), 14 bajtu textu.
    auto read_bits = [&](size_t start_bit, int count) {
        uint32_t v = 0;
        for (int i = 0; i < count; ++i) {
            const size_t b = start_bit + static_cast<size_t>(i);
            const uint32_t bit = (extracted[b >> 3] >> (7 - (b & 7))) & 1u;
            v = (v << 1) | bit;
        }
        return v;
    };
    CHECK(read_bits(0, 4) == 0x4u);
    const uint32_t len = read_bits(4, 8);
    REQUIRE(len == original.size());
    std::string decoded;
    for (size_t i = 0; i < len; ++i) {
        decoded.push_back(static_cast<char>(read_bits(12 + i * 8, 8)));
    }
    CHECK(decoded == original);
}

TEST_CASE("qr_code: version info BCH pro verze >= 7, delkove limity az ~800 B a determinismus") {
    // Prazdny vstup je chyba.
    CHECK(encodeQrCode("").error().code == ErrorCode::InvalidArgument);

    // Verze 7 (110 bajtu v Medium -> V7, 45x45, version info = 0x07C94 dle ISO Table D.1).
    const std::string payload_v7(115, 'A');
    const Result<QrMatrix> v7 = encodeQrCode(payload_v7, QrEcc::Medium);
    REQUIRE(v7.ok());
    CHECK(v7.value().version == 7);
    CHECK(v7.value().size == 45);
    uint32_t ver_top_right = 0;
    uint32_t ver_bottom_left = 0;
    for (int i = 0; i < 18; ++i) {
        const int a = v7.value().size - 11 + (i % 3);
        const int b = i / 3;
        if (v7.value().module(a, b)) ver_top_right |= (1u << i);
        if (v7.value().module(b, a)) ver_bottom_left |= (1u << i);
    }
    CHECK(ver_top_right == 0x07C94u);
    CHECK(ver_bottom_left == 0x07C94u);

    // Strop Medium ve verzi 20 je 666 B; 667 B v Medium selze, ale v Auto automaticky prepne na Low (az 858 B).
    const std::string payload_666(666, 'M');
    const Result<QrMatrix> qr_666 = encodeQrCode(payload_666, QrEcc::Auto);
    REQUIRE(qr_666.ok());
    CHECK(qr_666.value().version == 20);
    CHECK(qr_666.value().ecc == QrEcc::Medium);

    const std::string payload_800(800, 'L');
    CHECK(encodeQrCode(payload_800, QrEcc::Medium).error().code == ErrorCode::InvalidArgument);
    const Result<QrMatrix> qr_800 = encodeQrCode(payload_800, QrEcc::Auto);
    REQUIRE_MESSAGE(qr_800.ok(), errorText(qr_800.error()));
    CHECK(qr_800.value().version == 20);
    CHECK(qr_800.value().size == 97);
    CHECK(qr_800.value().ecc == QrEcc::Low);

    const std::string payload_858(858, 'Z');
    CHECK(encodeQrCode(payload_858, QrEcc::Auto).ok());
    const std::string payload_859(859, 'Z');
    CHECK(encodeQrCode(payload_859, QrEcc::Auto).error().code == ErrorCode::InvalidArgument);
    CHECK(encodeQrCode(payload_859, QrEcc::Low).error().code == ErrorCode::InvalidArgument);

    // Determinismus.
    const Result<QrMatrix> a = encodeQrCode("deterministic-check");
    const Result<QrMatrix> b = encodeQrCode("deterministic-check");
    REQUIRE(a.ok());
    REQUIRE(b.ok());
    CHECK(a.value().modules == b.value().modules);
    CHECK(a.value().mask == b.value().mask);
}

TEST_CASE("qr_code a widgets_ext: vykresleni QR na platno, DiagnosticBanner (DangerLocked bez close) a StepHeader") {
    testkit::RecordingUi ui({0.f, 0.f, 800.f, 600.f});

    // 1. Snimek: kontrola ze DangerLocked NIKDY nema close tlacitko, zatimco Warning ho ma.
    ui.beginFrame();
    const char* const steps[3] = {"Connect", "Verify", "Ready"};
    const Box steps_box = stepHeader(ui, "wizard", steps, 3, 1);
    CHECK(steps_box.w > 100.f);
    CHECK(steps_box.h == doctest::Approx(40.f));

    DiagnosticBannerOptions danger_opts;
    danger_opts.title = "CRITICAL SECURITY ALERT";
    danger_opts.action_label = "Inspect";
    danger_opts.closable = true;   // musi se ignorovat u DangerLocked!
    const DiagnosticBannerResult danger_res =
        diagnosticBanner(ui, "sec_alert", DiagnosticKind::DangerLocked, "Key mismatch detected", danger_opts);
    CHECK_FALSE(danger_res.closed);
    CHECK_FALSE(danger_res.action_clicked);

    DiagnosticBannerOptions warn_opts;
    warn_opts.closable = true;
    warn_opts.action_label = "Retry";
    const DiagnosticBannerResult warn_res =
        diagnosticBanner(ui, "net_warn", DiagnosticKind::Warning, "Relay latency is high", warn_opts);
    CHECK_FALSE(warn_res.closed);

    const Status qr_status = qrCodeWidget(ui, "pair_qr", "pair://token-abc", 180.f);
    CHECK(qr_status.ok());
    ui.endFrame();

    // V prepisu nesmi existovat zaviraci tlacitko sec_alert/close, ale net_warn/close existuje!
    CHECK(ui.has("sec_alert/action"));
    CHECK_FALSE(ui.has("sec_alert/close"));
    CHECK(ui.has("net_warn/close"));
    CHECK(ui.has("pair_qr"));

    testkit::ProbeCanvas* qr_probe = ui.canvasOf("pair_qr");
    REQUIRE(qr_probe != nullptr);
    CHECK(qr_probe->calls > 10);
    CHECK(qr_probe->bad == 0);
    CHECK(qr_probe->outside == 0);

    // Samostatny test drawQrCode na ProbeCanvas: #EEEEEE pozadi a #121316 moduly na celych bodech.
    const Result<QrMatrix> qr = encodeQrCode("pair://token-abc");
    REQUIRE(qr.ok());
    testkit::ProbeCanvas standalone({10.f, 20.f, 180.f, 180.f});
    drawQrCode(standalone, {10.f, 20.f, 180.f, 180.f}, qr.value());
    REQUIRE(standalone.ops.size() > 10);
    CHECK(standalone.bad == 0);
    CHECK(standalone.outside == 0);
    // Prvni operace je rect pozadi #eeeeeeff, druha tmave moduly #121316ff zarovnane na cele body (zadna desetinna tecka).
    CHECK(standalone.ops[0].find("#eeeeeeff") != std::string::npos);
    CHECK(standalone.ops[1].find("#121316ff") != std::string::npos);
    CHECK(standalone.ops[1].find('.') == std::string::npos);

    // 2. Snimek: kliknuti na akcni tlacitko v DangerLocked a zavreni Warning banneru.
    ui.click("sec_alert/action");
    ui.click("net_warn/close");
    ui.beginFrame();
    const DiagnosticBannerResult danger_res2 =
        diagnosticBanner(ui, "sec_alert", DiagnosticKind::DangerLocked, "Key mismatch detected", danger_opts);
    const DiagnosticBannerResult warn_res2 =
        diagnosticBanner(ui, "net_warn", DiagnosticKind::Warning, "Relay latency is high", warn_opts);
    ui.endFrame();
    CHECK(ui.unusedActions().empty());
    CHECK(danger_res2.action_clicked);
    CHECK_FALSE(danger_res2.closed);
    CHECK(warn_res2.closed);
}

TEST_CASE("qr_decode: round-trip matice, Reed-Solomon oprava bitovych chyb a dekodovani nakloneneho RGBA snimku kamery") {
    const std::string otp_uri =
        "otpauth://totp/Gateway%20example.test:admin%40example.test?secret=JBSWY3DPEHPK3PXP&issuer=example.test&digits=6&period=30";
    const Result<QrMatrix> enc = encodeQrCode(otp_uri, QrEcc::Medium);
    REQUIRE_MESSAGE(enc.ok(), errorText(enc.error()));

    // 1. Prime dekodovani matice.
    const Result<std::string> dec_clean = decodeQrMatrix(enc.value());
    REQUIRE_MESSAGE(dec_clean.ok(), errorText(dec_clean.error()));
    CHECK(dec_clean.value() == otp_uri);

    // 2. Poskozeni nekolika datovych modulu + 2 bitu v prvni kopii Format Info -> BCH + Reed-Solomon je opravi!
    QrMatrix noisy = enc.value();
    noisy.modules[static_cast<size_t>(1 * noisy.size + 8)] ^= 1u;
    noisy.modules[static_cast<size_t>(3 * noisy.size + 8)] ^= 1u;
    noisy.modules[static_cast<size_t>((noisy.size - 2) * noisy.size + (noisy.size - 2))] ^= 1u;
    noisy.modules[static_cast<size_t>((noisy.size - 3) * noisy.size + (noisy.size - 4))] ^= 1u;
    const Result<std::string> dec_noisy = decodeQrMatrix(noisy);
    REQUIRE_MESSAGE(dec_noisy.ok(), errorText(dec_noisy.error()));
    CHECK(dec_noisy.value() == otp_uri);

    // 3. Synteticky RGBA snimek kamery s nerovnomernym osvetlenim a mirnym perspektivnim naklonem.
    const int img_w = 420;
    const int img_h = 420;
    std::vector<uint8_t> rgba(static_cast<size_t>(img_w * img_h * 4), 238u);
    const QrMatrix& qr = enc.value();
    const double quiet = 4.0;
    const double total_mods = static_cast<double>(qr.size) + 2.0 * quiet;

    for (int y = 0; y < img_h; ++y) {
        for (int x = 0; x < img_w; ++x) {
            // Mirny lichobeznikovy naklon + osvetlovaci gradient (simulace displeje telefonu pred webkamerou).
            const double nx = (static_cast<double>(x) - 50.0) / 315.0;
            const double ny = (static_cast<double>(y) - 48.0) / (310.0 + 0.06 * (x - 210));
            const int mx = static_cast<int>(std::floor(nx * total_mods - quiet));
            const int my = static_cast<int>(std::floor(ny * total_mods - quiet));
            bool dark = false;
            if (mx >= 0 && mx < qr.size && my >= 0 && my < qr.size) {
                dark = qr.module(mx, my);
            }
            const int shade_bias = (x + y) / 28;
            const uint8_t lum = dark ? static_cast<uint8_t>(20 + shade_bias)
                                     : static_cast<uint8_t>(std::min(238, 210 + shade_bias));
            const size_t p = static_cast<size_t>((y * img_w + x) * 4);
            rgba[p + 0] = lum;
            rgba[p + 1] = lum;
            rgba[p + 2] = lum;
            rgba[p + 3] = 255u;
        }
    }

    const Result<std::string> dec_cam = decodeQrImageRgba(rgba.data(), img_w, img_h);
    REQUIRE_MESSAGE(dec_cam.ok(), errorText(dec_cam.error()));
    CHECK(dec_cam.value() == otp_uri);
}
