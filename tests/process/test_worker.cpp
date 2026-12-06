// @component process-tests
// @purpose   Test trvaleho pracovniho procesu: potvrzovani prikazu, applied, sync, request, ping, pad, zaseknuti, navazani.
// @depends   process, core
#include <doctest.h>

#include "process_test_util.h"

#include <ithaca/core/result.h>
#include <ithaca/process/json_lines.h>
#include <ithaca/process/worker_process.h>

#include <chrono>
#include <string>
#include <vector>

using namespace ithaca;
using process::JobEvent;
using process::JobEventType;
using process::Json;
using test_support::pollUntil;
using test_support::scriptSpec;
using test_support::TempDir;

#define REQUIRE_PYTHON()                                                         \
    if (!test_support::havePython()) {                                           \
        MESSAGE("python3 nenalezen pri konfiguraci - test s podprocesem preskocen"); \
        return;                                                                  \
    }

namespace {

// Kratke limity, aby testy zaseknuti netrvaly sekundy; ping vypnuty, kde by prekazel.
process::WorkerOptions quickOptions() {
    process::WorkerOptions options;
    options.hello_timeout_ms = 10000;
    options.ack_timeout_ms = 10000;
    options.ping_interval_ms = 0;
    options.stop_timeout_ms = 10000;
    return options;
}

process::ProcessSpec workerSpec(const TempDir& dir) {
    process::ProcessSpec spec = scriptSpec("worker.py");
    spec.working_dir = dir.str();        // kontrolni bod workeru lezi v pracovni slozce
    return spec;
}

bool isType(const JobEvent& event, JobEventType type) { return event.type == type; }

}  // namespace

TEST_CASE("worker: hello, proud stavu, prikaz s potvrzenim a zapracovanim, stop") {
    REQUIRE_PYTHON();
    TempDir dir("worker");
    process::WorkerProcess worker;
    process::ProcessSpec spec = workerSpec(dir);
    spec.thread_limit = 2;
    REQUIRE(worker.start(spec, quickOptions()).ok());
    CHECK(worker.alive());
    CHECK_FALSE(worker.ready());

    // Prvni udalost je hello se schopnostmi; strop vlaken dorazil do Pythonu.
    JobEvent event;
    REQUIRE(pollUntil(worker, [](const JobEvent& e) { return isType(e, JobEventType::Hello); }));
    CHECK(worker.ready());
    CHECK(worker.hello().job == "counter");
    CHECK(worker.hello().capabilities["threads"] == "2");
    CHECK(worker.hello().raw["resumed"].is_null());

    // Stavy prichazeji prubezne; zadny prikaz jeste nebyl zapracovan.
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) { event = e; return isType(e, JobEventType::State) && e.seq >= 3; }));
    CHECK(event.applied == 0);
    CHECK(event.applied_tag == 0);
    CHECK(event.data["increment"] == 1);

    // Zmena parametru za behu: prikaz dostane id, worker ho HNED potvrdi (ack) a pozdeji ho
    // ohlasi jako zapracovany ve stavu (applied + znacka volajiciho).
    Result<uint64_t> id = worker.send(process::makeSetCommand("increment", 100), 77);
    REQUIRE(id.ok());
    CHECK(id.value() == 1);
    CHECK(worker.pendingAcks() == 1);
    std::vector<JobEvent> seen;
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) {
        return isType(e, JobEventType::State) && e.applied == id.value();
    }, &seen));
    CHECK(seen.back().applied_tag == 77);
    CHECK(seen.back().data["increment"] == 100);
    CHECK(worker.appliedTag() == 77);
    CHECK(worker.pendingAcks() == 0);
    bool ack_before_applied = false;
    for (const JobEvent& e : seen) {
        if (isType(e, JobEventType::Ack) && e.id == id.value()) {
            ack_before_applied = true;
            CHECK(e.ok);
        }
        if (isType(e, JobEventType::State) && e.applied < id.value()) CHECK(e.applied_tag == 0);
    }
    CHECK(ack_before_applied);

    // Stop: worker ulozi stav, vyda result a skonci kodem 0; udalosti zustanou k vyzvednuti.
    worker.stop();
    CHECK_FALSE(worker.alive());
    seen.clear();
    REQUIRE(pollUntil(worker, [](const JobEvent& e) { return isType(e, JobEventType::Exited); }, &seen));
    CHECK(seen.back().exit.code == 0);
    CHECK_FALSE(seen.back().exit.cancelled);
    bool has_result = false;
    for (const JobEvent& e : seen) has_result = has_result || isType(e, JobEventType::Result);
    CHECK(has_result);
    CHECK_FALSE(worker.poll(event, 0));                            // po Exited uz nic
    CHECK_FALSE(worker.send(process::makeSimpleCommand("ping")).ok());   // mrtvemu procesu nejde psat
}

TEST_CASE("worker: odmitnuty prikaz, sync celeho stavu, request, pause a resume") {
    REQUIRE_PYTHON();
    TempDir dir("worker-commands");
    process::WorkerProcess worker;
    REQUIRE(worker.start(workerSpec(dir), quickOptions()).ok());
    REQUIRE(pollUntil(worker, [](const JobEvent& e) { return isType(e, JobEventType::Hello); }));

    // Neznamy klic: potvrzeni s ok = false a textem; stav se nemeni.
    Result<uint64_t> bad = worker.send(process::makeSetCommand("no.such.key", 1));
    REQUIRE(bad.ok());
    JobEvent event;
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) { event = e; return isType(e, JobEventType::Ack) && e.id == bad.value(); }));
    CHECK_FALSE(event.ok);
    CHECK(event.error == "unknown key no.such.key");

    // sync: cely stav parametru najednou (po startu nebo restartu workeru).
    Result<uint64_t> sync = worker.send(process::makeSyncCommand(Json{{"increment", 5}, {"value", 1000}}), 9);
    REQUIRE(sync.ok());
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) {
        event = e;
        return isType(e, JobEventType::State) && e.applied_tag == 9 && !e.data.contains("reply_to");
    }));
    CHECK(event.data["increment"] == 5);
    CHECK(event.data["value"].get<int>() >= 1005);
    CHECK(event.data["value"].get<int>() % 5 == 0);

    // request: jednorazova zadost uvnitr sluzby, odpoved prijde jako state.
    Result<uint64_t> request = worker.send(process::makeRequestCommand("echo", Json{{"index", 90}}));
    REQUIRE(request.ok());
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) {
        event = e;
        return isType(e, JobEventType::State) && e.data.contains("reply_to");
    }));
    CHECK(event.data["reply_to"] == request.value());
    CHECK(event.data["what"] == "echo");
    CHECK(event.data["args"]["index"] == 90);

    // pause: proces dal cte prikazy (potvrdi ping), ale stavy neprichazeji.
    Result<uint64_t> pause = worker.send(process::makeSimpleCommand("pause"));
    REQUIRE(pause.ok());
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) { return isType(e, JobEventType::Ack) && e.id == pause.value(); }));
    Result<uint64_t> ping = worker.send(process::makeSimpleCommand("ping"));
    REQUIRE(ping.ok());
    std::vector<JobEvent> during_pause;
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) { return isType(e, JobEventType::Ack) && e.id == ping.value(); },
                      &during_pause));
    int states_after_pause_ack = 0;
    for (const JobEvent& e : during_pause) {
        if (isType(e, JobEventType::State)) ++states_after_pause_ack;
    }
    CHECK(states_after_pause_ack == 0);

    Result<uint64_t> resume = worker.send(process::makeSimpleCommand("resume"));
    REQUIRE(resume.ok());
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) { return isType(e, JobEventType::State) && e.applied >= resume.value(); }));

    CHECK_FALSE(worker.send(Json::array({1, 2})).ok());            // prikaz musi byt objekt
    worker.stop();
}

TEST_CASE("worker: pad procesu = udalost Exited s kodem; zadny automaticky restart") {
    REQUIRE_PYTHON();
    TempDir dir("worker-crash");
    process::WorkerProcess worker;
    REQUIRE(worker.start(workerSpec(dir), quickOptions()).ok());
    REQUIRE(pollUntil(worker, [](const JobEvent& e) { return isType(e, JobEventType::State); }));

    REQUIRE(worker.send(process::makeSetCommand("crash", true)).ok());
    std::vector<JobEvent> seen;
    REQUIRE(pollUntil(worker, [](const JobEvent& e) { return isType(e, JobEventType::Exited); }, &seen));
    CHECK(seen.back().exit.code == 7);
    for (const JobEvent& e : seen) CHECK_FALSE(isType(e, JobEventType::Result));   // spadl bez vysledku
    CHECK_FALSE(worker.alive());
    JobEvent event;
    CHECK_FALSE(worker.poll(event, 50));                           // sam se znovu nespusti
    worker.stop();                                                 // stop mrtveho procesu nic nedela
}

TEST_CASE("worker: zaseknuti - nepotvrzeny prikaz vyda Stalled, kill ukonci strom") {
    REQUIRE_PYTHON();
    TempDir dir("worker-hang");
    process::WorkerOptions options = quickOptions();
    options.ack_timeout_ms = 300;
    process::WorkerProcess worker;
    REQUIRE(worker.start(workerSpec(dir), options).ok());
    REQUIRE(pollUntil(worker, [](const JobEvent& e) { return isType(e, JobEventType::State); }));

    Result<uint64_t> id = worker.send(process::makeSetCommand("hang", true));
    REQUIRE(id.ok());
    JobEvent event;
    const auto begin = std::chrono::steady_clock::now();
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) { event = e; return isType(e, JobEventType::Stalled); }));
    const auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin);
    CHECK(waited.count() >= 250);
    CHECK(event.code == "ack_timeout");
    CHECK(event.id == id.value());
    CHECK(worker.alive());                                         // zaseknuty proces porad zije
    CHECK(worker.pendingAcks() == 1);

    // Sluzba se rozhodne proces ukoncit: stop() zaseknutemu procesu uz nic neposila a ukonci strom.
    worker.stop();
    CHECK_FALSE(worker.alive());
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) { event = e; return isType(e, JobEventType::Exited); }));
    CHECK(event.exit.cancelled);
}

TEST_CASE("worker: ticho hlida ping - zaseknuti se pozna i bez prikazu od uzivatele") {
    REQUIRE_PYTHON();
    process::WorkerOptions options = quickOptions();
    options.ping_interval_ms = 100;
    options.ack_timeout_ms = 300;
    process::WorkerProcess worker;
    // Skript posle hello a pak uz jen mlci a necte stdin.
    REQUIRE(worker.start(scriptSpec("oneshot.py", {"hang"}), options).ok());
    JobEvent event;
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) { event = e; return isType(e, JobEventType::Stalled); }));
    CHECK(event.code == "ack_timeout");                            // nepotvrzeny ping
    worker.kill();
    REQUIRE(pollUntil(worker, [](const JobEvent& e) { return isType(e, JobEventType::Exited); }));
}

TEST_CASE("worker: zivy proces na ping odpovida a Stalled se nevyda") {
    REQUIRE_PYTHON();
    TempDir dir("worker-ping");
    process::WorkerOptions options = quickOptions();
    options.ping_interval_ms = 30;
    options.ack_timeout_ms = 10000;
    process::WorkerProcess worker;
    REQUIRE(worker.start(workerSpec(dir), options).ok());
    REQUIRE(pollUntil(worker, [](const JobEvent& e) { return isType(e, JobEventType::Hello); }));
    // Pauza = worker mlci; knihovna se sama pta pingem a dostava potvrzeni.
    REQUIRE(worker.send(process::makeSimpleCommand("pause")).ok());
    int acks = 0;
    std::vector<JobEvent> seen;
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) {
        if (isType(e, JobEventType::Ack)) ++acks;
        return acks >= 4;                                          // 1x pause + aspon 3x ping
    }, &seen));
    for (const JobEvent& e : seen) CHECK_FALSE(isType(e, JobEventType::Stalled));
    worker.stop();
}

TEST_CASE("worker: chybejici hello = Stalled; jina verze protokolu = Error protocol_mismatch a konec") {
    REQUIRE_PYTHON();
    {
        process::WorkerOptions options = quickOptions();
        options.hello_timeout_ms = 300;
        process::WorkerProcess worker;
        REQUIRE(worker.start(scriptSpec("oneshot.py", {"no_hello"}), options).ok());
        JobEvent event;
        REQUIRE(pollUntil(worker, [&](const JobEvent& e) { event = e; return isType(e, JobEventType::Stalled); }));
        CHECK(event.code == "hello_timeout");
        CHECK_FALSE(worker.ready());
    }   // destruktor proces ukonci
    {
        process::WorkerProcess worker;
        REQUIRE(worker.start(scriptSpec("oneshot.py", {"mismatch"}), quickOptions()).ok());
        std::vector<JobEvent> seen;
        REQUIRE(pollUntil(worker, [](const JobEvent& e) { return isType(e, JobEventType::Exited); }, &seen));
        REQUIRE(seen.size() >= 3);
        CHECK(seen[0].type == JobEventType::Hello);
        CHECK(seen[1].type == JobEventType::Error);
        CHECK(seen[1].code == "protocol_mismatch");
        CHECK(seen[1].fatal);
        CHECK_FALSE(worker.ready());
    }
}

TEST_CASE("worker: po padu novy proces navaze na kontrolni bod a dostane cely stav prikazem sync") {
    REQUIRE_PYTHON();
    TempDir dir("worker-resume");
    process::WorkerProcess worker;
    REQUIRE(worker.start(workerSpec(dir), quickOptions()).ok());
    REQUIRE(worker.send(process::makeSetCommand("increment", 10)).ok());
    JobEvent event;
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) {
        event = e;
        return isType(e, JobEventType::State) && e.iteration >= 8 && e.applied >= 1;
    }));
    const uint64_t iteration_before = event.iteration;
    const int64_t value_before = event.data["value"].get<int64_t>();

    // Pad uprostred prace.
    REQUIRE(worker.send(process::makeSetCommand("crash", true)).ok());
    REQUIRE(pollUntil(worker, [](const JobEvent& e) { return isType(e, JobEventType::Exited); }));

    // Uzivatel da Start: novy proces, hello ohlasi navazani, sluzba posle cely stav parametru.
    REQUIRE(worker.start(workerSpec(dir), quickOptions()).ok());
    REQUIRE(pollUntil(worker, [](const JobEvent& e) { return isType(e, JobEventType::Hello); }));
    CHECK(worker.hello().raw["resumed"]["iteration"].get<uint64_t>() >= iteration_before);
    CHECK(worker.hello().raw["resumed"]["value"].get<int64_t>() >= value_before);
    Result<uint64_t> sync = worker.send(process::makeSyncCommand(Json{{"increment", 10}}), 1);
    REQUIRE(sync.ok());
    CHECK(sync.value() == 1);                                      // novy proces = nova rada id
    REQUIRE(pollUntil(worker, [&](const JobEvent& e) {
        event = e;
        return isType(e, JobEventType::State) && e.applied_tag == 1;
    }));
    CHECK(event.iteration > iteration_before);                     // pokracuje, nezacina od nuly
    CHECK(event.data["value"].get<int64_t>() > value_before);
    CHECK(event.data["increment"] == 10);
    worker.stop();
}

TEST_CASE("worker: zavreni stdin (editor skoncil) = worker ulozi stav a skonci kodem 0") {
    REQUIRE_PYTHON();
    TempDir dir("worker-eof");
    {
        process::Process process;
        process::ProcessSpec spec = workerSpec(dir);
        spec.open_stdin = true;
        REQUIRE(process.start(spec).ok());
        test_support::CollectSink sink;
        CHECK(test_support::waitUntil([&] { process.pump(&sink, 10); return sink.out.size() >= 3; }));
        process.closeStdin();
        Result<process::ProcessExit> exit = process.wait(sink);
        REQUIRE(exit.ok());
        CHECK(exit.value().code == 0);
    }
    CHECK(std::filesystem::exists(dir.file("worker_checkpoint.json")));
}
