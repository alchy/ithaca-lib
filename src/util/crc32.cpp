// @component util
// @purpose   Vypocet CRC-32 metodou slicing-by-8 (8 tabulek, 8 bajtu na krok).
// @depends   -
// @thread    any
//
// Slicing-by-8 je 5x az 8x rychlejsi nez bajtova tabulka (zhruba 2 GB/s na jadro). Vysledek je
// bit po bitu shodny s bajtovou variantou (polynom 0xEDB88320, jako zlib).
#include <ithaca/util/crc32.h>

#include <array>

namespace ithaca::util {

namespace {

using Tables = std::array<std::array<uint32_t, 256>, 8>;

// Tabulky se spocitaji pri prvnim volani (inicializace staticke promenne je vlaknove bezpecna).
const Tables& tables() noexcept {
    static const Tables computed = [] {
        Tables result{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int bit = 0; bit < 8; ++bit) c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            result[0][i] = c;
        }
        for (uint32_t i = 0; i < 256; ++i) {
            for (size_t slice = 1; slice < 8; ++slice) {
                result[slice][i] = (result[slice - 1][i] >> 8) ^ result[0][result[slice - 1][i] & 0xFFu];
            }
        }
        return result;
    }();
    return computed;
}

// Cteni 32 bitu v poradi little-endian (nezavisle na poradi bajtu stroje).
inline uint32_t readLe32(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 |
           static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[3]) << 24;
}

}  // namespace

uint32_t crc32Update(uint32_t crc, const void* data, size_t size) noexcept {
    const Tables& t = tables();
    const uint8_t* p = static_cast<const uint8_t*>(data);
    crc = ~crc;
    while (size >= 8) {
        const uint32_t a = readLe32(p) ^ crc;
        const uint32_t b = readLe32(p + 4);
        crc = t[7][a & 0xFFu] ^ t[6][(a >> 8) & 0xFFu] ^ t[5][(a >> 16) & 0xFFu] ^ t[4][a >> 24] ^
              t[3][b & 0xFFu] ^ t[2][(b >> 8) & 0xFFu] ^ t[1][(b >> 16) & 0xFFu] ^ t[0][b >> 24];
        p += 8;
        size -= 8;
    }
    while (size > 0) {
        crc = t[0][(crc ^ *p) & 0xFFu] ^ (crc >> 8);
        ++p;
        --size;
    }
    return ~crc;
}

}  // namespace ithaca::util
