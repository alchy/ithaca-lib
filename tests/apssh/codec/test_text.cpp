// @component apssh_codec-tests
// @purpose   Test prevodu hex <-> bajty a kontroly a kraceni UTF-8.
// @depends   apssh_codec
#include <doctest.h>

#include <ithaca/apssh/codec/text.h>

#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::apssh::codec;

TEST_CASE("hex: mala a velka pismena, prevod zpet") {
    const std::vector<uint8_t> bytes = {0x00, 0x1F, 0xA0, 0xFF};
    CHECK(toHexLower(bytes) == "001fa0ff");
    CHECK(toHexUpper(bytes) == "001FA0FF");
    CHECK(toHexLower({}).empty());

    const Result<std::vector<uint8_t>> lower = fromHex("001fa0ff");
    const Result<std::vector<uint8_t>> upper = fromHex("001FA0FF");
    REQUIRE(lower.ok());
    REQUIRE(upper.ok());
    CHECK(lower.value() == bytes);
    CHECK(upper.value() == bytes);
    REQUIRE(fromHex("").ok());
    CHECK(fromHex("").value().empty());
}

TEST_CASE("hex: lichy pocet znaku a jiny znak je chyba Format") {
    CHECK(fromHex("abc").error().code == ErrorCode::Format);
    CHECK(fromHex("zz").error().code == ErrorCode::Format);
    CHECK(fromHex("0 ").error().code == ErrorCode::Format);
    CHECK(fromHex("0x10").error().code == ErrorCode::Format);
}

TEST_CASE("UTF-8: platne a neplatne texty") {
    CHECK(isValidUtf8(""));
    CHECK(isValidUtf8("PC-pracovna"));
    CHECK(isValidUtf8("Tom\xC3\xA1\xC5\xA1\xC5\xAFv po\xC4\x8D\xC3\xADta\xC4\x8D"));
    CHECK(isValidUtf8("\xE2\x80\xA6"));           // U+2026
    CHECK(isValidUtf8("\xF0\x9F\x98\x80"));       // U+1F600
    CHECK(isValidUtf8("\xEF\xBF\xBF"));           // U+FFFF
    CHECK(isValidUtf8("\xF4\x8F\xBF\xBF"));       // U+10FFFF
    CHECK(isValidUtf8(std::string("a\0b", 3)));   // U+0000 je platny znak

    CHECK_FALSE(isValidUtf8("\x80"));             // osamely pokracovaci bajt
    CHECK_FALSE(isValidUtf8("\xC3"));             // nedokonceny znak
    CHECK_FALSE(isValidUtf8("\xC0\xAF"));         // delsi tvar
    CHECK_FALSE(isValidUtf8("\xC1\xBF"));
    CHECK_FALSE(isValidUtf8("\xE0\x80\x80"));     // delsi tvar U+0000
    CHECK_FALSE(isValidUtf8("\xED\xA0\x80"));     // nahradni par
    CHECK_FALSE(isValidUtf8("\xF0\x80\x80\x80")); // delsi tvar
    CHECK_FALSE(isValidUtf8("\xF4\x90\x80\x80")); // nad U+10FFFF
    CHECK_FALSE(isValidUtf8("\xF5\x80\x80\x80"));
    CHECK_FALSE(isValidUtf8("\xFF"));
    CHECK_FALSE(isValidUtf8("a\xE2\x80"));        // konec uprostred znaku
}

TEST_CASE("UTF-8: delka prvnich N znaku Unicode") {
    const std::string text = "a\xC5\xBE\xE2\x80\xA6\xF0\x9F\x98\x80z";   // a, U+017E, U+2026, U+1F600, z
    CHECK(utf8PrefixSize(text, 0) == 0);
    CHECK(utf8PrefixSize(text, 1) == 1);
    CHECK(utf8PrefixSize(text, 2) == 3);
    CHECK(utf8PrefixSize(text, 3) == 6);
    CHECK(utf8PrefixSize(text, 4) == 10);
    CHECK(utf8PrefixSize(text, 5) == 11);
    CHECK(utf8PrefixSize(text, 100) == 11);
    CHECK(utf8PrefixSize("", 5) == 0);
    // U neplatneho textu konci pred vadnym bajtem.
    CHECK(utf8PrefixSize("ab\xFFzz", 10) == 2);
}
