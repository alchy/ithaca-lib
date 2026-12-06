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

// Modifikatory z ImGui jako maska view::Mod (Primary = Cmd na macOS, Ctrl jinde).
// Vlakno: GUI. Chybu nehlasi.
inline uint8_t currentMods() {
    const ImGuiIO& io = ImGui::GetIO();
    uint8_t mods = view::ModNone;
    if (io.KeyShift) mods |= view::ModShift;
    if (io.KeyCtrl) mods |= view::ModCtrl;
    if (io.KeyAlt) mods |= view::ModAlt;
#if defined(__APPLE__)
    if (io.KeySuper) mods |= view::ModPrimary;
#else
    if (io.KeyCtrl) mods |= view::ModPrimary;
#endif
    return mods;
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
