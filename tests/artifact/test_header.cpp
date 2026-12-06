// @component artifact-tests
// @purpose   Test hlavicky artefaktu: rozbor, povinna pole, poskozene a zkracene soubory, verze formatu, aktualnost.
// @depends   artifact, io
#include <doctest.h>

#include <ithaca/artifact/artifact.h>
#include <ithaca/io/hash.h>
#include <ithaca/io/mem_vfs.h>

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

const char* kValidHeader = R"({
  "artifact": 1,
  "format": "ithaca-eye-fit",
  "version": 2,
  "revision": 57,
  "status": "draft",
  "updated": "2026-12-06T10:21:44Z",
  "fingerprint": "r57-3b9f02c1",
  "producer": { "module": "eye", "module_version": "0.3.0", "app": "ithaca-editor", "lib": "0.1.0" },
  "inputs": [
    { "role": "tracking", "format": "ithaca-head-tracking", "version": 1,
      "path": "../tracking/tracking.artifact.json", "revision": 17, "fingerprint": "r17-77a0e4d2" }
  ],
  "files": [
    { "name": "lid_curves", "path": "eye.r57.lid_curves.msgpack", "bytes": 48213, "fingerprint": "c01a55e0" }
  ],
  "data": { "frames_used": 42, "error_px": 1.8 }
})";

// Hlavicka s jednim polem zmenenym / odebranym.
std::string headerWith(const std::string& key, const io::Json* value) {
    io::Json json = io::parseJson(kValidHeader).take();
    if (value == nullptr) {
        json.erase(key);
    } else {
        json[key] = *value;
    }
    return io::dumpJson(json);
}

artifact::Header headerFor(const std::string& format, const std::string& fingerprint) {
    artifact::Header header;
    header.format = format;
    header.version = 1;
    header.revision = 1;
    header.fingerprint = fingerprint;
    return header;
}

}  // namespace

TEST_CASE("header: platna hlavicka se rozebere do vsech poli") {
    const Result<artifact::Header> parsed = artifact::parseHeader(kValidHeader);
    REQUIRE(parsed.ok());
    const artifact::Header& header = parsed.value();
    CHECK(header.format == "ithaca-eye-fit");
    CHECK(header.version == 2);
    CHECK(header.revision == 57u);
    CHECK(header.status == artifact::State::Draft);
    CHECK(header.updated == "2026-12-06T10:21:44Z");
    CHECK(header.fingerprint == "r57-3b9f02c1");
    CHECK(header.producer.module == "eye");
    CHECK(header.producer.app == "ithaca-editor");
    REQUIRE(header.inputs.size() == 1u);
    CHECK(header.inputs[0].role == "tracking");
    CHECK(header.inputs[0].revision == 17u);
    CHECK(header.inputs[0].fingerprint == "r17-77a0e4d2");
    REQUIRE(header.files.size() == 1u);
    CHECK(header.files[0].name == "lid_curves");
    CHECK(header.files[0].bytes == 48213u);
    CHECK(header.data["frames_used"] == 42);
}

TEST_CASE("header: prevod na JSON a zpet zachova obsah") {
    const artifact::Header header = artifact::parseHeader(kValidHeader).take();
    const Result<artifact::Header> again = artifact::parseHeader(io::dumpJson(artifact::headerToJson(header)));
    REQUIRE(again.ok());
    CHECK(artifact::headerToJson(again.value()) == artifact::headerToJson(header));
    CHECK(again.value().files[0].path == "eye.r57.lid_curves.msgpack");
}

TEST_CASE("header: nepovinna pole smeji chybet") {
    const Result<artifact::Header> minimal = artifact::parseHeader(
        R"({"artifact": 1, "format": "x", "version": 1, "revision": 1, "status": "final", "fingerprint": "r1-00000000"})");
    REQUIRE(minimal.ok());
    CHECK(minimal.value().status == artifact::State::Final);
    CHECK(minimal.value().inputs.empty());
    CHECK(minimal.value().files.empty());
    CHECK(minimal.value().data.is_object());
}

TEST_CASE("header: chybejici povinne pole je chyba Format se jmenem pole") {
    for (const char* key : {"artifact", "format", "version", "revision", "status", "fingerprint"}) {
        CAPTURE(std::string(key));
        const Result<artifact::Header> parsed = artifact::parseHeader(headerWith(key, nullptr));
        REQUIRE_FALSE(parsed.ok());
        CHECK(parsed.error().code == ErrorCode::Format);
        CHECK(parsed.error().message.find(key) != std::string::npos);
    }
}

TEST_CASE("header: spatny typ nebo hodnota pole je chyba Format") {
    const std::vector<std::pair<std::string, io::Json>> wrong = {
        {"format", 5},
        {"format", ""},
        {"version", "2"},
        {"version", 0},
        {"version", -1},
        {"revision", 0},
        {"revision", 1.5},
        {"status", "hotovo"},
        {"status", 1},
        {"fingerprint", 7},
        {"producer", "eye"},
        {"inputs", {{"role", "x"}}},          // objekt misto pole
        {"inputs", io::Json::array({1, 2})},  // pole cisel
        {"files", "a.bin"},
        {"data", io::Json::array()},
        {"files", io::Json::array({{{"name", "a"}, {"path", "../mimo.bin"}}})},      // cesta ven ze slozky
        {"files", io::Json::array({{{"name", "a"}, {"path", "pod/a.bin"}}})},
        {"files", io::Json::array({{{"name", ""}, {"path", "a.bin"}}})},
        {"files", io::Json::array({{{"name", "a"}, {"path", "a.bin"}}, {{"name", "a"}, {"path", "b.bin"}}})},
        {"files", io::Json::array({{{"name", "a"}, {"path", "a.bin"}, {"bytes", -4}}})},
    };
    for (const auto& [key, value] : wrong) {
        CAPTURE(key);
        CAPTURE(io::dumpJson(value, -1));
        const Result<artifact::Header> parsed = artifact::parseHeader(headerWith(key, &value));
        REQUIRE_FALSE(parsed.ok());
        CHECK(parsed.error().code == ErrorCode::Format);
    }
}

TEST_CASE("header: neznama verze tvaru hlavicky ma jasnou chybu") {
    const io::Json future = 2;
    const Result<artifact::Header> parsed = artifact::parseHeader(headerWith("artifact", &future));
    REQUIRE_FALSE(parsed.ok());
    CHECK(parsed.error().code == ErrorCode::Format);
    CHECK(parsed.error().message.find("schema version 2 is not supported") != std::string::npos);
    CHECK(parsed.error().message.find("reads version 1") != std::string::npos);
}

TEST_CASE("header: neznama verze formatu a jiny format maji jasnou chybu") {
    const artifact::Header header = artifact::parseHeader(kValidHeader).take();   // ithaca-eye-fit v2

    CHECK(artifact::checkType(header, {"ithaca-eye-fit", 1, 2}).ok());
    CHECK(artifact::checkType(header, {"ithaca-eye-fit", 2, 2}).ok());

    const Status too_new = artifact::checkType(header, {"ithaca-eye-fit", 1, 1});
    CHECK(too_new.code == ErrorCode::Format);
    CHECK(too_new.message == "artifact 'ithaca-eye-fit' has format version 2, this program reads versions 1 to 1");

    const Status too_old = artifact::checkType(header, {"ithaca-eye-fit", 3, 4});
    CHECK(too_old.code == ErrorCode::Format);
    CHECK(too_old.message.find("reads versions 3 to 4") != std::string::npos);

    const Status other = artifact::checkType(header, {"ithaca-head-fit", 1, 9});
    CHECK(other.code == ErrorCode::Format);
    CHECK(other.message == "artifact has format 'ithaca-eye-fit', expected 'ithaca-head-fit'");
}

TEST_CASE("header: zkraceny soubor na kazde delce je chyba Format, nikdy pad") {
    const std::string text = kValidHeader;
    for (size_t length = 0; length < text.size(); ++length) {
        const Result<artifact::Header> parsed = artifact::parseHeader(std::string_view(text.data(), length));
        if (parsed.ok()) FAIL("zkraceni na " << length << " znaku proslo");
        if (parsed.error().code != ErrorCode::Format) FAIL("zkraceni na " << length << " znaku: jiny kod chyby");
    }
}

TEST_CASE("header: cteni ze souboru - chybi, poskozeny, prilis velky, neni to artefakt") {
    io::MemVfs vfs;
    CHECK(artifact::readHeader(vfs, "/p/neni.artifact.json").error().code == ErrorCode::NotFound);

    vfs.addText("/p/ok.artifact.json", kValidHeader);
    CHECK(artifact::readHeader(vfs, "/p/ok.artifact.json").ok());

    vfs.addText("/p/smeti.artifact.json", "\x01\x02 neni json");
    const Result<artifact::Header> garbage = artifact::readHeader(vfs, "/p/smeti.artifact.json");
    CHECK(garbage.error().code == ErrorCode::Format);
    CHECK(garbage.error().message.find("/p/smeti.artifact.json") != std::string::npos);

    vfs.addText("/p/prazdny.artifact.json", "");
    CHECK(artifact::readHeader(vfs, "/p/prazdny.artifact.json").error().code == ErrorCode::Format);

    vfs.addText("/p/jiny.json", R"({"theme": "dark"})");
    const Result<artifact::Header> not_artifact = artifact::readHeader(vfs, "/p/jiny.json");
    CHECK(not_artifact.error().code == ErrorCode::Format);
    CHECK(not_artifact.error().message.find("not an artifact header") != std::string::npos);

    vfs.addText("/p/velky.artifact.json", std::string(artifact::kHeaderSizeLimit + 1, ' '));
    const Result<artifact::Header> large = artifact::readHeader(vfs, "/p/velky.artifact.json");
    CHECK(large.error().code == ErrorCode::Format);
    CHECK(large.error().message.find("too large") != std::string::npos);
}

TEST_CASE("freshness: ciste porovnani otisku z hlavicek") {
    const artifact::Header tracking = headerFor("ithaca-head-tracking", "r17-aaaa0000");
    const artifact::Header video = headerFor("ithaca-video", "r3-bbbb0000");

    artifact::Header output = headerFor("ithaca-eye-fit", "r5-cccc0000");
    output.inputs.push_back(artifact::makeInputRef("tracking", "../tracking.artifact.json", tracking));
    output.inputs.push_back(artifact::makeInputRef("video", "../video.artifact.json", video));
    CHECK(output.inputs[0].fingerprint == "r17-aaaa0000");
    CHECK(output.inputs[0].format == "ithaca-head-tracking");

    using artifact::Freshness;
    CHECK(artifact::freshness(nullptr, {{"tracking", &tracking}}) == Freshness::Missing);
    CHECK(artifact::freshness(&output, {{"tracking", &tracking}, {"video", &video}}) == Freshness::Fresh);
    CHECK(artifact::freshness(&output, {{"video", &video}, {"tracking", &tracking}}) == Freshness::Fresh);   // poradi nevadi

    // Vstup se zmenil (jiny otisk).
    const artifact::Header tracking_new = headerFor("ithaca-head-tracking", "r18-dddd0000");
    CHECK(artifact::freshness(&output, {{"tracking", &tracking_new}, {"video", &video}}) == Freshness::Stale);
    // Vstup zmizel (neni v seznamu, nebo nema hlavicku).
    CHECK(artifact::freshness(&output, {{"tracking", &tracking}}) == Freshness::Stale);
    CHECK(artifact::freshness(&output, {{"tracking", &tracking}, {"video", nullptr}}) == Freshness::Stale);
    // Pribyl vstup, o kterem vystup nevi.
    const artifact::Header extra = headerFor("ithaca-photo", "r1-eeee0000");
    CHECK(artifact::freshness(&output, {{"tracking", &tracking}, {"video", &video}, {"photo", &extra}}) == Freshness::Stale);
    // Na miste vstupu lezi soubor jineho formatu.
    const artifact::Header wrong_format = headerFor("ithaca-something-else", "r17-aaaa0000");
    CHECK(artifact::freshness(&output, {{"tracking", &wrong_format}, {"video", &video}}) == Freshness::Invalid);

    // Vystup bez vstupu je aktualni, dokud zadny vstup nepribude.
    const artifact::Header no_inputs = headerFor("ithaca-project", "r1-ffff0000");
    CHECK(artifact::freshness(&no_inputs, {}) == Freshness::Fresh);

    CHECK(std::string(artifact::freshnessName(Freshness::Stale)) == "stale");
    CHECK(std::string(artifact::stateName(artifact::State::Final)) == "final");
}

TEST_CASE("hlavicka: otisk obsahu presne podle specifikace (priklad z docs/protocols/artifact-header.md)") {
    artifact::Header header;
    header.format = "x";
    header.version = 1;
    header.revision = 57;
    header.data = {{"frames_used", 42}, {"error_px", 1.8}};
    artifact::FileRef file;
    file.name = "lid_curves";
    file.path = "eye.r57.lid_curves.msgpack";
    file.bytes = 48213;
    file.fingerprint = "c01a55e0";
    file.key = "klic do otisku nevstupuje";
    header.files.push_back(file);

    const std::string text = "lid_curves\nc01a55e0\n48213\n{\"error_px\":1.8,\"frames_used\":42}";
    CHECK(text.size() == 59u);
    CHECK(artifact::contentFingerprint(header) == "r57-" + io::hashText(text));
    CHECK(artifact::contentFingerprint(header) == "r57-e685b503");   // stejnou hodnotu ma test v Pythonu

    // Do otisku nevstupuje format, verze, stav, cas, puvodce ani vstupy.
    artifact::Header other = header;
    other.format = "y";
    other.version = 9;
    other.status = artifact::State::Final;
    other.updated = "2026-12-06T10:21:44Z";
    other.producer.module = "eye";
    other.inputs.push_back({"tracking", "ithaca-head-tracking", 1, "../t.artifact.json", 17, "r17-77a0e4d2"});
    CHECK(artifact::contentFingerprint(other) == artifact::contentFingerprint(header));

    // Poradi priloh je poradi v hlavicce (neradi se); revize je soucasti otisku.
    artifact::FileRef first;
    first.name = "z";
    first.bytes = 3;
    first.fingerprint = "0000000a";
    header.files.insert(header.files.begin(), first);
    CHECK(artifact::contentFingerprint(header) ==
          "r57-" + io::hashText("z\n0000000a\n3\nlid_curves\nc01a55e0\n48213\n{\"error_px\":1.8,\"frames_used\":42}"));
    header.revision = 58;
    CHECK(artifact::contentFingerprint(header).rfind("r58-", 0) == 0);
}

TEST_CASE("hlavicka: otisk spocitany pri zapisu = otisk spocitany z textu hlavicky (cisla, retezce, razeni)") {
    io::MemVfs vfs;
    artifact::Header header;
    header.format = "ithaca-numbers";
    header.version = 1;
    header.data["floats"] = {0.1, 1e15, 1e16, 5e-324, 1.7976931348623157e308, -0.0, 100.0, 1.0 / 3.0, 2.5e-10, 123456.789};
    header.data["ints"] = {0, -1, std::numeric_limits<uint64_t>::max(), std::numeric_limits<int64_t>::min()};
    header.data["text"] = "\xc5\xbelu\xc5\xa5 \"x\" \\ \n\t\x01";
    header.data["Z"] = {{"b", io::Json::array()}, {"a", io::Json::object()}};
    const Result<artifact::Header> written = artifact::write(vfs, "/p/n.artifact.json", header);
    REQUIRE(written.ok());
    const Result<artifact::Header> read = artifact::readHeader(vfs, "/p/n.artifact.json");
    REQUIRE(read.ok());
    CHECK(read.value().fingerprint == written.value().fingerprint);
    CHECK(artifact::contentFingerprint(read.value()) == written.value().fingerprint);
    CHECK(io::canonicalJson(read.value().data) == io::canonicalJson(header.data));
    CHECK(artifact::validate(vfs, "/p/n.artifact.json").ok());
    // Text hlavicky: hlavni pole v pevnem poradi, odsazeni 2 mezery, na konci novy radek.
    const std::string text = vfs.text("/p/n.artifact.json");
    CHECK(text.rfind("{\n  \"artifact\": 1,\n  \"format\": \"ithaca-numbers\",\n  \"version\": 1,\n  \"revision\": 1,\n  \"status\": \"draft\",\n", 0) == 0);
    CHECK(text.find("\n  \"data\": {\n    \"Z\": {\n      \"a\": {},\n      \"b\": []\n    },\n    \"floats\": [\n      0.1,\n      1e+15,\n") != std::string::npos);
    CHECK(text.substr(text.size() - 6) == "  }\n}\n");
}
