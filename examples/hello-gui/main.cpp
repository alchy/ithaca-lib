// @component examples
// @purpose   Ukazka hello-gui: ukazkova stranka (view::Ui) ve skutecnem okne, uloha na pozadi a obrazek menici se z pracovniho vlakna.
// @depends   gui, view, hooks, tasks, io, view-tests
// @thread    gui
//
// Co ukazka predvadi:
//   * stranka tests/view/sample_page.h (vzor pro autory stranek) bezi beze zmeny v okne - tentyz
//     kod, ktery testy pousteji proti zapisujicimu Ui;
//   * tlacitko Export spusti ulohu ve spravci uloh (tasks::JobManager). Okno pri tom zustava zive:
//     smycka na ulohu neceka, vysledek doruci pump() na zacatku snimku, zamkne se jen panel
//     parametru (uloha drzi klic "sample.params");
//   * uloha kazdy krok vyrobi obrazek a ODEVZDA ho oknu (Images::postUpdate) - nahraje ho vlakno
//     GUI v ramci rozpoctu snimku; nahled v hlavicce se meni za behu;
//   * dalsi prvky rozhrani: zalozky kroku workflow (stav kroku podle bezici ulohy), vypis logu
//     udalosti, dlouhy seznam (kresli se jen viditelne radky) a nabidka v popupu.
//
// Pouziti:
//   hello-gui                                   okno, bezi do zavreni
//   hello-gui --frames 30 --screenshot out.png  vykresli 30 snimku, ulozi snimek okna a skonci
//   hello-gui --hidden                          okno neni videt (testy)
//   hello-gui --autostart N                     ve snimku N samo spusti Export (beh bez obsluhy)
//   hello-gui --open-menu N                     ve snimku N samo otevre nabidku (pro snimek okna)
//   hello-gui --until-steps K                   skonci, jakmile okno videlo K kroku ulohy (test)
//   hello-gui --max-frame-ms M                  po behu vrati chybu, kdyz nejdelsi snimek prekrocil
//                                               M ms, uloha nepokrocila nebo se obrazek nezmenil
// Na konci vypise casy snimku v klidu a pri bezici uloze.
#include "sample_page.h"

#include <ithaca/gui/app.h>
#include <ithaca/hooks/jobs.h>
#include <ithaca/hooks/params.h>
#include <ithaca/hooks/state.h>
#include <ithaca/io/image.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/view/format.h>
#include <ithaca/view/grid.h>
#include <ithaca/view/ui.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;

namespace {

// Co si ukazka po behu zapamatuje pro vypis a navratovy kod.
struct RunReport {
    int    idle_frames = 0;
    double idle_sum_ms = 0.0;
    float  idle_max_ms = 0.f;
    int    busy_frames = 0;
    double busy_sum_ms = 0.0;
    float  busy_max_ms = 0.f;
    long long job_steps_seen = 0;        // nejvyssi prubeh ulohy, ktery okno videlo
    unsigned long long image_updates = 0;   // kolikrat se obrazek za behu zmenil
};

RunReport g_report;

// Parametry "enginu": prosta pamet na vlakne GUI.
class SimpleParamSet final : public hooks::IParamSet {
public:
    SimpleParamSet() {
        add({"amp.gain", "GAIN", hooks::ParamKind::Float, -24.f, 12.f, "%.1f dB", 0, "AMP"}, 0.f);
        add({"amp.drive", "DRIVE", hooks::ParamKind::Float, 0.01f, 1.f, "%.2f", hooks::kParamLog, "AMP"}, 0.25f);
        add({"tone.shape", "SHAPE", hooks::ParamKind::Choice, 0.f, 2.f, "%.0f", 0, "TONE"}, 0.f);
        add({"tone.bright", "BRIGHT", hooks::ParamKind::Toggle, 0.f, 1.f, "%.0f", 0, "TONE"}, 0.f);
        add({"tone.voices", "VOICES", hooks::ParamKind::Int, 1.f, 16.f, "%.0f", 0, "TONE"}, 8.f);
    }
    int count() const override { return static_cast<int>(infos_.size()); }
    hooks::ParamInfo info(int index) const override { return infos_[static_cast<size_t>(index)]; }
    int indexOf(const char* id) const override {
        for (int i = 0; i < count(); ++i) {
            if (std::string(infos_[static_cast<size_t>(i)].id) == id) return i;
        }
        return -1;
    }
    float get(int index) const override { return values_[static_cast<size_t>(index)]; }
    bool set(int index, float value) override {
        const hooks::ParamInfo& item = infos_[static_cast<size_t>(index)];
        values_[static_cast<size_t>(index)] = std::clamp(value, item.min, item.max);
        return true;
    }
    float defaultOf(int index) const override { return defaults_[static_cast<size_t>(index)]; }
    const char* valueName(int index, int value) const override {
        static const char* const kShapes[] = {"sine", "saw", "square"};
        if (index == 2 && value >= 0 && value < 3) return kShapes[value];
        return nullptr;
    }
    bool hasEnable() const override { return true; }
    bool enabled() const override { return enabled_; }
    void setEnabled(bool on) override { enabled_ = on; }

private:
    void add(const hooks::ParamInfo& item, float value) {
        infos_.push_back(item);
        values_.push_back(value);
        defaults_.push_back(value);
    }
    std::vector<hooks::ParamInfo> infos_;
    std::vector<float> values_;
    std::vector<float> defaults_;
    bool enabled_ = true;
};

// Obrazek, ktery uloha vyrobi v kroku `step`: barevny prechod s posuvnym pruhem.
std::shared_ptr<const io::Image> makeStepImage(int step, int total) {
    const int size = 128;
    auto image = std::make_shared<io::Image>(io::makeImage(size, size, io::PixelFormat::Rgba8));
    const int bar = total > 0 ? (step * size) / total : 0;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            uint8_t* pixel = &image->pixels[static_cast<size_t>(y) * static_cast<size_t>(image->stride) + static_cast<size_t>(x) * 4u];
            const bool done = x < bar;
            pixel[0] = static_cast<uint8_t>(done ? 126 : 40 + x / 2);
            pixel[1] = static_cast<uint8_t>(done ? 200 : 50 + y / 2);
            pixel[2] = static_cast<uint8_t>(done ? 200 : 90 + (x + y) / 4);
            pixel[3] = 255;
        }
    }
    return image;
}

// Fasada aplikace (hook vrstva): jedine, co stranka z "enginu" a spravce uloh vidi.
class HelloHooks final : public sample::SampleHooks, public hooks::ISnapshotSource<sample::SampleState> {
public:
    HelloHooks(tasks::JobManager& jobs, gui::Images& images, view::ImageId preview) : jobs_(jobs), images_(images), preview_(preview) {}

    // Stav "enginu" pro tento snimek spocita aplikace z casu GUI. Vlakno: GUI.
    void advance(double time) {
        for (int i = 0; i < sample::SampleState::kHistory; ++i) {
            const double phase = time * 1.7 + static_cast<double>(i) * 0.35;
            state_.level[i] = static_cast<float>(0.5 + 0.35 * std::sin(phase) + 0.1 * std::sin(phase * 3.1));
        }
        if (note_boost_ > 0.f) {
            state_.level[sample::SampleState::kHistory - 1] = std::min(1.f, state_.level[sample::SampleState::kHistory - 1] + note_boost_);
            note_boost_ *= 0.9f;
        }
        state_.voices = 3 + static_cast<int>(params_.get(4)) / 4;
        state_.peak_db = -24.f + 23.f * state_.level[sample::SampleState::kHistory - 1];
    }

    const hooks::ISnapshotSource<sample::SampleState>& state() const override { return *this; }
    void snapshot(sample::SampleState& out) const override { out = state_; }
    hooks::IParamSet& params() override { return params_; }
    void listJobs(std::vector<hooks::JobInfo>& out) const override { jobs_.list(out); }
    void noteOn(int, int velocity) override { note_boost_ = static_cast<float>(velocity) / 127.f * 0.4f; }

    // Spusti ulohu na pozadi. Uloha drzi data parametru a kazdy krok odevzda oknu novy obrazek.
    void startExport() override {
        tasks::JobSpec spec;
        spec.label = "Export";
        spec.kind = "export";
        spec.locks = {sample::kParamsDataKey};
        gui::Images* images = &images_;
        const view::ImageId preview = preview_;
        const Result<hooks::JobId> id = jobs_.submit(
            spec,
            [images, preview](tasks::JobContext& job) {
                const int total = 120;
                job.setTotal(total);
                job.setPhase("render");
                for (int step = 1; step <= total; ++step) {
                    if (job.cancelled()) return tasks::cancelledResult();
                    std::this_thread::sleep_for(std::chrono::milliseconds(25));     // "vypocet"
                    images->postUpdate(preview, makeStepImage(step, total));         // z PRACOVNIHO vlakna
                    job.setDone(step);
                    job.setMessage(view::format("frame %d of %d", step, total));
                }
                return tasks::JobResult{};
            },
            [this](const hooks::JobInfo& info, const tasks::JobResult&) {
                last_result_ = std::string(info.label) + ": " + hooks::jobStateName(info.state);   // doruceno v pump()
            });
        if (!id.ok()) last_result_ = errorText(id.error());
    }
    void cancelJob(hooks::JobId id) override { jobs_.cancel(id); }
    void dismissJob(hooks::JobId id) override { jobs_.dismiss(id); }
    void learnController(int) override {}

    const std::string& lastResult() const { return last_result_; }

private:
    tasks::JobManager&  jobs_;
    gui::Images&        images_;
    view::ImageId       preview_;
    SimpleParamSet      params_;
    sample::SampleState state_;
    float               note_boost_ = 0.f;
    std::string         last_result_;
};

class HelloApp final : public view::IApp {
public:
    HelloApp(gui::AppServices& services, int autostart_frame, int until_steps, int open_menu_frame)
        : services_(services), jobs_(2), autostart_frame_(autostart_frame), until_steps_(until_steps), open_menu_frame_(open_menu_frame) {
        addLog(view::Ink::TextDim, "hello-gui started");
        const Result<view::ImageId> preview = services_.images().create(*makeStepImage(0, 120));
        if (preview.ok()) preview_ = preview.value();
        hooks_ = std::make_unique<HelloHooks>(jobs_, services_.images(), preview_);
        page_ = std::make_unique<sample::SamplePage>(*hooks_);
        page_->setShowStatus(false);
    }

    // Jednou za snimek pred kreslenim: doruceni vysledku uloh a stav "enginu". Nic tu neceka.
    void onFrameBegin(const view::FrameInfo& frame) override {
        jobs_.pump();
        hooks_->advance(frame.time);
        if (autostart_frame_ > 0 && frame.index == static_cast<uint64_t>(autostart_frame_)) hooks_->startExport();
        frame_index_ = frame.index;

        // Mereni: cas minuleho snimku zvlast v klidu a pri bezici uloze.
        std::vector<hooks::JobInfo> list;
        jobs_.list(list);
        bool running = false;
        for (const hooks::JobInfo& job : list) {
            if (job.state == hooks::JobState::Running) {
                running = true;
                g_report.job_steps_seen = std::max<long long>(g_report.job_steps_seen, job.progress.done);
            }
        }
        // Udalosti do logu: zacatek ulohy, kazdy desaty krok a vysledek doruceny v pump().
        if (running && !was_running_) addLog(view::Ink::Aqua, "export started (parameters are locked)");
        if (running && g_report.job_steps_seen / 10 != logged_step_ / 10) {
            logged_step_ = g_report.job_steps_seen;
            addLog(view::Ink::TextDim, view::format("export: frame %lld of 120", logged_step_));
        }
        if (hooks_->lastResult() != logged_result_) {
            logged_result_ = hooks_->lastResult();
            addLog(logged_result_.find("Succeeded") != std::string::npos ? view::Ink::Sage : view::Ink::Warn, logged_result_);
        }
        job_running_ = running;
        job_done_ = !logged_result_.empty() && !running;
        if (frame.index > 3) {       // prvni snimky zahrnuji stavbu atlasu pisem
            if (was_running_) {
                ++g_report.busy_frames;
                g_report.busy_sum_ms += frame.cpu_ms;
                g_report.busy_max_ms = std::max(g_report.busy_max_ms, frame.cpu_ms);
            } else {
                ++g_report.idle_frames;
                g_report.idle_sum_ms += frame.cpu_ms;
                g_report.idle_max_ms = std::max(g_report.idle_max_ms, frame.cpu_ms);
            }
        }
        was_running_ = running;
        const uint64_t version = services_.images().version(preview_);
        if (version > 1) g_report.image_updates = version - 1;
    }

    void draw(view::Ui& ui) override {
        using namespace ithaca::view;
        const grid::Layout layout(ui.area().inset(12.f), grid::Layout::equal(12), {grid::px(84.f), grid::px(34.f), grid::fr(1.f), grid::px(86.f), grid::px(28.f)}, 12.f);

        // Hlavicka: jmeno, nahled menici se z pracovniho vlakna, cas snimku a tlacitko nabidky.
        const Box header = ui.card("header", layout.row(0));
        const Box image_box{header.x, header.y, header.h * 1.6f, header.h};
        ui.image(preview_, image_box, ImageFit::Cover);
        Canvas& canvas = ui.canvas("header-text", header);
        const float text_x = image_box.right() + 16.f;
        canvas.text({text_x, header.y}, "HELLO GUI", Ink::Text, Font::Title);
        canvas.text({text_x, header.y + 24.f}, format("frame %.2f ms  -  image updates %llu", static_cast<double>(ui.frame().cpu_ms),
                                                      g_report.image_updates).c_str(),
                    Ink::Label, Font::Small);
        drawMenu(ui, {header.right() - 32.f, header.y, 32.f, 32.f});

        // Zalozky kroku workflow: stav kroku "Export" sleduje bezici ulohu.
        const StepTab steps[] = {{"Import", StepState::Done, nullptr},
                                 {"Fit", StepState::Done, nullptr},
                                 {"Export", job_running_ ? StepState::Running : (job_done_ ? StepState::Done : StepState::Ready), nullptr},
                                 {"Publish", job_done_ ? StepState::Ready : StepState::Blocked, "Export is not finished"}};
        ui.place(layout.row(1));
        ui.stepTabs("steps", steps, 4, step_);

        // Ukazkova stranka a vedle ni log udalosti a dlouhy seznam.
        page_->draw(ui, layout.cell(0, 2, 9));
        const grid::Layout side(layout.cell(9, 2, 3), grid::Layout::equal(1), {grid::fr(1.f), grid::fr(1.f)}, 12.f);
        drawLog(ui, side.cell(0, 0));
        drawList(ui, side.cell(0, 1));

        // Klaviatura a stereo meric hladiny (widgety knihovny Ui::keyboard a Ui::levelMeter).
        drawKeys(ui, layout.cell(0, 3, 9), layout.cell(9, 3, 3));

        // Stavovy radek pres celou sirku okna (stranka vlastni nekresli: setShowStatus(false)).
        page_->drawStatusBar(ui, layout.row(4));
    }

private:
    // Zapise udalost do logu aplikace (poslednich 200 radku). Vlakno: GUI.
    void addLog(view::Ink ink, const std::string& text) {
        log_.push_back({ink, text});
        if (log_.size() > 200) log_.erase(log_.begin());
    }

    // Tlacitko s ikonou a nabidka v popupu.
    void drawMenu(view::Ui& ui, view::Box box) {
        using namespace ithaca::view;
        ui.place(box);
        const bool open_now = open_menu_frame_ > 0 && frame_index_ == static_cast<uint64_t>(open_menu_frame_);
        if (ui.iconButton("menu", Icon::Plus).clicked || open_now) ui.openPopup("actions");
        if (ui.beginPopup("actions")) {
            if (ui.menuItem("export", "Start export", "E")) hooks_->startExport();
            if (ui.menuItem("clear", "Clear log")) log_.clear();
            ui.menuItem("publish", "Publish", nullptr, job_done_);
            ui.endPopup();
        }
    }

    // Vypis logu: drzi se konce, dokud uzivatel neodroluje.
    void drawLog(view::Ui& ui, view::Box box) {
        using namespace ithaca::view;
        const Box inner = ui.card("log-card", box, "LOG");
        std::vector<LogLine> lines;
        lines.reserve(log_.size());
        for (const LogEntry& entry : log_) lines.push_back({entry.ink, entry.text.c_str()});
        ui.logView("log", lines.data(), static_cast<int>(lines.size()), inner);
    }

    // Klaviatura: klik zahraje notu (zapise se do logu a nota chvili sviti); meric ukazuje
    // umelou hladinu (sinus v case, obcas prebuzeni), aby bylo videt padani a drzeni spicky.
    void drawKeys(view::Ui& ui, view::Box keys_box, view::Box meter_box) {
        using namespace ithaca::view;
        for (float& level : key_levels_) level = std::max(0.f, level - ui.frame().delta * 1.5f);
        KeyboardOptions options;
        options.levels = key_levels_;
        const KeyboardEvent event = ui.keyboard("keyboard", keys_box, keys_, options);
        if (event.note_on >= 0) {
            key_levels_[event.note_on] = 1.f;
            addLog(Ink::Aqua, format("note %d velocity %d", event.note_on, event.velocity));
        }
        const float t = static_cast<float>(ui.time());
        const float left = 0.55f + 0.5f * std::sin(t * 1.3f);
        const float right = 0.45f + 0.45f * std::sin(t * 0.9f + 1.f);
        ui.levelMeter("meter", meter_box, meter_, left, right);
    }

    // Dlouhy seznam: 500 polozek, kresli se jen viditelne radky.
    void drawList(view::Ui& ui, view::Box box) {
        using namespace ithaca::view;
        const Box inner = ui.card("list-card", box, "ITEMS", CardStyle{"500", 2});
        if (!ui.beginScroll("items", inner)) return;
        const ListRange range = ui.listClip(500, 30.f);
        for (int i = range.first; i < range.last; ++i) {
            const std::string title = format("Take %03d", i + 1);
            ItemRow row;
            row.title = title.c_str();
            row.badge = i % 7 == 0 ? "OK" : nullptr;
            row.selected = i == selected_item_;
            row.disabled = i % 11 == 5;
            row.disabled_reason = "Take is being recorded";
            ui.pushId(i);
            if (ui.itemRow("take", row).clicked) selected_item_ = i;
            ui.popId();
        }
        ui.endScroll();
    }

public:
    // Beh pro test: konec, jakmile okno videlo pozadovany pocet kroku ulohy a zmenu obrazku.
    bool quitRequested() const override {
        return until_steps_ > 0 && g_report.job_steps_seen >= until_steps_ && g_report.image_updates > 0;
    }

    // Okno se smi zavrit vzdy; bezici ulohy se zrusi v onShutdown.
    void onShutdown() override {
        jobs_.requestShutdown();
        jobs_.waitShutdown(3000);
    }

private:
    gui::AppServices&  services_;
    tasks::JobManager  jobs_;
    view::ImageId      preview_;
    std::unique_ptr<HelloHooks> hooks_;
    std::unique_ptr<sample::SamplePage> page_;
    int                autostart_frame_ = 0;
    int                until_steps_ = 0;
    int                open_menu_frame_ = 0;
    bool               was_running_ = false;
    struct LogEntry {
        view::Ink   ink;
        std::string text;
    };
    std::vector<LogEntry> log_;
    long long          logged_step_ = 0;
    std::string        logged_result_;
    bool               job_running_ = false;
    bool               job_done_ = false;
    int                step_ = 2;
    int                selected_item_ = 2;
    uint64_t           frame_index_ = 0;
    view::KeyboardState keys_;
    view::LevelMeterState meter_;
    float              key_levels_[128] = {};
};

}  // namespace

int main(int argc, char** argv) {
    // Vlastni parametry ukazky; --frames, --screenshot a --hidden zpracuje knihovna (gui::runApp).
    int autostart_frame = 0;
    int until_steps = 0;
    int open_menu_frame = 0;
    float max_frame_ms = 0.f;
    for (int i = 1; i + 1 < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--autostart") autostart_frame = std::atoi(argv[i + 1]);
        if (arg == "--until-steps") until_steps = std::atoi(argv[i + 1]);
        if (arg == "--open-menu") open_menu_frame = std::atoi(argv[i + 1]);
        if (arg == "--max-frame-ms") max_frame_ms = static_cast<float>(std::atof(argv[i + 1]));
    }

    gui::AppSpec spec;
    spec.app_id = "hello-gui";
    spec.title = "ithaca-lib - hello-gui";
    spec.width = 1280;
    spec.height = 760;
    const int code = gui::runApp(
        spec,
        [autostart_frame, until_steps, open_menu_frame](gui::AppServices& services) {
            return std::make_unique<HelloApp>(services, autostart_frame, until_steps, open_menu_frame);
        },
        argc, argv);
    if (code != 0) return code;

    const double idle_avg = g_report.idle_frames > 0 ? g_report.idle_sum_ms / g_report.idle_frames : 0.0;
    const double busy_avg = g_report.busy_frames > 0 ? g_report.busy_sum_ms / g_report.busy_frames : 0.0;
    std::printf("hello-gui: idle %d frames avg %.2f ms max %.2f ms; with job %d frames avg %.2f ms max %.2f ms; "
                "job steps seen %lld; image updates %llu\n",
                g_report.idle_frames, idle_avg, static_cast<double>(g_report.idle_max_ms), g_report.busy_frames, busy_avg,
                static_cast<double>(g_report.busy_max_ms), g_report.job_steps_seen, g_report.image_updates);

    if (max_frame_ms > 0.f) {
        // Kontrola pro test: okno behem ulohy zustalo zive a obrazek se menil.
        const float worst = std::max(g_report.idle_max_ms, g_report.busy_max_ms);
        if (worst > max_frame_ms) {
            std::printf("hello-gui: FAILED - longest frame %.2f ms is over the limit %.2f ms\n", static_cast<double>(worst),
                        static_cast<double>(max_frame_ms));
            return 3;
        }
        if (autostart_frame > 0 && (g_report.busy_frames == 0 || g_report.job_steps_seen == 0 || g_report.image_updates == 0)) {
            std::printf("hello-gui: FAILED - the job did not progress while the window was drawing\n");
            return 3;
        }
    }
    return 0;
}
