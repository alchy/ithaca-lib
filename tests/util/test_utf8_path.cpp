// @component util-tests
// @purpose   Test prevodu cest UTF-8: znaky mimo ASCII, zapis a cteni souboru v takove slozce.
// @depends   util
//
// Prevzato z ithaca-legacy (tests/test_unicode_paths.cpp) bez casti, ktere patri hudebnim modulum.
#include <doctest.h>

#include <ithaca/util/utf8_path.h>

#include "util_test_dir.h"

#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
using namespace ithaca;

namespace {
// Japonske znaky (katakana "piano"), slovo "banky", ceske z s hackem a emoji klaviru - v UTF-8.
const char* kUnicodeName = "\xE3\x83\x94\xE3\x82\xA2\xE3\x83\x8E banky \xC5\xBE \xF0\x9F\x8E\xB9";
}  // namespace

TEST_CASE("proces pracuje v UTF-8 (na Windows diky manifestu)") {
    CHECK(util::processIsUtf8());
}

TEST_CASE("u8path / u8str: obousmerny prevod beze ztraty") {
    const std::string text = std::string("x/") + kUnicodeName + "/a.wav";
    CHECK(util::u8str(util::u8path(text)) == text);
    CHECK(util::u8str(util::u8path("")) == "");
}

TEST_CASE("cesta se znaky mimo ASCII: slozka, zapis a cteni souboru") {
    test_support::TempDir temp("utf8");
    const fs::path dir = temp.path / util::u8path(kUnicodeName);
    std::error_code ec;
    fs::create_directories(dir, ec);
    REQUIRE_FALSE(ec);

    const std::string file_utf8 = util::u8str(dir / util::u8path("\xC5\xA1umava.txt"));   // "sumava.txt" se s s hackem
    {
        std::ofstream out(util::u8path(file_utf8), std::ios::binary);
        out << "obsah";
    }
    CHECK(fs::exists(util::u8path(file_utf8)));
    std::ifstream in(util::u8path(file_utf8), std::ios::binary);
    std::string content;
    in >> content;
    CHECK(content == "obsah");
    CHECK(file_utf8.find(kUnicodeName) != std::string::npos);
}

TEST_CASE("requireProcessUtf8 a ConsoleUtf8: testovaci program je v UTF-8, konzole se vrati") {
    CHECK(util::requireProcessUtf8("test_utf8_path", false));
    {
        const util::ConsoleUtf8 console;   // bez konzole (ctest) nic nedela; s konzoli ji prepne a vrati
    }
    CHECK(util::processIsUtf8());
}
