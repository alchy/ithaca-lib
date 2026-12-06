// @component io-tests
// @purpose   Test plocheho JSON: tolerantni cteni, escapovani, zapis v poradi pridani, atomicke ulozeni.
// @depends   io
#include <doctest.h>

#include <ithaca/io/flat_json.h>
#include <ithaca/io/json_file.h>
#include <ithaca/io/mem_vfs.h>

#include <string>

using namespace ithaca;

TEST_CASE("flat_json: cteni retezcu, cisel a bool s vychozimi hodnotami") {
    const io::FlatJson json = io::FlatJson::parse(R"({
  "theme": "dark",
  "dsp.AGC.target_rms": 0.25,
  "block": 256,
  "rt": true,
  "off": false,
  "one": 1
})");
    CHECK(json.str("theme") == "dark");
    CHECK(json.f("dsp.AGC.target_rms", 0.0f) == doctest::Approx(0.25f));
    CHECK(json.i("block", 0) == 256);
    CHECK(json.b("rt", false));
    CHECK_FALSE(json.b("off", true));
    CHECK(json.b("one", false));
    CHECK(json.has("theme"));
    CHECK_FALSE(json.has("neni"));
    CHECK(json.str("neni", "vychozi") == "vychozi");
    CHECK(json.i("neni", 7) == 7);
    CHECK(json.f("neni", 1.5f) == 1.5f);
    CHECK(json.b("neni", true));
    CHECK(json.all().size() == 6u);
}

TEST_CASE("flat_json: jedna vadna hodnota nezahodi zbytek souboru") {
    const io::FlatJson json = io::FlatJson::parse("{\n  \"gain\": abc,\n  \"block\": 12x,\n  \"huge\": 99999999999999999999,\n  \"theme\": \"light\"\n}");
    CHECK(json.f("gain", 0.5f) == 0.5f);      // vadne cislo -> vychozi hodnota, zadna vyjimka
    CHECK(json.i("gain", 3) == 3);
    CHECK(json.i("block", 0) == 12);          // cislo na zacatku se pouzije (jako std::stoi)
    CHECK(json.i("huge", -1) == -1);          // mimo rozsah
    CHECK(json.str("theme") == "light");

    // Zkraceny soubor: co se stihlo precist, plati.
    const io::FlatJson cut = io::FlatJson::parse("{ \"a\": 1,\n \"b\": \"text");
    CHECK(cut.i("a", 0) == 1);
    CHECK(cut.str("b") == "text");
    CHECK(io::FlatJson::parse("").all().empty());
    CHECK(io::FlatJson::parse("uplny nesmysl").all().empty());
}

TEST_CASE("flat_json: escapovani tam a zpet vcetne ridicich znaku a Unicode") {
    const std::string tricky = "radek1\nradek2\t\"uvozovky\" \\ lomitko \x01 žluť";
    io::FlatJsonWriter writer;
    writer.str("text", tricky);
    writer.str("klic s \"uvozovkou\"", "x");
    const std::string text = writer.text();
    for (const char c : text) {
        if (c != '\n') CHECK(static_cast<unsigned char>(c) >= 0x20);   // zadny syrovy ridici znak
    }
    CHECK(text.find("\\u0001") != std::string::npos);
    CHECK(io::FlatJson::parse(text).str("text") == tricky);
    CHECK(io::parseJson(text).ok());   // vystup je platny JSON i pro prisny parser

    const io::FlatJson unicode = io::FlatJson::parse(R"({"a": "\u017elu\u0165", "b": "\ud83d\ude00", "c": "\/x"})");
    CHECK(unicode.str("a") == "žluť");
    CHECK(unicode.str("b") == "\xF0\x9F\x98\x80");   // nahradni par -> jeden znak U+1F600
    CHECK(unicode.str("c") == "/x");
    CHECK(io::jsonQuote("a\"b") == "\"a\\\"b\"");
}

TEST_CASE("flat_json: zapis drzi poradi pridani a nema visici carku") {
    io::FlatJsonWriter writer;
    writer.str("z", "posledni v abecede, prvni v souboru");
    writer.i("count", -5);
    writer.num("ratio", 0.5);
    writer.b("flag", true);
    CHECK(writer.text() == "{\n  \"z\": \"posledni v abecede, prvni v souboru\",\n  \"count\": -5,\n  \"ratio\": 0.5,\n  \"flag\": true\n}\n");
    CHECK(io::FlatJsonWriter().text() == "{\n}\n");
}

TEST_CASE("flat_json: ulozeni a nacteni pres Vfs, chyba zapisu necha puvodni soubor") {
    io::MemVfs vfs;
    io::FlatJsonWriter writer;
    writer.str("lang", "cs");
    writer.i("recent.0", 3);
    REQUIRE(writer.save(vfs, "/cfg/state.json").ok());
    const Result<io::FlatJson> loaded = io::FlatJson::load(vfs, "/cfg/state.json");
    REQUIRE(loaded.ok());
    CHECK(loaded.value().str("lang") == "cs");
    CHECK(loaded.value().i("recent.0", 0) == 3);

    CHECK(io::FlatJson::load(vfs, "/cfg/neni.json").error().code == ErrorCode::NotFound);
    CHECK(writer.save(vfs, "").code == ErrorCode::InvalidArgument);

    vfs.setCommitHook([](const std::string&) { return false; });   // plny disk
    io::FlatJsonWriter other;
    other.str("lang", "en");
    CHECK(other.save(vfs, "/cfg/state.json").code == ErrorCode::Io);
    CHECK(io::FlatJson::load(vfs, "/cfg/state.json").value().str("lang") == "cs");
}
