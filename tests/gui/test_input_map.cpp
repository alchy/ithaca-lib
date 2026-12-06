// @component gui-tests
// @purpose   Test prevodu modifikatoru ImGui na view::Mod: Cmd na macOS = ModPrimary i pres prohozeni Super/Ctrl v ImGui, fyzicke ModCtrl a ModSuper, zkratky pres vstriknuty vstup.
// @depends   gui, view
// @thread    gui
//
// Bezi bez okna (beh bez okna ma skutecny kontext ImGui), takze i na stroji bez displeje.
#include <doctest.h>

#include "gui_test_app.h"
#include "input_map.h"

#include <ithaca/gui/app.h>
#include <ithaca/view/app.h>
#include <ithaca/view/input.h>
#include <ithaca/view/ui.h>

#include <imgui.h>

#include <memory>

using namespace ithaca;
using view::Key;

namespace {

// Aplikace, ktera si kazdy snimek zapamatuje modifikatory a zkratky s klavesou S.
struct ShortcutLog {
    uint8_t mods = 0;
    bool primary_s = false;   // shortcut({S, ModPrimary})
    bool ctrl_s = false;      // shortcut({S, ModCtrl})
    bool super_s = false;     // shortcut({S, ModSuper})
};

class ShortcutApp final : public view::IApp {
public:
    explicit ShortcutApp(ShortcutLog& log) : log_(log) {}
    void draw(view::Ui& ui) override {
        const view::Input& input = ui.input();
        log_.mods = input.mods;
        log_.primary_s = log_.primary_s || input.shortcut({Key::S, view::ModPrimary});
        log_.ctrl_s = log_.ctrl_s || input.shortcut({Key::S, view::ModCtrl});
        log_.super_s = log_.super_s || input.shortcut({Key::S, view::ModSuper});
    }

private:
    ShortcutLog& log_;
};

std::unique_ptr<gui::AppHost> openShortcutApp(const gui_test::TempDir& dir, ShortcutLog& log) {
    Result<std::unique_ptr<gui::AppHost>> opened =
        gui::AppHost::open(gui_test::testSpec(dir, true), [&log](gui::AppServices&) { return std::make_unique<ShortcutApp>(log); });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    return opened.take();
}

// Stisk a pusteni S s drzenymi modifikatory; vrati zaznam zkratek.
ShortcutLog pressS(gui::AppHost& host, ShortcutLog& log, uint8_t mods) {
    log = ShortcutLog{};
    host.injectModifiers(mods);
    host.frame();
    host.injectKey(Key::S, true);
    host.frame();
    const ShortcutLog seen = log;
    host.injectKey(Key::S, false);
    host.injectModifiers(view::ModNone);
    host.frame();
    host.frame();
    return seen;
}

}  // namespace

TEST_CASE("input: prevod modifikatoru ImGui s prohozenim Cmd/Ctrl (macOS) i bez nej") {
    // macOS: ImGui prohodi Super a Ctrl -> io.KeyCtrl je fyzicky Cmd.
    const uint8_t mac_cmd = gui::modsFromImGui(false, true, false, false, true);
    CHECK((mac_cmd & view::ModSuper) != 0);
    CHECK((mac_cmd & view::ModCtrl) == 0);
    const uint8_t mac_ctrl = gui::modsFromImGui(false, false, false, true, true);
    CHECK((mac_ctrl & view::ModCtrl) != 0);
    CHECK((mac_ctrl & view::ModSuper) == 0);
    // Bez prohozeni (Windows, Linux): io.KeyCtrl je fyzicky Ctrl.
    const uint8_t win_ctrl = gui::modsFromImGui(false, true, false, false, false);
    CHECK((win_ctrl & view::ModCtrl) != 0);
    const uint8_t win_super = gui::modsFromImGui(false, false, false, true, false);
    CHECK((win_super & view::ModSuper) != 0);
#if defined(__APPLE__)
    CHECK((mac_cmd & view::ModPrimary) != 0);
    CHECK((mac_ctrl & view::ModPrimary) == 0);
#else
    CHECK((win_ctrl & view::ModPrimary) != 0);
    CHECK((win_super & view::ModPrimary) == 0);
#endif
    // Shift a Alt se nemeni.
    CHECK(gui::modsFromImGui(true, false, true, false, true) == (view::ModShift | view::ModAlt));
}

TEST_CASE("input: normalizeMods - ModPrimary a jeho fyzicka klavesa jsou totez") {
    CHECK(view::normalizeMods(view::ModPrimary) == view::normalizeMods(view::kPrimaryPhysicalMod));
    CHECK(view::normalizeMods(view::ModShift) == view::ModShift);
    view::Input input;
    input.key_pressed[static_cast<int>(Key::Z)] = true;
    input.mods = view::kPrimaryPhysicalMod;            // jen fyzicka klavesa (napr. z RecordingUi)
    CHECK(input.shortcut({Key::Z, view::ModPrimary}));
    CHECK(input.primary());
    input.mods = view::ModPrimary;
    CHECK(input.shortcut({Key::Z, view::kPrimaryPhysicalMod}));
    CHECK_FALSE(input.shortcut({Key::Z, static_cast<uint8_t>(view::ModPrimary | view::ModShift)}));
}

TEST_CASE("input: hlavni modifikator pres vstriknuty vstup splni shortcut(ModPrimary)") {
    gui_test::TempDir dir;
    ShortcutLog log;
    std::unique_ptr<gui::AppHost> host = openShortcutApp(dir, log);
    host->frame();

    const ShortcutLog primary = pressS(*host, log, view::ModPrimary);
    CHECK(primary.primary_s);
    CHECK((primary.mods & view::ModPrimary) != 0);
#if defined(__APPLE__)
    CHECK(primary.super_s);                 // Cmd = fyzicky Super
    CHECK_FALSE(primary.ctrl_s);
    const ShortcutLog ctrl = pressS(*host, log, view::ModCtrl);
    CHECK(ctrl.ctrl_s);                     // fyzicky Ctrl na macOS NENI hlavni modifikator
    CHECK_FALSE(ctrl.primary_s);
#else
    CHECK(primary.ctrl_s);
    CHECK_FALSE(primary.super_s);
#endif
    host->close();
}

TEST_CASE("input: udalosti jako z backendu SDL - Cmd (ImGuiMod_Super) je na macOS ModPrimary") {
    gui_test::TempDir dir;
    ShortcutLog log;
    std::unique_ptr<gui::AppHost> host = openShortcutApp(dir, log);
    host->frame();
    // Backend SDL posila fyzicky Cmd/Win jako ImGuiMod_Super a Ctrl jako ImGuiMod_Ctrl.
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Super, true);
    host->frame();
    host->injectKey(Key::S, true);
    host->frame();
    CHECK((log.mods & view::ModSuper) != 0);
    CHECK((log.mods & view::ModCtrl) == 0);
#if defined(__APPLE__)
    CHECK(log.primary_s);
#else
    CHECK_FALSE(log.primary_s);
#endif
    CHECK(log.super_s);
    host->injectKey(Key::S, false);
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Super, false);
    host->frame();

    log = ShortcutLog{};
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, true);
    host->frame();
    host->injectKey(Key::S, true);
    host->frame();
    CHECK((log.mods & view::ModCtrl) != 0);
    CHECK(log.ctrl_s);
#if defined(__APPLE__)
    CHECK_FALSE(log.primary_s);
#else
    CHECK(log.primary_s);
#endif
    host->close();
}
