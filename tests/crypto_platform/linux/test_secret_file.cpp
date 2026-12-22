// @component crypto_platform-tests
// @purpose   Test secret_file (POSIX zaklad souborove zalohy linux_file): prava 0600/0700, odmitnuti odkazu a volnych prav, zapis bez prepisu i s prepisem, soubeh, smazani s prepisem; bezi na macOS i Linuxu.
// @depends   crypto_platform, io
#include <doctest.h>

#include "../platform_test_util.h"
#include "secret_file_posix.h"

#include <ithaca/io/private_file.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

using namespace ithaca;
namespace secret_file = crypto::platform::secret_file;

namespace {

crypto::ByteView bytesOf(const std::string& text) {
    return crypto::ByteView(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

std::string textOf(const crypto::SecretBytes& bytes) { return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()); }

mode_t modeOf(const std::filesystem::path& path) {
    struct stat info {};
    REQUIRE(::lstat(path.c_str(), &info) == 0);
    return info.st_mode & 07777;
}

struct PrivateDir {
    platform_test::TempDir root{"secret-file"};
    std::string            dir;
    PrivateDir() {
        dir = (root.path / "profile").string();
        REQUIRE(io::ensurePrivateDirectory(dir).ok());
    }
};

size_t entryCount(const std::string& dir) {
    size_t count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        (void)entry;
        ++count;
    }
    return count;
}

}  // namespace

TEST_CASE("secret_file: zapis bez prepisu, cteni, prava 0600 a zadny docasny soubor") {
    PrivateDir fixture;
    const Result<bool> created = secret_file::createExclusive(fixture.dir, "a.bin", bytesOf("first"));
    REQUIRE(created.ok());
    CHECK(created.value());
    CHECK(modeOf(std::filesystem::path(fixture.dir) / "a.bin") == 0600);
    const Result<bool> again = secret_file::createExclusive(fixture.dir, "a.bin", bytesOf("second"));
    REQUIRE(again.ok());
    CHECK_FALSE(again.value());   // uz existoval: obsah beze zmeny
    const Result<crypto::SecretBytes> read = secret_file::read(fixture.dir, "a.bin", 64);
    REQUIRE(read.ok());
    CHECK(textOf(read.value()) == "first");
    CHECK(entryCount(fixture.dir) == 1);   // docasne soubory uklizene
}

TEST_CASE("secret_file: prepis je atomicky a necha jen cilovy soubor") {
    PrivateDir fixture;
    REQUIRE(secret_file::replace(fixture.dir, "a.bin", bytesOf("one")).ok());
    REQUIRE(secret_file::replace(fixture.dir, "a.bin", bytesOf("two")).ok());
    const Result<crypto::SecretBytes> read = secret_file::read(fixture.dir, "a.bin", 64);
    REQUIRE(read.ok());
    CHECK(textOf(read.value()) == "two");
    CHECK(modeOf(std::filesystem::path(fixture.dir) / "a.bin") == 0600);
    CHECK(entryCount(fixture.dir) == 1);
}

TEST_CASE("secret_file: chybejici soubor i slozka = NotFound, prilis velky = Format, spatne jmeno = InvalidArgument") {
    PrivateDir fixture;
    CHECK(secret_file::read(fixture.dir, "none.bin", 64).error().code == ErrorCode::NotFound);
    CHECK(secret_file::read(fixture.dir + "/missing", "none.bin", 64).error().code == ErrorCode::NotFound);
    REQUIRE(secret_file::replace(fixture.dir, "big.bin", bytesOf("0123456789")).ok());
    CHECK(secret_file::read(fixture.dir, "big.bin", 9).error().code == ErrorCode::Format);
    CHECK(secret_file::read(fixture.dir, "big.bin", 10).ok());
    CHECK(secret_file::replace(fixture.dir, "../x", bytesOf("x")).code == ErrorCode::InvalidArgument);
    CHECK(secret_file::createExclusive(fixture.dir, "", bytesOf("x")).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("secret_file: odkaz misto souboru = VerificationFailed, cil odkazu se necte ani nemaze") {
    PrivateDir fixture;
    const std::filesystem::path target = fixture.root.path / "target.bin";
    {
        std::ofstream out(target, std::ios::binary);
        out << "outside";
    }
    ::chmod(target.c_str(), 0600);
    std::filesystem::create_symlink(target, std::filesystem::path(fixture.dir) / "a.bin");
    CHECK(secret_file::read(fixture.dir, "a.bin", 64).error().code == ErrorCode::VerificationFailed);
    CHECK(secret_file::remove(fixture.dir, "a.bin").code == ErrorCode::Io);
    CHECK(std::filesystem::exists(target));
    CHECK(std::filesystem::is_symlink(std::filesystem::path(fixture.dir) / "a.bin"));
}

TEST_CASE("secret_file: volna prava souboru = VerificationFailed") {
    PrivateDir fixture;
    REQUIRE(secret_file::replace(fixture.dir, "a.bin", bytesOf("x")).ok());
    const std::string path = fixture.dir + "/a.bin";
    REQUIRE(::chmod(path.c_str(), 0640) == 0);
    CHECK(secret_file::read(fixture.dir, "a.bin", 64).error().code == ErrorCode::VerificationFailed);
    REQUIRE(::chmod(path.c_str(), 0604) == 0);
    CHECK(secret_file::read(fixture.dir, "a.bin", 64).error().code == ErrorCode::VerificationFailed);
    // Smazani vlastniho souboru s volnymi pravy je v poradku (spravny smer).
    CHECK(secret_file::remove(fixture.dir, "a.bin").ok());
    CHECK_FALSE(std::filesystem::exists(path));
}

TEST_CASE("secret_file: slozka s volnymi pravy nebo odkaz na slozku = VerificationFailed (cteni i zapis)") {
    PrivateDir fixture;
    REQUIRE(secret_file::replace(fixture.dir, "a.bin", bytesOf("x")).ok());
    REQUIRE(::chmod(fixture.dir.c_str(), 0750) == 0);
    CHECK(secret_file::read(fixture.dir, "a.bin", 64).error().code == ErrorCode::VerificationFailed);
    CHECK(secret_file::replace(fixture.dir, "a.bin", bytesOf("y")).code == ErrorCode::VerificationFailed);
    CHECK(secret_file::checkPrivateDirectory(fixture.dir).code == ErrorCode::VerificationFailed);
    REQUIRE(::chmod(fixture.dir.c_str(), 0700) == 0);
    const std::string link = (fixture.root.path / "link").string();
    std::filesystem::create_directory_symlink(fixture.dir, link);
    CHECK(secret_file::read(link, "a.bin", 64).error().code == ErrorCode::VerificationFailed);
    CHECK(secret_file::createExclusive(link, "b.bin", bytesOf("x")).error().code == ErrorCode::VerificationFailed);
    CHECK_FALSE(std::filesystem::exists(std::filesystem::path(fixture.dir) / "b.bin"));
}

TEST_CASE("secret_file: soubor ciziho vlastnika = VerificationFailed (jen pod rootem)") {
    if (::geteuid() != 0) return;   // chown na ciziho uzivatele smi jen root (kontejner)
    PrivateDir fixture;
    REQUIRE(secret_file::replace(fixture.dir, "a.bin", bytesOf("x")).ok());
    const std::string path = fixture.dir + "/a.bin";
    REQUIRE(::chown(path.c_str(), 65534, 65534) == 0);
    CHECK(secret_file::read(fixture.dir, "a.bin", 64).error().code == ErrorCode::VerificationFailed);
    CHECK(secret_file::remove(fixture.dir, "a.bin").code == ErrorCode::Io);
    CHECK(std::filesystem::exists(path));
    REQUIRE(::chown(fixture.dir.c_str(), 65534, 65534) == 0);
    CHECK(secret_file::checkPrivateDirectory(fixture.dir).code == ErrorCode::VerificationFailed);
}

TEST_CASE("secret_file: smazani prepise a odstrani soubor; chybejici neni chyba") {
    PrivateDir fixture;
    REQUIRE(secret_file::replace(fixture.dir, "a.bin", bytesOf("secret")).ok());
    CHECK(secret_file::remove(fixture.dir, "a.bin").ok());
    CHECK_FALSE(std::filesystem::exists(std::filesystem::path(fixture.dir) / "a.bin"));
    CHECK(secret_file::remove(fixture.dir, "a.bin").ok());
    CHECK(secret_file::remove(fixture.dir + "/missing", "a.bin").ok());
}

TEST_CASE("secret_file: soubezny zapis bez prepisu - prave jeden vyhraje, ostatni ctou jeho obsah") {
    PrivateDir               fixture;
    constexpr int            kThreads = 8;
    std::atomic<int>         winners{0};
    std::atomic<int>         failures{0};
    std::vector<std::thread> threads;
    for (int index = 0; index < kThreads; ++index) {
        threads.emplace_back([&, index] {
            const std::string  content = "writer-" + std::to_string(index);
            const Result<bool> created = secret_file::createExclusive(fixture.dir, "race.bin", bytesOf(content));
            if (!created.ok()) failures.fetch_add(1);
            else if (created.value()) winners.fetch_add(1);
        });
    }
    for (std::thread& thread : threads) thread.join();
    CHECK(failures.load() == 0);
    CHECK(winners.load() == 1);
    const Result<crypto::SecretBytes> read = secret_file::read(fixture.dir, "race.bin", 64);
    REQUIRE(read.ok());
    CHECK(textOf(read.value()).rfind("writer-", 0) == 0);
    CHECK(entryCount(fixture.dir) == 1);
}

TEST_CASE("secret_file: smazani uklidi i docasne soubory po padu zapisu; hardlink se jen odpoji (review 3, 10b)") {
    PrivateDir fixture;
    const std::filesystem::path dir(fixture.dir);
    REQUIRE(secret_file::replace(fixture.dir, "a.bin", bytesOf("secret")).ok());
    // Zbytek po padu mezi zapisem a rename.
    { std::ofstream(dir / "a.bin.tmp.0123456789abcdef") << "leftover"; }
    REQUIRE(::chmod((dir / "a.bin.tmp.0123456789abcdef").c_str(), 0600) == 0);
    { std::ofstream(dir / "a.bin.tmp.other") << "not ours"; }   // jine jmeno: nesmi se smazat
    CHECK(secret_file::remove(fixture.dir, "a.bin").ok());
    CHECK_FALSE(std::filesystem::exists(dir / "a.bin"));
    CHECK_FALSE(std::filesystem::exists(dir / "a.bin.tmp.0123456789abcdef"));
    CHECK(std::filesystem::exists(dir / "a.bin.tmp.other"));
    // Hardlink: obsah pod druhym jmenem se nevynuluje.
    REQUIRE(secret_file::replace(fixture.dir, "b.bin", bytesOf("keep")).ok());
    REQUIRE(::link((dir / "b.bin").c_str(), (dir / "b-copy").c_str()) == 0);
    CHECK(secret_file::remove(fixture.dir, "b.bin").ok());
    std::ifstream copy(dir / "b-copy");
    std::string   content((std::istreambuf_iterator<char>(copy)), std::istreambuf_iterator<char>());
    CHECK(content == "keep");
}
