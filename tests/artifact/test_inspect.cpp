// @component artifact-tests
// @purpose   Test vypisu artefaktu a logiky nastroje ithaca-artifact (dump, header, verify, chyby pouziti).
// @depends   artifact, io
#include <doctest.h>

#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/inspect.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/io/ndarray.h>

#include <string>
#include <vector>

using namespace ithaca;

namespace {

const std::string kPath = "/p/head.artifact.json";

// Artefakt se siti (pole float32 a int32), dlouhym seznamem a obrazkovou prilohou.
void writeSample(io::MemVfs& vfs) {
    const std::vector<float> vertices(300 * 3, 0.5f);
    const std::vector<int32_t> triangles(100 * 3, 7);
    io::Json mesh;
    mesh["vertices"] = io::arrayToJson(io::makeArray<float>({300, 3}, vertices.data(), vertices.size())).take();
    mesh["triangles"] = io::arrayToJson(io::makeArray<int32_t>({100, 3}, triangles.data(), triangles.size())).take();
    mesh["names"] = io::Json::array();
    for (int i = 0; i < 40; ++i) mesh["names"].push_back("anchor_" + std::to_string(i));
    mesh["note"] = std::string(500, 'x');
    mesh["raw"] = io::Json::binary(std::vector<uint8_t>(1234, 9));

    artifact::Header header;
    header.format = "ithaca-head-mesh";
    header.version = 3;
    header.status = artifact::State::Final;
    header.producer.module = "fit";
    header.data["vertices"] = 300;
    REQUIRE(artifact::write(vfs, kPath, header,
                            {artifact::jsonAttachment("mesh", std::move(mesh)),
                             artifact::bytesAttachment("preview", ".png", std::vector<uint8_t>(2000, 1))})
                .ok());
}

}  // namespace

TEST_CASE("inspect: shrnuti nahradi bloky a pole popisem a zkrati dlouhe seznamy") {
    io::Json value;
    value["blob"] = io::Json::binary(std::vector<uint8_t>(10));
    value["list"] = io::Json::array();
    for (int i = 0; i < 20; ++i) value["list"].push_back(i);
    value["short"] = {1, 2, 3};
    value["text"] = std::string(300, 'a');
    value["number"] = 1.5;

    const io::Json summary = artifact::summarizeJson(value, 4);
    CHECK(summary["blob"] == io::Json({{"$binary", 10}}));
    REQUIRE(summary["list"].size() == 5u);
    CHECK(summary["list"][3] == 3);
    CHECK(summary["list"][4] == io::Json({{"$more", 16}}));
    CHECK(summary["short"] == io::Json({1, 2, 3}));
    CHECK(summary["text"].get<std::string>().size() == 203u);
    CHECK(summary["number"] == 1.5);
}

TEST_CASE("inspect: dump vypise hlavicku a shrnuti priloh, zadna velka data") {
    io::MemVfs vfs;
    writeSample(vfs);

    const Result<io::Json> description = artifact::describe(vfs, kPath);
    REQUIRE(description.ok());
    const io::Json& json = description.value();
    CHECK(json["header"]["format"] == "ithaca-head-mesh");
    CHECK(json["header"]["status"] == "final");
    REQUIRE(json["attachments"].size() == 2u);
    const io::Json& mesh = json["attachments"][0];
    CHECK(mesh["name"] == "mesh");
    CHECK(mesh["codec"] == "msgpack");
    CHECK(mesh["content"]["vertices"]["$array"]["dtype"] == "float32");
    CHECK(mesh["content"]["vertices"]["$array"]["shape"] == io::Json({300, 3}));
    CHECK(mesh["content"]["vertices"]["$array"]["bytes"] == 3600);
    CHECK(mesh["content"]["triangles"]["$array"]["dtype"] == "int32");
    CHECK(mesh["content"]["raw"]["$binary"] == 1234);
    CHECK(mesh["content"]["names"].size() == 17u);   // 16 prvku + {"$more": 24}
    const io::Json& preview = json["attachments"][1];
    CHECK(preview["name"] == "preview");
    CHECK(preview["content"].is_null());
    CHECK(preview["bytes"] == 2000);

    std::string out;
    std::string err;
    CHECK(artifact::runCli({"dump", kPath}, vfs, out, err) == 0);
    CHECK(err.empty());
    CHECK(out.find("\"$array\"") != std::string::npos);
    CHECK(out.find("\"format\": \"ithaca-head-mesh\"") != std::string::npos);
    CHECK(out.size() < 6000u);   // sit o 300 vrcholech se nevypisuje cislo po cisle
    CHECK(io::parseJson(out).ok());
}

TEST_CASE("inspect: header vypise jen hlavicku a necte prilohy") {
    io::MemVfs vfs;
    writeSample(vfs);
    REQUIRE(vfs.remove("/p/head.r1.mesh.msgpack"));   // priloha chybi - header to nezajima
    std::string out;
    std::string err;
    CHECK(artifact::runCli({"header", kPath}, vfs, out, err) == 0);
    const Result<artifact::Header> parsed = artifact::parseHeader(out);
    REQUIRE(parsed.ok());
    CHECK(parsed.value().revision == 1u);
    CHECK(parsed.value().files.size() == 2u);

    out.clear();
    CHECK(artifact::runCli({"dump", kPath}, vfs, out, err) == 1);   // dump prilohy potrebuje
    CHECK(err.find("head.r1.mesh.msgpack") != std::string::npos);
}

TEST_CASE("inspect: verify potvrdi neposkozeny artefakt a pojmenuje poskozenou prilohu") {
    io::MemVfs vfs;
    writeSample(vfs);
    std::string out;
    std::string err;
    CHECK(artifact::runCli({"verify", kPath}, vfs, out, err) == 0);
    CHECK(out.rfind("OK /p/head.artifact.json: ithaca-head-mesh v3, revision 1, final, 2 attachment(s), ", 0) == 0);
    CHECK(err.empty());

    std::vector<uint8_t> preview = *vfs.file("/p/head.r1.preview.png");
    preview[100] = 2;
    vfs.addFile("/p/head.r1.preview.png", preview);
    out.clear();
    CHECK(artifact::runCli({"verify", kPath}, vfs, out, err) == 1);
    CHECK(out.empty());
    CHECK(err.rfind("FAILED /p/head.artifact.json: Format: attachment head.r1.preview.png is damaged", 0) == 0);
}

TEST_CASE("inspect: dump s poskozenym binarnim JSON vypise chybu u prilohy a zbytek ukaze") {
    io::MemVfs vfs;
    writeSample(vfs);
    std::vector<uint8_t> mesh = *vfs.file("/p/head.r1.mesh.msgpack");
    mesh[0] = 0xc1;
    vfs.addFile("/p/head.r1.mesh.msgpack", mesh);
    const Result<io::Json> description = artifact::describe(vfs, kPath);
    REQUIRE(description.ok());
    CHECK(description.value()["attachments"][0]["content"].is_null());
    CHECK(description.value()["attachments"][0]["error"].get<std::string>().find("Format") == 0);
    CHECK(description.value()["attachments"][1]["name"] == "preview");
}

TEST_CASE("inspect: spatne pouziti a chybejici soubor") {
    io::MemVfs vfs;
    std::string out;
    std::string err;
    CHECK(artifact::runCli({}, vfs, out, err) == 2);
    CHECK(err.find("usage: ithaca-artifact") != std::string::npos);
    err.clear();
    CHECK(artifact::runCli({"dump"}, vfs, out, err) == 2);
    err.clear();
    CHECK(artifact::runCli({"smaz", "/p/x"}, vfs, out, err) == 2);
    CHECK(err.find("unknown command 'smaz'") != std::string::npos);
    err.clear();
    for (const char* command : {"dump", "header", "verify"}) {
        err.clear();
        CHECK(artifact::runCli({command, "/p/neni.artifact.json"}, vfs, out, err) == 1);
        CHECK(err.find("NotFound") != std::string::npos);
    }
    CHECK(out.empty());
}
