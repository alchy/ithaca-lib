// @component log-tests
// @purpose   Test kruhoveho bufferu logu (LogRing) a jeho pripojeni k loggeru.
// @depends   log
//
// Prevzato z ithaca-legacy (tests/test_log_subscriber.cpp; tam gui::LogRingBuffer).
#include <doctest.h>

#include <ithaca/log/log.h>
#include <ithaca/log/log_ring.h>

#include <memory>
#include <string>
#include <vector>

using namespace ithaca;

TEST_CASE("LogRing: push a snapshot pod kapacitou") {
    log::LogRing ring;
    CHECK(ring.capacity() == 256);
    ring.push({1, "t", log::Severity::Info, "msg1"});
    ring.push({2, "t", log::Severity::Info, "msg2"});
    ring.push({3, "t", log::Severity::Info, "msg3"});

    log::LogEntry out[10];
    const int n = ring.snapshot(out, 10);
    CHECK(n == 3);
    CHECK(out[0].timestamp_us == 1);
    CHECK(out[1].timestamp_us == 2);
    CHECK(out[2].timestamp_us == 3);
    CHECK(out[2].message == "msg3");

    const std::vector<log::LogEntry> all = ring.snapshot();
    REQUIRE(all.size() == 3u);
    CHECK(all[0].message == "msg1");
    CHECK(all[2].message == "msg3");
}

TEST_CASE("LogRing: po zaplneni prepisuje nejstarsi") {
    log::LogRing ring(256);
    const int capacity = ring.capacity();
    const int extra = 10;
    for (int i = 0; i < capacity + extra; ++i) {
        ring.push({static_cast<long long>(i), "t", log::Severity::Info, "x"});
    }
    CHECK(ring.size() == capacity);
    std::vector<log::LogEntry> out(static_cast<size_t>(capacity));
    const int n = ring.snapshot(out.data(), capacity);
    CHECK(n == capacity);
    CHECK(out[0].timestamp_us == extra);   // nejstarsi, ktery zustal
    CHECK(out[static_cast<size_t>(n - 1)].timestamp_us == capacity + extra - 1);

    const std::vector<log::LogEntry> all = ring.snapshot();
    REQUIRE(all.size() == static_cast<size_t>(capacity));
    CHECK(all.front().timestamp_us == extra);
    CHECK(all.back().timestamp_us == capacity + extra - 1);
}

TEST_CASE("LogRing: snapshot s mensim max_count vraci jen nejnovejsi zaznamy") {
    log::LogRing ring;
    for (int i = 0; i < 50; ++i) ring.push({static_cast<long long>(i), "t", log::Severity::Info, "x"});
    log::LogEntry out[5];
    const int n = ring.snapshot(out, 5);
    CHECK(n == 5);
    CHECK(out[0].timestamp_us == 45);
    CHECK(out[4].timestamp_us == 49);
}

TEST_CASE("LogRing: snapshot s max_count 0 nebo bez vystupu nic nedela") {
    log::LogRing ring;
    ring.push({1, "t", log::Severity::Info, "x"});
    log::LogEntry out[1];
    CHECK(ring.snapshot(out, 0) == 0);
    CHECK(ring.snapshot(nullptr, 5) == 0);
}

TEST_CASE("LogRing: clear nuluje velikost") {
    log::LogRing ring;
    ring.push({1, "t", log::Severity::Info, "x"});
    ring.push({2, "t", log::Severity::Info, "y"});
    CHECK(ring.size() == 2);
    ring.clear();
    CHECK(ring.size() == 0);
    log::LogEntry out[2];
    CHECK(ring.snapshot(out, 2) == 0);
    CHECK(ring.snapshot().empty());
}

TEST_CASE("LogRing: mala kapacita (i neplatna se opravi na 1)") {
    log::LogRing tiny(0);
    CHECK(tiny.capacity() == 1);
    tiny.push({1, "t", log::Severity::Info, "a"});
    tiny.push({2, "t", log::Severity::Info, "b"});
    const std::vector<log::LogEntry> all = tiny.snapshot();
    REQUIRE(all.size() == 1u);
    CHECK(all[0].message == "b");
}

TEST_CASE("LogRing pripojeny k loggeru sbira bezne i RT zaznamy") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Debug);

    log::LogRing ring(16);
    REQUIRE(ring.attach(lg));
    lg.log("comp", log::Severity::Info, "first");
    lg.log("comp", log::Severity::Error, "second %d", 2);
    lg.logRT("rt", log::Severity::Warning, "third");
    lg.flushRtNow();

    const std::vector<log::LogEntry> lines = ring.snapshot();
    REQUIRE(lines.size() == 3u);
    CHECK(lines[0].message == "first");
    CHECK(lines[1].message == "second 2");
    CHECK(lines[1].sev == log::Severity::Error);
    CHECK(lines[1].topic == "comp");
    CHECK(lines[2].message == "third");
    CHECK(lines[2].topic == "rt");
    CHECK(lines[2].timestamp_us > 0);

    ring.detach();
    lg.log("comp", log::Severity::Info, "ignored");   // po odpojeni uz nic neprijde
    CHECK(ring.size() == 3);
    ring.detach();                                      // opakovane odpojeni nevadi
}

TEST_CASE("LogRing se v destruktoru sam odhlasi; logger pak loguje bezpecne dal") {
    log::Logger lg;
    lg.setConsole(false);
    {
        log::LogRing ring(4);
        REQUIRE(ring.attach(lg));
        lg.log("comp", log::Severity::Info, "a");
        CHECK(ring.size() == 1);
    }
    lg.log("comp", log::Severity::Info, "b");   // odberatel uz neexistuje; nesmi spadnout
    CHECK(true);
}

TEST_CASE("LogRing: nove pripojeni nahradi predchozi") {
    log::Logger first;
    log::Logger second;
    first.setConsole(false);
    second.setConsole(false);
    log::LogRing ring(8);
    REQUIRE(ring.attach(first));
    REQUIRE(ring.attach(second));
    first.log("a", log::Severity::Info, "from first");
    second.log("b", log::Severity::Info, "from second");
    const std::vector<log::LogEntry> lines = ring.snapshot();
    REQUIRE(lines.size() == 1u);
    CHECK(lines[0].message == "from second");
}
