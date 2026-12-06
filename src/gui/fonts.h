// @component gui
// @purpose   Vnitrni cast pisem: nacteni zabudovanych pisem do atlasu ImGui a prevod role pisma (FontSpec) na pismo a velikost.
// @depends   view
// @thread    gui
//
// Vnitrni hlavicka vrstvy gui. Pisma (Inter, JetBrains Mono, Barlow Condensed) jsou zabudovana v
// binarce (src/gui/CMakeLists.txt je pri prekladu prevede nastrojem binary_to_compressed_c z ImGui);
// aplikace za behu zadny soubor pisma nepotrebuje.
#pragma once

#include <ithaca/view/style.h>

#include <imgui.h>

namespace ithaca::gui {

// Pismo ImGui a velikost v logickych bodech, kterou se ma kreslit.
struct ResolvedFont {
    ImFont* font = nullptr;
    float   size = 13.f;
};

// Nacte zabudovana pisma do atlasu aktualniho kontextu ImGui. `pixel_scale` = pomer pixelu ramce k
// logickym bodum (Retina 2): pisma se rasterizuji ve fyzickem rozliseni a zobrazuji v logicke
// velikosti (ostry text). Vola se jednou po vzniku kontextu. Vlakno: GUI. Chybu nehlasi (kdyby
// pismo neslo nacist, pouzije se vestavene pismo ImGui).
void loadFonts(float pixel_scale);

// Nastavi velikost pisem ImGui podle meritka rozhrani (gui::uiScale) a pomeru pixelu. Vola se po
// loadFonts a pri zmene meritka. Vlakno: GUI. Chybu nehlasi (bez kontextu ImGui nic neudela).
void applyFontScale();

// Pismo a velikost pro roli z motivu (vcetne nasobitele, presne velikosti a rezu).
// Vlakno: GUI. Chybu nehlasi.
ResolvedFont resolveFont(const view::FontSpec& spec);

// Sirka textu v logickych bodech. Vlakno: GUI. Chybu nehlasi (nullptr = 0).
float measureText(const ResolvedFont& font, const char* text);

}  // namespace ithaca::gui
