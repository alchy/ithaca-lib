// @component gui-tests
// @purpose   Spolecne pomucky testu gui: falesna fasada ukazkove stranky, zkusebni aplikace s tlacitkem a obrazkem, docasna slozka.
// @depends   gui, view, hooks, io, testkit, view-tests
// @thread    gui
#pragma once

#include "sample_page.h"

#include <ithaca/gui/app.h>
#include <ithaca/hooks/jobs.h>
#include <ithaca/io/image.h>
#include <ithaca/testkit/fake_hooks.h>
#include <ithaca/view/app.h>
#include <ithaca/view/ui.h>

#include <atomic>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#  include <process.h>
#else
#  include <unistd.h>
#endif

namespace gui_test {

// Docasna slozka <temp>/ithaca-lib-test-gui-<pid>-<n>; po testu se smaze. Testy okna do ni
// presmerovavaji slozku konfigurace - NIKDY nezapisuji do skutecne .ithaca-config.
struct TempDir {
    std::filesystem::path path;

    TempDir() {
        static std::atomic<int> counter{0};
#if defined(_WIN32)
        const int pid = _getpid();
#else
        const int pid = static_cast<int>(getpid());
#endif
        path = std::filesystem::temp_directory_path() /
               ("ithaca-lib-test-gui-" + std::to_string(pid) + "-" + std::to_string(counter.fetch_add(1)));
        std::error_code ec;
        std::filesystem::create_directories(path, ec);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

// Popis okna pro testy: skryte, bez ukladani polohy, konfigurace v docasne slozce.
inline ithaca::gui::AppSpec testSpec(const TempDir& dir, bool headless = false) {
    ithaca::gui::AppSpec spec;
    spec.app_id = "ithaca-lib-gui-test";
    spec.title = "ithaca-lib gui test";
    spec.width = 960;
    spec.height = 600;
    spec.hidden = true;
    spec.headless = headless;
    spec.remember_window = false;
    spec.config_dir = dir.path.string();
    return spec;
}

// Obrazek RGBA vyplneny jednou barvou.
inline ithaca::io::Image solidImage(int width, int height, uint8_t r, uint8_t g, uint8_t b) {
    ithaca::io::Image image = ithaca::io::makeImage(width, height, ithaca::io::PixelFormat::Rgba8);
    for (size_t i = 0; i + 3 < image.pixels.size(); i += 4) {
        image.pixels[i] = r;
        image.pixels[i + 1] = g;
        image.pixels[i + 2] = b;
        image.pixels[i + 3] = 255;
    }
    return image;
}

// Falesna fasada ukazkove stranky: pevny stav a zaznam prikazu.
class FakeSampleHooks final : public sample::SampleHooks {
public:
    ithaca::testkit::FakeSnapshotSource<sample::SampleState> source;
    ithaca::testkit::FakeParamSet param_set;
    std::vector<ithaca::hooks::JobInfo> jobs;
    int exports = 0;
    std::vector<int> notes;

    FakeSampleHooks() {
        using ithaca::hooks::ParamKind;
        param_set.add({"amp.gain", "GAIN", ParamKind::Float, -24.f, 12.f, "%.1f dB", 0, "AMP"}, 0.f);
        param_set.add({"tone.shape", "SHAPE", ParamKind::Choice, 0.f, 2.f, "%.0f", 0, "TONE"}, 0.f);
        param_set.add({"tone.bright", "BRIGHT", ParamKind::Toggle, 0.f, 1.f, "%.0f", 0, "TONE"}, 0.f);
        param_set.add({"tone.voices", "VOICES", ParamKind::Int, 1.f, 16.f, "%.0f", 0, "TONE"}, 8.f);
        param_set.setValueNames(1, {"sine", "saw", "square"});
        param_set.setHasEnable(true, true);
        for (int i = 0; i < sample::SampleState::kHistory; ++i) {
            source.state.level[i] = static_cast<float>(i) / static_cast<float>(sample::SampleState::kHistory - 1);
        }
        source.state.voices = 5;
        source.state.peak_db = -6.5f;
    }

    const ithaca::hooks::ISnapshotSource<sample::SampleState>& state() const override { return source; }
    ithaca::hooks::IParamSet& params() override { return param_set; }
    void listJobs(std::vector<ithaca::hooks::JobInfo>& out) const override { out = jobs; }
    void noteOn(int key, int) override { notes.push_back(key); }
    void startExport() override { ++exports; }
    void cancelJob(ithaca::hooks::JobId) override {}
    void dismissJob(ithaca::hooks::JobId) override {}
    void learnController(int) override {}
};

// Co zkusebni aplikace behem behu zaznamenala (zije dele nez aplikace).
struct ProbeLog {
    std::vector<std::string> calls;            // poradi hooku: "frameBegin", "draw", "drop", "shutdown" ...
    int  clicks = 0;                           // kolikrat bylo stisknuto tlacitko "go"
    int  frames = 0;
    bool allow_close = true;
    int  close_questions = 0;
    std::vector<std::string> dropped;
    ithaca::view::Box button_box;              // kde tlacitko lezi (z Response)
    std::string typed;                         // obsah textoveho pole
    bool key_f5_pressed = false;
    ithaca::view::ImageId image;               // obrazek kresleny do `image_box`
    ithaca::gui::Images* images = nullptr;
};

inline constexpr ithaca::view::Box kButtonBox{40.f, 40.f, 160.f, 36.f};
inline constexpr ithaca::view::Box kImageBox{300.f, 40.f, 128.f, 128.f};
inline constexpr ithaca::view::Box kInputBox{40.f, 100.f, 200.f, 28.f};

// Zkusebni aplikace: tlacitko na pevnem miste, textove pole, obrazek; vse hlasi do ProbeLog.
class ProbeApp final : public ithaca::view::IApp {
public:
    ProbeApp(ithaca::gui::AppServices& services, ProbeLog& log) : log_(log) {
        log_.images = &services.images();
        const auto created = services.images().create(solidImage(16, 16, 255, 0, 0));      // cervena
        if (created.ok()) log_.image = created.value();
        log_.calls.push_back("create");
    }
    void onFrameBegin(const ithaca::view::FrameInfo&) override { log_.calls.push_back("frameBegin"); }
    void draw(ithaca::view::Ui& ui) override {
        log_.calls.push_back("draw");
        ++log_.frames;
        ui.place(kButtonBox);
        const ithaca::view::Response response = ui.button("go", "Go");
        if (response.clicked) ++log_.clicks;
        log_.button_box = response.box;
        ui.place(kInputBox);
        ui.inputText("name", log_.typed);
        ui.image(log_.image, kImageBox, ithaca::view::ImageFit::Stretch);
        if (ui.input().keyPressed(ithaca::view::Key::F5)) log_.key_f5_pressed = true;
    }
    void onDrop(const std::vector<std::string>& paths) override {
        log_.calls.push_back("drop");
        log_.dropped = paths;
    }
    bool allowClose() override {
        ++log_.close_questions;
        return log_.allow_close;
    }
    void onShutdown() override { log_.calls.push_back("shutdown"); }

private:
    ProbeLog& log_;
};

// Aplikace, ktera kresli ukazkovou stranku pres celou plochu.
class SamplePageApp final : public ithaca::view::IApp {
public:
    explicit SamplePageApp(FakeSampleHooks& hooks) : page_(hooks) {}
    void draw(ithaca::view::Ui& ui) override { page_.draw(ui, ui.area().inset(12.f)); }

private:
    sample::SamplePage page_;
};

}  // namespace gui_test
