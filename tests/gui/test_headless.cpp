// @component gui-tests
// @purpose   Test behu aplikace bez okna: poradi hooku, vstriknuty vstup (klik, text, klavesa, tah), zavirani, pretazeni, ukazkova stranka ve vsech motivech, neimplementovane funkce.
// @depends   gui, view
// @thread    gui
//
// Vse bezi nad skutecnou implementaci view::Ui (ImGui) bez SDL a bez OpenGL - i na stroji bez
// displeje.
#include <doctest.h>

#include "gui_test_app.h"

#include <ithaca/gui/app.h>
#include <ithaca/gui/theme.h>
#include <ithaca/view/canvas.h>
#include <ithaca/view/grid.h>
#include <ithaca/view/ui.h>

#include <memory>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

// Otevre hostitele bez okna se zkusebni aplikaci.
std::unique_ptr<gui::AppHost> openProbe(const gui_test::TempDir& dir, gui_test::ProbeLog& log) {
    Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(
        gui_test::testSpec(dir, true), [&log](gui::AppServices& services) { return std::make_unique<gui_test::ProbeApp>(services, log); });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    return opened.take();
}

void frames(gui::AppHost& host, int count) {
    for (int i = 0; i < count; ++i) host.frame();
}

// Klik levym tlacitkem na bod: ImGui zpracuje nejvys jednu udalost tlacitka za snimek.
void click(gui::AppHost& host, view::Vec pos) {
    host.injectMouseMove(pos);
    host.frame();
    host.injectMouseButton(view::MouseLeft, true);
    host.frame();
    host.injectMouseButton(view::MouseLeft, false);
    host.frame();
    host.frame();
}

// Aplikace, ktera kazdy snimek zavola widgety vsech skupin a cele platno.
class EverythingApp final : public view::IApp {
public:
    view::Pointer drag;                  // stav oblasti ukazatele
    bool drag_started_seen = false;
    bool drag_ended_seen = false;
    bool clicked_seen = false;
    float scroll_max = 0.f;

    void draw(view::Ui& ui) override {
        using namespace ithaca::view;
        // (Popupy, modal a ostatni widgety doplnene v M7 testuje test_widgets.cpp.)
        const char* const items[] = {"one", "two"};
        int selected = 0;

        // --- jedno volani kazde skupiny widgetu ---
        ui.setCursorPos({520.f, 20.f});
        ui.beginGroup();
        ui.text("Body text");
        ui.textWrapped("A longer text that wraps to the next line when the width is small.", 120.f);
        ui.textFit("A long text shortened with three dots", 60.f);
        ui.eyebrow("GROUP");
        ui.hint("hint");
        ui.bullet("bullet");
        ui.separator();
        ui.separatorText("separator");
        ui.hairline();
        ui.brand("ITHACA");
        ui.tooltip("tooltip");
        bool flag = true;
        ui.toggle("toggle", "TOGGLE", flag);
        ui.checkbox("check", "Check", flag);
        int option = 0;
        ui.radio("radio", "Radio", option, 1);
        ui.segmented("seg", items, 2, selected);
        int page = 0;
        ui.pager("pager", page, 5);
        ui.arrowButton("arrow", Direction::Right);
        float value = 0.5f;
        ui.sliderFloat("slider", "SLIDER", value, SliderSpec{});
        int whole = 3;
        ui.sliderInt("int", "INT", whole, 0, 10);
        ui.inputInt("input-int", "N", whole);
        ui.inputFloat("input-float", "X", value);
        ui.combo("combo", "COMBO", selected, items, 2);
        ui.progressBar(0.4f, "phase");
        ui.progressBar(-1.f);
        ui.valueField("field", "value", true);
        ui.statusBar("Ready", StatusKind::Ok);
        ui.endGroup();
        ui.meter({520.f, 520.f, 100.f, 8.f}, 0.7f);
        const float history[4] = {0.1f, 0.5f, 0.3f, 0.9f};
        ui.sparkline({640.f, 500.f, 100.f, 30.f}, history, 4, 1, 0.f, 1.f);

        if (ui.beginTable("table", 2, TableOptions{}, {10.f, 500.f, 240.f, 80.f})) {
            ui.tableColumn("Name", TableColumn{80.f, 1.f});
            ui.tableColumn("Value");
            ui.tableHeader();
            ui.tableNextRow();
            if (ui.tableNextColumn()) ui.selectable("row0", "first", false);
            if (ui.tableNextColumn()) ui.text("1");
            ui.endTable();
        }
        if (ui.beginScroll("scroll", {760.f, 20.f, 150.f, 100.f})) {
            ui.setContentHeight(400.f);
            ui.setScrollY(50.f);
            scroll_max = ui.scrollMaxY();
            ui.endScroll();
        }
        PanelStyle panel_style;
        panel_style.border = true;
        if (ui.beginPanel("panel", {760.f, 140.f, 150.f, 60.f}, panel_style)) {
            ui.pushTextScope("module");
            ui.text("panel");
            ui.popTextScope();
            ui.endPanel();
        }

        // --- platno: kazda funkce jednou ---
        Canvas& canvas = ui.canvas("all", {10.f, 10.f, 480.f, 280.f});
        const Vec points[4] = {{20.f, 20.f}, {60.f, 20.f}, {60.f, 60.f}, {20.f, 60.f}};
        canvas.setLayer(CanvasLayer::Back);
        canvas.rect({15.f, 15.f, 100.f, 100.f}, Ink::Panel, 6.f, CornersTop);
        canvas.setLayer(CanvasLayer::Front);
        canvas.line(points[0], points[2], Ink::Line);
        canvas.polyline(points, 4, Ink::Aqua, 1.f, true);
        canvas.fill(points, 4, Paint(Ink::Fill, 0.5f));
        canvas.frame({15.f, 15.f, 100.f, 100.f}, Ink::Line, 6.f);
        canvas.disc({80.f, 80.f}, 5.f, Paint::data(rgba8(40, 210, 90)));
        canvas.circle({80.f, 80.f}, 9.f, Ink::Text);
        canvas.triangle(points[0], points[1], points[2], Ink::Rose);
        canvas.bezier(points[0], points[1], points[2], Ink::Sage);
        canvas.bezierCubic(points[0], points[1], points[2], points[3], Ink::Butter);
        canvas.arc({80.f, 80.f}, 12.f, 0.f, 1.5f, Ink::Sunset);
        canvas.gradient({130.f, 15.f, 60.f, 40.f}, Ink::Aqua, Ink::Rose, Ink::Sage, Ink::Butter);
        canvas.lines(points, 2, Ink::Label);
        const Rgba colors[4] = {{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}, {1, 1, 0, 1}};
        const uint32_t triangles[6] = {0, 1, 2, 0, 2, 3};
        canvas.mesh(points, colors, 4, triangles, 2);
        canvas.image(ImageId{}, {200.f, 15.f, 40.f, 40.f});          // neplatny obrazek nekresli nic
        canvas.imageTiled(ImageId{}, {200.f, 60.f, 40.f, 40.f}, 16.f);
        canvas.pushClip({15.f, 130.f, 200.f, 60.f});
        canvas.text({20.f, 135.f}, "clipped text", Ink::Text, FontSpec(Font::Body, 1.5f));
        canvas.textFit({20.f, 160.f}, "a text that is too long for its box", 80.f, Ink::Label);
        canvas.popClip();
        canvas.popClip();                                             // navic: ignoruje se
        canvas.glow({250.f, 15.f, 40.f, 40.f}, Ink::Aqua, 6.f);
        canvas.shadow({250.f, 60.f, 40.f, 40.f}, 6.f);
        canvas.grain({300.f, 15.f, 40.f, 40.f}, 6.f, 0.5f);
        canvas.paper({300.f, 60.f, 40.f, 40.f}, 0.5f, 0.f);
        canvas.label({20.f, 200.f}, "LABEL");
        const Box plot = canvas.plotFrame({20.f, 210.f, 200.f, 60.f}, 4, 2);
        canvas.plotCurve(plot, history, 4, Ink::Aqua, Ink::Lavender, true);
        CHECK(canvas.textWidth("width") > 0.f);
        CHECK(canvas.lineHeight(Font::Body) > 0.f);
        CHECK(plot.w < 200.f);
        ui.backgroundCanvas().line({0.f, 0.f}, {10.f, 10.f}, Ink::LineSoft);

        // --- oblast ukazatele pro test tahu ---
        drag = ui.pointer("drag", {300.f, 120.f, 180.f, 160.f}, 4.f);
        if (drag.drag_started) drag_started_seen = true;
        if (drag.drag_ended) drag_ended_seen = true;
        if (drag.clicked) clicked_seen = true;
    }
};

}  // namespace

TEST_CASE("headless: runHeadless vola hooky ve spravnem poradi") {
    gui_test::TempDir dir;
    gui_test::ProbeLog log;
    const Status status = gui::runHeadless(gui_test::testSpec(dir, true),
                                           [&log](gui::AppServices& services) { return std::make_unique<gui_test::ProbeApp>(services, log); }, 3);
    CHECK_MESSAGE(status.ok(), errorText(status));
    const std::vector<std::string> expected = {"create", "frameBegin", "draw", "frameBegin", "draw", "frameBegin", "draw", "shutdown"};
    CHECK(log.calls == expected);
    CHECK(log.frames == 3);
}

TEST_CASE("headless: chybny popis aplikace se odmitne") {
    gui_test::TempDir dir;
    gui_test::ProbeLog log;
    gui::AppSpec spec = gui_test::testSpec(dir, true);
    spec.app_id = "bad id/with slash";
    CHECK(gui::AppHost::open(spec, [&log](gui::AppServices& services) { return std::make_unique<gui_test::ProbeApp>(services, log); })
              .error()
              .code == ErrorCode::InvalidArgument);
    spec = gui_test::testSpec(dir, true);
    CHECK(gui::AppHost::open(spec, [](gui::AppServices&) { return std::unique_ptr<view::IApp>(); }).error().code == ErrorCode::Internal);
    CHECK(gui::runHeadless(spec, {}, 1).code == ErrorCode::InvalidArgument);
}

TEST_CASE("headless: klik pres vstriknuty vstup zmeni stav, text a klavesa dojdou") {
    gui_test::TempDir dir;
    gui_test::ProbeLog log;
    std::unique_ptr<gui::AppHost> host = openProbe(dir, log);
    frames(*host, 2);
    CHECK(log.clicks == 0);
    // Tlacitko lezi presne tam, kam ho stranka umistila (place).
    CHECK(log.button_box.x == doctest::Approx(gui_test::kButtonBox.x));
    CHECK(log.button_box.w == doctest::Approx(gui_test::kButtonBox.w));
    CHECK(log.button_box.h == doctest::Approx(gui_test::kButtonBox.h));

    click(*host, gui_test::kButtonBox.center());
    CHECK(log.clicks == 1);
    click(*host, {gui_test::kButtonBox.right() + 40.f, gui_test::kButtonBox.cy()});     // vedle tlacitka
    CHECK(log.clicks == 1);

    // Text: klik do pole mu da fokus, pak se pise.
    click(*host, gui_test::kInputBox.center());
    host->injectText("Ithaca");
    frames(*host, 2);
    CHECK(log.typed == "Ithaca");

    host->injectKey(view::Key::F5, true);
    host->frame();
    host->injectKey(view::Key::F5, false);
    host->frame();
    CHECK(log.key_f5_pressed);
}

TEST_CASE("headless: zavreni okna, pretazeni souboru, odlozena funkce, sluzby bez okna") {
    gui_test::TempDir dir;
    gui_test::ProbeLog log;
    std::unique_ptr<gui::AppHost> host = openProbe(dir, log);

    // Aplikace zavreni odmitne: okno zije dal.
    log.allow_close = false;
    host->injectCloseRequest();
    CHECK(host->frame());
    CHECK(log.close_questions == 1);

    host->injectDrop({"/tmp/a.png", "/tmp/b.png"});
    CHECK(host->frame());
    CHECK(log.dropped == std::vector<std::string>{"/tmp/a.png", "/tmp/b.png"});

    // defer: funkce bezi az na zacatku DALSIHO snimku.
    bool deferred_ran = false;
    host->services().defer([&deferred_ran] { deferred_ran = true; });
    CHECK_FALSE(deferred_ran);
    host->frame();
    CHECK(deferred_ran);

    // Co bez okna nejde, vraci chybu hodnotou.
    CHECK(host->services().openUrl("https://example.org").code == ErrorCode::Unsupported);
    CHECK(host->captureFrame().error().code == ErrorCode::Unsupported);
    CHECK(host->services().dialogs().openFolder("") == 0);
    CHECK(host->services().windowSize().x == 960.f);
    CHECK(host->framePixelSize().width == 960);
    CHECK(host->lastFrame().index >= 3);
    CHECK(host->lastFrame().delta == doctest::Approx(1.f / 60.f));

    // Ted zavreni povoli: frame() vrati false a po uklidu nezustane zadna textura.
    log.allow_close = true;
    host->injectCloseRequest();
    CHECK_FALSE(host->frame());
    CHECK(host->renderer().stats().textures == 1);     // obrazek zkusebni aplikace
    const render::RendererStats after = host->close();
    CHECK(after.textures == 0);
    CHECK(after.targets == 0);
    CHECK(log.calls.back() == "shutdown");
    CHECK_FALSE(host->frame());
}

TEST_CASE("headless: ukazkova stranka se vykresli ve vsech motivech a tlacitko Export posle prikaz") {
    gui_test::TempDir dir;
    for (int theme = 0; theme < gui::kThemeCount; ++theme) {
        gui_test::FakeSampleHooks hooks;
        hooks.jobs.push_back(testkit::makeJob(7, "Export", hooks::JobState::Running, 30, 120));
        hooks.jobs.back().locks = {sample::kParamsDataKey};
        gui::AppSpec spec = gui_test::testSpec(dir, true);
        spec.theme = static_cast<gui::ThemeId>(theme);
        Result<std::unique_ptr<gui::AppHost>> opened =
            gui::AppHost::open(spec, [&hooks](gui::AppServices&) { return std::make_unique<gui_test::SamplePageApp>(hooks); });
        REQUIRE(opened.ok());
        std::unique_ptr<gui::AppHost> host = opened.take();
        frames(*host, 3);
        CHECK(hooks.source.snapshot_calls == 3);       // stav se cte jednou za snimek
        CHECK(hooks.param_set.set_calls.empty());      // samo kresleni nic nenastavuje
        CHECK(gui::currentTheme() == static_cast<gui::ThemeId>(theme));

        // Tlacitko Export: prvni radek karty JOBS (sloupce 9-11 mrizky stranky). Poloha se pocita
        // stejnou mrizkou jako ve strance; uvnitr karty je tlacitko hned pod nadpisem.
        const view::Box page_box = view::Box{0.f, 0.f, 960.f, 600.f}.inset(12.f);
        const view::grid::Layout page(page_box, view::grid::Layout::equal(12), {view::grid::fr(1.f), view::grid::px(28.f)}, 12.f);
        const view::Box jobs_card = page.cell(9, 0, 3);
        click(*host, {jobs_card.cx(), jobs_card.y + 44.f});
        CHECK(hooks.exports == 1);
        // Zamceny panel parametru nereaguje: klik na prepinac ENABLED nic nezmeni.
        const view::Box params_card = page.cell(0, 0, 4);
        click(*host, {params_card.x + 30.f, params_card.y + 44.f});
        CHECK(hooks.param_set.enable_calls == 0);
        // Bez ulohy (odemceno) tentyz klik prepinac prepne.
        hooks.jobs.clear();
        host->frame();
        click(*host, {params_card.x + 30.f, params_card.y + 44.f});
        CHECK(hooks.param_set.enable_calls == 1);
    }
    gui::setTheme(gui::ThemeId::N1);
}

TEST_CASE("headless: vsechny skupiny widgetu, cele platno a tah ukazatelem") {
    gui_test::TempDir dir;
    EverythingApp* app = nullptr;
    Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(gui_test::testSpec(dir, true), [&app](gui::AppServices&) {
        auto created = std::make_unique<EverythingApp>();
        app = created.get();
        return created;
    });
    REQUIRE(opened.ok());
    std::unique_ptr<gui::AppHost> host = opened.take();
    frames(*host, 3);
    REQUIRE(app != nullptr);
    CHECK(app->scroll_max > 100.f);                    // setContentHeight urcil rozsah rolovani

    // Tah: stisk v oblasti, pohyb za prah, pusteni.
    host->injectMouseMove({320.f, 140.f});
    host->frame();
    CHECK(app->drag.hovered);
    host->injectMouseButton(view::MouseLeft, true);
    host->frame();
    CHECK(app->drag.pressed);
    CHECK(app->drag.down);
    CHECK_FALSE(app->drag.dragging);
    host->injectMouseMove({360.f, 170.f});
    host->frame();
    CHECK(app->drag.dragging);
    CHECK(app->drag_started_seen);
    CHECK(app->drag.drag_delta.x == doctest::Approx(40.f));
    CHECK(app->drag.drag_delta.y == doctest::Approx(30.f));
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();
    CHECK(app->drag.released);
    CHECK(app->drag_ended_seen);
    CHECK_FALSE(app->clicked_seen);                    // pusteni po tahu neni klepnuti

    // Klepnuti bez tahu.
    host->injectMouseButton(view::MouseLeft, true);
    host->frame();
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();
    CHECK(app->clicked_seen);
}

TEST_CASE("headless: citliva schranka se po clear_after_ms vymaze jen pokud nebyla prepsana a ochrana snimani nespadne") {
    gui_test::TempDir dir;
    gui_test::ProbeLog log;
    std::unique_ptr<gui::AppHost> host = openProbe(dir, log);
    host->frame();

    // V headless rezimu ochrana snimani obrazovky bezpecne vrati false.
    CHECK_FALSE(host->services().isScreenCaptureProtected());
    CHECK_FALSE(host->services().setScreenCaptureProtected(true));
    CHECK_FALSE(host->services().isScreenCaptureProtected());

    // Bezna schranka v headless rezimu.
    host->services().setClipboardText("plain-value");
    CHECK(host->services().clipboardText() == "plain-value");

    // Citliva schranka: po 40 ms (~3 snimky po 1/60 s) se automaticky vymaze.
    host->services().setSensitiveClipboardText("one-time-secret-9911", 40);
    CHECK(host->services().clipboardText() == "one-time-secret-9911");
    host->frame();   // +16.7 ms -> stale v limitu
    CHECK(host->services().clipboardText() == "one-time-secret-9911");
    host->frame();   // +33.3 ms -> stale v limitu
    CHECK(host->services().clipboardText() == "one-time-secret-9911");
    host->frame();   // +50.0 ms -> vyprselo, vymazano!
    CHECK(host->services().clipboardText().empty());

    // Pokud uzivatel mezitim zkopiroval jiny text, casovac jej NESMI vymazat.
    host->services().setSensitiveClipboardText("first-secret", 40);
    host->frame();
    host->services().setClipboardText("user-new-note");
    frames(*host, 4);
    CHECK(host->services().clipboardText() == "user-new-note");
}
