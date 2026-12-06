// @component artifact-tests
// @purpose   Test spolecnych testovacich souboru: C++ cte sadu zapsanou Pythonem, sada zapsana C++ odpovida dnesnimu kodu a obe sady jsou bajtove shodne.
// @depends   artifact, io
#include <doctest.h>

#include "artifact_test_dir.h"
#include "fixture_set.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/inspect.h>
#include <ithaca/io/hash.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/ndarray.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

// Slozka se sadami v repozitari (jen ke cteni; testy do ni nikdy nepisou).
const std::string kFixtureDir = ITHACA_TEST_FIXTURE_DIR;

std::string setDir(const std::string& writer) { return io::nativeVfs().join(kFixtureDir, writer); }

// Vsechny soubory slozky: jmeno -> obsah.
std::map<std::string, std::vector<uint8_t>> readFolder(const std::string& dir) {
    io::Vfs& vfs = io::nativeVfs();
    std::map<std::string, std::vector<uint8_t>> files;
    for (const io::DirEntry& entry : vfs.list(dir)) {
        if (entry.kind != io::FileKind::File) continue;
        Result<std::vector<uint8_t>> bytes = io::readAll(vfs, entry.path);
        REQUIRE(bytes.ok());
        files[entry.name] = bytes.take();
    }
    return files;
}

// Porovna dve slozky soubor po souboru a vypise, co se lisi.
void checkSameFolders(const std::string& left, const std::string& right) {
    const auto left_files = readFolder(left);
    const auto right_files = readFolder(right);
    CHECK(left_files.size() == right_files.size());
    CHECK(!left_files.empty());
    for (const auto& [name, bytes] : left_files) {
        CAPTURE(name);
        const auto found = right_files.find(name);
        REQUIRE(found != right_files.end());
        CHECK(found->second.size() == bytes.size());
        CHECK(found->second == bytes);
    }
}

// Pole z prilohy podle jmena.
template <class T>
std::vector<T> arrayOf(io::Json& body, const char* name) {
    REQUIRE(body.contains(name));
    Result<io::NdArray> array = io::arrayFromJson(body[name]);
    REQUIRE(array.ok());
    Result<std::vector<T>> values = io::arrayValues<T>(array.value());
    REQUIRE(values.ok());
    return values.take();
}

}  // namespace

TEST_CASE("fixtures: sada zapsana C++ v repozitari odpovida tomu, co knihovna zapise dnes") {
    test_support::TempDir dir("artifact-fixtures");
    REQUIRE(fixture_set::generate(io::nativeVfs(), dir.str()).ok());
    checkSameFolders(dir.str(), setDir("cpp"));
}

TEST_CASE("fixtures: sada zapsana Pythonem je bajtove shodna se sadou zapsanou C++ (hlavicky i prilohy)") {
    checkSameFolders(setDir("python"), setDir("cpp"));
}

TEST_CASE("fixtures: C++ precte a zkontroluje kazdy artefakt z obou sad") {
    io::Vfs& vfs = io::nativeVfs();
    for (const std::string writer : {"python", "cpp"}) {
        for (const std::string& name : fixture_set::headerNames()) {
            CAPTURE(writer);
            CAPTURE(name);
            const std::string path = vfs.join(setDir(writer), name);
            const Status status = artifact::validate(vfs, path);
            CHECK_MESSAGE(status.ok(), errorText(status));
            const Result<artifact::Header> header = artifact::readHeader(vfs, path);
            REQUIRE(header.ok());
            CHECK(header.value().updated == fixture_set::kFixedUpdated);
            CHECK(header.value().producer.lib == "fixture");
            // Otisk v hlavicce = otisk prepocitany z toho, co se z textu hlavicky precetlo.
            CHECK(artifact::contentFingerprint(header.value()) == header.value().fingerprint);
        }
    }
}

TEST_CASE("fixtures: hodnoty v hlavicce zapsane Pythonem (cisla, retezce, razeni klicu)") {
    io::Vfs& vfs = io::nativeVfs();
    const Result<artifact::Header> header = artifact::readHeader(vfs, vfs.join(setDir("python"), "scalars.artifact.json"));
    REQUIRE(header.ok());
    CHECK(header.value().format == "ithaca-fixture-scalars");
    CHECK(header.value().status == artifact::State::Final);
    CHECK(header.value().files.empty());
    const io::Json& data = header.value().data;
    CHECK(data["int_big"].get<uint64_t>() == std::numeric_limits<uint64_t>::max());
    CHECK(data["int_min"].get<int64_t>() == std::numeric_limits<int64_t>::min());
    CHECK(data["int_negative"] == -7);
    CHECK(data["control"].get<std::string>() == std::string("\x01\x1f\x7f", 3));
    CHECK(data["emoji"].get<std::string>() == "\xf0\x9f\x99\x82");
    const std::vector<double> floats = data["floats"].get<std::vector<double>>();
    const std::vector<double> expected = {0.1, 0.5, -0.0, 1.8, 1e-7, 1e15, 1e16, 123456.789, 1e-5, 0.0001, 1.5e300, 5e-324,
                                          1.7976931348623157e308, 100.0, 2.5e-10, 9007199254740992.0, 0.30000000000000004,
                                          1.0 / 3.0};
    REQUIRE(floats.size() == expected.size());
    for (size_t i = 0; i < floats.size(); ++i) {
        CAPTURE(i);
        CHECK(floats[i] == expected[i]);
    }
    CHECK(std::signbit(floats[2]));

    // Kanonicky text pole data je presne dany - stejny retezec ma v testu i Python.
    const std::string canonical = io::canonicalJson(data);
    CHECK(canonical.find("\"floats\":[0.1,0.5,-0.0,1.8,1e-07,1e+15,1e+16,123456.789,1e-05,0.0001,1.5e+300,5e-324,"
                         "1.7976931348623157e+308,100.0,2.5e-10,9.007199254740992e+15,0.30000000000000004,0.3333333333333333]") !=
          std::string::npos);
    // Klice podle bajtu UTF-8: velka pismena pred malymi, diakritika za ASCII.
    CHECK(canonical.rfind("{\"Z\":0,\"a\":0,\"control\":\"\\u0001\\u001f\x7f\",", 0) == 0);
    CHECK(io::hashText(canonical) == "98aa9914");
    CHECK(header.value().fingerprint == "r1-98aa9914");
}

TEST_CASE("fixtures: priloha zapsana Pythonem - vsechny typy poli, prazdne pole, skalar, hranice cisel") {
    io::Vfs& vfs = io::nativeVfs();
    const Result<artifact::Snapshot> snapshot = artifact::open(vfs, vfs.join(setDir("python"), "arrays.artifact.json"));
    REQUIRE(snapshot.ok());
    CHECK(snapshot.value().header.status == artifact::State::Draft);
    CHECK(snapshot.value().header.version == 2);
    Result<io::Json> read = artifact::readJsonAttachment(snapshot.value(), "all");
    REQUIRE(read.ok());
    io::Json& body = read.value();

    // Obsah je presne to, co zapisuje C++ (stejna hodnota JSON vcetne binarnich bloku).
    // NaN se sam sobe nerovna, proto se porovnavaji zakodovane bajty.
    const Result<std::vector<uint8_t>> ours = io::encodeBinaryJson(fixture_set::arraysBody());
    const Result<std::vector<uint8_t>> theirs = artifact::readAttachmentBytes(snapshot.value(), "all");
    REQUIRE(ours.ok());
    REQUIRE(theirs.ok());
    CHECK(ours.value() == theirs.value());

    CHECK(arrayOf<uint8_t>(body, "uint8") == std::vector<uint8_t>{0, 1, 2, 127, 128, 255});
    CHECK(arrayOf<int8_t>(body, "int8") == std::vector<int8_t>{-128, -1, 0, 1, 2, 127});
    CHECK(arrayOf<uint16_t>(body, "uint16") == std::vector<uint16_t>{0, 1, 255, 256, 32768, 65535});
    CHECK(arrayOf<int16_t>(body, "int16") == std::vector<int16_t>{-32768, -1, 0, 1, 255, 32767});
    CHECK(arrayOf<uint32_t>(body, "uint32") == std::vector<uint32_t>{0u, 1u, 65535u, 65536u, 2147483648u, 4294967295u});
    CHECK(arrayOf<int32_t>(body, "int32") == std::vector<int32_t>{std::numeric_limits<int32_t>::min(), -1, 0, 1, 65536, 2147483647});
    CHECK(arrayOf<uint64_t>(body, "uint64") ==
          std::vector<uint64_t>{0ull, 1ull, 4294967296ull, 9007199254740993ull, 9223372036854775808ull, 18446744073709551615ull});
    CHECK(arrayOf<int64_t>(body, "int64") ==
          std::vector<int64_t>{std::numeric_limits<int64_t>::min(), -1, 0, 1, 9007199254740993ll, 9223372036854775807ll});
    const std::vector<float> float32 = arrayOf<float>(body, "float32");
    REQUIRE(float32.size() == 6u);
    CHECK(float32[2] == 1.5f);
    CHECK(float32[4] == 3.4028235e38f);
    CHECK(std::signbit(float32[1]));
    CHECK(std::isnan(float32[5]));
    const std::vector<double> float64 = arrayOf<double>(body, "float64");
    REQUIRE(float64.size() == 6u);
    CHECK(float64[2] == 0.1);
    CHECK(float64[4] == 5e-324);
    CHECK(std::isinf(float64[5]));

    // Prazdne pole a skalar.
    const Result<io::NdArray> empty = io::arrayFromJson(body["empty"]);
    REQUIRE(empty.ok());
    CHECK(empty.value().shape == std::vector<uint64_t>{0, 3});
    CHECK(empty.value().data.empty());
    CHECK(empty.value().dtype == io::DType::Float32);
    const Result<io::NdArray> scalar = io::arrayFromJson(body["scalar"]);
    REQUIRE(scalar.ok());
    CHECK(scalar.value().shape.empty());
    CHECK(arrayOf<int32_t>(body, "scalar") == std::vector<int32_t>{7});

    // Cisla mimo pole.
    CHECK(body["ints"][9].get<uint64_t>() == std::numeric_limits<uint64_t>::max());
    CHECK(body["ints"][19].get<int64_t>() == std::numeric_limits<int64_t>::min());
    CHECK(body["floats"][0].get<double>() == 0.1);
    CHECK(std::isnan(body["floats"][2].get<double>()));
    CHECK(body["floats"][6].get<double>() == 1e40);
    CHECK(body["strings"][5].get<std::string>() == std::string(256, 'd'));
    CHECK(body["blob"].is_binary());
    CHECK(body["blob"].get_binary().size() == 300u);
    CHECK(body["map16"].size() == 16u);
}

TEST_CASE("fixtures: vice priloh - nezmenena priloha nese cislo revize, ve ktere vznikla") {
    io::Vfs& vfs = io::nativeVfs();
    for (const std::string writer : {"python", "cpp"}) {
        CAPTURE(writer);
        const Result<artifact::Snapshot> snapshot = artifact::open(vfs, vfs.join(setDir(writer), "multi.artifact.json"));
        REQUIRE(snapshot.ok());
        const artifact::Header& header = snapshot.value().header;
        CHECK(header.revision == 3u);
        CHECK(header.status == artifact::State::Final);
        REQUIRE(header.files.size() == 4u);
        CHECK(header.files[0].path == "multi.r1.mesh.msgpack");      // stejny klic obsahu
        CHECK(header.files[0].key == "mesh-v1");
        CHECK(header.files[1].path == "multi.r3.weights.msgpack");   // meni se v kazde revizi
        CHECK(header.files[2].path == "multi.r1.preview.png");       // stejny obsah (otisk)
        CHECK(header.files[3].path == "multi.r2.notes.txt");         // zmena jen v revizi 2
        const Result<std::vector<uint8_t>> notes = artifact::readAttachmentBytes(snapshot.value(), "notes");
        REQUIRE(notes.ok());
        CHECK(std::string(notes.value().begin(), notes.value().end()) == "second version\n");
        // Ve slozce nezustaly prilohy starsich revizi, na ktere uz nikdo neodkazuje.
        CHECK(vfs.stat(vfs.join(setDir(writer), "multi.r1.weights.msgpack")).kind == io::FileKind::None);
        CHECK(vfs.stat(vfs.join(setDir(writer), "multi.r1.notes.txt")).kind == io::FileKind::None);
    }
}

TEST_CASE("fixtures: vstupy s otisky - odvozeny artefakt je vuci vstupum aktualni") {
    io::Vfs& vfs = io::nativeVfs();
    for (const std::string writer : {"python", "cpp"}) {
        CAPTURE(writer);
        const Result<artifact::Header> derived = artifact::readHeader(vfs, vfs.join(setDir(writer), "derived.artifact.json"));
        const Result<artifact::Header> arrays = artifact::readHeader(vfs, vfs.join(setDir(writer), "arrays.artifact.json"));
        const Result<artifact::Header> multi = artifact::readHeader(vfs, vfs.join(setDir(writer), "multi.artifact.json"));
        const Result<artifact::Header> scalars = artifact::readHeader(vfs, vfs.join(setDir(writer), "scalars.artifact.json"));
        REQUIRE(derived.ok());
        REQUIRE(arrays.ok());
        REQUIRE(multi.ok());
        REQUIRE(scalars.ok());
        REQUIRE(derived.value().inputs.size() == 2u);
        CHECK(derived.value().inputs[0].fingerprint == arrays.value().fingerprint);
        CHECK(derived.value().inputs[1].revision == 3u);
        CHECK(artifact::freshness(&derived.value(), {{"arrays", &arrays.value()}, {"multi", &multi.value()}}) ==
              artifact::Freshness::Fresh);
        // Jiny artefakt na miste vstupu: jiny format.
        CHECK(artifact::freshness(&derived.value(), {{"arrays", &scalars.value()}, {"multi", &multi.value()}}) ==
              artifact::Freshness::Invalid);
        CHECK(artifact::freshness(&derived.value(), {{"arrays", &arrays.value()}}) == artifact::Freshness::Stale);
    }
}

TEST_CASE("fixtures: vypis nastroje (dump) je pro obe sady stejny") {
    io::Vfs& vfs = io::nativeVfs();
    for (const std::string& name : fixture_set::headerNames()) {
        CAPTURE(name);
        const Result<io::Json> python = artifact::describe(vfs, vfs.join(setDir("python"), name));
        const Result<io::Json> cpp = artifact::describe(vfs, vfs.join(setDir("cpp"), name));
        REQUIRE(python.ok());
        REQUIRE(cpp.ok());
        CHECK(io::canonicalJson(python.value(), 2) == io::canonicalJson(cpp.value(), 2));
    }
}
