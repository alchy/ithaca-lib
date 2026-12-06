// @component view-tests
// @purpose   Test mrizky GUI (view/grid.h): stopy, bunky, ukrajovani pasu, zalamovani a pojmenovane oblasti.
// @depends   view
#include <doctest.h>

#include <ithaca/view/geometry.h>
#include <ithaca/view/grid.h>

#include <vector>

using namespace ithaca::view;
using namespace ithaca::view::grid;

TEST_CASE("stopy: pevne, podilove, mezery") {
    // 1000 px, mezery 2x10 -> 980; px 180 -> zbyva 800 v pomeru 1:3.
    const auto s = resolve(100.f, 1000.f, {px(180.f), fr(1.f), fr(3.f)}, 10.f);
    REQUIRE(s.size() == 3);
    CHECK(s[0].lo == doctest::Approx(100.f));
    CHECK(s[0].hi == doctest::Approx(280.f));
    CHECK(s[1].lo == doctest::Approx(290.f));
    CHECK(s[1].hi == doctest::Approx(490.f));
    CHECK(s[2].lo == doctest::Approx(500.f));
    CHECK(s[2].hi == doctest::Approx(1100.f));    // konci presne na okraji plochy
}

TEST_CASE("stopy: spodni mez podilove stopy a preteceni") {
    // Zbyva 100 px pro fr(1, min 80) a fr(1): prvni dostane 80, druha 20.
    auto s = resolve(0.f, 300.f, {px(200.f), fr(1.f, 80.f), fr(1.f)}, 0.f);
    CHECK(s[1].hi - s[1].lo == doctest::Approx(80.f));
    CHECK(s[2].hi - s[2].lo == doctest::Approx(20.f));

    float over = 0.f;
    s = resolve(0.f, 100.f, {px(80.f), px(80.f), fr(1.f)}, 0.f, &over);
    CHECK(over == doctest::Approx(60.f));          // obsah se nevesel
    CHECK(s[2].hi - s[2].lo == doctest::Approx(0.f));

    s = resolve(0.f, 100.f, {}, 10.f, &over);
    CHECK(s.empty());
    CHECK(over == 0.f);
}

TEST_CASE("mrizka: bunky, rozpeti, radek a sloupec") {
    const Box area{0.f, 0.f, 1200.f + 11.f * 12.f, 700.f};       // 12 sloupcu po 100 px, mezera 12
    const Layout g(area, Layout::equal(12), {px(40.f), fr(1.f), px(74.f)}, 12.f);
    CHECK(g.cols() == 12);
    CHECK(g.rows() == 3);

    const Box a = g.cell(0, 0);
    CHECK(a.w == doctest::Approx(100.f));
    CHECK(a.h == doctest::Approx(40.f));

    const Box left = g.cell(0, 1, 8);
    const Box right = g.cell(8, 1, 4);
    CHECK(left.w == doctest::Approx(8 * 100.f + 7 * 12.f));        // rozpeti vcetne mezer
    CHECK(right.x - left.right() == doctest::Approx(12.f));        // mezi kartami prave jedna mezera
    CHECK(right.right() == doctest::Approx(area.right()));
    CHECK(left.h == doctest::Approx(700.f - 40.f - 74.f - 2 * 12.f));

    const Box keys = g.row(2);
    CHECK(keys.x == area.x);
    CHECK(keys.right() == doctest::Approx(area.right()));
    CHECK(keys.bottom() == doctest::Approx(area.bottom()));
    CHECK(g.col(11).h == doctest::Approx(700.f));
    CHECK(g.overflowX() == 0.f);
    CHECK(g.overflowY() == 0.f);

    // Mimo mrizku: orez, ne pad.
    CHECK(g.cell(10, 1, 5).right() == doctest::Approx(area.right()));
    CHECK(g.cell(12, 0).empty());
    CHECK(g.cell(-2, 0, 3).w == doctest::Approx(100.f));
}

TEST_CASE("vnorena mrizka a jine rozliseni jako jina sada stop") {
    const Box big{0.f, 0.f, 1680.f, 980.f};
    const Box small{0.f, 0.f, 1024.f, 640.f};
    auto rowsFor = [](bool narrow) {
        return narrow ? std::vector<Track>{px(56.f), fr(1.f), px(54.f)} : std::vector<Track>{px(74.f), fr(1.f), px(74.f)};
    };
    const Layout a(big, Layout::equal(7), rowsFor(false), 8.f);
    const Layout b(small, Layout::equal(4), rowsFor(true), 8.f);
    CHECK(a.cell(0, 1).h > b.cell(0, 1).h);
    CHECK(a.cols() == 7);
    CHECK(b.cols() == 4);

    const Layout inner(a.cell(0, 1, 3), Layout::equal(2), {fr(1.f), fr(1.f)}, 4.f);
    CHECK(inner.cell(1, 1).right() == doctest::Approx(a.cell(2, 1).right()));
    CHECK(inner.cell(1, 1).bottom() == doctest::Approx(a.cell(0, 1).bottom()));
}

TEST_CASE("ukrajovani pasu a Box") {
    Box r = Box::fromCorners(10.f, 10.f, 110.f, 210.f);
    const Box head = takeTop(r, 30.f, 5.f);
    CHECK(head.h == 30.f);
    CHECK(r.y == 45.f);
    const Box foot = takeBottom(r, 20.f, 5.f);
    CHECK(foot.bottom() == 210.f);
    CHECK(r.bottom() == doctest::Approx(185.f));
    const Box side = takeLeft(r, 40.f, 10.f);
    CHECK(side.w == 40.f);
    CHECK(r.x == 60.f);
    CHECK(takeRight(r, 1000.f).w == doctest::Approx(50.f));       // vic nez zbyva -> jen zbytek
    CHECK(r.w == doctest::Approx(0.f));

    const Box b{0.f, 0.f, 10.f, 10.f};
    CHECK(b.contains({0.f, 0.f}));
    CHECK_FALSE(b.contains({10.f, 5.f}));
    CHECK(b.inset(2.f).w == 6.f);
    CHECK(b.inset(20.f).empty());                                 // neprevrati se
    CHECK(b.inset(20.f).x == doctest::Approx(5.f));               // prazdny obdelnik ve stredu
    CHECK(b.at(0.5f, 1.f).y == 10.f);
    CHECK(b.center().x == 5.f);
}

TEST_CASE("zalamovani polozek (chipy)") {
    const Flow f{{0.f, 0.f, 330.f, 100.f}, 100.f, 40.f, 10.f};
    CHECK(f.perRow() == 3);                                       // 3*100 + 2*10 = 320
    CHECK(f.item(0).x == 0.f);
    CHECK(f.item(2).right() == doctest::Approx(320.f));
    CHECK(f.item(3).x == 0.f);
    CHECK(f.item(3).y == doctest::Approx(50.f));
    CHECK(f.height(7) == doctest::Approx(3 * 40.f + 2 * 10.f));
    CHECK(f.height(0) == 0.f);
    const Flow narrow{{0.f, 0.f, 50.f, 100.f}, 100.f, 40.f, 10.f};
    CHECK(narrow.perRow() == 1);                                  // uzsi nez polozka -> jedna na radek
}

TEST_CASE("pojmenovane oblasti a tahlo mezi sloupci") {
    NamedLayout layout;
    layout.columns = {px(300.f), fr(1.f), fr(1.f)};
    layout.rows = {px(40.f), fr(1.f)};
    layout.gap = 0.f;
    layout.areas = {{"header", 0, 0, 3, 1}, {"left", 0, 1, 1, 1}, {"center", 1, 1, 1, 1}, {"right", 2, 1, 1, 1}};
    const Box area{0.f, 0.f, 1300.f, 700.f};

    CHECK(layout.has("left"));
    CHECK_FALSE(layout.has("timeline"));
    CHECK(layout.area(area, "timeline").empty());                 // nezname jmeno = prazdny obdelnik
    CHECK(layout.area(area, "header").w == doctest::Approx(1300.f));
    CHECK(layout.area(area, "left").w == doctest::Approx(300.f));
    CHECK(layout.area(area, "center").w == doctest::Approx(500.f));

    // Tahlo mezi levym (pevnym) a strednim (podilovym) sloupcem o 100 bodu doprava.
    CHECK(layout.dragColumn(area, 0, 100.f));
    CHECK(layout.area(area, "left").w == doctest::Approx(400.f));
    CHECK(layout.area(area, "left").right() == doctest::Approx(layout.area(area, "center").x));
    CHECK(layout.area(area, "right").right() == doctest::Approx(1300.f));

    // Tahlo mezi dvema podilovymi sloupci: soucet sirek se zachova.
    const float center_before = layout.area(area, "center").w;
    const float right_before = layout.area(area, "right").w;
    CHECK(layout.dragColumn(area, 1, 60.f));
    CHECK(layout.area(area, "center").w == doctest::Approx(center_before + 60.f));
    CHECK(layout.area(area, "right").w == doctest::Approx(right_before - 60.f));

    // Sloupec nejde stahnout pod nejmensi sirku a neplatny index nic nezmeni.
    CHECK(layout.dragColumn(area, 1, 5000.f));
    CHECK(layout.area(area, "right").w == doctest::Approx(40.f));
    CHECK_FALSE(layout.dragColumn(area, 1, 10.f));
    CHECK_FALSE(layout.dragColumn(area, 2, 10.f));
    CHECK_FALSE(layout.dragColumn(area, -1, 10.f));
}
