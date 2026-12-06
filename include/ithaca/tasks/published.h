// @component tasks
// @purpose   Publikovany stav: sluzba vymeni ukazatel na nemenny snimek, ctenar si ho jen zkopiruje.
// @depends   -
// @thread    any
//
// NENI RT-SAFE (kratky zamek, pocitani odkazu). Snimek je NEMENNY: sluzba pro kazdou publikaci
// vytvori novy objekt a starsi nechava ctenarum, dokud ho drzi. Pod zamkem se kopiruje jen
// ukazatel, nikdy data. Cislo verze roste s kazdou publikaci; stranka si pamatuje posledni
// videnou verzi a data prevezme, jen kdyz se zmeni.
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <utility>

namespace ithaca::tasks {

template <class State>
class Published {
public:
    // Vymeni snimek a zvysi verzi; vraci novou verzi. Vlakno: sluzby (jeden zapisovatel). Chybu nehlasi.
    uint64_t publish(std::shared_ptr<const State> state) {
        std::shared_ptr<const State> old;
        uint64_t version = 0;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            old = std::move(state_);
            state_ = std::move(state);
            version = version_.load(std::memory_order_relaxed) + 1;
            version_.store(version, std::memory_order_release);
        }
        return version;   // `old` zanikne mimo zamek (uvolneni velkych dat neblokuje ctenare)
    }

    // Posledni publikovany snimek; nullptr, dokud nic nebylo publikovano.
    // Vlakno: libovolne (i GUI); nikdy neceka na vypocet. Chybu nehlasi.
    std::shared_ptr<const State> latest() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return state_;
    }

    // Snimek a jeho verze najednou (dvojice patri k sobe). Vlakno: libovolne. Chybu nehlasi.
    std::shared_ptr<const State> latest(uint64_t& version) const {
        std::lock_guard<std::mutex> lock(mutex_);
        version = version_.load(std::memory_order_relaxed);
        return state_;
    }

    // Cislo verze (0 = jeste nic). Atomicke cteni. Vlakno: libovolne. Chybu nehlasi.
    uint64_t version() const noexcept { return version_.load(std::memory_order_acquire); }

private:
    mutable std::mutex           mutex_;
    std::shared_ptr<const State> state_;
    std::atomic<uint64_t>        version_{0};
};

}  // namespace ithaca::tasks
