// @component log-tests
// @purpose   Vicevlaknovy test RT fronty loggeru: vice zapisovatelu, zadna ztrata ani poskozeni zaznamu.
// @depends   log
//
// Co se overuje:
//   - doruceno + zahozeno == odeslano (zadny zaznam nezmizi bez zapocitani, zadny se nezdvoji),
//   - obsah kazdeho zaznamu je neporuseny (zadne michani dvou zapisovatelu v jednom zaznamu),
//   - poradi zaznamu JEDNOHO vlakna zustava zachovane,
//   - frontu smi soucasne vyprazdnovat flush vlakno i rucni flushRtNow().
// Kazdy test bezi nejvys se tremi vlakny (zapisovatele + flush vlakno, pripadne hlavni vlakno).
#include <doctest.h>

#include <ithaca/log/log.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;

namespace {

constexpr int kWriters = 2;

// Zprava nese cislo zapisovatele, poradove cislo a kontrolni hodnotu; vypln ji prodluzuje,
// aby se pripadne michani dvou zapisu projevilo.
int checkValue(int writer, int sequence) { return sequence * 7 + writer * 13 + 5; }

void writeRecord(log::Logger& logger, int writer, int sequence) {
    logger.logRT(writer == 0 ? "writer.a" : "writer.b", log::Severity::Info,
                 "writer=%d seq=%d check=%d pad=abcdefghijklmnopqrstuvwxyz0123456789", writer, sequence,
                 checkValue(writer, sequence));
}

// Sbira dorucene zaznamy a hned je kontroluje. Odberatele vola logger pod svym zamkem,
// takze se volani neprekryvaji; cteni z testu az po zastaveni vsech vlaken.
struct Collector {
    std::atomic<int> delivered_total{0};
    std::atomic<int> delivered_by_writer[kWriters];
    int last_sequence[kWriters];
    int corrupted = 0;
    int out_of_order = 0;
    int duplicated = 0;

    Collector() {
        for (int w = 0; w < kWriters; ++w) {
            delivered_by_writer[w].store(0);
            last_sequence[w] = -1;
        }
    }

    void onEntry(const log::LogEntry& entry) {
        int writer = -1;
        int sequence = -1;
        int check = -1;
        const int parsed = std::sscanf(entry.message.c_str(), "writer=%d seq=%d check=%d", &writer, &sequence, &check);
        bool intact = (parsed == 3) && writer >= 0 && writer < kWriters && sequence >= 0;
        if (intact) {
            // Cely text musi presne odpovidat tomu, co zapisovatel poslal.
            char expected[160];
            std::snprintf(expected, sizeof(expected), "writer=%d seq=%d check=%d pad=abcdefghijklmnopqrstuvwxyz0123456789",
                          writer, sequence, checkValue(writer, sequence));
            intact = (entry.message == expected) && (entry.topic == (writer == 0 ? "writer.a" : "writer.b")) &&
                     (entry.sev == log::Severity::Info) && (entry.timestamp_us > 0);
        }
        if (!intact) {
            ++corrupted;
            return;
        }
        if (sequence == last_sequence[writer]) ++duplicated;
        if (sequence < last_sequence[writer]) ++out_of_order;
        last_sequence[writer] = sequence;
        delivered_by_writer[writer].fetch_add(1);
        delivered_total.fetch_add(1);
    }
};

template <typename Condition>
bool waitUntil(Condition condition, int timeout_ms = 20000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (!condition()) {
        if (std::chrono::steady_clock::now() > deadline) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

// Spolecne overeni po zatezovem testu: nic nezmizelo bez zapocitani, nic se neposkodilo.
void checkFlood(const log::Logger& logger, const Collector& collector, uint64_t sent) {
    const uint64_t delivered = static_cast<uint64_t>(collector.delivered_total.load());
    CHECK(delivered + logger.rtDroppedCount() == sent);
    CHECK(delivered > 0u);
    CHECK(collector.corrupted == 0);
    CHECK(collector.out_of_order == 0);
    CHECK(collector.duplicated == 0);
    MESSAGE("odeslano " << sent << ", doruceno " << delivered << ", zahozeno (plna fronta) " << logger.rtDroppedCount());
}

}  // namespace

TEST_CASE("RT fronta: dva zapisovatele naplno, cte flush vlakno") {
    log::Logger logger;
    logger.setConsole(false);
    logger.setMinSeverity(log::Severity::Debug);
    Collector collector;
    logger.addSubscriber([&](const log::LogEntry& entry) { collector.onEntry(entry); });
    logger.startRtFlush(1);

    // Tri vlakna: dva zapisovatele + flush vlakno; hlavni vlakno jen ceka.
    const int per_writer = 20000;
    std::vector<std::thread> writers;
    for (int w = 0; w < kWriters; ++w) {
        writers.emplace_back([&, w] {
            for (int i = 0; i < per_writer; ++i) writeRecord(logger, w, i);
        });
    }
    for (std::thread& writer : writers) writer.join();
    logger.stopRtFlush();   // posledni vyprazdneni
    CHECK(logger.flushRtNow() == 0);
    logger.clearSubscribers();
    checkFlood(logger, collector, static_cast<uint64_t>(kWriters) * static_cast<uint64_t>(per_writer));
}

TEST_CASE("RT fronta: flushRtNow soubezne s flush vlaknem (ctenar je serializovany zamkem)") {
    log::Logger logger;
    logger.setConsole(false);
    logger.setMinSeverity(log::Severity::Debug);
    Collector collector;
    logger.addSubscriber([&](const log::LogEntry& entry) { collector.onEntry(entry); });
    logger.startRtFlush(1);

    // Tri vlakna: jeden zapisovatel + flush vlakno + hlavni vlakno, ktere frontu vyprazdnuje rucne.
    const int total = 40000;
    std::atomic<bool> writer_done{false};
    std::thread writer([&] {
        for (int i = 0; i < total; ++i) writeRecord(logger, 0, i);
        writer_done.store(true);
    });
    // do-while: na jednom jadre muze zapisovatel dobehnout driv, nez hlavni vlakno poprve
    // dostane cas - rucni vyprazdneni pak probehne aspon jednou (soubezne s flush vlaknem).
    int manual_flushes = 0;
    do {
        logger.flushRtNow();
        ++manual_flushes;
    } while (!writer_done.load());
    writer.join();
    logger.stopRtFlush();
    CHECK(logger.flushRtNow() == 0);
    logger.clearSubscribers();
    CHECK(manual_flushes > 0);
    checkFlood(logger, collector, static_cast<uint64_t>(total));
}

TEST_CASE("RT fronta: kdyz ctenar stiha, neztrati se ani jeden zaznam") {
    log::Logger logger;
    logger.setConsole(false);
    logger.setMinSeverity(log::Severity::Debug);
    Collector collector;
    logger.addSubscriber([&](const log::LogEntry& entry) { collector.onEntry(entry); });
    logger.startRtFlush(1);

    // Kazdy zapisovatel si hlida, aby mel ve fronte nejvys `window` nedorucenych zaznamu.
    // Dva zapisovatele x 400 < 1024 (kapacita fronty), takze fronta se NIKDY nezaplni a nesmi
    // byt zahozeno nic - at uz jsou vlakna planovana jakkoli.
    const int per_writer = 5000;
    const int window = 400;
    std::atomic<bool> timed_out{false};
    std::vector<std::thread> writers;
    for (int w = 0; w < kWriters; ++w) {
        writers.emplace_back([&, w] {
            for (int i = 0; i < per_writer; ++i) {
                const bool room = waitUntil([&] { return i - collector.delivered_by_writer[w].load() < window; });
                if (!room) {
                    timed_out.store(true);
                    return;
                }
                writeRecord(logger, w, i);
            }
        });
    }
    for (std::thread& writer : writers) writer.join();
    logger.stopRtFlush();
    logger.clearSubscribers();

    CHECK_FALSE(timed_out.load());
    CHECK(logger.rtDroppedCount() == 0u);
    CHECK(collector.delivered_total.load() == kWriters * per_writer);
    for (int w = 0; w < kWriters; ++w) {
        CHECK(collector.delivered_by_writer[w].load() == per_writer);
        CHECK(collector.last_sequence[w] == per_writer - 1);
    }
    CHECK(collector.corrupted == 0);
    CHECK(collector.out_of_order == 0);
    CHECK(collector.duplicated == 0);
}

TEST_CASE("RT a bezne zaznamy soucasne: soubor ani odberatele se nepomichaji") {
    log::Logger logger;
    logger.setConsole(false);
    logger.setMinSeverity(log::Severity::Debug);
    std::atomic<int> rt_delivered{0};
    std::atomic<int> plain_delivered{0};
    std::atomic<int> unknown{0};
    logger.addSubscriber([&](const log::LogEntry& entry) {
        if (entry.topic == "rt" && entry.message.rfind("rt zprava ", 0) == 0) {
            rt_delivered.fetch_add(1);
        } else if (entry.topic == "plain" && entry.message.rfind("bezna zprava ", 0) == 0) {
            plain_delivered.fetch_add(1);
        } else {
            unknown.fetch_add(1);
        }
    });
    logger.startRtFlush(1);

    const int count = 3000;
    std::thread rt_writer([&] {
        for (int i = 0; i < count; ++i) {
            // Zadne zahazovani: pocka, az ma fronta misto.
            waitUntil([&] { return i - rt_delivered.load() < 400; });
            logger.logRT("rt", log::Severity::Info, "rt zprava %d", i);
        }
    });
    std::thread plain_writer([&] {
        for (int i = 0; i < count; ++i) logger.log("plain", log::Severity::Info, "bezna zprava %d", i);
    });
    rt_writer.join();
    plain_writer.join();
    logger.stopRtFlush();
    logger.clearSubscribers();

    CHECK(rt_delivered.load() == count);
    CHECK(plain_delivered.load() == count);
    CHECK(unknown.load() == 0);
    CHECK(logger.rtDroppedCount() == 0u);
}
