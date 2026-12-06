// @component artifact-tests
// @purpose   Test velke prilohy: platno RGBA 4096 x 4096 (64 MiB) tam a zpet pres skutecny soubor s rozumnou pameti.
// @depends   artifact, io
#include <doctest.h>

#include "artifact_test_dir.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/ndarray.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#  include <sys/resource.h>
#endif

using namespace ithaca;

namespace {

constexpr uint64_t kSide = 4096;
constexpr uint64_t kBytes = kSide * kSide * 4;   // 64 MiB

// Nejvyssi dosazena velikost pameti procesu v bajtech; 0 = na teto platforme se nemeri.
uint64_t peakMemoryBytes() {
#if defined(_WIN32)
    return 0;
#else
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0) return 0;
#  if defined(__APPLE__)
    return static_cast<uint64_t>(usage.ru_maxrss);          // macOS: bajty
#  else
    return static_cast<uint64_t>(usage.ru_maxrss) * 1024;   // Linux: kilobajty
#  endif
#endif
}

// Hodnota bajtu na pozici i (levna a kontrolovatelna bez druhe kopie dat).
uint8_t patternByte(uint64_t i) { return static_cast<uint8_t>((i * 2654435761u) >> 13); }

}  // namespace

TEST_CASE("velka priloha: platno 4096 x 4096 RGBA projde zapisem, kontrolou i ctenim; pamet zustane v mezich") {
    test_support::TempDir dir("artifact-large");
    io::Vfs& vfs = io::nativeVfs();
    const std::string path = dir.file("canvas.artifact.json");

    // -- zapis: data se do JSON PRESOUVAJI a kodek pise rovnou do souboru --
    {
        io::NdArray canvas;
        canvas.dtype = io::DType::UInt8;
        canvas.shape = {kSide, kSide, 4};
        canvas.data.resize(kBytes);
        for (uint64_t i = 0; i < kBytes; ++i) canvas.data[i] = patternByte(i);

        io::Json json;
        json["canvas"] = io::arrayToJson(std::move(canvas)).take();
        artifact::Header header;
        header.format = "ithaca-uv-canvas";
        header.version = 1;
        header.data["width"] = kSide;
        const Result<artifact::Header> written = artifact::write(vfs, path, header, {artifact::jsonAttachment("canvas", std::move(json))});
        REQUIRE(written.ok());
        REQUIRE(written.value().files.size() == 1u);
        // Rezie kodeku nad syrovymi daty je zanedbatelna (desitky bajtu).
        CHECK(written.value().files[0].bytes >= kBytes);
        CHECK(written.value().files[0].bytes < kBytes + 256);
    }
    const uint64_t after_write = peakMemoryBytes();

    // -- hlavicka se cte bez prilohy: je mala --
    CHECK(vfs.stat(path).size < 2048u);
    REQUIRE(artifact::readHeader(vfs, path).ok());

    // -- uplna kontrola cte prilohu po castech --
    REQUIRE(artifact::validate(vfs, path).ok());
    const uint64_t after_validate = peakMemoryBytes();

    // -- cteni zpet --
    {
        const Result<artifact::Snapshot> snapshot = artifact::open(vfs, path);
        REQUIRE(snapshot.ok());
        Result<io::Json> json = artifact::readJsonAttachment(snapshot.value(), "canvas");
        REQUIRE(json.ok());
        Result<io::NdArray> canvas = io::arrayFromJson(std::move(json.value()["canvas"]));
        REQUIRE(canvas.ok());
        CHECK(canvas.value().shape == std::vector<uint64_t>{kSide, kSide, 4});
        REQUIRE(canvas.value().data.size() == kBytes);
        uint64_t wrong = 0;
        for (uint64_t i = 0; i < kBytes; ++i) wrong += canvas.value().data[i] != patternByte(i);
        CHECK(wrong == 0u);
    }
    const uint64_t after_read = peakMemoryBytes();

    if (after_read != 0) {
        MESSAGE("pamet (nejvyssi stav procesu): po zapisu " << after_write / (1024 * 1024) << " MiB, po kontrole "
                << after_validate / (1024 * 1024) << " MiB, po cteni " << after_read / (1024 * 1024) << " MiB; data maji "
                << kBytes / (1024 * 1024) << " MiB");
        // Zapis: jedna kopie dat (+ beh testu). Kontrola: nic navic (cte po 1 MiB).
        CHECK(after_write < kBytes * 2);
        CHECK(after_validate < after_write + 16 * 1024 * 1024);
        // Cteni: blok dat se cte ze souboru rovnou do ciloveho vektoru (io::readMsgpack), zadna
        // mezikopie prilohy. Nejvyssi stav procesu proto zustava pod dvojnasobkem velikosti dat
        // (drive 4x: soubor v pameti + stara a nova kopie rostouciho vektoru).
        CHECK(after_read < kBytes * 2);
        CHECK(after_read < after_write + 16 * 1024 * 1024);
    }
}
