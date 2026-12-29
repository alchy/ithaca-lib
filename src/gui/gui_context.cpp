// @component gui
// @purpose   Implementace per-instance stavu kontextu GUI (activeGuiContextState) a RAII prepinace ScopedGuiContext.
// @depends   -
// @thread    gui
//
// Udrzuje na kazdem vlakne ukazatel na prave aktivni GuiContextState a pri vstupu / odchodu z
// bloku ScopedGuiContext prepina i obnovuje jak ImGuiContext*, tak GuiContextState*. Mimo aktivni
// ScopedGuiContext (napr. volani gui::setTheme mezi snimky AppHost nebo samostatne unit testy
// palet motivu) pouzije bud stav navazany na aktualni ImGuiContext (ImGuiIO::UserData nastavene
// v AppHost), nebo vlaknove lokalni vychozi GuiContextState fallback.
#include "gui_context.h"

namespace ithaca::gui {

namespace {

thread_local GuiContextState* t_active_state = nullptr;

GuiContextState& fallbackState() noexcept {
    static thread_local GuiContextState fallback{};
    return fallback;
}

}  // namespace

GuiContextState& activeGuiContextState() noexcept {
    if (t_active_state != nullptr) return *t_active_state;
    if (ImGui::GetCurrentContext() != nullptr) {
        if (auto* bound = static_cast<GuiContextState*>(ImGui::GetIO().UserData); bound != nullptr) {
            return *bound;
        }
    }
    return fallbackState();
}

ScopedGuiContext::ScopedGuiContext(ImGuiContext* imgui_ctx, GuiContextState& state) noexcept
    : prev_imgui_(ImGui::GetCurrentContext()), prev_state_(t_active_state) {
    ImGui::SetCurrentContext(imgui_ctx);
    t_active_state = &state;
}

ScopedGuiContext::~ScopedGuiContext() noexcept {
    t_active_state = prev_state_;
    ImGui::SetCurrentContext(prev_imgui_);
}

}  // namespace ithaca::gui
