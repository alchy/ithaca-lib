// @component tasks
// @purpose   Postovni schranka: prikazy z libovolneho vlakna DOVNITR sluzby, kazdy s poradovym cislem.
// @depends   -
// @thread    any
//
// NENI RT-SAFE (zamyka, alokuje). Na audio ceste se pouziva bezzamkova fronta, ne Mailbox.
//
// post() drzi jen kratky zamek a z GUI vlakna neblokuje. Kazdy prikaz dostane poradove cislo
// (1, 2, 3 ...); sluzba hlasi cislo posledniho zapracovaneho prikazu (ServiceStatus::applied_command),
// takze stranka pozna, zda stav uz jeji prikaz odrazi.
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <utility>
#include <vector>

namespace ithaca::tasks {

template <class Command>
class Mailbox {
public:
    // Ulozi prikaz a vrati jeho poradove cislo (od 1). Vlakno: libovolne, neblokuje. Chybu nehlasi.
    uint64_t post(Command command) {
        uint64_t number = 0;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            number = ++last_posted_;
            pending_.push_back(std::move(command));
        }
        arrived_.notify_all();
        return number;
    }

    // Vybere vse, co prislo, v poradi odeslani (prida na konec `out`). `last_number` dostane
    // poradove cislo posledniho vybraneho prikazu. Vraci false, kdyz nic neceka (`out` i
    // `last_number` zustanou beze zmeny). Vlakno: sluzby (jeden ctenar). Chybu nehlasi.
    bool take(std::vector<Command>& out, uint64_t& last_number) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (pending_.empty()) return false;
        for (Command& command : pending_) out.push_back(std::move(command));
        pending_.clear();
        last_number = last_posted_;
        return true;
    }

    // Spi, dokud neco neprijde, nejdele `timeout_ms`. Vraci true, kdyz prikaz ceka.
    // NE Z GUI VLAKNA (blokuje). Vlakno: sluzby. Chybu nehlasi.
    bool waitFor(int timeout_ms) {
        std::unique_lock<std::mutex> lock(mutex_);
        return arrived_.wait_for(lock, std::chrono::milliseconds(timeout_ms), [&] { return !pending_.empty(); });
    }

    // Ceka nejaky prikaz? Vlakno: libovolne. Chybu nehlasi.
    bool pending() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return !pending_.empty();
    }

    // Poradove cislo posledniho odeslaneho prikazu (0 = jeste zadny). Vlakno: libovolne. Chybu nehlasi.
    uint64_t lastPosted() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return last_posted_;
    }

private:
    mutable std::mutex      mutex_;
    std::condition_variable arrived_;
    std::vector<Command>    pending_;
    uint64_t                last_posted_ = 0;
};

}  // namespace ithaca::tasks
