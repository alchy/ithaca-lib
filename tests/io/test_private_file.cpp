// @component io-tests
// @purpose   Test souboru a slozek jen pro uzivatele (atomicky zapis, prava 0600/0700 / ACL, vynuceni a kontrola prav, symlinky) a vyhradniho zamku souboru.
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
#include <system_error>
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

    const Result<bool> dir_as_file = io::isPrivateFile(dir.str());
    REQUIRE_FALSE(dir_as_file.ok());
    CHECK(dir_as_file.error().code == ErrorCode::NotFound);

    const Status no_dir = io::writePrivateFile(dir.file("no-such-dir/secret.bin"), bytesOf("x"));
    CHECK(no_dir.code == ErrorCode::Io);
}

TEST_CASE("private_file: enforcePrivateFile zprisni existujici 0644 soubor na 0600 a odmitne chybejici ci slozku") {
    test_support::TempDir dir("enforce-private-file");
    const std::string log_path = dir.file("ap.log");
    {
        std::ofstream file(log_path, std::ios::binary);
        file << "log line";
    }
#if !defined(_WIN32)
    REQUIRE(::chmod(log_path.c_str(), 0644) == 0);
#endif
    CHECK_FALSE(io::isPrivateFile(log_path).valueOr(true));

    const Status enforced = io::enforcePrivateFile(log_path);
    REQUIRE_MESSAGE(enforced.ok(), errorText(enforced));
    CHECK(io::isPrivateFile(log_path).valueOr(false));
    CHECK(io::readAll(io::nativeVfs(), log_path).valueOr({}) == bytesOf("log line"));

#if !defined(_WIN32)
    struct stat info {};
    REQUIRE(::stat(log_path.c_str(), &info) == 0);
    CHECK((info.st_mode & 0777) == 0600);
#endif

    CHECK(io::enforcePrivateFile("").code == ErrorCode::InvalidArgument);
    CHECK(io::enforcePrivateFile(dir.file("missing.log")).code == ErrorCode::NotFound);
    CHECK(io::enforcePrivateFile(dir.str()).code == ErrorCode::InvalidArgument);
}

TEST_CASE("private_file: ensurePrivateDirectory zalozi a zprisni slozku na 0700 a isPrivateDirectory overi stav") {
    test_support::TempDir dir("private-directory");
    const std::string nested = dir.file("profiles/user_a/vault");

    CHECK(io::isPrivateDirectory(nested).error().code == ErrorCode::NotFound);

    const Status created = io::ensurePrivateDirectory(nested);
    REQUIRE_MESSAGE(created.ok(), errorText(created));
    CHECK(std::filesystem::is_directory(nested));
    const Result<bool> priv = io::isPrivateDirectory(nested);
    REQUIRE_MESSAGE(priv.ok(), errorText(priv.error()));
    CHECK(priv.value());

#if !defined(_WIN32)
    struct stat info {};
    REQUIRE(::stat(nested.c_str(), &info) == 0);
    CHECK((info.st_mode & 0777) == 0700);

    // Existujici slozka s uvolnenymi pravy 0755 se zprisni na 0700.
    REQUIRE(::chmod(nested.c_str(), 0755) == 0);
    CHECK_FALSE(io::isPrivateDirectory(nested).valueOr(true));
    REQUIRE(io::ensurePrivateDirectory(nested + "/").ok());
    CHECK(io::isPrivateDirectory(nested).valueOr(false));
    REQUIRE(::stat(nested.c_str(), &info) == 0);
    CHECK((info.st_mode & 0777) == 0700);
#endif

    // Soubor nelze pouzit jako soukromou slozku a nejsme zmateni typem.
    const std::string regular = dir.file("not-a-dir.txt");
    {
        std::ofstream file(regular, std::ios::binary);
        file << "data";
    }
    CHECK(io::ensurePrivateDirectory(regular).code == ErrorCode::Io);
    CHECK(io::isPrivateDirectory(regular).error().code == ErrorCode::NotFound);
    CHECK(io::ensurePrivateDirectory("").code == ErrorCode::InvalidArgument);
}

#if !defined(_WIN32)
TEST_CASE("private_file: koncove symlinky jsou odmitnuty u isPrivateFile, enforcePrivateFile i ensurePrivateDirectory") {
    test_support::TempDir dir("private-symlink");
    const std::string real_file = dir.file("real.key");
    REQUIRE(io::writePrivateFile(real_file, bytesOf("secret")).ok());
    const std::string victim_file = dir.file("victim.txt");
    {
        std::ofstream f(victim_file, std::ios::binary);
        f << "public";
    }
    REQUIRE(::chmod(victim_file.c_str(), 0644) == 0);

    const std::string file_link = dir.file("link.key");
    std::error_code ec;
    std::filesystem::create_symlink(real_file, file_link, ec);
    REQUIRE_FALSE(ec);
    CHECK_FALSE(io::isPrivateFile(file_link).valueOr(true));

    const std::string victim_link = dir.file("victim_link.txt");
    std::filesystem::create_symlink(victim_file, victim_link, ec);
    REQUIRE_FALSE(ec);
    CHECK(io::enforcePrivateFile(victim_link).code == ErrorCode::Io);
    struct stat victim_stat {};
    REQUIRE(::stat(victim_file.c_str(), &victim_stat) == 0);
    CHECK((victim_stat.st_mode & 0777) == 0644);   // cil symlinku nebyl zmenen

    const std::string real_dir = dir.file("real_dir");
    REQUIRE(io::ensurePrivateDirectory(real_dir).ok());
    const std::string dir_link = dir.file("dir_link");
    std::filesystem::create_directory_symlink(real_dir, dir_link, ec);
    REQUIRE_FALSE(ec);
    CHECK_FALSE(io::isPrivateDirectory(dir_link).valueOr(true));
    CHECK(io::ensurePrivateDirectory(dir_link).code == ErrorCode::Io);
}
#endif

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
