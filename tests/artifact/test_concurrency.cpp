// @component artifact-tests
// @purpose   Test soubehu zapisovatele a ctenaru pres skutecne soubory: ctenar nikdy neprecte nekonzistentni stav.
// @depends   artifact, io
#include <doctest.h>

#include "artifact_test_dir.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/watcher.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/ndarray.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;

namespace {

constexpr int kRounds = 200;

// Obsah kola `round`: hlavicka i obe prilohy nesou cislo kola, takze ctenar pozna michani revizi.
artifact::Header roundHeader(int round) {
    artifact::Header header;
    header.format = "ithaca-concurrency-test";
    header.version = 1;
    header.producer.module = "test";
    header.data["round"] = round;
    return header;
}

// Priloha "mesh": pole int32, vsechny prvky = round; delka se meni s kolem.
artifact::Attachment meshAttachment(int round) {
    const std::vector<int32_t> values(static_cast<size_t>(2000 + round * 13), round);
    io::Json json;
    json["round"] = round;
    json["values"] = io::arrayToJson(io::makeArray<int32_t>({values.size()}, values.data(), values.size())).take();
    return artifact::jsonAttachment("mesh", std::move(json));
}

// Priloha "canvas": syrove bajty, vsechny = round % 251.
artifact::Attachment canvasAttachment(int round) {
    return artifact::bytesAttachment("canvas", ".bin", std::vector<uint8_t>(static_cast<size_t>(30000 + round * 7), static_cast<uint8_t>(round % 251)));
}

// Sbira chyby z vlaken (doctest makra se z jinych vlaken nevolaji).
struct Errors {
    std::mutex mutex;
    std::vector<std::string> messages;
    void add(const std::string& message) {
        std::lock_guard<std::mutex> lock(mutex);
        if (messages.size() < 20) messages.push_back(message);
    }
};

// Overi, ze snimek je cely z jednoho kola. Vraci cislo kola, nebo -1 pri chybe.
int checkSnapshot(const artifact::Snapshot& snapshot, Errors& errors) {
    const artifact::Header& header = snapshot.header;
    if (!header.data.contains("round") || !header.data["round"].is_number_integer()) {
        errors.add("hlavicka bez pole round");
        return -1;
    }
    const int round = header.data["round"].get<int>();
    if (header.revision != static_cast<uint64_t>(round)) {
        errors.add("revize " + std::to_string(header.revision) + " neodpovida kolu " + std::to_string(round));
        return -1;
    }

    Result<io::Json> mesh = artifact::readJsonAttachment(snapshot, "mesh");
    if (!mesh.ok()) {
        errors.add("mesh: " + errorText(mesh.error()));
        return -1;
    }
    if (mesh.value()["round"] != round) {
        errors.add("mesh je z kola " + io::dumpJson(mesh.value()["round"], -1) + ", hlavicka z kola " + std::to_string(round));
        return -1;
    }
    Result<io::NdArray> array = io::arrayFromJson(std::move(mesh.value()["values"]));
    if (!array.ok()) {
        errors.add("mesh pole: " + errorText(array.error()));
        return -1;
    }
    const std::vector<int32_t> values = io::arrayValues<int32_t>(array.value()).take();
    if (values.size() != static_cast<size_t>(2000 + round * 13)) {
        errors.add("mesh ma spatnou delku v kole " + std::to_string(round));
        return -1;
    }
    for (const int32_t value : values) {
        if (value != round) {
            errors.add("mesh obsahuje hodnotu z jineho kola");
            return -1;
        }
    }

    const Result<std::vector<uint8_t>> canvas = artifact::readAttachmentBytes(snapshot, "canvas");
    if (!canvas.ok()) {
        errors.add("canvas: " + errorText(canvas.error()));
        return -1;
    }
    if (canvas.value().size() != static_cast<size_t>(30000 + round * 7)) {
        errors.add("canvas ma spatnou delku v kole " + std::to_string(round));
        return -1;
    }
    for (const uint8_t value : canvas.value()) {
        if (value != static_cast<uint8_t>(round % 251)) {
            errors.add("canvas obsahuje bajt z jineho kola");
            return -1;
        }
    }
    return round;
}

}  // namespace

TEST_CASE("soubeh: 200 kol zapisu, tri ctenari - nikdy rozepsana ani smichana revize") {
    test_support::TempDir dir("artifact-race");
    io::Vfs& vfs = io::nativeVfs();
    const std::string path = dir.file("race.artifact.json");

    REQUIRE(artifact::write(vfs, path, roundHeader(1), {meshAttachment(1), canvasAttachment(1)}).ok());

    Errors errors;
    std::atomic<bool> writer_done{false};
    std::atomic<int> full_reads{0};
    std::atomic<int> slow_reads{0};
    std::atomic<int> header_reads{0};
    std::atomic<int> validations{0};

    // Ctenar 1: co nejrychleji otevira cely artefakt a kontroluje obsah.
    std::thread fast_reader([&] {
        int last_round = 0;
        while (!writer_done.load()) {
            const Result<artifact::Snapshot> snapshot = artifact::open(vfs, path);
            if (!snapshot.ok()) {
                errors.add("open: " + errorText(snapshot.error()));
                continue;
            }
            const int round = checkSnapshot(snapshot.value(), errors);
            if (round < 0) continue;
            if (round < last_round) errors.add("revize sla zpet: " + std::to_string(last_round) + " -> " + std::to_string(round));
            last_round = round;
            full_reads++;
        }
    });

    // Ctenar 2: pomaly. Otevre snimek, pak ceka dele nez dva cykly zapisovatele a teprve potom
    // cte prilohy - ty uz zapisovatel mezitim smazal, otevrene soubory ale musi jit docist.
    std::thread slow_reader([&] {
        while (!writer_done.load()) {
            const Result<artifact::Snapshot> snapshot = artifact::open(vfs, path);
            if (!snapshot.ok()) {
                errors.add("pomaly open: " + errorText(snapshot.error()));
                continue;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(7));
            if (checkSnapshot(snapshot.value(), errors) >= 0) slow_reads++;
        }
    });

    // Ctenar 3: jen hlavicky (jako stav zalozek v GUI) a obcas uplna kontrola otisku.
    std::thread header_reader([&] {
        uint64_t last_revision = 0;
        int count = 0;
        while (!writer_done.load()) {
            const Result<artifact::Header> header = artifact::readHeader(vfs, path);
            if (!header.ok()) {
                errors.add("readHeader: " + errorText(header.error()));
                continue;
            }
            if (header.value().revision < last_revision) errors.add("hlavicka: revize sla zpet");
            if (header.value().files.size() != 2u) errors.add("hlavicka: spatny pocet priloh");
            last_revision = header.value().revision;
            header_reads++;
            if (++count % 16 == 0) {
                // validate otevira prilohy sam; kdyz ho zapisovatel predbehne o dve revize,
                // zkusi to s novou hlavickou - chyba Busy / NotFound / Format by byla vada.
                const Status status = artifact::validate(vfs, path);
                if (!status.ok()) errors.add("validate: " + errorText(status));
                validations++;
            }
        }
    });

    // Zapisovatel: 200 kol. Kratka pauza v kazdem kole, aby se ctenari dostali ke slovu i na
    // zatizenem stroji (ctest -j 3 s opakovanim).
    for (int round = 2; round <= kRounds; ++round) {
        const Result<artifact::Header> written = artifact::write(vfs, path, roundHeader(round), {meshAttachment(round), canvasAttachment(round)});
        if (!written.ok()) {
            errors.add("write: " + errorText(written.error()));
            break;
        }
        if (written.value().revision != static_cast<uint64_t>(round)) errors.add("zapisovatel: neocekavana revize");
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    writer_done.store(true);
    fast_reader.join();
    slow_reader.join();
    header_reader.join();

    for (const std::string& message : errors.messages) FAIL_CHECK(message);
    CHECK(errors.messages.empty());
    // Ctenari opravdu cetli behem zapisu (jinak by test nic nedokazoval).
    CHECK(full_reads.load() >= 50);
    CHECK(slow_reads.load() >= 10);
    CHECK(header_reads.load() >= 50);
    CHECK(validations.load() >= 3);
    MESSAGE("plna cteni: " << full_reads.load() << ", pomala cteni: " << slow_reads.load() << ", hlavicky: "
                           << header_reads.load() << ", uplne kontroly: " << validations.load());

    // Po skonceni: posledni revize je cela a ve slozce nezbyl zadny docasny soubor ani stare prilohy.
    const Result<artifact::Snapshot> last = artifact::open(vfs, path);
    REQUIRE(last.ok());
    CHECK(last.value().header.revision == static_cast<uint64_t>(kRounds));
    CHECK(artifact::validate(vfs, path).ok());
    size_t files = 0;
    for (const io::DirEntry& entry : vfs.list(dir.str())) {
        ++files;
        CHECK(entry.name.find(".tmp") == std::string::npos);
    }
    CHECK(files == 5u);   // hlavicka + 2 prilohy posledni revize + 2 prilohy predchozi
}

TEST_CASE("soubeh: Watcher behem prubezneho zapisu hlasi jen cele revize a skonci na posledni") {
    test_support::TempDir dir("artifact-watch-race");
    io::Vfs& vfs = io::nativeVfs();
    const std::string path = dir.file("live.artifact.json");

    artifact::Watcher watcher(vfs, 3);
    watcher.watch(path);

    std::thread writer([&] {
        for (int round = 1; round <= 60; ++round) {
            (void)artifact::write(vfs, path, roundHeader(round), {canvasAttachment(round)});
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });

    uint64_t seen = 0;
    int events = 0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (seen < 60 && std::chrono::steady_clock::now() < deadline) {
        artifact::Change change;
        if (!watcher.poll(change)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        ++events;
        // Zapis je atomicky, takze sledovani nikdy neuvidi poskozenou hlavicku ani zmizeni.
        REQUIRE(change.kind == artifact::ChangeKind::Updated);
        CHECK(change.header.revision > seen);
        CHECK(change.header.data["round"] == change.header.revision);
        seen = change.header.revision;
    }
    writer.join();
    CHECK(seen == 60u);
    CHECK(events >= 1);
}
