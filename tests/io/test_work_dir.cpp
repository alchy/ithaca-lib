// @component io-tests
// @purpose   Test pracovni slozky nastroje: cesta, zalozeni se znackou, vycisteni jen oznacene slozky (na disku i v pameti).
// @depends   io
#include <doctest.h>

#include "io_test_dir.h"

#include <ithaca/io/mem_vfs.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/work_dir.h>

#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

using namespace ithaca;

TEST_CASE("work_dir: cesta je <koren>/<program>-work[/<polozka>]") {
    io::MemVfs vfs;
    CHECK(io::workDirPath(vfs, "/project", "vpiano-studio").valueOr("") == "/project/vpiano-studio-work");
    CHECK(io::workDirPath(vfs, "/project", "vpiano-studio", "PETROVICE").valueOr("") == "/project/vpiano-studio-work/PETROVICE");
    CHECK(vfs.stat("/project/vpiano-studio-work").kind == io::FileKind::None);   // cesta nic nevytvari

    for (const std::string& bad : std::vector<std::string>{"", ".", "..", "a/b", "a\\b", "../x", "a:b", "a*b", "a?b",
                                                               "a|b", "tab\there", " lead", "trail ", "dot.", std::string(65, 'x')}) {
        CAPTURE(bad);
        const Result<std::string> path = io::workDirPath(vfs, "/project", bad);
        REQUIRE_FALSE(path.ok());
        CHECK(path.error().code == ErrorCode::InvalidArgument);
    }
    CHECK(io::workDirPath(vfs, "/project", "tool", "../x").error().code == ErrorCode::InvalidArgument);
    CHECK(io::isValidWorkName("clip_01.v2"));
    // Mezera uvnitr jmena a znaky mimo ASCII jsou povolene.
    CHECK(io::isValidWorkName("Steinway D"));
    CHECK(io::isValidWorkName("a..b"));
    CHECK(io::isValidWorkName("P\xc5\x99\xc3\xadklad"));
    CHECK(io::workDirPath(vfs, "/project", "vpiano studio", "Steinway D").valueOr("") == "/project/vpiano studio-work/Steinway D");
    CHECK_FALSE(io::isValidWorkName(".."));
}

TEST_CASE("work_dir: zalozeni zapise znacku, vycisteni smaze obsah a slozku necha") {
    test_support::TempDir dir("io-work-dir");
    io::Vfs& vfs = io::nativeVfs();

    const Result<std::string> work = io::prepareWorkDir(vfs, dir.str(), "ithaca-editor", "clip");
    REQUIRE(work.ok());
    CHECK(vfs.stat(work.value()).kind == io::FileKind::Dir);
    CHECK(io::isWorkDir(vfs, work.value()));
    CHECK(vfs.filename(work.value()) == "clip");
    // Opakovane zalozeni nevadi a vraci tutez cestu.
    CHECK(io::prepareWorkDir(vfs, dir.str(), "ithaca-editor", "clip").valueOr("") == work.value());

    // Mezipamet: soubory i vnorene slozky.
    REQUIRE(io::writeText(vfs, vfs.join(work.value(), "frame_0001.jpg"), "a").ok());
    REQUIRE(io::writeText(vfs, vfs.join(vfs.join(work.value(), "crops"), "left.png"), "b").ok());
    REQUIRE(io::writeText(vfs, vfs.join(vfs.join(vfs.join(work.value(), "crops"), "deep"), "x.bin"), "c").ok());

    const Result<size_t> removed = io::clearWorkDir(vfs, work.value());
    REQUIRE(removed.ok());
    CHECK(removed.value() == 3u);
    CHECK(vfs.stat(work.value()).kind == io::FileKind::Dir);
    CHECK(io::isWorkDir(vfs, work.value()));                // znacka zustava
    CHECK(vfs.list(work.value()).size() == 1u);             // jen znacka
    CHECK(io::clearWorkDir(vfs, work.value()).valueOr(99) == 0u);
}

TEST_CASE("work_dir: slozka bez znacky se nikdy nemaze") {
    test_support::TempDir dir("io-work-dir");
    io::Vfs& vfs = io::nativeVfs();
    const std::string precious = dir.file("documents");
    REQUIRE(io::writeText(vfs, vfs.join(precious, "thesis.txt"), "important").ok());

    CHECK_FALSE(io::isWorkDir(vfs, precious));
    const Result<size_t> removed = io::clearWorkDir(vfs, precious);
    REQUIRE_FALSE(removed.ok());
    CHECK(removed.error().code == ErrorCode::InvalidArgument);
    CHECK(io::readText(vfs, vfs.join(precious, "thesis.txt")).valueOr("") == "important");
    CHECK(io::clearWorkDir(vfs, dir.file("missing")).error().code == ErrorCode::InvalidArgument);
    CHECK_FALSE(io::isWorkDir(vfs, ""));
}

TEST_CASE("work_dir: funguje i nad souborovym systemem v pameti") {
    io::MemVfs vfs;
    const Result<std::string> work = io::prepareWorkDir(vfs, "/project", "tool");
    REQUIRE(work.ok());
    CHECK(work.value() == "/project/tool-work");
    vfs.addText("/project/tool-work/a.bin", "a");
    vfs.addText("/project/tool-work/sub/b.bin", "b");
    vfs.addText("/project/other/keep.txt", "keep");

    CHECK(io::clearWorkDir(vfs, work.value()).valueOr(99) == 2u);
    CHECK(vfs.stat("/project/tool-work/a.bin").kind == io::FileKind::None);
    CHECK(vfs.stat("/project/tool-work/sub/b.bin").kind == io::FileKind::None);
    CHECK(vfs.text("/project/other/keep.txt") == "keep");
    CHECK(io::isWorkDir(vfs, work.value()));
}

TEST_CASE("work_dir: symbolicky odkaz v mezipameti se smaze jako odkaz, jeho cil zustane") {
    test_support::TempDir dir("io-work-dir");
    io::Vfs& vfs = io::nativeVfs();
    const std::string precious = dir.file("documents");
    REQUIRE(io::writeText(vfs, vfs.join(precious, "thesis.txt"), "important").ok());
    REQUIRE(io::writeText(vfs, vfs.join(vfs.join(precious, "sub"), "notes.txt"), "keep").ok());

    const Result<std::string> work = io::prepareWorkDir(vfs, dir.str(), "tool");
    REQUIRE(work.ok());
    REQUIRE(io::writeText(vfs, vfs.join(work.value(), "cache.bin"), "x").ok());

    // Odkaz na slozku a odkaz na soubor mimo mezipamet.
    std::error_code ec;
    std::filesystem::create_directory_symlink(precious, std::filesystem::path(work.value()) / "link_to_documents", ec);
    if (ec) {
        MESSAGE("symbolicke odkazy tu nejdou vytvorit (" << ec.message() << "), test se preskakuje");
        return;
    }
    std::filesystem::create_symlink(std::filesystem::path(precious) / "thesis.txt",
                                    std::filesystem::path(work.value()) / "link_to_thesis.txt", ec);
    REQUIRE_FALSE(ec);

    const Result<size_t> removed = io::clearWorkDir(vfs, work.value());
    REQUIRE(removed.ok());
    CHECK(vfs.list(work.value()).size() == 1u);   // zustala jen znacka
    // Cil odkazu je nedotceny.
    CHECK(io::readText(vfs, vfs.join(precious, "thesis.txt")).valueOr("") == "important");
    CHECK(io::readText(vfs, vfs.join(vfs.join(precious, "sub"), "notes.txt")).valueOr("") == "keep");
}
