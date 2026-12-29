// @component gui
// @purpose   Tabulka motivu (N1..M4 a 10 klidnych produkcnich motivu), prevod roli barev a styl ovladacu ImGui.
// @depends   view, util
// @thread    gui
//
// Palety N1..M4 jsou prevzate beze zmeny hodnot z ithaca-legacy (lib/ui/theme.cpp). Deset produkcnich
// motivu (Terracotta, Nocturno, NiceDay, Slate, Autumn v tmave i svetle variante) drzi klidny kontrast;
// svetle varianty maji na vsech kanalech R, G, B strop jasu 0xEE (zadna cista #FFFFFF).
#include "theme_internal.h"

#include "fonts.h"
#include "gui_context.h"

#include <ithaca/gui/theme.h>
#include <ithaca/util/i18n.h>
#include <ithaca/view/spacing.h>

#include <algorithm>
#include <cmath>

namespace ithaca::gui {

namespace {

struct ThemeDef {
    const char* key;
    const char* label;
    Palette     palette;
};

const ThemeDef kThemes[kThemeCount] = {
    // N1: tmavy displej (vychozi).
    {"n1", "N1 - NOCTURNO",
     {0x0D111B, 0x343E58, 0x3A425C, 0x4A465E, 0x242C40, 0x222B40, 0x3A4660, 0xD8DEE8, 0xEEF1F5, 0x95A1B6, 0x66728A,
      0x7EC8C8, 0x86AED0, 0xE4AE86, 0xE8C4C4, 0xC5B4D8, 0xB8C9B0, 0xEDE4C8, 0xD98B7E, 0x3D5A80, 0xE7C09D, true}},
    // M1: Monet, Lekniny (1907).
    {"m1", "M1 - WATER LILIES",
     {0x4A3A24, 0x7C88B6, 0xA89388, 0xA07C4E, 0xCFC2B3, 0xB9AB9C, 0x9C8C7A, 0x2A3352, 0x18203A, 0x45435A, 0x7A7484,
      0x5E9184, 0x566CB0, 0xC0803C, 0xBC7886, 0x7E77B2, 0x768F4A, 0xC4A85A, 0xA8452E, 0x5E6EA6, 0x8A4A1C, false}},
    // S1: Sisley, Povoden v Port-Marly (1876).
    {"s1", "S1 - PORT-MARLY",
     {0x4A4842, 0x9FB2C4, 0xC9C3AE, 0xB7AE92, 0xEEF0EC, 0xD6DAD8, 0xA9B0B2, 0x2E3A48, 0x1B2430, 0x56606C, 0x8A929A,
      0x4F8FA0, 0x6881A8, 0xC8924A, 0xC08A8A, 0x8B86B0, 0x8A9A6E, 0xD2B866, 0xB5523A, 0x8FA6C2, 0xB8662A, false}},
    // M2: Monet, Imprese, vychod slunce (1872).
    {"m2", "M2 - SUNRISE",
     {0x1E2620, 0x45605F, 0x5F6858, 0x75624F, 0x26332F, 0x1F2A27, 0x4A5C55, 0xDCE3DA, 0xF2F0E6, 0xA6B6AC, 0x6A7B73,
      0x6FB3A8, 0x7FA2C0, 0xE8843F, 0xD99A8A, 0xA69CC0, 0x9DB38C, 0xE3C27A, 0xE0644A, 0x3E6B66, 0xF08A3C, true}},
    // M3: Monet, Vlci maky (1873).
    {"m3", "M3 - POPPIES",
     {0x3E4030, 0x9DBDC7, 0x98A274, 0xB79E74, 0xF1EEE2, 0xDCD8C6, 0xABA68C, 0x2F3622, 0x1C2214, 0x555B45, 0x8E8F78,
      0x4F9A7A, 0x5D8FB0, 0xD08A3E, 0xC9798A, 0x8C84AE, 0x6F8F45, 0xD6B84E, 0xC8452B, 0x9DB57A, 0xBF5420, false}},
    // M4: Monet, Stoh obili, zapad slunce (1891).
    {"m4", "M4 - GRAINSTACK",
     {0x4A2A18, 0xA08FA6, 0xD6B070, 0xC98A62, 0xF6EAD6, 0xE6D3B8, 0xBFA486, 0x43261A, 0x2B160C, 0x6B4A38, 0xA08670,
      0x4E8E98, 0x6F86B8, 0xD68A3A, 0xC96F6A, 0x9A82B0, 0x8E9A55, 0xDDB84E, 0xB5402A, 0xCC9C62, 0xB83A4B, false}},
    // TerracottaDark: klidne tmave grafitove platno s terakotovym akcentem.
    {"terracotta_dark", "TERRACOTTA DARK",
     {0x0A0B0D, 0x121316, 0x121316, 0x121316, 0x17181C, 0x1C1E24, 0x262830, 0xD4D4D8, 0xF4F4F5, 0xA1A1AA, 0x71717A,
      0xB8643B, 0x6888A8, 0xD4A259, 0xC9828A, 0x9B8CC2, 0x5BB982, 0xD6BC6A, 0xD97777, 0x8C4B2B, 0xCC784E, true}},
    // TerracottaLight: klidne svetle platno (strop jasu #EEEEEE, 0 vyskytu #FFFFFF).
    {"terracotta_light", "TERRACOTTA LIGHT",
     {0x3A3936, 0xE3E2DE, 0xE3E2DE, 0xE3E2DE, 0xEEEEEE, 0xE8E7E3, 0xCECBC3, 0x2B2B30, 0x18181B, 0x4A4A52, 0x6E6E77,
      0x9E512D, 0x45688E, 0x9A681C, 0x9C4E5A, 0x6B5B94, 0x2E7A50, 0x9E822C, 0x991B1B, 0xB56A46, 0xAD5B34, false}},
    // NocturnoDark: klidny nocni motiv s ocelove modrym akcentem.
    {"nocturno_dark", "NOCTURNO DARK",
     {0x090B0E, 0x111318, 0x111318, 0x111318, 0x161920, 0x1B1F28, 0x262B36, 0xD1D6DF, 0xF2F4F7, 0x9CA3B0, 0x6C7380,
      0x5E84B5, 0x6E9AC4, 0xD4A259, 0xC7838E, 0x9A8DC4, 0x5BB982, 0xD4BC6A, 0xD97777, 0x45638A, 0x7096C7, true}},
    // NocturnoLight: klidny chladny svetly motiv (strop jasu <= 0xEE).
    {"nocturno_light", "NOCTURNO LIGHT",
     {0x353940, 0xDFE3E8, 0xDFE3E8, 0xDFE3E8, 0xEBEDEE, 0xE3E6EA, 0xC5CBD3, 0x2A2E37, 0x16191F, 0x4A505C, 0x6C7380,
      0x446896, 0x3B5E8A, 0x9A681C, 0x9C4E5A, 0x685A92, 0x2E7A50, 0x9C802A, 0x991B1B, 0x5B7FA8, 0x4F75A6, false}},
    // NiceDayDark: klidny tmavy motiv se salvejove zelenym akcentem.
    {"niceday_dark", "NICE DAY DARK",
     {0x090C0B, 0x111413, 0x111413, 0x111413, 0x161A18, 0x1B201E, 0x262D2A, 0xD2D8D4, 0xF1F4F2, 0x9DA6A0, 0x6D7670,
      0x5A8F70, 0x668EA8, 0xD4A259, 0xC6838A, 0x988BC0, 0x5BB982, 0xD4BC6A, 0xD97777, 0x426E54, 0x6DA383, true}},
    // NiceDayLight: klidny denni svetly motiv (strop jasu <= 0xEE).
    {"niceday_light", "NICE DAY LIGHT",
     {0x353B37, 0xE0E4E1, 0xE0E4E1, 0xE0E4E1, 0xECEEEB, 0xE5E8E4, 0xC6CEC8, 0x2A312D, 0x161B18, 0x49534D, 0x6B766F,
      0x497A5E, 0x426987, 0x9A681C, 0x9C4E5A, 0x685A92, 0x2E7A50, 0x9C802A, 0x991B1B, 0x5E8F73, 0x53876A, false}},
    // SlateDark: klidny bridlicovy tmavy motiv.
    {"slate_dark", "SLATE DARK",
     {0x0A0C0D, 0x121415, 0x121415, 0x121415, 0x171A1C, 0x1C2023, 0x272C30, 0xD3D7D9, 0xF2F4F5, 0x9EA5A8, 0x6E7578,
      0x5C8A8E, 0x688CA8, 0xD4A259, 0xC6838A, 0x988BC0, 0x5BB982, 0xD4BC6A, 0xD97777, 0x43696C, 0x6F9EA2, true}},
    // SlateLight: klidny bridlicovy svetly motiv (strop jasu <= 0xEE).
    {"slate_light", "SLATE LIGHT",
     {0x363A3C, 0xE1E4E5, 0xE1E4E5, 0xE1E4E5, 0xECEEEE, 0xE5E8E9, 0xC6CCCE, 0x2B3033, 0x171A1C, 0x4A5154, 0x6C7478,
      0x426E72, 0x436885, 0x9A681C, 0x9C4E5A, 0x685A92, 0x2E7A50, 0x9C802A, 0x991B1B, 0x588589, 0x4C7B7F, false}},
    // AutumnDark: tmave modre platno, temer cerne karty, ocelove sede linky, medeny akcent.
    {"autumn_dark", "AUTUMN DARK",
     {0x08131D, 0x0B334D, 0x0B334D, 0x0B334D, 0x102030, 0x0E273A, 0x384E5D, 0xDDE3E7, 0xFFFFFF, 0xBAC7CE, 0x8BA2AD,
      0xD49869, 0x7FA3B5, 0xD4A259, 0xC7838E, 0x9A8DC4, 0x5BB982, 0xD9A756, 0xDD8484, 0x8C4F25, 0xDBA881, true}},
    // AutumnLight: svetle modrosede platno, mahagonovy akcent, text temer cerny (strop jasu <= 0xEE).
    {"autumn_light", "AUTUMN LIGHT",
     {0x34434B, 0xD7E1E7, 0xD7E1E7, 0xD7E1E7, 0xE8EDEE, 0xE0E7EA, 0xB6C6CE, 0x1F2E38, 0x102030, 0x35434A, 0x4B606A,
      0x452207, 0x3F6275, 0x9A681C, 0x9C4E5A, 0x685A92, 0x166534, 0x92400E, 0x991B1B, 0x7A4A28, 0x5A3418, false}},
};

const ThemeDef& themeDef(ThemeId id) {
    const int index = static_cast<int>(id);
    return kThemes[index >= 0 && index < kThemeCount ? index : 0];
}

ImVec4 vec(unsigned rgb, float alpha = 1.f) { return ImGui::ColorConvertU32ToFloat4(colorOf(rgb, alpha)); }

}  // namespace

void setTheme(ThemeId id) {
    activeGuiContextState().theme = id;
    applyImGuiStyle();
}

void setUiScale(float scale) {
    activeGuiContextState().ui_scale = std::clamp(scale, 0.5f, 3.f);
    applyImGuiStyle();
}
float uiScale() { return activeGuiContextState().ui_scale; }
float S(float points) { return points * activeGuiContextState().ui_scale; }

ThemeId currentTheme() { return activeGuiContextState().theme; }
bool isDarkTheme() { return palette().dark; }
const char* themeKey(ThemeId id) { return themeDef(id).key; }
const char* themeLabel(ThemeId id) { return themeDef(id).label; }

const char* themeDisplayName(ThemeId id) {
    switch (id) {
        case ThemeId::TerracottaDark:  return util::i18n::tr("Terracotta Dark");
        case ThemeId::TerracottaLight: return util::i18n::tr("Terracotta Light");
        case ThemeId::NocturnoDark:    return util::i18n::tr("Nocturno Dark");
        case ThemeId::NocturnoLight:   return util::i18n::tr("Nocturno Light");
        case ThemeId::NiceDayDark:     return util::i18n::tr("Nice Day Dark");
        case ThemeId::NiceDayLight:    return util::i18n::tr("Nice Day Light");
        case ThemeId::SlateDark:       return util::i18n::tr("Slate Dark");
        case ThemeId::SlateLight:      return util::i18n::tr("Slate Light");
        case ThemeId::AutumnDark:      return util::i18n::tr("Autumn Dark");
        case ThemeId::AutumnLight:     return util::i18n::tr("Autumn Light");
        default:                       return themeLabel(id);
    }
}

ThemeId themeFromKey(const std::string& key) {
    for (int i = 0; i < kThemeCount; ++i) {
        if (key == kThemes[i].key) return static_cast<ThemeId>(i);
    }
    return ThemeId::N1;
}

const Palette& palette() { return themeDef(activeGuiContextState().theme).palette; }

ImU32 colorOf(unsigned rgb, float alpha) {
    const float clamped = std::clamp(alpha, 0.f, 1.f);
    return IM_COL32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, static_cast<int>(clamped * 255.f + 0.5f));
}

unsigned mixRgb(unsigned a, unsigned b, float t) {
    const float k = std::clamp(t, 0.f, 1.f);
    unsigned out = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const float x = static_cast<float>((a >> shift) & 0xFF);
        const float y = static_cast<float>((b >> shift) & 0xFF);
        out |= (static_cast<unsigned>(x + (y - x) * k) & 0xFFu) << shift;
    }
    return out;
}

unsigned accentRgb(int order) {
    const Palette& p = palette();
    const unsigned accents[] = {p.aqua, p.cerulean, p.apricot, p.lavender, p.sage, p.butter, p.rose};
    const int count = static_cast<int>(sizeof accents / sizeof accents[0]);
    const int index = ((order - 1) % count + count) % count;
    return accents[index];
}

ImU32 colorOf(const view::Paint& paint) {
    if (paint.from_data) {
        const view::Rgba& c = paint.color;
        return ImGui::ColorConvertFloat4ToU32(ImVec4(c.r, c.g, c.b, std::clamp(c.a * paint.alpha, 0.f, 1.f)));
    }
    const Palette& p = palette();
    unsigned rgb = p.text_strong;
    float alpha = paint.alpha;
    switch (paint.ink) {
        case view::Ink::Text:     rgb = p.text_strong; break;
        case view::Ink::TextDim:  rgb = p.text; break;
        case view::Ink::Label:    rgb = p.muted; break;
        case view::Ink::Hint:     rgb = p.faint; break;
        case view::Ink::Line:     rgb = p.hair; break;
        case view::Ink::LineSoft: rgb = p.hair; alpha *= 0.5f; break;
        case view::Ink::Trough:   rgb = p.trough; break;
        case view::Ink::Fill:     rgb = p.fill; break;
        case view::Ink::Panel:    rgb = p.panel; break;
        case view::Ink::Empty:    rgb = p.trough; alpha *= 0.6f; break;
        case view::Ink::Selected: rgb = p.aqua; break;
        case view::Ink::Aqua:     rgb = p.aqua; break;
        case view::Ink::Cerulean: rgb = p.cerulean; break;
        case view::Ink::Apricot:  rgb = p.apricot; break;
        case view::Ink::Lavender: rgb = p.lavender; break;
        case view::Ink::Sage:     rgb = p.sage; break;
        case view::Ink::Butter:   rgb = p.butter; break;
        case view::Ink::Rose:     rgb = p.rose; break;
        case view::Ink::Sunset:   rgb = p.sunset; break;
        case view::Ink::Coral:    rgb = p.coral; break;
        case view::Ink::Warn:     rgb = p.apricot; break;
        case view::Ink::Error:    rgb = p.coral; break;
    }
    return colorOf(rgb, alpha);
}

void applyImGuiStyle() {
    if (ImGui::GetCurrentContext() == nullptr) return;
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();                                        // od vychozich hodnot (meritko se nesmi scitat)
    const Palette& p = palette();
    const bool day = !p.dark;

    s.WindowRounding = 0.f;
    s.ChildRounding = kCardRadius;
    s.FrameRounding = kFrameRadius;
    s.PopupRounding = kCardRadius;
    s.GrabRounding = 6.f;
    s.ScrollbarRounding = 8.f;
    s.TabRounding = 8.f;
    // Typograficka rezerva (view/spacing.h): text nelezi na hrane ramecku.
    const view::Inset frame = view::padFor(s.FrameRounding);
    const view::Inset cell = view::padFor(0.f);
    s.WindowPadding = ImVec2(0.f, 0.f);                      // korenove okno je cela plocha
    s.FramePadding = ImVec2(std::round(frame.x), 5.f);
    s.ItemSpacing = ImVec2(8.f, 6.f);
    s.ItemInnerSpacing = ImVec2(8.f, 6.f);
    s.CellPadding = ImVec2(cell.x, 5.f);
    s.ScrollbarSize = 12.f;
    s.GrabMinSize = 12.f;
    s.WindowBorderSize = 0.f;
    s.ChildBorderSize = 1.f;
    s.FrameBorderSize = 1.f;
    s.PopupBorderSize = 1.f;
    s.SeparatorTextBorderSize = 1.f;
    s.SeparatorTextPadding = ImVec2(14.f, 4.f);
    s.DisabledAlpha = 0.45f;
    s.ScaleAllSizes(activeGuiContextState().ui_scale);
    applyFontScale();

    auto mix = [&](unsigned pastel, float k) { return mixRgb(p.panel, pastel, k); };
    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);               // pod oknem je platno okna
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = vec(p.panel, 0.98f);
    c[ImGuiCol_Border] = vec(p.hair, day ? 1.f : 0.9f);
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_Text] = vec(p.text_strong);
    c[ImGuiCol_TextDisabled] = vec(p.muted);
    c[ImGuiCol_FrameBg] = vec(p.trough, day ? 0.85f : 0.80f);
    c[ImGuiCol_FrameBgHovered] = vec(mix(p.aqua, 0.25f));
    c[ImGuiCol_FrameBgActive] = vec(mix(p.aqua, 0.40f));
    c[ImGuiCol_TitleBg] = vec(p.panel);
    c[ImGuiCol_TitleBgActive] = vec(p.panel);
    c[ImGuiCol_CheckMark] = vec(mixRgb(p.aqua, p.text_strong, day ? 0.35f : 0.f));
    c[ImGuiCol_SliderGrab] = vec(mix(p.aqua, 0.85f));
    c[ImGuiCol_SliderGrabActive] = vec(p.aqua);
    c[ImGuiCol_Button] = vec(mixRgb(p.panel, p.hair, 0.45f), day ? 0.90f : 0.85f);
    c[ImGuiCol_ButtonHovered] = vec(mix(p.aqua, 0.30f));
    c[ImGuiCol_ButtonActive] = vec(mix(p.aqua, 0.55f));
    c[ImGuiCol_Header] = vec(mix(p.aqua, 0.38f));
    c[ImGuiCol_HeaderHovered] = vec(mix(p.aqua, 0.28f));
    c[ImGuiCol_HeaderActive] = vec(mix(p.aqua, 0.50f));
    c[ImGuiCol_Separator] = vec(p.hair);
    c[ImGuiCol_SeparatorHovered] = vec(p.aqua);
    c[ImGuiCol_SeparatorActive] = vec(p.aqua);
    c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_Tab] = vec(p.panel, day ? 0.70f : 0.55f);
    c[ImGuiCol_TabHovered] = vec(mix(p.aqua, 0.30f));
    c[ImGuiCol_TabSelected] = vec(mix(p.aqua, 0.50f));
    c[ImGuiCol_TabSelectedOverline] = vec(p.aqua);
    c[ImGuiCol_TableHeaderBg] = vec(mix(p.cerulean, 0.18f));
    c[ImGuiCol_TableBorderStrong] = vec(p.hair);
    c[ImGuiCol_TableBorderLight] = vec(p.hair, 0.6f);
    c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_TableRowBgAlt] = vec(p.text, 0.04f);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = vec(p.muted, 0.45f);
    c[ImGuiCol_ScrollbarGrabHovered] = vec(p.muted, 0.7f);
    c[ImGuiCol_ScrollbarGrabActive] = vec(p.aqua);
    c[ImGuiCol_PlotHistogram] = vec(p.aqua);
    c[ImGuiCol_PlotLines] = vec(p.aqua);
    c[ImGuiCol_TextSelectedBg] = vec(p.aqua, 0.35f);
    c[ImGuiCol_ModalWindowDimBg] = vec(p.bezel, 0.55f);
    c[ImGuiCol_NavCursor] = vec(p.aqua);
}

}  // namespace ithaca::gui
