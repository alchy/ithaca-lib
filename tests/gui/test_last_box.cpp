// @component gui-tests
// @purpose   Test AppHost::lastBox: obdelnik prvku podle uplneho id (pushId, panel, tabulka, zalozky po jednotlivych castech, platno, ukazatel), konec cesty, nejednoznacnost; klik na zalozku a klavesu klaviatury vstriknutym vstupem.
// @depends   gui, view
// @thread    gui
#include <doctest.h>

#include "gui_test_app.h"

#include <ithaca/gui/app.h>
#include <ithaca/view/app.h>
#include <ithaca/view/keyboard.h>
#include <ithaca/view/ui.h>

#include <memory>
#include <optional>

using namespace ithaca;

namespace {

struct BoxLog {
    int tab = 0;
    int clicks[2] = {0, 0};
    int note = -1;
    view::Box tabs_box;            // Response::box cele listy
};

class BoxApp final : public view::IApp {
public:
    explicit BoxApp(BoxLog& log) : log_(log) {}
    void draw(view::Ui& ui) override {
        if (ui.beginPanel("page", {10.f, 10.f, 600.f, 300.f})) {
            const char* const labels[] = {"First", "Second", "Third"};
            log_.tabs_box = ui.tabBar("tabs", labels, 3, log_.tab).box;
            // Dva radky se stejnym id tlacitka: odlisi je pushId.
            for (int row = 0; row < 2; ++row) {
                ui.pushId(row);
                if (ui.button("open", "Open").clicked) ++log_.clicks[row];
                ui.popId();
            }
            if (ui.beginTable("table", 2, {}, {20.f, 160.f, 400.f, 60.f})) {
                ui.tableNextRow();
                ui.tableNextColumn();
                ui.text("cell");
                ui.tableNextColumn();
                ui.smallButton("edit", "Edit");
                ui.endTable();
            }
            ui.endPanel();
        }
        ui.pointer("area", {650.f, 20.f, 100.f, 100.f});
        const view::KeyboardEvent e = ui.keyboard("keyboard", {20.f, 400.f, 520.f, 80.f}, keys_);
        if (e.note_on >= 0) log_.note = e.note_on;
    }

private:
    BoxLog& log_;
    view::KeyboardState keys_;
};

void clickAt(gui::AppHost& host, view::Vec pos) {
    host.injectMouseMove(pos);
    host.frame();
    host.injectMouseButton(view::MouseLeft, true);
    host.frame();
    host.injectMouseButton(view::MouseLeft, false);
    host.frame();
}

}  // namespace

TEST_CASE("AppHost::lastBox: obdelniky podle uplneho id a kliky na ne") {
    gui_test::TempDir dir;
    BoxLog log;
    Result<std::unique_ptr<gui::AppHost>> opened =
        gui::AppHost::open(gui_test::testSpec(dir, true), [&log](gui::AppServices&) { return std::make_unique<BoxApp>(log); });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<gui::AppHost> host = opened.take();
    CHECK_FALSE(host->lastBox("page").has_value());          // pred prvnim snimkem nic
    host->frame();
    host->frame();

    const std::optional<view::Box> page = host->lastBox("page");
    REQUIRE(page.has_value());
    CHECK(page->x == doctest::Approx(10.f));
    CHECK(page->w == doctest::Approx(600.f));

    // Zalozky: cela lista i jednotlive zalozky, ktere v ni lezi zleva doprava.
    const std::optional<view::Box> tabs = host->lastBox("page/tabs");
    const std::optional<view::Box> tab0 = host->lastBox("page/tabs/0");
    const std::optional<view::Box> tab2 = host->lastBox("tabs/2");          // konec cesty staci
    REQUIRE(tabs.has_value());
    REQUIRE(tab0.has_value());
    REQUIRE(tab2.has_value());
    CHECK(tabs->x == doctest::Approx(log.tabs_box.x));
    CHECK(tab0->x < tab2->x);
    CHECK(tab2->right() <= tabs->right() + 0.5f);

    // Dve tlacitka se stejnym id v ruznych radcich: uplne id je jednoznacne, konec cesty ne.
    const std::optional<view::Box> open0 = host->lastBox("page/0/open");
    const std::optional<view::Box> open1 = host->lastBox("page/1/open");
    REQUIRE(open0.has_value());
    REQUIRE(open1.has_value());
    CHECK(open1->y > open0->y);
    CHECK_FALSE(host->lastBox("open").has_value());
    CHECK(host->lastBox("page/table/edit").has_value());
    CHECK(host->lastBox("page/table").has_value());
    CHECK(host->lastBox("area")->x == doctest::Approx(650.f));
    CHECK(host->lastBox("keyboard")->y == doctest::Approx(400.f));
    CHECK_FALSE(host->lastBox("nothing").has_value());

    // Klik na treti zalozku a na druhe tlacitko podle obdelniku z lastBox.
    clickAt(*host, tab2->center());
    CHECK(log.tab == 2);
    clickAt(*host, host->lastBox("page/1/open")->center());
    CHECK(log.clicks[1] == 1);
    CHECK(log.clicks[0] == 0);

    // Klaviatura: klik do stredu klavesy C4 (obdelnik platna + geometrie klaves).
    const view::Box c4 = view::keyBox(*host->lastBox("keyboard"), 60);
    clickAt(*host, {c4.cx(), c4.bottom() - 4.f});
    CHECK(log.note == 60);
    host->close();
}
