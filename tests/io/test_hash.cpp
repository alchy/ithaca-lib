// @component io-tests
// @purpose   Test otisku (CRC-32 bloku a souboru) a kanonickeho JSON: zapis cisel, razeni klicu, nezavislost na jazyku systemu.
// @depends   io
#include <doctest.h>

#include <ithaca/io/hash.h>
#include <ithaca/io/mem_vfs.h>

#include <clocale>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace ithaca;

namespace {

// Stejna tabulka je v python/tests/test_canonical.py - obe implementace musi dat stejny text.
const std::vector<std::pair<double, std::string>> kNumberCases = {
    {0.0, "0.0"}, {-0.0, "-0.0"}, {1.0, "1.0"}, {-1.0, "-1.0"}, {0.1, "0.1"}, {0.5, "0.5"}, {1.8, "1.8"},
    {100.0, "100.0"}, {123456.789, "123456.789"}, {1e15, "1e+15"}, {999999999999999.0, "999999999999999.0"},
    {1e16, "1e+16"}, {1.5e20, "1.5e+20"}, {0.001, "0.001"}, {0.0001, "0.0001"}, {0.00001, "1e-05"},
    {1e-7, "1e-07"}, {2.5e-10, "2.5e-10"}, {1.5e300, "1.5e+300"}, {5e-324, "5e-324"},
    {1.7976931348623157e308, "1.7976931348623157e+308"}, {0.30000000000000004, "0.30000000000000004"},
    {1.0 / 3.0, "0.3333333333333333"}, {9007199254740992.0, "9.007199254740992e+15"}, {123456789012345.6, "123456789012345.6"},
    {std::numeric_limits<double>::infinity(), "null"}, {-std::numeric_limits<double>::infinity(), "null"},
    {std::numeric_limits<double>::quiet_NaN(), "null"},
};

// Prepne LC_NUMERIC na jazyk s desetinnou carkou; false = zadny takovy na stroji neni.
bool setCommaLocale() {
    for (const char* name : {"cs_CZ.UTF-8", "de_DE.UTF-8", "fr_FR.UTF-8", "cs_CZ", "de_DE", "Czech_Czechia.1250", "German_Germany.1252"}) {
        if (std::setlocale(LC_NUMERIC, name) != nullptr && std::strcmp(std::localeconv()->decimal_point, ",") == 0) return true;
    }
    std::setlocale(LC_NUMERIC, "C");
    return false;
}

}  // namespace

TEST_CASE("hash: otisk bloku je CRC-32 jako 8 malych hexadecimalnich znaku") {
    CHECK(io::hashBytes("", 0) == "00000000");
    CHECK(io::hashText("123456789") == "cbf43926");   // znama kontrolni hodnota CRC-32
    CHECK(io::hashHex(0xABu) == "000000ab");
    CHECK(io::hashHex(0xFFFFFFFFu) == "ffffffff");
}

TEST_CASE("hash: otisk souboru se cte po castech a odpovida otisku bloku") {
    io::MemVfs vfs;
    std::vector<uint8_t> data(2 * 1024 * 1024 + 123);   // vic nez dva bloky po 1 MiB
    for (size_t i = 0; i < data.size(); ++i) data[i] = static_cast<uint8_t>(i * 31u);
    vfs.addFile("/d/big.bin", data);
    vfs.addFile("/d/empty.bin", {});
    const Result<std::string> big = io::hashFile(vfs, "/d/big.bin");
    REQUIRE(big.ok());
    CHECK(big.value() == io::hashBytes(data.data(), data.size()));
    CHECK(io::hashFile(vfs, "/d/empty.bin").valueOr("") == "00000000");
    const Result<std::string> missing = io::hashFile(vfs, "/d/missing.bin");
    REQUIRE_FALSE(missing.ok());
    CHECK(missing.error().code == ErrorCode::NotFound);
}

TEST_CASE("hash: kanonicky zapis cisla - tabulka shodna s Python modulem") {
    for (const auto& [value, expected] : kNumberCases) {
        CAPTURE(expected);
        CHECK(io::canonicalNumber(value) == expected);
    }
}

TEST_CASE("hash: kanonicky zapis cisla se precte zpet na stejnou hodnotu") {
    std::mt19937_64 random(7);
    int checked = 0;
    for (int i = 0; i < 3000; ++i) {
        const uint64_t bits = random();
        double value = 0.0;
        std::memcpy(&value, &bits, sizeof value);
        if (!std::isfinite(value)) continue;
        const std::string text = io::canonicalNumber(value);
        const Result<io::Json> parsed = io::parseJson(text);
        REQUIRE(parsed.ok());
        REQUIRE(parsed.value().is_number_float());
        CHECK(parsed.value().get<double>() == value);
        ++checked;
    }
    CHECK(checked > 2900);
}

TEST_CASE("hash: kanonicky zapis cisla nezavisi na jazyku systemu (desetinna carka)") {
    if (!setCommaLocale()) {
        MESSAGE("na stroji neni jazyk s desetinnou carkou, test se preskakuje");
        return;
    }
    char probe[32];
    std::snprintf(probe, sizeof probe, "%.1f", 1.5);
    CHECK(std::string(probe) == "1,5");   // jazyk je opravdu prepnuty
    for (const auto& [value, expected] : kNumberCases) {
        CAPTURE(expected);
        CHECK(io::canonicalNumber(value) == expected);
    }
    CHECK(io::canonicalJson(io::Json{{"x", 0.25}, {"y", 1e-7}}) == "{\"x\":0.25,\"y\":1e-07}");
    std::setlocale(LC_NUMERIC, "C");
}

TEST_CASE("hash: kanonicky JSON - klice podle bajtu UTF-8, zadne mezery, nejmensi escapovani") {
    io::Json json = io::Json::object();
    json["b"] = {1, 2.5, nullptr, true, false};
    json["a"] = io::Json::object();
    json["Z"] = io::Json::array();
    json["\xc3\xa9"] = "x";   // e s carkou
    json["aa"] = {{"k", "v"}};
    CHECK(io::canonicalJson(json) == "{\"Z\":[],\"a\":{},\"aa\":{\"k\":\"v\"},\"b\":[1,2.5,null,true,false],\"\xc3\xa9\":\"x\"}");

    const std::string text = std::string("a\"b\\c\n\r\t\b\f\x01\x1f\x7f/") + "\xc5\xbelu\xc5\xa5\xf0\x9f\x99\x82";
    CHECK(io::canonicalJson(io::Json(text)) ==
          std::string("\"a\\\"b\\\\c\\n\\r\\t\\b\\f\\u0001\\u001f\x7f/") + "\xc5\xbelu\xc5\xa5\xf0\x9f\x99\x82\"");

    CHECK(io::canonicalJson(io::Json{std::numeric_limits<uint64_t>::max(), std::numeric_limits<int64_t>::min()}) ==
          "[18446744073709551615,-9223372036854775808]");
    CHECK(io::canonicalJson(io::Json{std::nan(""), std::numeric_limits<double>::infinity()}) == "[null,null]");
    CHECK(io::hashJson(io::Json{{"a", 1}}) == io::hashText("{\"a\":1}"));
}

TEST_CASE("hash: kanonicky JSON s odsazenim ma stejne hodnoty, jen bile znaky navic") {
    io::Json json = io::Json::object();
    json["b"] = {1, {{"c", io::Json::array()}}};
    json["a"] = io::Json::object();
    CHECK(io::canonicalJson(json, 2) == "{\n  \"a\": {},\n  \"b\": [\n    1,\n    {\n      \"c\": []\n    }\n  ]\n}");
    const Result<io::Json> back = io::parseJson(io::canonicalJson(json, 2));
    REQUIRE(back.ok());
    CHECK(io::canonicalJson(back.value()) == io::canonicalJson(json));
}

TEST_CASE("hash: kanonicky text se nezmeni zapisem do textu a rozborem zpet") {
    // Otisk hlavicky se pocita pri zapisu z hodnot v pameti a pri kontrole z hodnot prectenych
    // z textu - obe cesty musi dat stejny kanonicky text.
    io::Json json = io::Json::object();
    json["floats"] = {0.1, 1e15, 1e16, 5e-324, 1.7976931348623157e308, -0.0, 100.0, 1.0 / 3.0, 2.5e-10};
    json["ints"] = {0, -1, std::numeric_limits<uint64_t>::max(), std::numeric_limits<int64_t>::min()};
    json["text"] = "\xc5\xbelu\xc5\xa5 \"x\" \n";
    json["nested"] = {{"b", io::Json::array()}, {"a", {{"x", nullptr}}}};
    for (const int indent : {-1, 0, 2}) {
        const Result<io::Json> back = io::parseJson(io::canonicalJson(json, indent));
        REQUIRE(back.ok());
        CHECK(io::canonicalJson(back.value()) == io::canonicalJson(json));
    }
}
