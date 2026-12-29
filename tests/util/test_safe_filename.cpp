// @component util-tests
// @purpose   Test util/safe_filename.h: ochrana proti path traversal, Windows rezervam, zakazanym znakum, Unicode BiDi RLO a kraceni na UTF-8 hranici.
// @depends   util
#include <doctest.h>

#include <ithaca/util/safe_filename.h>
#include <ithaca/util/utf8.h>

#include <string>

using namespace ithaca;

TEST_CASE("safe_filename: odstraneni cest, sekvenci '..' a zakazanych znaku") {
    CHECK(util::sanitizeFilename("../../etc/passwd") == "passwd");
    CHECK(util::sanitizeFilename(R"(C:\Users\alice\secret\report.pdf)") == "report.pdf");
    CHECK(util::sanitizeFilename("a/b\\c:d*e?f\"g<h>i|j.txt") == "c_d_e_f_g_h_i_j.txt");
    CHECK(util::sanitizeFilename("foo..bar...baz.txt") == "foo_bar_baz.txt");
    CHECK(util::sanitizeFilename("...  hidden.txt  ...") == "hidden.txt");
    CHECK(util::sanitizeFilename(std::string("a\x01\x1F\x7F" "b.txt")) == "a___b.txt");
}

TEST_CASE("safe_filename: ochrana pred rezervovanymi jmeny Windows") {
    CHECK(util::sanitizeFilename("CON") == "_CON");
    CHECK(util::sanitizeFilename("con") == "_con");
    CHECK(util::sanitizeFilename("NUL.txt") == "_NUL.txt");
    CHECK(util::sanitizeFilename("PRN.tar.gz") == "_PRN.tar.gz");
    CHECK(util::sanitizeFilename("AUX") == "_AUX");
    CHECK(util::sanitizeFilename("COM1 .log") == "_COM1 .log");
    CHECK(util::sanitizeFilename("lpt9.bin") == "_lpt9.bin");
    // Ne-rezervovana jmena zustavaji bez podtrzitka.
    CHECK(util::sanitizeFilename("CONSOLE.txt") == "CONSOLE.txt");
    CHECK(util::sanitizeFilename("COM10.txt") == "COM10.txt");
}

TEST_CASE("safe_filename: ochrana pred Unicode BiDi RLO a dalsimi BiDi ridicimi znaky") {
    // RLO U+202E ("invoice<RLO>gpj.exe" se nesmi maskovat jako .jpg; RLO je odstranen).
    const std::string rlo_attack = "invoice\xE2\x80\xAE" "gpj.exe";
    const std::string safe = util::sanitizeFilename(rlo_attack);
    CHECK(safe == "invoicegpj.exe");
    CHECK(safe.find("\xE2\x80\xAE") == std::string::npos);

    // LRE..RLO (U+202A..U+202E), LRI..PDI (U+2066..U+2069), LRM/RLM (U+200E/200F), ALM (U+061C).
    const std::string bidi_all =
        "\xD8\x9C" "\xE2\x80\x8E" "\xE2\x80\x8F"
        "\xE2\x80\xAA" "\xE2\x80\xAB" "\xE2\x80\xAC" "\xE2\x80\xAD" "\xE2\x80\xAE"
        "\xE2\x81\xA6" "\xE2\x81\xA7" "\xE2\x81\xA8" "\xE2\x81\xA9"
        "clean.png";
    CHECK(util::sanitizeFilename(bidi_all) == "clean.png");
}

TEST_CASE("safe_filename: UTF-8 hranice, zachovani pripony a fallback") {
    // Prazdny nebo jen nepovoleny vstup -> fallback.
    CHECK(util::sanitizeFilename("") == "file");
    CHECK(util::sanitizeFilename("   ") == "file");
    CHECK(util::sanitizeFilename(".") == "file");
    CHECK(util::sanitizeFilename("..") == "file");
    CHECK(util::sanitizeFilename("...") == "file");
    CHECK(util::sanitizeFilename("   ", {.fallback = "attachment"}) == "attachment");
    CHECK(util::sanitizeFilename("\xE2\x80\xAE", {.fallback = "attachment"}) == "attachment");

    // Kraceni se zachovanim pripony na hranici UTF-8 (ceske znaky 2 B a emoji 4 B).
    const std::string cz_long = "žluťoučký_kůň_úpěl_ďábelské_ódy.pdf";
    const std::string trunc = util::sanitizeFilename(cz_long, {.max_bytes = 20});
    CHECK(trunc.size() <= 20);
    CHECK(util::isValidUtf8(trunc));
    CHECK(trunc.ends_with(".pdf"));

    const std::string emoji_name = "\xF0\x9F\x94\x92\xF0\x9F\x94\x92\xF0\x9F\x94\x92.bin";
    const std::string trunc_emoji = util::sanitizeFilename(emoji_name, {.max_bytes = 10});
    CHECK(trunc_emoji.size() <= 10);
    CHECK(util::isValidUtf8(trunc_emoji));
    CHECK(trunc_emoji.ends_with(".bin"));

    // Kraceni, ktere by odhalilo Windows rezervu ("CON_dlouhe" na 3 B).
    const std::string tricky = util::sanitizeFilename("CON_dlouhe", {.max_bytes = 3});
    CHECK(tricky.size() <= 3);
    CHECK(tricky != "CON");
}
