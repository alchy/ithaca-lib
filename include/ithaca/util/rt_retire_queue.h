// @component util
// @purpose   Bezzamkova fronta odlozeneho uvolnovani ukazatelu (RT-SAFE push, ne-RT collect).
// @depends   -
// @thread    any
//
// Pro predavani starych objektu z real-time (audio) vlakna na ne-RT vlakno, ktere je muze bezpecne
// uvolnit pres `delete`. Audio vlakno nesmi volat `delete` primo (alokator muze zamykat); misto toho
// odevzda ukazatel do RtRetireQueue::push() a pozdeji na ne-RT vlakne zavola collect().
//
// Vlastnictvi:
// - push(ptr) == true  -> fronta prebira vlastnictvi a uvolni ukazatel pres skalarni `delete` v collect()
//                         nebo v destruktoru (pro ptr == nullptr vraci true a nic neuklada).
// - push(ptr) == false -> fronta je plna; vlastnictvi zustava volajicimu (ukazatel se neuvolnuje).
// Predavejte vyhradne ukazatele alokovane skalarnim `new` (nikoli `new[]` ani zasobnik).
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace ithaca::util {

template <class T, std::size_t N>
class RtRetireQueue final {
    static_assert(N > 0, "RtRetireQueue vyzaduje kapacitu N > 0");
    static_assert(std::atomic<T*>::is_always_lock_free,
                  "RtRetireQueue vyzaduje vzdy lock-free std::atomic<T*>");

public:
    RtRetireQueue() noexcept = default;

    // NENI RT-SAFE (vola delete pro vsechny zbyvajici ukazatele ve fronte).
    ~RtRetireQueue() noexcept { (void)collect(); }

    RtRetireQueue(const RtRetireQueue&) = delete;
    RtRetireQueue& operator=(const RtRetireQueue&) = delete;
    RtRetireQueue(RtRetireQueue&&) = delete;
    RtRetireQueue& operator=(RtRetireQueue&&) = delete;

    // Kapacita fronty (maximalni pocet soucasne odlozenych ukazatelu).
    static constexpr std::size_t capacity() noexcept { return N; }

    // Odevzda ukazatel k pozdejsimu uvolneni pres `delete`.
    // - ptr == nullptr: okamzite vrati true, nezabira zadny slot.
    // - uspech (true):  fronta prebira vlastnictvi ukazatele.
    // - plno (false):   vlastnictvi zustava volajicimu.
    // Vlakno: libovolne, MPMC-safe, RT-SAFE (bezzamkove, bez alokace, noexcept).
    [[nodiscard]] bool push(T* ptr) noexcept {
        if (ptr == nullptr) return true;
        for (std::atomic<T*>& slot : slots_) {
            // Pouze cteni pred CAS setri cache line pri obsazenych slotech.
            if (slot.load(std::memory_order_relaxed) != nullptr) continue;
            T* expected = nullptr;
            if (slot.compare_exchange_strong(
                    expected, ptr, std::memory_order_release, std::memory_order_relaxed)) {
                return true;
            }
        }
        return false;
    }

    // Uvolni (pres `delete`) vsechny aktualne odlozene ukazatele a vrati jejich pocet.
    // NENI RT-SAFE (vola delete -> alokator a destruktor T).
    // Vlakno: libovolne ne-RT vlakno (bezpecne i soubezne z vice konzumentu - MPMC-safe).
    std::size_t collect() noexcept {
        static_assert(sizeof(T) > 0, "RtRetireQueue::collect vyzaduje uplny typ T");
        static_assert(std::is_nothrow_destructible_v<T>,
                      "RtRetireQueue::collect vyzaduje typ T s noexcept destruktorem");
        std::size_t freed = 0;
        for (std::atomic<T*>& slot : slots_) {
            if (slot.load(std::memory_order_relaxed) == nullptr) continue;
            T* ptr = slot.exchange(nullptr, std::memory_order_acquire);
            if (ptr != nullptr) {
                delete ptr;
                ++freed;
            }
        }
        return freed;
    }

private:
    std::array<std::atomic<T*>, N> slots_{};
};

}  // namespace ithaca::util
