// @component artifact-tests
// @purpose   Spolecna sada testovacich artefaktu (fixtures) zapsana pres C++; stejnou sadu zapisuje python/tests/fixture_set.py.
// @depends   artifact, core, io
//
// Sada lezi v Gitu ve tests/fixtures/artifact/cpp (zapsana timto kodem) a .../python (zapsana
// Pythonem). OBE implementace musi ze stejneho obsahu vydat STEJNE BAJTY - hlavicky i prilohy.
// Kdyz se tady neco zmeni, zmen totez v python/tests/fixture_set.py a sadu vygeneruj znovu
// (postup: tests/fixtures/artifact/README.md).
//
// Co sada pokryva: vsechny typy prvku poli, prazdne pole a skalar, cisla na hranicich sirek
// MessagePacku, NaN / nekonecno / -0.0, retezce vsech delek, vice priloh (binarni JSON i holy
// soubor), prilohu beze zmeny pres nekolik revizi (klic obsahu i stejny otisk), stav draft i
// final a vstupy s otisky.
#pragma once

#include <ithaca/artifact/artifact.h>
#include <ithaca/core/result.h>
#include <ithaca/io/ndarray.h>
#include <ithaca/io/vfs.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace fixture_set {

// Pevny cas zapisu (skutecny cas by menil soubory pri kazdem generovani).
inline constexpr const char* kFixedUpdated = "2026-12-06T12:00:00Z";

// Jmena hlavicek sady.
inline std::vector<std::string> headerNames() {
    return {"scalars.artifact.json", "arrays.artifact.json", "multi.artifact.json", "derived.artifact.json"};
}

// Puvodce spolecny cele sade. Pole lib je vyplnene, aby soubory nezavisely na verzi knihovny.
inline ithaca::artifact::Producer producer() {
    ithaca::artifact::Producer out;
    out.module = "fixture";
    out.module_version = "1.0.0";
    out.app = "ithaca-fixtures";
    out.lib = "fixture";
    return out;
}

// Pole 2 x 3 z sesti hodnot.
template <class T>
ithaca::io::Json array2x3(const std::vector<T>& values) {
    return ithaca::io::arrayToJson(ithaca::io::makeArray<T>({2, 3}, values.data(), values.size())).take();
}

// Prepise cas zapisu v hlavicce na pevny (cas neni soucasti otisku, hlavicka zustava platna).
inline ithaca::Status fixUpdated(ithaca::io::Vfs& vfs, const std::string& path) {
    ithaca::Result<std::string> text = ithaca::io::readText(vfs, path);
    if (!text.ok()) return text.error();
    const std::string marker = "\"updated\": \"";
    const size_t begin = text.value().find(marker);
    if (begin == std::string::npos) return ithaca::makeError(ithaca::ErrorCode::Format, "no updated field in " + path);
    const size_t value = begin + marker.size();
    const size_t end = text.value().find('"', value);
    text.value().replace(value, end - value, kFixedUpdated);
    return ithaca::io::writeText(vfs, path, text.value());
}

// 1. Jen hlavicka: vsechny druhy hodnot v poli data.
inline ithaca::Status writeScalars(ithaca::io::Vfs& vfs, const std::string& dir) {
    namespace io = ithaca::io;
    ithaca::artifact::Header header;
    header.format = "ithaca-fixture-scalars";
    header.version = 1;
    header.status = ithaca::artifact::State::Final;
    header.producer = producer();
    io::Json& data = header.data;
    data["text"] = "P\xc5\x99\xc3\xadli\xc5\xa1 \xc5\xbelu\xc5\xa5ou\xc4\x8dk\xc3\xbd k\xc5\xaf\xc5\x88 \"x\" \\ /\n\t";   // Prilis zlutoucky kun (s diakritikou)
    data["control"] = std::string("\x01\x1f\x7f", 3);
    data["emoji"] = "\xf0\x9f\x99\x82";
    data["int_small"] = 42;
    data["int_negative"] = -7;
    data["int_big"] = std::numeric_limits<uint64_t>::max();
    data["int_min"] = std::numeric_limits<int64_t>::min();
    data["floats"] = {0.1, 0.5, -0.0, 1.8, 1e-7, 1e15, 1e16, 123456.789, 1e-5, 0.0001, 1.5e300, 5e-324,
                      1.7976931348623157e308, 100.0, 2.5e-10, 9007199254740992.0, 0.30000000000000004, 1.0 / 3.0};
    data["flags"] = {true, false, nullptr};
    data["nested"] = {{"b", {{"a", io::Json::array()}}}, {"a", io::Json::object()}};
    data["kl\xc3\xad\xc4\x8d"] = 1;   // klic s diakritikou: razeni podle bajtu UTF-8
    data["Z"] = 0;
    data["a"] = 0;
    const ithaca::Result<ithaca::artifact::Header> written = ithaca::artifact::write(vfs, vfs.join(dir, "scalars.artifact.json"), header);
    return written.ok() ? ithaca::okStatus() : written.error();
}

// Obsah prilohy "all" artefaktu arrays.
inline ithaca::io::Json arraysBody() {
    namespace io = ithaca::io;
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    io::Json body = io::Json::object();
    body["uint8"] = array2x3<uint8_t>({0, 1, 2, 127, 128, 255});
    body["int8"] = array2x3<int8_t>({-128, -1, 0, 1, 2, 127});
    body["uint16"] = array2x3<uint16_t>({0, 1, 255, 256, 32768, 65535});
    body["int16"] = array2x3<int16_t>({-32768, -1, 0, 1, 255, 32767});
    body["uint32"] = array2x3<uint32_t>({0u, 1u, 65535u, 65536u, 2147483648u, 4294967295u});
    body["int32"] = array2x3<int32_t>({std::numeric_limits<int32_t>::min(), -1, 0, 1, 65536, 2147483647});
    body["uint64"] = array2x3<uint64_t>({0ull, 1ull, 4294967296ull, 9007199254740993ull, 9223372036854775808ull, 18446744073709551615ull});
    body["int64"] = array2x3<int64_t>({std::numeric_limits<int64_t>::min(), -1, 0, 1, 9007199254740993ll, 9223372036854775807ll});
    body["float32"] = array2x3<float>({0.0f, -0.0f, 1.5f, -2.25f, 3.4028235e38f, std::numeric_limits<float>::quiet_NaN()});
    body["float64"] = array2x3<double>({0.0, -0.0, 0.1, -1e300, 5e-324, inf});
    // Prazdne pole (0 x 3) a skalar (prazdny shape, 1 prvek).
    body["empty"] = io::arrayToJson(io::makeArray<float>({0, 3}, nullptr, 0)).take();
    const int32_t seven = 7;
    body["scalar"] = io::arrayToJson(io::makeArray<int32_t>({}, &seven, 1)).take();
    // Desetinna cisla mimo pole: float 32, kdyz se vejde beze ztraty, jinak float 64.
    body["floats"] = {0.1, 0.5, nan, inf, -inf, -0.0, 1e40, 3.4028234663852886e38, 1.0, 16777217.0};
    // Cela cisla na hranicich sirek.
    io::Json ints = io::Json::array();
    for (const uint64_t value : {0ull, 127ull, 128ull, 255ull, 256ull, 65535ull, 65536ull, 4294967295ull, 4294967296ull,
                                 18446744073709551615ull}) {
        ints.push_back(value);
    }
    for (const int64_t value : std::initializer_list<int64_t>{-1ll, -32ll, -33ll, -128ll, -129ll, -32768ll, -32769ll, -2147483648ll, -2147483649ll,
                                std::numeric_limits<int64_t>::min()}) {
        ints.push_back(value);
    }
    body["ints"] = std::move(ints);
    // Retezce: kratky (fixstr), 32 a 255 znaku (str 8), 256 znaku (str 16).
    body["strings"] = {"", "\xc5\xbelu\xc5\xa5", std::string(31, 'a'), std::string(32, 'b'), std::string(255, 'c'), std::string(256, 'd')};
    body["flags"] = {true, false, nullptr};
    body["nested"] = {{"zeta", 1}, {"alpha", {{"b", 2}, {"a", 1}}}, {"Beta", io::Json::array()}};
    // Holy binarni blok mimo pole: 300 bajtu (bin 16) a prazdny (bin 8).
    std::vector<uint8_t> blob(300);
    for (size_t i = 0; i < blob.size(); ++i) blob[i] = static_cast<uint8_t>(i * 7);
    body["blob"] = io::Json::binary(std::move(blob));
    body["blob_empty"] = io::Json::binary(std::vector<uint8_t>{});
    // Seznam se 16 prvky (array 16) a mapa se 16 klici (map 16).
    io::Json list = io::Json::array();
    io::Json map = io::Json::object();
    for (int i = 0; i < 16; ++i) {
        list.push_back(i);
        map["k" + std::to_string(i)] = i;
    }
    body["list16"] = std::move(list);
    body["map16"] = std::move(map);
    return body;
}

// 2. Jedna priloha se vsemi typy poli a hodnot; stav draft.
inline ithaca::Status writeArrays(ithaca::io::Vfs& vfs, const std::string& dir) {
    ithaca::artifact::Header header;
    header.format = "ithaca-fixture-arrays";
    header.version = 2;
    header.status = ithaca::artifact::State::Draft;
    header.producer = producer();
    header.data["arrays"] = 12;
    const ithaca::Result<ithaca::artifact::Header> written = ithaca::artifact::write(
        vfs, vfs.join(dir, "arrays.artifact.json"), header, {ithaca::artifact::jsonAttachment("all", arraysBody())});
    return written.ok() ? ithaca::okStatus() : written.error();
}

// 3. Vice priloh pres tri revize: "mesh" se stejnym klicem obsahu a "preview" se stejnym obsahem
// zustavaji ze revize 1, "notes" se zmeni jen v revizi 2, "weights" v kazde revizi.
inline ithaca::Status writeMulti(ithaca::io::Vfs& vfs, const std::string& dir) {
    namespace io = ithaca::io;
    namespace artifact = ithaca::artifact;
    const std::string path = vfs.join(dir, "multi.artifact.json");
    for (int step = 1; step <= 3; ++step) {
        artifact::Header header;
        header.format = "ithaca-fixture-multi";
        header.version = 1;
        header.status = step == 3 ? artifact::State::Final : artifact::State::Draft;
        header.producer = producer();
        header.data["step"] = step;

        io::Json mesh = io::Json::object();
        mesh["positions"] = array2x3<float>({0.0f, 0.0f, 0.0f, 1.0f, 0.5f, 0.25f});
        mesh["triangles"] = io::arrayToJson(io::makeArray<int32_t>({1, 3}, std::vector<int32_t>{0, 1, 2}.data(), 3)).take();
        io::Json weights = io::Json::object();
        weights["values"] = array2x3<double>({0.5 * step, 1.0, 1.5, 2.0, 2.5, 3.0});
        weights["step"] = step;
        const std::vector<uint8_t> preview = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 1, 2, 3};
        const std::string notes_text = step >= 2 ? "second version\n" : "first version\n";
        const std::vector<uint8_t> notes(notes_text.begin(), notes_text.end());

        const ithaca::Result<artifact::Header> written = artifact::write(
            vfs, path, header,
            {artifact::jsonAttachment("mesh", std::move(mesh), "mesh-v1"), artifact::jsonAttachment("weights", std::move(weights)),
             artifact::bytesAttachment("preview", ".png", preview), artifact::bytesAttachment("notes", ".txt", notes)});
        if (!written.ok()) return written.error();
    }
    return ithaca::okStatus();
}

// 4. Vystup odvozeny ze dvou vstupu (odkazy s revizi a otiskem); stav draft, protoze vstup
// "arrays" je draft.
inline ithaca::Status writeDerived(ithaca::io::Vfs& vfs, const std::string& dir) {
    namespace artifact = ithaca::artifact;
    const ithaca::Result<artifact::Header> arrays = artifact::readHeader(vfs, vfs.join(dir, "arrays.artifact.json"));
    if (!arrays.ok()) return arrays.error();
    const ithaca::Result<artifact::Header> multi = artifact::readHeader(vfs, vfs.join(dir, "multi.artifact.json"));
    if (!multi.ok()) return multi.error();

    artifact::Header header;
    header.format = "ithaca-fixture-derived";
    header.version = 1;
    header.status = artifact::State::Draft;
    header.producer = producer();
    header.inputs.push_back(artifact::makeInputRef("arrays", "arrays.artifact.json", arrays.value()));
    header.inputs.push_back(artifact::makeInputRef("multi", "multi.artifact.json", multi.value()));
    header.data["points_used"] = 6;
    header.data["error_px"] = 1.8;
    ithaca::io::Json result = ithaca::io::Json::object();
    result["sum"] = array2x3<double>({1.0, 2.0, 3.0, 4.0, 5.0, 6.0});
    const ithaca::Result<artifact::Header> written = artifact::write(
        vfs, vfs.join(dir, "derived.artifact.json"), header, {artifact::jsonAttachment("result", std::move(result))});
    return written.ok() ? ithaca::okStatus() : written.error();
}

// Zapise celou sadu do slozky `dir` (ta ma byt prazdna). Chyba: prvni chyba zapisu.
inline ithaca::Status generate(ithaca::io::Vfs& vfs, const std::string& dir) {
    for (const auto step : {&writeScalars, &writeArrays, &writeMulti}) {
        const ithaca::Status status = step(vfs, dir);
        if (!status.ok()) return status;
    }
    ithaca::Status status = writeDerived(vfs, dir);
    if (!status.ok()) return status;
    // Cas zapisu se prepise az nakonec (otisk na nem nezavisi, takze odkazy ve vstupech plati dal).
    for (const std::string& name : headerNames()) {
        status = fixUpdated(vfs, vfs.join(dir, name));
        if (!status.ok()) return status;
    }
    return ithaca::okStatus();
}

}  // namespace fixture_set
