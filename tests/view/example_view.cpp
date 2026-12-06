// @component view-tests
// @purpose   Prekladany priklad ze stranky docs/api/view.md (kod mezi znackami je v dokumentaci).
// @depends   view, hooks, testkit
#include <doctest.h>

#include <ithaca/testkit/fake_hooks.h>
#include <ithaca/testkit/recording_ui.h>

// [example]
#include <ithaca/hooks/params.h>
#include <ithaca/view/canvas.h>
#include <ithaca/view/format.h>
#include <ithaca/view/grid.h>
#include <ithaca/view/ui.h>

// Stranka MASTER: vlevo posuvnik zisku a tlacitko RESET, vpravo meric spicky na platne.
// Zna jen view::Ui a hooks::IParamSet - zadne ImGui, zadny engine.
void drawMasterPage(ithaca::view::Ui& ui, ithaca::hooks::IParamSet& master, float peak) {
    using namespace ithaca::view;

    // Rozvrzeni z mrizky: dva sloupce pres celou plochu okna.
    const grid::Layout page(ui.area(), {grid::px(320.f), grid::fr(1.f)}, {grid::fr(1.f)}, 12.f);

    // Levy sloupec: panel s tokem shora dolu.
    if (ui.beginPanel("controls", page.cell(0, 0))) {
        ui.eyebrow("MASTER");
        static const int gain_index = master.indexOf("master.gain");   // index se hleda jednou
        float gain = master.get(gain_index);
        const SliderSpec spec{0.f, 2.f, master.defaultOf(gain_index), "%.2f", false};
        if (ui.paramSlider("gain", "GAIN", gain, spec).changed) master.set(gain_index, gain);   // plati hned

        if (ui.button("reset", "RESET").clicked) ithaca::hooks::resetToDefaults(master);
        ui.tooltip("Return all parameters to defaults");
        ui.endPanel();
    }

    // Pravy sloupec: vlastni kresleni na platne.
    const Box meter_box = page.cell(1, 0);
    Canvas& canvas = ui.canvas("meter", meter_box);
    const Box plot = canvas.plotFrame(meter_box, 4, 1);
    const Paint bar = peak > 0.9f ? Paint(Ink::Error) : Paint(Ink::Aqua);
    canvas.rect({plot.x, plot.y, plot.w * peak, plot.h}, bar, 4.f);
    canvas.text({plot.right(), plot.y}, format("%.0f %%", peak * 100.f).c_str(), Ink::Text, Font::Number, Align::Right);
}
// [/example]

TEST_CASE("priklad view: stranka MASTER bez okna") {
    ithaca::testkit::FakeParamSet master;
    master.add({"master.gain", "GAIN", ithaca::hooks::ParamKind::Float, 0.f, 2.f, "%.2f", 0, ""}, 1.f);
    ithaca::testkit::RecordingUi ui({0.f, 0.f, 800.f, 400.f});

    ui.setFloat("gain", 1.5f);
    ui.beginFrame();
    drawMasterPage(ui, master, 0.5f);
    ui.endFrame();
    CHECK(ui.unusedActions().empty());
    CHECK(master.get(0) == 1.5f);                     // posuvnik zapsal parametr hned
    CHECK(ui.has("controls/gain"));
    CHECK(ui.canvasOf("meter") != nullptr);
    CHECK(ui.canvasOf("meter")->bad == 0);

    ui.click("reset");
    ui.beginFrame();
    drawMasterPage(ui, master, 0.95f);
    ui.endFrame();
    CHECK(master.get(0) == 1.f);                      // RESET vratil vychozi hodnotu
}
