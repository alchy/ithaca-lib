// @component view-tests
// @purpose   Test klaviatury a mericu hladiny bez okna: geometrie klaves, stisk / tah / pusteni jako noty se silou, Ui::keyboard pres RecordingUi; pad, drzeni spicky a prebuzeni mericu, Ui::levelMeter.
// @depends   view, testkit
// @thread    gui
#include <doctest.h>

#include <ithaca/testkit/probe_canvas.h>
#include <ithaca/testkit/recording_ui.h>
#include <ithaca/view/keyboard.h>
#include <ithaca/view/level_meter.h>
#include <ithaca/view/ui.h>

#include <cmath>

using namespace ithaca;

namespace {

constexpr view::Box kKeys{0.f, 0.f, 520.f, 80.f};

view::Pointer pressAt(view::Vec pos) {
    view::Pointer p;
    p.hovered = p.pressed = p.down = true;
    p.pos = pos;
    return p;
}

}  // namespace

TEST_CASE("klaviatura: geometrie - 88 klaves, cerne maji prednost, mimo rozsah nic") {
    CHECK(view::isBlackKey(61));
    CHECK_FALSE(view::isBlackKey(60));
    const view::Box c4 = view::keyBox(kKeys, 60);
    const view::Box cs4 = view::keyBox(kKeys, 61);
    CHECK(c4.w == doctest::Approx(520.f / 52.f));         // 52 bilych klaves A0 .. C8
    CHECK(cs4.h < c4.h);
    CHECK(view::keyAt(kKeys, {c4.x + 1.f, c4.bottom() - 2.f}) == 60);
    CHECK(view::keyAt(kKeys, {cs4.cx(), cs4.y + 2.f}) == 61);   // cerna lezi pres bilou
    CHECK(view::keyAt(kKeys, {-5.f, 10.f}) == -1);
    CHECK(view::keyBox(kKeys, 10).empty());
    view::KeyboardOptions octave;
    octave.first = 60;
    octave.last = 71;
    CHECK(view::keyBox(kKeys, 60, octave).w == doctest::Approx(520.f / 7.f));
}

TEST_CASE("klaviatura: stisk = nota se silou podle mista, tah = glissando, pusteni = konec noty") {
    view::KeyboardState state;
    testkit::ProbeCanvas canvas(kKeys);
    const view::Box c4 = view::keyBox(kKeys, 60);
    const view::Box e4 = view::keyBox(kKeys, 64);

    canvas.setPointer("keys", pressAt({c4.cx(), c4.bottom() - 2.f}));
    view::KeyboardEvent e = view::drawKeyboard(canvas, "keys", kKeys, state);
    CHECK(e.note_on == 60);
    CHECK(e.velocity > 110);                               // stisk dole = silne
    CHECK(state.held == 60);

    canvas.reset();
    view::Pointer drag;
    drag.hovered = drag.down = drag.dragging = true;
    drag.pos = {e4.cx(), e4.bottom() - 2.f};
    canvas.setPointer("keys", drag);
    e = view::drawKeyboard(canvas, "keys", kKeys, state);
    CHECK(e.note_off == 60);
    CHECK(e.note_on == 64);

    canvas.reset();
    view::Pointer release;
    release.hovered = release.released = true;
    release.pos = drag.pos;
    canvas.setPointer("keys", release);
    e = view::drawKeyboard(canvas, "keys", kKeys, state);
    CHECK(e.note_off == 64);
    CHECK(e.note_on == -1);
    CHECK(state.held == -1);

    // Stisk nahore na bile klavese = slabeji.
    canvas.reset();
    canvas.setPointer("keys", pressAt({c4.x + 1.f, c4.y + 1.f}));
    e = view::drawKeyboard(canvas, "keys", kKeys, state);
    CHECK(e.note_on == 60);
    CHECK(e.velocity < 50);
}

TEST_CASE("Ui::keyboard a Ui::levelMeter pres RecordingUi (platno id, oblast keys)") {
    testkit::RecordingUi ui;
    view::KeyboardState keys;
    view::LevelMeterState meter;
    float levels[128] = {};
    levels[60] = 1.f;
    view::KeyboardOptions options;
    options.levels = levels;
    const view::Box c4 = view::keyBox(kKeys, 60);
    ui.setPointer("keyboard/keys", pressAt({c4.cx(), c4.bottom() - 4.f}));
    ui.beginFrame();
    const view::KeyboardEvent e = ui.keyboard("keyboard", kKeys, keys, options);
    ui.levelMeter("meter", {0.f, 100.f, 240.f, 40.f}, meter, 0.5f, 1.2f);
    ui.endFrame();
    CHECK(e.note_on == 60);
    CHECK(ui.has("keyboard"));
    CHECK(ui.has("meter"));
    CHECK(meter.level[0] == doctest::Approx(0.5f));
    CHECK(meter.clipping());                               // pravy kanal nad 0 dB
}

TEST_CASE("meric hladiny: okamzity vzestup, plynuly pad v dB, drzeni spicky, prebuzeni zhasne") {
    view::LevelMeterOptions options;
    CHECK(view::meterPosition(1.f, options) == doctest::Approx(60.f / 63.f));
    CHECK(view::meterPosition(0.f, options) == 0.f);
    view::LevelMeterState state;
    state.update(1.f, 0.25f, 0.016f, options);
    CHECK(state.level[0] == doctest::Approx(1.f));
    CHECK(state.clipping(options));
    // Ticho 0.5 s: pad 24 dB/s -> o 12 dB (0.25 linearne), spicka drzi (1.2 s).
    for (int i = 0; i < 5; ++i) state.update(0.f, 0.f, 0.1f, options);
    CHECK(20.f * std::log10(state.level[0]) == doctest::Approx(-12.f).epsilon(0.02));
    CHECK(state.hold[0] == doctest::Approx(1.f));
    // Po dalsi sekunde se spicka uvolni a prebuzeni zhasne.
    for (int i = 0; i < 12; ++i) state.update(0.f, 0.f, 0.1f, options);
    CHECK(state.hold[0] < 0.01f);
    CHECK_FALSE(state.clipping(options));

    // Kresleni vodorovne i svisle nespadne a neco nakresli.
    testkit::ProbeCanvas canvas({0.f, 0.f, 240.f, 200.f});
    view::drawLevelMeter(canvas, {0.f, 0.f, 240.f, 40.f}, state, options);
    options.vertical = true;
    view::drawLevelMeter(canvas, {0.f, 50.f, 40.f, 150.f}, state, options);
    CHECK(canvas.ops.size() > 10);
}
