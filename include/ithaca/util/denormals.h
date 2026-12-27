// @component util
// @purpose   Vypnuti denormalnich cisel (flush-to-zero) na aktualnim vlakne - trvale i RAII rozsahem.
// @depends   -
// @thread    audio
//
// Denormalni (subnormalni) cisla vznikaji u doznivajicich signalu (ocasky, rezonance, stav IIR
// filtru) a procesor je pocita 10x az 100x pomaleji -> spicka zateze -> vypadek zvuku "z niceho".
// Flush-to-zero je bere jako nulu (neslysitelne). Nastaveni plati PRO VLAKNO, proto se vola
// na audio vlakne (enableFlushDenormals) nebo po dobu jednoho audio bloku / DSP vypoctu
// (ScopedFlushDenormals). Na nezname architekture funkce i RAII strazce nedelaji nic (vysledky
// zustanou spravne).
#pragma once

#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#  include <xmmintrin.h>   // _mm_getcsr, _mm_setcsr
#  define ITHACA_DENORMALS_X86 1
#elif (defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))) || defined(_M_ARM64)
#  include <cstdint>
#  if defined(_M_ARM64) && !defined(__GNUC__) && !defined(__clang__)
#    include <intrin.h>    // _ReadStatusReg, _WriteStatusReg, _ReadWriteBarrier
#  endif
#  define ITHACA_DENORMALS_ARM64 1
#endif

namespace ithaca::util {

namespace detail {

#if defined(ITHACA_DENORMALS_X86)
// MXCSR bit 15 = FTZ (flush-to-zero); bit 6 = DAZ (denormals-are-zero, vyzaduje SSE2+).
// Ostatni bity MXCSR (rounding mode, masky a sticky flagy vyjimek) se nikdy neprepisuji.
inline constexpr unsigned int kX86DenormalMask =
    0x8000u
#  if defined(__x86_64__) || defined(_M_X64) || defined(__SSE2__)
    | 0x0040u
#  endif
    ;
#elif defined(ITHACA_DENORMALS_ARM64)
// Registr FPCR, bit 24 = FZ (flush-to-zero pro vysledky i vstupy).
inline constexpr std::uint64_t kArm64FpcrFzBit = 1ull << 24;

inline std::uint64_t readArm64Fpcr() noexcept {
#  if defined(__GNUC__) || defined(__clang__)
    std::uint64_t fpcr = 0;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr) : : "memory");
    return fpcr;
#  else
    // ARM64_SYSREG(3, 3, 4, 4, 0) == 0x5A20 (FPCR bez #include <windows.h>).
    constexpr int kFpcrReg = ((3 & 1) << 14) | ((3 & 7) << 11) | ((4 & 0xF) << 7) | ((4 & 0xF) << 3) | 0;
    _ReadWriteBarrier();
    return static_cast<std::uint64_t>(_ReadStatusReg(kFpcrReg));
#  endif
}

inline void writeArm64Fpcr(std::uint64_t fpcr) noexcept {
#  if defined(__GNUC__) || defined(__clang__)
    __asm__ volatile("msr fpcr, %0" : : "r"(fpcr) : "memory");
#  else
    constexpr int kFpcrReg = ((3 & 1) << 14) | ((3 & 7) << 11) | ((4 & 0xF) << 7) | ((4 & 0xF) << 3) | 0;
    _ReadWriteBarrier();
    _WriteStatusReg(kFpcrReg, static_cast<__int64>(fpcr));
    _ReadWriteBarrier();
#  endif
}
#endif

}  // namespace detail

// Zapne flush-to-zero (a na x86 s SSE2+ i denormals-are-zero) na vlakne, ze ktereho je volana.
// Lze volat opakovane, pri jiz zapnutem rezimu nezapisuje do ridiciho registru.
// Vlakno: to, kteremu se ma rezim nastavit; RT-SAFE. Chybu nehlasi.
inline void enableFlushDenormals() noexcept {
#if defined(ITHACA_DENORMALS_X86)
    const unsigned int cur = _mm_getcsr();
    const unsigned int next = cur | detail::kX86DenormalMask;
    if (next != cur) _mm_setcsr(next);
#elif defined(ITHACA_DENORMALS_ARM64)
    const std::uint64_t cur = detail::readArm64Fpcr();
    const std::uint64_t next = cur | detail::kArm64FpcrFzBit;
    if (next != cur) detail::writeArm64Fpcr(next);
#endif
}

// RAII strazce: po dobu sveho zivota zapne flush-to-zero (na x86 s SSE2+ i DAZ) a v destruktoru
// obnovi puvodni stav POUZE techto bitu (rounding mode a sticky exception flagy zustavaji beze zmeny).
// Pri vnoreni (nebo kdyz uz byl rezim zapnuty) nezapisuje do MXCSR/FPCR (zadny pipeline flush).
// Vlakno: libovolne (typicky audio callback / DSP blok); RT-SAFE, bez alokace, noexcept.
class ScopedFlushDenormals final {
public:
    ScopedFlushDenormals() noexcept {
#if defined(ITHACA_DENORMALS_X86)
        const unsigned int cur = _mm_getcsr();
        saved_ = cur & detail::kX86DenormalMask;
        const unsigned int next = cur | detail::kX86DenormalMask;
        if (next != cur) _mm_setcsr(next);
#elif defined(ITHACA_DENORMALS_ARM64)
        const std::uint64_t cur = detail::readArm64Fpcr();
        saved_ = cur & detail::kArm64FpcrFzBit;
        const std::uint64_t next = cur | detail::kArm64FpcrFzBit;
        if (next != cur) detail::writeArm64Fpcr(next);
#endif
    }

    ~ScopedFlushDenormals() noexcept {
#if defined(ITHACA_DENORMALS_X86)
        const unsigned int cur = _mm_getcsr();
        const unsigned int next = (cur & ~detail::kX86DenormalMask) | saved_;
        if (next != cur) _mm_setcsr(next);
#elif defined(ITHACA_DENORMALS_ARM64)
        const std::uint64_t cur = detail::readArm64Fpcr();
        const std::uint64_t next = (cur & ~detail::kArm64FpcrFzBit) | saved_;
        if (next != cur) detail::writeArm64Fpcr(next);
#endif
    }

    ScopedFlushDenormals(const ScopedFlushDenormals&) = delete;
    ScopedFlushDenormals& operator=(const ScopedFlushDenormals&) = delete;
    ScopedFlushDenormals(ScopedFlushDenormals&&) = delete;
    ScopedFlushDenormals& operator=(ScopedFlushDenormals&&) = delete;

private:
#if defined(ITHACA_DENORMALS_X86)
    unsigned int saved_ = 0;
#elif defined(ITHACA_DENORMALS_ARM64)
    std::uint64_t saved_ = 0;
#endif
};

}  // namespace ithaca::util
