// @component util-tests
// @purpose   Test obsluhy padu bez skutecneho padu: zprava, cerna skrinka, znacka behu, mazani starych zprav.
// @depends   util
//
// Skutecny pad (signal, std::terminate) v detskem procesu testuje tests/log/test_crash_report.cpp
// - tam je k dispozici i logger. Tady se cerna skrinka nahrazuje falesnou funkci.
#include <doctest.h>

#include <ithaca/util/crash_handler.h>

#include "util_test_dir.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;
using namespace ithaca;
using test_support::TempDir;

namespace {

// Falesna cerna skrinka: dva radky.
void fakeBlackBox(crash::BlackBoxSink sink, void* user) {
    const char* first = "[00:00:01.000] [test] [DEBUG]: prvni radek skrinky\n";
    const char* second = "[00:00:02.000] [test] [ERROR]: druhy radek skrinky\n";
    sink(first, std::strlen(first), user);
    sink(second, std::strlen(second), user);
}

std::string readFile(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream content;
    content << file.rdbuf();
    return content.str();
}

int countFiles(const fs::path& dir, const std::string& prefix, const std::string& extension) {
    int count = 0;
    for (const auto& entry : fs::directory_iterator(dir)) {
        const std::string name = entry.path().filename().string();
        if (name.rfind(prefix, 0) == 0 && entry.path().extension() == extension) ++count;
    }
    return count;
}

crash::Options options(const std::string& app, const TempDir& dir) {
    crash::Options o;
    o.app = app;
    o.version = "t-1";
    o.dir = dir.str();
    o.black_box = &fakeBlackBox;
    return o;
}

}  // namespace

TEST_CASE("crash handler: bez identifikatoru aplikace se neinstaluje") {
    TempDir dir("crash-noid");
    crash::Options o = options("", dir);
    const Result<crash::PreviousRun> r = crash::install(o);
    CHECK_FALSE(r.ok());
    CHECK(r.error().code == ErrorCode::InvalidArgument);
    o.app = "a/b";
    CHECK_FALSE(crash::install(o).ok());
}

TEST_CASE("crash handler: zprava nese aplikaci, verzi, duvod, zasobnik a cernou skrinku") {
    TempDir dir("crash-report");
    REQUIRE(crash::install(options("crash-test", dir)).ok());
    const std::string path = crash::writeTestReport("zkusebni duvod 4411");
    REQUIRE_FALSE(path.empty());
    CHECK(fs::path(path).filename().string().rfind("crash-test-crash-", 0) == 0);   // jmeno zacina aplikaci
    CHECK(fs::path(path).extension() == ".txt");

    const std::string report = readFile(path);
    CHECK(report.find("crash-test t-1") != std::string::npos);
    CHECK(report.find("duvod: zkusebni duvod 4411") != std::string::npos);
    CHECK(report.find("zasobnik:") != std::string::npos);
    CHECK(report.find("prvni radek skrinky") != std::string::npos);
    CHECK(report.find("druhy radek skrinky") != std::string::npos);
    crash::markCleanExit();
}

TEST_CASE("crash handler: bez slozky se instaluje jen obsluha a zprava nevznikne") {
    crash::Options o;
    o.app = "crash-test";
    o.version = "t-1";
    const Result<crash::PreviousRun> r = crash::install(o);
    REQUIRE(r.ok());
    CHECK_FALSE(r.value().unclean);
    CHECK(crash::writeTestReport("nic").empty());
}

TEST_CASE("crash handler: znacka behu ohlasi necekany konec predchoziho behu") {
    TempDir dir("crash-marker");
    // 1. beh: nainstaluje se a "spadne" (zprava vznikne, markCleanExit se nezavola).
    const Result<crash::PreviousRun> first = crash::install(options("crash-test", dir));
    REQUIRE(first.ok());
    CHECK_FALSE(first.value().unclean);
    CHECK(fs::exists(dir.path / "crash-test.running"));
    const std::string report = crash::writeTestReport("pad");
    REQUIRE_FALSE(report.empty());

    // 2. beh: znacka zustala -> ohlasi se pad i cesta ke zprave.
    const Result<crash::PreviousRun> second = crash::install(options("crash-test", dir));
    REQUIRE(second.ok());
    CHECK(second.value().unclean);
    CHECK(second.value().report == report);

    // Radny konec -> 3. beh uz nic nehlasi.
    crash::markCleanExit();
    CHECK_FALSE(fs::exists(dir.path / "crash-test.running"));
    const Result<crash::PreviousRun> third = crash::install(options("crash-test", dir));
    REQUIRE(third.ok());
    CHECK_FALSE(third.value().unclean);
    crash::markCleanExit();
}

TEST_CASE("crash handler: drzi poslednich kKeepReports zprav a cizi zpravy nemaze (D6)") {
    TempDir dir("crash-prune");
    for (int i = 0; i < crash::kKeepReports + 3; ++i) {
        char name[96];
        std::snprintf(name, sizeof(name), "crash-test-crash-20260101-0000%02d.txt", i);
        std::ofstream(dir.path / name) << "x";
        std::snprintf(name, sizeof(name), "other-app-crash-20260101-0000%02d.txt", i);
        std::ofstream(dir.path / name) << "y";
    }
    REQUIRE(crash::install(options("crash-test", dir)).ok());
    crash::markCleanExit();
    CHECK(countFiles(dir.path, "crash-test-crash-", ".txt") == crash::kKeepReports);
    CHECK(countFiles(dir.path, "other-app-crash-", ".txt") == crash::kKeepReports + 3);   // cizi zustaly vsechny
    // Zustaly ty nejnovejsi (nejvyssi cisla).
    CHECK(fs::exists(dir.path / "crash-test-crash-20260101-000007.txt"));
    CHECK_FALSE(fs::exists(dir.path / "crash-test-crash-20260101-000000.txt"));
}

TEST_CASE("crash handler: dve aplikace ve stejne slozce maji vlastni znacku behu (D6)") {
    TempDir dir("crash-two-apps");
    REQUIRE(crash::install(options("app-one", dir)).ok());   // app-one "spadne": znacka zustane
    const Result<crash::PreviousRun> two = crash::install(options("app-two", dir));
    REQUIRE(two.ok());
    CHECK_FALSE(two.value().unclean);                         // znacka cizi aplikace se ji netyka
    crash::markCleanExit();
    CHECK(fs::exists(dir.path / "app-one.running"));
    CHECK_FALSE(fs::exists(dir.path / "app-two.running"));
}
