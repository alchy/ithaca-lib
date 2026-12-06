// @component util
// @purpose   Kontrolni soucet CRC-32 (IEEE 802.3, jako zlib a PNG), rychla varianta slicing-by-8.
// @depends   -
// @thread    any
#pragma once

#include <cstddef>
#include <cstdint>

namespace ithaca::util {

// Prubezny vypocet: crc32Update(crc32Update(0, a, n), b, m) == crc32 spojenych dat a + b.
// Vlakno: libovolne, RT-SAFE (bez alokace a zamku; tabulky se pripravi pri prvnim volani
// v procesu - to prvni volani proto udelej mimo audio vlakno). Chybu nehlasi.
uint32_t crc32Update(uint32_t crc, const void* data, size_t size) noexcept;

// CRC-32 jednoho bloku dat. Vlakno: libovolne, RT-SAFE (viz crc32Update). Chybu nehlasi.
inline uint32_t crc32(const void* data, size_t size) noexcept { return crc32Update(0, data, size); }

}  // namespace ithaca::util
