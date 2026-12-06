// @component view-tests
// @purpose   Test kontraktu platna: pohled modulu v puvodnim zapisu legacy, nove tvary, davkove kresleni, barvy z dat, ukazatel.
// @depends   view, testkit
#include <doctest.h>

#include <ithaca/testkit/probe_canvas.h>
#include <ithaca/view/canvas.h>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

// Pohled modulu napsany PUVODNIM zapisem z ithaca-legacy (sdk/view/canvas.h): Paint(Ink, alpha),
// Font jako role, plotFrame, textFit, tapped, dragged. Musi se prelozit proti novemu kontraktu
// beze zmeny - moduly vpiano, vepiano a voiki zmeni jen cestu vkladani a odstrani vetve compact()
// (profil maleho okna se neprenasi).
int legacyModuleView(view::Canvas& c) {
    const view::Box area = c.area();
    const view::Box plot = c.plotFrame(area.inset(8.f, 8.f), 4, 3);
    c.label({plot.x, plot.y}, "HAMMER");
    view::Vec curve[16];
    for (int i = 0; i < 16; ++i) {
        const float u = static_cast<float>(i) / 15.f;
        curve[i] = plot.at(u, 0.5f - 0.4f * std::sin(u * 6.28f + static_cast<float>(c.time())));
    }
    c.polyline(curve, 16, view::Paint(view::Ink::Aqua, 0.9f), 1.5f);
    c.line({plot.x, plot.cy()}, {plot.right(), plot.cy()}, view::Ink::Line);
    c.rect({plot.x, plot.bottom() - 6.f, plot.w * 0.5f, 6.f}, view::Paint(view::Ink::Fill), 3.f);
    c.frame(plot, view::Ink::Line, c.plotRadius());
    c.disc(plot.at(0.5f, 0.5f), 3.f, view::Ink::Rose);
    c.text({plot.right(), plot.y}, "440.0 Hz", view::Ink::Text, view::Font::Body, view::Align::Right);
    c.textFit({plot.x, plot.bottom() - c.lineHeight(view::Font::Label)}, "a very long caption that does not fit", 80.f,
              view::Ink::Label);
    const view::Vec quad[4] = {plot.at(0.f, 0.f), plot.at(0.1f, 0.f), plot.at(0.1f, 0.1f), plot.at(0.f, 0.1f)};
    c.fill(quad, 4, view::Ink::Trough);
    const view::Paint background(view::Ink::Trough, 0.5f);
    c.panel(area.inset(2.f, 2.f), view::Ink::Line, 4.f, &background);

    int gestures = 0;
    if (c.tapped(plot, "plot")) ++gestures;
    view::Vec pos;
    if (c.dragged(plot, "knob", pos)) gestures += 10;
    return gestures;
}

}  // namespace

TEST_CASE("platno: pohled modulu v puvodnim zapisu se prelozi a kresli do sve plochy") {
    testkit::ProbeCanvas canvas({20.f, 30.f, 400.f, 240.f});
    CHECK(legacyModuleView(canvas) == 0);
    CHECK(canvas.calls >= 10);
    CHECK(canvas.bad == 0);
    CHECK(canvas.outside == 0);
    CHECK(canvas.time() == doctest::Approx(1.25));    // pevny cas: prepis je stabilni
}

TEST_CASE("platno: gesta tapped a dragged ze skriptu") {
    testkit::ProbeCanvas canvas({0.f, 0.f, 400.f, 240.f});
    canvas.tap("plot");
    view::Pointer drag;
    drag.down = drag.dragging = true;
    drag.pos = {120.f, 60.f};
    canvas.setPointer("knob", drag);
    CHECK(legacyModuleView(canvas) == 11);
    CHECK(canvas.wasQueried("plot"));
    CHECK(canvas.wasQueried("knob"));
    CHECK_FALSE(canvas.wasQueried("nothing"));

    canvas.reset();                                   // novy snimek: skript uz neplati
    CHECK(legacyModuleView(canvas) == 0);
}

TEST_CASE("platno: plny stav ukazatele - prave tlacitko, tah, kolecko") {
    testkit::ProbeCanvas canvas({0.f, 0.f, 400.f, 240.f});
    view::Pointer scripted;
    scripted.hovered = true;
    scripted.dragging = scripted.drag_started = true;
    scripted.button = view::MouseRight;
    scripted.drag_start = {10.f, 10.f};
    scripted.pos = {40.f, 25.f};
    scripted.drag_delta = {30.f, 15.f};
    scripted.wheel = -2.f;
    scripted.mods = view::ModShift;
    canvas.setPointer("timeline", scripted);

    const view::Pointer seen = canvas.pointer({0.f, 0.f, 400.f, 40.f}, "timeline", 4.f);
    CHECK(seen.dragging);
    CHECK(seen.drag_started);
    CHECK(seen.button == view::MouseRight);
    CHECK(seen.drag_delta.x == 30.f);
    CHECK(seen.wheel == -2.f);
    CHECK(seen.mods == view::ModShift);

    // Pravy tah neni klepnuti ani levy tah.
    view::Vec pos;
    CHECK_FALSE(canvas.tapped({0.f, 0.f, 400.f, 40.f}, "timeline"));
    CHECK_FALSE(canvas.dragged({0.f, 0.f, 400.f, 40.f}, "timeline", pos));
    // Oblast bez skriptu: klidovy stav.
    CHECK_FALSE(canvas.pointer({0.f, 0.f, 10.f, 10.f}, "other").hovered);
}

TEST_CASE("platno: nove tvary, barva z dat a prepis volani") {
    testkit::ProbeCanvas canvas({0.f, 0.f, 200.f, 100.f});
    const view::Paint green = view::Paint::data(view::rgba8(40, 210, 90));
    canvas.circle({50.f, 50.f}, 6.f, green, 1.5f);
    canvas.triangle({10.f, 10.f}, {20.f, 10.f}, {15.f, 20.f}, view::Ink::Apricot);
    canvas.bezier({0.f, 0.f}, {50.f, 80.f}, {100.f, 0.f}, view::Ink::Aqua);
    canvas.bezierCubic({0.f, 0.f}, {30.f, 80.f}, {70.f, 80.f}, {100.f, 0.f}, view::Ink::Aqua, 2.f);
    canvas.arc({100.f, 50.f}, 20.f, 0.f, 3.14f, view::Ink::Line);
    canvas.gradient({0.f, 0.f, 200.f, 10.f}, view::Ink::Cerulean, view::Ink::Rose, view::Ink::Rose, view::Ink::Cerulean);
    canvas.rect({0.f, 80.f, 200.f, 20.f}, view::Ink::Panel, 8.f, view::CornersBottom);
    canvas.text({100.f, 40.f}, "12.5 %", green, view::FontSpec(view::Font::Number, 0.8f, view::FontWeight::Bold), view::Align::Center);
    canvas.image(view::ImageId{3}, {0.f, 0.f, 64.f, 64.f}, {0.25f, 0.f, 0.5f, 1.f}, 0.5f, 6.f);
    canvas.imageTiled(view::ImageId{4}, {0.f, 0.f, 200.f, 100.f}, 64.f, 0.2f);
    canvas.glow({10.f, 10.f, 50.f, 20.f}, view::Ink::Sunset, 12.f);
    canvas.shadow({10.f, 10.f, 50.f, 20.f}, 8.f);
    canvas.grain({0.f, 0.f, 200.f, 100.f}, 0.f, 0.3f);
    canvas.paper({0.f, 0.f, 200.f, 100.f}, 0.5f, 0.1f);

    CHECK(canvas.calls == 14);
    CHECK(canvas.bad == 0);
    CHECK(canvas.outside == 0);
    REQUIRE(canvas.ops.size() == 14);
    CHECK(canvas.ops[0] == "circle 50,50 r=6 #28d25aff w=1.5");
    CHECK(canvas.ops[3] == "bezierCubic 0,0 30,80 70,80 100,0 Aqua w=2");
    CHECK(canvas.ops[6] == "rect [0,80 200x20] Panel r=8 corners=12");
    CHECK(canvas.ops[7] == "text 100,40 \"12.5 %\" #28d25aff Number*0.8/bold center");
    CHECK(canvas.ops[8] == "image #3 [0,0 64x64] uv=[0.25,0 0.5x1] alpha=0.5 r=6");
}

TEST_CASE("platno: davkove kresleni je jedno volani a hlida indexy") {
    testkit::ProbeCanvas canvas({0.f, 0.f, 100.f, 100.f});

    // 5000 usecek rozbalene site = jedno volani, jeden radek prepisu.
    std::vector<view::Vec> points(10000);
    for (size_t i = 0; i < points.size(); ++i) points[i] = {static_cast<float>(i % 100), static_cast<float>((i / 100) % 100)};
    canvas.lines(points.data(), 5000, view::Ink::LineSoft, 1.f);
    CHECK(canvas.calls == 1);
    CHECK(canvas.ops.back() == "lines segments=5000 LineSoft w=1");

    // Sit s barvou ve vrcholu.
    const view::Vec quad[4] = {{0.f, 0.f}, {100.f, 0.f}, {100.f, 100.f}, {0.f, 100.f}};
    const view::Rgba colors[4] = {{1, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}, {1, 1, 1, 0.5f}};
    const uint32_t triangles[6] = {0, 1, 2, 0, 2, 3};
    canvas.mesh(quad, colors, 4, triangles, 2);
    CHECK(canvas.calls == 2);
    CHECK(canvas.bad == 0);
    CHECK(canvas.ops.back() == "mesh points=4 triangles=2");

    // Index mimo rozsah je chyba volajiciho; platno pro testy ji ohlasi.
    const uint32_t broken[3] = {0, 1, 9};
    canvas.mesh(quad, colors, 4, broken, 1);
    CHECK(canvas.bad == 1);
}

TEST_CASE("platno: nekonecna cisla, kresleni mimo plochu a neparovy orez se poznaji") {
    testkit::ProbeCanvas canvas({0.f, 0.f, 100.f, 100.f});
    canvas.line({0.f, 0.f}, {std::numeric_limits<float>::quiet_NaN(), 10.f}, view::Ink::Text);
    CHECK(canvas.bad == 1);
    canvas.disc({500.f, 500.f}, 4.f, view::Ink::Text);
    CHECK(canvas.outside == 1);
    canvas.text({10.f, 10.f}, nullptr, view::Ink::Text);
    CHECK(canvas.bad == 2);

    canvas.pushClip({0.f, 0.f, 50.f, 50.f});
    CHECK(canvas.clip_depth == 1);
    canvas.popClip();
    CHECK(canvas.clip_depth == 0);
    canvas.popClip();                                 // navic
    CHECK(canvas.bad == 3);

    canvas.setLayer(view::CanvasLayer::Back);
    CHECK(canvas.ops.back() == "layer Back");
}

TEST_CASE("platno: textFit zkrati text po celych znacich a inner dava typografickou rezervu") {
    testkit::ProbeCanvas canvas({0.f, 0.f, 300.f, 100.f});
    // 7 bodu na znak: do 70 bodu se vejde 7 znaku + tri tecky.
    canvas.textFit({0.f, 0.f}, "abcdefghijklmnop", 70.f, view::Ink::Text);
    CHECK(canvas.ops.back() == "text 0,0 \"abcdefg...\" Text Label");
    // Znak UTF-8 se nesmi rozpulit (kazde 'e s hackem' ma 2 bajty).
    canvas.textFit({0.f, 0.f}, "\xC4\x9B\xC4\x9B\xC4\x9B\xC4\x9B\xC4\x9B\xC4\x9B\xC4\x9B\xC4\x9B", 42.f, view::Ink::Text);
    CHECK(canvas.ops.back() == "text 0,0 \"\xC4\x9B\xC4\x9B\xC4\x9B...\" Text Label");
    // Kratky text zustane cely.
    canvas.textFit({0.f, 0.f}, "ok", 70.f, view::Ink::Text);
    CHECK(canvas.ops.back() == "text 0,0 \"ok\" Text Label");

    const view::Box inner = canvas.inner({0.f, 0.f, 100.f, 50.f}, 10.f);
    CHECK(inner.x == doctest::Approx(14.f));
    CHECK(inner.y == doctest::Approx(10.f));
    CHECK(inner.w == doctest::Approx(72.f));
}
