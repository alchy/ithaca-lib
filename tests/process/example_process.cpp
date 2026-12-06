// @component process-tests
// @purpose   Prekladany priklad ze stranky docs/api/process.md: jednorazova uloha v Pythonu a sluzba nad trvalym procesem.
// @depends   process, tasks, core, hooks
#include <doctest.h>

#include "process_test_util.h"

// [example]
#include <ithaca/hooks/jobs.h>
#include <ithaca/process/json_lines.h>
#include <ithaca/process/process_job.h>
#include <ithaca/process/worker_process.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/tasks/service.h>

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <thread>

using namespace ithaca;

// --- Sluzba nad trvalym procesem: pravdu o parametrech drzi sluzba v C++, proces jen pocita ---
struct FitState   { long long value = 0; int increment = 0; };
struct FitCommand { int increment = 1; };

class FitService : public tasks::Service<FitState, FitCommand> {
public:
    FitService(tasks::JobManager& jobs, process::ProcessSpec spec)
        : Service(jobs, {"Fit", "fit"}), spec_(std::move(spec)) {}
    ~FitService() override { stopAndWait(); }

protected:
    Status onStart(tasks::JobContext& context) override {
        spec_.thread_limit = context.threads();           // strop vlaken sluzby -> ITHACA_THREADS
        const Status started = worker_.start(spec_);
        if (!started.ok()) return started;
        // Novy proces dostane CELY stav parametru (i po padu a novem startu).
        return worker_.send(process::makeSyncCommand({{"increment", increment_}})).error();
    }
    void onCommand(const FitCommand& command) override {
        increment_ = command.increment;                   // zmena za behu: jen maly prikaz procesu
        // Kdyz zapis selze (proces skoncil), ohlasi to step() udalosti Exited.
        (void)worker_.send(process::makeSetCommand("increment", increment_), takenCommand());
    }
    tasks::StepResult step(tasks::JobContext&) override {
        process::JobEvent event;
        if (!worker_.poll(event, 20)) return tasks::StepResult::Continue;
        switch (event.type) {
            case process::JobEventType::State: {
                auto state = std::make_shared<FitState>();
                state->value = event.data.value("value", 0LL);
                state->increment = event.data.value("increment", 0);
                publish(std::move(state), event.applied_tag);     // ktery prikaz uz stav odrazi
                return tasks::StepResult::Continue;
            }
            case process::JobEventType::Exited:           // pad: zadny automaticky restart
                setError("worker exited with code " + std::to_string(event.exit.code));
                return tasks::StepResult::Failed;
            case process::JobEventType::Stalled:          // zaseknuti: ukoncit a ohlasit
                worker_.kill();
                setError("worker is stalled: " + event.message);
                return tasks::StepResult::Failed;
            default:
                return tasks::StepResult::Continue;       // hello, ack, log ...
        }
    }
    void onStop() override { worker_.stop(); }            // {"cmd":"stop"}, po limitu ukonci strom

private:
    process::ProcessSpec   spec_;
    process::WorkerProcess worker_;
    int                    increment_ = 1;
};

static void waitFor(const std::function<bool()>& condition) {
    while (!condition()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

static void exampleProcess(const process::ProcessSpec& oneshot, const process::ProcessSpec& worker) {
    tasks::JobManager jobs(2);

    // --- Jednorazovy vypocet v Pythonu: uloha v seznamu, prubeh z udalosti, zruseni ukonci strom ---
    tasks::JobSpec job;
    job.label = "Track head";
    job.kind = "python";
    job.threads = 2;                                      // podproces dostane ITHACA_THREADS=2
    bool done = false;
    std::string answer;
    CHECK(jobs.submit(job,
        [oneshot](tasks::JobContext& context) { return process::runProcessJob(oneshot, context); },
        [&](const hooks::JobInfo& info, const tasks::JobResult& result) {
            done = true;
            if (info.state == hooks::JobState::Succeeded) answer = result.data_json;
        }).ok());
    waitFor([&] { jobs.pump(); return done; });           // GUI: pump() jednou za snimek
    CHECK(answer == R"({"answer":42})");

    // --- Prubezny vypocet: sluzba, prikaz za behu, stav s cislem zapracovaneho prikazu ---
    FitService fit(jobs, worker);
    CHECK(fit.start().ok());
    const uint64_t command = fit.post({100});
    waitFor([&] { return fit.status().applied_command == command; });
    CHECK(fit.latest()->increment == 100);
}
// [/example]

TEST_CASE("priklad ze stranky docs/api/process.md") {
    if (!test_support::havePython()) {
        MESSAGE("python3 nenalezen pri konfiguraci - priklad preskocen");
        return;
    }
    test_support::TempDir dir("process-example");
    process::ProcessSpec worker = test_support::scriptSpec("worker.py");
    worker.working_dir = dir.str();
    exampleProcess(test_support::scriptSpec("oneshot.py", {"ok"}), worker);
}
