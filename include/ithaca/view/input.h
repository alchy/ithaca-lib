// @component view
// @purpose   Vstup: klavesy, modifikatory, zkratky, stav mysi (Input), ukazatel v oblasti (Pointer), casy snimku.
// @depends   -
// @thread    gui
//
// Stranka se na vstup pta strukturou Input (stav celeho okna v tomto snimku) a strukturou Pointer
// (stav ukazatele vuci JEDNE oblasti - Ui::pointer, Canvas::pointer). Zadne ImGuiKey ani SDL kody.
#pragma once

#include <ithaca/view/geometry.h>

#include <cstdint>

namespace ithaca::view {

// Klavesa. Hodnoty se smi jen pridavat pred Count.
enum class Key : uint16_t {
    None,
    A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    Keypad0, Keypad1, Keypad2, Keypad3, Keypad4, Keypad5, Keypad6, Keypad7, Keypad8, Keypad9,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Space, Enter, KeypadEnter, Escape, Tab, Backspace, Delete, Insert,
    Left, Right, Up, Down, Home, End, PageUp, PageDown,
    Minus, Equal, Comma, Period, Slash, Semicolon, Apostrophe, LeftBracket, RightBracket, Backslash, Grave,
    Count,
};

inline constexpr int kKeyCount = static_cast<int>(Key::Count);

// Modifikatory (bitova maska). Ctrl, Alt, Shift a Super jsou FYZICKE klavesy (Super = Cmd na
// macOS, klavesa Windows jinde). Primary je logicky hlavni modifikator zkratek: na macOS Cmd
// (= Super), jinde Ctrl. Input::mods ma pri stisku hlavni klavesy nastaveny OBA bity (napr. na
// macOS Cmd = ModSuper | ModPrimary), zkratka se porovnava po sjednoceni (viz normalizeMods).
enum Mod : uint8_t { ModNone = 0, ModShift = 1, ModCtrl = 2, ModAlt = 4, ModPrimary = 8, ModSuper = 16 };

// Fyzicka klavesa, ktera na teto platforme hraje roli ModPrimary.
#if defined(__APPLE__)
inline constexpr uint8_t kPrimaryPhysicalMod = ModSuper;
#else
inline constexpr uint8_t kPrimaryPhysicalMod = ModCtrl;
#endif

// Sjednoti masku: ModPrimary a jeho fyzicka klavesa se navzajem doplni (Cmd na macOS splni
// zkratku zapsanou jako ModPrimary i jako ModSuper). Vlakno: libovolne. Chybu nehlasi.
constexpr uint8_t normalizeMods(uint8_t mods) {
    if (mods & (ModPrimary | kPrimaryPhysicalMod)) mods = static_cast<uint8_t>(mods | ModPrimary | kPrimaryPhysicalMod);
    return mods;
}

// Klavesova zkratka: klavesa + presna sada modifikatoru.
struct Shortcut {
    Key     key = Key::None;
    uint8_t mods = ModNone;
};

// Tlacitko mysi (index do poli v Input).
enum MouseButton : int { MouseLeft = 0, MouseRight = 1, MouseMiddle = 2 };

// Stav vstupu celeho okna v jednom snimku. Plni ho implementace Ui; stranka jen cte.
struct Input {
    Vec     mouse_pos;                   // v logickych bodech okna
    Vec     mouse_delta;                 // posun od minuleho snimku
    float   wheel = 0.f;                 // kolecko (kladne = od sebe)
    bool    mouse_down[3] = {};
    bool    mouse_clicked[3] = {};       // stisk v tomto snimku
    bool    mouse_released[3] = {};
    bool    mouse_double_clicked[3] = {};
    uint8_t mods = ModNone;
    bool    text_input_active = false;   // pise se do pole: zkratky nechat byt
    bool    any_item_active = false;     // nektery widget prave drzi mys nebo klavesnici
    bool    any_item_hovered = false;    // mys je nad nekterym widgetem
    bool    key_down[kKeyCount] = {};
    bool    key_pressed[kKeyCount] = {};    // stisk v tomto snimku (bez opakovani)
    bool    key_repeated[kKeyCount] = {};   // opakovani pri drzeni
    bool    key_released[kKeyCount] = {};

    // true = klavesa byla v tomto snimku stisknuta; s `repeat` i pri automatickem opakovani.
    // Vlakno: GUI. Chybu nehlasi (Key::None a Count vraci false).
    bool keyPressed(Key key, bool repeat = false) const {
        const int index = static_cast<int>(key);
        if (index <= 0 || index >= kKeyCount) return false;
        return key_pressed[index] || (repeat && key_repeated[index]);
    }
    // true = klavesa je drzena. Vlakno: GUI. Chybu nehlasi.
    bool keyDown(Key key) const {
        const int index = static_cast<int>(key);
        return index > 0 && index < kKeyCount && key_down[index];
    }
    // true = klavesa byla v tomto snimku pustena. Vlakno: GUI. Chybu nehlasi.
    bool keyReleased(Key key) const {
        const int index = static_cast<int>(key);
        return index > 0 && index < kKeyCount && key_released[index];
    }
    // true = zkratka byla stisknuta (presna shoda modifikatoru po normalizeMods: ModPrimary =
    // Cmd na macOS, Ctrl jinde). Kdyz se pise do textoveho pole, vraci vzdy false.
    // Vlakno: GUI. Chybu nehlasi.
    bool shortcut(Shortcut s) const {
        if (text_input_active) return false;
        return keyPressed(s.key) && normalizeMods(mods) == normalizeMods(s.mods);
    }
    // true = je drzen hlavni modifikator zkratek (Cmd na macOS, Ctrl jinde). Vlakno: GUI.
    bool primary() const { return (normalizeMods(mods) & ModPrimary) != 0; }
    // true = je drzen Shift (jemny krok posuvniku apod.). Vlakno: GUI. Chybu nehlasi.
    bool shift() const { return (mods & ModShift) != 0; }
};

// Stav ukazatele vuci JEDNE oblasti (platno, casova osa, viewport). Souradnice jsou v logickych
// bodech okna (stejne jako Box oblasti). Tento typ pouziva i view3d::Viewport pro orbit a tah bodu.
struct Pointer {
    bool  hovered = false;               // mys je nad oblasti
    bool  pressed = false;               // stisk v tomto snimku
    bool  down = false;                  // tlacitko je drzeno a stisk zacal v oblasti
    bool  released = false;              // pusteni v tomto snimku
    bool  clicked = false;               // stisk a pusteni bez tahu
    bool  double_clicked = false;
    bool  dragging = false;              // tah (za prahem) prave probiha
    bool  drag_started = false;
    bool  drag_ended = false;
    Vec   pos;                           // kde ukazatel prave je
    Vec   drag_start;                    // kde tah zacal
    Vec   drag_delta;                    // pos - drag_start
    float wheel = 0.f;                   // kolecko, jen kdyz je mys nad oblasti
    int   button = MouseLeft;            // ktere tlacitko udalost vyvolalo (MouseLeft / Right / Middle)
    uint8_t mods = ModNone;              // modifikatory v okamziku udalosti
};

// Casy snimku (drive ImGui::GetIO().DeltaTime, GetTime a FrameStats).
struct FrameInfo {
    uint64_t index = 0;                  // poradove cislo snimku
    double   time = 0.0;                 // cas GUI [s] od startu, pro animace
    float    delta = 0.f;                // delka minuleho snimku [s]
    float    cpu_ms = 0.f;               // zmereny cas CPU minuleho snimku (0 = neznamo)
    float    present_ms = 0.f;           // zmereny cas prezentace minuleho snimku (0 = neznamo)
};

}  // namespace ithaca::view
