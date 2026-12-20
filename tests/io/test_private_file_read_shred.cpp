// @component io-tests
// @purpose   Test cteni soukromeho souboru (fail-closed: prava 0600, vlastnik, symbolicky odkaz, mez velikosti) a prepsani se smazanim (shredFile: odkaz se nenasleduje, chybejici soubor).
// @depends   io
#include <doctest.h>

#include "io_test_dir.h"

#include <ithaca/io/private_file.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#if !defined(_WIN32)
#  include <sys/stat.h>
#  include <unistd.h>
#endif

using namespace ithaca;

namespace {

std::vector<uint8_t> bytesOf(const std::string& text) { return std::vector<uint8_t>(text.begin(), text.end()); }

void writePlain(const std::string& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
}

std::string readPlain(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

}  // namespace

TEST_CASE("readPrivateFile: precte soubor zapsany writePrivateFile (0600)") {
    test_support::TempDir dir("private-read");
    const std::string path = dir.file("key.bin");
    REQUIRE(io::writePrivateFile(path, bytesOf("secret-key")).ok());

    const auto read = io::readPrivateFile(path, 64);
    REQUIRE_MESSAGE(read.ok(), errorText(read.error()));
    CHECK(read.value() == bytesOf("secret-key"));

    std::array<uint8_t, 10> exact{};
    const auto into = io::readPrivateFileInto(path, exact);
    REQUIRE(into.ok());
    CHECK(into.value() == 10);
    CHECK(std::vector<uint8_t>(exact.begin(), exact.end()) == bytesOf("secret-key"));

    // Prazdny soubor je platny.
    const std::string empty = dir.file("empty.bin");
    REQUIRE(io::writePrivateFile(empty, {}).ok());
    const auto empty_read = io::readPrivateFile(empty, 0);
    REQUIRE(empty_read.ok());
    CHECK(empty_read.value().empty());
}

TEST_CASE("readPrivateFile: chybejici soubor = NotFound, vetsi nez mez = Format") {
    test_support::TempDir dir("private-read-errors");
    CHECK(io::readPrivateFile(dir.file("missing.bin"), 64).error().code == ErrorCode::NotFound);

    const std::string path = dir.file("big.bin");
    REQUIRE(io::writePrivateFile(path, bytesOf("0123456789")).ok());
    CHECK(io::readPrivateFile(path, 9).error().code == ErrorCode::Format);
    std::array<uint8_t, 9> small{};
    CHECK(io::readPrivateFileInto(path, small).error().code == ErrorCode::Format);
}

#if !defined(_WIN32)
TEST_CASE("readPrivateFile: siroka prava, slozka a symbolicky odkaz se odmitnou (fail-closed)") {
    test_support::TempDir dir("private-read-posix");
    const std::string path = dir.file("key.bin");
    REQUIRE(io::writePrivateFile(path, bytesOf("secret")).ok());

    // 0640: skupina smi cist -> Io.
    REQUIRE(::chmod(path.c_str(), 0640) == 0);
    const auto group_readable = io::readPrivateFile(path, 64);
    REQUIRE_FALSE(group_readable.ok());
    CHECK(group_readable.error().code == ErrorCode::Io);
    REQUIRE(::chmod(path.c_str(), 0604) == 0);
    CHECK(io::readPrivateFile(path, 64).error().code == ErrorCode::Io);
    REQUIRE(::chmod(path.c_str(), 0600) == 0);
    CHECK(io::readPrivateFile(path, 64).ok());
    REQUIRE(::chmod(path.c_str(), 0400) == 0);   // jen pro cteni vlastnikem je stale soukromy
    CHECK(io::readPrivateFile(path, 64).ok());
    REQUIRE(::chmod(path.c_str(), 0600) == 0);

    // Symbolicky odkaz na soukromy soubor se odmitne (O_NOFOLLOW).
    const std::string link = dir.file("link.bin");
    REQUIRE(::symlink(path.c_str(), link.c_str()) == 0);
    const auto via_link = io::readPrivateFile(link, 64);
    REQUIRE_FALSE(via_link.ok());
    CHECK(via_link.error().code == ErrorCode::Io);

    // Slozka neni bezny soubor.
    const std::string folder = dir.file("folder");
    std::filesystem::create_directory(folder);
    ::chmod(folder.c_str(), 0700);
    CHECK(io::readPrivateFile(folder, 64).error().code == ErrorCode::Io);
}

TEST_CASE("shredFile: prepise a smaze soubor; prava 0600 i bez prava zapisu") {
    test_support::TempDir dir("shred");
    const std::string path = dir.file("key.bin");
    REQUIRE(io::writePrivateFile(path, bytesOf("secret-key-material")).ok());

    // Otevreny popisovac uvidi obsah po prepsani (stejny inode): same nuly.
    std::ifstream before(path, std::ios::binary);
    REQUIRE(io::shredFile(path).ok());
    CHECK_FALSE(std::filesystem::exists(path));
    const std::string after_shred((std::istreambuf_iterator<char>(before)), std::istreambuf_iterator<char>());
    CHECK(after_shred == std::string(19, '\0'));

    // Soubor bez prava zapisu: prepis selze, soubor se presto smaze, vrati se Io.
    const std::string read_only = dir.file("read-only.bin");
    REQUIRE(io::writePrivateFile(read_only, bytesOf("data")).ok());
    REQUIRE(::chmod(read_only.c_str(), 0400) == 0);
    const Status status = io::shredFile(read_only);
    if (::geteuid() != 0) {   // root zapsat smi
        CHECK(status.code == ErrorCode::Io);
    }
    CHECK_FALSE(std::filesystem::exists(read_only));

    CHECK(io::shredFile(dir.file("missing.bin")).code == ErrorCode::NotFound);
}

TEST_CASE("shredFile: symbolicky odkaz se nenasleduje ani nemaze, cil zustane netknuty") {
    test_support::TempDir dir("shred-link");
    const std::string target = dir.file("target.bin");
    writePlain(target, "do-not-touch");
    const std::string link = dir.file("link.bin");
    REQUIRE(::symlink(target.c_str(), link.c_str()) == 0);

    const Status status = io::shredFile(link);
    CHECK(status.code == ErrorCode::Io);
    CHECK(readPlain(target) == "do-not-touch");
    CHECK(std::filesystem::is_symlink(link));

    // Slozka se taky nemaze.
    const std::string folder = dir.file("folder");
    std::filesystem::create_directory(folder);
    CHECK(io::shredFile(folder).code == ErrorCode::Io);
    CHECK(std::filesystem::is_directory(folder));
}
#endif
