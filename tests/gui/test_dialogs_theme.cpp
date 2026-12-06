// @component gui-tests
// @purpose   Test uloziste vysledku dialogu (vyzvednuti prave jednou, dokonceni z jineho vlakna) a klicu motivu.
// @depends   gui
// @thread    gui
#include <doctest.h>

#include "dialog_results.h"

#include <ithaca/gui/theme.h>

#include <string>
#include <thread>
#include <vector>

using namespace ithaca;

TEST_CASE("dialogy: vysledek se vyzvedne prave jednou") {
    gui::DialogResults results;
    const view::DialogId first = results.begin();
    const view::DialogId second = results.begin();
    CHECK(first != 0);
    CHECK(second != first);
    CHECK(results.pending() == 2);

    std::vector<std::string> paths = {"stale"};
    CHECK_FALSE(results.take(first, paths));           // uzivatel jeste nevybral
    CHECK(paths.size() == 1);                          // vystup zustal nedotceny

    results.complete(first, {"/tmp/a.wav", "/tmp/b.wav"});
    results.complete(first, {"/tmp/ignored.wav"});     // druhe dokonceni se ignoruje
    REQUIRE(results.take(first, paths));
    CHECK(paths == std::vector<std::string>{"/tmp/a.wav", "/tmp/b.wav"});
    CHECK_FALSE(results.take(first, paths));           // podruhe uz ne

    results.complete(second, {});                      // prazdny seznam = uzivatel zrusil
    REQUIRE(results.take(second, paths));
    CHECK(paths.empty());
    CHECK(results.pending() == 0);
    CHECK_FALSE(results.take(12345, paths));           // nezname cislo
    results.complete(12345, {"x"});                    // nezname cislo se ignoruje
    CHECK(results.pending() == 0);
}

TEST_CASE("dialogy: dokonceni smi prijit z jineho vlakna") {
    gui::DialogResults results;
    const view::DialogId id = results.begin();
    std::thread system_thread([&results, id] { results.complete(id, {"/tmp/from-thread.png"}); });
    system_thread.join();
    std::vector<std::string> paths;
    REQUIRE(results.take(id, paths));
    CHECK(paths.front() == "/tmp/from-thread.png");
}

TEST_CASE("motivy: klic tam a zpet, tmavy a svetly motiv") {
    for (int i = 0; i < gui::kThemeCount; ++i) {
        const gui::ThemeId id = static_cast<gui::ThemeId>(i);
        CHECK(gui::themeFromKey(gui::themeKey(id)) == id);
        CHECK(std::string(gui::themeLabel(id)).size() > 3);
    }
    CHECK(gui::themeFromKey("unknown") == gui::ThemeId::N1);

    gui::setTheme(gui::ThemeId::N1);                   // bez kontextu ImGui jen prepne paletu
    CHECK(gui::isDarkTheme());
    gui::setTheme(gui::ThemeId::S1);
    CHECK_FALSE(gui::isDarkTheme());
    CHECK(gui::currentTheme() == gui::ThemeId::S1);
    gui::setTheme(gui::ThemeId::N1);
}
