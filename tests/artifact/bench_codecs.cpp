// @component artifact-tests
// @purpose   Mereni kodeku binarniho JSON (MessagePack, CBOR, BJData) na syntetickych datech: cas zapisu, cteni, velikost.
// @depends   artifact, io
//
// Neni to test (nebezi v ctest): spousti se rucne a vysledky jsou v docs/api/artifact.md.
//   build/tests/artifact/ithaca_bench_codecs [--bjdata-canvas]
// Data: sit 50 tisic vrcholu, body obliceje 10 000 x 68 x 2 float32, platno RGBA 4096 x 4096 uint8.
// Soubory se pisi do docasne slozky pres nativni Vfs (stejna cesta jako prilohy artefaktu).
// BJData pri cteni vraci binarni blok jako pole cisel (16 B na prvek): platno 64 MiB by zabralo
// pres 1 GiB pameti, proto se jeho cteni meri jen s prepinacem --bjdata-canvas.
#include "artifact_test_dir.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/io/json_file.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/ndarray.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

double millisecondsOf(const std::function<void()>& work) {
    const auto start = std::chrono::steady_clock::now();
    work();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

// Median ze tri behu (prvni beh zahreje diskovou mezipamet).
double medianOfThree(const std::function<void()>& work) {
    double times[3];
    for (double& time : times) time = millisecondsOf(work);
    std::sort(times, times + 3);
    return times[1];
}

// Pseudonahodna, ale opakovatelna data (zadna komprese, takze obsah na case nezalezi).
template <class T>
io::Json randomArray(std::vector<uint64_t> shape, uint32_t seed) {
    uint64_t count = 1;
    for (const uint64_t dim : shape) count *= dim;
    std::vector<T> values(static_cast<size_t>(count));
    uint32_t state = seed;
    for (T& value : values) {
        state = state * 1664525u + 1013904223u;
        value = static_cast<T>((state >> 8) % 1000);
    }
    return io::arrayToJson(io::makeArray<T>(std::move(shape), values.data(), values.size())).take();
}

io::Json makeMesh() {
    io::Json mesh;
    mesh["vertices"] = randomArray<float>({50000, 3}, 1);
    mesh["normals"] = randomArray<float>({50000, 3}, 2);
    mesh["uv"] = randomArray<float>({50000, 2}, 3);
    mesh["triangles"] = randomArray<int32_t>({100000, 3}, 4);
    mesh["groups"] = io::Json::array();
    for (int i = 0; i < 200; ++i) mesh["groups"].push_back({{"name", "group_" + std::to_string(i)}, {"first", i * 500}, {"count", 500}});
    return mesh;
}

io::Json makeLandmarks() {
    io::Json json;
    json["points"] = randomArray<float>({10000, 68, 2}, 5);
    json["fps"] = 30.0;
    return json;
}

io::Json makeCanvas() {
    io::Json json;
    json["canvas"] = randomArray<uint8_t>({4096, 4096, 4}, 6);
    json["segments"] = {"forehead", "cheek_l", "cheek_r", "chin", "nose", "eyes", "mouth"};
    return json;
}

struct Dataset {
    const char* name;
    std::function<io::Json()> make;
};

}  // namespace

int main(int argc, char** argv) {
    const bool bjdata_canvas = argc > 1 && std::string(argv[1]) == "--bjdata-canvas";
    test_support::TempDir dir("bench-codecs");
    io::Vfs& vfs = io::nativeVfs();

    const Dataset datasets[] = {
        {"sit 50k vrcholu", makeMesh},
        {"body 10000x68x2 f32", makeLandmarks},
        {"platno 4096x4096 RGBA", makeCanvas},
    };
    const io::BinaryJsonCodec codecs[] = {io::BinaryJsonCodec::MessagePack, io::BinaryJsonCodec::Cbor, io::BinaryJsonCodec::BjData};

    std::printf("| data | kodek | velikost [MiB] | zapis [ms] | cteni [ms] | binarni blok po cteni |\n");
    std::printf("|---|---|---|---|---|---|\n");
    for (const Dataset& dataset : datasets) {
        const io::Json json = dataset.make();
        const bool is_canvas = std::string(dataset.name).find("platno") == 0;
        for (const io::BinaryJsonCodec codec : codecs) {
            const std::string path = dir.file(std::string("bench") + io::binaryJsonExtension(codec));
            bool ok = true;
            const double write_ms = medianOfThree([&] { ok = ok && io::writeBinaryJson(vfs, path, json, codec).ok(); });
            const double size_mib = static_cast<double>(vfs.stat(path).size) / (1024.0 * 1024.0);

            const bool skip_read = codec == io::BinaryJsonCodec::BjData && is_canvas && !bjdata_canvas;
            double read_ms = 0.0;
            bool binary_kept = false;
            if (!skip_read) {
                read_ms = medianOfThree([&] {
                    const Result<io::Json> back = io::readBinaryJson(vfs, path, codec);
                    ok = ok && back.ok();
                    if (back.ok()) {
                        // Prvni pole v dokumentu: vratil se blok jako binarni hodnota?
                        for (const auto& item : back.value().items()) {
                            if (item.value().is_object() && item.value().contains("data")) {
                                binary_kept = item.value()["data"].is_binary();
                                break;
                            }
                        }
                    }
                });
            }
            char read_text[32];
            if (skip_read) {
                std::snprintf(read_text, sizeof read_text, "nemereno");
            } else {
                std::snprintf(read_text, sizeof read_text, "%.1f", read_ms);
            }
            std::printf("| %s | %s | %.2f | %.1f | %s | %s |%s\n", dataset.name, io::binaryJsonCodecName(codec), size_mib, write_ms,
                        read_text, skip_read ? "ne (pole cisel)" : (binary_kept ? "ano" : "ne (pole cisel)"), ok ? "" : " CHYBA");
            vfs.remove(path);
        }
    }

    // --- cena prubezneho zapisu platna pres artefakt (otazka O14) ---
    std::printf("\n| operace nad platnem 4096x4096 RGBA (64 MiB) | cas [ms] |\n|---|---|\n");
    const std::string artifact_path = dir.file("canvas.artifact.json");
    artifact::Header header;
    header.format = "ithaca-uv-canvas";
    header.version = 1;
    // Tri verze platna pripravene predem, aby se do casu zapisu nepocitala jejich priprava.
    // Kazda ma jiny klic obsahu = obsah se povazuje za zmeneny a zapise se cely.
    std::vector<artifact::Attachment> changed;
    for (int version = 1; version <= 3; ++version) {
        io::Json canvas = makeCanvas();
        canvas["version"] = version;
        changed.push_back(artifact::jsonAttachment("canvas", std::move(canvas), "v" + std::to_string(version)));
    }
    size_t next = 0;
    const double write_new = medianOfThree([&] {
        (void)artifact::write(vfs, artifact_path, header, {changed[next]});
        ++next;
    });
    std::printf("| artifact::write, platno se zmenilo (kodovani + otisk + zapis + prejmenovani) | %.1f |\n", write_new);
    const double write_same = medianOfThree([&] {
        (void)artifact::write(vfs, artifact_path, header, {artifact::jsonAttachment("canvas", io::Json(), "v3")});
    });
    std::printf("| artifact::write, platno se nezmenilo (stejny klic obsahu, priloha se nepise) | %.2f |\n", write_same);
    const double header_only = medianOfThree([&] { (void)artifact::readHeader(vfs, artifact_path); });
    std::printf("| artifact::readHeader (to, co dela Watcher 2x za sekundu) | %.3f |\n", header_only);
    const double read_all = medianOfThree([&] {
        const Result<artifact::Snapshot> snapshot = artifact::open(vfs, artifact_path);
        if (snapshot.ok()) (void)artifact::readJsonAttachment(snapshot.value(), "canvas");
    });
    std::printf("| artifact::open + readJsonAttachment (navazujici modul nacte platno) | %.1f |\n", read_all);
    const double validate_ms = medianOfThree([&] { (void)artifact::validate(vfs, artifact_path); });
    std::printf("| artifact::validate (prepocet otisku 64 MiB) | %.1f |\n", validate_ms);
    return 0;
}
