// @component io-tests
// @purpose   Test soukrome slozky (doplnek S19 bod 19): zalozeni 0700, zprisneni 0755 i se soukromymi soubory uvnitr, odmitnuti symlinku, souboru a prazdne cesty.
// @depends   io
#include <doctest.h>

#include "io_test_dir.h"

#include <ithaca/io/private_file.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#if !defined(_WIN32)
#  include <sys/stat.h>
#  include <unistd.h>
#endif

using namespace ithaca;

namespace {

#if !defined(_WIN32)
unsigned modeOf(const std::filesystem::path& path) {
    struct stat info {};
    REQUIRE(::lstat(path.c_str(), &info) == 0);
    return static_cast<unsigned>(info.st_mode & 07777);
}
#endif

}  // namespace

TEST_CASE("private_directory: neexistujici slozka vznikne soukroma i s nadrazenymi slozkami") {
    test_support::TempDir dir("private-dir");
    const std::filesystem::path target = dir.path / "a" / "b" / "profile";
    REQUIRE(io::ensurePrivateDirectory(target.string()).ok());
    CHECK(std::filesystem::is_directory(target));
    const Result<bool> is_private = io::isPrivateDirectory(target.string());
    REQUIRE(is_private.ok());
    CHECK(is_private.value());
#if !defined(_WIN32)
    CHECK(modeOf(target) == 0700);
#endif
    // Idempotence: druhe volani projde a nic nezmeni.
    CHECK(io::ensurePrivateDirectory(target.string()).ok());
    CHECK(io::ensurePrivateDirectory(target.string() + "/").ok());
}

#if !defined(_WIN32)
TEST_CASE("private_directory: existujici slozka 0755 se zprisni na 0700 (regrese WIP: volnejsi prava zustala)") {
    test_support::TempDir dir("private-dir");
    const std::filesystem::path target = dir.path / "open";
    std::filesystem::create_directory(target);
    REQUIRE(::chmod(target.c_str(), 0755) == 0);
    const Result<bool> before = io::isPrivateDirectory(target.string());
    REQUIRE(before.ok());
    CHECK_FALSE(before.value());
    REQUIRE(io::ensurePrivateDirectory(target.string()).ok());
    CHECK(modeOf(target) == 0700);
    CHECK(io::isPrivateDirectory(target.string()).value());
    // Specialni bity (setgid) zmizi taky: vysledek je presne 0700.
    REQUIRE(::chmod(target.c_str(), 02770) == 0);
    REQUIRE(io::ensurePrivateDirectory(target.string()).ok());
    CHECK(modeOf(target) == 0700);
}

TEST_CASE("private_directory: symlink na slozku se odmita a jeho cil se nemeni") {
    test_support::TempDir dir("private-dir");
    const std::filesystem::path real = dir.path / "real";
    const std::filesystem::path link = dir.path / "link";
    std::filesystem::create_directory(real);
    REQUIRE(::chmod(real.c_str(), 0755) == 0);
    std::filesystem::create_directory_symlink(real, link);
    const Status status = io::ensurePrivateDirectory(link.string());
    CHECK(status.code == ErrorCode::Io);
    // I s koncovym lomitkem (jinak by se symlink nasledoval).
    CHECK(io::ensurePrivateDirectory(link.string() + "/").code == ErrorCode::Io);
    CHECK(modeOf(real) == 0755);
    const Result<bool> link_private = io::isPrivateDirectory(link.string());
    REQUIRE(link_private.ok());
    CHECK_FALSE(link_private.value());
}
#endif

TEST_CASE("private_directory: soubor misto slozky a prazdna cesta selzou") {
    test_support::TempDir dir("private-dir");
    const std::filesystem::path file = dir.path / "file";
    {
        std::ofstream out(file);
        out << "x";
    }
    CHECK(io::ensurePrivateDirectory(file.string()).code == ErrorCode::Io);
    CHECK(io::ensurePrivateDirectory("").code == ErrorCode::InvalidArgument);
    CHECK(io::isPrivateDirectory(file.string()).error().code == ErrorCode::NotFound);
    CHECK(io::isPrivateDirectory((dir.path / "missing").string()).error().code == ErrorCode::NotFound);
    CHECK(io::isPrivateDirectory("").error().code == ErrorCode::NotFound);
}

#if !defined(_WIN32)
TEST_CASE("private_directory: odkaz na soubor i visici odkaz -> false (ne NotFound)") {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / ("ithaca-pdir-link-" + std::to_string(::getpid()));
    std::filesystem::remove_all(root);
    REQUIRE(ithaca::io::ensurePrivateDirectory(root.string()).ok());
    const std::filesystem::path file = root / "file";
    { std::ofstream(file) << "x"; }
    std::filesystem::create_symlink(file, root / "to-file");
    std::filesystem::create_symlink(root / "missing", root / "dangling");
    for (const char* name : {"to-file", "dangling"}) {
        CAPTURE(name);
        const ithaca::Result<bool> result = ithaca::io::isPrivateDirectory((root / name).string());
        REQUIRE(result.ok());
        CHECK_FALSE(result.value());
    }
    std::filesystem::remove_all(root);
}
#endif

TEST_CASE("private_directory: zprisneni existujici slozky necha soukrome soubory v ni citelne") {
    // Regrese: zprisneni slozky s volnejsimi pravy nesmi soukromym souborum v ni vzit chraneny ACL
    // (readPrivateFile by je pak odmitl). Na Windows dostanou i bezne soubory a podslozky chraneny
    // ACL jen pro uzivatele.
    test_support::TempDir dir("private-dir-existing");
    const std::filesystem::path target = dir.path / "profile";
    std::filesystem::create_directories(target / "sub");
    const std::string secret = (target / "secret.bin").string();
    const uint8_t     bytes[] = {1, 2, 3};
    REQUIRE(io::writePrivateFile(secret, bytes).ok());
    std::ofstream(target / "sub" / "plain.txt") << "x";
    REQUIRE(io::ensurePrivateDirectory(target.string()).ok());
    const Result<bool> is_private = io::isPrivateDirectory(target.string());
    REQUIRE(is_private.ok());
    CHECK(is_private.value());
    const Result<std::vector<uint8_t>> read = io::readPrivateFile(secret, 16);
    REQUIRE(read.ok());
    CHECK(read.value() == std::vector<uint8_t>{1, 2, 3});
#if defined(_WIN32)
    const Result<bool> plain = io::isPrivateFile((target / "sub" / "plain.txt").string());
    REQUIRE(plain.ok());
    CHECK(plain.value());
    const Result<bool> sub = io::isPrivateDirectory((target / "sub").string());
    REQUIRE(sub.ok());
    CHECK(sub.value());
#endif
    CHECK(io::ensurePrivateDirectory(target.string()).ok());   // idempotentni
}

TEST_CASE("private_directory: soubory mizejici behem zprisneni (soubezny zapis .tmp) nezpusobi chybu") {
    // Potomek, ktery zmizi mezi vypisem a otevrenim, se preskoci (na Windows po overeni novym
    // vypisem slozky). Kazde kolo ma novou nesoukromou slozku, aby se potomci opravdu prochazeli.
    // Smysl ma jen na Windows (POSIX potomky neprochazi); jinde jen overi, ze zapis nevadi.
    test_support::TempDir dir("private-dir-vanishing");
    for (int round = 0; round < 30; ++round) {
        const std::filesystem::path target = dir.path / ("profile-" + std::to_string(round));
        std::filesystem::create_directories(target);
        for (int index = 0; index < 20; ++index) std::ofstream(target / ("keep-" + std::to_string(index))) << "x";
        std::atomic<bool> stop{false};
        std::atomic<bool> started{false};
        std::thread       churn([&] {
            for (int index = 0; !stop.load(); ++index) {
                if (index == 8) started.store(true);   // par souboru uz probehlo: zprisneni s nimi soupe
                const std::filesystem::path temp = target / ("w-" + std::to_string(index % 64) + ".tmp");
                std::ofstream(temp) << "data";
                std::error_code ignored;
                std::filesystem::remove(temp, ignored);
            }
        });
        while (!started.load()) std::this_thread::yield();
        const Status status = io::ensurePrivateDirectory(target.string());
        stop.store(true);
        churn.join();
        CHECK_MESSAGE(status.ok(), "round ", round, ": ", status.message);
    }
}

#if defined(_WIN32)
TEST_CASE("private_directory: hardlink ve volnejsi slozce = Io, slozka zustane nesoukroma; po odstraneni projde") {
    // FAIL-CLOSED pruchod potomku: soubor s vice jmeny by zprisneni prepsalo i mimo strom.
    test_support::TempDir dir("private-dir-hardlink");
    const std::filesystem::path target = dir.path / "profile";
    std::filesystem::create_directories(target);
    std::ofstream(dir.path / "outside.txt") << "x";
    std::filesystem::create_hard_link(dir.path / "outside.txt", target / "link.txt");
    const Status first = io::ensurePrivateDirectory(target.string());
    REQUIRE_FALSE(first.ok());
    CHECK(first.code == ErrorCode::Io);
    const Result<bool> is_private = io::isPrivateDirectory(target.string());
    REQUIRE(is_private.ok());
    CHECK_FALSE(is_private.value());
    CHECK_FALSE(io::ensurePrivateDirectory(target.string()).ok());   // opakovani projde potomky znovu
    std::filesystem::remove(target / "link.txt");
    CHECK(io::ensurePrivateDirectory(target.string()).ok());
}
#endif
