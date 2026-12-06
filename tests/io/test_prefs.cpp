// @component io-tests
// @purpose   Test predvoleb aplikace: soubor <app>.prefs.json ve spolecne slozce, vychozi hodnoty, seznam nedavnych polozek, dve aplikace vedle sebe.
// @depends   io, util
#include <doctest.h>

#include "io_test_dir.h"

#include <ithaca/io/native_vfs.h>
#include <ithaca/io/prefs.h>
#include <ithaca/util/config_dir.h>

#include <string>
#include <vector>

using namespace ithaca;

namespace {

// Slozka konfigurace v docasne slozce testu (NIKDY skutecna uzivatelska slozka).
util::AppDirs dirsFor(const std::string& app, const test_support::TempDir& dir) {
    Result<util::AppDirs> dirs = util::appDirs(app, dir.file("config"));
    REQUIRE(dirs.ok());
    return dirs.take();
}

}  // namespace

TEST_CASE("prefs: soubor se jmenuje <app>.prefs.json a lezi ve spolecne slozce konfigurace") {
    test_support::TempDir dir("io-prefs");
    io::Vfs& vfs = io::nativeVfs();
    const util::AppDirs dirs = dirsFor("ithaca-editor", dir);
    const Result<std::string> path = io::prefsFile(dirs);
    REQUIRE(path.ok());
    CHECK(vfs.filename(path.value()) == "ithaca-editor.prefs.json");
    CHECK(vfs.normalize(vfs.parent(path.value())) == vfs.normalize(dirs.config_dir));
    CHECK(vfs.stat(path.value()).kind == io::FileKind::None);   // cesta soubor nevytvari

    util::AppDirs invalid;
    CHECK_FALSE(io::prefsFile(invalid).ok());
    CHECK(io::prefsFile(invalid).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("prefs: chybejici soubor = vychozi predvolby, ulozene se nactou zpet") {
    test_support::TempDir dir("io-prefs");
    io::Vfs& vfs = io::nativeVfs();
    const util::AppDirs dirs = dirsFor("ithaca-editor", dir);

    // Prvni spusteni: soubor neni, cteni neni chyba.
    Result<io::FlatJson> empty = io::loadPrefsFile(vfs, dirs);
    REQUIRE(empty.ok());
    CHECK(empty.value().all().empty());
    const io::AppPrefs defaults = io::readPrefs(empty.value());
    CHECK(defaults.language == "en");
    CHECK(defaults.theme.empty());
    io::AppPrefs app_defaults;
    app_defaults.language = "cz";
    app_defaults.theme = "n1";
    CHECK(io::readPrefs(empty.value(), app_defaults) == app_defaults);

    // Ulozeni: spolecne predvolby, nedavne polozky a vlastni klic aplikace.
    io::AppPrefs prefs;
    prefs.language = "cz";
    prefs.theme = "dark";
    io::RecentList recent(3);
    recent.push("/banks/a");
    recent.push("/banks/b \"x\"");
    io::FlatJsonWriter writer;
    io::writePrefs(writer, prefs);
    recent.write(writer, "recent");
    writer.i("window.width", 1280);
    REQUIRE(io::savePrefsFile(vfs, dirs, writer).ok());

    const Result<io::FlatJson> loaded = io::loadPrefsFile(vfs, dirs);
    REQUIRE(loaded.ok());
    CHECK(io::readPrefs(loaded.value()) == prefs);
    io::RecentList read_back(3);
    read_back.read(loaded.value(), "recent");
    CHECK(read_back.items() == std::vector<std::string>{"/banks/b \"x\"", "/banks/a"});
    CHECK(loaded.value().i("window.width", 0) == 1280);
}

TEST_CASE("prefs: prazdna hodnota v souboru se nahradi vychozi") {
    const io::FlatJson file = io::FlatJson::parse("{\n  \"language\": \"\",\n  \"theme\": \"light\"\n}");
    const io::AppPrefs prefs = io::readPrefs(file);
    CHECK(prefs.language == "en");
    CHECK(prefs.theme == "light");
}

TEST_CASE("prefs: dve aplikace ve spolecne slozce si soubory neprepisi (rozhodnuti D6)") {
    test_support::TempDir dir("io-prefs");
    io::Vfs& vfs = io::nativeVfs();
    const util::AppDirs editor = dirsFor("ithaca-editor", dir);
    const util::AppDirs player = dirsFor("ithaca-legacy-gui", dir);
    CHECK(vfs.normalize(editor.config_dir) == vfs.normalize(player.config_dir));

    io::FlatJsonWriter editor_writer;
    io::writePrefs(editor_writer, io::AppPrefs{"cz", "dark"});
    io::FlatJsonWriter player_writer;
    io::writePrefs(player_writer, io::AppPrefs{"en", "n1"});
    REQUIRE(io::savePrefsFile(vfs, editor, editor_writer).ok());
    REQUIRE(io::savePrefsFile(vfs, player, player_writer).ok());

    CHECK(io::readPrefs(io::loadPrefsFile(vfs, editor).value()).theme == "dark");
    CHECK(io::readPrefs(io::loadPrefsFile(vfs, player).value()).theme == "n1");
    CHECK(io::prefsFile(editor).value() != io::prefsFile(player).value());
}

TEST_CASE("prefs: seznam nedavnych polozek - nejnovejsi prvni, bez opakovani, omezena delka") {
    io::RecentList recent(3);
    recent.push("a");
    recent.push("b");
    recent.push("");    // prazdna se ignoruje
    recent.push("a");   // opakovana se presune na zacatek
    CHECK(recent.items() == std::vector<std::string>{"a", "b"});
    recent.push("c");
    recent.push("d");
    CHECK(recent.items() == std::vector<std::string>{"d", "c", "a"});

    io::RecentList none(0);
    none.push("a");
    CHECK(none.items().empty());
}
