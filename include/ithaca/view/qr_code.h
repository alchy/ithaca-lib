// @component view
// @purpose   Deterministicky ISO/IEC 18004 QR Code generator (Byte mode, verze 1..20, Reed-Solomon ECC M/L, masky 0..7) a vykresleni na Canvas / Ui.
// @depends   core
// @thread    any
//
// Cisty bez-zavislostni koder standardnich QR kodu podle ISO/IEC 18004:
//   * rezim Byte (indikator 0100) pro libovolny UTF-8 text nebo binarni payload;
//   * automaticka volba nejmensi verze 1..20 (21x21 az 97x97 modulu):
//       - QrEcc::Medium (M, ~15 % oprava): az 666 bajtu ve verzi 20,
//       - QrEcc::Low    (L, ~7 % oprava):  az 858 bajtu ve verzi 20,
//       - QrEcc::Auto   (vychozi):         preferuje Medium (do 666 B), pro 667..858 B prepne na Low;
//   * Reed-Solomon kodovani v GF(2^8) s prokladanim bloku, BCH(15, 5) format info, BCH(18, 6)
//     version info (pro verze 7..20) a deterministicky vyber optimalni masky 0..7 podle 4 pravidel
//     penalizace ISO/IEC 18004.
//
// Vykresleni na Canvas / Ui (drawQrCode, qrCodeWidget) pouziva vzdy klidne svetle pozadi #EEEEEE
// s 4-modulovou quiet zonou a ostre tmave moduly #121316 zarovnane na cele body, takze je kod
// spolehlive citelny fotoaparatem telefonu v tmavem i svetlem motivu.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/view/canvas.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/style.h>
#include <ithaca/view/ui.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::view {

// Uroven opravy chyb QR kodu podle ISO/IEC 18004.
enum class QrEcc : uint8_t {
    Auto = 0,    // preferuje Medium (do 666 B), pro delsi data az do 858 B prepne na Low
    Low = 1,     // L (~7 % oprava, kapacita az 858 B ve verzi 20)
    Medium = 2,  // M (~15 % oprava, kapacita az 666 B ve verzi 20)
};

// Vysledna matice QR kodu (bez quiet zony).
struct QrMatrix {
    int   version = 0;               // 1..20
    int   size = 0;                  // pocet modulu na hrane (17 + 4 * version, tj. 21..97)
    int   mask = 0;                  // vybrana maska 0..7
    QrEcc ecc = QrEcc::Medium;       // skutecne pouzita uroven (Low nebo Medium)
    std::vector<uint8_t> modules;    // size * size hodnot (0 = svetly, 1 = tmavy)

    // true = modul na souradnici (x, y) je tmavy; mimo rozsah vraci false.
    // Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
    bool module(int x, int y) const noexcept {
        if (x < 0 || y < 0 || x >= size || y >= size) return false;
        return modules[static_cast<size_t>(y * size + x)] != 0;
    }
};

namespace detail {

inline constexpr int kQrMinVersion = 1;
inline constexpr int kQrMaxVersion = 20;

// Tabulky ISO/IEC 18004 Table 9 pro verze 1..20 (index 0 nevyuzit, indexy 1..20 = verze).
inline constexpr int kEccCodewordsPerBlockLow[21] = {
    0, 7, 10, 15, 20, 26, 18, 20, 24, 30, 18, 20, 24, 26, 30, 22, 24, 28, 30, 28, 28,
};
inline constexpr int kNumBlocksLow[21] = {
    0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6, 6, 6, 7, 8,
};
inline constexpr int kEccCodewordsPerBlockMedium[21] = {
    0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26,
};
inline constexpr int kNumBlocksMedium[21] = {
    0, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10, 10, 11, 13, 14, 16,
};

inline int qrEccPerBlock(QrEcc ecc, int version) noexcept {
    return ecc == QrEcc::Low ? kEccCodewordsPerBlockLow[version] : kEccCodewordsPerBlockMedium[version];
}

inline int qrNumBlocks(QrEcc ecc, int version) noexcept {
    return ecc == QrEcc::Low ? kNumBlocksLow[version] : kNumBlocksMedium[version];
}

// Pocet syrovych datovych + ECC modulu ve verzi 1..20 podle ISO/IEC 18004.
inline int qrRawDataModules(int version) noexcept {
    const int size = 17 + 4 * version;
    int total = size * size;
    total -= 3 * 64;                       // 3 findery vcetne separatoru (8x8)
    total -= 2 * (size - 16);              // vodorovny a svisly timing pattern
    total -= 31;                           // 2x 15 bitu format info + 1 dark module
    if (version >= 2) {
        const int num_align = version / 7 + 2;
        // (num_align^2 - 3) zarovnavacich vzoru 5x5; 2*(num_align - 2) z nich lezi na timing care (prekryv 5 modulu).
        total -= (num_align * num_align - 3) * 25;
        total += 2 * (num_align - 2) * 5;
    }
    if (version >= 7) {
        total -= 2 * 18;                   // 2x 6x3 blok version info
    }
    return total;
}

inline int qrTotalCodewords(int version) noexcept {
    return qrRawDataModules(version) / 8;
}

inline int qrDataCodewords(QrEcc ecc, int version) noexcept {
    return qrTotalCodewords(version) - qrEccPerBlock(ecc, version) * qrNumBlocks(ecc, version);
}

inline int qrByteCountBits(int version) noexcept {
    return version <= 9 ? 8 : 16;
}

// Maximalni pocet bajtu v Byte mode pro danou verzi a ECC.
inline size_t qrByteCapacity(QrEcc ecc, int version) noexcept {
    const int data_bits = qrDataCodewords(ecc, version) * 8;
    const int header_bits = 4 + qrByteCountBits(version);
    return data_bits > header_bits ? static_cast<size_t>((data_bits - header_bits) / 8) : 0u;
}

// Nasobeni v konecnem telesu GF(2^8) s primitivnim polynomem x^8 + x^4 + x^3 + x^2 + 1 (0x11D).
inline uint8_t qrGfMul(uint8_t x, uint8_t y) noexcept {
    uint8_t z = 0;
    for (int i = 7; i >= 0; --i) {
        z = static_cast<uint8_t>((z << 1) ^ ((z >> 7) * 0x1Du));
        z ^= static_cast<uint8_t>(((y >> i) & 1u) * x);
    }
    return z;
}

// Generujici polynom Reed-Solomon stupne `degree` (bez vedouciho clenu 1*x^degree).
inline std::vector<uint8_t> qrRsDivisor(int degree) {
    std::vector<uint8_t> result(static_cast<size_t>(degree), 0);
    result[static_cast<size_t>(degree - 1)] = 1;
    uint8_t root = 1;
    for (int i = 0; i < degree; ++i) {
        for (int j = 0; j < degree; ++j) {
            result[static_cast<size_t>(j)] = qrGfMul(result[static_cast<size_t>(j)], root);
            if (j + 1 < degree) result[static_cast<size_t>(j)] ^= result[static_cast<size_t>(j + 1)];
        }
        root = qrGfMul(root, 0x02);
    }
    return result;
}

// Zbytek po deleni polynomu `data * x^degree` generujicim polynomem `divisor`.
inline std::vector<uint8_t> qrRsRemainder(const uint8_t* data, size_t data_len, const std::vector<uint8_t>& divisor) {
    std::vector<uint8_t> result(divisor.size(), 0);
    for (size_t i = 0; i < data_len; ++i) {
        const uint8_t factor = data[i] ^ result.front();
        result.erase(result.begin());
        result.push_back(0);
        for (size_t j = 0; j < divisor.size(); ++j) {
            result[j] ^= qrGfMul(divisor[j], factor);
        }
    }
    return result;
}

// Souradnice stredu zarovnavacich vzoru pro verze 2..20 (ISO/IEC 18004 Annex E).
inline std::vector<int> qrAlignmentPositions(int version) {
    if (version <= 1) return {};
    const int num_align = version / 7 + 2;
    const int size = 17 + 4 * version;
    const int step = ((version * 4 + num_align * 2 + 1) / (num_align * 2 - 2)) * 2;
    std::vector<int> out(static_cast<size_t>(num_align), 6);
    int pos = size - 7;
    for (int i = num_align - 1; i >= 1; --i) {
        out[static_cast<size_t>(i)] = pos;
        pos -= step;
    }
    return out;
}

struct QrBuilder {
    int version = 1;
    int size = 21;
    QrEcc ecc = QrEcc::Medium;
    std::vector<uint8_t> modules;
    std::vector<uint8_t> is_function;

    QrBuilder(int v, QrEcc level)
        : version(v),
          size(17 + 4 * v),
          ecc(level),
          modules(static_cast<size_t>(size * size), 0),
          is_function(static_cast<size_t>(size * size), 0) {}

    void setFunctionModule(int x, int y, bool dark) {
        const size_t idx = static_cast<size_t>(y * size + x);
        modules[idx] = dark ? 1u : 0u;
        is_function[idx] = 1u;
    }

    bool get(int x, int y) const noexcept {
        return modules[static_cast<size_t>(y * size + x)] != 0;
    }

    void drawFinderPattern(int cx, int cy) {
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                const int x = cx + dx;
                const int y = cy + dy;
                if (x < 0 || x >= size || y < 0 || y >= size) continue;
                const int dist = std::max(std::abs(dx), std::abs(dy));
                setFunctionModule(x, y, dist != 2 && dist != 4);
            }
        }
    }

    void drawAlignmentPattern(int cx, int cy) {
        for (int dy = -2; dy <= 2; ++dy) {
            for (int dx = -2; dx <= 2; ++dx) {
                const int dist = std::max(std::abs(dx), std::abs(dy));
                setFunctionModule(cx + dx, cy + dy, dist != 1);
            }
        }
    }

    void drawFormatBits(int mask) {
        // Format ECC bits: Level L = 01 (1), Level M = 00 (0) podle ISO/IEC 18004 Table 25.
        const uint32_t ecc_bits = (ecc == QrEcc::Low) ? 1u : 0u;
        const uint32_t data = (ecc_bits << 3) | static_cast<uint32_t>(mask);
        uint32_t rem = data;
        for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537u);
        const uint32_t bits = ((data << 10) | rem) ^ 0x5412u;

        auto bit_at = [bits](int i) { return ((bits >> i) & 1u) != 0u; };

        // Prvni kopie kolem leveho horniho finderu.
        for (int i = 0; i <= 5; ++i) setFunctionModule(8, i, bit_at(i));
        setFunctionModule(8, 7, bit_at(6));
        setFunctionModule(8, 8, bit_at(7));
        setFunctionModule(7, 8, bit_at(8));
        for (int i = 9; i < 15; ++i) setFunctionModule(14 - i, 8, bit_at(i));

        // Druha kopie (pravy horni a levy dolni okraj) + dark module.
        for (int i = 0; i < 8; ++i) setFunctionModule(size - 1 - i, 8, bit_at(i));
        for (int i = 8; i < 15; ++i) setFunctionModule(8, size - 15 + i, bit_at(i));
        setFunctionModule(8, size - 8, true);
    }

    void drawVersionBits() {
        if (version < 7) return;
        uint32_t rem = static_cast<uint32_t>(version);
        for (int i = 0; i < 12; ++i) rem = (rem << 1) ^ ((rem >> 11) * 0x1F25u);
        const uint32_t bits = (static_cast<uint32_t>(version) << 12) | rem;
        for (int i = 0; i < 18; ++i) {
            const bool dark = ((bits >> i) & 1u) != 0u;
            const int a = size - 11 + (i % 3);
            const int b = i / 3;
            setFunctionModule(a, b, dark);
            setFunctionModule(b, a, dark);
        }
    }

    void drawFunctionPatterns() {
        for (int i = 0; i < size; ++i) {
            setFunctionModule(6, i, i % 2 == 0);
            setFunctionModule(i, 6, i % 2 == 0);
        }
        drawFinderPattern(3, 3);
        drawFinderPattern(size - 4, 3);
        drawFinderPattern(3, size - 4);

        const std::vector<int> align = qrAlignmentPositions(version);
        const size_t n = align.size();
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                if ((i == 0 && j == 0) || (i == 0 && j == n - 1) || (i == n - 1 && j == 0)) continue;
                drawAlignmentPattern(align[i], align[j]);
            }
        }
        drawFormatBits(0);     // rezervuje moduly format info; finalni bity zapise vybrana maska
        drawVersionBits();
    }

    void drawCodewords(const std::vector<uint8_t>& codewords) {
        size_t bit_index = 0;
        const size_t total_bits = codewords.size() * 8;
        bool upward = true;
        for (int right = size - 1; right >= 1; right -= 2) {
            if (right == 6) right = 5;   // preskocit svisly timing pattern
            for (int vert = 0; vert < size; ++vert) {
                const int y = upward ? (size - 1 - vert) : vert;
                for (int j = 0; j < 2; ++j) {
                    const int x = right - j;
                    const size_t idx = static_cast<size_t>(y * size + x);
                    if (is_function[idx] != 0) continue;
                    bool dark = false;
                    if (bit_index < total_bits) {
                        dark = ((codewords[bit_index >> 3] >> (7 - (bit_index & 7))) & 1u) != 0u;
                        ++bit_index;
                    }
                    modules[idx] = dark ? 1u : 0u;
                }
            }
            upward = !upward;
        }
    }

    void applyMask(int mask) {
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                const size_t idx = static_cast<size_t>(y * size + x);
                if (is_function[idx] != 0) continue;
                bool invert = false;
                switch (mask) {
                    case 0: invert = (x + y) % 2 == 0; break;
                    case 1: invert = y % 2 == 0; break;
                    case 2: invert = x % 3 == 0; break;
                    case 3: invert = (x + y) % 3 == 0; break;
                    case 4: invert = (y / 2 + x / 3) % 2 == 0; break;
                    case 5: invert = (x * y) % 2 + (x * y) % 3 == 0; break;
                    case 6: invert = ((x * y) % 2 + (x * y) % 3) % 2 == 0; break;
                    case 7: invert = ((x + y) % 2 + (x * y) % 3) % 2 == 0; break;
                    default: break;
                }
                if (invert) modules[idx] ^= 1u;
            }
        }
    }

    int penaltyScore() const noexcept {
        int penalty = 0;

        // N1: souvisle vodorovne a svisle behy >= 5 modulu stejne barvy.
        for (int y = 0; y < size; ++y) {
            bool color = get(0, y);
            int run = 1;
            for (int x = 1; x < size; ++x) {
                if (get(x, y) == color) {
                    ++run;
                    if (run == 5) penalty += 3;
                    else if (run > 5) ++penalty;
                } else {
                    color = !color;
                    run = 1;
                }
            }
        }
        for (int x = 0; x < size; ++x) {
            bool color = get(x, 0);
            int run = 1;
            for (int y = 1; y < size; ++y) {
                if (get(x, y) == color) {
                    ++run;
                    if (run == 5) penalty += 3;
                    else if (run > 5) ++penalty;
                } else {
                    color = !color;
                    run = 1;
                }
            }
        }

        // N2: bloky 2x2 stejne barvy.
        for (int y = 0; y < size - 1; ++y) {
            for (int x = 0; x < size - 1; ++x) {
                const bool c = get(x, y);
                if (c == get(x + 1, y) && c == get(x, y + 1) && c == get(x + 1, y + 1)) penalty += 3;
            }
        }

        // N3: vzor 1:1:3:1:1 (1011101) s 4 svetlymi moduly na jedne nebo obou stranach.
        for (int y = 0; y < size; ++y) {
            uint32_t bits = 0;
            for (int x = 0; x < size + 4; ++x) {
                const uint32_t b = (x < size && get(x, y)) ? 1u : 0u;
                bits = ((bits << 1) | b) & 0x7FFu;
                if (x >= 6 && (bits == 0x05Du || bits == 0x5D0u)) penalty += 40;
            }
        }
        for (int x = 0; x < size; ++x) {
            uint32_t bits = 0;
            for (int y = 0; y < size + 4; ++y) {
                const uint32_t b = (y < size && get(x, y)) ? 1u : 0u;
                bits = ((bits << 1) | b) & 0x7FFu;
                if (y >= 6 && (bits == 0x05Du || bits == 0x5D0u)) penalty += 40;
            }
        }

        // N4: odchylka pomeru tmavych modulu od 50 % po 5% krocich.
        int dark = 0;
        for (uint8_t m : modules) dark += (m != 0 ? 1 : 0);
        const int total = size * size;
        int k = (std::abs(dark * 20 - total * 10) + total - 1) / total - 1;
        if (k < 0) k = 0;
        penalty += k * 10;
        return penalty;
    }
};

inline std::vector<uint8_t> qrBuildAllCodewords(std::string_view payload, int version, QrEcc ecc) {
    const int data_codewords = qrDataCodewords(ecc, version);
    const size_t capacity_bits = static_cast<size_t>(data_codewords) * 8u;

    std::vector<uint8_t> data;
    data.reserve(static_cast<size_t>(data_codewords));
    size_t bit_len = 0;

    auto append_bits = [&](uint32_t val, int count) {
        for (int i = count - 1; i >= 0; --i) {
            if ((bit_len & 7u) == 0u) data.push_back(0);
            data.back() |= static_cast<uint8_t>(((val >> i) & 1u) << (7u - (bit_len & 7u)));
            ++bit_len;
        }
    };

    // Byte mode header (0100) + delka v bajtech + bajty payloadu.
    append_bits(0x4u, 4);
    append_bits(static_cast<uint32_t>(payload.size()), qrByteCountBits(version));
    for (unsigned char ch : payload) append_bits(ch, 8);

    // Terminator (az 4 nuly) a zarovnani na bajt.
    const int terminator = static_cast<int>(std::min<size_t>(4u, capacity_bits - bit_len));
    append_bits(0u, terminator);
    const int pad_zero_bits = static_cast<int>((8u - (bit_len & 7u)) & 7u);
    append_bits(0u, pad_zero_bits);

    // Pad codewords 0xEC, 0x11 stridave do plne datove kapacity.
    uint8_t pad_byte = 0xECu;
    while (data.size() < static_cast<size_t>(data_codewords)) {
        data.push_back(pad_byte);
        pad_byte ^= (0xECu ^ 0x11u);
    }

    // Rozdeleni na bloky, vypocet Reed-Solomon ECC a prokladani (interleaving).
    const int total_codewords = qrTotalCodewords(version);
    const int num_blocks = qrNumBlocks(ecc, version);
    const int block_ecc_len = qrEccPerBlock(ecc, version);
    const int num_short_blocks = num_blocks - (total_codewords % num_blocks);
    const int short_block_len = total_codewords / num_blocks;
    const int short_data_len = short_block_len - block_ecc_len;

    const std::vector<uint8_t> rs_div = qrRsDivisor(block_ecc_len);
    std::vector<std::vector<uint8_t>> blocks_data(static_cast<size_t>(num_blocks));
    std::vector<std::vector<uint8_t>> blocks_ecc(static_cast<size_t>(num_blocks));

    size_t offset = 0;
    for (int b = 0; b < num_blocks; ++b) {
        const size_t dlen = static_cast<size_t>(short_data_len + (b < num_short_blocks ? 0 : 1));
        blocks_data[static_cast<size_t>(b)].assign(data.begin() + static_cast<std::ptrdiff_t>(offset),
                                                   data.begin() + static_cast<std::ptrdiff_t>(offset + dlen));
        blocks_ecc[static_cast<size_t>(b)] = qrRsRemainder(data.data() + offset, dlen, rs_div);
        offset += dlen;
    }

    std::vector<uint8_t> out;
    out.reserve(static_cast<size_t>(total_codewords));
    const size_t max_data_len = static_cast<size_t>(short_data_len + 1);
    for (size_t i = 0; i < max_data_len; ++i) {
        for (int b = 0; b < num_blocks; ++b) {
            if (i < blocks_data[static_cast<size_t>(b)].size()) {
                out.push_back(blocks_data[static_cast<size_t>(b)][i]);
            }
        }
    }
    for (size_t i = 0; i < static_cast<size_t>(block_ecc_len); ++i) {
        for (int b = 0; b < num_blocks; ++b) {
            out.push_back(blocks_ecc[static_cast<size_t>(b)][i]);
        }
    }
    return out;
}

}  // namespace detail

// Zakoduje `payload` do standardniho ISO/IEC 18004 QR kodu (Byte mode, verze 1..20).
// Vlakno: libovolne. Chyba: InvalidArgument (prazdny payload nebo prekrocena kapacita verze 20).
inline Result<QrMatrix> encodeQrCode(std::string_view payload, QrEcc ecc = QrEcc::Auto) {
    if (payload.empty()) {
        return makeError(ErrorCode::InvalidArgument, "encodeQrCode: payload must not be empty");
    }

    int chosen_version = 0;
    QrEcc chosen_ecc = (ecc == QrEcc::Low) ? QrEcc::Low : QrEcc::Medium;

    auto try_find = [&](QrEcc candidate_ecc) -> int {
        for (int v = detail::kQrMinVersion; v <= detail::kQrMaxVersion; ++v) {
            if (payload.size() <= detail::qrByteCapacity(candidate_ecc, v)) return v;
        }
        return 0;
    };

    if (ecc == QrEcc::Auto) {
        chosen_version = try_find(QrEcc::Medium);
        if (chosen_version > 0) {
            chosen_ecc = QrEcc::Medium;
        } else {
            chosen_version = try_find(QrEcc::Low);
            chosen_ecc = QrEcc::Low;
        }
    } else {
        chosen_version = try_find(chosen_ecc);
    }

    if (chosen_version <= 0) {
        return makeError(ErrorCode::InvalidArgument, "encodeQrCode: payload exceeds QR version 20 capacity");
    }

    detail::QrBuilder base(chosen_version, chosen_ecc);
    base.drawFunctionPatterns();
    const std::vector<uint8_t> codewords = detail::qrBuildAllCodewords(payload, chosen_version, chosen_ecc);
    base.drawCodewords(codewords);

    int best_mask = 0;
    int best_penalty = std::numeric_limits<int>::max();
    std::vector<uint8_t> best_modules;

    for (int mask = 0; mask < 8; ++mask) {
        detail::QrBuilder candidate = base;
        candidate.applyMask(mask);
        candidate.drawFormatBits(mask);
        const int penalty = candidate.penaltyScore();
        if (penalty < best_penalty) {
            best_penalty = penalty;
            best_mask = mask;
            best_modules = std::move(candidate.modules);
        }
    }

    QrMatrix out;
    out.version = chosen_version;
    out.size = base.size;
    out.mask = best_mask;
    out.ecc = chosen_ecc;
    out.modules = std::move(best_modules);
    return out;
}

// Vykresli predem zakodovany QR kod do obdelniku `box`: klidne svetle pozadi #EEEEEE s
// `quiet_modules` (vychozi 4 moduly) a ostre tmave moduly #121316 zarovnane na cele body.
// Vlakno: GUI. Chybu nehlasi.
inline void drawQrCode(Canvas& canvas, Box box, const QrMatrix& qr, int quiet_modules = 4) {
    if (qr.size <= 0 || box.w <= 0.f || box.h <= 0.f) return;
    const int quiet = std::max(0, quiet_modules);
    const int total = qr.size + 2 * quiet;
    const float side = std::floor(std::min(box.w, box.h));
    if (side <= 0.f) return;

    const float bg_x = std::floor(box.x + (box.w - side) * 0.5f);
    const float bg_y = std::floor(box.y + (box.h - side) * 0.5f);
    const Paint light_bg = Paint::data(rgba8(0xEE, 0xEE, 0xEE));
    const Paint dark_mod = Paint::data(rgba8(0x12, 0x13, 0x16));
    canvas.rect({bg_x, bg_y, side, side}, light_bg, 4.f);

    if (side >= static_cast<float>(total)) {
        const int cell = static_cast<int>(std::floor(side / static_cast<float>(total)));
        const float used = static_cast<float>(cell * total);
        const float origin_x = std::floor(bg_x + (side - used) * 0.5f) + static_cast<float>(quiet * cell);
        const float origin_y = std::floor(bg_y + (side - used) * 0.5f) + static_cast<float>(quiet * cell);
        const float cell_f = static_cast<float>(cell);
        for (int y = 0; y < qr.size; ++y) {
            int x = 0;
            while (x < qr.size) {
                if (!qr.module(x, y)) {
                    ++x;
                    continue;
                }
                const int start_x = x;
                while (x < qr.size && qr.module(x, y)) ++x;
                canvas.rect({origin_x + static_cast<float>(start_x * cell),
                             origin_y + static_cast<float>(y * cell),
                             static_cast<float>((x - start_x) * cell),
                             cell_f},
                            dark_mod);
            }
        }
    } else {
        const float step = side / static_cast<float>(total);
        for (int y = 0; y < qr.size; ++y) {
            const float y0 = std::round(bg_y + static_cast<float>(quiet + y) * step);
            const float y1 = std::round(bg_y + static_cast<float>(quiet + y + 1) * step);
            if (y1 <= y0) continue;
            for (int x = 0; x < qr.size; ++x) {
                if (!qr.module(x, y)) continue;
                const float x0 = std::round(bg_x + static_cast<float>(quiet + x) * step);
                const float x1 = std::round(bg_x + static_cast<float>(quiet + x + 1) * step);
                if (x1 > x0) canvas.rect({x0, y0, x1 - x0, y1 - y0}, dark_mod);
            }
        }
    }
}

// Zakoduje `payload` a vykresli QR kod o hrane `size_pt` logickych bodu jako platno v `ui`.
// Vlakno: GUI. Chyba: InvalidArgument (prazdny nebo prilis dlouhy payload).
inline Status qrCodeWidget(Ui& ui, std::string_view id, std::string_view payload, float size_pt, QrEcc ecc = QrEcc::Auto) {
    Result<QrMatrix> qr = encodeQrCode(payload, ecc);
    if (!qr.ok()) return qr.error();
    const float side = std::max(32.f, std::round(size_pt));
    const Vec pos = ui.cursorPos();
    const Box box{pos.x, pos.y, side, side};
    const std::string id_str(id);
    Canvas& surface = ui.canvas(id_str.c_str(), box);
    drawQrCode(surface, box, qr.value());
    ui.setCursorPos(pos);
    ui.spacing(side);
    return okStatus();
}

}  // namespace ithaca::view
