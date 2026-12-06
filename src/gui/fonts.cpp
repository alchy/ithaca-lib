// @component gui
// @purpose   Zabudovana pisma (Inter, JetBrains Mono, Barlow Condensed) a tabulka roli pisem.
// @depends   -
// @thread    gui
//
// Generovane soubory .inl deklaruji pole jako `static`, proto se smeji vlozit jen do tohoto
// jednoho souboru. Licence pisem (SIL OFL) lezi v 3rd-party/fonts/.
#include "fonts.h"

#include <ithaca/gui/theme.h>

#include "InterRegular.inl"
#include "InterMedium.inl"
#include "InterLight.inl"
#include "JetBrainsMono.inl"
#include "BarlowCondensedBold.inl"

#include <cfloat>

namespace ithaca::gui {

namespace {

// Rozsahy znaku: latinka vcetne cestiny, interpunkce, sipky, matematicke a geometricke znaky.
const ImWchar kFullRanges[] = {
    0x0020, 0x00FF, 0x0100, 0x017F, 0x2010, 0x205E, 0x2190, 0x21FF, 0x2200, 0x22FF, 0x25A0, 0x25FF, 0,
};
// Velka pisma (cisla, nadpisy, znacka) nesou jen latinku - atlas zustane maly.
const ImWchar kLatinRanges[] = {0x0020, 0x00FF, 0x0100, 0x017F, 0};

struct RoleFont {
    ImFont* font = nullptr;
    float   size = 13.f;      // logicke body
};

float g_pixel_scale = 1.f;                // pomer pixelu ramce k logickym bodum pri nacteni pisem
constexpr int kRoleCount = 8;             // poradi jako view::Font
RoleFont g_roles[kRoleCount];
RoleFont g_medium;                        // Inter Medium pro rez Medium / Bold

int roleIndex(view::Font role) {
    const int index = static_cast<int>(role);
    return index >= 0 && index < kRoleCount ? index : 0;
}

}  // namespace

void loadFonts(float pixel_scale) {
    ImGuiIO& io = ImGui::GetIO();
    const float scale = pixel_scale > 0.f ? pixel_scale : 1.f;
    g_pixel_scale = scale;

    auto add = [&](const void* data, unsigned size, float px, float tracking, bool full_ranges) {
        ImFontConfig config;
        config.OversampleH = px >= 24.f ? 1 : 2;
        config.OversampleV = 1;
        config.PixelSnapH = false;
        config.GlyphExtraAdvanceX = tracking * scale;       // prostrkani
        RoleFont out;
        out.size = px;
        out.font = io.Fonts->AddFontFromMemoryCompressedTTF(data, static_cast<int>(size), px * scale, &config,
                                                            full_ranges ? kFullRanges : kLatinRanges);
        return out;
    };

    // Poradi podle view::Font: Label, Small, Body, Number, Mono, Title, Big, Brand.
    g_roles[roleIndex(view::Font::Body)] = add(InterRegular_compressed_data, InterRegular_compressed_size, 15.f, 0.f, true);
    g_roles[roleIndex(view::Font::Label)] = add(InterMedium_compressed_data, InterMedium_compressed_size, 11.f, 1.2f, true);
    g_roles[roleIndex(view::Font::Small)] = add(InterMedium_compressed_data, InterMedium_compressed_size, 12.f, 0.f, true);
    g_roles[roleIndex(view::Font::Number)] = add(InterLight_compressed_data, InterLight_compressed_size, 28.f, 0.f, false);
    g_roles[roleIndex(view::Font::Mono)] = add(JetBrainsMono_compressed_data, JetBrainsMono_compressed_size, 13.f, 0.f, true);
    g_roles[roleIndex(view::Font::Title)] = add(InterMedium_compressed_data, InterMedium_compressed_size, 16.f, 0.f, true);
    g_roles[roleIndex(view::Font::Big)] = add(InterLight_compressed_data, InterLight_compressed_size, 34.f, 0.f, false);
    g_roles[roleIndex(view::Font::Brand)] =
        add(BarlowCondensedBold_compressed_data, BarlowCondensedBold_compressed_size, 40.f, 3.f, false);
    g_medium = g_roles[roleIndex(view::Font::Title)];

    // Pojistka: data jsou v binarce, ale kdyby se pismo nenacetlo, zustane vestavene pismo ImGui.
    ImFont* fallback = g_roles[roleIndex(view::Font::Body)].font;
    if (fallback == nullptr) fallback = io.Fonts->AddFontDefault();
    for (RoleFont& role : g_roles) {
        if (role.font == nullptr) role.font = fallback;
    }
    if (g_medium.font == nullptr) g_medium.font = fallback;

    io.FontDefault = g_roles[roleIndex(view::Font::Body)].font;
    applyFontScale();
}

void applyFontScale() {
    if (ImGui::GetCurrentContext() == nullptr) return;
    // Rasterizace ve fyzickem rozliseni, zobrazeni v logickem; meritko rozhrani pismo zvetsi.
    ImGui::GetIO().FontGlobalScale = uiScale() / g_pixel_scale;
}

ResolvedFont resolveFont(const view::FontSpec& spec) {
    const RoleFont& role = g_roles[roleIndex(spec.role)];
    ResolvedFont out;
    out.font = role.font ? role.font : ImGui::GetFont();
    // Velikost role se nasobi meritkem rozhrani; presna velikost size_px je uz v bodech stranky.
    out.size = spec.size_px > 0.f ? spec.size_px : role.size * (spec.scale > 0.f ? spec.scale : 1.f) * uiScale();
    // Silnejsi rez ma jen bezny text: misto Inter Regular se vezme Inter Medium (tucny rez Inter
    // v knihovne neni, Bold se kresli stejne jako Medium).
    if (spec.weight != view::FontWeight::Regular && spec.role == view::Font::Body && g_medium.font) out.font = g_medium.font;
    return out;
}

float measureText(const ResolvedFont& font, const char* text) {
    if (text == nullptr || font.font == nullptr) return 0.f;
    return font.font->CalcTextSizeA(font.size, FLT_MAX, 0.f, text).x;
}

}  // namespace ithaca::gui
