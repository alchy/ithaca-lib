// @component tasks-tests
// @purpose   Prekladany priklad ze stranky docs/api/tasks.md: uloha se zamkem dat a sluzba s prikazem za behu.
// @depends   tasks, core, hooks
#include <doctest.h>

// [example]
#include <ithaca/hooks/jobs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/tasks/service.h>

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <thread>

using namespace ithaca;

// --- Sluzba: typ stavu a prikazu patri modulu a modul neopousti ---------------------------------
struct BlurState   { int radius = 0; int frames_done = 0; };
struct BlurCommand { int radius = 0; };

class BlurService : public tasks::Service<BlurState, BlurCommand> {
public:
    explicit BlurService(tasks::JobManager& jobs) : Service(jobs, {"Blur preview", "preview"}) {}
    ~BlurService() override { stopAndWait(); }           // povinne: zastav smycku pred zanikem

protected:
    Status onStart(tasks::JobContext&) override { return okStatus(); }
    void onCommand(const BlurCommand& command) override { radius_ = command.radius; }   // zmena ZA BEHU
    tasks::StepResult step(tasks::JobContext&) override {
        ++frames_done_;                                   // jedna kratka iterace vypoctu
        auto state = std::make_shared<BlurState>();
        state->radius = radius_;
        state->frames_done = frames_done_;
        publish(std::move(state));                        // nemenny snimek ven, verze +1
        return frames_done_ % 10 == 0 ? tasks::StepResult::Wait : tasks::StepResult::Continue;
    }

private:
    int radius_ = 1;
    int frames_done_ = 0;
};

// Kratke cekani pro priklad; skutecna aplikace misto toho bezi dal a pta se jednou za snimek.
static void waitFor(const std::function<bool()>& condition) {
    while (!condition()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

static void exampleTasks() {
    tasks::JobManager jobs(2);                            // strop: nejvys 2 pocitajici vlakna

    // --- Jednorazova uloha se zamkem dat ---
    tasks::JobSpec spec;
    spec.label = "Export head";
    spec.kind = "export";
    spec.locks = {"head.anchors"};                        // nikdo jiny ted nesmi menit kotvy
    bool exported = false;
    Result<hooks::JobId> id = jobs.submit(
        spec,
        [](tasks::JobContext& context) {                  // vlakno ulohy
            context.setTotal(100);
            for (int i = 0; i < 100; ++i) {
                if (context.cancelled()) return tasks::cancelledResult();
                context.step();
            }
            tasks::JobResult result;
            result.result_path = "head.obj";
            return result;
        },
        [&](const hooks::JobInfo& info, const tasks::JobResult& result) {   // vlakno, ktere vola pump()
            exported = info.state == hooks::JobState::Succeeded && result.error.ok();
        });
    CHECK(id.ok());

    // GUI jednou za snimek: zamkne JEN ovladace nad stejnymi daty a doruci hotove vysledky.
    hooks::LockInfo anchors_lock = jobs.lockOf("head.anchors");   // -> ui.beginLocked(anchors_lock)
    (void)anchors_lock;
    waitFor([&] { jobs.pump(); return exported; });
    CHECK_FALSE(jobs.lockOf("head.anchors").locked);

    // --- Sluzba: prikaz dovnitr za behu, snimky s verzi ven ---
    BlurService blur(jobs);
    CHECK(blur.start().ok());
    const uint64_t command = blur.post({5});              // posuvnik v GUI; sluzba se nerestartuje
    waitFor([&] { return blur.status().applied_command == command; });

    uint64_t seen_version = 0;
    if (blur.version() != seen_version) {                 // stranka: prevezmi data, jen kdyz se zmenila
        std::shared_ptr<const BlurState> state = blur.latest();
        CHECK(state->radius == 5);
        seen_version = blur.version();
    }
    blur.pause();                                         // pauza = priznak; prikazy se prijimaji dal
    blur.resume();
    blur.stop();                                          // jen zadost; destruktor pocka na dobeh
}
// [/example]

TEST_CASE("priklad ze stranky docs/api/tasks.md") { exampleTasks(); }
