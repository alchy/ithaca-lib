// @component gui-tests
// @purpose   Test uloziste vysledku dialogu (vyzvednuti prave jednou, dokonceni z jineho vlakna), klicu motivu, 10 klidnych motivu a stropu jasu 0xEE u novych svetlych motivu.
// @depends   gui, view, util
// @thread    gui
#include <doctest.h>

#include "dialog_results.h"
#include "theme_internal.h"

#include <ithaca/gui/texts.h>
#include <ithaca/gui/theme.h>
#include <ithaca/util/i18n.h>
#include <ithaca/view/style.h>

#include <cstring>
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
    // Zachovani puvodnich indexu 0..5.
    CHECK(static_cast<int>(gui::ThemeId::N1) == 0);
    CHECK(static_cast<int>(gui::ThemeId::M1) == 1);
    CHECK(static_cast<int>(gui::ThemeId::S1) == 2);
    CHECK(static_cast<int>(gui::ThemeId::M2) == 3);
    CHECK(static_cast<int>(gui::ThemeId::M3) == 4);
    CHECK(static_cast<int>(gui::ThemeId::M4) == 5);
    CHECK(gui::kThemeCount == 16);

    for (int i = 0; i < gui::kThemeCount; ++i) {
        const gui::ThemeId id = static_cast<gui::ThemeId>(i);
        CHECK(gui::themeFromKey(gui::themeKey(id)) == id);
        CHECK(std::string(gui::themeLabel(id)).size() > 3);
    }
    CHECK(gui::themeFromKey("unknown") == gui::ThemeId::N1);
    CHECK(gui::themeFromKey("terracotta_dark") == gui::ThemeId::TerracottaDark);
    CHECK(gui::themeFromKey("terracotta_light") == gui::ThemeId::TerracottaLight);
    CHECK(gui::themeFromKey("nocturno_dark") == gui::ThemeId::NocturnoDark);
    CHECK(gui::themeFromKey("nocturno_light") == gui::ThemeId::NocturnoLight);
    CHECK(gui::themeFromKey("niceday_dark") == gui::ThemeId::NiceDayDark);
    CHECK(gui::themeFromKey("niceday_light") == gui::ThemeId::NiceDayLight);
    CHECK(gui::themeFromKey("slate_dark") == gui::ThemeId::SlateDark);
    CHECK(gui::themeFromKey("slate_light") == gui::ThemeId::SlateLight);
    CHECK(gui::themeFromKey("autumn_dark") == gui::ThemeId::AutumnDark);
    CHECK(gui::themeFromKey("autumn_light") == gui::ThemeId::AutumnLight);
    CHECK(static_cast<int>(gui::ThemeId::AutumnDark) == 14);
    CHECK(static_cast<int>(gui::ThemeId::AutumnLight) == 15);

    gui::setTheme(gui::ThemeId::N1);                   // bez kontextu ImGui jen prepne paletu
    CHECK(gui::isDarkTheme());
    gui::setTheme(gui::ThemeId::S1);
    CHECK_FALSE(gui::isDarkTheme());
    CHECK(gui::currentTheme() == gui::ThemeId::S1);

    const gui::ThemeId dark_themes[] = {
        gui::ThemeId::TerracottaDark, gui::ThemeId::NocturnoDark,
        gui::ThemeId::NiceDayDark,    gui::ThemeId::SlateDark,
        gui::ThemeId::AutumnDark,
    };
    for (const gui::ThemeId id : dark_themes) {
        gui::setTheme(id);
        CHECK(gui::isDarkTheme());
    }

    gui::setTheme(gui::ThemeId::N1);
}

TEST_CASE("motivy: deset klidnych motivu (kCalmThemes, isCalmTheme, calmThemeIndex, themeDisplayName)") {
    CHECK(gui::kCalmThemeCount == 10);
    CHECK(gui::kCalmThemes.size() == 10);

    // Umelecke motivy N1..M4 nepatri mezi klidne motivy.
    for (int i = 0; i < 6; ++i) {
        const gui::ThemeId art = static_cast<gui::ThemeId>(i);
        CHECK_FALSE(gui::isCalmTheme(art));
        CHECK(gui::calmThemeIndex(art) == -1);
    }

    // Vsech deset klidnych motivu (vcetne AutumnDark a AutumnLight) je v kCalmThemes presne jednou.
    for (int idx = 0; idx < gui::kCalmThemeCount; ++idx) {
        const gui::ThemeId id = gui::kCalmThemes[static_cast<size_t>(idx)];
        CHECK(gui::isCalmTheme(id));
        CHECK(gui::calmThemeIndex(id) == idx);
    }
    CHECK(gui::isCalmTheme(gui::ThemeId::AutumnDark));
    CHECK(gui::isCalmTheme(gui::ThemeId::AutumnLight));

    // Lokalizace nazvu pres util::i18n: EN i vychozi CZ preklad z gui::addLibraryTranslations().
    util::i18n::clearForTests();
    gui::addLibraryTranslations();
    util::i18n::setLang(util::i18n::Lang::En);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::NocturnoDark), "Nocturno Dark") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::AutumnDark), "Autumn Dark") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::AutumnLight), "Autumn Light") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::N1), gui::themeLabel(gui::ThemeId::N1)) == 0);

    util::i18n::setLang(util::i18n::Lang::Cz);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::NocturnoDark), "Nocturno tmavý") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::TerracottaLight), "Terakota světlý") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::AutumnDark), "Podzim tmavý") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::AutumnLight), "Podzim světlý") == 0);
    for (const gui::ThemeId id : gui::kCalmThemes) {
        const std::string cz = gui::themeDisplayName(id);
        util::i18n::setLang(util::i18n::Lang::En);
        const std::string en = gui::themeDisplayName(id);
        util::i18n::setLang(util::i18n::Lang::Cz);
        CHECK_MESSAGE(cz != en, en);
    }
    util::i18n::clearForTests();
}

TEST_CASE("motivy: nove svetle motivy maji strop jasu <= 0xEE a zadnou #FFFFFF ve vsech rolich") {
    const gui::ThemeId light_themes[] = {
        gui::ThemeId::TerracottaLight,
        gui::ThemeId::NocturnoLight,
        gui::ThemeId::NiceDayLight,
        gui::ThemeId::SlateLight,
        gui::ThemeId::AutumnLight,
    };

    auto check_rgb = [](const char* theme_name, const char* role_name, unsigned rgb) {
        const unsigned r = (rgb >> 16) & 0xFFu;
        const unsigned g = (rgb >> 8) & 0xFFu;
        const unsigned b = rgb & 0xFFu;
        INFO("theme=", theme_name, " role=", role_name, " rgb=0x", std::hex, rgb);
        CHECK(rgb != 0xFFFFFFu);
        CHECK(r <= 0xEEu);
        CHECK(g <= 0xEEu);
        CHECK(b <= 0xEEu);
    };

    for (const gui::ThemeId id : light_themes) {
        gui::setTheme(id);
        CHECK_FALSE(gui::isDarkTheme());
        const char* key = gui::themeKey(id);
        const gui::Palette& p = gui::palette();

        // Kontrola vsech surovych barev palety (platno, povrchy, okraje, texty, akcenty).
        check_rgb(key, "bezel", p.bezel);
        check_rgb(key, "canvas_cool", p.canvas_cool);
        check_rgb(key, "canvas_warm", p.canvas_warm);
        check_rgb(key, "canvas_peach", p.canvas_peach);
        check_rgb(key, "panel", p.panel);
        check_rgb(key, "trough", p.trough);
        check_rgb(key, "hair", p.hair);
        check_rgb(key, "text", p.text);
        check_rgb(key, "text_strong", p.text_strong);
        check_rgb(key, "muted", p.muted);
        check_rgb(key, "faint", p.faint);
        check_rgb(key, "aqua", p.aqua);
        check_rgb(key, "cerulean", p.cerulean);
        check_rgb(key, "apricot", p.apricot);
        check_rgb(key, "rose", p.rose);
        check_rgb(key, "lavender", p.lavender);
        check_rgb(key, "sage", p.sage);
        check_rgb(key, "butter", p.butter);
        check_rgb(key, "coral", p.coral);
        check_rgb(key, "fill", p.fill);
        check_rgb(key, "sunset", p.sunset);

        // Kontrola vsech verejnych roli view::Ink prevedenych pres colorOf(Paint).
        for (uint8_t ink_index = static_cast<uint8_t>(view::Ink::Text);
             ink_index <= static_cast<uint8_t>(view::Ink::Error); ++ink_index) {
            const ImU32 col = gui::colorOf(view::Paint(static_cast<view::Ink>(ink_index)));
            const unsigned r = (col >> IM_COL32_R_SHIFT) & 0xFFu;
            const unsigned g = (col >> IM_COL32_G_SHIFT) & 0xFFu;
            const unsigned b = (col >> IM_COL32_B_SHIFT) & 0xFFu;
            const unsigned rgb = (r << 16) | (g << 8) | b;
            check_rgb(key, "view::Ink", rgb);
        }
    }

    gui::setTheme(gui::ThemeId::N1);
}

TEST_CASE("motivy: deset klidnych motivu (kCalmThemes, isCalmTheme, calmThemeIndex, themeDisplayName)") {
    CHECK(gui::kCalmThemeCount == 10);
    CHECK(gui::kCalmThemes.size() == 10);

    // Umelecke motivy N1..M4 nepatri mezi klidne motivy.
    for (int i = 0; i < 6; ++i) {
        const gui::ThemeId art = static_cast<gui::ThemeId>(i);
        CHECK_FALSE(gui::isCalmTheme(art));
        CHECK(gui::calmThemeIndex(art) == -1);
    }

    // Vsech deset klidnych motivu (vcetne AutumnDark a AutumnLight) je v kCalmThemes presne jednou.
    for (int idx = 0; idx < gui::kCalmThemeCount; ++idx) {
        const gui::ThemeId id = gui::kCalmThemes[static_cast<size_t>(idx)];
        CHECK(gui::isCalmTheme(id));
        CHECK(gui::calmThemeIndex(id) == idx);
    }
    CHECK(gui::isCalmTheme(gui::ThemeId::AutumnDark));
    CHECK(gui::isCalmTheme(gui::ThemeId::AutumnLight));

    // Lokalizace nazvu pres util::i18n: EN i vychozi CZ preklad z gui::addLibraryTranslations().
    util::i18n::clearForTests();
    gui::addLibraryTranslations();
    util::i18n::setLang(util::i18n::Lang::En);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::NocturnoDark), "Nocturno Dark") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::AutumnDark), "Autumn Dark") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::AutumnLight), "Autumn Light") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::N1), gui::themeLabel(gui::ThemeId::N1)) == 0);

    util::i18n::setLang(util::i18n::Lang::Cz);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::NocturnoDark), "Nocturno tmavý") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::TerracottaLight), "Terakota světlý") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::AutumnDark), "Podzim tmavý") == 0);
    CHECK(std::strcmp(gui::themeDisplayName(gui::ThemeId::AutumnLight), "Podzim světlý") == 0);
    for (const gui::ThemeId id : gui::kCalmThemes) {
        const std::string cz = gui::themeDisplayName(id);
        util::i18n::setLang(util::i18n::Lang::En);
        const std::string en = gui::themeDisplayName(id);
        util::i18n::setLang(util::i18n::Lang::Cz);
        CHECK_MESSAGE(cz != en, en);
    }
    util::i18n::clearForTests();
}
