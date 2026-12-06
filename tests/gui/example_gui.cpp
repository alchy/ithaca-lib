// @component gui-tests
// @purpose   Prekladany priklad ze stranky docs/api/gui.md: aplikace s tlacitkem, obrazkem a odlozenou zmenou, spustena bez okna.
// @depends   gui, view, io
// @thread    gui
#include <doctest.h>

#include "gui_test_app.h"

// [example]
#include <ithaca/gui/app.h>
#include <ithaca/io/image.h>
#include <ithaca/view/app.h>
#include <ithaca/view/ui.h>

#include <memory>
#include <string>

using namespace ithaca;

// Aplikace = hooky view::IApp. Nevola ImGui, SDL ani OpenGL; okno a smycku dodava knihovna.
class CounterApp final : public view::IApp {
public:
    explicit CounterApp(gui::AppServices& services) : services_(services) {
        // Obrazek pro Ui::image; za behu ho smi menit i jine vlakno (Images::postUpdate).
        const Result<view::ImageId> created = services_.images().create(io::makeImage(64, 64, io::PixelFormat::Rgba8));
        if (created.ok()) preview_ = created.value();
    }

    // Jednou za snimek pred kreslenim: sem patri JobManager::pump() a prevzeti stavu sluzeb.
    void onFrameBegin(const view::FrameInfo& frame) override { frames_ = frame.index; }

    void draw(view::Ui& ui) override {
        using namespace ithaca::view;
        const Box card = ui.card("counter", ui.area().inset(16.f), "COUNTER");
        ui.place({card.x, card.y, 160.f, 32.f});
        if (ui.button("add", "Add").clicked) ++count_;                 // reakce hned, v tomto snimku
        ui.place({card.x, card.y + 44.f, 160.f, 32.f});
        if (ui.button("quit", "Quit").clicked) services_.requestQuit();
        ui.place({card.x + 180.f, card.y + 6.f, 200.f, 20.f});
        ui.text(format("%d clicks, frame %llu", count_, static_cast<unsigned long long>(frames_)).c_str());
        ui.image(preview_, {card.x, card.y + 96.f, 64.f, 64.f});
    }

    bool allowClose() override { return count_ == 0; }                // neulozena prace = okno se nezavre
    int count() const { return count_; }

private:
    gui::AppServices& services_;
    view::ImageId     preview_;
    int               count_ = 0;
    uint64_t          frames_ = 0;
};

// Skutecny program:
//   int main(int argc, char** argv) {
//       gui::AppSpec spec;
//       spec.app_id = "counter";                 // jmeno souboru konfigurace okna a logu
//       spec.title = "Counter";
//       return gui::runApp(spec, [](gui::AppServices& services) { return std::make_unique<CounterApp>(services); }, argc, argv);
//   }
//
// Tataz aplikace bez okna (test): 3 snimky nad skutecnymi widgety, bez SDL a OpenGL.
static Status runCounterHeadless(const gui::AppSpec& spec) {
    return gui::runHeadless(spec, [](gui::AppServices& services) { return std::make_unique<CounterApp>(services); }, 3);
}
// [/example]

TEST_CASE("priklad ze stranky docs/api/gui.md") {
    gui_test::TempDir dir;
    gui::AppSpec spec = gui_test::testSpec(dir, true);
    spec.app_id = "counter";
    const Status status = runCounterHeadless(spec);
    CHECK_MESSAGE(status.ok(), errorText(status));

    // Totez krokovane: klik na tlacitko Add pres vstriknuty vstup.
    CounterApp* app = nullptr;
    Result<std::unique_ptr<gui::AppHost>> opened = gui::AppHost::open(spec, [&app](gui::AppServices& services) {
        auto created = std::make_unique<CounterApp>(services);
        app = created.get();
        return created;
    });
    REQUIRE(opened.ok());
    std::unique_ptr<gui::AppHost> host = opened.take();
    host->frame();
    host->injectMouseMove({16.f + 14.f + 80.f, 16.f + 10.f + 19.f + 16.f});      // stred tlacitka Add v karte
    host->frame();
    host->injectMouseButton(view::MouseLeft, true);
    host->frame();
    host->injectMouseButton(view::MouseLeft, false);
    host->frame();
    host->frame();
    REQUIRE(app != nullptr);
    CHECK(app->count() == 1);
    host->injectCloseRequest();
    CHECK(host->frame());                              // allowClose() == false: okno zije dal
}
