// @component log-tests
// @purpose   Prekladany priklad ze stranky docs/api/log.md (kod mezi znackami je v dokumentaci).
// @depends   log, core
#include <doctest.h>

#include "log_test_dir.h"

// [example]
#include <ithaca/core/result.h>
#include <ithaca/log/app_log.h>
#include <ithaca/log/log.h>
#include <ithaca/log/log_ring.h>

#include <string>
#include <vector>

// Jmeno kanalu pro tento soubor (v zasuvnem modulu by bylo "<modul>.example").
ITHACA_LOG_CHANNEL(kLog, "example");

// Start aplikace: otevre soubor logu a spusti flush vlakno RT zprav.
// `log_dir` je prazdny v beznem behu (plati ITHACA_LOG_DIR, jinak slozka konfigurace).
ithaca::Status startLogging(const std::string& log_dir) {
    ithaca::log::AppLogOptions options;
    options.app = "ithaca-editor";      // povinny identifikator aplikace
    options.log_dir = log_dir;
    ithaca::Result<std::string> path = ithaca::log::openAppLog(options);
    if (!path.ok()) return path.error();

    LOG_INFO(kLog, "log file: %s", path.value().c_str());
    return ithaca::okStatus();
}

// Bezne vlakno: makra LOG_* (styl printf).
void loadBank(int layer_count) {
    LOG_DEBUG(kLog, "loading %d layers", layer_count);
    if (layer_count == 0) LOG_WARN(kLog, "bank is empty");
}

// Audio vlakno: jen makra LOG_RT_* - bez alokace a zamku.
void renderBlock(int underruns) noexcept {
    if (underruns > 0) LOG_RT_WARN(kLog, "underrun count=%d", underruns);
}

// Stranka logu v GUI: kruhovy buffer pripojeny k loggeru, GUI si cte kopii.
std::vector<ithaca::log::LogEntry> lastLines(ithaca::log::LogRing& ring) { return ring.snapshot(); }

// Konec aplikace: zastavi flush vlakno (frontu pritom vyprazdni) a zavre soubor.
void stopLogging() {
    ithaca::log::Logger::instance().stopRtFlush();
    ithaca::log::Logger::instance().closeFile();
}
// [/example]

TEST_CASE("priklad log: soubor, makra, RT zprava a kruhovy buffer") {
    test_support::TempDir temp("example-log");
    ithaca::log::Logger& logger = ithaca::log::Logger::instance();
    logger.setConsole(false);
    logger.setMinSeverity(ithaca::log::Severity::Info);
    logger.setChannelLevel("example", ithaca::log::Severity::Debug);

    ithaca::log::LogRing ring(32);
    REQUIRE(ring.attach(logger));
    REQUIRE(startLogging(temp.str()).ok());
    loadBank(0);
    renderBlock(2);
    stopLogging();

    const std::vector<ithaca::log::LogEntry> lines = lastLines(ring);
    ring.detach();
    REQUIRE(lines.size() == 5u);   // uvodni radek behu, cesta, debug, warning, RT warning
    CHECK(lines[2].message == "loading 0 layers");
    CHECK(lines[3].message == "bank is empty");
    CHECK(lines[4].message == "underrun count=2");
    CHECK(lines[4].topic == "example");
    CHECK(std::filesystem::exists(temp.path / "ithaca-editor.log"));

    logger.clearChannelLevels();
    logger.setConsole(true);
}
