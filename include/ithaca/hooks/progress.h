// @component hooks
// @purpose   Prubeh dlouhe operace (Progress) s pevnymi buffery: kopie bez alokace kazdy snimek.
// @depends   -
// @thread    any
//
// Progress plni ten, kdo pracuje (uloha, nacitani nastroje), a GUI ho jednou za snimek zkopiruje.
// Proto v nem neni std::string: kopie struktury nealokuje a smi se delat 60x za sekundu.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ithaca::hooks {

// Doplnkovy udaj prubehu ("bytes_loaded" = 1.2e9). `key` je STATICKY retezec (literal).
struct ProgressValue {
    const char* key = nullptr;
    double      value = 0.0;
};

// Prubeh operace. `total == 0` znamena "celkovy rozsah neni znamy" (GUI ukaze bezici pruh).
struct Progress {
    static constexpr int kMaxValues = 4;

    int64_t       done = 0;
    int64_t       total = 0;
    char          phase[24] = {};        // kratke jmeno faze, anglicky ("decode")
    char          message[120] = {};     // posledni zprava pro uzivatele, anglicky (GUI prelozi)
    ProgressValue values[kMaxValues] = {};
    int           value_count = 0;
    bool          running = false;
};

// Podil hotove prace 0..1; 0 kdyz neni znam celkovy rozsah.
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline float progressFraction(const Progress& progress) noexcept {
    if (progress.total <= 0) return 0.f;
    if (progress.done <= 0) return 0.f;
    if (progress.done >= progress.total) return 1.f;
    return static_cast<float>(static_cast<double>(progress.done) / static_cast<double>(progress.total));
}

// Zkopiruje text do pevneho bufferu a vzdy ho ukonci nulou (delsi text se orizne).
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi (nullptr = prazdny text).
inline void copyProgressText(char* buffer, size_t capacity, const char* text) noexcept {
    if (capacity == 0) return;
    if (!text) { buffer[0] = 0; return; }
    size_t length = std::strlen(text);
    if (length >= capacity) length = capacity - 1;
    std::memcpy(buffer, text, length);
    buffer[length] = 0;
}

// Nastavi jmeno faze. Vlakno: libovolne, RT-SAFE. Chybu nehlasi (dlouhy text se orizne).
inline void setProgressPhase(Progress& progress, const char* phase) noexcept {
    copyProgressText(progress.phase, sizeof progress.phase, phase);
}

// Nastavi zpravu. Vlakno: libovolne, RT-SAFE. Chybu nehlasi (dlouhy text se orizne).
inline void setProgressMessage(Progress& progress, const char* message) noexcept {
    copyProgressText(progress.message, sizeof progress.message, message);
}

// Prida nebo prepise doplnkovy udaj podle klice. Vraci false, kdyz uz neni misto (kMaxValues).
// Vlakno: libovolne, RT-SAFE. `key` musi byt staticky retezec.
inline bool setProgressValue(Progress& progress, const char* key, double value) noexcept {
    if (!key) return false;
    for (int i = 0; i < progress.value_count; ++i) {
        if (std::strcmp(progress.values[i].key, key) == 0) { progress.values[i].value = value; return true; }
    }
    if (progress.value_count >= Progress::kMaxValues) return false;
    progress.values[progress.value_count].key = key;
    progress.values[progress.value_count].value = value;
    ++progress.value_count;
    return true;
}

// Najde doplnkovy udaj podle klice; kdyz chybi, vrati `fallback`.
// Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline double progressValue(const Progress& progress, const char* key, double fallback = 0.0) noexcept {
    if (!key) return fallback;
    for (int i = 0; i < progress.value_count; ++i) {
        if (std::strcmp(progress.values[i].key, key) == 0) return progress.values[i].value;
    }
    return fallback;
}

}  // namespace ithaca::hooks
