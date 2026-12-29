// @component gui
// @purpose   Vnitrni per-instance stav kontextu GUI (tabulka pisem, motiv, meritko) a RAII vazba ScopedGuiContext pro bezpecny beh vice oken v jednom procesu.
// @depends   view
// @thread    gui
//
// Vnitrni hlavicka vrstvy gui (smi vkladat imgui.h). Kazdy AppHost i kazde EmbeddedView vlastni
// svou strukturu GuiContextState a svuj ImGuiContext*; pred jakymkoliv volanim ImGui, fonts.h
// nebo theme.h aktivuje oboji pres ScopedGuiContext. Volani mimo aktivni ScopedGuiContext (napr.
// samostatne unit testy palet motivu) pouzivaji vychozi fallback stav.
#pragma once

#include <ithaca/gui/theme.h>
#include <ithaca/view/style.h>

#include <imgui.h>

namespace ithaca::gui {

// Jedno nactene pismo pro roli view::Font.
struct RoleFont {
    ImFont* font = nullptr;
    float   size = 13.f;      // zakladni velikost v logickych bodech
};

// Izolovany stav jedne graficke instance (jednoho ImGuiContext*).
struct GuiContextState {
    static constexpr int kRoleCount = 8;      // poradi jako view::Font

    float    pixel_scale = 1.f;               // pomer fyzickych pixelu k logickym bodum pri rasterizaci pisem
    RoleFont roles[kRoleCount]{};
    RoleFont medium{};                        // Inter Medium pro rez Medium / Bold
    ThemeId  theme = ThemeId::N1;
    float    ui_scale = 1.f;
    bool     fonts_loaded = false;
};

// Vrati prave aktivni stav kontextu na aktualnim vlakne (nebo vychozi fallback stav, pokud zadny
// ScopedGuiContext neni aktivni). Vlakno: GUI. Chybu nehlasi.
GuiContextState& activeGuiContextState() noexcept;

// RAII prepnuti aktualniho ImGuiContext* i GuiContextState& s obnovou predchoziho kontextu pri
// odchodu z bloku (bezpecne i pro vnorena / reentrantni volani z OS callbacku).
class ScopedGuiContext {
public:
    ScopedGuiContext(ImGuiContext* imgui_ctx, GuiContextState& state) noexcept;
    ~ScopedGuiContext() noexcept;

    ScopedGuiContext(const ScopedGuiContext&) = delete;
    ScopedGuiContext& operator=(const ScopedGuiContext&) = delete;

private:
    ImGuiContext*    prev_imgui_ = nullptr;
    GuiContextState* prev_state_ = nullptr;
};

}  // namespace ithaca::gui
