// @component util
// @purpose   Vypnuti denormalnich cisel (flush-to-zero) na aktualnim vlakne - pro audio vlakno.
// @depends   -
// @thread    audio
//
// Denormalni (subnormalni) cisla vznikaji u doznivajicich signalu (ocasky, rezonance, stav IIR
// filtru) a procesor je pocita 10x az 100x pomaleji -> spicka zateze -> vypadek zvuku "z niceho".
// Flush-to-zero je bere jako nulu (neslysitelne). Nastaveni plati PRO VLAKNO, proto se vola
// na audio vlakne. Na nezname architekture funkce nedela nic (vysledky zustanou spravne).
#pragma once

#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#  include <pmmintrin.h>   // _MM_SET_DENORMALS_ZERO_MODE (DAZ)
#  include <xmmintrin.h>   // _MM_SET_FLUSH_ZERO_MODE (FTZ)
#  define ITHACA_DENORMALS_X86 1
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
#  include <cstdint>
#  define ITHACA_DENORMALS_ARM64 1
#endif

namespace ithaca::util {

// Zapne flush-to-zero (a na x86 i denormals-are-zero) na vlakne, ze ktereho je volana.
// Lze volat opakovane, je levna. Vlakno: to, kteremu se ma rezim nastavit; RT-SAFE.
// Chybu nehlasi.
inline void enableFlushDenormals() noexcept {
#if defined(ITHACA_DENORMALS_X86)
    _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
    _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#elif defined(ITHACA_DENORMALS_ARM64)
    // Registr FPCR, bit 24 = FZ (flush-to-zero pro vysledky i vstupy).
    uint64_t fpcr = 0;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
    fpcr |= (1ull << 24);
    __asm__ volatile("msr fpcr, %0" : : "r"(fpcr));
#endif
}

}  // namespace ithaca::util
