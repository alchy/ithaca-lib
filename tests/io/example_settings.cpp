// @component io-tests
// @purpose   Prekladany priklad ze stranky docs/api/io.md: konfigurace, predvolby a pracovni slozka aplikace (kod mezi znackami je v dokumentaci).
// @depends   io, core, util
#include <doctest.h>

#include "io_test_dir.h"

// [example]
#include <ithaca/core/result.h>
#include <ithaca/io/flat_json.h>
#include <ithaca/io/layered_config.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/prefs.h>
#include <ithaca/io/vfs.h>
#include <ithaca/io/work_dir.h>
#include <ithaca/util/config_dir.h>

#include <string>
#include <vector>

// Nastaveni aplikace pri startu.
struct AppSettings {
    std::string              bank_dir;      // konfigurace: kde lezi banky
    ithaca::io::AppPrefs     prefs;         // predvolby: jazyk a motiv
    std::vector<std::string> recent;        // predvolby: nedavne projekty
    std::string              cache_dir;     // pracovni slozka (smazatelna mezipamet) projektu
};

// Nacte nastaveni. `dirs` je spolecna slozka konfigurace (util::appDirs), `args` argumenty
// prikazove radky, `project_dir` slozka otevreneho projektu.
ithaca::Result<AppSettings> loadSettings(ithaca::io::Vfs& vfs, const ithaca::util::AppDirs& dirs,
                                         const std::vector<std::string>& args, const std::string& project_dir) {
    namespace io = ithaca::io;
    AppSettings settings;

    // 1. Konfigurace: vychozi hodnota v kodu -> soubor <app>.json -> promenna prostredi
    //    ITHACA_EDITOR_BANK_DIR -> prikazova radka --bank-dir=...
    io::LayeredConfig config;
    config.setDefault("bank_dir", "ithaca-banks");
    const ithaca::Result<std::string> user_file = ithaca::util::configFile(dirs, ".json");
    if (!user_file.ok()) return user_file.error();
    const ithaca::Status loaded = config.load(vfs, "", user_file.value(), "ITHACA_EDITOR");
    if (!loaded.ok()) return loaded;
    config.applyArguments(args);
    settings.bank_dir = config.getString("bank_dir");

    // 2. Predvolby: <app>.prefs.json; chybejici soubor (prvni spusteni) = vychozi hodnoty.
    const ithaca::Result<io::FlatJson> prefs_file = io::loadPrefsFile(vfs, dirs);
    if (!prefs_file.ok()) return prefs_file.error();
    settings.prefs = io::readPrefs(prefs_file.value());
    io::RecentList recent(6);
    recent.read(prefs_file.value(), "recent");
    settings.recent = recent.items();

    // 3. Pracovni slozka projektu: <projekt>/<app>-work, oznacena jako smazatelna mezipamet.
    ithaca::Result<std::string> cache = io::prepareWorkDir(vfs, project_dir, dirs.app);
    if (!cache.ok()) return cache.error();
    settings.cache_dir = cache.take();
    return settings;
}

// Ulozi predvolby (napr. po zmene jazyka nebo otevreni projektu). Zapis je atomicky.
ithaca::Status saveSettings(ithaca::io::Vfs& vfs, const ithaca::util::AppDirs& dirs, const AppSettings& settings) {
    namespace io = ithaca::io;
    io::FlatJsonWriter writer;
    io::writePrefs(writer, settings.prefs);
    io::RecentList recent(6);
    for (auto item = settings.recent.rbegin(); item != settings.recent.rend(); ++item) recent.push(*item);
    recent.write(writer, "recent");
    return io::savePrefsFile(vfs, dirs, writer);
}
// [/example]

TEST_CASE("priklad io: konfigurace, predvolby a pracovni slozka aplikace") {
    test_support::TempDir temp("example-settings");
    ithaca::io::Vfs& vfs = ithaca::io::nativeVfs();
    const ithaca::Result<ithaca::util::AppDirs> dirs = ithaca::util::appDirs("ithaca-editor", temp.file("config"));
    REQUIRE(dirs.ok());
    const std::string project = temp.file("project");

    // Prvni spusteni: vychozi hodnoty, pracovni slozka vznikne.
    ithaca::Result<AppSettings> first = loadSettings(vfs, dirs.value(), {}, project);
    REQUIRE(first.ok());
    CHECK(first.value().bank_dir == "ithaca-banks");
    CHECK(first.value().prefs.language == "en");
    CHECK(first.value().recent.empty());
    CHECK(ithaca::io::isWorkDir(vfs, first.value().cache_dir));
    CHECK(vfs.filename(first.value().cache_dir) == "ithaca-editor-work");

    // Zmena predvoleb a ulozeni.
    AppSettings changed = first.value();
    changed.prefs.language = "cz";
    changed.recent = {"/projects/b", "/projects/a"};
    REQUIRE(saveSettings(vfs, dirs.value(), changed).ok());

    // Dalsi spusteni s prikazovou radkou: predvolby ze souboru, konfigurace z argumentu.
    const ithaca::Result<AppSettings> second = loadSettings(vfs, dirs.value(), {"--bank-dir=/Users/j/AvatarBanks"}, project);
    REQUIRE(second.ok());
    CHECK(second.value().bank_dir == "/Users/j/AvatarBanks");
    CHECK(second.value().prefs.language == "cz");
    CHECK(second.value().recent == std::vector<std::string>{"/projects/b", "/projects/a"});

    // Mezipamet jde kdykoli smazat.
    REQUIRE(ithaca::io::writeText(vfs, vfs.join(second.value().cache_dir, "frame.jpg"), "x").ok());
    CHECK(ithaca::io::clearWorkDir(vfs, second.value().cache_dir).valueOr(0) == 1u);
}
