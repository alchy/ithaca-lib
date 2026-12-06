// @component tasks-tests
// @purpose   Test spravce uloh: soubeh, strop vlaken, fronta a priority, zruseni, "posledni vyhrava", doruceni v pump().
// @depends   tasks, core, hooks
#include <doctest.h>

#include "tasks_test_util.h"

#include <ithaca/core/result.h>
#include <ithaca/hooks/jobs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/tasks/thread_rules.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;
using test_support::Gate;
using test_support::pumpUntil;
using test_support::stateOf;
using test_support::waitUntil;

namespace {

tasks::JobSpec specOf(const std::string& label) {
    tasks::JobSpec spec;
    spec.label = label;
    spec.kind = "test";
    return spec;
}

// Uloha, ktera stoji na zavore a pak uspeje.
tasks::JobFn gated(const std::shared_ptr<Gate>& gate) {
    return [gate](tasks::JobContext&) {
        gate->pass();
        return tasks::JobResult{};
    };
}

}  // namespace

TEST_CASE("thread_rules: strop je polovina jader, nejmene 1, ITHACA_JOBS ma prednost") {
    CHECK(tasks::threadLimitFrom(nullptr, 14) == 7);
    CHECK(tasks::threadLimitFrom("", 8) == 4);
    CHECK(tasks::threadLimitFrom(nullptr, 1) == 1);
    CHECK(tasks::threadLimitFrom(nullptr, 0) == 1);     // nezname jadra
    CHECK(tasks::threadLimitFrom("3", 14) == 3);
    CHECK(tasks::threadLimitFrom("0", 14) == 7);        // neplatne hodnoty se ignoruji
    CHECK(tasks::threadLimitFrom("-2", 14) == 7);
    CHECK(tasks::threadLimitFrom("abc", 14) == 7);
    CHECK(tasks::threadLimitFrom("4x", 14) == 7);
    CHECK(tasks::defaultThreadLimit() >= 1);

    tasks::JobManager defaults;
    CHECK(defaults.maxParallel() == tasks::defaultThreadLimit());
    tasks::JobManager explicit_cap(5);
    CHECK(explicit_cap.maxParallel() == 5);
    explicit_cap.setMaxParallel(0);
    CHECK(explicit_cap.maxParallel() == 1);

    CHECK_FALSE(tasks::isGuiThread());
    tasks::markGuiThread();
    CHECK(tasks::isGuiThread());
    std::thread other([] { CHECK_FALSE(tasks::isGuiThread()); });
    other.join();
    tasks::clearGuiThread();
    CHECK_FALSE(tasks::isGuiThread());
}

TEST_CASE("job manager: dve nezavisle ulohy bezi soucasne") {
    tasks::JobManager jobs(3);
    auto gate = std::make_shared<Gate>();
    REQUIRE(jobs.submit(specOf("a"), gated(gate)).ok());
    REQUIRE(jobs.submit(specOf("b"), gated(gate)).ok());

    // Obe ulohy dorazily k zavore drive, nez kterakoli dobehla = bezi soucasne.
    REQUIRE(gate->waitArrived(2));
    CHECK(jobs.usedThreads() == 2);
    CHECK_FALSE(jobs.idle());
    gate->open();
    CHECK(pumpUntil(jobs, 2));
    CHECK(jobs.idle());
    CHECK(jobs.usedThreads() == 0);
}

TEST_CASE("job manager: strop vlaken neni nikdy prekrocen (ulohy s ruznou vahou)") {
    const int cap = 3;
    tasks::JobManager jobs(cap);
    std::atomic<int> active{0};
    std::atomic<int> highest{0};
    std::atomic<int> threads_sum{0};
    const int job_count = 60;

    for (int i = 0; i < job_count; ++i) {
        tasks::JobSpec spec = specOf("load " + std::to_string(i));
        spec.threads = 1 + (i % 3);                 // 1, 2, 3 vlakna
        spec.priority = i % 4;
        auto fn = [&](tasks::JobContext& context) {
            const int mine = context.threads();
            const int now = active.fetch_add(mine) + mine;
            int seen = highest.load();
            while (now > seen && !highest.compare_exchange_weak(seen, now)) {}
            threads_sum.fetch_add(mine);
            std::this_thread::sleep_for(std::chrono::microseconds(300));
            active.fetch_sub(mine);
            return tasks::JobResult{};
        };
        REQUIRE(jobs.submit(spec, fn).ok());
    }
    CHECK(pumpUntil(jobs, job_count));
    CHECK(highest.load() <= cap);
    CHECK(highest.load() >= 1);
    CHECK(jobs.peakThreads() <= cap);
    CHECK(jobs.usedThreads() == 0);
    CHECK(threads_sum.load() == 20 * (1 + 2 + 3));  // kazda uloha dostala, o co zadala
}

TEST_CASE("job manager: zadost o vic vlaken, nez je strop, se orizne") {
    tasks::JobManager jobs(2);
    std::atomic<int> granted{0};
    tasks::JobSpec spec = specOf("greedy");
    spec.threads = 16;
    REQUIRE(jobs.submit(spec, [&](tasks::JobContext& context) {
        granted = context.threads();
        return tasks::JobResult{};
    }).ok());
    CHECK(pumpUntil(jobs, 1));
    CHECK(granted.load() == 2);
    CHECK(jobs.peakThreads() == 2);
}

TEST_CASE("job manager: fronta - vyssi priorita driv, jinak poradi podani") {
    tasks::JobManager jobs(1);
    auto blocker = std::make_shared<Gate>();
    REQUIRE(jobs.submit(specOf("blocker"), gated(blocker)).ok());
    REQUIRE(blocker->waitArrived(1));

    std::mutex order_mutex;
    std::vector<std::string> order;
    auto record = [&](const std::string& name) {
        return [&, name](tasks::JobContext&) {
            std::lock_guard<std::mutex> lock(order_mutex);
            order.push_back(name);
            return tasks::JobResult{};
        };
    };
    tasks::JobSpec low_a = specOf("A");
    tasks::JobSpec high = specOf("B");
    high.priority = 5;
    tasks::JobSpec low_c = specOf("C");
    tasks::JobSpec service = specOf("S");
    service.dedicated_thread = true;                // sluzba ma prednost pred vsemi
    REQUIRE(jobs.submit(low_a, record("A")).ok());
    REQUIRE(jobs.submit(high, record("B")).ok());
    REQUIRE(jobs.submit(low_c, record("C")).ok());
    REQUIRE(jobs.submit(service, record("S")).ok());

    std::vector<hooks::JobInfo> list;
    jobs.list(list);
    REQUIRE(list.size() == 5);
    CHECK(list[1].state == hooks::JobState::Queued);
    CHECK(list[1].waiting_for == "waiting for a free worker thread");

    blocker->open();
    CHECK(pumpUntil(jobs, 5));
    REQUIRE(order.size() == 4);
    CHECK(order[0] == "S");
    CHECK(order[1] == "B");
    CHECK(order[2] == "A");
    CHECK(order[3] == "C");
}

TEST_CASE("job manager: zruseni cekajici a bezici ulohy") {
    tasks::JobManager jobs(1);
    auto started = std::make_shared<Gate>();
    std::atomic<bool> saw_cancel{false};

    // Bezici uloha: ohlasi start a pak se pta na zruseni.
    auto running_fn = [&, started](tasks::JobContext& context) {
        started->open();
        while (!context.cancelled()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        saw_cancel = true;
        return tasks::cancelledResult();
    };
    std::vector<std::string> delivered;
    auto on_done = [&](const hooks::JobInfo& info, const tasks::JobResult& result) {
        delivered.push_back(info.label + ":" + hooks::jobStateName(info.state) + ":" + errorCodeName(result.error.code));
    };

    Result<hooks::JobId> running = jobs.submit(specOf("running"), running_fn, on_done);
    Result<hooks::JobId> queued = jobs.submit(specOf("queued"), [](tasks::JobContext&) { return tasks::JobResult{}; }, on_done);
    REQUIRE(running.ok());
    REQUIRE(queued.ok());
    CHECK(waitUntil([&] { return stateOf(jobs, running.value()) == hooks::JobState::Running; }));
    CHECK(stateOf(jobs, queued.value()) == hooks::JobState::Queued);

    // Cekajici uloha se zrusi hned a nikdy se nespusti.
    jobs.cancel(queued.value());
    CHECK(stateOf(jobs, queued.value()) == hooks::JobState::Cancelled);

    // Bezici uloha dostane priznak a prejde do Cancelling, dokud si ho neprecte.
    jobs.cancel(running.value());
    CHECK(pumpUntil(jobs, 2));
    CHECK(saw_cancel.load());
    REQUIRE(delivered.size() == 2);
    CHECK(delivered[0] == "queued:Cancelled:Cancelled");
    CHECK(delivered[1] == "running:Cancelled:Cancelled");

    // Zrusene ulohy po doruceni ze seznamu zmizi.
    std::vector<hooks::JobInfo> list;
    jobs.list(list);
    CHECK(list.empty());
    jobs.cancel(12345);   // nezname cislo se ignoruje
}

TEST_CASE("job manager: uloha, ktera po zruseni vrati uspech, je presto Cancelled") {
    tasks::JobManager jobs(1);
    auto gate = std::make_shared<Gate>();
    hooks::JobState final_state = hooks::JobState::Queued;
    ErrorCode final_code = ErrorCode::Ok;
    Result<hooks::JobId> id = jobs.submit(specOf("lazy"), gated(gate),
        [&](const hooks::JobInfo& info, const tasks::JobResult& result) {
            final_state = info.state;
            final_code = result.error.code;
        });
    REQUIRE(id.ok());
    REQUIRE(gate->waitArrived(1));
    jobs.cancel(id.value());
    CHECK(stateOf(jobs, id.value()) == hooks::JobState::Cancelling);
    gate->open();
    CHECK(pumpUntil(jobs, 1));
    CHECK(final_state == hooks::JobState::Cancelled);
    CHECK(final_code == ErrorCode::Cancelled);
}

TEST_CASE("job manager: nezrusitelna uloha je tak oznacena a zruseni ji neprerusi") {
    tasks::JobManager jobs(2);
    auto gate = std::make_shared<Gate>();
    tasks::JobSpec spec = specOf("load instrument");
    spec.cancellable = false;
    hooks::JobState final_state = hooks::JobState::Queued;
    Result<hooks::JobId> id = jobs.submit(spec, gated(gate),
        [&](const hooks::JobInfo& info, const tasks::JobResult&) { final_state = info.state; });
    REQUIRE(id.ok());
    REQUIRE(gate->waitArrived(1));

    std::vector<hooks::JobInfo> list;
    jobs.list(list);
    REQUIRE(list.size() == 1);
    CHECK_FALSE(list[0].cancellable);              // seznam uloh neukaze tlacitko Zrusit

    jobs.cancel(id.value());
    jobs.cancelAll();
    CHECK(stateOf(jobs, id.value()) == hooks::JobState::Running);   // bezi dal, zadne Cancelling
    gate->open();
    CHECK(pumpUntil(jobs, 1));
    CHECK(final_state == hooks::JobState::Succeeded);
}

TEST_CASE("job manager: posledni vyhrava - novy pozadavek nahradi cekajici, bezici dobehne") {
    tasks::JobManager jobs(1);
    auto first_gate = std::make_shared<Gate>();
    std::mutex mutex;
    std::vector<std::string> ran;
    std::vector<std::string> delivered;

    auto load = [&](const std::string& name, std::shared_ptr<Gate> gate) {
        return [&, name, gate](tasks::JobContext&) {
            if (gate) gate->pass();
            std::lock_guard<std::mutex> lock(mutex);
            ran.push_back(name);
            return tasks::JobResult{};
        };
    };
    auto on_done = [&](const hooks::JobInfo& info, const tasks::JobResult& result) {
        delivered.push_back(info.label + ":" + hooks::jobStateName(info.state));
        if (info.state == hooks::JobState::Cancelled) CHECK(result.error.message == "replaced by a newer request");
    };
    tasks::JobSpec spec = specOf("load 1");
    spec.cancellable = false;
    spec.replace_key = "instrument";

    REQUIRE(jobs.submit(spec, load("1", first_gate), on_done).ok());
    REQUIRE(first_gate->waitArrived(1));           // prvni nacitani uz bezi
    spec.label = "load 2";
    Result<hooks::JobId> second = jobs.submit(spec, load("2", nullptr), on_done);
    spec.label = "load 3";
    Result<hooks::JobId> third = jobs.submit(spec, load("3", nullptr), on_done);
    REQUIRE(second.ok());
    REQUIRE(third.ok());

    // Druhy pozadavek byl nahrazen tretim; prvni (bezici) nikdo nezrusil.
    CHECK(stateOf(jobs, second.value()) == hooks::JobState::Cancelled);
    CHECK(stateOf(jobs, third.value()) == hooks::JobState::Queued);

    // Jiny klic nahrazeni se netyka.
    tasks::JobSpec other = specOf("other");
    other.replace_key = "midi-port";
    REQUIRE(jobs.submit(other, load("other", nullptr), on_done).ok());

    first_gate->open();
    CHECK(pumpUntil(jobs, 4));
    REQUIRE(ran.size() == 3);
    CHECK(ran[0] == "1");
    CHECK(ran[1] == "3");
    CHECK(ran[2] == "other");
    REQUIRE(delivered.size() == 4);
    CHECK(delivered[0] == "load 2:Cancelled");     // doruceni v poradi dokonceni
    CHECK(delivered[1] == "load 1:Succeeded");
    CHECK(delivered[2] == "load 3:Succeeded");
    CHECK(delivered[3] == "other:Succeeded");
}

TEST_CASE("job manager: chyba a vyjimka = Failed; uloha zustava v seznamu do odklizeni") {
    tasks::JobManager jobs(2);
    std::vector<std::string> errors;
    auto on_done = [&](const hooks::JobInfo& info, const tasks::JobResult& result) {
        CHECK(info.state == hooks::JobState::Failed);
        errors.push_back(info.error);
        CHECK_FALSE(result.error.ok());
    };
    Result<hooks::JobId> by_value = jobs.submit(specOf("by value"), [](tasks::JobContext&) {
        return tasks::failedResult(ErrorCode::Io, "disk full");
    }, on_done);
    REQUIRE(by_value.ok());
    CHECK(pumpUntil(jobs, 1));
    Result<hooks::JobId> by_throw = jobs.submit(specOf("by throw"), [](tasks::JobContext&) -> tasks::JobResult {
        throw std::runtime_error("boom");
    }, on_done);
    REQUIRE(by_throw.ok());
    CHECK(pumpUntil(jobs, 1));

    REQUIRE(errors.size() == 2);
    CHECK(errors[0] == "Io: disk full");
    CHECK(errors[1] == "Internal: exception in job: boom");

    std::vector<hooks::JobInfo> list;
    jobs.list(list);
    REQUIRE(list.size() == 2);                     // obe chyby jsou porad videt
    CHECK(list[0].state == hooks::JobState::Failed);
    CHECK(jobs.idle());                            // dokoncena uloha v seznamu neznamena praci

    jobs.dismiss(by_value.value());
    jobs.dismiss(by_throw.value());
    jobs.list(list);
    CHECK(list.empty());

    CHECK(jobs.submit(specOf("empty"), tasks::JobFn{}).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("job manager: on_done bezi na vlakne pump(), prave jednou a v poradi dokonceni") {
    tasks::JobManager jobs(3);
    const std::thread::id test_thread = std::this_thread::get_id();
    auto gate_a = std::make_shared<Gate>();
    auto gate_b = std::make_shared<Gate>();
    auto gate_c = std::make_shared<Gate>();
    std::vector<std::string> delivered;
    int wrong_thread = 0;
    auto on_done = [&](const hooks::JobInfo& info, const tasks::JobResult& result) {
        if (std::this_thread::get_id() != test_thread) ++wrong_thread;
        delivered.push_back(info.label + "=" + result.data_json);
    };
    auto with_data = [](std::shared_ptr<Gate> gate, std::string data) {
        return [gate, data](tasks::JobContext&) {
            gate->pass();
            tasks::JobResult result;
            result.data_json = data;
            return result;
        };
    };
    Result<hooks::JobId> a = jobs.submit(specOf("a"), with_data(gate_a, "1"), on_done);
    Result<hooks::JobId> b = jobs.submit(specOf("b"), with_data(gate_b, "2"), on_done);
    Result<hooks::JobId> c = jobs.submit(specOf("c"), with_data(gate_c, "3"), on_done);
    REQUIRE(a.ok());
    REQUIRE(b.ok());
    REQUIRE(c.ok());
    REQUIRE(gate_a->waitArrived(1));
    REQUIRE(gate_b->waitArrived(1));
    REQUIRE(gate_c->waitArrived(1));

    // Bez pump() se nic nedoruci, ani kdyz uloha davno skoncila. Stav je ale videt hned.
    gate_c->open();
    CHECK(waitUntil([&] { return stateOf(jobs, c.value()) == hooks::JobState::Succeeded; }));
    CHECK(delivered.empty());

    // Ulohy konci v poradi c, a, b - a v tom poradi je pump() doruci.
    gate_a->open();
    CHECK(waitUntil([&] { return stateOf(jobs, a.value()) == hooks::JobState::Succeeded; }));
    gate_b->open();
    CHECK(waitUntil([&] { return stateOf(jobs, b.value()) == hooks::JobState::Succeeded; }));

    CHECK(jobs.pump() == 3);
    CHECK(jobs.pump() == 0);                       // podruhe uz nic
    REQUIRE(delivered.size() == 3);
    CHECK(delivered[0] == "c=3");
    CHECK(delivered[1] == "a=1");
    CHECK(delivered[2] == "b=2");
    CHECK(wrong_thread == 0);
}

TEST_CASE("job manager: pump() s rozbehnutou zaseknutou ulohou neceka") {
    tasks::JobManager jobs(2);
    auto stuck = std::make_shared<Gate>();
    REQUIRE(jobs.submit(specOf("stuck"), gated(stuck)).ok());
    REQUIRE(stuck->waitArrived(1));

    const auto begin = std::chrono::steady_clock::now();
    int delivered = 0;
    std::vector<hooks::JobInfo> list;
    for (int frame = 0; frame < 100; ++frame) {    // sto "snimku" GUI
        delivered += jobs.pump();
        jobs.list(list);
        (void)jobs.lockOf("anything");
    }
    const auto elapsed = std::chrono::steady_clock::now() - begin;
    CHECK(delivered == 0);
    CHECK(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() < 1000);
    stuck->open();
    CHECK(pumpUntil(jobs, 1));
}

TEST_CASE("job manager: retez kroku - on_done poda dalsi ulohu") {
    tasks::JobManager jobs(2);
    std::vector<int> ran;
    std::mutex mutex;
    std::function<void(int)> submit_step = [&](int index) {
        auto fn = [&, index](tasks::JobContext&) {
            std::lock_guard<std::mutex> lock(mutex);
            ran.push_back(index);
            return tasks::JobResult{};
        };
        auto on_done = [&, index](const hooks::JobInfo&, const tasks::JobResult& result) {
            if (result.error.ok() && index < 3) submit_step(index + 1);
        };
        REQUIRE(jobs.submit(specOf("step " + std::to_string(index)), fn, on_done).ok());
    };
    submit_step(1);
    CHECK(pumpUntil(jobs, 3));
    REQUIRE(ran.size() == 3);
    CHECK(ran[0] == 1);
    CHECK(ran[2] == 3);
}

TEST_CASE("job manager: limit druhu - nejvys jedna uloha druhu 'nn' naraz, ostatni bezi") {
    tasks::JobManager jobs(4);
    jobs.setKindLimit("nn", 1);
    auto nn_gate = std::make_shared<Gate>();
    auto other_gate = std::make_shared<Gate>();
    tasks::JobSpec nn = specOf("nn 1");
    nn.kind = "nn";
    REQUIRE(jobs.submit(nn, gated(nn_gate)).ok());
    nn.label = "nn 2";
    Result<hooks::JobId> second = jobs.submit(nn, gated(nn_gate));
    REQUIRE(second.ok());
    REQUIRE(jobs.submit(specOf("other"), gated(other_gate)).ok());

    REQUIRE(nn_gate->waitArrived(1));
    REQUIRE(other_gate->waitArrived(1));           // jiny druh limit nebrzdi
    CHECK(stateOf(jobs, second.value()) == hooks::JobState::Queued);
    std::vector<hooks::JobInfo> list;
    jobs.list(list);
    CHECK(list[1].waiting_for == "limit of kind 'nn' reached");
    CHECK(nn_gate->arrived() == 1);

    nn_gate->open();
    other_gate->open();
    CHECK(pumpUntil(jobs, 3));
    CHECK(nn_gate->arrived() == 2);
}

TEST_CASE("job manager: spici uloha vraci vlakna do rozpoctu a pri probuzeni ceka na volne misto") {
    tasks::JobManager jobs(1);
    auto sleeper_idle = std::make_shared<Gate>();   // sluzba "spi"
    auto worker_gate = std::make_shared<Gate>();
    std::atomic<bool> sleeper_resumed{false};

    tasks::JobSpec service = specOf("sleeper");
    service.dedicated_thread = true;
    REQUIRE(jobs.submit(service, [&, sleeper_idle](tasks::JobContext& context) {
        context.idleBegin();
        sleeper_idle->pass();                      // spi, dokud test nerekne
        context.idleEnd();                         // ceka na volny rozpocet
        sleeper_resumed = true;
        return tasks::JobResult{};
    }).ok());
    REQUIRE(sleeper_idle->waitArrived(1));
    CHECK(jobs.usedThreads() == 0);                // spici sluzba nic nezabira

    // Pri stropu 1 se bezna uloha spusti, protoze sluzba spi.
    REQUIRE(jobs.submit(specOf("worker"), gated(worker_gate)).ok());
    REQUIRE(worker_gate->waitArrived(1));
    CHECK(jobs.usedThreads() == 1);

    // Sluzba se budi, ale rozpocet je plny: ceka, dokud uloha nedobehne.
    sleeper_idle->open();
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    CHECK_FALSE(sleeper_resumed.load());
    CHECK(jobs.usedThreads() == 1);

    worker_gate->open();
    CHECK(pumpUntil(jobs, 2));
    CHECK(sleeper_resumed.load());
    CHECK(jobs.peakThreads() == 1);                // strop nebyl prekrocen ani pri probuzeni
}

TEST_CASE("job manager: prubeh ulohy je videt v seznamu") {
    tasks::JobManager jobs(1);
    auto gate = std::make_shared<Gate>();
    Result<hooks::JobId> id = jobs.submit(specOf("export"), [gate](tasks::JobContext& context) {
        context.setTotal(10);
        context.setDone(3);
        context.step(2);
        context.setPhase("encode");
        context.setMessage("frame 5");
        context.setValue("bytes", 1024.0);
        context.setLogPath("/tmp/export.log");
        gate->pass();
        return tasks::JobResult{};
    });
    REQUIRE(id.ok());
    REQUIRE(gate->waitArrived(1));
    std::vector<hooks::JobInfo> list;
    jobs.list(list);
    REQUIRE(list.size() == 1);
    CHECK(list[0].id == id.value());
    CHECK(list[0].label == "export");
    CHECK(list[0].kind == "test");
    CHECK(list[0].state == hooks::JobState::Running);
    CHECK(list[0].progress.total == 10);
    CHECK(list[0].progress.done == 5);
    CHECK(list[0].progress.running);
    CHECK(std::string(list[0].progress.phase) == "encode");
    CHECK(std::string(list[0].progress.message) == "frame 5");
    CHECK(hooks::progressValue(list[0].progress, "bytes") == doctest::Approx(1024.0));
    CHECK(list[0].log_path == "/tmp/export.log");
    gate->open();
    CHECK(pumpUntil(jobs, 1));
}

TEST_CASE("job manager: ukonceni - zrusi vse, dalsi ulohy odmita, na may_abandon neceka dele nez limit") {
    auto stuck = std::make_shared<Gate>();          // prezije spravce (uloha ho drzi)
    auto finished = std::make_shared<std::atomic<bool>>(false);
    const auto begin = std::chrono::steady_clock::now();
    {
        tasks::JobManager jobs(2);
        jobs.setAbandonTimeoutMs(50);
        tasks::JobSpec midi = specOf("close midi port");
        midi.may_abandon = true;
        midi.cancellable = false;
        REQUIRE(jobs.submit(midi, [stuck, finished](tasks::JobContext&) {
            stuck->pass();                          // "zavreni portu trva"
            finished->store(true);
            return tasks::JobResult{};
        }).ok());
        REQUIRE(stuck->waitArrived(1));

        std::atomic<bool> cooperative_done{false};
        REQUIRE(jobs.submit(specOf("cooperative"), [&](tasks::JobContext& context) {
            while (!context.cancelled()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            cooperative_done = true;
            return tasks::cancelledResult();
        }).ok());

        jobs.requestShutdown();
        CHECK(jobs.submit(specOf("late"), [](tasks::JobContext&) { return tasks::JobResult{}; }).error().code ==
              ErrorCode::Cancelled);
        CHECK(waitUntil([&] { return cooperative_done.load(); }));   // kooperativni uloha skoncila
        CHECK_FALSE(jobs.waitShutdown(30));         // zaseknuta uloha porad bezi
    }   // destruktor: na may_abandon ceka nejvys 50 ms
    const auto elapsed = std::chrono::steady_clock::now() - begin;
    CHECK(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() < 10000);
    CHECK_FALSE(finished->load());

    // Opustena uloha smi dobehnout i po zaniku spravce (drzi si sdileny stav).
    stuck->open();
    CHECK(waitUntil([&] { return finished->load(); }));
    std::this_thread::sleep_for(std::chrono::milliseconds(20));   // vlakno ulohy dobehne pred koncem testu
}

TEST_CASE("job manager: soubezne podavani a ruseni z vice vlaken (TSan)") {
    tasks::JobManager jobs(3);
    std::atomic<int> executed{0};
    std::atomic<int> delivered{0};
    std::atomic<int> submitted{0};
    std::vector<std::thread> producers;
    for (int t = 0; t < 3; ++t) {
        producers.emplace_back([&, t] {
            for (int i = 0; i < 40; ++i) {
                tasks::JobSpec spec = specOf("p" + std::to_string(t));
                if (i % 5 == 0) spec.locks = {"shared.data"};
                if (i % 7 == 0) spec.replace_key = "latest-" + std::to_string(t);
                Result<hooks::JobId> id = jobs.submit(spec, [&](tasks::JobContext& context) {
                    context.step();
                    executed.fetch_add(1);
                    return tasks::JobResult{};
                }, [&](const hooks::JobInfo&, const tasks::JobResult&) { delivered.fetch_add(1); });
                if (id.ok()) {
                    submitted.fetch_add(1);
                    if (i % 9 == 0) jobs.cancel(id.value());
                }
            }
        });
    }
    // "GUI" mezitim pumpuje a cte seznam.
    std::vector<hooks::JobInfo> list;
    CHECK(waitUntil([&] {
        jobs.pump();
        jobs.list(list);
        (void)jobs.lockOf("shared.data");
        return submitted.load() == 120 && delivered.load() == 120;
    }));
    for (std::thread& producer : producers) producer.join();
    CHECK(delivered.load() == 120);                // kazda uloha dorucena prave jednou
    CHECK(executed.load() <= 120);
    CHECK(jobs.peakThreads() <= 3);
    CHECK(jobs.idle());
}
