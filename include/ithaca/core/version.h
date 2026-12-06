// @component core
// @purpose   Verze knihovny ithaca-lib: cisla verze a funkce vracejici retezec verze.
// @depends   -
// @thread    any
//
// Jediny zdroj pravdy o verzi knihovny. Korenovy CMakeLists.txt si cisla cte z techto tri
// radku #define (proto musi zustat ve tvaru "#define JMENO <cislo>").
#pragma once

#define ITHACA_LIB_VERSION_MAJOR 0
#define ITHACA_LIB_VERSION_MINOR 1
#define ITHACA_LIB_VERSION_PATCH 0

namespace ithaca::core {

// Verze prelozene knihovny jako text "MAJOR.MINOR.PATCH", napr. "0.1.0".
// Vraci ukazatel na staticky retezec (plati po celou dobu behu, nic se nealokuje).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
const char* versionString() noexcept;

// Jednotliva cisla verze prelozene knihovny. Oproti makrum vyse rikaji, s cim byla knihovna
// skutecne prelozena (makra rikaji, proti jakym hlavickam se preklada aplikace).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
int versionMajor() noexcept;
int versionMinor() noexcept;
int versionPatch() noexcept;

}  // namespace ithaca::core
