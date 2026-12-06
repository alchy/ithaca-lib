// @component gui
// @purpose   Uloziste vysledku asynchronnich dialogu: cislo dialogu, dokonceni z libovolneho vlakna, vyzvednuti prave jednou.
// @depends   view
// @thread    any
//
// Vnitrni hlavicka vrstvy gui. Systemovy dialog (SDL) vola zpetne volani z libovolneho vlakna;
// to jen ulozi vysledek pod kratkym zamkem. Stranka si ho vyzvedne na vlakne GUI pres
// view::Dialogs::take. Trida nezna SDL, takze jde otestovat bez okna.
#pragma once

#include <ithaca/view/dialogs.h>

#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace ithaca::gui {

class DialogResults {
public:
    // Zalozi novy otevreny dialog a vrati jeho cislo (nikdy 0). Vlakno: GUI. Chybu nehlasi.
    view::DialogId begin() {
        std::lock_guard<std::mutex> lock(mutex_);
        const view::DialogId id = next_id_++;
        open_[id] = Entry{};
        return id;
    }
    // Ulozi vysledek dialogu (prazdny seznam = uzivatel zrusil). Vlakno: LIBOVOLNE, neblokuje.
    // Chybu nehlasi (nezname nebo uz dokoncene cislo se ignoruje).
    void complete(view::DialogId id, std::vector<std::string> paths) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = open_.find(id);
        if (it == open_.end() || it->second.done) return;
        it->second.done = true;
        it->second.paths = std::move(paths);
    }
    // Vyzvedne vysledek: true PRAVE JEDNOU po dokonceni. Vlakno: GUI, neblokuje.
    // Chybu nehlasi (nezname cislo a jeste otevreny dialog vraci false).
    bool take(view::DialogId id, std::vector<std::string>& paths) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = open_.find(id);
        if (it == open_.end() || !it->second.done) return false;
        paths = std::move(it->second.paths);
        open_.erase(it);
        return true;
    }
    // Kolik dialogu ceka na uzivatele nebo na vyzvednuti. Vlakno: libovolne. Chybu nehlasi.
    int pending() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<int>(open_.size());
    }

private:
    struct Entry {
        bool done = false;
        std::vector<std::string> paths;
    };
    mutable std::mutex mutex_;
    std::unordered_map<view::DialogId, Entry> open_;
    view::DialogId next_id_ = 1;
};

}  // namespace ithaca::gui
