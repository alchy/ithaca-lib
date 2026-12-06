// @component view-tests
// @purpose   Ukazkova stranka napsana jen proti view::Ui a hooks: panel parametru, platno s grafem, seznam uloh.
// @depends   view, hooks
// @thread    gui
//
// VZOR PRO AUTORY STRANEK (docs/guides/writing-a-page.md). Stranka:
//   * vklada jen <ithaca/view/...> a <ithaca/hooks/...> - zadne ImGui, SDL, OpenGL, zadny engine;
//   * s aplikaci mluvi pres fasadu SampleHooks (hook vrstva aplikace): cte snimek stavu a posila
//     prikazy; nikdy necka;
//   * rozmisteni bere z mrizky (view/grid.h), vlastni kresleni dela na platne (view::Canvas);
//   * bezici uloha nezamyka okno: zamkne se jen panel parametru, jehoz data uloha drzi.
#pragma once

#include <ithaca/hooks/jobs.h>
#include <ithaca/hooks/params.h>
#include <ithaca/hooks/state.h>
#include <ithaca/view/app.h>
#include <ithaca/view/canvas.h>
#include <ithaca/view/format.h>
#include <ithaca/view/grid.h>
#include <ithaca/view/ui.h>

#include <string>
#include <vector>

namespace sample {

// Stav, ktery engine vydava do GUI (jedna kopie za snimek).
struct SampleState {
    static constexpr int kHistory = 32;
    float level[kHistory] = {};          // prubeh urovne 0..1, nejstarsi vlevo
    int   voices = 0;
    float peak_db = -120.f;
};

// Fasada aplikace: jedine, co stranka z enginu a spravce uloh vidi.
class SampleHooks {
public:
    virtual ~SampleHooks() = default;
    // Stav enginu na pozadani. Vlakno: GUI.
    virtual const ithaca::hooks::ISnapshotSource<SampleState>& state() const = 0;
    // Parametry enginu. Vlakno: GUI.
    virtual ithaca::hooks::IParamSet& params() = 0;
    // Snimek seznamu uloh. Vlakno: GUI; neblokuje.
    virtual void listJobs(std::vector<ithaca::hooks::JobInfo>& out) const = 0;
    // Prikazy - vsechny se provedou hned a neblokuji. Vlakno: GUI.
    virtual void noteOn(int key, int velocity) = 0;             // okamzita cesta
    virtual void startExport() = 0;                             // spusti ulohu (drzi klic "sample.params")
    virtual void cancelJob(ithaca::hooks::JobId id) = 0;
    virtual void dismissJob(ithaca::hooks::JobId id) = 0;
    virtual void learnController(int param_index) = 0;          // pravy klik na parametr
};

// Klic dat, ktera drzi export. Panel parametru nad nimi se behem exportu zamkne.
inline constexpr const char* kParamsDataKey = "sample.params";

class SamplePage final : public ithaca::view::IPage {
public:
    explicit SamplePage(SampleHooks& hooks) : hooks_(hooks) {}

    const char* id() const override { return "sample"; }

    // false = stranka nekresli vlastni stavovy radek (hostitel ho kresli pres celou sirku okna
    // funkci drawStatusBar). Vychozi true.
    void setShowStatus(bool show) { show_status_ = show; }
    const char* title() const override { return "SAMPLE"; }

    void draw(ithaca::view::Ui& ui, ithaca::view::Box box) override {
        using namespace ithaca::view;

        // 1. Jednou za snimek: stav a seznam uloh. Zadne ukazatele do enginu.
        hooks_.state().snapshot(state_);
        hooks_.listJobs(jobs_);
        const int job_count = static_cast<int>(jobs_.size());

        // 2. Rozvrzeni: 12 sloupcu, radky = obsah + stavovy radek.
        const grid::Layout page(box, grid::Layout::equal(12),
                                show_status_ ? std::vector<grid::Track>{grid::fr(1.f), grid::px(28.f)} : std::vector<grid::Track>{grid::fr(1.f)},
                                12.f);
        const Box params_box = page.cell(0, 0, 4);
        const Box graph_box = page.cell(4, 0, 5);
        const Box jobs_box = page.cell(9, 0, 3);

        ui.pushId(id());
        drawParams(ui, params_box, job_count);
        drawGraph(ui, graph_box);
        drawJobs(ui, jobs_box, job_count);
        if (show_status_) drawStatus(ui, page.row(1), job_count);
        ui.popId();
    }

    // Stavovy radek stranky (pocet uloh a stav) do `box`; plati seznam uloh z posledniho draw().
    // Pro hostitele, ktery kresli stavovy radek pres celou sirku okna (setShowStatus(false)).
    void drawStatusBar(ithaca::view::Ui& ui, ithaca::view::Box box) {
        ui.pushId(id());
        drawStatus(ui, box, static_cast<int>(jobs_.size()));
        ui.popId();
    }

private:
    // Panel parametru. Zamyka se JEN on, a jen kdyz nejaka uloha drzi jeho data.
    void drawParams(ithaca::view::Ui& ui, ithaca::view::Box box, int job_count) {
        using namespace ithaca::view;
        const Box inner = ui.card("params-card", box, "PARAMETERS");

        ui.beginLocked(ithaca::hooks::lockFromJobs(jobs_.data(), job_count, kParamsDataKey));
        ParamPanelOptions options;
        options.extra_width = 48.f;                              // misto pro znacku "CC" vedle ovladace
        const ParamPanelEvent event = ui.paramPanel("params", hooks_.params(), inner, options);
        ui.endLocked();

        // Pravy klik na parametr = uceni kontroleru (prikaz jde hned).
        if (event.secondary_clicked_index >= 0) {
            learning_index_ = event.secondary_clicked_index;
            hooks_.learnController(learning_index_);
        }
        // Vlastni obsah ve volnem miste vedle ovladace: znacka u parametru, ktery se uci.
        Canvas& marks = ui.canvas("marks", event.extra_box);
        for (int row = 0; row < event.row_count; ++row) {
            if (event.row_index[row] != learning_index_) continue;
            const Box mark = event.row_extra[row];
            marks.frame(mark.inset(4.f, 2.f), Ink::Apricot, 6.f, 2.f);
            marks.text({mark.cx(), mark.y + 4.f}, "CC", Ink::Apricot, Font::Small, Align::Center);
        }
    }

    // Graf urovne na platne; klepnuti do grafu zahraje notu (okamzita cesta).
    void drawGraph(ithaca::view::Ui& ui, ithaca::view::Box box) {
        using namespace ithaca::view;
        const Box inner = ui.card("level-card", box, "LEVEL");
        Canvas& canvas = ui.canvas("level", inner);

        const Box plot = canvas.plotFrame(inner, 4, 4);
        canvas.plotCurve(plot, state_.level, SampleState::kHistory, Ink::Aqua, Ink::Lavender, true);
        // Posledni hodnota jako bod s barvou z dat: cim hlasiteji, tim cervenejsi.
        const float last = state_.level[SampleState::kHistory - 1];
        canvas.disc(plot.at(1.f, 1.f - last), 4.f, Paint::data({last, 1.f - last, 0.2f, 1.f}));
        canvas.label({plot.x, plot.y}, "LEVEL");
        canvas.text({plot.right(), plot.y}, format("%d voices", state_.voices).c_str(), Ink::Text, Font::Body, Align::Right);
        canvas.text({plot.right(), plot.bottom() - canvas.lineHeight(Font::Small)}, format("%.1f dB", state_.peak_db).c_str(),
                    state_.peak_db > -1.f ? Ink::Error : Ink::Label, Font::Small, Align::Right);

        // Klepnuti: vodorovna poloha urci klavesu 36..96.
        const Pointer pointer = canvas.pointer(inner, "keys");
        if (pointer.clicked && pointer.button == MouseLeft && inner.w > 0.f) {
            const float u = (pointer.pos.x - inner.x) / inner.w;
            hooks_.noteOn(36 + static_cast<int>(u * 60.f), 100);
        }
    }

    // Seznam uloh: widget vraci, co uzivatel chce, stranka to preda fasade.
    void drawJobs(ithaca::view::Ui& ui, ithaca::view::Box box, int job_count) {
        using namespace ithaca::view;
        const Box inner = ui.card("jobs-card", box, "JOBS");
        grid::Layout rows(inner, grid::Layout::equal(1), {grid::px(28.f), grid::fr(1.f)}, 8.f);

        ui.place(rows.cell(0, 0));
        ButtonStyle style;
        style.primary = true;
        if (ui.button("export", "Export", style).clicked) hooks_.startExport();

        const JobListAction action = ui.jobList("jobs", jobs_.data(), job_count, rows.cell(0, 1));
        if (action.cancel_id) hooks_.cancelJob(action.cancel_id);
        if (action.dismiss_id) hooks_.dismissJob(action.dismiss_id);
    }

    void drawStatus(ithaca::view::Ui& ui, ithaca::view::Box box, int job_count) {
        using namespace ithaca::view;
        if (!ui.beginPanel("status", box, PanelStyle{})) return;
        ui.jobBadge("badge", jobs_.data(), job_count);
        ui.sameLine();
        ui.statusBar(job_count > 0 ? "Working" : "Ready", job_count > 0 ? StatusKind::Busy : StatusKind::Ok);
        ui.endPanel();
    }

    SampleHooks& hooks_;
    bool show_status_ = true;
    SampleState state_;
    std::vector<ithaca::hooks::JobInfo> jobs_;
    int learning_index_ = -1;
};

}  // namespace sample
