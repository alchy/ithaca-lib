// @component io-tests
// @purpose   Prekladany priklad ze stranky docs/api/io.md (kod mezi znackami je v dokumentaci).
// @depends   io, core
#include <doctest.h>

#include "io_test_dir.h"

#include <ithaca/io/mem_vfs.h>

// [example]
#include <ithaca/core/result.h>
#include <ithaca/io/image.h>
#include <ithaca/io/json_file.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/ndarray.h>
#include <ithaca/io/vfs.h>

#include <string>
#include <utility>
#include <vector>

// Ulozi vysledek kroku do slozky `dir`: citelne nastaveni (text JSON), body obliceje (binarni
// JSON s ciselnym polem) a nahled (PNG). Kod zna jen port Vfs - na disk pise pres nativeVfs(),
// v testu pres MemVfs.
ithaca::Status saveStepOutput(ithaca::io::Vfs& vfs, const std::string& dir,
                              const std::vector<float>& points_xy, const ithaca::io::Image& preview) {
    namespace io = ithaca::io;

    // 1. Maly citelny soubor: text JSON. Zapis je atomicky (docasny soubor + prejmenovani).
    io::Json settings = {{"model", "head"}, {"points", points_xy.size() / 2}};
    ithaca::Status status = io::writeJson(vfs, vfs.join(dir, "settings.json"), settings);
    if (!status.ok()) return status;

    // 2. Velka cisla: pole {dtype, shape, data} v binarnim JSON (vychozi kodek knihovny).
    io::NdArray array = io::makeArray<float>({points_xy.size() / 2, 2}, points_xy.data(), points_xy.size());
    ithaca::Result<io::Json> array_json = io::arrayToJson(std::move(array));
    if (!array_json.ok()) return array_json.error();
    io::Json document;
    document["points"] = array_json.take();
    const std::string points_path = vfs.join(dir, std::string("points") + io::binaryJsonExtension(io::kDefaultBinaryJsonCodec));
    status = io::writeBinaryJson(vfs, points_path, document);
    if (!status.ok()) return status;

    // 3. Obrazek: PNG, 8 bitu na kanal.
    return io::savePng(vfs, vfs.join(dir, "preview.png"), preview);
}

// Nacte body zpet. Chyba se vraci hodnotou (chybejici soubor, poskozena data, jiny typ pole).
ithaca::Result<std::vector<float>> loadPoints(ithaca::io::Vfs& vfs, const std::string& dir) {
    namespace io = ithaca::io;
    const std::string path = vfs.join(dir, std::string("points") + io::binaryJsonExtension(io::kDefaultBinaryJsonCodec));
    ithaca::Result<io::Json> document = io::readBinaryJson(vfs, path);
    if (!document.ok()) return document.error();
    if (!document.value().contains("points")) {
        return ithaca::makeError(ithaca::ErrorCode::Format, "missing 'points' in " + path);
    }
    ithaca::Result<io::NdArray> array = io::arrayFromJson(std::move(document.value()["points"]));
    if (!array.ok()) return array.error();
    return io::arrayValues<float>(array.value());
}
// [/example]

TEST_CASE("priklad io: ulozeni a nacteni vystupu kroku v pameti i na disku") {
    const std::vector<float> points = {1.0f, 2.0f, 3.5f, -4.0f, 0.0f, 9.25f};
    const ithaca::io::Image preview = ithaca::io::makeImage(8, 8);

    ithaca::io::MemVfs memory;
    REQUIRE(saveStepOutput(memory, "/project/step", points, preview).ok());
    CHECK(memory.file("/project/step/settings.json") != nullptr);
    CHECK(memory.file("/project/step/preview.png") != nullptr);
    const ithaca::Result<std::vector<float>> back = loadPoints(memory, "/project/step");
    REQUIRE(back.ok());
    CHECK(back.value() == points);

    test_support::TempDir temp("example-io");
    REQUIRE(saveStepOutput(ithaca::io::nativeVfs(), temp.str(), points, preview).ok());
    CHECK(loadPoints(ithaca::io::nativeVfs(), temp.str()).value() == points);

    // Chybejici slozka -> chyba hodnotou.
    CHECK(loadPoints(memory, "/neni").error().code == ithaca::ErrorCode::NotFound);
}
