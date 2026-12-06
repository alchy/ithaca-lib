// @component log-tests
// @purpose   Zakladni testy loggeru: urovne, kanaly, RT fronta a jeji vyprazdneni, flush vlakno.
// @depends   log
//
// Prevzato z ithaca-legacy (tests/test_log.cpp) a upraveno na nove API: setConsole misto
// setOutputMode, flushRtNow misto flushRTBuffer, severity_from_string vraci bool.
// Kazdy test si stavi vlastni Logger, aby se testy neovlivnovaly pres logger procesu.
#include <doctest.h>

#include <ithaca/log/log.h>

#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;

namespace {

// Ceka nejvys timeout_ms, nez podminka zacne platit. Vraci, zda plati.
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

TEST_CASE("severity_from_string parsuje zname hodnoty bez ohledu na velikost pismen") {
    log::Severity s = log::Severity::Fatal;
    CHECK(log::severity_from_string("debug", s));
    CHECK(s == log::Severity::Debug);
    CHECK(log::severity_from_string("info", s));
    CHECK(s == log::Severity::Info);
    CHECK(log::severity_from_string("warn", s));
    CHECK(s == log::Severity::Warning);
    CHECK(log::severity_from_string("WARNING", s));
    CHECK(s == log::Severity::Warning);
    CHECK(log::severity_from_string("Error", s));
    CHECK(s == log::Severity::Error);
    CHECK(log::severity_from_string("fatal", s));
    CHECK(s == log::Severity::Fatal);
    CHECK(log::severity_from_string("off", s));
    CHECK(s == log::Severity::Off);
}

TEST_CASE("severity_from_string: neznama hodnota vrati false a vystup nezmeni") {
    log::Severity s = log::Severity::Warning;
    CHECK_FALSE(log::severity_from_string("blabla", s));
    CHECK(s == log::Severity::Warning);
    CHECK_FALSE(log::severity_from_string("", s));
    CHECK(s == log::Severity::Warning);
}

TEST_CASE("Off je nejvyssi uroven (potlaci i Fatal)") {
    CHECK(static_cast<uint8_t>(log::Severity::Off) > static_cast<uint8_t>(log::Severity::Fatal));
}

TEST_CASE("severity_to_string a zpet") {
    CHECK(std::string(log::severity_to_string(log::Severity::Info)) == "INFO");
    CHECK(std::string(log::severity_to_string(log::Severity::Error)) == "ERROR");
    CHECK(std::string(log::severity_to_string(log::Severity::Off)) == "OFF");
    for (const log::Severity severity : {log::Severity::Debug, log::Severity::Info, log::Severity::Warning,
                                         log::Severity::Error, log::Severity::Fatal, log::Severity::Off}) {
        log::Severity parsed = log::Severity::Info;
        CHECK(log::severity_from_string(log::severity_to_string(severity), parsed));
        CHECK(parsed == severity);
    }
}

TEST_CASE("setMinSeverity / getMinSeverity") {
    log::Logger lg;
    CHECK(lg.getMinSeverity() == log::Severity::Info);   // vychozi
    lg.setMinSeverity(log::Severity::Warning);
    CHECK(lg.getMinSeverity() == log::Severity::Warning);
}

TEST_CASE("logRT zapise do fronty a flushRtNow ji vyprazdni") {
    log::Logger lg;
    lg.setMinSeverity(log::Severity::Debug);
    lg.setConsole(false);
    lg.logRT("test", log::Severity::Info, "ahoj %d", 42);
    CHECK(lg.flushRtNow() == 1);
    CHECK(lg.flushRtNow() == 0);   // druhe vyprazdneni uz nic nema
    CHECK(lg.rtDroppedCount() == 0u);
}

TEST_CASE("plna RT fronta: zpravy navic se zahodi a spocitaji, po vyprazdneni jde psat dal") {
    log::Logger lg;
    lg.setMinSeverity(log::Severity::Debug);
    lg.setConsole(false);
    const int total = 1500;
    const int capacity = static_cast<int>(log::Logger::kRtQueueSize);
    for (int i = 0; i < total; ++i) lg.logRT("test", log::Severity::Info, "zprava %d", i);
    CHECK(lg.flushRtNow() == capacity);
    CHECK(lg.rtDroppedCount() == static_cast<uint64_t>(total - capacity));
    CHECK(lg.flushRtNow() == 0);

    // Fronta je kruhova: po vyprazdneni pojme dalsi plne kolo (nekolikrat za sebou).
    for (int round = 0; round < 3; ++round) {
        for (int i = 0; i < capacity; ++i) lg.logRT("test", log::Severity::Info, "kolo %d zprava %d", round, i);
        CHECK(lg.flushRtNow() == capacity);
    }
    CHECK(lg.rtDroppedCount() == static_cast<uint64_t>(total - capacity));
}

TEST_CASE("flushRtNow doruci RT zpravy odberatelum ve spravnem poradi") {
    log::Logger lg;
    lg.setMinSeverity(log::Severity::Debug);
    lg.setConsole(false);
    std::vector<std::string> got;
    lg.addSubscriber([&](const log::LogEntry& e) { got.push_back(e.topic + ":" + e.message); });
    lg.logRT("rt_test", log::Severity::Info, "hello %d", 42);
    lg.logRT("rt_test", log::Severity::Warning, "second");
    lg.flushRtNow();
    lg.clearSubscribers();
    CHECK(got == std::vector<std::string>{"rt_test:hello 42", "rt_test:second"});
}

TEST_CASE("prilis dlouha zprava a jmeno kanalu se oriznou, nic nepretece") {
    log::Logger lg;
    lg.setMinSeverity(log::Severity::Debug);
    lg.setConsole(false);
    std::vector<log::LogEntry> got;
    lg.addSubscriber([&](const log::LogEntry& e) { got.push_back(e); });
    const std::string long_text(1000, 'x');
    const std::string long_channel(100, 'c');
    lg.log(long_channel.c_str(), log::Severity::Info, "%s", long_text.c_str());
    lg.logRT(long_channel.c_str(), log::Severity::Info, "%s", long_text.c_str());
    lg.logRT(nullptr, log::Severity::Info, "bez kanalu");
    lg.flushRtNow();
    REQUIRE(got.size() == 3u);
    CHECK(got[0].message == std::string(log::Logger::kMessageMax - 1, 'x'));
    CHECK(got[1].message == std::string(log::Logger::kMessageMax - 1, 'x'));
    CHECK(got[1].topic == std::string(log::Logger::kComponentMax - 1, 'c'));
    CHECK(got[2].topic.empty());
    CHECK(got[2].message == "bez kanalu");
}

TEST_CASE("kanaly: uroven po castech programu, hierarchie teckou") {
    using namespace ithaca::log;
    Logger L;
    L.setConsole(false);
    std::vector<std::string> got;
    L.addSubscriber([&](const LogEntry& e) { got.push_back(e.topic + ":" + e.message); });

    L.setMinSeverity(Severity::Warning);
    L.log("sampler.stream", Severity::Info, "a");   // pod globalni urovni
    CHECK(got.empty());

    L.setChannelLevel("sampler", Severity::Debug);   // plati i pro potomky
    L.log("sampler.stream", Severity::Debug, "b");
    L.log("sampler", Severity::Info, "c");
    L.log("samplerx", Severity::Info, "d");          // jiny kanal (neni potomek)
    L.log("midi", Severity::Info, "e");
    CHECK(got == std::vector<std::string>{"sampler.stream:b", "sampler:c"});

    L.setChannelLevel("sampler.stream", Severity::Off);   // presnejsi jmeno ma prednost
    got.clear();
    L.log("sampler.stream", Severity::Fatal, "f");
    L.log("sampler.voice", Severity::Debug, "g");
    CHECK(got == std::vector<std::string>{"sampler.voice:g"});
    CHECK(L.effectiveSeverity("sampler.stream") == Severity::Off);
    CHECK(L.effectiveSeverity("sampler.voice") == Severity::Debug);
    CHECK(L.effectiveSeverity("midi") == Severity::Warning);

    // Zaznamy z RT vlakna se filtruji stejne (pri vyprazdneni fronty).
    got.clear();
    L.logRT("sampler.voice", Severity::Debug, "rt1");
    L.logRT("midi", Severity::Info, "rt2");
    CHECK(L.flushRtNow() == 1);   // pocita se jen to, co proslo filtrem
    CHECK(got == std::vector<std::string>{"sampler.voice:rt1"});

    L.clearChannelLevels();
    CHECK(L.effectiveSeverity("sampler.voice") == Severity::Warning);
}

TEST_CASE("kanaly: textovy zapis a evidence videnych kanalu") {
    using namespace ithaca::log;
    Logger L;
    L.setConsole(false);
    L.setChannelLevels(" sampler.stream = debug, midi=warn ,voice_on=off, spatne, x=nevim ");
    CHECK(L.effectiveSeverity("sampler.stream") == Severity::Debug);
    CHECK(L.effectiveSeverity("midi") == Severity::Warning);
    CHECK(L.effectiveSeverity("voice_on") == Severity::Off);
    CHECK(L.channelLevelsSpec() == "sampler.stream=debug,midi=warning,voice_on=off");
    L.setChannelLevels(L.channelLevelsSpec());   // zapis jde nacist zpet
    CHECK(L.channelLevelsSpec() == "sampler.stream=debug,midi=warning,voice_on=off");
    L.setChannelLevels("");
    CHECK(L.channelLevelsSpec().empty());

    L.log("alpha", Severity::Debug, "x");        // i pod urovni se kanal eviduje
    L.log("beta.one", Severity::Error, "y");
    L.log("alpha", Severity::Error, "z");
    CHECK(L.channels() == std::vector<std::string>{"alpha", "beta.one"});
}

TEST_CASE("kanaly: tabulka ma pevnou velikost, dalsi kanaly se ignoruji") {
    using namespace ithaca::log;
    Logger L;
    L.setConsole(false);
    L.setMinSeverity(Severity::Error);
    for (size_t i = 0; i < Logger::kChannelMax + 5; ++i) {
        L.setChannelLevel("kanal" + std::to_string(i), Severity::Debug);
    }
    CHECK(L.effectiveSeverity("kanal0") == Severity::Debug);
    CHECK(L.effectiveSeverity(("kanal" + std::to_string(Logger::kChannelMax - 1)).c_str()) == Severity::Debug);
    CHECK(L.effectiveSeverity(("kanal" + std::to_string(Logger::kChannelMax)).c_str()) == Severity::Error);
    // Prilis dlouhe a prazdne jmeno se ignoruje.
    L.setChannelLevel(std::string(Logger::kComponentMax, 'd'), Severity::Debug);
    L.setChannelLevel("", Severity::Debug);
    CHECK(L.effectiveSeverity(std::string(Logger::kComponentMax, 'd').c_str()) == Severity::Error);
}

TEST_CASE("flush vlakno: RT zpravy dorazi samy, start a stop lze opakovat") {
    log::Logger lg;
    lg.setMinSeverity(log::Severity::Debug);
    lg.setConsole(false);
    std::atomic<int> delivered{0};
    lg.addSubscriber([&](const log::LogEntry&) { delivered.fetch_add(1); });

    CHECK_FALSE(lg.rtFlushRunning());
    lg.startRtFlush(1);
    lg.startRtFlush(1);   // druhe volani nic nedela
    CHECK(lg.rtFlushRunning());
    lg.logRT("rt", log::Severity::Info, "prvni");
    CHECK(waitUntil([&] { return delivered.load() == 1; }));

    lg.stopRtFlush();
    lg.stopRtFlush();     // druhe volani nic nedela
    CHECK_FALSE(lg.rtFlushRunning());

    // Bez vlakna zprava ceka ve fronte ...
    lg.logRT("rt", log::Severity::Info, "druha");
    CHECK(delivered.load() == 1);
    // ... a po novem startu dorazi.
    lg.startRtFlush(1);
    CHECK(waitUntil([&] { return delivered.load() == 2; }));
    lg.stopRtFlush();
}

TEST_CASE("stopRtFlush a destruktor vyprazdni, co ve fronte zbylo") {
    std::atomic<int> delivered{0};
    {
        log::Logger lg;
        lg.setMinSeverity(log::Severity::Debug);
        lg.setConsole(false);
        lg.addSubscriber([&](const log::LogEntry&) { delivered.fetch_add(1); });
        lg.startRtFlush(1000);   // dlouha perioda: vlakno samo nestihne nic
        for (int i = 0; i < 10; ++i) lg.logRT("rt", log::Severity::Info, "zprava %d", i);
        lg.stopRtFlush();        // posledni vyprazdneni pri zastaveni
        CHECK(delivered.load() == 10);
        lg.logRT("rt", log::Severity::Info, "posledni");
    }                            // destruktor vyprazdni i bez vlakna
    CHECK(delivered.load() == 11);
}

TEST_CASE("makra LOG_* pisi do loggeru procesu") {
    log::Logger& lg = log::Logger::instance();
    lg.setConsole(false);
    lg.setMinSeverity(log::Severity::Debug);
    std::vector<std::string> got;
    const log::Logger::SubscriberId id =
        lg.addSubscriber([&](const log::LogEntry& e) { got.push_back(e.topic + ":" + e.message); });
    REQUIRE(id != 0u);

    ITHACA_LOG_CHANNEL(kChannel, "macro_test");
    LOG_DEBUG(kChannel, "d %d", 1);
    LOG_INFO(kChannel, "i %s", "x");
    LOG_WARN(kChannel, "w");
    LOG_ERROR(kChannel, "e");
    LOG_FATAL(kChannel, "f");
    LOG_RT_DEBUG(kChannel, "rd");
    LOG_RT_INFO(kChannel, "ri %d", 2);
    LOG_RT_WARN(kChannel, "rw");
    LOG_RT_ERROR(kChannel, "re");
    lg.flushRtNow();

    CHECK(lg.removeSubscriber(id));
    CHECK(got == std::vector<std::string>{"macro_test:d 1", "macro_test:i x", "macro_test:w", "macro_test:e",
                                          "macro_test:f", "macro_test:rd", "macro_test:ri 2", "macro_test:rw",
                                          "macro_test:re"});
    lg.setConsole(true);
    lg.setMinSeverity(log::Severity::Info);
}
