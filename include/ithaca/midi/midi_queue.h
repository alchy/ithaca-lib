// @component midi_port
// @purpose   Bezzamkova fronta udalosti MIDI: vice zapisovatelu, jediny ctenar (zvukove vlakno).
// @depends   -
// @thread    any
//
// Zapisovatele: vlakno MIDI adapteru, GUI, CLI, testy. Ctenar: JEDINE vlakno (zvukove).
// Algoritmus: omezena fronta podle D. Vyukova - zapisovatel si pozici zabere operaci CAS a
// udalost zverejni zapisem poradoveho cisla do sveho policka, takze se dva zapisovatele
// nikdy neperou o totez policko. Plna fronta = udalost se zahodi (push vrati false).
// Zvukove vlakno NIKDY neblokuje. Poradi udalosti jednoho zapisovatele se zachovava.
#pragma once

#include <ithaca/midi/midi_event.h>

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace ithaca::midi {

class Queue {
public:
    // Kapacita fronty (pocet udalosti).
    static constexpr int kSize = 1024;

    // Pripravi prazdnou frontu. Vlakno: libovolne (pred sdilenim fronty). Chyba: zadna.
    Queue() noexcept {
        for (size_t i = 0; i < static_cast<size_t>(kSize); ++i) {
            cells_[i].seq.store(i, std::memory_order_relaxed);
        }
    }

    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    // Vlozi udalost na konec fronty.
    // Vlakno: libovolne, i vice vlaken soucasne; RT-SAFE (bez zamku a alokace).
    // Chyba: vraci false, kdyz je fronta plna - udalost se zahodi.
    bool push(const Event& event) noexcept {
        size_t pos = write_.load(std::memory_order_relaxed);
        Cell* cell = nullptr;
        for (;;) {
            cell = &cells_[pos % static_cast<size_t>(kSize)];
            const size_t seq = cell->seq.load(std::memory_order_acquire);
            const intptr_t diff = static_cast<intptr_t>(seq) - static_cast<intptr_t>(pos);
            if (diff == 0) {
                // Policko je volne: zkus si zabrat pozici.
                if (write_.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed)) break;
            } else if (diff < 0) {
                return false; // plna fronta -> zahodit
            } else {
                pos = write_.load(std::memory_order_relaxed); // predbehl nas jiny zapisovatel
            }
        }
        cell->event = event;
        cell->seq.store(pos + 1, std::memory_order_release); // zverejneni
        return true;
    }

    // Vyjme nejstarsi udalost.
    // Vlakno: JEDINY ctenar (zvukove vlakno); RT-SAFE.
    // Chyba: vraci false, kdyz je fronta prazdna NEBO kdyz zapis dalsi udalosti jeste
    // nedobehl (udalost pak dorazi pri pristim volani).
    bool pop(Event& out) noexcept {
        const size_t pos = read_.load(std::memory_order_relaxed);
        Cell* cell = &cells_[pos % static_cast<size_t>(kSize)];
        const size_t seq = cell->seq.load(std::memory_order_acquire);
        if (static_cast<intptr_t>(seq) - static_cast<intptr_t>(pos + 1) < 0) return false;
        out = cell->event;
        cell->seq.store(pos + static_cast<size_t>(kSize), std::memory_order_release);
        read_.store(pos + 1, std::memory_order_relaxed);
        return true;
    }

private:
    struct Cell {
        std::atomic<size_t> seq{0};
        Event event;
    };
    Cell cells_[kSize];
    alignas(64) std::atomic<size_t> write_{0};
    alignas(64) std::atomic<size_t> read_{0};
};

} // namespace ithaca::midi
