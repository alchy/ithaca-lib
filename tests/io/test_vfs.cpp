// @component io-tests
// @purpose   Test portu Vfs: nativni adapter i MemVfs proti stejnemu kontraktu, atomicky zapis, pomocne funkce.
// @depends   io
#include <doctest.h>

#include "io_test_dir.h"

#include <ithaca/io/mem_vfs.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/vfs.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;

namespace {

// Spolecny kontrakt adapteru: vse se odehrava ve slozce `root` (existuje a je prazdna).
void checkVfsContract(io::Vfs& vfs, const std::string& root) {
    const std::string file = vfs.join(root, "a.txt");
    const std::string nested = vfs.join(vfs.join(root, "pod"), "b.bin");

    // Neexistujici soubor.
    CHECK(vfs.stat(file).kind == io::FileKind::None);
    std::string err;
    CHECK(vfs.openRead(file, &err) == nullptr);
    CHECK_FALSE(err.empty());
    CHECK_FALSE(io::readAll(vfs, file).ok());
    CHECK(io::readAll(vfs, file).error().code == ErrorCode::NotFound);
    CHECK_FALSE(vfs.remove(file));

    // Zapis celeho souboru (vcetne vytvoreni slozky) a cteni zpet.
    REQUIRE(io::writeText(vfs, file, "ahoj").ok());
    REQUIRE(io::writeAll(vfs, nested, "\x01\x02\x03", 3).ok());
    CHECK(vfs.stat(file).kind == io::FileKind::File);
    CHECK(vfs.stat(file).size == 4u);
    CHECK(vfs.stat(vfs.join(root, "pod")).kind == io::FileKind::Dir);
    const Result<std::string> text = io::readText(vfs, file);
    REQUIRE(text.ok());
    CHECK(text.value() == "ahoj");
    const Result<std::vector<uint8_t>> bytes = io::readAll(vfs, nested);
    REQUIRE(bytes.ok());
    CHECK(bytes.value() == std::vector<uint8_t>{1, 2, 3});

    // Strop velikosti.
    CHECK(io::readAll(vfs, file, 3).error().code == ErrorCode::InvalidArgument);
    CHECK(io::readAll(vfs, file, 4).ok());

    // Prazdny soubor.
    REQUIRE(io::writeText(vfs, vfs.join(root, "prazdny"), "").ok());
    CHECK(io::readText(vfs, vfs.join(root, "prazdny")).value().empty());

    // Vypis slozky: dva soubory a jedna slozka, zadny docasny soubor.
    std::vector<std::string> names;
    for (const io::DirEntry& entry : vfs.list(root)) names.push_back(entry.name);
    std::sort(names.begin(), names.end());
    CHECK(names == std::vector<std::string>{"a.txt", "pod", "prazdny"});

    // Rozepsany soubor neni videt, dokud neprobehne commit; abandon puvodni obsah zachova.
    {
        std::unique_ptr<io::IFileWriter> writer = vfs.openWrite(file);
        REQUIRE(writer != nullptr);
        REQUIRE(writer->write("NOVY OBSAH", 10));
        CHECK(io::readText(vfs, file).value() == "ahoj");
        writer->abandon();
    }
    CHECK(io::readText(vfs, file).value() == "ahoj");
    {
        std::unique_ptr<io::IFileWriter> writer = vfs.openWrite(file);
        REQUIRE(writer != nullptr);
        REQUIRE(writer->write("zahozeno", 8));
        // zniceni bez commit = abandon
    }
    CHECK(io::readText(vfs, file).value() == "ahoj");
    CHECK(vfs.list(root).size() == 3u);   // zadny zbyly docasny soubor

    // commit: writeAt prepise uz zapsane, readBack cte rozepsany obsah, zmena je videt po commit.
    const uint64_t mtime_before = vfs.stat(file).mtime_ns;
    {
        std::unique_ptr<io::IFileWriter> writer = vfs.openWrite(file);
        REQUIRE(writer != nullptr);
        REQUIRE(writer->write("xxxx-data", 9));
        CHECK(writer->size() == 9u);
        REQUIRE(writer->writeAt(0, "HEAD", 4));
        CHECK_FALSE(writer->writeAt(6, "pres konec", 10));
        const auto back = writer->readBack();
        REQUIRE(back != nullptr);
        char head[4];
        REQUIRE(back->readAt(0, head, 4));
        CHECK(std::string(head, 4) == "HEAD");
        CHECK_FALSE(writer->write("x", 1));   // po readBack uz zapis nejde
        // Ctenar, ktery otevrel stary soubor pred commit, cte dal stary obsah.
        const auto old_handle = vfs.openRead(file);
        REQUIRE(old_handle != nullptr);
        std::this_thread::sleep_for(std::chrono::milliseconds(15));   // hrube casove razitko disku
        REQUIRE(writer->commit(&err));
        char old_text[4];
        REQUIRE(old_handle->readAt(0, old_text, 4));
        CHECK(std::string(old_text, 4) == "ahoj");
    }
    CHECK(io::readText(vfs, file).value() == "HEAD-data");
    CHECK(vfs.stat(file).mtime_ns != mtime_before);

    // Mazani.
    CHECK(vfs.remove(file));
    CHECK(vfs.stat(file).kind == io::FileKind::None);

    // Cesty.
    CHECK(vfs.filename(nested) == "b.bin");
    CHECK(vfs.filename(vfs.parent(nested)) == "pod");
    CHECK(vfs.isUnder(root, nested));
    CHECK(vfs.isUnder(root, root));
    CHECK(vfs.isUnder("", nested));
    CHECK_FALSE(vfs.isUnder(vfs.join(root, "pod"), file));
    CHECK(vfs.normalize(root + "/") == vfs.normalize(root));
    CHECK(vfs.makeDirs(vfs.join(root, "x/y/z")));
    CHECK(vfs.stat(vfs.join(root, "x/y/z")).kind == io::FileKind::Dir);
    CHECK_FALSE(vfs.cwd().empty());
}

}  // namespace

TEST_CASE("vfs: nativni adapter plni kontrakt") {
    test_support::TempDir dir("vfs");
    checkVfsContract(io::nativeVfs(), dir.str());
}

TEST_CASE("vfs: MemVfs plni stejny kontrakt") {
    io::MemVfs vfs;
    vfs.addDir("/root");
    checkVfsContract(vfs, "/root");
}

TEST_CASE("vfs: nativni zapis do neexistujici slozky bez prav selze chybou, ne vyjimkou") {
    test_support::TempDir dir("vfs");
    std::ofstream(dir.path / "soubor") << "x";
    // Nadrazena "slozka" je ve skutecnosti soubor.
    const Status status = io::writeText(io::nativeVfs(), dir.file("soubor/pod/a.txt"), "data");
    CHECK_FALSE(status.ok());
    CHECK(status.code == ErrorCode::Io);
    std::string err;
    CHECK(io::nativeVfs().openWrite(dir.file("soubor/pod/a.txt"), &err) == nullptr);
    CHECK_FALSE(err.empty());
}

TEST_CASE("vfs: nazvy v UTF-8 (diakritika) projdou zapisem, vypisem i ctenim") {
    test_support::TempDir dir("vfs-utf8");
    io::Vfs& vfs = io::nativeVfs();
    const std::string path = vfs.join(dir.str(), "žluťoučký kůň.txt");
    REQUIRE(io::writeText(vfs, path, "úpěl").ok());
    CHECK(io::readText(vfs, path).value() == "úpěl");
    const std::vector<io::DirEntry> entries = vfs.list(dir.str());
    REQUIRE(entries.size() == 1u);
    CHECK(vfs.stat(entries[0].path).kind == io::FileKind::File);
}

TEST_CASE("vfs: stem a lowerExt") {
    CHECK(io::stem("a.tar.gz") == "a.tar");
    CHECK(io::stem("bez_pripony") == "bez_pripony");
    CHECK(io::stem(".skryty") == ".skryty");
    CHECK(io::lowerExt("FOTO.PNG") == ".png");
    CHECK(io::lowerExt("a.Ithaca") == ".ithaca");
    CHECK(io::lowerExt("bez_pripony").empty());
    CHECK(io::lowerExt(".skryty").empty());
}

TEST_CASE("mem_vfs: hook umi commit odmitnout a log drzi poradi zapisu") {
    io::MemVfs vfs;
    REQUIRE(io::writeText(vfs, "/d/prvni", "1").ok());
    vfs.setCommitHook([](const std::string& path) { return path != "/d/druhy"; });
    const Status refused = io::writeText(vfs, "/d/druhy", "2");
    CHECK_FALSE(refused.ok());
    CHECK(refused.code == ErrorCode::Io);
    CHECK(vfs.file("/d/druhy") == nullptr);
    REQUIRE(io::writeText(vfs, "/d/treti", "3").ok());
    CHECK(vfs.commitLog() == std::vector<std::string>{"/d/prvni", "/d/treti"});
    CHECK(vfs.text("/d/treti") == "3");
    CHECK(vfs.text("/d/neni").empty());
}

TEST_CASE("mem_vfs: generace souboru roste s kazdym zapisem") {
    io::MemVfs vfs;
    vfs.addText("/a", "1");
    const uint64_t first = vfs.stat("/a").mtime_ns;
    vfs.addText("/a", "1");   // stejny obsah, novy zapis
    CHECK(vfs.stat("/a").mtime_ns > first);
}
