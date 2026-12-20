// @component gui
// @purpose   Zabudovana pisma (Inter, JetBrains Mono, Barlow Condensed), rozsirene rozsahy Unicode (latinka A/B, cyrilice, symboly), systemovy fallback font OS a tabulka roli pisem.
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

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <system_error>
#include <vector>

namespace ithaca::gui {

namespace {

// Plne rozsahy znaku pro UI role (Body, Label, Small, Mono, Title):
//   - zakladni latinka + Latin-1 Supplement (vcetne '·' U+00B7)
//   - Latin Extended-A + Latin Extended-B (veskera stredoevropska a vychodoevropska diakritika)
//   - IPA, modifikatory, kombinujici diakritika, rectina
//   - cyrilice a jeji doplnek (0x0400-0x052F: jmena zarizeni a kontaktu v azbuce, napr. U+0416 Ж)
//   - Latin Extended Additional
//   - obecna interpunkce (0x2000-0x206F: –, —, …, •, „, “, ”), horni/dolni indexy a meny (€)
//   - pismenove symboly, sipky (0x2190-0x21FF: ←, →, ↑, ↓, ↻) a matematicke operatory
//   - technicke, geometricke a ruzne symboly + Dingbats (0x2300-0x27BF: ⏰, ⏱, ⚙, ✓, ✗, ▸, ▾, ▶, ⏹, ●, ○, ☾)
const ImWchar kFullRanges[] = {
    0x0020, 0x00FF,
    0x0100, 0x024F,
    0x0250, 0x036F,
    0x0370, 0x03FF,
    0x0400, 0x052F,
    0x1E00, 0x1EFF,
    0x2000, 0x206F,
    0x2070, 0x20CF,
    0x2100, 0x21FF,
    0x2200, 0x22FF,
    0x2300, 0x27BF,
    0,
};

// Rozsah pro doplnkovy systemovy symbolovy font (sipky, technicke a geometricke znaky, Dingbats).
const ImWchar kSymbolFallbackRanges[] = {
    0x2190, 0x27BF,
    0,
};

// Velka pisma (cisla, nadpisy, znacka): latinka vcetne Extended-A/B, cyrilice a zakladni interpunkce.
const ImWchar kDisplayRanges[] = {
    0x0020, 0x024F,
    0x0400, 0x052F,
    0x2000, 0x206F,
    0,
};

uint16_t readBe16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]));
}

uint32_t readBe32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

// Overi, ze buffer je platny vektorovy TTF/OTF/TTC font (s tabulkou cmap a glyf/CFF), ktery
// stb_truetype v Dear ImGui bezpecne nacte bez selhani IM_ASSERT (vylouci bitmapove sbix emoji).
bool isValidStbVectorFont(const std::vector<uint8_t>& bytes) {
    if (bytes.size() < 256) return false;
    size_t sfnt_offset = 0;
    if (std::memcmp(bytes.data(), "ttcf", 4) == 0) {
        if (bytes.size() < 16) return false;
        const uint32_t num_fonts = readBe32(bytes.data() + 8);
        if (num_fonts == 0) return false;
        sfnt_offset = readBe32(bytes.data() + 12);
    }
    if (sfnt_offset + 12 > bytes.size()) return false;
    const uint8_t* sfnt = bytes.data() + sfnt_offset;
    const uint32_t tag = readBe32(sfnt);
    const bool valid_sfnt = (tag == 0x00010000u) || (std::memcmp(sfnt, "true", 4) == 0) ||
                            (std::memcmp(sfnt, "OTTO", 4) == 0);
    if (!valid_sfnt) return false;

    const uint16_t num_tables = readBe16(sfnt + 4);
    if (sfnt_offset + 12u + static_cast<size_t>(num_tables) * 16u > bytes.size()) return false;
    bool has_cmap = false;
    bool has_outlines = false;
    for (uint16_t i = 0; i < num_tables; ++i) {
        const uint8_t* rec = sfnt + 12u + static_cast<size_t>(i) * 16u;
        const uint32_t t_off = readBe32(rec + 8);
        const uint32_t t_len = readBe32(rec + 12);
        if (static_cast<uint64_t>(t_off) + static_cast<uint64_t>(t_len) > bytes.size()) return false;
        if (std::memcmp(rec, "cmap", 4) == 0) has_cmap = true;
        if (std::memcmp(rec, "glyf", 4) == 0 || std::memcmp(rec, "CFF ", 4) == 0) has_outlines = true;
    }
    return has_cmap && has_outlines;
}

std::vector<uint8_t> loadFirstExistingSystemFont(const char* const* candidates, size_t count) {
    constexpr uintmax_t kMaxFontBytes = 32u * 1024u * 1024u;
    for (size_t i = 0; i < count; ++i) {
        const char* raw_path = candidates[i];
        if (raw_path == nullptr || raw_path[0] == '\0') continue;
        std::error_code ec;
        const std::filesystem::path fs_path(raw_path);
        if (!std::filesystem::is_regular_file(fs_path, ec)) continue;
        const uintmax_t file_size = std::filesystem::file_size(fs_path, ec);
        if (ec || file_size < 256 || file_size > kMaxFontBytes) continue;
        std::FILE* f = std::fopen(raw_path, "rb");
        if (f == nullptr) continue;
        std::vector<uint8_t> data(static_cast<size_t>(file_size));
        const size_t read_bytes = std::fread(data.data(), 1, data.size(), f);
        std::fclose(f);
        if (read_bytes != data.size()) continue;
        if (isValidStbVectorFont(data)) return data;
    }
    return {};
}

const std::vector<uint8_t>& cachedTextFallbackFont() {
    static const std::vector<uint8_t> font_bytes = []() -> std::vector<uint8_t> {
#if defined(__APPLE__)
        static constexpr const char* kCandidates[] = {
            "/System/Library/Fonts/SFNS.ttf",
            "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
            "/System/Library/Fonts/Menlo.ttc",
        };
#elif defined(_WIN32)
        static constexpr const char* kCandidates[] = {
            "C:\\Windows\\Fonts\\segoeui.ttf",
            "C:\\Windows\\Fonts\\arial.ttf",
        };
#else
        static constexpr const char* kCandidates[] = {
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/TTF/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
            "/usr/share/fonts/noto/NotoSans-Regular.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        };
#endif
        return loadFirstExistingSystemFont(kCandidates, sizeof(kCandidates) / sizeof(kCandidates[0]));
    }();
    return font_bytes;
}

const std::vector<uint8_t>& cachedSymbolFallbackFont() {
    static const std::vector<uint8_t> font_bytes = []() -> std::vector<uint8_t> {
#if defined(__APPLE__)
        static constexpr const char* kCandidates[] = {
            "/System/Library/Fonts/Apple Symbols.ttf",
            "/System/Library/Fonts/Menlo.ttc",
        };
#elif defined(_WIN32)
        static constexpr const char* kCandidates[] = {
            "C:\\Windows\\Fonts\\seguisym.ttf",
        };
#else
        static constexpr const char* kCandidates[] = {
            "/usr/share/fonts/truetype/noto/NotoSansSymbols2-Regular.ttf",
            "/usr/share/fonts/truetype/noto/NotoSansSymbols-Regular.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        };
#endif
        return loadFirstExistingSystemFont(kCandidates, sizeof(kCandidates) / sizeof(kCandidates[0]));
    }();
    return font_bytes;
}

struct RoleFont {
    ImFont* font = nullptr;
    float   size = 13.f;      // logicke body
};

float g_pixel_scale = 1.f;                // meritko fyzicke rasterizace pri nacteni pisem
constexpr int kRoleCount = 8;             // poradi jako view::Font
RoleFont g_roles[kRoleCount];
RoleFont g_medium;                        // Inter Medium pro rez Medium / Bold

int roleIndex(view::Font role) {
    const int index = static_cast<int>(role);
    return index >= 0 && index < kRoleCount ? index : 0;
}

}  // namespace

float computeDisplayUiScale(float pixel_density, float display_scale) {
    const float density = pixel_density > 0.f ? pixel_density : 1.f;
    const float display = display_scale > 0.f ? display_scale : density;
    if (display <= density + 0.01f) return 1.f;
    return std::clamp(display / density, 0.5f, 3.f);
}

float computeFontRasterScale(float pixel_density, float display_scale) {
    const float density = pixel_density > 0.f ? pixel_density : 1.f;
    const float display = display_scale > 0.f ? display_scale : 1.f;
    return std::clamp(std::max(density, display), 1.f, 4.f);
}

void loadFonts(float raster_scale) {
    ImGuiIO& io = ImGui::GetIO();
    const float scale = raster_scale > 0.f ? raster_scale : 1.f;
    g_pixel_scale = scale;

    const std::vector<uint8_t>& text_fallback = cachedTextFallbackFont();
    const std::vector<uint8_t>& symbol_fallback = cachedSymbolFallbackFont();

    auto mergeSystemFallback = [&](float px, float tracking) {
        if (!text_fallback.empty()) {
            ImFontConfig merge_cfg;
            merge_cfg.MergeMode = true;
            merge_cfg.FontDataOwnedByAtlas = false;
            merge_cfg.FontNo = 0;
            merge_cfg.OversampleH = 1;
            merge_cfg.OversampleV = 1;
            merge_cfg.PixelSnapH = false;
            merge_cfg.GlyphExtraAdvanceX = tracking * scale;
            io.Fonts->AddFontFromMemoryTTF(const_cast<uint8_t*>(text_fallback.data()),
                                           static_cast<int>(text_fallback.size()), px * scale,
                                           &merge_cfg, kFullRanges);
        }
        if (!symbol_fallback.empty()) {
            ImFontConfig sym_cfg;
            sym_cfg.MergeMode = true;
            sym_cfg.FontDataOwnedByAtlas = false;
            sym_cfg.FontNo = 0;
            sym_cfg.OversampleH = 1;
            sym_cfg.OversampleV = 1;
            sym_cfg.PixelSnapH = false;
            sym_cfg.GlyphExtraAdvanceX = tracking * scale;
            io.Fonts->AddFontFromMemoryTTF(const_cast<uint8_t*>(symbol_fallback.data()),
                                           static_cast<int>(symbol_fallback.size()), px * scale,
                                           &sym_cfg, kSymbolFallbackRanges);
        }
    };

    auto add = [&](const void* data, unsigned size, float px, float tracking, bool full_ranges) {
        ImFontConfig config;
        config.OversampleH = px >= 24.f ? 1 : 2;
        config.OversampleV = 1;
        config.PixelSnapH = false;
        config.GlyphExtraAdvanceX = tracking * scale;       // prostrkani
        RoleFont out;
        out.size = px;
        out.font = io.Fonts->AddFontFromMemoryCompressedTTF(data, static_cast<int>(size), px * scale, &config,
                                                            full_ranges ? kFullRanges : kDisplayRanges);
        if (full_ranges && out.font != nullptr) {
            mergeSystemFallback(px, tracking);
        }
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
