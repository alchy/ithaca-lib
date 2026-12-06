// @component view
// @purpose   Klaviatura na platne: rozvrzeni klaves (keyBox, keyAt), zvyrazneni hranych not, klik a tah mysi jako noty se silou podle mista stisku.
// @depends   -
// @thread    gui
//
// Puvod: prevzato z okna prehravace ithaca-legacy-wlib (app/gui/widgets/keyboard.h, vetev `window`,
// 2026-12-06) a presunuto do knihovny beze zmeny chovani; drzena klavesa je ve stavu volajiciho
// (KeyboardState) misto volneho int. Hudebni obsah v ni neni - dostane, co ma svitit, a vrati, co
// uzivatel zahral. Ze stranky se pouziva pres Ui::keyboard (view/ui.h):
//
//   view::KeyboardState keys_;                       // stav stranky mezi snimky
//   view::KeyboardOptions options;  options.levels = levels;   // 128 hodnot 0..1
//   const view::KeyboardEvent e = ui.keyboard("keyboard", box, keys_, options);
//   if (e.note_off >= 0) hooks.noteOff(e.note_off);
//   if (e.note_on >= 0)  hooks.noteOn(e.note_on, e.velocity);
//
// Geometrie (keyBox, keyAt) je cista funkce - testy si z ni spocitaji, kam kliknout.
#pragma once

#include <ithaca/view/canvas.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/input.h>
#include <ithaca/view/style.h>

#include <algorithm>
#include <cmath>

namespace ithaca::view {

// Rozsah, tvar a obsah klaviatury. Ukazatele smi byt nullptr (nic nesviti).
struct KeyboardOptions {
    int          first = 21;            // nejnizsi klavesa (MIDI, A0)
    int          last = 108;            // nejvyssi klavesa (C8)
    float        black_height = 0.62f;  // vyska cerne klavesy jako podil vysky klaviatury
    float        black_width = 0.62f;   // sirka cerne klavesy jako podil sirky bile
    const float* levels = nullptr;      // 128 hodnot 0..1: jak silne nota zni (zvyrazneni)
    const bool*  pedal = nullptr;       // 128 priznaku: klavesa pustena, drzi ji pedal
    bool         octave_labels = true;  // popisky C1 .. C8 na spodku bilych klaves
};

// Stav klaviatury mezi snimky (drzi stranka).
struct KeyboardState {
    int held = -1;                      // klavesa drzena mysi (-1 = zadna)
};

// Co uzivatel mysi udelal (-1 = nic). Pri tahu pres klavesy prijde v jednom snimku note_off
// predchozi a note_on nove klavesy.
struct KeyboardEvent {
    int note_on = -1;
    int velocity = 0;                   // 1..127 podle mista stisku (niz na klavese = silneji)
    int note_off = -1;
    int hovered = -1;                   // klavesa pod mysi
};

// Je klavesa cerna? Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline bool isBlackKey(int midi) noexcept {
    switch (((midi % 12) + 12) % 12) {
        case 1: case 3: case 6: case 8: case 10: return true;
        default: return false;
    }
}

namespace detail {

// Pocet bilych klaves v rozsahu first .. midi-1 (index bile klavesy, ktera zacina na `midi`).
inline int whiteIndex(int first, int midi) noexcept {
    int count = 0;
    for (int k = first; k < midi; ++k) {
        if (!isBlackKey(k)) ++count;
    }
    return count;
}

inline float whiteWidth(Box area, const KeyboardOptions& options) noexcept {
    const int whites = whiteIndex(options.first, options.last + 1);
    return whites > 0 ? area.w / static_cast<float>(whites) : 0.f;
}

}  // namespace detail

// Obdelnik klavesy `midi` v klaviature `area`. Mimo rozsah vraci prazdny obdelnik.
// Vlakno: libovolne. Chybu nehlasi.
inline Box keyBox(Box area, int midi, const KeyboardOptions& options = {}) {
    if (midi < options.first || midi > options.last) return {};
    const float ww = detail::whiteWidth(area, options);
    if (isBlackKey(midi)) {
        // Cerna klavesa sedi na hranici mezi predchozi a nasledujici bilou.
        const float edge = area.x + ww * static_cast<float>(detail::whiteIndex(options.first, midi));
        const float bw = ww * options.black_width;
        return {edge - bw * 0.5f, area.y, bw, area.h * options.black_height};
    }
    return {area.x + ww * static_cast<float>(detail::whiteIndex(options.first, midi)), area.y, ww, area.h};
}

// Klavesa pod bodem (cerne maji prednost); -1 = zadna. Vlakno: libovolne. Chybu nehlasi.
inline int keyAt(Box area, Vec pos, const KeyboardOptions& options = {}) {
    if (!area.contains(pos)) return -1;
    for (int k = options.first; k <= options.last; ++k) {
        if (isBlackKey(k) && keyBox(area, k, options).contains(pos)) return k;
    }
    const float ww = detail::whiteWidth(area, options);
    if (ww <= 0.f) return -1;
    const int index = static_cast<int>((pos.x - area.x) / ww);
    int seen = 0;
    for (int k = options.first; k <= options.last; ++k) {
        if (isBlackKey(k)) continue;
        if (seen == index) return k;
        ++seen;
    }
    return -1;
}

// Vykresli klaviaturu na platno a vyhodnoti mys (oblast ukazatele `id` na platne).
// Vlakno: GUI. Chybu nehlasi.
inline KeyboardEvent drawKeyboard(Canvas& canvas, const char* id, Box area, KeyboardState& state, const KeyboardOptions& options = {}) {
    KeyboardEvent event;
    int& held = state.held;

    // Mys: stisk = nota, tah pres klavesy = glissando, pusteni = konec noty.
    const Pointer pointer = canvas.pointer(area, id, 1.e6f);   // tah se nevyhodnocuje prahem
    const int under = pointer.hovered ? keyAt(area, pointer.pos, options) : -1;
    event.hovered = under;
    if (pointer.pressed && pointer.button == MouseLeft && under >= 0) {
        if (held >= 0) event.note_off = held;
        const Box key = keyBox(area, under, options);
        const float depth = key.h > 0.f ? std::clamp((pointer.pos.y - key.y) / key.h, 0.f, 1.f) : 0.5f;
        event.note_on = under;
        event.velocity = std::clamp(static_cast<int>(std::lround(40.f + 87.f * depth)), 1, 127);
        held = under;
    } else if (held >= 0 && pointer.down && under >= 0 && under != held) {
        event.note_off = held;
        event.note_on = under;
        event.velocity = 90;
        held = under;
    } else if (held >= 0 && (pointer.released || !pointer.down)) {
        event.note_off = held;
        held = -1;
    }

    // Kresleni: bile klavesy, pak cerne pres ne.
    canvas.rect(area, Paint(Ink::Trough), 4.f);
    for (int pass = 0; pass < 2; ++pass) {
        const bool black_pass = pass == 1;
        for (int k = options.first; k <= options.last; ++k) {
            if (isBlackKey(k) != black_pass) continue;
            const Box key = keyBox(area, k, options);
            const float level = options.levels && k >= 0 && k < 128 ? std::clamp(options.levels[k], 0.f, 1.f) : 0.f;
            const bool pedal = options.pedal && k >= 0 && k < 128 && options.pedal[k];
            const bool pressed = k == held;
            const Box face = black_pass ? key : key.inset(0.5f, 0.f);
            canvas.rect(face, black_pass ? Paint(Ink::Panel) : Paint(Ink::Text, 0.92f), 2.f, CornersBottom);
            if (level > 0.f || pressed) {
                // Hrana nota: akcent motivu, sila podle hlasitosti (pedal tlumeneji).
                const float alpha = pressed ? 0.95f : (pedal ? 0.35f : 0.35f + 0.6f * level);
                canvas.rect(face, Paint(Ink::Aqua, alpha), 2.f, CornersBottom);
            } else if (k == under) {
                canvas.rect(face, Paint(Ink::Selected, 0.5f), 2.f, CornersBottom);
            }
            if (!black_pass) canvas.line({key.right(), key.y}, {key.right(), key.bottom()}, Paint(Ink::Line), 1.f);
        }
    }
    if (!options.octave_labels) return event;
    // Popisky oktav (C1 .. C8) na spodku bilych klaves.
    for (int k = options.first; k <= options.last; ++k) {
        if (((k % 12) + 12) % 12 != 0) continue;
        const Box key = keyBox(area, k, options);
        const char name[3] = {'C', static_cast<char>('0' + std::clamp(k / 12 - 1, 0, 9)), '\0'};
        canvas.text({key.cx(), key.bottom() - canvas.lineHeight(Font::Label) - 2.f}, name, Paint(Ink::Hint), Font::Label, Align::Center);
    }
    return event;
}

}  // namespace ithaca::view
