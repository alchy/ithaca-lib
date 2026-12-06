// @component tasks-tests
// @purpose   Test sluzby: zivotni cyklus, zmena parametru za behu, pauza, snimky s verzi, tik, chyby, Mailbox a Published.
// @depends   tasks, core, hooks
#include <doctest.h>

#include "tasks_test_util.h"

#include <ithaca/core/result.h>
#include <ithaca/hooks/service.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/tasks/mailbox.h>
#include <ithaca/tasks/published.h>
#include <ithaca/tasks/service.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;
using test_support::waitUntil;

namespace {

// Stav a prikaz falesne sluzby s pocitadlem.
struct CounterState {
    int64_t value = 0;       // soucet vsech kroku
    int     increment = 1;   // parametr, ktery se meni za behu
};

struct CounterCommand {
    enum class Type { SetIncrement, Fail } type = Type::SetIncrement;
    int increment = 1;
};

// Sluzba, ktera v kazdem kroku pricte `increment` a vyda novy snimek. S `limit` > 0 po dosazeni
// limitu ceka (Wait), dokud neprijde prikaz.
class CounterService : public tasks::Service<CounterState, CounterCommand> {
public:
    CounterService(tasks::JobManager& jobs, int64_t limit = 0, int tick_interval_ms = 0)
        : Service(jobs, options(tick_interval_ms)), limit_(limit) {}
    ~CounterService() override { stopAndWait(); }   // POVINNE: smycka vola nase virtualni metody

    std::atomic<int>  ticks{0};
    std::atomic<int>  starts{0};
    std::atomic<int>  stops{0};
    std::atomic<bool> fail_on_start{false};
    std::vector<uint64_t> seen_numbers;             // cte se az po zastaveni sluzby

protected:
    Status onStart(tasks::JobContext&) override {
        ++starts;
        if (fail_on_start) return makeError(ErrorCode::NotFound, "input is missing");
        return okStatus();
    }
    void onCommand(const CounterCommand& command) override {
        seen_numbers.push_back(takenCommand());       // uvnitr onCommand: cislo prave zpracovavaneho prikazu
        if (command.type == CounterCommand::Type::Fail) fail_next_ = true;
        else increment_ = command.increment;
        limit_reached_ = false;                     // novy parametr = je zase co pocitat
    }
    tasks::StepResult step(tasks::JobContext& context) override {
        if (fail_next_) {
            setError("step exploded");
            return tasks::StepResult::Failed;
        }
        if (limit_ > 0 && limit_reached_) return tasks::StepResult::Wait;
        value_ += increment_;
        context.step();
        auto state = std::make_shared<CounterState>();
        state->value = value_;
        state->increment = increment_;
        publish(std::move(state));
        if (limit_ > 0 && value_ >= limit_) {
            limit_reached_ = true;
            limit_ += 1000;                         // dalsi davka po dalsim prikazu
            return tasks::StepResult::Wait;
        }
        std::this_thread::sleep_for(std::chrono::microseconds(200));
        return tasks::StepResult::Continue;
    }
    void onStop() override { ++stops; }
    void onTick() override { ++ticks; }

private:
    static tasks::ServiceOptions options(int tick_interval_ms) {
        tasks::ServiceOptions options;
        options.label = "counter";
        options.tick_interval_ms = tick_interval_ms;
        return options;
    }

    int64_t value_ = 0;
    int     increment_ = 1;
    int64_t limit_ = 0;
    bool    limit_reached_ = false;
    bool    fail_next_ = false;
};

}  // namespace

TEST_CASE("mailbox: poradova cisla, vyber v poradi, cekani") {
    tasks::Mailbox<std::string> mailbox;
    std::vector<std::string> out;
    uint64_t last = 99;
    CHECK_FALSE(mailbox.take(out, last));
    CHECK(last == 99);
    CHECK_FALSE(mailbox.pending());
    CHECK_FALSE(mailbox.waitFor(1));

    CHECK(mailbox.post("a") == 1);
    CHECK(mailbox.post("b") == 2);
    CHECK(mailbox.pending());
    CHECK(mailbox.lastPosted() == 2);
    CHECK(mailbox.take(out, last));
    CHECK(last == 2);
    REQUIRE(out.size() == 2);
    CHECK(out[0] == "a");
    CHECK(out[1] == "b");

    // Cekani se probudi prikazem z jineho vlakna.
    std::thread sender([&] { mailbox.post("c"); });
    CHECK(mailbox.waitFor(20000));
    sender.join();
    out.clear();
    CHECK(mailbox.take(out, last));
    CHECK(last == 3);
}

TEST_CASE("published: verze roste, ctenar dostava nemenny snimek") {
    tasks::Published<std::vector<int>> published;
    CHECK(published.version() == 0);
    CHECK(published.latest() == nullptr);
    CHECK(published.publish(std::make_shared<std::vector<int>>(std::vector<int>{1, 2})) == 1);
    std::shared_ptr<const std::vector<int>> first = published.latest();
    CHECK(published.publish(std::make_shared<std::vector<int>>(std::vector<int>{3})) == 2);
    uint64_t version = 0;
    std::shared_ptr<const std::vector<int>> second = published.latest(version);
    CHECK(version == 2);
    REQUIRE(first);
    REQUIRE(second);
    CHECK(first->size() == 2);                      // stary snimek ctenari nikdo nezmenil
    CHECK(second->size() == 1);
}

TEST_CASE("service: start, iterace, zmena parametru za behu bez restartu, stop") {
    tasks::JobManager jobs(2);
    CounterService service(jobs);
    hooks::IServiceControl& control = service;

    CHECK(control.status().phase == hooks::ServicePhase::Stopped);
    CHECK(service.latest() == nullptr);
    REQUIRE(control.start().ok());
    CHECK(control.start().code == ErrorCode::Busy);          // uz bezi

    CHECK(waitUntil([&] { return service.version() >= 20; }));
    CHECK(control.status().phase == hooks::ServicePhase::Running);
    CHECK(control.status().applied_command == 0);
    CHECK(service.latest()->increment == 1);

    // Sluzba je videt v seznamu uloh jako bezna uloha bez zamku.
    std::vector<hooks::JobInfo> list;
    jobs.list(list);
    REQUIRE(list.size() == 1);
    CHECK(list[0].label == "counter");
    CHECK(list[0].kind == "service");
    CHECK(list[0].locks.empty());
    CHECK(list[0].id == service.jobId());

    // Zmena parametru ZA BEHU: zadny restart, verze roste dal, snimek ohlasi cislo prikazu.
    const uint64_t starts_before = service.starts.load();
    const uint64_t number = service.post({CounterCommand::Type::SetIncrement, 100});
    CHECK(number == 1);
    CHECK(waitUntil([&] { return control.status().applied_command == number; }));
    CHECK(waitUntil([&] { return service.latest()->increment == 100; }));
    CHECK(service.starts.load() == starts_before);

    control.stop();
    CHECK(waitUntil([&] { return control.status().phase == hooks::ServicePhase::Stopped; }));
    CHECK(service.stops.load() == 1);
    CHECK(control.status().error.empty());
    CHECK(jobs.pump() >= 0);
}

TEST_CASE("service: pauza - verze neroste, prikaz behem pauzy se uplatni po resume") {
    tasks::JobManager jobs(2);
    CounterService service(jobs);
    REQUIRE(service.start().ok());
    CHECK(waitUntil([&] { return service.version() >= 5; }));

    service.pause();
    CHECK(service.status().paused);
    // Pozastavena sluzba spi a vraci vlakna do rozpoctu; rozpracovany krok mezitim dobehl.
    REQUIRE(waitUntil([&] { return jobs.usedThreads() == 0; }));
    const uint64_t paused_version = service.version();
    const uint64_t paused_iteration = service.status().iteration;

    // Prikaz behem pauzy: sluzba ho prijme, ale stav se zmeni az po resume.
    const uint64_t number = service.post({CounterCommand::Type::SetIncrement, 7});
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    CHECK(service.version() == paused_version);
    CHECK(service.status().iteration == paused_iteration);
    CHECK(service.status().applied_command < number);
    CHECK(service.status().phase != hooks::ServicePhase::Stopped);   // pauza neni zastaveni

    service.resume();
    CHECK_FALSE(service.status().paused);
    CHECK(waitUntil([&] { return service.status().applied_command == number; }));
    CHECK(service.version() > paused_version);
    CHECK(service.latest()->increment == 7);
    CHECK(service.stopAndWait(20000));
}

TEST_CASE("service: Wait - spi do prikazu, nezabira vlakno, tik bezi dal") {
    tasks::JobManager jobs(1);
    CounterService service(jobs, 5, 5);            // po hodnote 5 ceka; tik po 5 ms
    REQUIRE(service.start().ok());
    CHECK(waitUntil([&] { return service.status().phase == hooks::ServicePhase::Waiting; }));
    CHECK(service.latest()->value == 5);
    CHECK(waitUntil([&] { return jobs.usedThreads() == 0; }));

    // Behem cekani se krok nevola (jen tik), takze iterace ani verze nerostou.
    const uint64_t iteration = service.status().iteration;
    const uint64_t version = service.version();
    const int ticks_before = service.ticks.load();
    CHECK(waitUntil([&] { return service.ticks.load() >= ticks_before + 3; }));
    CHECK(service.status().iteration == iteration);
    CHECK(service.version() == version);

    // Pri stropu 1 smi vedle spici sluzby bezet uloha.
    std::atomic<bool> job_ran{false};
    REQUIRE(jobs.submit({}, [&](tasks::JobContext&) {
        job_ran = true;
        return tasks::JobResult{};
    }).ok());
    CHECK(waitUntil([&] { return job_ran.load(); }));

    // Prikaz sluzbu probudi a ta pocita dal.
    service.post({CounterCommand::Type::SetIncrement, 1000});
    CHECK(waitUntil([&] { return service.latest()->value >= 1005; }));
    CHECK(service.stopAndWait(20000));
    CHECK(jobs.peakThreads() == 1);
}

TEST_CASE("service: latest() z jinych vlaken za behu (TSan)") {
    tasks::JobManager jobs(2);
    CounterService service(jobs);
    REQUIRE(service.start().ok());
    std::atomic<bool> stop_readers{false};
    std::atomic<int> bad{0};
    std::vector<std::thread> readers;
    for (int t = 0; t < 3; ++t) {
        readers.emplace_back([&] {
            int64_t last_value = 0;
            uint64_t last_version = 0;
            while (!stop_readers) {
                const uint64_t version = service.version();
                std::shared_ptr<const CounterState> state = service.latest();
                if (version < last_version) ++bad;               // verze nikdy neklesa
                if (state && state->value < last_value) ++bad;   // snimky jdou za sebou
                if (state) last_value = state->value;
                last_version = version;
                (void)service.status();
            }
        });
    }
    for (int i = 0; i < 50; ++i) service.post({CounterCommand::Type::SetIncrement, i + 1});
    CHECK(waitUntil([&] { return service.status().applied_command == 50; }));
    stop_readers = true;
    for (std::thread& reader : readers) reader.join();
    CHECK(bad.load() == 0);
    CHECK(service.stopAndWait(20000));
}

TEST_CASE("service: chyba pri startu a chyba kroku = Failed s textem; po chybe jde spustit znovu") {
    tasks::JobManager jobs(2);
    CounterService service(jobs);

    service.fail_on_start = true;
    REQUIRE(service.start().ok());                  // start je jen zadost; chyba prijde ve stavu
    CHECK(waitUntil([&] { return service.status().phase == hooks::ServicePhase::Failed; }));
    CHECK(service.status().error == "NotFound: input is missing");
    CHECK(service.stops.load() == 0);               // onStop se po neuspesnem onStart nevola

    // Sluzba, ktera selhala, je v seznamu uloh jako Failed.
    CHECK(waitUntil([&] { jobs.pump(); std::vector<hooks::JobInfo> list; jobs.list(list);
                          return list.size() == 1 && list[0].state == hooks::JobState::Failed; }));

    service.fail_on_start = false;
    REQUIRE(service.start().ok());
    CHECK(waitUntil([&] { return service.version() >= 3; }));
    CHECK(service.status().error.empty());

    service.post({CounterCommand::Type::Fail, 0});
    CHECK(waitUntil([&] { return service.status().phase == hooks::ServicePhase::Failed; }));
    CHECK(service.status().error == "step exploded");
    CHECK(service.stops.load() == 1);
    CHECK(service.latest() != nullptr);             // posledni snimek zustava k dispozici
}

TEST_CASE("service: zruseni ulohy sluzby ze seznamu uloh a ukonceni spravce smycku zastavi") {
    tasks::JobManager jobs(2);
    CounterService service(jobs, 5);                // dobehne do Wait a spi
    REQUIRE(service.start().ok());
    CHECK(waitUntil([&] { return service.status().phase == hooks::ServicePhase::Waiting; }));

    jobs.cancel(service.jobId());                   // jako tlacitko Zrusit v seznamu uloh
    CHECK(waitUntil([&] { return service.status().phase == hooks::ServicePhase::Stopped; }));
    CHECK(service.stops.load() == 1);

    REQUIRE(service.start().ok());
    CHECK(waitUntil([&] { return service.status().phase == hooks::ServicePhase::Waiting; }));
    jobs.requestShutdown();
    CHECK(jobs.waitShutdown(20000));
    CHECK(service.status().phase == hooks::ServicePhase::Stopped);
    CHECK(service.start().code == ErrorCode::Cancelled);     // spravce uz ulohy neprijima
    CHECK(service.status().phase == hooks::ServicePhase::Stopped);
}

TEST_CASE("service: stop hned po startu a opakovany start/stop") {
    tasks::JobManager jobs(1);
    CounterService service(jobs);
    for (int round = 0; round < 30; ++round) {
        REQUIRE(service.start().ok());
        if (round % 2 == 0) CHECK(waitUntil([&] { return service.version() > 0; }));
        CHECK(service.stopAndWait(20000));
        CHECK(service.status().phase == hooks::ServicePhase::Stopped);
    }
    service.stop();                                 // stop zastavene sluzby nic nedela
    CHECK(waitUntil([&] { jobs.pump(); return jobs.idle(); }));
}

TEST_CASE("service: onCommand zna cislo prave zpracovavaneho prikazu, i kdyz jich prijde vic naraz") {
    tasks::JobManager jobs(1);
    CounterService service(jobs, 5);
    // Tri prikazy pred startem: pockaji ve schrance a smycka je vybere najednou.
    CHECK(service.post({CounterCommand::Type::SetIncrement, 1}) == 1);
    CHECK(service.post({CounterCommand::Type::SetIncrement, 2}) == 2);
    CHECK(service.post({CounterCommand::Type::SetIncrement, 3}) == 3);
    REQUIRE(service.start().ok());
    CHECK(waitUntil([&] { return service.status().applied_command == 3; }));
    const uint64_t fourth = service.post({CounterCommand::Type::SetIncrement, 4});
    CHECK(waitUntil([&] { return service.status().applied_command == fourth; }));
    CHECK(service.stopAndWait(20000));
    CHECK(service.seen_numbers == std::vector<uint64_t>{1, 2, 3, 4});
}
