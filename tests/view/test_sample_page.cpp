// @component view-tests
// @purpose   Headless test ukazkove stranky: golden prepis, klik posle prikaz, zamek zamkne jen panel parametru.
// @depends   view, hooks, testkit
#include <doctest.h>

#include "sample_page.h"

#include <ithaca/hooks/jobs.h>
#include <ithaca/hooks/params.h>
#include <ithaca/testkit/fake_hooks.h>
#include <ithaca/testkit/golden.h>
#include <ithaca/testkit/recording_ui.h>
#include <ithaca/view/geometry.h>

#include <string>
#include <vector>

using namespace ithaca;

namespace {

// Falesna fasada: pevny stav a zaznam prikazu, ktere stranka poslala.
class FakeSampleHooks final : public sample::SampleHooks {
public:
    testkit::FakeSnapshotSource<sample::SampleState> source;
    testkit::FakeParamSet param_set;
    std::vector<hooks::JobInfo> jobs;

    std::vector<int> notes;               // klavesy z noteOn
    int exports = 0;
    std::vector<hooks::JobId> cancelled;
    std::vector<hooks::JobId> dismissed;
    std::vector<int> learned;

    FakeSampleHooks() {
        param_set.add({"amp.gain", "GAIN", hooks::ParamKind::Float, -24.f, 12.f, "%.1f dB", 0, "AMP"}, 0.f);
        param_set.add({"amp.drive", "DRIVE", hooks::ParamKind::Float, 0.f, 1.f, "%.2f", hooks::kParamLog, "AMP"}, 0.25f);
        param_set.add({"tone.shape", "SHAPE", hooks::ParamKind::Choice, 0.f, 2.f, "%.0f", 0, "TONE"}, 0.f);
        param_set.add({"tone.bright", "BRIGHT", hooks::ParamKind::Toggle, 0.f, 1.f, "%.0f", 0, "TONE"}, 0.f);
        param_set.add({"tone.voices", "VOICES", hooks::ParamKind::Int, 1.f, 16.f, "%.0f", 0, "TONE"}, 8.f);
        param_set.add({"internal.seed", "SEED", hooks::ParamKind::Int, 0.f, 9.f, "%.0f", hooks::kParamHidden, ""}, 1.f);
        param_set.setValueNames(2, {"sine", "saw", "square"});
        param_set.setHasEnable(true, true);

        for (int i = 0; i < sample::SampleState::kHistory; ++i) {
            source.state.level[i] = static_cast<float>(i) / static_cast<float>(sample::SampleState::kHistory - 1);
        }
        source.state.voices = 5;
        source.state.peak_db = -6.5f;
    }

    const hooks::ISnapshotSource<sample::SampleState>& state() const override { return source; }
    hooks::IParamSet& params() override { return param_set; }
    void listJobs(std::vector<hooks::JobInfo>& out) const override { out = jobs; }
    void noteOn(int key, int) override { notes.push_back(key); }
    void startExport() override { ++exports; }
    void cancelJob(hooks::JobId id) override { cancelled.push_back(id); }
    void dismissJob(hooks::JobId id) override { dismissed.push_back(id); }
    void learnController(int index) override { learned.push_back(index); }
};

// Vykresli jeden snimek stranky a overi, ze kazdy naskriptovany vstup trefil nejaky widget.
void drawFrame(testkit::RecordingUi& ui, sample::SamplePage& page) {
    ui.beginFrame();
    page.draw(ui, ui.area());
    ui.endFrame();
    const std::string unused = ui.unusedActions().empty() ? std::string() : "skript netrefil widget: " + ui.unusedActions()[0];
    CHECK_MESSAGE(ui.unusedActions().empty(), unused);
}

// true = nektery radek prepisu obsahuje dany text.
bool transcriptHas(const testkit::RecordingUi& ui, const std::string& part) {
    for (const std::string& line : ui.lines()) {
        if (line.find(part) != std::string::npos) return true;
    }
    return false;
}

// Seznam uloh pro testy: bezici export (drzi data parametru), cekajici a dokoncena uloha.
std::vector<hooks::JobInfo> sampleJobs() {
    std::vector<hooks::JobInfo> jobs;
    jobs.push_back(testkit::makeJob(7, "Export", hooks::JobState::Running, 30, 120));
    jobs.back().locks = {sample::kParamsDataKey};
    hooks::setProgressPhase(jobs.back().progress, "render");
    hooks::setProgressMessage(jobs.back().progress, "frame 30 of 120");
    jobs.push_back(testkit::makeJob(8, "Analyze", hooks::JobState::Queued));
    jobs.back().waiting_for = "sample.params locked by job 7";
    jobs.push_back(testkit::makeJob(5, "Import", hooks::JobState::Failed));
    jobs.back().error = "Format: unsupported file";
    jobs.back().log_path = "/tmp/import.log";
    return jobs;
}

}  // namespace

TEST_CASE("ukazkova stranka: golden prepis klidoveho stavu") {
    FakeSampleHooks hooks;
    sample::SamplePage page(hooks);
    testkit::RecordingUi ui({0.f, 0.f, 1280.f, 720.f});
    drawFrame(ui, page);

    const testkit::GoldenResult result = testkit::compareGolden(ITHACA_TEST_GOLDEN_DIR "/sample_page_idle.txt", ui.transcript());
    CHECK_MESSAGE(result.ok, result.message);
    CHECK(hooks.source.snapshot_calls == 1);          // stav se cte jednou za snimek
    CHECK(hooks.param_set.set_calls.empty());         // samo kresleni nic nenastavuje
}

TEST_CASE("ukazkova stranka: golden prepis s ulohami a zamcenym panelem") {
    FakeSampleHooks hooks;
    hooks.jobs = sampleJobs();
    sample::SamplePage page(hooks);
    testkit::RecordingUi ui({0.f, 0.f, 1280.f, 720.f});
    drawFrame(ui, page);

    const testkit::GoldenResult result = testkit::compareGolden(ITHACA_TEST_GOLDEN_DIR "/sample_page_jobs.txt", ui.transcript());
    CHECK_MESSAGE(result.ok, result.message);
}

TEST_CASE("ukazkova stranka: posuvnik zapise parametr hned (okamzita cesta)") {
    FakeSampleHooks hooks;
    sample::SamplePage page(hooks);
    testkit::RecordingUi ui;

    ui.setFloat("amp.gain", 6.f);
    ui.select("tone.shape", 2);
    ui.click("tone.bright");
    drawFrame(ui, page);

    REQUIRE(hooks.param_set.set_calls.size() == 3);   // zapsano v TOMTO snimku, ne az v pristim
    CHECK(hooks.param_set.get(0) == 6.f);
    CHECK(hooks.param_set.get(2) == 2.f);
    CHECK(hooks.param_set.get(3) == 1.f);

    // Dvojklik vraci vychozi hodnotu; vypinac skupiny vypne efekt.
    ui.doubleClick("amp.gain");
    drawFrame(ui, page);
    CHECK(hooks.param_set.get(0) == 0.f);

    ui.click("params/list/enable");
    drawFrame(ui, page);
    CHECK_FALSE(hooks.param_set.enabled());

    // Vypnuta skupina: ovladace jsou sede a nereaguji.
    ui.setFloat("amp.gain", 3.f);
    drawFrame(ui, page);
    CHECK(ui.blockedActions() == 1);
    CHECK(hooks.param_set.get(0) == 0.f);
}

TEST_CASE("ukazkova stranka: pravy klik na parametr spusti uceni a znacka se nakresli vedle ovladace") {
    FakeSampleHooks hooks;
    sample::SamplePage page(hooks);
    testkit::RecordingUi ui;

    ui.rightClick("amp.drive");
    drawFrame(ui, page);
    REQUIRE(hooks.learned.size() == 1);
    CHECK(hooks.learned[0] == 1);

    testkit::ProbeCanvas* marks = ui.canvasOf("marks");
    REQUIRE(marks != nullptr);
    CHECK(marks->calls == 2);                         // ramecek + text "CC"
    CHECK(marks->bad == 0);
    CHECK(marks->outside == 0);
    CHECK(transcriptHas(ui, "\"CC\" Apricot Small center"));
    // Volne misto pro znacky lezi hned vpravo od ovladacu.
    CHECK(ui.boxOf("marks").x == doctest::Approx(ui.boxOf("params/list").right()));
    CHECK(ui.boxOf("marks").w == doctest::Approx(48.f));
}

TEST_CASE("ukazkova stranka: klepnuti do grafu zahraje notu a tlacitko spusti export") {
    FakeSampleHooks hooks;
    sample::SamplePage page(hooks);
    testkit::RecordingUi ui;

    ui.tap("level/keys");
    ui.click("export");
    drawFrame(ui, page);

    REQUIRE(hooks.notes.size() == 1);
    CHECK(hooks.notes[0] == 66);                      // stred grafu = prostredek rozsahu 36..96
    CHECK(hooks.exports == 1);

    testkit::ProbeCanvas* level = ui.canvasOf("level");
    REQUIRE(level != nullptr);
    CHECK(level->calls > 0);
    CHECK(level->bad == 0);
    CHECK(level->outside == 0);
}

TEST_CASE("ukazkova stranka: bezici uloha zamkne jen panel parametru, zbytek je zivy") {
    FakeSampleHooks hooks;
    hooks.jobs = sampleJobs();
    sample::SamplePage page(hooks);
    testkit::RecordingUi ui;

    // Panel parametru je zamceny: skript widget trefi, ale nic se nenastavi.
    ui.setFloat("amp.gain", 6.f);
    ui.click("tone.bright");
    // Zbytek stranky zije: nota z grafu, zruseni ulohy, odklizeni dokoncene.
    ui.tap("level/keys");
    ui.click("jobs/list/7/cancel");
    ui.click("jobs/list/5/dismiss");
    drawFrame(ui, page);

    CHECK(ui.blockedActions() == 2);
    CHECK(hooks.param_set.set_calls.empty());
    CHECK(hooks.notes.size() == 1);
    REQUIRE(hooks.cancelled.size() == 1);
    CHECK(hooks.cancelled[0] == 7);
    REQUIRE(hooks.dismissed.size() == 1);
    CHECK(hooks.dismissed[0] == 5);

    // Cekajici uloha nema co odklidit ani zrusit jinak nez tlacitkem Cancel; dokoncena nema Cancel.
    CHECK(ui.has("jobs/list/8/cancel"));
    CHECK_FALSE(ui.has("jobs/list/5/cancel"));
    CHECK(ui.has("jobs/list/5/log"));

    // Po dobehnuti ulohy se panel sam odemkne.
    hooks.jobs.clear();
    ui.setFloat("amp.gain", 6.f);
    drawFrame(ui, page);
    CHECK(ui.blockedActions() == 0);
    CHECK(hooks.param_set.get(0) == 6.f);
}

TEST_CASE("ukazkova stranka: skript na neexistujici widget je videt") {
    FakeSampleHooks hooks;
    sample::SamplePage page(hooks);
    testkit::RecordingUi ui;

    ui.click("no-such-button");
    ui.beginFrame();
    page.draw(ui, ui.area());
    ui.endFrame();
    REQUIRE(ui.unusedActions().size() == 1);
    CHECK(ui.unusedActions()[0] == "click no-such-button");
}
