// @component util
// @purpose   Zapis a cteni celych cisel bez znamenka (16, 32, 64 bitu) do bajtoveho bufferu v poradi big-endian a little-endian, nezavisle na poradi bajtu procesoru a na zarovnani.
// @depends   -
// @thread    any
//
// Jen C++ (header-only, constexpr): pomocnici pro vlastni binarni formaty a protokoly nad knihovnou
// (hlavicky ramcu, citace, delky). Do C API ani do Pythonu se nevystavuji: volani pres hranici by
// stalo vic nez samotny posun bitu a Python ma modul struct (docs/api/util.md, oddil "Poradi bajtu").
//
// Pravidla:
//   - Ukazatel musi mit k dispozici aspon 2 / 4 / 8 bajtu; funkce delku nekontroluji (jako memcpy).
//     Delku hlida volajici, napr. pred ctenim prijateho ramce.
//   - Zarovnani se nevyzaduje: pracuje se po bajtech, bez reinterpret_cast a bez nedefinovaneho chovani.
//   - Vlakno: libovolne, RT-SAFE (bez alokace, zamku a chyb).
#pragma once

#include <cstdint>

namespace ithaca::util {

// ---- Big-endian (sitove poradi: nejvyssi bajt prvni) -----------------------------------------------

constexpr void putBe16(uint8_t* out, uint16_t value) noexcept {
    out[0] = static_cast<uint8_t>(value >> 8);
    out[1] = static_cast<uint8_t>(value);
}

constexpr void putBe32(uint8_t* out, uint32_t value) noexcept {
    for (int index = 0; index < 4; ++index) out[index] = static_cast<uint8_t>(value >> (24 - 8 * index));
}

constexpr void putBe64(uint8_t* out, uint64_t value) noexcept {
    for (int index = 0; index < 8; ++index) out[index] = static_cast<uint8_t>(value >> (56 - 8 * index));
}

constexpr uint16_t getBe16(const uint8_t* in) noexcept {
    return static_cast<uint16_t>((static_cast<uint16_t>(in[0]) << 8) | in[1]);
}

constexpr uint32_t getBe32(const uint8_t* in) noexcept {
    uint32_t value = 0;
    for (int index = 0; index < 4; ++index) value = (value << 8) | in[index];
    return value;
}

constexpr uint64_t getBe64(const uint8_t* in) noexcept {
    uint64_t value = 0;
    for (int index = 0; index < 8; ++index) value = (value << 8) | in[index];
    return value;
}

// ---- Little-endian (nejnizsi bajt prvni: WAV, ZIP, vetsina souborovych formatu PC) ------------------

constexpr void putLe16(uint8_t* out, uint16_t value) noexcept {
    out[0] = static_cast<uint8_t>(value);
    out[1] = static_cast<uint8_t>(value >> 8);
}

constexpr void putLe32(uint8_t* out, uint32_t value) noexcept {
    for (int index = 0; index < 4; ++index) out[index] = static_cast<uint8_t>(value >> (8 * index));
}

constexpr void putLe64(uint8_t* out, uint64_t value) noexcept {
    for (int index = 0; index < 8; ++index) out[index] = static_cast<uint8_t>(value >> (8 * index));
}

constexpr uint16_t getLe16(const uint8_t* in) noexcept {
    return static_cast<uint16_t>(in[0] | (static_cast<uint16_t>(in[1]) << 8));
}

constexpr uint32_t getLe32(const uint8_t* in) noexcept {
    uint32_t value = 0;
    for (int index = 3; index >= 0; --index) value = (value << 8) | in[index];
    return value;
}

constexpr uint64_t getLe64(const uint8_t* in) noexcept {
    uint64_t value = 0;
    for (int index = 7; index >= 0; --index) value = (value << 8) | in[index];
    return value;
}

}  // namespace ithaca::util
