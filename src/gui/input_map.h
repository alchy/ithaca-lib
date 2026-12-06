// @component gui
// @purpose   Prevod klaves kontraktu (view::Key) na klavesy ImGui a zpet naplneni view::Input ze stavu ImGui.
// @depends   view
// @thread    gui
//
// Vnitrni hlavicka vrstvy gui (smi vkladat imgui.h).
#pragma once

#include <ithaca/view/input.h>

#include <imgui.h>

namespace ithaca::gui {

// Klavesa ImGui pro klavesu kontraktu. Vlakno: libovolne. Chybu nehlasi (None a Count = ImGuiKey_None).
inline ImGuiKey toImGuiKey(view::Key key) {
    using view::Key;
    const int index = static_cast<int>(key);
    auto between = [index](Key first, Key last) { return index >= static_cast<int>(first) && index <= static_cast<int>(last); };
    auto offset = [index](Key first, ImGuiKey base) { return static_cast<ImGuiKey>(static_cast<int>(base) + index - static_cast<int>(first)); };
    if (between(Key::A, Key::Z)) return offset(Key::A, ImGuiKey_A);
    if (between(Key::Num0, Key::Num9)) return offset(Key::Num0, ImGuiKey_0);
    if (between(Key::Keypad0, Key::Keypad9)) return offset(Key::Keypad0, ImGuiKey_Keypad0);
    if (between(Key::F1, Key::F12)) return offset(Key::F1, ImGuiKey_F1);
    switch (key) {
        case Key::Space:        return ImGuiKey_Space;
        case Key::Enter:        return ImGuiKey_Enter;
        case Key::KeypadEnter:  return ImGuiKey_KeypadEnter;
        case Key::Escape:       return ImGuiKey_Escape;
        case Key::Tab:          return ImGuiKey_Tab;
        case Key::Backspace:    return ImGuiKey_Backspace;
        case Key::Delete:       return ImGuiKey_Delete;
        case Key::Insert:       return ImGuiKey_Insert;
        case Key::Left:         return ImGuiKey_LeftArrow;
        case Key::Right:        return ImGuiKey_RightArrow;
        case Key::Up:           return ImGuiKey_UpArrow;
        case Key::Down:         return ImGuiKey_DownArrow;
        case Key::Home:         return ImGuiKey_Home;
        case Key::End:          return ImGuiKey_End;
        case Key::PageUp:       return ImGuiKey_PageUp;
        case Key::PageDown:     return ImGuiKey_PageDown;
        case Key::Minus:        return ImGuiKey_Minus;
        case Key::Equal:        return ImGuiKey_Equal;
        case Key::Comma:        return ImGuiKey_Comma;
        case Key::Period:       return ImGuiKey_Period;
        case Key::Slash:        return ImGuiKey_Slash;
        case Key::Semicolon:    return ImGuiKey_Semicolon;
        case Key::Apostrophe:   return ImGuiKey_Apostrophe;
        case Key::LeftBracket:  return ImGuiKey_LeftBracket;
        case Key::RightBracket: return ImGuiKey_RightBracket;
        case Key::Backslash:    return ImGuiKey_Backslash;
        case Key::Grave:        return ImGuiKey_GraveAccent;
        default:                return ImGuiKey_None;
    }
}

// Prevod stavu modifikatoru ImGui na fyzicke klavesy. POZOR: s io.ConfigMacOSXBehaviors (vychozi
// na macOS) ImGui v AddKeyEvent prohazuje Super a Ctrl - io.KeyCtrl je pak fyzicky Cmd a
// io.KeySuper fyzicky Ctrl. Vlakno: libovolne. Chybu nehlasi.
inline uint8_t modsFromImGui(bool key_shift, bool key_ctrl, bool key_alt, bool key_super, bool mac_swap) {
    uint8_t mods = view::ModNone;
    if (key_shift) mods |= view::ModShift;
    if (key_alt) mods |= view::ModAlt;
    const bool physical_ctrl = mac_swap ? key_super : key_ctrl;
    const bool physical_super = mac_swap ? key_ctrl : key_super;
    if (physical_ctrl) mods |= view::ModCtrl;
    if (physical_super) mods |= view::ModSuper;
    return view::normalizeMods(mods);   // doplni ModPrimary podle platformy
}

// Modifikatory z ImGui jako maska view::Mod (fyzicke klavesy + ModPrimary: Cmd na macOS, Ctrl jinde).
// Vlakno: GUI. Chybu nehlasi.
inline uint8_t currentMods() {
    const ImGuiIO& io = ImGui::GetIO();
    return modsFromImGui(io.KeyShift, io.KeyCtrl, io.KeyAlt, io.KeySuper, io.ConfigMacOSXBehaviors);
}

// Udalosti modifikatoru pro ImGui tak, jak by je poslal backend SDL (fyzicke klavesy: Ctrl ->
// ImGuiMod_Ctrl, Cmd/Win -> ImGuiMod_Super; prohozeni na macOS udela ImGui samo).
// Vlakno: GUI. Chybu nehlasi.
inline void sendModsToImGui(ImGuiIO& io, uint8_t mods) {
    mods = view::normalizeMods(mods);
    io.AddKeyEvent(ImGuiMod_Shift, (mods & view::ModShift) != 0);
    io.AddKeyEvent(ImGuiMod_Alt, (mods & view::ModAlt) != 0);
    io.AddKeyEvent(ImGuiMod_Ctrl, (mods & view::ModCtrl) != 0);
    io.AddKeyEvent(ImGuiMod_Super, (mods & view::ModSuper) != 0);
}

// Naplni stav vstupu celeho okna z ImGui. Vola se po ImGui::NewFrame. Vlakno: GUI. Chybu nehlasi.
inline void fillInput(view::Input& input) {
    const ImGuiIO& io = ImGui::GetIO();
    input = view::Input{};
    input.mouse_pos = {io.MousePos.x, io.MousePos.y};
    input.mouse_delta = {io.MouseDelta.x, io.MouseDelta.y};
    input.wheel = io.MouseWheel;
    for (int button = 0; button < 3; ++button) {
        input.mouse_down[button] = io.MouseDown[button];
        input.mouse_clicked[button] = ImGui::IsMouseClicked(button);
        input.mouse_released[button] = ImGui::IsMouseReleased(button);
        input.mouse_double_clicked[button] = ImGui::IsMouseDoubleClicked(button);
    }
    input.mods = currentMods();
    input.text_input_active = io.WantTextInput;
    input.any_item_active = ImGui::IsAnyItemActive();
    input.any_item_hovered = ImGui::IsAnyItemHovered();
    for (int index = 1; index < view::kKeyCount; ++index) {
        const ImGuiKey key = toImGuiKey(static_cast<view::Key>(index));
        if (key == ImGuiKey_None) continue;
        input.key_down[index] = ImGui::IsKeyDown(key);
        input.key_pressed[index] = ImGui::IsKeyPressed(key, false);
        input.key_repeated[index] = !input.key_pressed[index] && ImGui::IsKeyPressed(key, true);
        input.key_released[index] = ImGui::IsKeyReleased(key);
    }
}

}  // namespace ithaca::gui
