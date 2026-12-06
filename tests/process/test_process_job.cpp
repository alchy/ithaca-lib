// @component process-tests
// @purpose   Test jednorazove ulohy nad podprocesem: prubeh, chyba, pad, zaseknuti, zruseni, strop vlaken pro Python, navazani.
// @depends   process, tasks, core, hooks
#include <doctest.h>

#include "process_test_util.h"

#include <ithaca/core/result.h>
#include <ithaca/hooks/jobs.h>
#include <ithaca/process/json_lines.h>
#include <ithaca/process/process_job.h>
#include <ithaca/tasks/job_manager.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;
using test_support::scriptSpec;
using test_support::TempDir;
using test_support::waitUntil;

#define REQUIRE_PYTHON()                                                         \
    if (!test_support::havePython()) {                                           \
        MESSAGE("python3 nenalezen pri konfiguraci - test s podprocesem preskocen"); \
        return;                                                                  \
    }

namespace {

// Vysledek jedne ulohy, jak ho dostane on_done.
struct Outcome {
    bool            delivered = false;
    hooks::JobState state = hooks::JobState::Queued;
    tasks::JobResult result;
    std::string     error_text;
};

// Poda ulohu nad skriptem a pumpuje, dokud neni dorucena.
Outcome runScriptJob(tasks::JobManager& jobs, const process::ProcessSpec& spec,
                     const process::ProcessJobOptions& options = {},
                     std::vector<process::JobEvent>* events = nullptr) {
    Outcome outcome;
    tasks::JobSpec job;
    job.label = "script";
    job.kind = "python";
    Result<hooks::JobId> id = jobs.submit(
        job,
        [=](tasks::JobContext& context) {
            return process::runProcessJob(spec, context,
                [events](const process::JobEvent& event) { if (events) events->push_back(event); }, options);
        },
        [&](const hooks::JobInfo& info, const tasks::JobResult& result) {
            outcome.delivered = true;
            outcome.state = info.state;
            outcome.result = result;
            outcome.error_text = info.error;
        });
    REQUIRE(id.ok());
    CHECK(waitUntil([&] { jobs.pump(); return outcome.delivered; }, 60000));
    return outcome;
}

int countFiles(const std::filesystem::path& dir, const std::string& prefix, int* thread_sum = nullptr) {
    int count = 0;
    int sum = 0;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        const std::string name = entry.path().filename().string();
        if (name.rfind(prefix, 0) != 0) continue;
        ++count;
        sum += std::atoi(name.substr(name.rfind('-') + 1).c_str());
    }
    if (thread_sum) *thread_sum = sum;
    return count;
}

}  // namespace

TEST_CASE("process job: uspech - prubeh z udalosti, vysledek z udalosti result") {
    REQUIRE_PYTHON();
    TempDir dir("process-job");
    tasks::JobManager jobs(2);
    process::ProcessSpec spec = scriptSpec("oneshot.py", {"ok"});
    spec.log_file = dir.file("ok.log");
    std::vector<process::JobEvent> events;
    Outcome outcome = runScriptJob(jobs, spec, {}, &events);
    CHECK(outcome.state == hooks::JobState::Succeeded);
    CHECK(outcome.result.error.ok());
    CHECK(outcome.result.result_path == "result.json");
    CHECK(process::Json::parse(outcome.result.data_json, nullptr, false)["answer"] == 42);

    // Udalosti v poradi: hello, 5x progress, log, 2x text, result, exited.
    REQUIRE(events.size() == 11);
    CHECK(events.front().type == process::JobEventType::Hello);
    CHECK(events[7].type == process::JobEventType::Text);
    CHECK(events[9].type == process::JobEventType::Result);
    CHECK(events.back().type == process::JobEventType::Exited);
    CHECK(events.back().exit.code == 0);
    CHECK(std::filesystem::exists(spec.log_file));
}

TEST_CASE("process job: prubeh a cesta k logu jsou videt v seznamu uloh za behu") {
    REQUIRE_PYTHON();
    TempDir dir("process-job-progress");
    tasks::JobManager jobs(2);
    process::ProcessSpec spec = scriptSpec("oneshot.py", {"slow"});
    spec.log_file = dir.file("slow.log");
    tasks::JobSpec job;
    job.label = "slow";
    hooks::JobState final_state = hooks::JobState::Queued;
    Result<hooks::JobId> id = jobs.submit(job,
        [=](tasks::JobContext& context) { return process::runProcessJob(spec, context); },
        [&](const hooks::JobInfo& info, const tasks::JobResult&) { final_state = info.state; });
    REQUIRE(id.ok());

    std::vector<hooks::JobInfo> list;
    CHECK(waitUntil([&] {
        jobs.list(list);
        return list.size() == 1 && list[0].progress.done >= 3;
    }));
    CHECK(list[0].progress.total == 100000);
    CHECK(std::string(list[0].progress.phase) == "work");
    CHECK(std::string(list[0].progress.message).rfind("step ", 0) == 0);
    CHECK(list[0].log_path == spec.log_file);

    // Zruseni ulohy ukonci strom procesu; uloha skonci jako Cancelled.
    jobs.cancel(id.value());
    CHECK(waitUntil([&] { jobs.pump(); return final_state == hooks::JobState::Cancelled; }));
}

TEST_CASE("process job: chyby - udalost error, nenulovy kod, pad, chybejici vysledek, chybejici program") {
    REQUIRE_PYTHON();
    tasks::JobManager jobs(2);

    Outcome error = runScriptJob(jobs, scriptSpec("oneshot.py", {"error"}));
    CHECK(error.state == hooks::JobState::Failed);
    CHECK(error.result.error.code == ErrorCode::NotFound);               // input_missing
    CHECK(error.error_text == "NotFound: input_missing: video not found");

    Outcome code = runScriptJob(jobs, scriptSpec("oneshot.py", {"exit_code"}));
    CHECK(code.state == hooks::JobState::Failed);
    CHECK(code.result.error.message == "process exited with code 3");

    Outcome crash = runScriptJob(jobs, scriptSpec("oneshot.py", {"crash"}));
    CHECK(crash.state == hooks::JobState::Failed);
    CHECK(crash.result.error.code == ErrorCode::Internal);
    CHECK(crash.result.error.message.find("crashed") != std::string::npos);

    Outcome no_result = runScriptJob(jobs, scriptSpec("oneshot.py", {"no_result"}));
    CHECK(no_result.state == hooks::JobState::Failed);
    CHECK(no_result.result.error.message == "process finished without a result event");

    process::ProcessSpec missing;
    missing.args = {"/nonexistent/ithaca-no-such-program"};
    Outcome not_found = runScriptJob(jobs, missing);
    CHECK(not_found.state == hooks::JobState::Failed);
    CHECK(not_found.result.error.code == ErrorCode::NotFound);

    CHECK(process::errorCodeFromProtocol("input_format") == ErrorCode::Format);
    CHECK(process::errorCodeFromProtocol("device_unavailable") == ErrorCode::Unsupported);
    CHECK(process::errorCodeFromProtocol("cancelled") == ErrorCode::Cancelled);
    CHECK(process::errorCodeFromProtocol("whatever") == ErrorCode::Internal);
}

TEST_CASE("process job: zaseknuti - ticho, chybejici hello a jina verze protokolu") {
    REQUIRE_PYTHON();
    tasks::JobManager jobs(3);

    // Proces zije, ale mlci: hlidac ticha ho ukonci.
    process::ProcessJobOptions silence;
    silence.silence_timeout_ms = 300;
    Outcome hang = runScriptJob(jobs, scriptSpec("oneshot.py", {"hang"}), silence);
    CHECK(hang.state == hooks::JobState::Failed);
    CHECK(hang.result.error.code == ErrorCode::Timeout);
    CHECK(hang.result.error.message.find("stalled") != std::string::npos);

    // Proces neposle hello.
    process::ProcessJobOptions hello;
    hello.hello_timeout_ms = 300;
    Outcome no_hello = runScriptJob(jobs, scriptSpec("oneshot.py", {"no_hello"}), hello);
    CHECK(no_hello.state == hooks::JobState::Failed);
    CHECK(no_hello.result.error.code == ErrorCode::Timeout);
    CHECK(no_hello.result.error.message.find("no hello") != std::string::npos);

    // Jina verze protokolu: proces se ukonci hned, na nic se neceka.
    Outcome mismatch = runScriptJob(jobs, scriptSpec("oneshot.py", {"mismatch"}));
    CHECK(mismatch.state == hooks::JobState::Failed);
    CHECK(mismatch.result.error.code == ErrorCode::Format);
    CHECK(mismatch.result.error.message.find("protocol_mismatch") != std::string::npos);

    // Stary skript bez hello projde, kdyz se hello nevyzaduje a obal vyda result.
    process::ProcessJobOptions legacy;
    legacy.hello_timeout_ms = 0;
    Outcome wrapped = runScriptJob(
        jobs, test_support::inlineSpec("print('snimek 12'); print('{\"event\":\"result\",\"path\":\"\",\"data\":{}}')"), legacy);
    CHECK(wrapped.state == hooks::JobState::Succeeded);
}

TEST_CASE("process job: casovy limit procesu = Timeout") {
    REQUIRE_PYTHON();
    tasks::JobManager jobs(1);
    process::ProcessSpec spec = scriptSpec("oneshot.py", {"hang"});
    spec.timeout_s = 1;
    Outcome outcome = runScriptJob(jobs, spec);
    CHECK(outcome.state == hooks::JobState::Failed);
    CHECK(outcome.result.error.code == ErrorCode::Timeout);
    CHECK(outcome.result.error.message.find("time limit") != std::string::npos);
}

TEST_CASE("process job: strop vlaken se predava Pythonu a soucet pres soubezne procesy ho neprekroci") {
    REQUIRE_PYTHON();
    TempDir dir("process-job-threads");
    const int cap = 3;
    tasks::JobManager jobs(cap);

    // Ctyri ulohy chteji 2, 1, 2 a 1 vlakno. Kazdy proces ohlasi svuj ITHACA_THREADS souborem
    // "running-<pid>-<vlakna>" a bezi, dokud test nezalozi soubor "release".
    const int wanted[4] = {2, 1, 2, 1};
    std::mutex mutex;
    std::vector<int> reported;
    int delivered = 0;
    for (int i = 0; i < 4; ++i) {
        tasks::JobSpec job;
        job.label = "hold " + std::to_string(i);
        job.threads = wanted[i];
        const process::ProcessSpec spec = scriptSpec("oneshot.py", {"hold", dir.str()});
        REQUIRE(jobs.submit(job,
            [=](tasks::JobContext& context) { return process::runProcessJob(spec, context); },
            [&](const hooks::JobInfo& info, const tasks::JobResult& result) {
                CHECK(info.state == hooks::JobState::Succeeded);
                std::lock_guard<std::mutex> lock(mutex);
                reported.push_back(process::Json::parse(result.data_json, nullptr, false)["threads"].get<int>());
                ++delivered;
            }).ok());
    }

    // Prvni vlna: ulohy 2 + 1 = 3 vlakna; treti (2) se nevejde a ceka, ctvrta ceka za ni.
    int sum = 0;
    CHECK(waitUntil([&] { return countFiles(dir.path, "running-", &sum) == 2; }));
    CHECK(sum == 3);
    CHECK(jobs.usedThreads() == 3);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK(countFiles(dir.path, "running-", &sum) == 2);        // nikdo dalsi se nespustil
    CHECK(sum <= cap);

    std::ofstream(dir.file("release")) << "go";
    CHECK(waitUntil([&] { jobs.pump(); return delivered == 4; }, 60000));
    CHECK(jobs.peakThreads() <= cap);
    // Kazdy proces dostal v ITHACA_THREADS presne tolik, kolik mela uloha prideleno.
    std::sort(reported.begin(), reported.end());
    CHECK(reported == std::vector<int>{1, 1, 2, 2});
}

TEST_CASE("process job: dlouha prerusitelna uloha - po zruseni navaze na kontrolni bod") {
    REQUIRE_PYTHON();
    TempDir dir("process-job-resume");
    tasks::JobManager jobs(1);
    process::ProcessSpec spec = scriptSpec("oneshot.py", {"resume", "60"});
    spec.working_dir = dir.str();                              // kontrolni bod lezi v pracovni slozce ulohy

    // Prvni beh: po nekolika polozkach ho zrusime.
    tasks::JobSpec job;
    job.label = "variations";
    hooks::JobState first_state = hooks::JobState::Queued;
    Result<hooks::JobId> first = jobs.submit(job,
        [=](tasks::JobContext& context) { return process::runProcessJob(spec, context); },
        [&](const hooks::JobInfo& info, const tasks::JobResult&) { first_state = info.state; });
    REQUIRE(first.ok());
    std::vector<hooks::JobInfo> list;
    CHECK(waitUntil([&] { jobs.list(list); return list.size() == 1 && list[0].progress.done >= 5; }));
    jobs.cancel(first.value());
    CHECK(waitUntil([&] { jobs.pump(); return first_state == hooks::JobState::Cancelled; }));
    REQUIRE(std::filesystem::exists(dir.file("checkpoint.json")));

    // Druhy beh: hello ohlasi, odkud navazuje; prace se neopakuje od nuly a dobehne.
    std::vector<process::JobEvent> events;
    Outcome second = runScriptJob(jobs, spec, {}, &events);
    CHECK(second.state == hooks::JobState::Succeeded);
    REQUIRE_FALSE(events.empty());
    REQUIRE(events.front().type == process::JobEventType::Hello);
    const int resumed_from = events.front().raw["resumed"]["done"].get<int>();
    CHECK(resumed_from >= 5);
    CHECK(resumed_from < 60);
    int progress_events = 0;
    for (const process::JobEvent& event : events) {
        if (event.type == process::JobEventType::Progress) {
            ++progress_events;
            CHECK(event.done > resumed_from);
        }
    }
    CHECK(progress_events == 60 - resumed_from);
    CHECK(process::Json::parse(second.result.data_json, nullptr, false)["done"] == 60);
}
