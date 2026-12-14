// @component io-tests
// @purpose   Test souboru jen pro uzivatele (atomicky zapis, prava 0600 / ACL, kontrola prav) a vyhradniho zamku souboru.
// @depends   io
#include <doctest.h>

#include "io_test_dir.h"

#include <ithaca/io/native_vfs.h>
#include <ithaca/io/private_file.h>
#include <ithaca/io/vfs.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#if !defined(_WIN32)
#  include <sys/stat.h>
#endif

using namespace ithaca;

namespace {

std::vector<uint8_t> bytesOf(const std::string& text) { return std::vector<uint8_t>(text.begin(), text.end()); }

}  // namespace

TEST_CASE("private_file: zapis vytvori soubor jen pro uzivatele a prepis je atomicky") {
    test_support::TempDir dir("private-file");
    const std::string path = dir.file("secret.bin");

    REQUIRE(io::writePrivateFile(path, bytesOf("first")).ok());
    CHECK(io::readAll(io::nativeVfs(), path).valueOr({}) == bytesOf("first"));
    const Result<bool> private_first = io::isPrivateFile(path);
    REQUIRE_MESSAGE(private_first.ok(), errorText(private_first.error()));
    CHECK(private_first.value());

    // Prepis: novy obsah, prava zustavaji, docasny soubor nezbyde.
    REQUIRE(io::writePrivateFile(path, bytesOf("second, longer")).ok());
    CHECK(io::readAll(io::nativeVfs(), path).valueOr({}) == bytesOf("second, longer"));
    CHECK(io::isPrivateFile(path).valueOr(false));
    CHECK_FALSE(std::filesystem::exists(path + ".tmp"));

    // Prazdny obsah je platny soubor.
    REQUIRE(io::writePrivateFile(path, {}).ok());
    CHECK(std::filesystem::file_size(path) == 0);

#if !defined(_WIN32)
    struct stat info {};
    REQUIRE(::stat(path.c_str(), &info) == 0);
    CHECK((info.st_mode & 0777) == 0600);
#endif
}

TEST_CASE("private_file: bezne zalozeny soubor neni soukromy; chybejici soubor a slozka jsou chyba") {
    test_support::TempDir dir("private-file-plain");
    const std::string plain = dir.file("plain.txt");
    {
        std::ofstream file(plain, std::ios::binary);
        file << "x";
    }
#if !defined(_WIN32)
    REQUIRE(::chmod(plain.c_str(), 0644) == 0);
#endif
    const Result<bool> is_private = io::isPrivateFile(plain);
    REQUIRE_MESSAGE(is_private.ok(), errorText(is_private.error()));
    CHECK_FALSE(is_private.value());   // Windows: ACL zdedeny ze slozky; POSIX: prava pro skupinu a ostatni

    const Result<bool> missing = io::isPrivateFile(dir.file("missing.bin"));
    REQUIRE_FALSE(missing.ok());
    CHECK(missing.error().code == ErrorCode::NotFound);

    const Status no_dir = io::writePrivateFile(dir.file("no-such-dir/secret.bin"), bytesOf("x"));
    CHECK(no_dir.code == ErrorCode::Io);
}

TEST_CASE("file_lock: druhy zamek teze cesty selze hned, po uvolneni jde ziskat znovu") {
    test_support::TempDir dir("file-lock");
    const std::string path = dir.file("app.lock");

    Result<std::unique_ptr<io::FileLock>> first = io::FileLock::acquire(path);
    REQUIRE_MESSAGE(first.ok(), errorText(first.error()));
    CHECK(first.value()->path() == path);

    const Result<std::unique_ptr<io::FileLock>> second = io::FileLock::acquire(path);
    REQUIRE_FALSE(second.ok());
    CHECK(second.error().code == ErrorCode::Busy);

    // Jina cesta se nezamyka.
    CHECK(io::FileLock::acquire(dir.file("other.lock")).ok());

    first.value().reset();
    const Result<std::unique_ptr<io::FileLock>> again = io::FileLock::acquire(path);
    CHECK_MESSAGE(again.ok(), errorText(again.error()));

    const Result<std::unique_ptr<io::FileLock>> no_dir = io::FileLock::acquire(dir.file("no-such-dir/app.lock"));
    REQUIRE_FALSE(no_dir.ok());
    CHECK(no_dir.error().code == ErrorCode::Io);
}
