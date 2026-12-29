// @component util-tests
// @purpose   Test util/utf8.h: RFC 3629 validace, kraceni, pocitani codepointu a deterministicka NFC normalizace (Latin, Greek, Cyrillic, Hangul, Kana, singletons, CCC, Into varianta).
// @depends   util
#include <doctest.h>

#include <ithaca/util/utf8.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

using namespace ithaca;

TEST_CASE("utf8: prisna validace podle RFC 3629") {
    CHECK(util::isValidUtf8(""));
    CHECK(util::isValidUtf8("ASCII 123"));
    CHECK(util::isValidUtf8("Příliš žluťoučký kůň úpěl ďábelské ódy"));
    CHECK(util::isValidUtf8("\xF0\x9F\x94\x92"));             // U+1F512 (4 bajty)
    CHECK(util::isValidUtf8("\xF4\x8F\xBF\xBF"));             // U+10FFFF (max platny)

    // Neplatne sekvence: overlong, surrogaty, > U+10FFFF, osirele pokracovani, urezany konec.
    CHECK_FALSE(util::isValidUtf8("\xC0\xAF"));               // overlong '/'
    CHECK_FALSE(util::isValidUtf8("\xC1\xBF"));               // overlong
    CHECK_FALSE(util::isValidUtf8("\xE0\x80\xAF"));           // 3B overlong
    CHECK_FALSE(util::isValidUtf8("\xE0\x9F\xBF"));           // 3B overlong hranice
    CHECK_FALSE(util::isValidUtf8("\xED\xA0\x80"));           // U+D800 (surrogate start)
    CHECK_FALSE(util::isValidUtf8("\xED\xBF\xBF"));           // U+DFFF (surrogate end)
    CHECK_FALSE(util::isValidUtf8("\xF0\x80\x80\xAF"));       // 4B overlong
    CHECK_FALSE(util::isValidUtf8("\xF4\x90\x80\x80"));       // U+110000 (nad maximem)
    CHECK_FALSE(util::isValidUtf8("\x80"));                   // osirely continuation byte
    CHECK_FALSE(util::isValidUtf8("\xC3"));                   // usekly 2B znak
    CHECK_FALSE(util::isValidUtf8("\xE2\x82"));               // usekly 3B znak
    CHECK_FALSE(util::isValidUtf8("\xF0\x9F\x94"));           // usekly 4B znak
}

TEST_CASE("utf8: utf8PrefixSize, utf8TruncateBytes a utf8CodepointCount") {
    // "č" (2 B) + "a" (1 B) + "€" (3 B) + "🔒" (4 B) = 10 B, 4 codepointy.
    const std::string text = "\xC4\x8D" "a" "\xE2\x82\xAC" "\xF0\x9F\x94\x92";
    REQUIRE(text.size() == 10);

    CHECK(util::utf8PrefixSize(text, 0) == 0);
    CHECK(util::utf8PrefixSize(text, 1) == 2);
    CHECK(util::utf8PrefixSize(text, 2) == 3);
    CHECK(util::utf8PrefixSize(text, 3) == 6);
    CHECK(util::utf8PrefixSize(text, 4) == 10);
    CHECK(util::utf8PrefixSize(text, 99) == 10);

    CHECK(util::utf8TruncateBytes(text, 0) == 0);
    CHECK(util::utf8TruncateBytes(text, 1) == 0);   // uprostred "č"
    CHECK(util::utf8TruncateBytes(text, 2) == 2);
    CHECK(util::utf8TruncateBytes(text, 5) == 3);   // uprostred "€"
    CHECK(util::utf8TruncateBytes(text, 6) == 6);
    CHECK(util::utf8TruncateBytes(text, 9) == 6);   // uprostred "🔒"
    CHECK(util::utf8TruncateBytes(text, 10) == 10);

    const auto count = util::utf8CodepointCount(text);
    REQUIRE(count.ok());
    CHECK(count.value() == 4);

    CHECK(util::utf8CodepointCount("\xED\xA0\x80").error().code == ErrorCode::Format);
}

TEST_CASE("utf8: deterministicka NFC normalizace (Latin, Greek, Cyrillic, Hangul, Kana, singletons, CCC)") {
    // Cestina NFD -> NFC: "e" + U+0301 -> "é", "c" + U+030C -> "č", "u" + U+030A -> "ů".
    const std::string cz_nfd = "e\xCC\x81" "c\xCC\x8C" "u\xCC\x8A";
    const std::string cz_nfc = "\xC3\xA9\xC4\x8D\xC5\xAF";
    const auto r_cz = util::normalizeUtf8Nfc(cz_nfd);
    REQUIRE(r_cz.ok());
    CHECK(r_cz.value() == cz_nfc);

    // Idempotence: NFC -> NFC.
    const auto r_idem = util::normalizeUtf8Nfc(cz_nfc);
    REQUIRE(r_idem.ok());
    CHECK(r_idem.value() == cz_nfc);

    // Nemcina: "u" + U+0308 -> "ü", "A" + U+0308 -> "Ä".
    const auto r_de = util::normalizeUtf8Nfc("u\xCC\x88" "A\xCC\x88");
    REQUIRE(r_de.ok());
    CHECK(r_de.value() == "\xC3\xBC\xC3\x84");

    // Rectina: alpha (U+03B1) + acute (U+0301) -> U+03AC.
    const auto r_gr = util::normalizeUtf8Nfc("\xCE\xB1\xCC\x81");
    REQUIRE(r_gr.ok());
    CHECK(r_gr.value() == "\xCE\xAC");

    // Azbuka: И (U+0418) + breve (U+0306) -> Й (U+0419).
    const auto r_cy = util::normalizeUtf8Nfc("\xD0\x98\xCC\x86");
    REQUIRE(r_cy.ok());
    CHECK(r_cy.value() == "\xD0\x99");

    // Hangul: U+1112 (ᄒ) + U+1161 (ᅡ) + U+11AB (ᆫ) -> U+D55C (한).
    const auto r_hg = util::normalizeUtf8Nfc("\xE1\x84\x92\xE1\x85\xA1\xE1\x86\xAB");
    REQUIRE(r_hg.ok());
    CHECK(r_hg.value() == "\xED\x95\x9C");

    // Hiragana: か (U+304B) + dakuten (U+3099) -> が (U+304C).
    const auto r_kana = util::normalizeUtf8Nfc("\xE3\x81\x8B\xE3\x82\x99");
    REQUIRE(r_kana.ok());
    CHECK(r_kana.value() == "\xE3\x81\x8C");

    // Singletony: Angstrom U+212B -> U+00C5 (Å), Kelvin U+212A -> 'K', Ohm U+2126 -> Ω (U+03A9).
    const auto r_sing = util::normalizeUtf8Nfc("\xE2\x84\xAB\xE2\x84\xAA\xE2\x84\xA6");
    REQUIRE(r_sing.ok());
    CHECK(r_sing.value() == "\xC3\x85K\xCE\xA9");

    // CCC poradi: A + circumflex (U+0302, CCC=230) + dot below (U+0323, CCC=220)
    // se preusporada na A + U+0323 + U+0302 -> Ạ + U+0302 -> Ậ (U+1EAC).
    const auto r_ccc = util::normalizeUtf8Nfc("A\xCC\x82\xCC\xA3");
    REQUIRE(r_ccc.ok());
    CHECK(r_ccc.value() == "\xE1\xBA\xAC");

    // Blokovani stejnou CCC: e + U+030D (CCC=230, nesklada se) + U+0301 (CCC=230) se NESMI slozit na é.
    const std::string blocked = "e\xCC\x8D\xCC\x81";
    const auto r_blk = util::normalizeUtf8Nfc(blocked);
    REQUIRE(r_blk.ok());
    CHECK(r_blk.value() == blocked);

    // Neplatne UTF-8 -> Format.
    CHECK(util::normalizeUtf8Nfc("\xFF\xFE").error().code == ErrorCode::Format);
}

TEST_CASE("utf8: utf8NfcEncodedSize a normalizeUtf8NfcInto bez heap vystupu") {
    const std::string nfd = "heslo-e\xCC\x81-c\xCC\x8C";
    const std::string expected = "heslo-\xC3\xA9-\xC4\x8D";

    const auto sz = util::utf8NfcEncodedSize(nfd);
    REQUIRE(sz.ok());
    CHECK(sz.value() == expected.size());

    std::vector<uint8_t> out(sz.value(), 0xAA);
    const auto written = util::normalizeUtf8NfcInto(nfd, out);
    REQUIRE(written.ok());
    CHECK(written.value() == expected.size());
    CHECK(std::string(reinterpret_cast<const char*>(out.data()), written.value()) == expected);

    // Kratky buffer -> InvalidArgument a bezpecne vynulovani output.
    std::vector<uint8_t> small(sz.value() - 1, 0x77);
    CHECK(util::normalizeUtf8NfcInto(nfd, small).error().code == ErrorCode::InvalidArgument);
    CHECK(small == std::vector<uint8_t>(small.size(), 0x00));

    // Neplatne UTF-8 -> Format a vynulovani output.
    std::vector<uint8_t> bad_out(16, 0x55);
    CHECK(util::normalizeUtf8NfcInto("\xC0\xAF", bad_out).error().code == ErrorCode::Format);
    CHECK(bad_out == std::vector<uint8_t>(16, 0x00));
}
