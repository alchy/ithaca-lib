// @component log-tests
// @purpose   Test, ze real-time cesta loggeru (logRT) nealokuje pamet - pocitadlem pretizeneho operator new.
// @depends   log
//
// Tento soubor nahrazuje globalni operator new / delete pocitajici variantou (proto je to
// samostatny testovaci program). Pocita se jen na vlakne, ktere si pocitani zaplo, a jen po
// dobu mereni.
//
// Mez testu: pocitadlo vidi alokace pres operator new (std::string, std::vector, std::function).
// Nevidi prime volani malloc uvnitr knihovny C (napr. vsnprintf pri formatovani desetinnych
// cisel) - proto se na RT ceste maji formatovat jen cela cisla a retezce.
#include <doctest.h>

#include <ithaca/log/audio_thread_log.h>
#include <ithaca/log/log.h>

#include <cstdlib>
#include <new>
#include <string>
#include <thread>

namespace {

thread_local bool t_counting = false;
thread_local long t_allocations = 0;

void* countedAlloc(std::size_t size) {
    if (t_counting) ++t_allocations;
    void* memory = std::malloc(size == 0 ? 1 : size);
    if (!memory) std::abort();   // v testu nema smysl resit nedostatek pameti
    return memory;
}

// Zapne pocitani na tomto vlakne po dobu zivota objektu.
struct AllocationCounter {
    AllocationCounter() {
        t_allocations = 0;
        t_counting = true;
    }
    ~AllocationCounter() { t_counting = false; }
    long count() const { return t_allocations; }
};

}  // namespace

void* operator new(std::size_t size) { return countedAlloc(size); }
void* operator new[](std::size_t size) { return countedAlloc(size); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

using namespace ithaca;

TEST_CASE("pocitadlo alokaci funguje (kontrola samotneho testu)") {
    long counted = 0;
    {
        AllocationCounter counter;
        std::string* text = new std::string(100, 'x');   // objekt + jeho buffer
        delete text;
        counted = counter.count();
    }
    CHECK(counted >= 2);

    // Bezna (ne-RT) cesta s odberatelem alokuje - pocitadlo to musi videt.
    log::Logger lg;
    lg.setConsole(false);
    lg.addSubscriber([](const log::LogEntry&) {});
    {
        AllocationCounter counter;
        lg.log("plain", log::Severity::Info, "zprava dost dlouha na to, aby se nevesla do maleho retezce %d", 1);
        counted = counter.count();
    }
    CHECK(counted > 0);
}

TEST_CASE("logRT nealokuje: prazdna, plnici se i plna fronta") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Debug);
    lg.setChannelLevels("sampler=debug,midi=warn");   // tabulka kanalu neprazdna
    lg.addSubscriber([](const log::LogEntry&) {});    // odberatel existuje, ale RT cesta ho nevola

    const int total = static_cast<int>(log::Logger::kRtQueueSize) + 500;   // poslednich 500 se zahodi
    const std::string long_text(600, 'y');
    long allocations = -1;
    {
        AllocationCounter counter;
        for (int i = 0; i < total; ++i) {
            lg.logRT("sampler.voice", log::Severity::Debug, "voice=%d midi=%u hex=%x name=%s", i, 60u, 0xABCDu, "piano");
        }
        lg.logRT("x", log::Severity::Error, "%s", long_text.c_str());   // orezana zprava, plna fronta
        lg.logRT(nullptr, log::Severity::Info, "bez kanalu");
        allocations = counter.count();
    }
    CHECK(allocations == 0);
    CHECK(lg.rtDroppedCount() == 502u);
    CHECK(lg.flushRtNow() == static_cast<int>(log::Logger::kRtQueueSize));
}

TEST_CASE("logRT nealokuje ani na jinem vlakne, vedle beziciho flush vlakna") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Debug);
    lg.startRtFlush(1);

    long allocations = -1;
    std::thread audio([&] {
        // Prvni volani na vlakne mimo mereni: zalozeni vlaknove lokalnich promennych neni
        // soucasti RT cesty (audio vlakno je zaklada pri svem startu).
        lg.logRT("audio", log::Severity::Info, "start");
        AllocationCounter counter;
        for (int i = 0; i < 5000; ++i) lg.logRT("audio", log::Severity::Info, "blok %d", i);
        allocations = counter.count();
    });
    audio.join();
    lg.stopRtFlush();
    CHECK(allocations == 0);
}

TEST_CASE("dotazy pouzivane na RT ceste nealokuji") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setChannelLevels("sampler=debug,sampler.stream=off");
    long allocations = -1;
    {
        AllocationCounter counter;
        (void)lg.effectiveSeverity("sampler.stream.reader");
        (void)lg.getMinSeverity();
        (void)lg.rtDroppedCount();
        (void)lg.nestedSuppressedCount();
        (void)lg.rtFlushRunning();
        (void)log::severity_to_string(log::Severity::Warning);
        allocations = counter.count();
    }
    CHECK(allocations == 0);
}

TEST_CASE("nastaveni audio vlakna s hlasenim do RT logu nealokuje") {
    log::Logger lg;
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Debug);
    long allocations = -1;
    std::thread audio([&] {
        lg.logRT("audio", log::Severity::Info, "start");   // viz poznamka vyse
        AllocationCounter counter;
        log::setupAudioThreadOnceLogged(48000, 256, /*want_rt_priority=*/true, lg);
        log::setupAudioThreadOnceLogged(48000, 256, /*want_rt_priority=*/true, lg);
        allocations = counter.count();
    });
    audio.join();
    CHECK(allocations == 0);
    // Vysledek pokusu o RT prioritu je v logu prave jednou (druhe volani uz nic nehlasi).
    int audio_lines = 0;
    lg.addSubscriber([&](const log::LogEntry& e) {
        if (e.message.find("real-time priority") != std::string::npos) ++audio_lines;
    });
    lg.flushRtNow();
    CHECK(audio_lines == 1);
}
