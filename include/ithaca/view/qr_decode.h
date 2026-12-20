// @component view
// @purpose   Bez-zavislostni ISO/IEC 18004 QR dekoder (verze 1..20, ECC L/M/Q/H, Reed-Solomon oprava chyb, Numeric / Alphanumeric / Byte mode) z matice modulu i z rastroveho snimku kamery.
// @depends   core
// @thread    any
//
// Cisty C++20 dekoder QR kodu bez cizich knihoven a bez site (vhodny i do izolovanych TOTP procesu):
//   * decodeQrModules / decodeQrMatrix: precte a opravi BCH(15, 5) Format Info (az 3 chybne bity),
//     odmaskuje datove moduly, rozlozi prokladane bloky pro vsechny 4 urovne ECC (L, M, Q, H),
//     opravi chyby v Reed-Solomon blocich (Berlekamp-Massey + Chien + Forney v GF(2^8)) a dekoduje
//     segmenty Numeric (0001), Alphanumeric (0010), Byte (0100) a ECI (0111);
//   * decodeQrImageGrayscale / decodeQrImageRgba: lokalni adaptivni prahovani pres integralni obraz,
//     detekce 1:1:3:1:1 finder vzoru (vodorovne + svisle + křízova kontrola), sestaveni trojice
//     rohu (TL, TR, BL), dohledani zarovnavaciho vzoru BR (pro V >= 2) a 8-DOF perspektivni
//     homografie, takze spolehlive cte i nakloneny QR kod z webkamery nebo displeje telefonu.
//
// Prevzato z WIP c51cdb1 (audit LIB-1, doplnek S19 bod 21) a opraveno: mez velikosti obrazu
// (kQrMaxImageSide) a vypocty indexu v size_t (zadne preteceni int u cizich rozmeru), zadny
// zahozeny vysledek cteni bitu. Text chyby nikdy neobsahuje dekodovana data (muze jit o tajemstvi TOTP).
// Vstup je cizi (kamera, soubor): kazda chyba vstupu je Result, nikdy pad ani cteni mimo buffer.
// Nedostatek pameti hlasi std::bad_alloc jako zbytek knihovny (komponenta view nema vlastni alokator).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/view/qr_code.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ithaca::view {

// Nejvetsi sirka i vyska obrazu pro decodeQrImageGrayscale / decodeQrImageRgba (4K; vetsi = InvalidArgument).
// Pamet: integralni obraz 8 B na pixel + 1-2 B na pixel, u 4096 x 4096 tedy asi 170 MiB.
inline constexpr int kQrMaxImageSide = 4096;

namespace detail {

// Vnitrni reprezentace vseh 4 ECC urovni ISO/IEC 18004 pro dekodovani cizich QR kodu.
enum class QrFullEcc : uint8_t {
    Low      = 0,  // L (~7 %, format bits 01)
    Medium   = 1,  // M (~15 %, format bits 00)
    Quartile = 2,  // Q (~25 %, format bits 11)
    High     = 3,  // H (~30 %, format bits 10)
};

inline constexpr int kEccCodewordsPerBlockQuartile[21] = {
    0, 13, 22, 18, 26, 18, 24, 18, 22, 20, 24, 28, 26, 24, 20, 30, 24, 28, 28, 26, 30,
};
inline constexpr int kNumBlocksQuartile[21] = {
    0, 1, 1, 2, 2, 4, 4, 6, 6, 8, 8, 8, 10, 12, 16, 12, 17, 16, 18, 21, 20,
};
inline constexpr int kEccCodewordsPerBlockHigh[21] = {
    0, 17, 28, 22, 16, 22, 28, 26, 26, 24, 28, 24, 28, 22, 24, 24, 30, 28, 28, 26, 28,
};
inline constexpr int kNumBlocksHigh[21] = {
    0, 1, 1, 2, 4, 4, 4, 5, 6, 8, 8, 11, 11, 16, 16, 18, 16, 19, 21, 25, 25,
};

inline int qrFullEccPerBlock(QrFullEcc ecc, int version) noexcept {
    switch (ecc) {
        case QrFullEcc::Low:      return kEccCodewordsPerBlockLow[version];
        case QrFullEcc::Medium:   return kEccCodewordsPerBlockMedium[version];
        case QrFullEcc::Quartile: return kEccCodewordsPerBlockQuartile[version];
        case QrFullEcc::High:     return kEccCodewordsPerBlockHigh[version];
    }
    return kEccCodewordsPerBlockMedium[version];
}

inline int qrFullNumBlocks(QrFullEcc ecc, int version) noexcept {
    switch (ecc) {
        case QrFullEcc::Low:      return kNumBlocksLow[version];
        case QrFullEcc::Medium:   return kNumBlocksMedium[version];
        case QrFullEcc::Quartile: return kNumBlocksQuartile[version];
        case QrFullEcc::High:     return kNumBlocksHigh[version];
    }
    return kNumBlocksMedium[version];
}

// Exponencialni a logaritmicka tabulka pro GF(2^8) s polynomem 0x11D.
struct QrGfTables {
    std::array<uint8_t, 512> exp{};
    std::array<uint8_t, 256> log{};

    constexpr QrGfTables() noexcept {
        uint16_t x = 1;
        for (int i = 0; i < 255; ++i) {
            exp[static_cast<size_t>(i)] = static_cast<uint8_t>(x);
            exp[static_cast<size_t>(i + 255)] = static_cast<uint8_t>(x);
            log[static_cast<size_t>(x)] = static_cast<uint8_t>(i);
            x <<= 1;
            if ((x & 0x100u) != 0u) x ^= 0x11Du;
        }
        exp[510] = exp[0];
        exp[511] = exp[1];
    }

    constexpr uint8_t mul(uint8_t a, uint8_t b) const noexcept {
        if (a == 0 || b == 0) return 0;
        return exp[static_cast<size_t>(log[a]) + static_cast<size_t>(log[b])];
    }

    constexpr uint8_t inv(uint8_t a) const noexcept {
        return a == 0 ? 0 : exp[255u - static_cast<size_t>(log[a])];
    }

    constexpr uint8_t pow2(int exponent) const noexcept {
        int e = exponent % 255;
        if (e < 0) e += 255;
        return exp[static_cast<size_t>(e)];
    }
};

inline constexpr QrGfTables kQrGf{};

// Reed-Solomon oprava jednoho bloku (data + ECC, celkova delka n, pocet ECC bajtu ecc_len).
// Vraci false pri neopravitelne chybe.
inline bool qrRsCorrectBlock(std::vector<uint8_t>& cw, int ecc_len) {
    const int n = static_cast<int>(cw.size());
    if (ecc_len <= 0 || ecc_len >= n) return false;

    std::vector<uint8_t> synd(static_cast<size_t>(ecc_len), 0);
    bool any_err = false;
    for (int i = 0; i < ecc_len; ++i) {
        const uint8_t root = kQrGf.pow2(i);
        uint8_t acc = 0;
        for (int j = 0; j < n; ++j) {
            acc = static_cast<uint8_t>(kQrGf.mul(acc, root) ^ cw[static_cast<size_t>(j)]);
        }
        synd[static_cast<size_t>(i)] = acc;
        if (acc != 0) any_err = true;
    }
    if (!any_err) return true;

    // Berlekamp-Massey pro chybovy lokator C(x).
    std::vector<uint8_t> C(static_cast<size_t>(ecc_len + 1), 0);
    std::vector<uint8_t> B(static_cast<size_t>(ecc_len + 1), 0);
    C[0] = 1;
    B[0] = 1;
    int L = 0;
    int m = 1;
    uint8_t b = 1;

    for (int r = 0; r < ecc_len; ++r) {
        uint8_t d = synd[static_cast<size_t>(r)];
        for (int i = 1; i <= L; ++i) {
            d ^= kQrGf.mul(C[static_cast<size_t>(i)], synd[static_cast<size_t>(r - i)]);
        }
        if (d == 0) {
            ++m;
        } else if (2 * L <= r) {
            const std::vector<uint8_t> T = C;
            const uint8_t coef = kQrGf.mul(d, kQrGf.inv(b));
            for (int i = 0; i + m <= ecc_len; ++i) {
                C[static_cast<size_t>(i + m)] ^= kQrGf.mul(coef, B[static_cast<size_t>(i)]);
            }
            L = r + 1 - L;
            B = T;
            b = d;
            m = 1;
        } else {
            const uint8_t coef = kQrGf.mul(d, kQrGf.inv(b));
            for (int i = 0; i + m <= ecc_len; ++i) {
                C[static_cast<size_t>(i + m)] ^= kQrGf.mul(coef, B[static_cast<size_t>(i)]);
            }
            ++m;
        }
    }

    if (L <= 0 || L * 2 > ecc_len) return false;

    // Chienovo hledani korenu C(x): X_k = alpha^(n - 1 - pos) => C(X_k^-1) == 0.
    std::vector<int> err_pos;
    err_pos.reserve(static_cast<size_t>(L));
    for (int pos = 0; pos < n; ++pos) {
        const int p = n - 1 - pos;
        const uint8_t x_inv = kQrGf.pow2(-p);
        uint8_t eval = 1;
        uint8_t xp = 1;
        for (int i = 1; i <= L; ++i) {
            xp = kQrGf.mul(xp, x_inv);
            eval ^= kQrGf.mul(C[static_cast<size_t>(i)], xp);
        }
        if (eval == 0) err_pos.push_back(pos);
    }
    if (static_cast<int>(err_pos.size()) != L) return false;

    // Polynom velikosti chyb Omega(x) = S(x) * C(x) mod x^ecc_len.
    std::vector<uint8_t> omega(static_cast<size_t>(ecc_len), 0);
    for (int i = 0; i < ecc_len; ++i) {
        for (int j = 0; j <= L && i + j < ecc_len; ++j) {
            omega[static_cast<size_t>(i + j)] ^= kQrGf.mul(synd[static_cast<size_t>(i)], C[static_cast<size_t>(j)]);
        }
    }

    // Forneyho vzorec pro hodnotu chyby na kazde pozici.
    for (int pos : err_pos) {
        const int p = n - 1 - pos;
        const uint8_t x_inv = kQrGf.pow2(-p);

        uint8_t num = 0;
        uint8_t xp = 1;
        for (int i = 0; i < ecc_len; ++i) {
            num ^= kQrGf.mul(omega[static_cast<size_t>(i)], xp);
            xp = kQrGf.mul(xp, x_inv);
        }

        // Formalni derivace C'(x_inv) v GF(2^8) obsahuje pouze liche indexy.
        uint8_t den = 0;
        uint8_t xp2 = 1;
        const uint8_t x_inv_sq = kQrGf.mul(x_inv, x_inv);
        for (int i = 1; i <= L; i += 2) {
            den ^= kQrGf.mul(C[static_cast<size_t>(i)], xp2);
            xp2 = kQrGf.mul(xp2, x_inv_sq);
        }
        if (den == 0) return false;

        const uint8_t x_k = kQrGf.pow2(p);
        const uint8_t mag = kQrGf.mul(x_k, kQrGf.mul(num, kQrGf.inv(den)));
        cw[static_cast<size_t>(pos)] ^= mag;
    }

    // Zaver: overit, ze vsechny syndromy jsou po oprave nulove.
    for (int i = 0; i < ecc_len; ++i) {
        const uint8_t root = kQrGf.pow2(i);
        uint8_t acc = 0;
        for (int j = 0; j < n; ++j) {
            acc = static_cast<uint8_t>(kQrGf.mul(acc, root) ^ cw[static_cast<size_t>(j)]);
        }
        if (acc != 0) return false;
    }
    return true;
}

// BCH(15, 5) dekodovani Format Information: najde nejblizsi platne 5bitove slovo (<= 3 bity chyby).
inline bool qrDecodeFormatWord(uint16_t raw15, QrFullEcc& out_ecc, int& out_mask, int& out_dist) noexcept {
    int best_data = -1;
    int best_dist = 4;
    for (uint32_t data = 0; data < 32; ++data) {
        uint32_t rem = data;
        for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537u);
        const uint16_t valid = static_cast<uint16_t>(((data << 10) | rem) ^ 0x5412u);
        uint16_t diff = static_cast<uint16_t>(raw15 ^ valid);
        int dist = 0;
        while (diff != 0) {
            diff &= static_cast<uint16_t>(diff - 1u);
            ++dist;
        }
        if (dist < best_dist) {
            best_dist = dist;
            best_data = static_cast<int>(data);
        } else if (dist == best_dist) {
            best_data = -1;   // nejednoznacna vzdalenost
        }
    }
    if (best_data < 0) return false;
    const int ecc_bits = (best_data >> 3) & 0x3;
    switch (ecc_bits) {
        case 0: out_ecc = QrFullEcc::Medium; break;
        case 1: out_ecc = QrFullEcc::Low; break;
        case 2: out_ecc = QrFullEcc::High; break;
        case 3: out_ecc = QrFullEcc::Quartile; break;
    }
    out_mask = best_data & 0x7;
    out_dist = best_dist;
    return true;
}

// Dekodovani bitoveho proudu datovych codewords (Numeric, Alphanumeric, Byte, ECI, Terminator).
inline Result<std::string> qrDecodeDataStream(const std::vector<uint8_t>& data, int version) {
    static constexpr char kAlnumTable[46] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";
    size_t bit_pos = 0;
    const size_t total_bits = data.size() * 8u;

    auto read_bits = [&](int count, uint32_t& out) -> bool {
        if (count < 0 || bit_pos + static_cast<size_t>(count) > total_bits) return false;
        uint32_t val = 0;
        for (int i = 0; i < count; ++i) {
            const uint8_t b = (data[bit_pos >> 3] >> (7u - (bit_pos & 7u))) & 1u;
            val = (val << 1) | b;
            ++bit_pos;
        }
        out = val;
        return true;
    };

    std::string out;
    while (bit_pos + 4 <= total_bits) {
        uint32_t mode = 0;
        if (!read_bits(4, mode)) break;
        if (mode == 0u) break;   // Terminator (0000)

        if (mode == 0x7u) {
            // ECI designator (1, 2 nebo 3 bajty)
            uint32_t b0 = 0;
            if (!read_bits(8, b0)) return makeError(ErrorCode::Format, "QR ECI truncated");
            if ((b0 & 0x80u) == 0u) {
                continue;
            } else if ((b0 & 0xC0u) == 0x80u) {
                uint32_t b1 = 0;
                if (!read_bits(8, b1)) return makeError(ErrorCode::Format, "QR ECI truncated");
                continue;
            } else if ((b0 & 0xE0u) == 0xC0u) {
                uint32_t b12 = 0;
                if (!read_bits(16, b12)) return makeError(ErrorCode::Format, "QR ECI truncated");
                continue;
            }
            return makeError(ErrorCode::Format, "QR ECI invalid header");
        }

        if (mode == 0x4u) {
            // Byte mode (0100)
            const int cnt_bits = (version <= 9) ? 8 : 16;
            uint32_t count = 0;
            if (!read_bits(cnt_bits, count)) return makeError(ErrorCode::Format, "QR byte count truncated");
            if (bit_pos + static_cast<size_t>(count) * 8u > total_bits) {
                return makeError(ErrorCode::Format, "QR byte segment exceeds capacity");
            }
            out.reserve(out.size() + count);
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t ch = 0;
                if (!read_bits(8, ch)) return makeError(ErrorCode::Format, "QR byte segment truncated");
                out.push_back(static_cast<char>(static_cast<uint8_t>(ch)));
            }
        } else if (mode == 0x2u) {
            // Alphanumeric mode (0010)
            const int cnt_bits = (version <= 9) ? 9 : 11;
            uint32_t count = 0;
            if (!read_bits(cnt_bits, count)) return makeError(ErrorCode::Format, "QR alnum count truncated");
            while (count >= 2) {
                uint32_t pair_val = 0;
                if (!read_bits(11, pair_val) || pair_val >= 45u * 45u) {
                    return makeError(ErrorCode::Format, "QR invalid alphanumeric pair");
                }
                out.push_back(kAlnumTable[pair_val / 45u]);
                out.push_back(kAlnumTable[pair_val % 45u]);
                count -= 2;
            }
            if (count == 1) {
                uint32_t v = 0;
                if (!read_bits(6, v) || v >= 45u) {
                    return makeError(ErrorCode::Format, "QR invalid alphanumeric tail");
                }
                out.push_back(kAlnumTable[v]);
            }
        } else if (mode == 0x1u) {
            // Numeric mode (0001)
            const int cnt_bits = (version <= 9) ? 10 : 12;
            uint32_t count = 0;
            if (!read_bits(cnt_bits, count)) return makeError(ErrorCode::Format, "QR numeric count truncated");
            while (count >= 3) {
                uint32_t v = 0;
                if (!read_bits(10, v) || v >= 1000u) return makeError(ErrorCode::Format, "QR invalid numeric triple");
                out.push_back(static_cast<char>('0' + (v / 100u)));
                out.push_back(static_cast<char>('0' + ((v / 10u) % 10u)));
                out.push_back(static_cast<char>('0' + (v % 10u)));
                count -= 3;
            }
            if (count == 2) {
                uint32_t v = 0;
                if (!read_bits(7, v) || v >= 100u) return makeError(ErrorCode::Format, "QR invalid numeric pair");
                out.push_back(static_cast<char>('0' + (v / 10u)));
                out.push_back(static_cast<char>('0' + (v % 10u)));
            } else if (count == 1) {
                uint32_t v = 0;
                if (!read_bits(4, v) || v >= 10u) return makeError(ErrorCode::Format, "QR invalid numeric digit");
                out.push_back(static_cast<char>('0' + v));
            }
        } else {
            return makeError(ErrorCode::Unsupported, "QR unsupported segment mode");
        }
    }
    if (out.empty()) {
        return makeError(ErrorCode::Format, "QR payload is empty");
    }
    return out;
}

}  // namespace detail

// Dekoduje binarni matici QR modulu (size x size, 0 = svetly, != 0 = tmavy, size = 17 + 4*V pro V=1..20).
// Vlakno: libovolne. Chyba: InvalidArgument, Format, VerificationFailed, Unsupported.
inline Result<std::string> decodeQrModules(const uint8_t* modules, int size) {
    if (modules == nullptr || size < 21 || size > 97 || ((size - 17) % 4) != 0) {
        return makeError(ErrorCode::InvalidArgument, "decodeQrModules: invalid QR matrix size");
    }
    const int version = (size - 17) / 4;
    auto mod = [&](int x, int y) -> bool {
        return modules[static_cast<size_t>(y * size + x)] != 0;
    };

    // Precteni obou kopii 15bitove Format Information.
    uint16_t fmt1 = 0;
    uint16_t fmt2 = 0;
    auto set_bit = [](uint16_t& dst, int bit, bool on) {
        if (on) dst = static_cast<uint16_t>(dst | (1u << bit));
    };
    for (int i = 0; i <= 5; ++i) set_bit(fmt1, i, mod(8, i));
    set_bit(fmt1, 6, mod(8, 7));
    set_bit(fmt1, 7, mod(8, 8));
    set_bit(fmt1, 8, mod(7, 8));
    for (int i = 9; i < 15; ++i) set_bit(fmt1, i, mod(14 - i, 8));

    for (int i = 0; i < 8; ++i) set_bit(fmt2, i, mod(size - 1 - i, 8));
    for (int i = 8; i < 15; ++i) set_bit(fmt2, i, mod(8, size - 15 + i));

    detail::QrFullEcc ecc1 = detail::QrFullEcc::Medium;
    detail::QrFullEcc ecc2 = detail::QrFullEcc::Medium;
    int mask1 = 0, mask2 = 0, dist1 = 99, dist2 = 99;
    const bool ok1 = detail::qrDecodeFormatWord(fmt1, ecc1, mask1, dist1);
    const bool ok2 = detail::qrDecodeFormatWord(fmt2, ecc2, mask2, dist2);
    if (!ok1 && !ok2) {
        return makeError(ErrorCode::Format, "decodeQrModules: invalid BCH format information");
    }
    const detail::QrFullEcc ecc = (ok1 && (!ok2 || dist1 <= dist2)) ? ecc1 : ecc2;
    const int mask = (ok1 && (!ok2 || dist1 <= dist2)) ? mask1 : mask2;

    // Pouzijeme QrBuilder k presnemu oznaceni funkcnich modulu (findery, timing, alignment, format, version).
    detail::QrBuilder fn_map(version, QrEcc::Medium);
    fn_map.drawFunctionPatterns();
    fn_map.modules.assign(modules, modules + static_cast<size_t>(size * size));
    for (uint8_t& v : fn_map.modules) v = (v != 0) ? 1u : 0u;
    fn_map.applyMask(mask);

    // Vytazeni codewords v klikatem poradi ISO/IEC 18004.
    const int total_cw = detail::qrTotalCodewords(version);
    std::vector<uint8_t> raw_cw(static_cast<size_t>(total_cw), 0);
    size_t bit_idx = 0;
    const size_t max_bits = static_cast<size_t>(total_cw) * 8u;
    bool upward = true;
    for (int right = size - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < size; ++vert) {
            const int y = upward ? (size - 1 - vert) : vert;
            for (int j = 0; j < 2; ++j) {
                const int x = right - j;
                const size_t idx = static_cast<size_t>(y * size + x);
                if (fn_map.is_function[idx] != 0) continue;
                if (bit_idx < max_bits) {
                    if (fn_map.modules[idx] != 0) {
                        raw_cw[bit_idx >> 3] |= static_cast<uint8_t>(1u << (7u - (bit_idx & 7u)));
                    }
                    ++bit_idx;
                }
            }
        }
        upward = !upward;
    }

    // Rozpleteni prokladanych bloku a Reed-Solomon oprava chyb kazdeho bloku.
    const int num_blocks = detail::qrFullNumBlocks(ecc, version);
    const int block_ecc_len = detail::qrFullEccPerBlock(ecc, version);
    const int num_short_blocks = num_blocks - (total_cw % num_blocks);
    const int short_block_len = total_cw / num_blocks;
    const int short_data_len = short_block_len - block_ecc_len;

    std::vector<std::vector<uint8_t>> blocks(static_cast<size_t>(num_blocks));
    for (int b = 0; b < num_blocks; ++b) {
        const int dlen = short_data_len + (b < num_short_blocks ? 0 : 1);
        blocks[static_cast<size_t>(b)].resize(static_cast<size_t>(dlen + block_ecc_len), 0);
    }

    size_t pos = 0;
    const int max_data_len = short_data_len + 1;
    for (int i = 0; i < max_data_len; ++i) {
        for (int b = 0; b < num_blocks; ++b) {
            const int dlen = short_data_len + (b < num_short_blocks ? 0 : 1);
            if (i < dlen && pos < raw_cw.size()) {
                blocks[static_cast<size_t>(b)][static_cast<size_t>(i)] = raw_cw[pos++];
            }
        }
    }
    for (int i = 0; i < block_ecc_len; ++i) {
        for (int b = 0; b < num_blocks; ++b) {
            const int dlen = short_data_len + (b < num_short_blocks ? 0 : 1);
            if (pos < raw_cw.size()) {
                blocks[static_cast<size_t>(b)][static_cast<size_t>(dlen + i)] = raw_cw[pos++];
            }
        }
    }

    std::vector<uint8_t> data_bytes;
    data_bytes.reserve(static_cast<size_t>(total_cw - num_blocks * block_ecc_len));
    for (int b = 0; b < num_blocks; ++b) {
        if (!detail::qrRsCorrectBlock(blocks[static_cast<size_t>(b)], block_ecc_len)) {
            return makeError(ErrorCode::VerificationFailed, "decodeQrModules: Reed-Solomon ECC check failed");
        }
        const int dlen = short_data_len + (b < num_short_blocks ? 0 : 1);
        data_bytes.insert(data_bytes.end(),
                          blocks[static_cast<size_t>(b)].begin(),
                          blocks[static_cast<size_t>(b)].begin() + dlen);
    }

    return detail::qrDecodeDataStream(data_bytes, version);
}

inline Result<std::string> decodeQrMatrix(const QrMatrix& matrix) {
    if (matrix.size <= 0 || matrix.modules.size() != static_cast<size_t>(matrix.size * matrix.size)) {
        return makeError(ErrorCode::InvalidArgument, "decodeQrMatrix: malformed QrMatrix");
    }
    return decodeQrModules(matrix.modules.data(), matrix.size);
}

namespace detail {

struct QrFinderCenter {
    double x = 0.0;
    double y = 0.0;
    double module_size = 0.0;
    int    votes = 1;
};

// Overeni pomeru 1:1:3:1:1 (tmava-svetla-tmava-svetla-tmava) s toleranci pro kameru.
inline bool qrRatio11311(const int s[5], double& out_total) noexcept {
    int total = 0;
    for (int i = 0; i < 5; ++i) {
        if (s[i] <= 0) return false;
        total += s[i];
    }
    if (total < 7) return false;
    const double unit = static_cast<double>(total) / 7.0;
    const double tol = unit * 0.68;
    const bool ok = std::abs(s[0] - unit) <= tol &&
                    std::abs(s[1] - unit) <= tol &&
                    std::abs(s[2] - 3.0 * unit) <= 3.0 * tol &&
                    std::abs(s[3] - unit) <= tol &&
                    std::abs(s[4] - unit) <= tol;
    out_total = static_cast<double>(total);
    return ok;
}

// Krizove overeni stredu finderu ve svislem a uhlopricnem smeru.
inline bool qrCrossCheckVertical(const uint8_t* bin, int w, int h, int cx, int start_y, int max_count,
                                 double& out_cy, double& out_vtotal) noexcept {
    int s[5] = {0, 0, 0, 0, 0};
    int y = start_y;
    while (y >= 0 && bin[y * w + cx] != 0) {
        ++s[2];
        --y;
    }
    if (y < 0) return false;
    while (y >= 0 && bin[y * w + cx] == 0 && s[1] <= max_count) {
        ++s[1];
        --y;
    }
    if (y < 0 || s[1] > max_count) return false;
    while (y >= 0 && bin[y * w + cx] != 0 && s[0] <= max_count) {
        ++s[0];
        --y;
    }
    if (s[0] > max_count) return false;

    y = start_y + 1;
    while (y < h && bin[y * w + cx] != 0) {
        ++s[2];
        ++y;
    }
    if (y >= h) return false;
    while (y < h && bin[y * w + cx] == 0 && s[3] <= max_count) {
        ++s[3];
        ++y;
    }
    if (y >= h || s[3] > max_count) return false;
    while (y < h && bin[y * w + cx] != 0 && s[4] <= max_count) {
        ++s[4];
        ++y;
    }
    if (s[4] > max_count) return false;

    double total = 0.0;
    if (!qrRatio11311(s, total)) return false;
    out_cy = static_cast<double>(y) - static_cast<double>(s[4] + s[3]) - static_cast<double>(s[2]) * 0.5;
    out_vtotal = total;
    return true;
}

inline bool qrCrossCheckHorizontal(const uint8_t* bin, int w, int /*h*/, int start_x, int cy, int max_count,
                                   double& out_cx) noexcept {
    int s[5] = {0, 0, 0, 0, 0};
    int x = start_x;
    while (x >= 0 && bin[cy * w + x] != 0) { ++s[2]; --x; }
    if (x < 0) return false;
    while (x >= 0 && bin[cy * w + x] == 0 && s[1] <= max_count) { ++s[1]; --x; }
    if (x < 0 || s[1] > max_count) return false;
    while (x >= 0 && bin[cy * w + x] != 0 && s[0] <= max_count) { ++s[0]; --x; }
    if (s[0] > max_count) return false;

    x = start_x + 1;
    while (x < w && bin[cy * w + x] != 0) { ++s[2]; ++x; }
    if (x >= w) return false;
    while (x < w && bin[cy * w + x] == 0 && s[3] <= max_count) { ++s[3]; ++x; }
    if (x >= w || s[3] > max_count) return false;
    while (x < w && bin[cy * w + x] != 0 && s[4] <= max_count) { ++s[4]; ++x; }
    if (s[4] > max_count) return false;

    double total = 0.0;
    if (!qrRatio11311(s, total)) return false;
    out_cx = static_cast<double>(x) - static_cast<double>(s[4] + s[3]) - static_cast<double>(s[2]) * 0.5;
    return true;
}

// Hledani maleho 1:1:1 zarovnavaciho vzoru (alignment pattern) v okoli ocekavaneho BR rohu (V >= 2).
inline bool qrFindAlignmentNear(const uint8_t* bin, int w, int h, double est_x, double est_y,
                                double mod_size, double& out_x, double& out_y) noexcept {
    const int radius = std::max(6, static_cast<int>(std::ceil(mod_size * 7.5)));
    const int x0 = std::max(2, static_cast<int>(std::floor(est_x)) - radius);
    const int x1 = std::min(w - 3, static_cast<int>(std::ceil(est_x)) + radius);
    const int y0 = std::max(2, static_cast<int>(std::floor(est_y)) - radius);
    const int y1 = std::min(h - 3, static_cast<int>(std::ceil(est_y)) + radius);
    const int max_c = std::max(3, static_cast<int>(std::ceil(mod_size * 2.5)));

    double best_dist2 = 1e18;
    bool found = false;

    for (int y = y0; y <= y1; ++y) {
        int s[3] = {0, 0, 0};
        int state = 0;
        for (int x = x0; x <= x1; ++x) {
            const bool dark = bin[y * w + x] != 0;
            if (dark) {
                if (state == 1) {
                    state = 2;
                }
                ++s[state];
            } else {
                if (state == 0) {
                    if (s[0] > 0) state = 1;
                } else if (state == 2) {
                    // Kontrola 1:1:1 (bila-tmava-bila uvnitr 5x5 zarovnavaciho vzoru).
                    const double tol = mod_size * 0.9;
                    if (std::abs(s[0] - mod_size) <= tol &&
                        std::abs(s[1] - mod_size) <= tol &&
                        std::abs(s[2] - mod_size) <= tol) {
                        const double cx = static_cast<double>(x) - s[2] * 0.5;
                        const int icx = std::clamp(static_cast<int>(std::lround(cx)), 1, w - 2);
                        // Svisla kontrola 1:1:1 kolem (icx, y).
                        int vs[3] = {0, 0, 0};
                        int yy = y;
                        while (yy >= 0 && bin[yy * w + icx] != 0 && vs[1] <= max_c) { ++vs[1]; --yy; }
                        while (yy >= 0 && bin[yy * w + icx] == 0 && vs[0] <= max_c) { ++vs[0]; --yy; }
                        int yy2 = y + 1;
                        while (yy2 < h && bin[yy2 * w + icx] != 0 && vs[1] <= max_c * 2) { ++vs[1]; ++yy2; }
                        while (yy2 < h && bin[yy2 * w + icx] == 0 && vs[2] <= max_c) { ++vs[2]; ++yy2; }
                        if (std::abs(vs[0] - mod_size) <= tol &&
                            std::abs(vs[1] - mod_size) <= tol &&
                            std::abs(vs[2] - mod_size) <= tol) {
                            const double cy = static_cast<double>(yy2) - vs[2] - vs[1] * 0.5;
                            const double dx = cx - est_x;
                            const double dy = cy - est_y;
                            const double d2 = dx * dx + dy * dy;
                            if (d2 < best_dist2) {
                                best_dist2 = d2;
                                out_x = cx;
                                out_y = cy;
                                found = true;
                            }
                        }
                    }
                    s[0] = s[2];
                    s[1] = 0;
                    s[2] = 0;
                    state = 1;
                }
                if (state == 1) ++s[1];
            }
        }
    }
    return found;
}

// Vypocet 3x3 projektivni homografie z 4 modulu (u_i, v_i) -> 4 obrazovych bodu (x_i, y_i).
struct QrHomography {
    double h[9]{1, 0, 0, 0, 1, 0, 0, 0, 1};

    void map(double u, double v, double& out_x, double& out_y) const noexcept {
        const double denom = h[6] * u + h[7] * v + h[8];
        if (std::abs(denom) < 1e-12) {
            out_x = 0.0;
            out_y = 0.0;
            return;
        }
        out_x = (h[0] * u + h[1] * v + h[2]) / denom;
        out_y = (h[3] * u + h[4] * v + h[5]) / denom;
    }
};

inline bool qrSolveHomography(const double src_u[4], const double src_v[4],
                              const double dst_x[4], const double dst_y[4],
                              QrHomography& out) noexcept {
    double A[8][9]{};
    for (int i = 0; i < 4; ++i) {
        const double u = src_u[i];
        const double v = src_v[i];
        const double x = dst_x[i];
        const double y = dst_y[i];
        A[2 * i][0] = u; A[2 * i][1] = v; A[2 * i][2] = 1.0;
        A[2 * i][6] = -u * x; A[2 * i][7] = -v * x; A[2 * i][8] = x;

        A[2 * i + 1][3] = u; A[2 * i + 1][4] = v; A[2 * i + 1][5] = 1.0;
        A[2 * i + 1][6] = -u * y; A[2 * i + 1][7] = -v * y; A[2 * i + 1][8] = y;
    }

    // Gauss-Jordan s castecnou pivotaci.
    for (int col = 0; col < 8; ++col) {
        int piv = col;
        double max_abs = std::abs(A[col][col]);
        for (int r = col + 1; r < 8; ++r) {
            const double val = std::abs(A[r][col]);
            if (val > max_abs) {
                max_abs = val;
                piv = r;
            }
        }
        if (max_abs < 1e-11) return false;
        if (piv != col) {
            for (int c = col; c <= 8; ++c) std::swap(A[col][c], A[piv][c]);
        }
        const double div = A[col][col];
        for (int c = col; c <= 8; ++c) A[col][c] /= div;
        for (int r = 0; r < 8; ++r) {
            if (r == col) continue;
            const double factor = A[r][col];
            if (factor == 0.0) continue;
            for (int c = col; c <= 8; ++c) A[r][c] -= factor * A[col][c];
        }
    }

    for (int i = 0; i < 8; ++i) out.h[i] = A[i][8];
    out.h[8] = 1.0;
    return true;
}

}  // namespace detail

// Dekoduje QR kod z 8bitoveho grayscale snimku (`luma`, `stride` >= `width`).
// Vlakno: libovolne. Chyba: InvalidArgument, NotFound (v obraze neni QR), Format, VerificationFailed.
inline Result<std::string> decodeQrImageGrayscale(const uint8_t* luma, int width, int height, int stride = 0) {
    if (luma == nullptr || width < 21 || height < 21 || width > kQrMaxImageSide || height > kQrMaxImageSide) {
        return makeError(ErrorCode::InvalidArgument, "decodeQrImageGrayscale: invalid dimensions");
    }
    if (stride <= 0) stride = width;
    if (stride < width) {
        return makeError(ErrorCode::InvalidArgument, "decodeQrImageGrayscale: stride < width");
    }

    // 1. Integralni obraz + adaptivni lokalni prahovani (Bradley-Roth).
    const size_t iw = static_cast<size_t>(width + 1);
    std::vector<uint64_t> integral(iw * static_cast<size_t>(height + 1), 0);
    for (int y = 0; y < height; ++y) {
        uint64_t row_sum = 0;
        const uint8_t* src_row = luma + static_cast<size_t>(y) * static_cast<size_t>(stride);
        for (int x = 0; x < width; ++x) {
            row_sum += src_row[x];
            integral[static_cast<size_t>(y + 1) * iw + static_cast<size_t>(x + 1)] =
                integral[static_cast<size_t>(y) * iw + static_cast<size_t>(x + 1)] + row_sum;
        }
    }

    const int half_win = std::max(8, std::min(width, height) / 16);
    std::vector<uint8_t> bin(static_cast<size_t>(width) * static_cast<size_t>(height), 0);
    for (int y = 0; y < height; ++y) {
        const int y0 = std::max(0, y - half_win);
        const int y1 = std::min(height - 1, y + half_win);
        const uint8_t* src_row = luma + static_cast<size_t>(y) * static_cast<size_t>(stride);
        for (int x = 0; x < width; ++x) {
            const int x0 = std::max(0, x - half_win);
            const int x1 = std::min(width - 1, x + half_win);
            const uint64_t count = static_cast<uint64_t>((x1 - x0 + 1) * (y1 - y0 + 1));
            const uint64_t sum =
                integral[static_cast<size_t>(y1 + 1) * iw + static_cast<size_t>(x1 + 1)] -
                integral[static_cast<size_t>(y0) * iw + static_cast<size_t>(x1 + 1)] -
                integral[static_cast<size_t>(y1 + 1) * iw + static_cast<size_t>(x0)] +
                integral[static_cast<size_t>(y0) * iw + static_cast<size_t>(x0)];
            // Pixel je tmavy (1), pokud je vyrazne pod lokalnim prumerem (92 %).
            bin[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] =
                (static_cast<uint64_t>(src_row[x]) * count * 100u < sum * 92u) ? 1u : 0u;
        }
    }

    // 2. Skenovani radku pro 1:1:3:1:1 finder vzory a shlukovani stredu.
    std::vector<detail::QrFinderCenter> centers;
    auto merge_candidate = [&](double cx, double cy, double mod_sz) {
        for (detail::QrFinderCenter& c : centers) {
            const double dx = c.x - cx;
            const double dy = c.y - cy;
            if (dx * dx + dy * dy <= mod_sz * mod_sz * 12.0 &&
                std::abs(c.module_size - mod_sz) <= std::max(c.module_size, mod_sz) * 0.5) {
                const double w_old = static_cast<double>(c.votes);
                const double w_new = w_old + 1.0;
                c.x = (c.x * w_old + cx) / w_new;
                c.y = (c.y * w_old + cy) / w_new;
                c.module_size = (c.module_size * w_old + mod_sz) / w_new;
                ++c.votes;
                return;
            }
        }
        // Mez kandidatu: cizi obraz s tisici vzoru by jinak dal kvadraticky cas (slucovani).
        if (centers.size() < 512) centers.push_back(detail::QrFinderCenter{cx, cy, mod_sz, 1});
    };

    for (int y = 0; y < height; ++y) {
        int s[5] = {0, 0, 0, 0, 0};
        int state = 0;
        for (int x = 0; x < width; ++x) {
            if (bin[y * width + x] != 0) {
                if ((state & 1) == 1) ++state;
                ++s[state];
            } else {
                if ((state & 1) == 1) {
                    ++s[state];
                } else {
                    if (state == 4) {
                        double htotal = 0.0;
                        if (detail::qrRatio11311(s, htotal)) {
                            const double est_cx = static_cast<double>(x) - (s[4] + s[3]) - s[2] * 0.5;
                            const int icx = std::clamp(static_cast<int>(std::lround(est_cx)), 0, width - 1);
                            double cy = 0.0, vtotal = 0.0;
                            if (detail::qrCrossCheckVertical(bin.data(), width, height, icx, y, s[2] * 2, cy, vtotal)) {
                                const int icy = std::clamp(static_cast<int>(std::lround(cy)), 0, height - 1);
                                double cx = 0.0;
                                if (detail::qrCrossCheckHorizontal(bin.data(), width, height, icx, icy, s[2] * 2, cx)) {
                                    merge_candidate(cx, cy, (htotal + vtotal) / 14.0);
                                }
                            }
                        }
                        s[0] = s[2];
                        s[1] = s[3];
                        s[2] = s[4];
                        s[3] = 1;
                        s[4] = 0;
                        state = 3;
                    } else {
                        ++state;
                        ++s[state];
                    }
                }
            }
        }
    }

    if (centers.size() < 3) {
        return makeError(ErrorCode::NotFound, "decodeQrImageGrayscale: fewer than 3 finder patterns detected");
    }

    std::sort(centers.begin(), centers.end(), [](const detail::QrFinderCenter& a, const detail::QrFinderCenter& b) {
        return a.votes > b.votes;
    });
    if (centers.size() > 12) centers.resize(12);

    // 3. Vyber pravouhle trojice (TL, TR, BL) a pokus o dekodovani.
    struct TriadCandidate {
        int    tl = 0, tr = 0, bl = 0;
        double score = 1e18;
    };
    std::vector<TriadCandidate> triads;
    const int nc = static_cast<int>(centers.size());
    for (int i = 0; i < nc; ++i) {
        for (int j = i + 1; j < nc; ++j) {
            for (int k = j + 1; k < nc; ++k) {
                const int idx[3] = {i, j, k};
                const double avg_ms = (centers[i].module_size + centers[j].module_size + centers[k].module_size) / 3.0;
                if (std::abs(centers[i].module_size - avg_ms) > avg_ms * 0.55 ||
                    std::abs(centers[j].module_size - avg_ms) > avg_ms * 0.55 ||
                    std::abs(centers[k].module_size - avg_ms) > avg_ms * 0.55) {
                    continue;
                }
                // Prepona je nejdelsi strana trojuhelniku; vrchol naproti ni je TL.
                auto d2 = [&](int a, int b) {
                    const double dx = centers[a].x - centers[b].x;
                    const double dy = centers[a].y - centers[b].y;
                    return dx * dx + dy * dy;
                };
                const double dab = d2(idx[0], idx[1]);
                const double dbc = d2(idx[1], idx[2]);
                const double dca = d2(idx[2], idx[0]);
                int tl = idx[2], p1 = idx[0], p2 = idx[1];
                double hyp2 = dab, s1 = dca, s2 = dbc;
                if (dbc >= dab && dbc >= dca) { tl = idx[0]; p1 = idx[1]; p2 = idx[2]; hyp2 = dbc; s1 = dab; s2 = dca; }
                else if (dca >= dab && dca >= dbc) { tl = idx[1]; p1 = idx[0]; p2 = idx[2]; hyp2 = dca; s1 = dab; s2 = dbc; }

                if (s1 < 36.0 || s2 < 36.0) continue;
                const double len1 = std::sqrt(s1);
                const double len2 = std::sqrt(s2);
                const double ratio = (len1 > len2) ? (len1 / len2) : (len2 / len1);
                if (ratio > 1.55) continue;
                const double pyth_err = std::abs(hyp2 - (s1 + s2)) / (s1 + s2);
                if (pyth_err > 0.35) continue;

                // Orientace pres vektorovy soucin (TL -> TR) x (TL -> BL) > 0 v obrazovych souradnicich (y dolu).
                const double v1x = centers[p1].x - centers[tl].x;
                const double v1y = centers[p1].y - centers[tl].y;
                const double v2x = centers[p2].x - centers[tl].x;
                const double v2y = centers[p2].y - centers[tl].y;
                const double cross = v1x * v2y - v1y * v2x;
                if (std::abs(cross) < 1e-3) continue;
                const int tr = (cross > 0.0) ? p1 : p2;
                const int bl = (cross > 0.0) ? p2 : p1;
                const double vote_bonus = 1.0 / static_cast<double>(centers[i].votes + centers[j].votes + centers[k].votes);
                triads.push_back(TriadCandidate{tl, tr, bl, pyth_err + (ratio - 1.0) * 0.5 + vote_bonus});
            }
        }
    }

    std::sort(triads.begin(), triads.end(), [](const TriadCandidate& a, const TriadCandidate& b) {
        return a.score < b.score;
    });

    Result<std::string> last_err = makeError(ErrorCode::NotFound, "decodeQrImageGrayscale: no valid QR decoded");
    for (const TriadCandidate& trd : triads) {
        const auto& tl = centers[static_cast<size_t>(trd.tl)];
        const auto& tr = centers[static_cast<size_t>(trd.tr)];
        const auto& bl = centers[static_cast<size_t>(trd.bl)];

        const double dist_top = std::hypot(tr.x - tl.x, tr.y - tl.y);
        const double dist_left = std::hypot(bl.x - tl.x, bl.y - tl.y);
        const double mod_size = (tl.module_size + tr.module_size + bl.module_size) / 3.0;
        const double est_dim = ((dist_top + dist_left) * 0.5) / mod_size + 7.0;
        const int est_ver = std::clamp(static_cast<int>(std::lround((est_dim - 17.0) / 4.0)), 1, 20);

        // Zkusime odhadnutou verzi i sousedni +-1 kvuli perspektivnimu zkresleni kamery.
        const int candidates[3] = {est_ver, std::max(1, est_ver - 1), std::min(20, est_ver + 1)};
        for (int ci = 0; ci < 3; ++ci) {
            const int ver = candidates[ci];
            if (ci > 0 && ver == candidates[0]) continue;
            if (ci == 2 && ver == candidates[1]) continue;

            const int dim = 17 + 4 * ver;
            const double par_x = tr.x - tl.x + bl.x;
            const double par_y = tr.y - tl.y + bl.y;

            double src_u[4] = {3.5, static_cast<double>(dim) - 3.5, 3.5, static_cast<double>(dim) - 3.5};
            double src_v[4] = {3.5, 3.5, static_cast<double>(dim) - 3.5, static_cast<double>(dim) - 3.5};
            double dst_x[4] = {tl.x, tr.x, bl.x, par_x};
            double dst_y[4] = {tl.y, tr.y, bl.y, par_y};

            auto sample_and_decode = [&](const double su[4], const double sv[4],
                                         const double dx[4], const double dy[4]) -> Result<std::string> {
                detail::QrHomography H;
                if (!detail::qrSolveHomography(su, sv, dx, dy, H)) {
                    return makeError(ErrorCode::Format, "homography singular");
                }
                std::vector<uint8_t> grid(static_cast<size_t>(dim * dim), 0);
                for (int my = 0; my < dim; ++my) {
                    for (int mx = 0; mx < dim; ++mx) {
                        static constexpr double kOffX[5] = {0.0, -0.18, 0.18, 0.0, 0.0};
                        static constexpr double kOffY[5] = {0.0, 0.0, 0.0, -0.18, 0.18};
                        int dark_votes = 0;
                        for (int s = 0; s < 5; ++s) {
                            double px = 0.0, py = 0.0;
                            H.map(static_cast<double>(mx) + 0.5 + kOffX[s],
                                  static_cast<double>(my) + 0.5 + kOffY[s], px, py);
                            const int ix = std::clamp(static_cast<int>(std::lround(px)), 0, width - 1);
                            const int iy = std::clamp(static_cast<int>(std::lround(py)), 0, height - 1);
                            if (bin[static_cast<size_t>(iy * width + ix)] != 0) ++dark_votes;
                        }
                        grid[static_cast<size_t>(my * dim + mx)] = (dark_votes >= 3) ? 1u : 0u;
                    }
                }
                return decodeQrModules(grid.data(), dim);
            };

            if (ver >= 2) {
                const double scale = static_cast<double>(dim - 10) / static_cast<double>(dim - 7);
                const double est_ax = tl.x + (par_x - tl.x) * scale;
                const double est_ay = tl.y + (par_y - tl.y) * scale;
                double ax = 0.0, ay = 0.0;
                if (detail::qrFindAlignmentNear(bin.data(), width, height, est_ax, est_ay, mod_size, ax, ay)) {
                    const double su_a[4] = {3.5, static_cast<double>(dim) - 3.5, 3.5, static_cast<double>(dim) - 6.5};
                    const double sv_a[4] = {3.5, 3.5, static_cast<double>(dim) - 3.5, static_cast<double>(dim) - 6.5};
                    const double dx_a[4] = {tl.x, tr.x, bl.x, ax};
                    const double dy_a[4] = {tl.y, tr.y, bl.y, ay};
                    Result<std::string> res_a = sample_and_decode(su_a, sv_a, dx_a, dy_a);
                    if (res_a.ok()) return res_a;
                    last_err = std::move(res_a);
                }
            }

            Result<std::string> res_p = sample_and_decode(src_u, src_v, dst_x, dst_y);
            if (res_p.ok()) return res_p;
            last_err = std::move(res_p);
        }
    }

    return last_err;
}

// Dekoduje QR kod z 8bitoveho RGBA8 snimku (`rgba`, `stride_bytes` == 0 => `width * 4`).
// Vlakno: libovolne. Chyba: InvalidArgument, NotFound, Format, VerificationFailed.
inline Result<std::string> decodeQrImageRgba(const uint8_t* rgba, int width, int height, int stride_bytes = 0) {
    if (rgba == nullptr || width < 21 || height < 21 || width > kQrMaxImageSide || height > kQrMaxImageSide) {
        return makeError(ErrorCode::InvalidArgument, "decodeQrImageRgba: invalid dimensions");
    }
    if (stride_bytes <= 0) stride_bytes = width * 4;   // width <= 4096: bez preteceni
    if (stride_bytes < width * 4) {
        return makeError(ErrorCode::InvalidArgument, "decodeQrImageRgba: stride_bytes < width * 4");
    }
    std::vector<uint8_t> luma(static_cast<size_t>(width) * static_cast<size_t>(height), 0);
    for (int y = 0; y < height; ++y) {
        const uint8_t* row = rgba + static_cast<size_t>(y) * static_cast<size_t>(stride_bytes);
        uint8_t* dst = luma.data() + static_cast<size_t>(y) * static_cast<size_t>(width);
        for (int x = 0; x < width; ++x) {
            const uint32_t r = row[4 * x + 0];
            const uint32_t g = row[4 * x + 1];
            const uint32_t b = row[4 * x + 2];
            dst[x] = static_cast<uint8_t>((77u * r + 150u * g + 29u * b + 128u) >> 8);
        }
    }
    return decodeQrImageGrayscale(luma.data(), width, height, width);
}

}  // namespace ithaca::view
