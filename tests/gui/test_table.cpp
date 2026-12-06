// @component gui-tests
// @purpose   Test tabulky nad ImGui bez okna: pevna sirka sloupce v bodech vedle vah, zkraceni dlouheho textu v bunce s vypustkou a plnym textem v napovede.
// @depends   gui, view
// @thread    gui
#include <doctest.h>

#include "gui_test_app.h"

#include <ithaca/gui/app.h>
#include <ithaca/view/app.h>
#include <ithaca/view/ui.h>

#include <memory>
#include <string>

using namespace ithaca;

namespace {

constexpr view::Box kTableBox{20.f, 20.f, 620.f, 200.f};
const char* const kLong = "a/very/long/path/to/some/artifact/in/the/project/head_fit/head_shape.artifact.json";

struct TableLog {
    float column_x[4] = {};          // levy okraj obsahu bunky
    float column_w[4] = {};          // sirka obsahu bunky (available)
    view::Box cell_text;             // obdelnik zkraceneho textu
    bool  cell_hovered = false;
    float fixed_width = 120.f;
    bool  scroll = false;
    bool  all_fixed = false;         // vsechny sloupce pevne (soucet mensi nez tabulka)
};

class TableApp final : public view::IApp {
public:
    explicit TableApp(TableLog& log) : log_(log) {}
    void draw(view::Ui& ui) override {
        view::TableOptions options;
        options.borders_inner_v = true;
        options.row_background = true;
        options.scroll_y = log_.scroll;
        options.frozen_rows = log_.scroll ? 1 : 0;
        if (!ui.beginTable("table", 4, options, kTableBox)) return;
        ui.tableColumn("Fixed", {log_.fixed_width, 1.f});
        ui.tableColumn("One", {log_.all_fixed ? 100.f : 0.f, 1.f});
        ui.tableColumn("Two", {log_.all_fixed ? 150.f : 0.f, 2.f});
        ui.tableColumn("Fixed2", {80.f, 0.f});
        ui.tableHeader();
        ui.tableNextRow();
        for (int c = 0; c < 4; ++c) {
            ui.tableNextColumn();
            log_.column_x[c] = ui.cursorPos().x;
            log_.column_w[c] = ui.available().x;
            if (c == 0) {
                ui.tableCellText(kLong);
                log_.cell_text = ui.lastBox();
                log_.cell_hovered = ui.lastHovered();
            } else {
                ui.text("x");
            }
        }
        ui.endTable();
    }

private:
    TableLog& log_;
};

}  // namespace

TEST_CASE("tabulka: pevna sirka sloupce v bodech, zbytek podle vah") {
    gui_test::TempDir dir;
    TableLog log;
    SUBCASE("bez rolovani") { log.scroll = false; }
    SUBCASE("s rolovanim a zamrznutou hlavickou (jako prehled artefaktu editoru)") { log.scroll = true; }
    SUBCASE("vsechny sloupce pevne") { log.all_fixed = true; }
    Result<std::unique_ptr<gui::AppHost>> opened =
        gui::AppHost::open(gui_test::testSpec(dir, true), [&log](gui::AppServices&) { return std::make_unique<TableApp>(log); });
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<gui::AppHost> host = opened.take();
    for (int i = 0; i < 3; ++i) host->frame();

    // Pevne sloupce: obsah bunky ma (skoro) zadanou sirku - lisi se jen o vnitrni okraj bunky.
    CHECK(log.column_w[0] == doctest::Approx(120.f).epsilon(0.05));
    CHECK(log.column_w[3] == doctest::Approx(80.f).epsilon(0.08));
    if (log.all_fixed) {
        CHECK(log.column_w[1] == doctest::Approx(100.f).epsilon(0.05));
        CHECK(log.column_w[2] == doctest::Approx(150.f).epsilon(0.05));
    } else {
        // Stretch sloupce si deli zbytek 1 : 2.
        CHECK(log.column_w[2] / log.column_w[1] == doctest::Approx(2.f).epsilon(0.08));
    }
    // Sloupce jdou po sobe a vejdou se do tabulky.
    CHECK(log.column_x[0] < log.column_x[1]);
    CHECK(log.column_x[3] + log.column_w[3] <= kTableBox.right() + 1.f);

    // Zmena pevne sirky se projevi hned v dalsim snimku.
    log.fixed_width = 200.f;
    host->frame();
    host->frame();
    CHECK(log.column_w[0] == doctest::Approx(200.f).epsilon(0.05));

    // Dlouhy text v bunce se zkrati na sirku sloupce (s vypustkou) a nepreteka do sousedni bunky.
    CHECK(log.cell_text.w <= log.column_w[0] + 0.5f);
    CHECK(log.cell_text.right() <= log.column_x[1]);
    // Najeti mysi: plny text v napovede (ImGui ji ukaze; tady staci, ze bunka hlasi najeti).
    host->injectMouseMove({log.cell_text.cx(), log.cell_text.cy()});
    host->frame();
    host->frame();
    CHECK(log.cell_hovered);
    host->close();
}
