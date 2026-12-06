// @component util-tests
// @purpose   Prekladany priklad ze stranky docs/api/util.md (kod mezi znackami je v dokumentaci).
// @depends   util, core
#include <doctest.h>

#include "util_test_dir.h"

// [example]
#include <ithaca/core/result.h>
#include <ithaca/util/config_dir.h>
#include <ithaca/util/crash_handler.h>
#include <ithaca/util/crc32.h>
#include <ithaca/util/utf8_path.h>

#include <cstdint>
#include <fstream>
#include <string>

// Start aplikace: slozka konfigurace, obsluha padu a ulozeni nastaveni.
// `config_override` je prazdny v beznem behu; testy a prenosna instalace sem daji vlastni slozku.
ithaca::Status startApplication(const std::string& config_override) {
    // 1. Spolecna slozka konfigurace. Identifikator aplikace je povinny.
    ithaca::Result<ithaca::util::AppDirs> dirs = ithaca::util::appDirs("ithaca-editor", config_override);
    if (!dirs.ok()) return dirs.error();

    // 2. Obsluha padu: zpravy <app>-crash-*.txt pujdou do teze slozky.
    ithaca::crash::Options crash_options;
    crash_options.app = dirs.value().app;
    crash_options.version = "1.0.0";
    crash_options.dir = dirs.value().config_dir;
    ithaca::Result<ithaca::crash::PreviousRun> previous = ithaca::crash::install(crash_options);
    if (!previous.ok()) return previous.error();
    // previous.value().unclean == true znamena, ze minuly beh spadl (report = cesta ke zprave).

    // 3. Soubor nastaveni se jmenuje podle aplikace: .../ithaca-editor.json
    ithaca::Result<std::string> settings_path = ithaca::util::configFile(dirs.value(), ".json");
    if (!settings_path.ok()) return settings_path.error();

    const std::string settings = "{\"theme\": \"dark\"}";
    std::ofstream file(ithaca::util::u8path(settings_path.value()), std::ios::binary | std::ios::trunc);
    file << settings;
    if (!file) return ithaca::makeError(ithaca::ErrorCode::Io, "cannot write " + settings_path.value());

    // 4. Kontrolni soucet obsahu (napr. pro overeni pri pristim nacteni).
    const uint32_t checksum = ithaca::util::crc32(settings.data(), settings.size());
    (void)checksum;

    ithaca::crash::markCleanExit();   // radny konec behu
    return ithaca::okStatus();
}
// [/example]

TEST_CASE("priklad util: start aplikace v docasne slozce") {
    test_support::TempDir temp("example-util");
    const ithaca::Status status = startApplication(temp.str());
    CHECK(status.ok());
    CHECK(std::filesystem::exists(temp.path / "ithaca-editor.json"));
    CHECK_FALSE(std::filesystem::exists(temp.path / "ithaca-editor.running"));

    // Neplatna slozka -> chyba hodnotou, zadna vyjimka.
    std::ofstream(temp.path / "soubor") << "x";
    CHECK_FALSE(startApplication((temp.path / "soubor" / "pod").string()).ok());
}
