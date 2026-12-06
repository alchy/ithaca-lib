// @component gui
// @purpose   Drobne pomucky sdilene soubory implementace view::Ui: prevody typu, popisek s pevnym id, barvy se stylem, kresleni ikon.
// @depends   util, view
// @thread    gui
//
// Vnitrni hlavicka vrstvy gui (smi vkladat imgui.h).
#pragma once

#include "theme_internal.h"

#include <ithaca/util/i18n.h>
#include <ithaca/view/geometry.h>
#include <ithaca/view/style.h>

#include <imgui.h>

#include <string>

namespace ithaca::gui {

// Bod kontraktu -> bod ImGui. Vlakno: libovolne. Chybu nehlasi.
inline ImVec2 toIm(view::Vec p) { return ImVec2(p.x, p.y); }
// Obdelnik ze dvou rohu ImGui. Vlakno: libovolne. Chybu nehlasi.
inline view::Box boxOf(ImVec2 lo, ImVec2 hi) { return {lo.x, lo.y, hi.x - lo.x, hi.y - lo.y}; }

// Popisek widgetu pro ImGui: prelozeny text + pevne id "###w" (identitu dava PushID okolo).
// Vlakno: GUI. Chybu nehlasi (nullptr = prazdny popisek).
inline std::string labelOf(const char* label) {
    std::string out = label ? util::i18n::tr(label) : "";
    out += "###w";
    return out;
}

// Barva s pruhlednosti aktualniho stylu (zakazana skupina je sedsi). Vlakno: GUI. Chybu nehlasi.
inline ImU32 styled(const view::Paint& paint) { return ImGui::GetColorU32(colorOf(paint)); }
// Totez pro barvu 0xRRGGBB. Vlakno: GUI. Chybu nehlasi.
inline ImU32 styledRgb(unsigned rgb, float alpha = 1.f) { return ImGui::GetColorU32(colorOf(rgb, alpha)); }

// Smer kontraktu -> smer ImGui. Vlakno: libovolne. Chybu nehlasi.
inline ImGuiDir dirOf(view::Direction direction) {
    switch (direction) {
        case view::Direction::Left:  return ImGuiDir_Left;
        case view::Direction::Right: return ImGuiDir_Right;
        case view::Direction::Up:    return ImGuiDir_Up;
        case view::Direction::Down:  return ImGuiDir_Down;
    }
    return ImGuiDir_Right;
}

// Nakresli ikonu knihovny do ctverce `box` barvou `color` (cary a jednoduche tvary, bez textury).
// Vlakno: GUI. Chybu nehlasi (Icon::None nekresli nic).
void drawIcon(ImDrawList* draw_list, view::Icon icon, view::Box box, ImU32 color);

}  // namespace ithaca::gui
