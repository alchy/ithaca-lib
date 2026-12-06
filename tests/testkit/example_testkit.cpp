// @component testkit-tests
// @purpose   Prekladany priklad ze stranky docs/api/testkit.md (kod mezi znackami je v dokumentaci).
// @depends   testkit, view, hooks
#include <doctest.h>

// [example]
#include <ithaca/hooks/command.h>
#include <ithaca/testkit/fake_hooks.h>
#include <ithaca/testkit/recording_ui.h>
#include <ithaca/view/ui.h>

#include <string>

// Prikaz, ktery stranka posila sluzbe (typ patri aplikaci).
struct RenameProject {
    std::string name;
};

// Testovana stranka: pole se jmenem a tlacitko, ktere posle prikaz.
void drawRenamePage(ithaca::view::Ui& ui, std::string& name, ithaca::hooks::ICommandQueue<RenameProject>& commands) {
    if (!ui.beginPanel("rename", {0.f, 0.f, 400.f, 120.f})) return;
    ui.inputText("name", name);
    ui.beginDisabled(name.empty());                   // prazdne jmeno nejde ulozit
    if (ui.button("save", "Save").clicked) commands.post({name});
    ui.endDisabled();
    ui.endPanel();
}

// Test bez okna: naskriptuj vstup, vykresli snimek, zkontroluj prikaz a prepis.
std::string runRenameTest(ithaca::testkit::FakeCommandQueue<RenameProject>& commands) {
    ithaca::testkit::RecordingUi ui;
    std::string name = "head-01";

    ui.setText("name", "head-02");                    // plati pro pristi snimek
    ui.beginFrame();
    drawRenamePage(ui, name, commands);
    ui.endFrame();

    ui.click("save");
    ui.beginFrame();
    drawRenamePage(ui, name, commands);
    ui.endFrame();
    if (!ui.unusedActions().empty()) return "script missed: " + ui.unusedActions()[0];
    return ui.transcript();
}
// [/example]

TEST_CASE("priklad testkit: skript, prikaz a prepis") {
    ithaca::testkit::FakeCommandQueue<RenameProject> commands;
    const std::string transcript = runRenameTest(commands);

    REQUIRE(commands.posted.size() == 1);
    CHECK(commands.posted[0].name == "head-02");
    CHECK(transcript ==
          "panel rename [0,0 400x120]\n"
          "  inputText rename/name [12,10 240x24] value=\"head-02\"\n"
          "  button rename/save [12,40 44x24] \"Save\"\n");
}
