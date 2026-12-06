// @component gui
// @purpose   Vnitrni cast motivu: paleta, prevod roli barev (Ink, Paint) na barvu ImGui a styl ovladacu.
// @depends   view
// @thread    gui
//
// Vnitrni hlavicka vrstvy gui (smi vkladat imgui.h). Verejna cast je gui/theme.h.
#pragma once

#include <ithaca/view/style.h>

#include <imgui.h>

namespace ithaca::gui {

// Cely motiv v jedne definici (prevzato z ithaca-legacy lib/ui/theme.h). Barvy jsou 0xRRGGBB.
struct Palette {
    unsigned bezel, canvas_cool, canvas_warm, canvas_peach;                 // ramecek, platno okna
    unsigned panel, trough, hair;                                           // karta, zahloubeni, linka
    unsigned text, text_strong, muted, faint;                               // text (odstupnovany)
    unsigned aqua, cerulean, apricot, rose, lavender, sage, butter, coral;  // akcenty
    unsigned fill;                                                          // vyplnena cast metru
    unsigned sunset;                                                        // pulz vyberu
    bool     dark;                                                          // tmavy motiv (svetly text)
};

// Paleta aktualniho motivu. Vlakno: GUI. Chybu nehlasi.
const Palette& palette();

// Barva ImGui z 0xRRGGBB a pruhlednosti 0..1. Vlakno: libovolne. Chybu nehlasi.
ImU32 colorOf(unsigned rgb, float alpha = 1.f);
// Barva ImGui pro Paint (role z motivu, nebo barva z dat). Vlakno: GUI. Chybu nehlasi.
ImU32 colorOf(const view::Paint& paint);
// Smes dvou barev 0xRRGGBB (t = 0 dava `a`). Vlakno: libovolne. Chybu nehlasi.
unsigned mixRgb(unsigned a, unsigned b, float t);
// Barva akcentu podle poradi (tecka karty): 1 = aqua, 2 = cerulean ... dokola. Vlakno: GUI.
unsigned accentRgb(int order);

// Nastavi styl a barvy ovladacu ImGui podle aktualniho motivu. Vola se po vzniku kontextu ImGui
// a pri kazdem setTheme. Vlakno: GUI. Chybu nehlasi (bez kontextu ImGui nic neudela).
void applyImGuiStyle();

// Rozmer v logickych bodech vynasobeny meritkem rozhrani (uiScale). Kazda pevna velikost widgetu
// jde pres tuto funkci, aby se merena velikost rovnala kreslene. Vlakno: GUI. Chybu nehlasi.
float S(float points);

// Zaobleni karet a ramecku v logickych bodech (pred meritkem).
inline constexpr float kCardRadius = 10.f;
inline constexpr float kFrameRadius = 8.f;
inline constexpr float kPlotRadius = 8.f;

}  // namespace ithaca::gui
