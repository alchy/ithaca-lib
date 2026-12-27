// @component util
// @purpose   Wait-free SPSC trojity buffer (TripleBuffer) pro predavani nejnovejsiho snimku bez zamku.
// @depends   -
// @thread    any
//
// Jeden zapisovatel (producer) publikuje snimky, jeden ctenar (consumer) vzdy vidi nejnovejsi
// dokonceny snimek (latest-wins). Zadny zamek, zadna vnitrni alokace.
//
// Real-time bezpecnost:
// - consume(), read(), current(), hasPending(), prepareWrite(), commitWrite() jsou vzdy wait-free,
//   noexcept a RT-SAFE (0 alokaci).
// - publish() je RT-SAFE pro typy T, jejichz operator= nealokuje a nezamyka (typicky trivialni
//   struktury pevne velikosti).
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace ithaca::util {

// Odhad velikosti cache line pro oddeleni atomickych a lokalnich poli proti false sharingu.
// Apple Silicon (ARM64) ma 128 B cache line, ostatni bezne platformy 64 B.
#if defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))
inline constexpr std::size_t kCacheLineSize = 128;
#else
inline constexpr std::size_t kCacheLineSize = 64;
#endif

#if defined(_MSC_VER)
#  pragma warning(push)
#  pragma warning(disable : 4324)   // structure was padded due to alignment specifier
#endif

template <class T>
class TripleBuffer final {
    static_assert(std::atomic<std::uint8_t>::is_always_lock_free,
                  "TripleBuffer vyzaduje vzdy lock-free std::atomic<uint8_t>");

public:
    // Vychozi konstruktor (jen kdyz je T default-initializable); vsechny tri sloty se hodnotove
    // inicializuji (`T{}`).
    TripleBuffer() requires std::default_initializable<T> = default;

    // Konstruktor s pocatecni hodnotou: vsechny tri sloty zacnou kopii `initial` (funguje i pro
    // typy bez vychoziho konstruktoru).
    explicit TripleBuffer(const T& initial) noexcept(std::is_nothrow_copy_constructible_v<T>)
        : slots_{{Slot{initial}, Slot{initial}, Slot{initial}}} {}

    ~TripleBuffer() = default;

    TripleBuffer(const TripleBuffer&) = delete;
    TripleBuffer& operator=(const TripleBuffer&) = delete;
    TripleBuffer(TripleBuffer&&) = delete;
    TripleBuffer& operator=(TripleBuffer&&) = delete;

    // --- Strana zapisovatele (jedine vlakno: producer) ------------------------------------------

    // Zapise novy snimek (kopie) do zadniho bufferu a atomicky jej publikuje.
    // Pri vyjimce v operator= se commitWrite() nezavola: ctenar stale vidi predchozi platny snimek
    // a invarianty trojiteho bufferu zustanou zachovany.
    void publish(const T& value) noexcept(std::is_nothrow_copy_assignable_v<T>) {
        slots_[writer_idx_].value = value;
        commitWrite();
    }

    // Zapise novy snimek (presun) do zadniho bufferu a atomicky jej publikuje.
    // Pri vyjimce v operator= se commitWrite() nezavola.
    void publish(T&& value) noexcept(std::is_nothrow_move_assignable_v<T>) {
        slots_[writer_idx_].value = std::move(value);
        commitWrite();
    }

    // Vrati odkaz na zadni buffer pro primy in-place zapis pred volanim commitWrite().
    // POZOR: zadni buffer obsahuje 2-generace-stary back-buffer (starsi snimek vraceny od ctenare
    // nebo predchozi neprecteny snimek) - NE posledni publikovany stav! Zapisovatel musi prepsat
    // vsechna pole, na kterych ctenari zalezi (nebo pouzit publish()).
    [[nodiscard]] T& prepareWrite() noexcept {
        return slots_[writer_idx_].value;
    }

    // Zverejni obsah zadniho bufferu (pripraveneho pres prepareWrite()) ctenari a prevezme dalsi
    // volny zadni buffer. Wait-free, RT-SAFE.
    void commitWrite() noexcept {
        // acq_rel je nutne na ARM64: release zverejni zapisy do zadniho bufferu ctenari, acquire
        // zajisti, ze predchozi cteni ctenare z vraceneho bufferu dobehla driv, nez ho zapisovatel
        // prepise.
        const std::uint8_t prev = middle_.exchange(
            static_cast<std::uint8_t>(writer_idx_ | kDirtyBit),
            std::memory_order_acq_rel);
        writer_idx_ = static_cast<std::uint8_t>(prev & kIndexMask);
    }

    // --- Strana ctenare (jedine vlakno: consumer) -----------------------------------------------

    // true = zapisovatel publikoval novejsi snimek, ktery jeste nebyl prevzat pres consume()/read().
    // Wait-free, RT-SAFE.
    [[nodiscard]] bool hasPending() const noexcept {
        return (middle_.load(std::memory_order_acquire) & kDirtyBit) != 0u;
    }

    // Prevezme nejnovejsi publikovany snimek do predniho bufferu. Vraci true, pokud prisel novy
    // snimek, jinak false (predni buffer zustava beze zmeny). Wait-free, RT-SAFE.
    bool consume() noexcept {
        // Rychla cesta bez RMW operace, kdyz neni k dispozici zadny novy snimek.
        if ((middle_.load(std::memory_order_relaxed) & kDirtyBit) == 0u) {
            return false;
        }
        // acq_rel je nutne na ARM64: acquire zviditelni zapisy zapisovatele v prevzatem bufferu,
        // release zverejni, ze ctenar skoncil cteni ze sveho stareho predniho bufferu.
        const std::uint8_t prev = middle_.exchange(reader_idx_, std::memory_order_acq_rel);
        reader_idx_ = static_cast<std::uint8_t>(prev & kIndexMask);
        return true;
    }

    // Prevezme nejnovejsi snimek (pokud existuje) a vrati odkaz na predni buffer. Wait-free, RT-SAFE.
    [[nodiscard]] const T& read() noexcept {
        (void)consume();
        return slots_[reader_idx_].value;
    }

    // Vrati odkaz na naposledy prevzaty snimek bez prepinani bufferu. Wait-free, RT-SAFE.
    [[nodiscard]] const T& current() const noexcept {
        return slots_[reader_idx_].value;
    }

private:
    static constexpr std::uint8_t kIndexMask = 0x03u;
    static constexpr std::uint8_t kDirtyBit = 0x04u;

    struct alignas((std::max)(kCacheLineSize, alignof(T))) Slot {
        T value{};
    };

    std::array<Slot, 3> slots_{};
    alignas(kCacheLineSize) std::atomic<std::uint8_t> middle_{1u};
    alignas(kCacheLineSize) std::uint8_t writer_idx_ = 0u;
    alignas(kCacheLineSize) std::uint8_t reader_idx_ = 2u;
};

#if defined(_MSC_VER)
#  pragma warning(pop)
#endif

}  // namespace ithaca::util
