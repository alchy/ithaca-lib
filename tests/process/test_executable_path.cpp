// @component process-tests
// @purpose   Test currentExecutablePath a resolveSiblingExecutable: cesta od OS, chybne jmeno, chybejici soubor, odkaz, pravo spusteni.
// @depends   process, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/process/process.h>

#include <filesystem>
#include <fstream>
#include <string>

#if !defined(_WIN32)
#  include <unistd.h>
#endif

using namespace ithaca;
namespace fs = std::filesystem;

namespace {

// Docasny soubor vedle testovaciho programu (resolveSiblingExecutable hleda jen tam); po testu se smaze.
struct SiblingFile {
    fs::path path;
    explicit SiblingFile(const std::string& name) {
        const Result<std::string> self = process::currentExecutablePath();
        REQUIRE(self.ok());
        path = fs::path(self.value()).parent_path() / name;
        std::error_code ec;
        fs::remove(path, ec);
    }
    ~SiblingFile() {
        std::error_code ec;
        fs::remove(path, ec);   // uklid v testu: chyba mazani neovlivni vysledek
    }
};

}  // namespace

TEST_CASE("executable_path: cesta k vlastnimu programu je absolutni a existuje") {
    const Result<std::string> self = process::currentExecutablePath();
    REQUIRE(self.ok());
    const fs::path path(self.value());
    CHECK(path.is_absolute());
    CHECK(fs::is_regular_file(path));
    CHECK(path.filename().string().find("test_process_executable_path") != std::string::npos);
}

TEST_CASE("executable_path: vlastni program je i svym sousedem") {
    const Result<std::string> self = process::currentExecutablePath();
    REQUIRE(self.ok());
    const Result<std::string> sibling = process::resolveSiblingExecutable(fs::path(self.value()).filename().string());
    REQUIRE(sibling.ok());
    CHECK(sibling.value() == self.value());
}

TEST_CASE("executable_path: jmeno s cestou nebo prazdne je InvalidArgument (audit LIB-1: zadne PATH ani CWD)") {
    for (const char* name : {"", ".", "..", "../ap-totp", "sub/ap-totp", "sub\\ap-totp", "C:ap-totp"}) {
        CAPTURE(name);
        const Result<std::string> result = process::resolveSiblingExecutable(name);
        REQUIRE_FALSE(result.ok());
        CHECK(result.error().code == ErrorCode::InvalidArgument);
    }
    const std::string with_nul("ap\0totp", 7);
    CHECK(process::resolveSiblingExecutable(with_nul).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("executable_path: chybejici soused je NotFound (nehleda v PATH)") {
    // "sh" je v PATH vzdy, vedle testu ale neni.
    const Result<std::string> result = process::resolveSiblingExecutable("sh");
    REQUIRE_FALSE(result.ok());
    CHECK(result.error().code == ErrorCode::NotFound);
}

#if !defined(_WIN32)
std::string uniqueName(const char* tag) { return std::string("ithaca-sibling-") + tag + "-" + std::to_string(::getpid()); }

TEST_CASE("executable_path: odkaz vedle programu se odmitne, i kdyz vede na spustitelny soubor (Io)") {
    SiblingFile link(uniqueName("link"));
    fs::create_symlink("/bin/sh", link.path);
    const Result<std::string> result = process::resolveSiblingExecutable(link.path.filename().string());
    REQUIRE_FALSE(result.ok());
    CHECK(result.error().code == ErrorCode::Io);
}

TEST_CASE("executable_path: soubor bez prava spusteni se odmitne (Io), se spustitelnym projde") {
    SiblingFile file(uniqueName("plain"));
    { std::ofstream(file.path) << "#!/bin/sh\n"; }
    fs::permissions(file.path, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace);
    const Result<std::string> denied = process::resolveSiblingExecutable(file.path.filename().string());
    REQUIRE_FALSE(denied.ok());
    CHECK(denied.error().code == ErrorCode::Io);

    fs::permissions(file.path, fs::perms::owner_exec, fs::perm_options::add);
    const Result<std::string> allowed = process::resolveSiblingExecutable(file.path.filename().string());
    REQUIRE(allowed.ok());
    CHECK(fs::path(allowed.value()) == file.path);
}
#else
TEST_CASE("executable_path: na Windows se doplni .exe") {
    SiblingFile file("ithaca-sibling-win.exe");
    { std::ofstream(file.path) << "x"; }
    const Result<std::string> result = process::resolveSiblingExecutable("ithaca-sibling-win");
    REQUIRE(result.ok());
    CHECK(fs::path(result.value()).filename() == "ithaca-sibling-win.exe");
}
#endif
