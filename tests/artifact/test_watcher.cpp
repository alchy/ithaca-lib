// @component artifact-tests
// @purpose   Test Watcheru: zmena revize, smazani, poskozeny soubor, slouceni zmen, pracovni vlakno nad skutecnymi soubory.
// @depends   artifact, io
#include <doctest.h>

#include "artifact_test_dir.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/watcher.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/io/native_vfs.h>

#include <chrono>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;

namespace {

// Interval tak dlouhy, ze pracovni vlakno samo od sebe behem testu nic neprecte; testy volaji
// scanNow() a vysledek je tim presne dany.
constexpr int kNeverMs = 3600 * 1000;

artifact::Header stepHeader(int counter) {
    artifact::Header header;
    header.format = "ithaca-step";
    header.version = 1;
    header.data["counter"] = counter;
    return header;
}

// Vyzvedne vsechny cekajici zmeny.
std::vector<artifact::Change> drain(artifact::Watcher& watcher) {
    std::vector<artifact::Change> changes;
    artifact::Change change;
    while (watcher.poll(change)) changes.push_back(change);
    return changes;
}

// Ceka na zmenu nejdele `timeout_ms` (pracovni vlakno bezi samo). Nikdy pevny sleep.
bool waitForChange(artifact::Watcher& watcher, artifact::Change& out, int timeout_ms = 20000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        if (watcher.poll(out)) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}

}  // namespace

TEST_CASE("watcher: vychozi odstup dotazu je 500 ms") {
    CHECK(artifact::Watcher::kDefaultPollIntervalMs == 500);
}

TEST_CASE("watcher: existujici artefakt se ohlasi, zmena revize take, beze zmeny nic") {
    io::MemVfs vfs;
    const std::string path = "/p/a.artifact.json";
    REQUIRE(artifact::write(vfs, path, stepHeader(1)).ok());

    artifact::Watcher watcher(vfs, kNeverMs);
    watcher.watch(path);
    watcher.scanNow();
    std::vector<artifact::Change> changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].path == path);
    CHECK(changes[0].kind == artifact::ChangeKind::Updated);
    CHECK(changes[0].header.revision == 1u);
    CHECK(changes[0].header.data["counter"] == 1);

    // Beze zmeny: zadna udalost, ani po opakovanych dotazech.
    watcher.scanNow();
    watcher.scanNow();
    CHECK(drain(watcher).empty());

    // Nova revize.
    REQUIRE(artifact::write(vfs, path, stepHeader(2)).ok());
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Updated);
    CHECK(changes[0].header.revision == 2u);

    // Prechod draft -> final se stejnymi daty je take zmena (nova revize).
    artifact::Header final_header = stepHeader(2);
    final_header.status = artifact::State::Final;
    REQUIRE(artifact::write(vfs, path, final_header).ok());
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].header.status == artifact::State::Final);
}

TEST_CASE("watcher: vice zmen mezi dvema vyzvednutimi se slouci do posledniho stavu") {
    io::MemVfs vfs;
    const std::string path = "/p/a.artifact.json";
    artifact::Watcher watcher(vfs, kNeverMs);
    watcher.watch(path);
    for (int round = 1; round <= 5; ++round) {
        REQUIRE(artifact::write(vfs, path, stepHeader(round)).ok());
        watcher.scanNow();
    }
    const std::vector<artifact::Change> changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].header.revision == 5u);
}

TEST_CASE("watcher: artefakt, ktery jeste neexistuje, se ohlasi az vznikne; smazani se ohlasi jednou") {
    io::MemVfs vfs;
    const std::string path = "/p/a.artifact.json";
    artifact::Watcher watcher(vfs, kNeverMs);
    watcher.watch(path);
    watcher.scanNow();
    CHECK(drain(watcher).empty());   // chybejici soubor na zacatku neni udalost

    REQUIRE(artifact::write(vfs, path, stepHeader(1)).ok());
    watcher.scanNow();
    REQUIRE(drain(watcher).size() == 1u);

    REQUIRE(vfs.remove(path));
    watcher.scanNow();
    std::vector<artifact::Change> changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Removed);
    CHECK(changes[0].path == path);
    watcher.scanNow();
    CHECK(drain(watcher).empty());

    // Znovu vznikne se STEJNOU revizi a otiskem jako pred smazanim: je to zmena (predtim nebyl).
    REQUIRE(artifact::write(vfs, path, stepHeader(1)).ok());
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Updated);
}

TEST_CASE("watcher: poskozena hlavicka se ohlasi jednou jako Invalid a oprava jako Updated") {
    io::MemVfs vfs;
    const std::string path = "/p/a.artifact.json";
    REQUIRE(artifact::write(vfs, path, stepHeader(1)).ok());
    artifact::Watcher watcher(vfs, kNeverMs);
    watcher.watch(path);
    watcher.scanNow();
    REQUIRE(drain(watcher).size() == 1u);

    vfs.addText(path, "{ \"artifact\": 1, \"format\": ");   // zkraceny soubor
    watcher.scanNow();
    std::vector<artifact::Change> changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Invalid);
    CHECK(changes[0].error.code == ErrorCode::Format);
    CHECK(changes[0].error.message.find(path) != std::string::npos);
    watcher.scanNow();
    CHECK(drain(watcher).empty());   // stejny poskozeny soubor se neopakuje

    vfs.addText(path, "uplne jiny nesmysl");   // jiny poskozeny obsah = nova udalost
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Invalid);

    // Oprava: zapisovatel zapise platnou hlavicku.
    REQUIRE(artifact::write(vfs, path, stepHeader(2)).ok());
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Updated);

    // Poskozeny soubor, ktery zmizi, se ohlasi jako Removed.
    vfs.addText(path, "zase rozbito");
    watcher.scanNow();
    REQUIRE(drain(watcher).size() == 1u);
    REQUIRE(vfs.remove(path));
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Removed);
}

TEST_CASE("watcher: vice cest, unwatch zahodi i cekajici zmenu") {
    io::MemVfs vfs;
    const std::string a = "/p/a.artifact.json";
    const std::string b = "/p/b.artifact.json";
    REQUIRE(artifact::write(vfs, a, stepHeader(1)).ok());
    REQUIRE(artifact::write(vfs, b, stepHeader(1)).ok());
    artifact::Watcher watcher(vfs, kNeverMs);
    watcher.watch(a);
    watcher.watch(b);
    watcher.watch(a);   // opakovane sledovani nic nezmeni
    watcher.scanNow();
    watcher.unwatch(a);
    const std::vector<artifact::Change> changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].path == b);

    REQUIRE(artifact::write(vfs, a, stepHeader(2)).ok());
    REQUIRE(artifact::write(vfs, b, stepHeader(2)).ok());
    watcher.scanNow();
    const std::vector<artifact::Change> later = drain(watcher);
    REQUIRE(later.size() == 1u);
    CHECK(later[0].path == b);
    watcher.unwatch("/p/nesledovano.json");   // neznama cesta nevadi
}

TEST_CASE("watcher: pracovni vlakno samo ohlasi zmenu, smazani i poskozeni skutecneho souboru") {
    test_support::TempDir dir("watcher");
    io::Vfs& vfs = io::nativeVfs();
    const std::string path = dir.file("step.artifact.json");

    artifact::Watcher watcher(vfs, 5);   // kratky interval, aby test nebezel dlouho
    watcher.watch(path);
    artifact::Change change;

    REQUIRE(artifact::write(vfs, path, stepHeader(1)).ok());
    REQUIRE(waitForChange(watcher, change));
    CHECK(change.kind == artifact::ChangeKind::Updated);
    CHECK(change.header.revision == 1u);

    // 20 revizi rychle za sebou: vlakno nektere slouci, posledni ale musi dorazit.
    for (int round = 2; round <= 21; ++round) REQUIRE(artifact::write(vfs, path, stepHeader(round)).ok());
    uint64_t seen = 1;
    while (seen < 21) {
        REQUIRE(waitForChange(watcher, change));
        REQUIRE(change.kind == artifact::ChangeKind::Updated);
        CHECK(change.header.revision > seen);   // revize jen rostou
        seen = change.header.revision;
    }
    CHECK(seen == 21u);

    REQUIRE(io::writeText(vfs, path, "{ rozbito").ok());
    REQUIRE(waitForChange(watcher, change));
    CHECK(change.kind == artifact::ChangeKind::Invalid);

    REQUIRE(vfs.remove(path));
    REQUIRE(waitForChange(watcher, change));
    CHECK(change.kind == artifact::ChangeKind::Removed);
}

TEST_CASE("watcher: poll neblokuje a zanik s bezicim vlaknem je cisty") {
    io::MemVfs vfs;
    for (int round = 0; round < 50; ++round) {
        artifact::Watcher watcher(vfs, 1);
        watcher.watch("/p/a.artifact.json");
        artifact::Change change;
        const auto start = std::chrono::steady_clock::now();
        (void)watcher.poll(change);
        const auto elapsed = std::chrono::steady_clock::now() - start;
        CHECK(elapsed < std::chrono::milliseconds(200));
    }   // destruktor zastavi vlakno; 50x za sebou odhali zaseknuti
}
