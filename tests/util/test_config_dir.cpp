// @component util-tests
// @purpose   Test slozky konfigurace: hlavni a zalozni umisteni, presmerovani, jmena souboru podle aplikace.
// @depends   util
//
// Prevzato z ithaca-legacy (tests/test_config_dir.cpp) a rozsireno o pravidlo D6: spolecna
// slozka, jmena souboru s povinnym identifikatorem aplikace. Vsechny testy pisi jen do docasne
// slozky; vychozi umisteni se overuje jen vypoctem cesty (bez zapisu).
#include <doctest.h>

#include <ithaca/util/config_dir.h>

#include "util_test_dir.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;
using namespace ithaca;
using test_support::TempDir;

namespace {

// Cesta, kterou nejde vytvorit: slozka "pod" obycejnym souborem.
std::string blockedPath(const TempDir& temp, const char* name) {
    const fs::path file = temp.path / name;
    std::ofstream(file) << "x";
    return (file / "sub").string();
}

std::string readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream content;
    content << file.rdbuf();
    return content.str();
}

void writeFile(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
}

bool endsWith(const std::string& text, const std::string& suffix) {
    return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

// Pocet polozek ve slozce (pro kontrolu, ze nezustal zkusebni soubor).
int entryCount(const fs::path& dir) {
    int count = 0;
    for (const auto& entry : fs::directory_iterator(dir)) {
        (void)entry;
        ++count;
    }
    return count;
}

}  // namespace

TEST_CASE("config dir: hlavni umisteni se vytvori a pouzije") {
    TempDir temp("config-primary");
    const std::string primary = (temp.path / "primary").string();
    const std::string fallback = (temp.path / "fallback").string();
    const util::ConfigDir c = util::resolveConfigDir(primary, fallback);
    CHECK(c.ok);
    CHECK_FALSE(c.fallback);
    CHECK(c.problem.empty());
    CHECK(c.dir == primary);
    CHECK(fs::is_directory(primary));
    CHECK(entryCount(primary) == 0);        // zkusebni soubor uklizen
    CHECK_FALSE(fs::exists(fallback));      // zalozni se nezaklada zbytecne
}

TEST_CASE("config dir: hlavni nejde -> zalozni, s hlasenim") {
    TempDir temp("config-fallback");
    const std::string fallback = (temp.path / "fallback").string();
    const util::ConfigDir c = util::resolveConfigDir(blockedPath(temp, "blocked"), fallback);
    CHECK(c.ok);
    CHECK(c.fallback);
    CHECK(c.dir == fallback);
    CHECK_FALSE(c.problem.empty());
    CHECK(fs::is_directory(fallback));
}

TEST_CASE("config dir: nejde ani zalozni -> neukladat, s hlasenim") {
    TempDir temp("config-none");
    const util::ConfigDir c = util::resolveConfigDir(blockedPath(temp, "blocked_a"), blockedPath(temp, "blocked_b"));
    CHECK_FALSE(c.ok);
    CHECK(c.dir.empty());
    CHECK(c.problem.find("NOT be saved") != std::string::npos);
    // Prazdny kandidat (chybejici promenna prostredi) se take hlasi a pouzije se zalozni.
    const util::ConfigDir d = util::resolveConfigDir(std::string(), (temp.path / "fallback3").string());
    CHECK(d.ok);
    CHECK(d.fallback);
}

TEST_CASE("config dir: vychozi umisteni je spolecna slozka .ithaca-config (jen vypocet, bez zapisu)") {
    const util::ConfigDirCandidates candidates = util::defaultConfigDirCandidates();
    // HOME (resp. APPDATA) je v testovacim prostredi nastavene; kdyby nebylo, cesty jsou prazdne.
    if (!candidates.primary.empty()) {
        CHECK(fs::path(candidates.primary).filename() == util::kConfigDirName);
#if defined(__APPLE__)
        CHECK(candidates.primary.find("Library/Application Support") != std::string::npos);
#endif
    }
    if (!candidates.fallback.empty()) {
        CHECK(fs::path(candidates.fallback).filename() == util::kConfigDirName);
    }
    if (!candidates.primary.empty() && !candidates.fallback.empty()) {
        CHECK(candidates.primary != candidates.fallback);
    }
}

TEST_CASE("config dir: mistni (nesynchronizovana) slozka - na Windows LOCALAPPDATA, jinde stejna (bez zapisu)") {
    const util::ConfigDirCandidates roaming = util::defaultConfigDirCandidates();
    const util::ConfigDirCandidates local = util::defaultConfigDirCandidates(util::ConfigDirScope::Local);
    CHECK(util::defaultConfigDirCandidates(util::ConfigDirScope::Roaming).primary == roaming.primary);
    CHECK(local.fallback == roaming.fallback);
#if defined(_WIN32)
    const char* local_base = std::getenv("LOCALAPPDATA");
    const char* roaming_base = std::getenv("APPDATA");
    if (local_base != nullptr && roaming_base != nullptr && std::string(local_base) != roaming_base) {
        CHECK(local.primary != roaming.primary);
        CHECK(local.primary.rfind(local_base, 0) == 0);          // zacina %LOCALAPPDATA%
        CHECK(roaming.primary.rfind(roaming_base, 0) == 0);      // vychozi chovani beze zmeny
        CHECK(fs::path(local.primary).filename() == util::kConfigDirName);
    }
#else
    CHECK(local.primary == roaming.primary);
#endif
}

TEST_CASE("appDirs: presmerovani ma prednost i pred volbou mistni slozky") {
    TempDir temp("config-local-override");
    const std::string dir = (temp.path / "redirected").string();
    const auto dirs = util::appDirs("ithaca-test", dir, util::ConfigDirScope::Local);
    REQUIRE(dirs.ok());
    CHECK(dirs.value().config_dir == dir);
}

TEST_CASE("identifikator aplikace: platne a neplatne tvary") {
    CHECK(util::isValidAppId("ithaca-legacy-gui"));
    CHECK(util::isValidAppId("sampler-extractor"));
    CHECK(util::isValidAppId("ithaca_editor_2"));
    CHECK_FALSE(util::isValidAppId("ithaca-editor.v2"));   // tecka oddeluje identifikator od pripony
    CHECK_FALSE(util::isValidAppId(""));
    CHECK_FALSE(util::isValidAppId(".hidden"));
    CHECK_FALSE(util::isValidAppId("a/b"));
    CHECK_FALSE(util::isValidAppId("a\\b"));
    CHECK_FALSE(util::isValidAppId("a..b"));
    CHECK_FALSE(util::isValidAppId(".."));
    CHECK_FALSE(util::isValidAppId("s mezerou"));
    CHECK_FALSE(util::isValidAppId(std::string(49, 'a')));
    CHECK(util::isValidAppId(std::string(48, 'a')));
}

TEST_CASE("appDirs: bez identifikatoru aplikace knihovna slozku nevyda") {
    TempDir temp("config-noid");
    const Result<util::AppDirs> empty = util::appDirs("", temp.str());
    CHECK_FALSE(empty.ok());
    CHECK(empty.error().code == ErrorCode::InvalidArgument);
    const Result<util::AppDirs> bad = util::appDirs("../jinam", temp.str());
    CHECK_FALSE(bad.ok());
    CHECK(bad.error().code == ErrorCode::InvalidArgument);
    CHECK(entryCount(temp.path) == 0);   // nic se nevytvorilo
}

TEST_CASE("appDirs: presmerovani parametrem ma prednost pred promennou prostredi") {
    TempDir by_parameter("config-param");
    TempDir by_env("config-env");
    test_support::setEnv(util::kConfigDirEnv, by_env.str());

    const Result<util::AppDirs> a = util::appDirs("ithaca-editor", by_parameter.str());
    REQUIRE(a.ok());
    CHECK(a.value().config_dir == by_parameter.str());
    CHECK(a.value().app == "ithaca-editor");
    CHECK_FALSE(a.value().fallback);

    const Result<util::AppDirs> b = util::appDirs("ithaca-editor");
    REQUIRE(b.ok());
    CHECK(b.value().config_dir == by_env.str());

    test_support::setEnv(util::kConfigDirEnv, "");
}

TEST_CASE("appDirs: presmerovana slozka, do ktere nejde zapsat, je chyba (zadna ticha nahrada)") {
    TempDir temp("config-blocked");
    const Result<util::AppDirs> r = util::appDirs("ithaca-editor", blockedPath(temp, "blocked"));
    CHECK_FALSE(r.ok());
    CHECK(r.error().code == ErrorCode::Io);
}

TEST_CASE("configFile: jmeno souboru zacina identifikatorem aplikace") {
    TempDir temp("config-names");
    const Result<util::AppDirs> dirs = util::appDirs("ithaca-editor", temp.str());
    REQUIRE(dirs.ok());

    const Result<std::string> main_file = util::configFile(dirs.value(), ".json");
    REQUIRE(main_file.ok());
    CHECK(fs::path(main_file.value()).filename() == "ithaca-editor.json");
    CHECK(fs::path(main_file.value()).parent_path() == temp.path);

    const Result<std::string> layout = util::configFile(dirs.value(), ".layout.json");
    REQUIRE(layout.ok());
    CHECK(fs::path(layout.value()).filename() == "ithaca-editor.layout.json");

    CHECK_FALSE(fs::exists(main_file.value()));   // cesta se jen sklada, soubor nevznika
}

TEST_CASE("configFile: chybne pripony a prazdna struktura jsou chyba") {
    TempDir temp("config-suffix");
    const Result<util::AppDirs> dirs = util::appDirs("ithaca-editor", temp.str());
    REQUIRE(dirs.ok());
    CHECK_FALSE(util::configFile(dirs.value(), "").ok());
    CHECK_FALSE(util::configFile(dirs.value(), ".").ok());
    CHECK_FALSE(util::configFile(dirs.value(), "state.json").ok());        // nezacina teckou
    CHECK_FALSE(util::configFile(dirs.value(), "-gui.json").ok());         // pomlcka by splynula s identifikatorem
    CHECK_FALSE(util::configFile(dirs.value(), ".a/b.json").ok());
    CHECK_FALSE(util::configFile(dirs.value(), "...json").ok());
    CHECK(util::configFile(dirs.value(), "").error().code == ErrorCode::InvalidArgument);

    // Struktura, kterou nevydalo appDirs() (bez identifikatoru nebo bez slozky).
    util::AppDirs no_app;
    no_app.config_dir = temp.str();
    CHECK_FALSE(util::configFile(no_app, ".json").ok());
    util::AppDirs no_dir;
    no_dir.app = "ithaca-editor";
    CHECK_FALSE(util::configFile(no_dir, ".json").ok());
}

TEST_CASE("configSubdir: podslozka aplikace se vytvori") {
    TempDir temp("config-subdir");
    const Result<util::AppDirs> dirs = util::appDirs("ithaca-legacy-gui", temp.str());
    REQUIRE(dirs.ok());
    const Result<std::string> presets = util::configSubdir(dirs.value(), ".presets");
    REQUIRE(presets.ok());
    CHECK(fs::is_directory(presets.value()));
    CHECK(fs::path(presets.value()).filename() == "ithaca-legacy-gui.presets");
    CHECK_FALSE(util::configSubdir(dirs.value(), "presets").ok());    // i podslozka musi zacinat teckou
}

TEST_CASE("D6: dve aplikace ve stejne slozce si soubory neprepisou") {
    TempDir temp("config-two-apps");
    const Result<util::AppDirs> player = util::appDirs("ithaca-legacy-gui", temp.str());
    const Result<util::AppDirs> extractor = util::appDirs("sampler-extractor", temp.str());
    REQUIRE(player.ok());
    REQUIRE(extractor.ok());
    CHECK(player.value().config_dir == extractor.value().config_dir);   // slozka je spolecna

    // Obe aplikace ulozi "tutez" sadu souboru: konfiguraci, rozvrzeni okna a log.
    for (const char* suffix : {".json", ".layout.json", ".log"}) {
        const Result<std::string> player_file = util::configFile(player.value(), suffix);
        const Result<std::string> extractor_file = util::configFile(extractor.value(), suffix);
        REQUIRE(player_file.ok());
        REQUIRE(extractor_file.ok());
        CHECK(player_file.value() != extractor_file.value());
        CHECK(endsWith(player_file.value(), std::string("ithaca-legacy-gui") + suffix));
        CHECK(endsWith(extractor_file.value(), std::string("sampler-extractor") + suffix));

        writeFile(player_file.value(), "player");
        writeFile(extractor_file.value(), "extractor");
        CHECK(readFile(player_file.value()) == "player");         // druha aplikace ho neprepsala
        CHECK(readFile(extractor_file.value()) == "extractor");
    }
    CHECK(entryCount(temp.path) == 6);   // 2 aplikace x 3 soubory, nic navic

    // Podslozky se take lisi.
    const Result<std::string> player_presets = util::configSubdir(player.value(), ".presets");
    const Result<std::string> extractor_presets = util::configSubdir(extractor.value(), ".presets");
    REQUIRE(player_presets.ok());
    REQUIRE(extractor_presets.ok());
    CHECK(player_presets.value() != extractor_presets.value());
}

TEST_CASE("D6: aplikace s pribuznymi jmeny se na stejnem souboru potkat nemohou") {
    TempDir temp("config-related");
    // "ithaca-legacy" a "ithaca-legacy-gui": jedno jmeno je predponou druheho.
    const Result<util::AppDirs> base = util::appDirs("ithaca-legacy", temp.str());
    const Result<util::AppDirs> gui = util::appDirs("ithaca-legacy-gui", temp.str());
    REQUIRE(base.ok());
    REQUIRE(gui.ok());

    // Pripona s pomlckou, ktera by dala stejne jmeno jako druha aplikace, se odmitne ...
    CHECK_FALSE(util::configFile(base.value(), "-gui.json").ok());
    CHECK_FALSE(util::configSubdir(base.value(), "-gui").ok());

    // ... a s teckou jsou jmena vzdy ruzna: cast pred prvni teckou je presne identifikator.
    for (const char* suffix : {".json", ".gui.json", ".layout.json"}) {
        const Result<std::string> base_file = util::configFile(base.value(), suffix);
        const Result<std::string> gui_file = util::configFile(gui.value(), suffix);
        REQUIRE(base_file.ok());
        REQUIRE(gui_file.ok());
        CHECK(base_file.value() != gui_file.value());
        const std::string base_name = fs::path(base_file.value()).filename().string();
        const std::string gui_name = fs::path(gui_file.value()).filename().string();
        CHECK(base_name.substr(0, base_name.find('.')) == "ithaca-legacy");
        CHECK(gui_name.substr(0, gui_name.find('.')) == "ithaca-legacy-gui");
    }
    CHECK(fs::path(util::configFile(base.value(), ".gui.json").value()).filename() == "ithaca-legacy.gui.json");
    CHECK(fs::path(util::configFile(gui.value(), ".json").value()).filename() == "ithaca-legacy-gui.json");
}
