// @component gui
// @purpose   Vnitrni cast pisem: nacteni zabudovanych pisem a systemoveho fallbacku do atlasu ImGui, vypocet HiDPI meritka a prevod role pisma (FontSpec).
// @depends   view
// @thread    gui
//
// Vnitrni hlavicka vrstvy gui. Pisma (Inter, JetBrains Mono, Barlow Condensed) jsou zabudovana v
// binarce (src/gui/CMakeLists.txt je pri prekladu prevede nastrojem binary_to_compressed_c z ImGui);
// pokud je na disku pritomen systemovy fallback font OS, slouci se pro chybejici symboly.
#pragma once

#include <ithaca/view/style.h>

#include <imgui.h>

namespace ithaca::gui {

// Pismo ImGui a velikost v logickych bodech, kterou se ma kreslit.
struct ResolvedFont {
    ImFont* font = nullptr;
    float   size = 13.f;
};

// Vypocte vychozi meritko rozhrani (uiScale) z pomeru pixelu okna (SDL_GetWindowPixelDensity) a
// meritka displeje (SDL_GetWindowDisplayScale):
//   - macOS Retina / Wayland (pixel_density == 2, display_scale == 2) -> 1.0 (okno je v bodech)
//   - Windows / X11 HiDPI 150-200 % (pixel_density == 1, display_scale == 1.5..2.0) -> 1.5..2.0
// Vlakno: libovolne. Chybu nehlasi.
float computeDisplayUiScale(float pixel_density, float display_scale);

// Vypocte meritko fyzicke rasterizace pisem do atlasu (max z pixel_density a display_scale, >= 1).
// Vlakno: libovolne. Chybu nehlasi.
float computeFontRasterScale(float pixel_density, float display_scale);

// Nacte zabudovana pisma (a pripadny systemovy fallback font OS) do atlasu aktualniho kontextu
// ImGui. `raster_scale` = meritko fyzicke rasterizace (Retina 2, Windows 150 % = 1.5): pisma se
// rasterizuji ve fyzickem rozliseni a zobrazuji v logicke velikosti (ostry text). Vola se jednou po
// vzniku kontextu. Vlakno: GUI. Chybu nehlasi (kdyby pismo neslo nacist, pouzije se vestavene).
void loadFonts(float raster_scale);

// Nastavi velikost pisem ImGui podle meritka rozhrani (gui::uiScale) a meritka rasterizace. Vola se
// po loadFonts a pri zmene meritka. Vlakno: GUI. Chybu nehlasi (bez kontextu ImGui nic neudela).
void applyFontScale();

// Pismo a velikost pro roli z motivu (vcetne nasobitele, presne velikosti a rezu).
// Vlakno: GUI. Chybu nehlasi.
ResolvedFont resolveFont(const view::FontSpec& spec);

// Sirka textu v logickych bodech. Vlakno: GUI. Chybu nehlasi (nullptr = 0).
float measureText(const ResolvedFont& font, const char* text);

}  // namespace ithaca::gui
