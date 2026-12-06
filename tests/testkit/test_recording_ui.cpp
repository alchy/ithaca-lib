// @component testkit-tests
// @purpose   Test zapisujiciho Ui: rozvrzeni, uplna id, prepis, skriptovany vstup, zakazane a zamcene widgety, kontejnery.
// @depends   testkit, view, hooks
#include <doctest.h>

#include <ithaca/hooks/jobs.h>
#include <ithaca/testkit/fake_hooks.h>
#include <ithaca/testkit/recording_ui.h>
#include <ithaca/view/ui.h>

#include <string>
#include <vector>

using namespace ithaca;

namespace {

// true = nektery radek prepisu obsahuje dany text.
bool hasLine(const testkit::RecordingUi& ui, const std::string& part) {
    for (const std::string& line : ui.lines()) {
        if (line.find(part) != std::string::npos) return true;
    }
    return false;
}

}  // namespace

TEST_CASE("recording ui: tok shora dolu, sameLine a presne umisteni") {
    testkit::RecordingUi ui({0.f, 0.f, 800.f, 600.f});
    ui.beginFrame();
    ui.text("Hello");                                 // 5 znaku x 7 bodu, vyska radku Body 18
    ui.button("a", "OK");                             // pod textem
    ui.sameLine();
    ui.button("b", "Cancel");                         // na stejnem radku
    ui.button("c", "Next");                           // novy radek
    ui.place({500.f, 400.f, 120.f, 40.f});
    ui.button("d", "Placed");                         // presne misto, tok se nezmeni
    ui.button("e", "After");
    ui.endFrame();

    CHECK(ui.lines()[0] == "text [0,0 35x18] \"Hello\"");
    CHECK(ui.lines()[1] == "button a [0,24 30x24] \"OK\"");
    CHECK(ui.lines()[2] == "button b [38,24 58x24] \"Cancel\"");
    CHECK(ui.lines()[3] == "button c [0,54 44x24] \"Next\"");
    CHECK(ui.lines()[4] == "button d [500,400 120x40] \"Placed\"");
    CHECK(ui.lines()[5] == "button e [0,84 51x24] \"After\"");
    CHECK(ui.boxOf("d").x == 500.f);
    CHECK(ui.has("e"));
    CHECK_FALSE(ui.has("zzz"));
}

TEST_CASE("recording ui: uplne id je cesta z panelu a pushId") {
    testkit::RecordingUi ui;
    ui.beginFrame();
    REQUIRE(ui.beginPanel("left", {0.f, 0.f, 300.f, 400.f}));
    for (int i = 0; i < 2; ++i) {
        ui.pushId(i);
        ui.button("remove", "Remove");
        ui.popId();
    }
    ui.endPanel();
    ui.endFrame();

    CHECK(hasLine(ui, "panel left [0,0 300x400]"));
    CHECK(hasLine(ui, "  button left/0/remove"));     // obsah panelu je v prepisu odsazeny
    CHECK(hasLine(ui, "  button left/1/remove"));

    // Skript smi uvest celou cestu nebo jeji konec od lomitka - ne ale kus slova.
    int clicks = 0;
    auto frame = [&]() {
        ui.beginFrame();
        if (ui.beginPanel("left", {0.f, 0.f, 300.f, 400.f})) {
            for (int i = 0; i < 2; ++i) {
                ui.pushId(i);
                if (ui.button("remove", "Remove").clicked) clicks += 10 + i;
                ui.popId();
            }
            ui.endPanel();
        }
        ui.endFrame();
    };
    ui.click("left/1/remove");
    frame();
    CHECK(clicks == 11);
    ui.click("0/remove");
    frame();
    CHECK(clicks == 21);
    ui.click("move");                                 // "move" neni konec cesty od lomitka
    frame();
    CHECK(clicks == 21);
    REQUIRE(ui.unusedActions().size() == 1);
    CHECK(ui.unusedActions()[0] == "click move");

    // Skript plati jen pro jeden snimek.
    frame();
    CHECK(clicks == 21);
    CHECK(ui.unusedActions().empty());
}

TEST_CASE("recording ui: hodnoty - posuvniky, text, vybery, prepinace") {
    testkit::RecordingUi ui;
    float gain = 0.5f;
    int voices = 4;
    int shape = 0;
    int tab = 0;
    int page = 0;
    bool bright = false;
    bool mono = false;
    int mode = 1;
    uint32_t mask = 0b001;
    std::string name = "old";
    const char* const shapes[] = {"sine", "saw", "square"};
    view::Response gain_response, name_response;

    auto frame = [&]() {
        ui.beginFrame();
        gain_response = ui.sliderFloat("gain", "GAIN", gain, {0.f, 1.f, 0.5f, "%.2f", false});
        ui.sliderInt("voices", "VOICES", voices, 1, 16);
        ui.combo("shape", "SHAPE", shape, shapes, 3);
        ui.tabBar("tabs", shapes, 3, tab);
        ui.pager("pager", page, 5);
        ui.toggle("bright", "BRIGHT", bright);
        ui.checkbox("mono", "MONO", mono);
        ui.radio("mode-a", "A", mode, 0);
        ui.radio("mode-b", "B", mode, 1);
        ui.chipRowMask("chips", {0.f, 500.f, 300.f, 30.f}, shapes, 3, mask);
        name_response = ui.inputText("name", name);
        ui.endFrame();
    };

    ui.setFloat("gain", 7.f);                         // mimo rozsah: orizne se
    ui.setInt("voices", 12);
    ui.select("shape", 2);
    ui.select("tabs", 1);
    ui.select("pager", 99);                           // orizne se na posledni stranku
    ui.click("bright");
    ui.click("mono");
    ui.click("mode-a");
    ui.setInt("chips", 2);
    ui.setText("name", "new name");
    frame();

    CHECK(ui.unusedActions().empty());
    CHECK(gain == 1.f);
    CHECK(gain_response.changed);
    CHECK(gain_response.edited);
    CHECK(static_cast<bool>(gain_response));          // if (ui.sliderFloat(...)) funguje
    CHECK(voices == 12);
    CHECK(shape == 2);
    CHECK(tab == 1);
    CHECK(page == 4);
    CHECK(bright);
    CHECK(mono);
    CHECK(mode == 0);
    CHECK(mask == 0b101u);
    CHECK(name == "new name");
    CHECK(name_response.edited);

    // Dalsi snimek bez skriptu: nic se nemeni a prepis ukazuje nove hodnoty.
    frame();
    CHECK_FALSE(gain_response.changed);
    CHECK(hasLine(ui, "sliderFloat gain"));
    CHECK(hasLine(ui, "value=1 range=0..1"));
    CHECK(hasLine(ui, "combo shape"));
    CHECK(hasLine(ui, "index=2 \"square\" of 3"));
    CHECK(hasLine(ui, "toggle bright"));
    CHECK(hasLine(ui, "\"BRIGHT\" on"));
    CHECK(hasLine(ui, "value=\"new name\""));

    // Stejna hodnota znovu neni zmena.
    ui.setFloat("gain", 1.f);
    frame();
    CHECK_FALSE(gain_response.changed);
    CHECK(ui.unusedActions().empty());
}

TEST_CASE("recording ui: pravy klik, dvojklik a hover") {
    testkit::RecordingUi ui;
    float value = 0.8f;
    view::Response response;
    auto frame = [&]() {
        ui.beginFrame();
        response = ui.paramSlider("cutoff", "CUTOFF", value, {0.f, 1.f, 0.25f, "%.2f", true});
        ui.tooltip("Filter cutoff");
        ui.endFrame();
    };

    ui.rightClick("cutoff");
    frame();
    CHECK(response.secondary_clicked);
    CHECK_FALSE(response.clicked);
    CHECK(value == 0.8f);

    ui.doubleClick("cutoff");                         // dvojklik = vychozi hodnota
    frame();
    CHECK(response.double_clicked);
    CHECK(response.changed);
    CHECK(value == 0.25f);

    ui.hover("cutoff");
    frame();
    CHECK(response.hovered);
    CHECK(ui.lastHovered());                          // tooltip se vztahuje k poslednimu widgetu
    CHECK(hasLine(ui, "tooltip \"Filter cutoff\" [shown]"));
    frame();
    CHECK(hasLine(ui, "tooltip \"Filter cutoff\""));
    CHECK_FALSE(hasLine(ui, "[shown]"));
    CHECK(hasLine(ui, "def=0.25 log"));
}

TEST_CASE("recording ui: zakazany a zamceny widget nereaguje, zbytek ano") {
    testkit::RecordingUi ui;
    hooks::LockInfo lock;
    lock.locked = true;
    lock.job = 7;
    lock.job_label = "Export";
    float chin = 0.f;
    int presses = 0;

    auto frame = [&](const hooks::LockInfo& info) {
        ui.beginFrame();
        ui.beginLocked(info);
        ui.sliderFloat("chin_height", "CHIN HEIGHT", chin, {-1.f, 1.f, 0.f, "%.2f", false});
        ui.endLocked();
        if (ui.button("preview", "Preview").clicked) ++presses;      // mimo zamek: zivy
        ui.beginDisabled(true);
        if (ui.button("apply", "Apply").clicked) presses += 100;
        ui.endDisabled();
        ui.beginDisabled(false);                                        // podminka neplati: zivy
        if (ui.button("help", "Help").clicked) presses += 1000;
        ui.endDisabled();
        ui.endFrame();
    };

    ui.setFloat("chin_height", 0.5f);
    ui.click("preview");
    ui.click("apply");
    ui.click("help");
    frame(lock);
    CHECK(chin == 0.f);                               // zamceno
    CHECK(presses == 1001);
    CHECK(ui.blockedActions() == 2);
    CHECK(ui.unusedActions().empty());                // skript widget trefil, jen byl zamceny
    CHECK(hasLine(ui, "sliderFloat chin_height"));
    CHECK(hasLine(ui, "[locked by \"Export\"]"));
    CHECK(hasLine(ui, "\"Apply\" [disabled]"));
    CHECK_FALSE(hasLine(ui, "\"Preview\" ["));

    // Uloha dobehla: stejny ovladac uz reaguje.
    ui.setFloat("chin_height", 0.5f);
    frame(hooks::LockInfo{});
    CHECK(chin == 0.5f);
    CHECK(ui.blockedActions() == 0);
}

TEST_CASE("recording ui: popup, modal a nabidka") {
    testkit::RecordingUi ui;
    bool deleted = false;
    view::ModalAction last = view::ModalAction::None;
    bool menu_clicked = false;

    auto frame = [&]() {
        ui.beginFrame();
        if (ui.button("delete", "Delete").clicked) ui.openPopup("confirm");
        if (ui.beginModal("confirm", "Delete project?")) {
            ui.text("This cannot be undone.");
            if (ui.button("yes", "Delete").clicked) {
                deleted = true;
                ui.closePopup();
            }
            last = ui.endModal();
        }
        if (ui.button("more", "...").clicked) ui.openPopup("menu");
        if (ui.beginPopup("menu")) {
            if (ui.menuItem("rename", "Rename", "F2")) menu_clicked = true;
            ui.menuItem("locked", "Locked", nullptr, false);
            ui.endPopup();
        }
        ui.endFrame();
    };

    frame();
    CHECK_FALSE(ui.popupOpen("confirm"));
    CHECK_FALSE(hasLine(ui, "modal confirm"));

    ui.click("delete");
    frame();                                          // modal se otevre a hned vykresli
    CHECK(ui.popupOpen("confirm"));
    CHECK(hasLine(ui, "modal confirm"));
    CHECK(hasLine(ui, "\"Delete project?\""));
    CHECK(hasLine(ui, "  button confirm/yes"));

    ui.modal("confirm", view::ModalAction::Cancel);   // Esc
    frame();
    CHECK(last == view::ModalAction::Cancel);
    CHECK(ui.popupOpen("confirm"));                   // modal se sam nezavira - zavira ho stranka

    ui.click("confirm/yes");
    frame();
    CHECK(deleted);
    CHECK_FALSE(ui.popupOpen("confirm"));

    ui.click("more");
    frame();
    ui.click("menu/rename");
    ui.click("menu/locked");
    frame();
    CHECK(menu_clicked);
    CHECK(ui.blockedActions() == 1);                  // zakazana polozka nabidky
    CHECK(hasLine(ui, "shortcut=\"F2\""));
}

TEST_CASE("recording ui: rolovani, listClip a vlastni posuvnik") {
    testkit::RecordingUi ui;
    view::ListRange range;
    float max_scroll = 0.f;
    auto frame = [&](float set_scroll) {
        ui.beginFrame();
        if (ui.beginScroll("list", {0.f, 100.f, 300.f, 200.f})) {
            if (set_scroll >= 0.f) ui.setScrollY(set_scroll);
            range = ui.listClip(1000, 20.f);          // 1000 radku po 20 bodech, videt je 10
            for (int i = range.first; i < range.last; ++i) {
                ui.pushId(i);
                ui.selectable("row", "Row", false);
                ui.popId();
            }
            max_scroll = ui.scrollMaxY();
            ui.endScroll();
        }
        ui.endFrame();
    };

    frame(-1.f);
    CHECK(range.first == 0);
    CHECK(range.last == 10);
    CHECK(ui.has("list/0/row"));
    CHECK_FALSE(ui.has("list/10/row"));               // mimo vyrez se nekresli

    frame(400.f);                                     // nastaveni plati od dalsiho snimku
    frame(-1.f);
    CHECK(range.first == 20);
    CHECK(range.last == 30);
    CHECK(max_scroll == doctest::Approx(1000.f * 20.f - 200.f));
    CHECK(hasLine(ui, "scroll list [0,100 300x200] y=400"));
}

TEST_CASE("recording ui: tabulka se sloupci a radky") {
    testkit::RecordingUi ui({0.f, 0.f, 600.f, 400.f});
    int picked = -1;
    auto frame = [&]() {
        ui.beginFrame();
        view::TableOptions options;
        options.row_background = true;
        if (ui.beginTable("notes", 3, options)) {
            ui.tableColumn("KEY", {80.f, 1.f});
            ui.tableColumn("FILE", {0.f, 3.f});
            ui.tableColumn("LEVEL", {0.f, 1.f});
            ui.tableHeader();
            for (int row = 0; row < 2; ++row) {
                ui.tableNextRow();
                ui.pushId(row);
                ui.tableNextColumn();
                view::SelectableOptions span;
                span.span_columns = true;
                if (ui.selectable("key", row == 0 ? "C4" : "D4", picked == row, span).clicked) picked = row;
                ui.tableNextColumn();
                ui.text(row == 0 ? "c4.wav" : "d4.wav");
                ui.tableNextColumn();
                ui.text("-6 dB");
                ui.popId();
            }
            ui.endTable();
        }
        ui.button("after", "After table");
        ui.endFrame();
    };

    ui.click("notes/1/key");
    frame();
    CHECK(picked == 1);
    CHECK(hasLine(ui, "table notes [0,0 600x0] columns=3"));
    CHECK(hasLine(ui, "header \"KEY\":80 \"FILE\":390 \"LEVEL\":130"));   // zbytek 520 v pomeru 3:1
    CHECK(ui.boxOf("notes/0/key").x == 0.f);
    CHECK(ui.boxOf("notes/0/key").w == doctest::Approx(600.f));           // pres vsechny sloupce
    CHECK(ui.boxOf("notes/1/key").y > ui.boxOf("notes/0/key").y);
    CHECK(hasLine(ui, "text [80,24 42x18] \"c4.wav\""));                  // bunka druheho sloupce
    CHECK(ui.boxOf("after").y >= ui.boxOf("notes/1/key").bottom());       // tok pokracuje pod tabulkou

    frame();
    CHECK(hasLine(ui, "\"D4\" selected"));
}

TEST_CASE("recording ui: skupina, sirka dalsiho widgetu, kurzor a rozmery") {
    testkit::RecordingUi ui({0.f, 0.f, 800.f, 600.f});
    ui.beginFrame();
    ui.beginGroup();
    ui.button("a", "A");
    ui.button("b", "Longer");
    const view::Box group = ui.endGroup();
    ui.sameLine();
    ui.button("c", "Right of group");

    ui.setNextWidth(300.f);
    float value = 0.f;
    ui.sliderFloat("wide", "WIDE", value, {0.f, 1.f, 0.f, "%.2f", false});
    ui.setCursorPos({400.f, 300.f});
    CHECK(ui.cursorPos().x == 400.f);
    ui.button("d", "At cursor");
    ui.indent(20.f);
    ui.button("e", "Indented");
    ui.unindent(20.f);
    ui.text("name");
    ui.sameLineAt(200.f);                             // hodnota vzdy ve sloupci x = 200
    ui.button("f", "Value");
    ui.endFrame();
    CHECK(ui.boxOf("f").x == 200.f);
    CHECK(ui.boxOf("f").y == ui.boxOf("e").bottom() + 6.f);

    CHECK(group.x == 0.f);
    CHECK(group.w == doctest::Approx(ui.boxOf("b").w));           // sirka podle nejsirsiho prvku
    CHECK(group.h == doctest::Approx(24.f + 6.f + 24.f));
    CHECK(ui.boxOf("c").x == doctest::Approx(group.right() + 8.f));
    CHECK(ui.boxOf("c").y == group.y);
    CHECK(ui.boxOf("wide").w == 300.f);
    CHECK(ui.boxOf("d").x == 400.f);
    CHECK(ui.boxOf("d").y == 300.f);
    CHECK(ui.boxOf("e").x == 20.f);
    CHECK(ui.textWidth("abcd", view::Font::Body) == 28.f);
    CHECK(ui.lineHeight(view::Font::Number) == 28.f);
    CHECK(ui.available().x > 0.f);
    CHECK(ui.metrics().frame_height == 24.f);
}

TEST_CASE("recording ui: klavesy, casy snimku, kurzor a ukazatel v oblasti") {
    testkit::RecordingUi ui;
    ui.setFrameTimes(3.5f, 1.25f);
    ui.pressKey(view::Key::KeypadEnter);
    ui.pressKey(view::Key::S, view::ModPrimary);
    view::Pointer drag;
    drag.dragging = true;
    drag.button = view::MouseRight;
    drag.drag_delta = {12.f, -4.f};
    ui.setPointer("timeline", drag);

    ui.beginFrame(0.02f);
    CHECK(ui.input().keyPressed(view::Key::KeypadEnter));
    CHECK(ui.input().shortcut({view::Key::S, view::ModPrimary}));
    CHECK(ui.frame().delta == doctest::Approx(0.02f));
    CHECK(ui.frame().cpu_ms == 3.5f);
    CHECK(ui.frame().present_ms == 1.25f);
    CHECK(ui.frame().index == 1);
    CHECK(ui.time() == doctest::Approx(0.02));
    const view::Pointer seen = ui.pointer("timeline", {0.f, 500.f, 800.f, 60.f});
    CHECK(seen.dragging);
    CHECK(seen.button == view::MouseRight);
    CHECK(seen.drag_delta.x == 12.f);
    ui.setMouseCursor(view::CursorShape::ResizeHorizontal);
    ui.endFrame();
    CHECK(ui.mouseCursor() == view::CursorShape::ResizeHorizontal);
    CHECK(ui.unusedActions().empty());

    ui.beginFrame();                                  // klavesy plati jeden snimek
    CHECK_FALSE(ui.input().keyPressed(view::Key::KeypadEnter));
    CHECK(ui.frame().index == 2);
    CHECK_FALSE(ui.pointer("timeline", {0.f, 500.f, 800.f, 60.f}).dragging);
    ui.endFrame();
}

TEST_CASE("recording ui: vychozi celky - sluzba a odznak uloh") {
    testkit::RecordingUi ui;
    testkit::FakeServiceControl service;
    std::vector<hooks::JobInfo> jobs;
    jobs.push_back(testkit::makeJob(1, "Fit", hooks::JobState::Running, 1, 4));
    jobs.push_back(testkit::makeJob(2, "Track", hooks::JobState::Queued));

    auto frame = [&]() {
        ui.beginFrame();
        const view::ServiceAction action = ui.serviceControls("deform", service.status());
        if (action == view::ServiceAction::Start) (void)service.start();
        if (action == view::ServiceAction::Pause) service.pause();
        if (action == view::ServiceAction::Resume) service.resume();
        if (action == view::ServiceAction::Stop) service.stop();
        ui.jobBadge("badge", jobs.data(), static_cast<int>(jobs.size()));
        ui.endFrame();
    };

    frame();
    CHECK(ui.has("deform/start"));
    CHECK_FALSE(ui.has("deform/stop"));
    CHECK(hasLine(ui, "\"Stopped\""));
    CHECK(hasLine(ui, "smallButton badge"));
    CHECK(hasLine(ui, "\"1 running, 1 queued\""));

    ui.click("deform/start");
    frame();
    CHECK(service.start_calls == 1);
    frame();
    CHECK(ui.has("deform/pause"));
    CHECK(ui.has("deform/stop"));
    CHECK(hasLine(ui, "\"Running\""));

    ui.click("deform/pause");
    frame();
    frame();
    CHECK(ui.has("deform/resume"));
    CHECK(hasLine(ui, "\"Paused\""));

    ui.click("deform/stop");
    frame();
    CHECK(service.stop_calls == 1);

    service.state.phase = hooks::ServicePhase::Failed;
    service.state.error = "worker crashed";
    frame();
    CHECK(hasLine(ui, "\"worker crashed\" Error"));
    CHECK(ui.has("deform/start"));                    // po chybe jde sluzbu spustit znovu
}

TEST_CASE("recording ui: panel s vyskou podle obsahu (karta kolem toku)") {
    testkit::RecordingUi ui;
    view::PanelStyle style;
    style.auto_height = true;
    style.border = true;

    ui.hover("card");
    ui.beginFrame();
    REQUIRE(ui.beginPanel("card", {100.f, 50.f, 300.f, 0.f}, style));
    ui.button("a", "A");
    ui.button("b", "B");
    ui.endPanel();
    const view::Box card = ui.lastBox();
    const bool over_card = ui.lastHovered();
    ui.endFrame();

    // Okraj 10 + tlacitko 24 + mezera 6 + tlacitko 24 + okraj 10.
    CHECK(card.h == doctest::Approx(74.f));
    CHECK(card.y == 50.f);
    CHECK(over_card);                                 // klik na pozadi karty: lastHovered + Input
    CHECK(ui.boxOf("card").h == doctest::Approx(74.f));
    CHECK(hasLine(ui, "panel card [100,50 300xauto]"));
    CHECK(hasLine(ui, "panelEnd card [100,50 300x74]"));
    CHECK(ui.unusedActions().empty());
}

TEST_CASE("recording ui: neparovy end je videt v prepisu") {
    testkit::RecordingUi ui;
    ui.beginFrame();
    ui.endPanel();                                    // chyba stranky
    ui.endFrame();
    CHECK(hasLine(ui, "!! unbalanced end of panel"));
}
