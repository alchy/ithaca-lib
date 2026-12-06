// @component artifact-tests
// @purpose   Test Watcheru: zmena revize, smazani, poskozeny soubor, slouceni zmen, sledovani slozky podle vzoru jmena, pracovni vlakno nad skutecnymi soubory.
// @depends   artifact, io
#include <doctest.h>

#include "artifact_test_dir.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/watcher.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/io/native_vfs.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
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

// ---- cteni hlavicky jen pri zmene souboru -----------------------------------------------------

namespace {

// Obal nad MemVfs, ktery pocita otevreni souboru pro cteni (= cteni hlavicky).
class CountingVfs final : public io::Vfs {
public:
    explicit CountingVfs(io::MemVfs& inner) : inner_(inner) {}

    int reads() const { return reads_.load(); }

    io::Stat stat(const std::string& path) override { return inner_.stat(path); }
    std::vector<io::DirEntry> list(const std::string& dir) override { return inner_.list(dir); }
    std::shared_ptr<io::IFileHandle> openRead(const std::string& path, std::string* err) override {
        ++reads_;
        return inner_.openRead(path, err);
    }
    std::unique_ptr<io::IFileWriter> openWrite(const std::string& path, std::string* err) override { return inner_.openWrite(path, err); }
    bool makeDirs(const std::string& dir) override { return inner_.makeDirs(dir); }
    bool remove(const std::string& path) override { return inner_.remove(path); }
    std::string parent(const std::string& path) override { return inner_.parent(path); }
    std::string filename(const std::string& path) override { return inner_.filename(path); }
    std::string join(const std::string& dir, const std::string& name) override { return inner_.join(dir, name); }
    std::string normalize(const std::string& path) override { return inner_.normalize(path); }
    bool isUnder(const std::string& root, const std::string& path) override { return inner_.isUnder(root, path); }
    std::string cwd() override { return inner_.cwd(); }

private:
    io::MemVfs&      inner_;
    std::atomic<int> reads_{0};
};

}  // namespace

TEST_CASE("watcher: hlavicka se cte jen kdyz se zmenila velikost nebo cas souboru (a po dobu ustaleni)") {
    io::MemVfs disk;
    CountingVfs vfs(disk);
    const std::string path = "/p/a.artifact.json";
    REQUIRE(artifact::write(disk, path, stepHeader(1)).ok());

    std::atomic<uint64_t> now_ms{1000};
    artifact::Watcher watcher(vfs, kNeverMs, [&now_ms] { return now_ms.load(); });
    // Pozn.: po watch() udela jeden pruchod i pracovni vlakno (nevime presne kdy), proto test
    // pocita cteni jen v mistech, kde na tom nezalezi.
    watcher.watch(path);
    watcher.scanNow();
    REQUIRE(drain(watcher).size() == 1u);

    // Doba ustaleni: po zmene se hlavicka cte pri kazdem dotazu (pojistka proti hrubemu casu souboru).
    const int before = vfs.reads();
    watcher.scanNow();
    CHECK(vfs.reads() > before);
    now_ms += artifact::Watcher::kSettleMs - 1;
    const int still_settling = vfs.reads();
    watcher.scanNow();
    CHECK(vfs.reads() > still_settling);

    // Po ustaleni se nezmeneny soubor necte vubec - at se pta kdokoli a kolikrat chce.
    now_ms += 1;
    watcher.scanNow();   // pripadny rozbehnuty pruchod pracovniho vlakna tim dobehl
    const int settled = vfs.reads();
    for (int i = 0; i < 100; ++i) watcher.scanNow();
    CHECK(vfs.reads() == settled);
    CHECK(drain(watcher).empty());

    // Zmena souboru: cte se znovu a zmena se ohlasi.
    REQUIRE(artifact::write(disk, path, stepHeader(2)).ok());
    watcher.scanNow();
    CHECK(vfs.reads() > settled);
    const std::vector<artifact::Change> changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].header.revision == 2u);

    // Poskozeny soubor se po ustaleni take necte znovu a hlasi se jednou.
    disk.addText(path, "{ broken");
    watcher.scanNow();
    REQUIRE(drain(watcher).size() == 1u);
    now_ms += artifact::Watcher::kSettleMs;
    watcher.scanNow();
    const int broken_settled = vfs.reads();
    for (int i = 0; i < 20; ++i) watcher.scanNow();
    CHECK(vfs.reads() == broken_settled);
    CHECK(drain(watcher).empty());
}

TEST_CASE("watcher: zmena ve stejnem tiku casu souboru a se stejnou velikosti se v dobe ustaleni neprehledne") {
    // Soubor, jehoz stat se pri prepisu nezmeni (hruby cas souboru, stejna velikost): obal
    // vraci porad stejny cas zmeny.
    class CoarseTimeVfs final : public io::Vfs {
    public:
        explicit CoarseTimeVfs(io::MemVfs& inner) : inner_(inner) {}
        io::Stat stat(const std::string& path) override {
            io::Stat result = inner_.stat(path);
            if (result.kind == io::FileKind::File) result.mtime_ns = 42;
            return result;
        }
        std::vector<io::DirEntry> list(const std::string& dir) override { return inner_.list(dir); }
        std::shared_ptr<io::IFileHandle> openRead(const std::string& path, std::string* err) override { return inner_.openRead(path, err); }
        std::unique_ptr<io::IFileWriter> openWrite(const std::string& path, std::string* err) override { return inner_.openWrite(path, err); }
        bool makeDirs(const std::string& dir) override { return inner_.makeDirs(dir); }
        bool remove(const std::string& path) override { return inner_.remove(path); }
        std::string parent(const std::string& path) override { return inner_.parent(path); }
        std::string filename(const std::string& path) override { return inner_.filename(path); }
        std::string join(const std::string& dir, const std::string& name) override { return inner_.join(dir, name); }
        std::string normalize(const std::string& path) override { return inner_.normalize(path); }
        bool isUnder(const std::string& root, const std::string& path) override { return inner_.isUnder(root, path); }
        std::string cwd() override { return inner_.cwd(); }

    private:
        io::MemVfs& inner_;
    };

    io::MemVfs disk;
    CoarseTimeVfs vfs(disk);
    const std::string path = "/p/a.artifact.json";
    REQUIRE(artifact::write(disk, path, stepHeader(1)).ok());
    const uint64_t size_before = disk.stat(path).size;

    std::atomic<uint64_t> now_ms{1000};
    artifact::Watcher watcher(vfs, kNeverMs, [&now_ms] { return now_ms.load(); });
    watcher.watch(path);
    watcher.scanNow();
    REQUIRE(drain(watcher).size() == 1u);

    // Druha revize hned po prvni: stejna velikost hlavicky, stejny (hruby) cas.
    REQUIRE(artifact::write(disk, path, stepHeader(2)).ok());
    REQUIRE(disk.stat(path).size == size_before);
    now_ms += 500;
    watcher.scanNow();
    const std::vector<artifact::Change> changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].header.revision == 2u);
}

TEST_CASE("watcher: vzor jmena souboru (* a ?)") {
    CHECK(artifact::matchesPattern("head_shape.artifact.json", "*.artifact.json"));
    CHECK_FALSE(artifact::matchesPattern("head_shape.json", "*.artifact.json"));
    CHECK(artifact::matchesPattern("take_01.png", "take_??.png"));
    CHECK_FALSE(artifact::matchesPattern("take_1.png", "take_??.png"));
    CHECK(artifact::matchesPattern("anything", "*"));
    CHECK(artifact::matchesPattern("a.b.c", "a*c"));
    CHECK_FALSE(artifact::matchesPattern("", "?"));
}

TEST_CASE("watcher: slozka - novy soubor Added, zmena Updated, smazani Removed, podslozky a vynechane slozky") {
    io::MemVfs vfs;
    REQUIRE(artifact::write(vfs, "/proj/template/template.artifact.json", stepHeader(1)).ok());
    REQUIRE(artifact::write(vfs, "/proj/cache/old.artifact.json", stepHeader(1)).ok());     // vynechana slozka
    REQUIRE(artifact::write(vfs, "/proj/a/b/c/d/deep.artifact.json", stepHeader(1)).ok());  // pod max_depth
    REQUIRE(vfs.makeDirs("/proj/notes"));
    {
        std::unique_ptr<io::IFileWriter> writer = vfs.openWrite("/proj/notes/readme.txt");
        REQUIRE(writer != nullptr);
        REQUIRE(writer->commit());
    }

    artifact::Watcher watcher(vfs, kNeverMs);
    artifact::FolderWatch folder;
    folder.dir = "/proj";
    folder.max_depth = 3;
    folder.skip_dirs = {"cache"};
    watcher.watchFolder(folder);
    watcher.scanNow();
    std::vector<artifact::Change> changes = drain(watcher);
    REQUIRE(changes.size() == 1u);                               // jen template (cache, hloubka, .txt ne)
    CHECK(changes[0].path == "/proj/template/template.artifact.json");
    CHECK(changes[0].kind == artifact::ChangeKind::Added);
    CHECK(changes[0].header.revision == 1u);

    // Novy soubor v nove podslozce.
    REQUIRE(artifact::write(vfs, "/proj/extractor/cam1/tracking.artifact.json", stepHeader(7)).ok());
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Added);
    CHECK(changes[0].path == "/proj/extractor/cam1/tracking.artifact.json");

    // Zmena existujiciho souboru = Updated; beze zmeny nic.
    REQUIRE(artifact::write(vfs, "/proj/template/template.artifact.json", stepHeader(2)).ok());
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Updated);
    watcher.scanNow();
    CHECK(drain(watcher).empty());

    // Smazani = Removed; znovu vytvoreny soubor je opet Added.
    REQUIRE(vfs.remove("/proj/extractor/cam1/tracking.artifact.json"));
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Removed);
    REQUIRE(artifact::write(vfs, "/proj/extractor/cam1/tracking.artifact.json", stepHeader(8)).ok());
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Added);

    // Poskozeny novy soubor = Invalid.
    {
        std::unique_ptr<io::IFileWriter> writer = vfs.openWrite("/proj/broken.artifact.json");
        REQUIRE(writer != nullptr);
        const char junk[] = "{not json";
        REQUIRE(writer->write(junk, sizeof junk - 1));
        REQUIRE(writer->commit());
    }
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Invalid);

    // Konec sledovani slozky: nalezene soubory se prestanou sledovat.
    watcher.unwatchFolder("/proj");
    REQUIRE(artifact::write(vfs, "/proj/template/template.artifact.json", stepHeader(3)).ok());
    REQUIRE(artifact::write(vfs, "/proj/new.artifact.json", stepHeader(1)).ok());
    watcher.scanNow();
    CHECK(drain(watcher).empty());
}

TEST_CASE("watcher: rucne sledovany soubor ve sledovane slozce zustane Updated a po smazani se sleduje dal") {
    io::MemVfs vfs;
    const std::string path = "/proj/a.artifact.json";
    artifact::Watcher watcher(vfs, kNeverMs);
    watcher.watch(path);
    artifact::FolderWatch folder;
    folder.dir = "/proj";
    watcher.watchFolder(folder);
    REQUIRE(artifact::write(vfs, path, stepHeader(1)).ok());
    watcher.scanNow();
    std::vector<artifact::Change> changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Updated);
    REQUIRE(vfs.remove(path));
    watcher.scanNow();
    REQUIRE(drain(watcher).size() == 1u);
    REQUIRE(artifact::write(vfs, path, stepHeader(1)).ok());
    watcher.scanNow();
    changes = drain(watcher);
    REQUIRE(changes.size() == 1u);
    CHECK(changes[0].kind == artifact::ChangeKind::Updated);
}

TEST_CASE("watcher: pracovni vlakno samo najde novy soubor ve skutecne slozce") {
    test_support::TempDir dir("watcher-folder");
    artifact::Watcher watcher(io::nativeVfs(), 20);
    artifact::FolderWatch folder;
    folder.dir = dir.str();
    watcher.watchFolder(folder);
    const std::string path = io::nativeVfs().join(dir.file("step"), "out.artifact.json");
    REQUIRE(artifact::write(io::nativeVfs(), path, stepHeader(1)).ok());
    artifact::Change change;
    REQUIRE(waitForChange(watcher, change));
    CHECK(change.kind == artifact::ChangeKind::Added);
    CHECK(change.path == path);
}
