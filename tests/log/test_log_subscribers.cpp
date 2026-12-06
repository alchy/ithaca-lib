// @component log-tests
// @purpose   Test odberatelu loggeru: id a odhlaseni, vnorene logovani, zakazana volani z odberatele.
// @depends   log
#include <doctest.h>

#include <ithaca/log/log.h>

#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;

namespace {

template <typename Condition>
bool waitUntil(Condition condition, int timeout_ms = 5000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (!condition()) {
        if (std::chrono::steady_clock::now() > deadline) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

}  // namespace

TEST_CASE("odberatel dostane kazdy zaznam, ktery prosel filtrem urovne") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Debug);

    int count = 0;
    log::LogEntry last;
    const log::Logger::SubscriberId id = lg.addSubscriber([&](const log::LogEntry& e) {
        ++count;
        last = e;
    });
    CHECK(id != 0u);

    lg.log("test", log::Severity::Info, "hello");
    lg.log("test", log::Severity::Warning, "world %d", 42);
    CHECK(count == 2);
    CHECK(last.message == "world 42");
    CHECK(last.sev == log::Severity::Warning);
    CHECK(last.topic == "test");
    CHECK(last.timestamp_us > 0);

    lg.setMinSeverity(log::Severity::Error);
    lg.log("test", log::Severity::Info, "pod urovni");   // odberateli se nedoruci
    CHECK(count == 2);

    lg.clearSubscribers();
    lg.log("test", log::Severity::Fatal, "ignored");
    CHECK(count == 2);
}

TEST_CASE("addSubscriber vraci ruzna id a removeSubscriber odhlasi jen jednoho") {
    log::Logger lg;
    lg.setConsole(false);
    int first_count = 0;
    int second_count = 0;
    const log::Logger::SubscriberId first = lg.addSubscriber([&](const log::LogEntry&) { ++first_count; });
    const log::Logger::SubscriberId second = lg.addSubscriber([&](const log::LogEntry&) { ++second_count; });
    CHECK(first != 0u);
    CHECK(second != 0u);
    CHECK(first != second);

    lg.log("t", log::Severity::Info, "a");
    CHECK(first_count == 1);
    CHECK(second_count == 1);

    CHECK(lg.removeSubscriber(first));
    lg.log("t", log::Severity::Info, "b");
    CHECK(first_count == 1);
    CHECK(second_count == 2);

    CHECK_FALSE(lg.removeSubscriber(first));    // uz odhlaseny
    CHECK_FALSE(lg.removeSubscriber(0));        // neplatne id
    CHECK_FALSE(lg.removeSubscriber(9999));     // nezname id
    CHECK(lg.addSubscriber(log::Logger::Subscriber()) == 0u);   // prazdna funkce se odmitne
}

TEST_CASE("odberatel, ktery sam loguje, nezpusobi deadlock ani smycku") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Debug);
    std::vector<std::string> got;
    lg.addSubscriber([&](const log::LogEntry& e) {
        got.push_back(e.message);
        lg.log("nested", log::Severity::Info, "z odberatele: %s", e.message.c_str());   // drive deadlock
        lg.logRT("nested", log::Severity::Info, "rt z odberatele");                      // RT cesta je povolena
    });

    lg.log("outer", log::Severity::Info, "prvni");
    lg.log("outer", log::Severity::Info, "druhy");
    // Vnorene zaznamy se odberatelum nedorucily, jen spocitaly.
    CHECK(got == std::vector<std::string>{"prvni", "druhy"});
    CHECK(lg.nestedSuppressedCount() == 2u);

    // Vnorene zaznamy presto existuji: jsou videt v evidenci kanalu (cerna skrinka).
    const std::vector<std::string> channels = lg.channels();
    CHECK(channels == std::vector<std::string>{"outer", "nested"});

    // RT zaznamy zapsane z odberatele se doruci normalne pri dalsim vyprazdneni fronty
    // (to uz bezi mimo odberatele); jejich vnorene zaznamy se zase jen spocitaji.
    got.clear();
    CHECK(lg.flushRtNow() == 2);
    CHECK(got == std::vector<std::string>{"rt z odberatele", "rt z odberatele"});
    CHECK(lg.nestedSuppressedCount() == 4u);
    lg.clearSubscribers();
    lg.flushRtNow();
}

TEST_CASE("ridici volani z odberatele logger odmitne (nic neudela, nezasekne se)") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Debug);
    lg.logRT("rt", log::Severity::Info, "ceka ve fronte");

    int calls = 0;
    log::Logger::SubscriberId added_inside = 123;
    bool removed_inside = true;
    int flushed_inside = -1;
    log::Logger::SubscriberId own_id = 0;
    own_id = lg.addSubscriber([&](const log::LogEntry&) {
        ++calls;
        if (calls > 1) return;
        added_inside = lg.addSubscriber([](const log::LogEntry&) {});
        removed_inside = lg.removeSubscriber(own_id);
        flushed_inside = lg.flushRtNow();
        lg.clearSubscribers();
        lg.startRtFlush(1);
        lg.stopRtFlush();
    });

    lg.log("t", log::Severity::Info, "spoustec");
    CHECK(calls == 1);
    CHECK(added_inside == 0u);
    CHECK_FALSE(removed_inside);
    CHECK(flushed_inside == 0);
    CHECK_FALSE(lg.rtFlushRunning());

    // Odberatel je stale prihlaseny a fronta nedotcena.
    CHECK(lg.flushRtNow() == 1);
    CHECK(calls == 2);
    CHECK(lg.removeSubscriber(own_id));
}

TEST_CASE("po removeSubscriber uz odberatel nebezi, ani kdyz zaznamy dorucuje flush vlakno") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Debug);
    lg.startRtFlush(1);

    for (int round = 0; round < 20; ++round) {
        // Objekt, ktery po odhlaseni "znicime": odberatel ho po removeSubscriber nesmi pouzit.
        std::atomic<bool> alive{true};
        std::atomic<int> used_after_destroy{0};
        std::atomic<int> delivered{0};
        const log::Logger::SubscriberId id = lg.addSubscriber([&](const log::LogEntry&) {
            if (!alive.load()) used_after_destroy.fetch_add(1);
            delivered.fetch_add(1);
        });
        for (int i = 0; i < 50; ++i) lg.logRT("rt", log::Severity::Info, "kolo %d zprava %d", round, i);
        CHECK(waitUntil([&] { return delivered.load() > 0; }));
        CHECK(lg.removeSubscriber(id));
        alive.store(false);
        const int delivered_at_remove = delivered.load();
        for (int i = 0; i < 50; ++i) lg.logRT("rt", log::Severity::Info, "po odhlaseni %d", i);
        lg.flushRtNow();
        CHECK(used_after_destroy.load() == 0);
        CHECK(delivered.load() == delivered_at_remove);
    }
    lg.stopRtFlush();
}

TEST_CASE("odberatele smi prihlasovat a odhlasovat jina vlakna behem logovani") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Debug);
    std::atomic<bool> stop{false};
    std::atomic<int> delivered{0};

    std::thread writer([&] {
        while (!stop.load()) lg.log("w", log::Severity::Info, "zprava");
    });
    std::thread churn([&] {
        for (int i = 0; i < 300; ++i) {
            const log::Logger::SubscriberId id = lg.addSubscriber([&](const log::LogEntry&) { delivered.fetch_add(1); });
            std::this_thread::yield();
            lg.removeSubscriber(id);
        }
    });
    churn.join();
    stop.store(true);
    writer.join();
    CHECK(delivered.load() >= 0);   // jde o to, ze se nic nezaseklo a TSan nehlasi zavod
}
