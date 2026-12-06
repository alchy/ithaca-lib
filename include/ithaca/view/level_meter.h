// @component view
// @purpose   Stereo meric hladiny na platne: stupnice dB, pad zobrazene hodnoty, drzeni spicky a znacka prebuzeni; stav mezi snimky (LevelMeterState).
// @depends   -
// @thread    gui
//
// Puvod: prevzato z okna prehravace ithaca-legacy-wlib (app/gui/widgets/level_meter.h, vetev
// `window`, 2026-12-06) a presunuto do knihovny; rozsah stupnice, svisla poloha a casove konstanty
// jsou volby (LevelMeterOptions). Ui::meter je jen mekky pruh 0..1 bez stupnice; tenhle meric je
// pro vystup zvuku. Ze stranky se pouziva pres Ui::levelMeter (view/ui.h):
//
//   view::LevelMeterState meter_;                    // stav stranky mezi snimky
//   ui.levelMeter("out", box, meter_, peak_l, peak_r);   // spicky z posledniho snimku stavu
#pragma once

#include <ithaca/view/canvas.h>
#include <ithaca/view/format.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/style.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace ithaca::view {

// Rozsah stupnice a chovani mericu.
struct LevelMeterOptions {
    float floor_db = -60.f;             // levy (dolni) okraj stupnice [dB]
    float top_db = 3.f;                 // pravy (horni) okraj stupnice [dB]
    bool  scale = true;                 // stupnice dB pod pruhy (u svisleho vedle)
    bool  vertical = false;             // pruhy svisle (zdola nahoru)
    float fall_db_per_s = 24.f;         // pad zobrazene hodnoty
    float hold_s = 1.2f;                // jak dlouho drzi spicka
    float clip_show_s = 1.5f;           // jak dlouho sviti znacka prebuzeni
};

// Linearni amplituda -> pozice na stupnici 0..1. Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
inline float meterPosition(float amplitude, const LevelMeterOptions& options = {}) noexcept {
    const float db = amplitude > 1e-6f ? 20.f * std::log10(amplitude) : -120.f;
    const float range = options.top_db - options.floor_db;
    return range > 0.f ? std::clamp((db - options.floor_db) / range, 0.f, 1.f) : 0.f;
}

// Stav mericu mezi snimky (drzi stranka): zobrazena hodnota s padem, drzena spicka, prebuzeni.
struct LevelMeterState {
    float level[2] = {0.f, 0.f};        // zobrazena hodnota (linearni)
    float hold[2] = {0.f, 0.f};         // drzena spicka (linearni)
    float hold_age[2] = {0.f, 0.f};     // jak dlouho spicka drzi [s]
    float clip_age = 1e6f;              // od posledniho prebuzeni [s]

    // Prevezme spicky snimku (linearni, 1 = 0 dB). Hodnota stoupa hned a klesa plynule.
    // Vlakno: GUI. Chybu nehlasi.
    void update(float peak_l, float peak_r, float delta_s, const LevelMeterOptions& options = {}) noexcept {
        const float peaks[2] = {peak_l, peak_r};
        const float dt = std::clamp(delta_s, 0.f, 0.5f);
        for (int c = 0; c < 2; ++c) {
            const float peak = std::max(0.f, peaks[c]);
            const float fallen = level[c] * std::pow(10.f, -options.fall_db_per_s * dt / 20.f);
            level[c] = std::max(peak, fallen);
            hold_age[c] += dt;
            if (peak >= hold[c] || hold_age[c] > options.hold_s) {
                hold[c] = peak;
                hold_age[c] = 0.f;
            }
            if (peak >= 1.f) clip_age = 0.f;
        }
        clip_age += dt;
    }
    // true = znacka prebuzeni prave sviti. Vlakno: libovolne. Chybu nehlasi.
    bool clipping(const LevelMeterOptions& options = {}) const noexcept { return clip_age < options.clip_show_s; }
};

// Vykresli stereo meric (L, R) podle stavu. Vlakno: GUI. Chybu nehlasi.
inline void drawLevelMeter(Canvas& canvas, Box area, const LevelMeterState& state, const LevelMeterOptions& options = {}) {
    const bool vertical = options.vertical;
    const float label = 16.f;           // misto na popisek kanalu
    const float clip = 10.f;            // znacka prebuzeni
    const float gap = 3.f;
    const float scale_size = options.scale ? 12.f : 0.f;
    // Delka pruhu (osa hodnoty) a tloustka (napric).
    const float along = std::max(0.f, (vertical ? area.h : area.w) - label - clip - 4.f);
    const float across = std::max(4.f, ((vertical ? area.w : area.h) - gap - scale_size) * 0.5f);
    const char* const names[2] = {"L", "R"};
    const float warn_pos = meterPosition(std::pow(10.f, -12.f / 20.f), options);
    const float zero_pos = meterPosition(1.f, options);

    // Usek pruhu od pozice a do b (0..1) jako obdelnik.
    auto segment = [&](int channel, float a, float b) {
        const float offset = static_cast<float>(channel) * (across + gap);
        if (vertical) {
            const float bottom = area.bottom() - label;
            return Box{area.x + offset, bottom - along * b, across, along * (b - a)};
        }
        return Box{area.x + label + along * a, area.y + offset, along * (b - a), across};
    };

    for (int c = 0; c < 2; ++c) {
        const Box bar = segment(c, 0.f, 1.f);
        const Vec name_at = vertical ? Vec{bar.cx(), area.bottom() - label + 2.f}
                                     : Vec{area.x, bar.y + bar.h * 0.5f - canvas.lineHeight(Font::Label) * 0.5f};
        canvas.text(name_at, names[c], Paint(Ink::Label), Font::Label, vertical ? Align::Center : Align::Left);
        canvas.rect(bar, Paint(Ink::Trough), 2.f);
        // Pruh: zelena do -12 dB, zluta do 0 dB, cervena nad 0 dB.
        const float pos = meterPosition(state.level[c], options);
        canvas.rect(segment(c, 0.f, std::min(pos, warn_pos)), Paint(Ink::Sage), 2.f);
        if (pos > warn_pos) canvas.rect(segment(c, warn_pos, std::min(pos, zero_pos)), Paint(Ink::Butter));
        if (pos > zero_pos) canvas.rect(segment(c, zero_pos, pos), Paint(Ink::Error));
        // Drzena spicka: carka napric pruhem.
        if (state.hold[c] > 1e-6f) {
            const Box mark = segment(c, meterPosition(state.hold[c], options), meterPosition(state.hold[c], options));
            if (vertical) canvas.line({mark.x, mark.y}, {mark.right(), mark.y}, Paint(Ink::Text), 1.5f);
            else canvas.line({mark.x, mark.y}, {mark.x, mark.bottom()}, Paint(Ink::Text), 1.5f);
        }
    }

    // Znacka prebuzeni na konci stupnice.
    const Box clip_box = vertical ? Box{area.x, area.y, across * 2.f + gap, clip}
                                  : Box{area.x + label + along + 4.f, area.y, clip, across * 2.f + gap};
    canvas.rect(clip_box, state.clipping(options) ? Paint(Ink::Error) : Paint(Ink::Trough), 2.f);

    if (!options.scale) return;
    // Stupnice dB.
    const float marks[] = {-48.f, -24.f, -12.f, -6.f, 0.f};
    const float base = vertical ? area.x + 2.f * across + gap + 1.f : area.y + 2.f * across + gap + 1.f;
    for (const float db : marks) {
        if (db < options.floor_db || db > options.top_db) continue;
        const float p = meterPosition(std::pow(10.f, db / 20.f), options);
        const std::string text = format("%d", static_cast<int>(db));
        if (vertical) {
            const float y = area.bottom() - label - along * p;
            canvas.line({base, y}, {base + 3.f, y}, Paint(Ink::Line), 1.f);
            canvas.text({base + 5.f, y - canvas.lineHeight(Font::Label) * 0.5f}, text.c_str(), Paint(Ink::Hint), FontSpec(Font::Label, 0.85f));
        } else {
            const float x = area.x + label + along * p;
            canvas.line({x, base}, {x, base + 3.f}, Paint(Ink::Line), 1.f);
            canvas.text({x, base + 2.f}, text.c_str(), Paint(Ink::Hint), FontSpec(Font::Label, 0.85f), Align::Center);
        }
    }
}

}  // namespace ithaca::view
