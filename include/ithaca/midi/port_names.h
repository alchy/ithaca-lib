// @component midi_port
// @purpose   Jmena MIDI portu: zjednoznacneni duplicit a hledani presnou shodou.
// @depends   -
// @thread    any
//
// Funkce jsou ciste (bez ovladace), aby je slo testovat bez RtMidi. Pouziva je adapter
// i falesny adapter; aplikace je potrebuje jen vyjimecne.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace ithaca::midi {

// Zjednoznacni jmena portu: prvni vyskyt zustava beze zmeny, dalsi se stejnym jmenem
// dostanou " #2", " #3", ... (cislo, ktere by se srazilo s existujicim jmenem, se preskoci).
// Index ve vysledku = index portu ve vstupu.
// Vlakno: libovolne, NE zvukove (alokuje). Chyba: zadna.
inline std::vector<std::string> uniqueNames(const std::vector<std::string>& raw) {
    std::vector<std::string> out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        bool duplicate = false;
        for (size_t j = 0; j < i; ++j) {
            if (raw[j] == raw[i]) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) {
            out.push_back(raw[i]);
            continue;
        }
        std::string name;
        for (int k = 2;; ++k) {
            name = raw[i] + " #" + std::to_string(k);
            bool taken = false;
            for (const std::string& used : out) {
                if (used == name) taken = true;
            }
            for (const std::string& other : raw) {
                if (other == name) taken = true; // nekrast jmeno jinemu portu
            }
            if (!taken) break;
        }
        out.push_back(name);
    }
    return out;
}

// Najde port s PRESNE timto jmenem. Zadne hledani podretezce: "loopMIDI Port" nesmi
// otevrit "loopMIDI Port 1".
// Vlakno: libovolne. Chyba: vraci -1, kdyz port se jmenem neexistuje.
inline int findPort(const std::vector<std::string>& ports, const std::string& name) {
    for (size_t i = 0; i < ports.size(); ++i) {
        if (ports[i] == name) return static_cast<int>(i);
    }
    return -1;
}

} // namespace ithaca::midi
