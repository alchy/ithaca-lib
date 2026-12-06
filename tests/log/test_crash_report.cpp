// @component log-tests
// @purpose   Test zpravy o skutecnem padu: detsky proces spadne, zprava nese duvod, zasobnik a cernou skrinku.
// @depends   util
//
// Prevzato z ithaca-legacy (tests/test_crash_handler.cpp). Tam test spoustel sam sebe; tady pada
// samostatny pomocny program (crash_child.cpp), jehoz cestu doda CMake v ITHACA_TEST_CRASH_CHILD.
#include <doctest.h>

#include <ithaca/util/crash_handler.h>

#include "log_test_dir.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;
using namespace ithaca;
using test_support::TempDir;

namespace {

int runChild(const fs::path& dir, const char* kind) {
#if defined(_WIN32)
    const std::string command = std::string("\"\"") + ITHACA_TEST_CRASH_CHILD + "\" \"" + dir.string() + "\" " + kind + "\"";
#else
    // Chybovy vystup shellu ("Segmentation fault") do vypisu testu nepatri.
    const std::string command =
        std::string("\"") + ITHACA_TEST_CRASH_CHILD + "\" \"" + dir.string() + "\" " + kind + " 2>/dev/null";
#endif
    return std::system(command.c_str());
}

// Najde zpravu <app>.crash-*.txt ve slozce a vrati jeji obsah (prazdny = zadna zprava).
std::string readReport(const fs::path& dir, fs::path* report_path = nullptr) {
    for (const auto& entry : fs::directory_iterator(dir)) {
        const std::string name = entry.path().filename().string();
        if (name.rfind("crash-test.crash-", 0) == 0 && entry.path().extension() == ".txt") {
            if (report_path) *report_path = entry.path();
            std::ifstream file(entry.path(), std::ios::binary);
            std::stringstream content;
            content << file.rdbuf();
            return content.str();
        }
    }
    return {};
}

crash::Options sameAppOptions(const TempDir& dir) {
    crash::Options options;
    options.app = "crash-test";
    options.version = "t-1";
    options.dir = dir.str();
    return options;
}

}  // namespace

TEST_CASE("pad std::terminate: zprava s duvodem, zasobnikem a cernou skrinkou vcetne cekajicich RT zaznamu") {
    TempDir dir("crash-terminate");
    CHECK(runChild(dir.path, "terminate") != 0);
    fs::path report_path;
    const std::string report = readReport(dir.path, &report_path);
    REQUIRE_MESSAGE(!report.empty(), "zprava o padu nevznikla");
    CHECK(report.find("crash-test t-1") != std::string::npos);
    CHECK(report.find("std::terminate") != std::string::npos);
    CHECK(report.find("zasobnik:") != std::string::npos);
    CHECK(report.find("cerna-skrinka-znacka-7731") != std::string::npos);   // Debug pod nastavenou urovni
    CHECK(report.find("cekajici-rt-znacka-4242") != std::string::npos);     // RT zaznam, ktery flush nestihl
#if defined(_WIN32)
    fs::path dump_path = report_path;
    dump_path.replace_extension(".dmp");
    CHECK(fs::exists(dump_path));
#endif

    // Dalsi start teze aplikace: predchozi beh nedobehl -> ohlasi pad a cestu ke zprave.
    const Result<crash::PreviousRun> next = crash::install(sameAppOptions(dir));
    REQUIRE(next.ok());
    CHECK(next.value().unclean);
    CHECK(fs::path(next.value().report) == report_path);
    crash::markCleanExit();
    const Result<crash::PreviousRun> after_clean = crash::install(sameAppOptions(dir));
    REQUIRE(after_clean.ok());
    CHECK_FALSE(after_clean.value().unclean);   // radny konec -> bez hlaseni
    crash::markCleanExit();
}

TEST_CASE("pad pristupem do neplatne pameti: zprava s cernou skrinkou") {
    TempDir dir("crash-segv");
    CHECK(runChild(dir.path, "segv") != 0);
    const std::string report = readReport(dir.path);
    REQUIRE_MESSAGE(!report.empty(), "zprava o padu nevznikla");
#if defined(_WIN32)
    CHECK(report.find("pristup do neplatne pameti") != std::string::npos);
#else
    CHECK(report.find("SIGSEGV") != std::string::npos);
#endif
    CHECK(report.find("cerna-skrinka-znacka-7731") != std::string::npos);
    CHECK(report.find("cekajici-rt-znacka-4242") != std::string::npos);
}
