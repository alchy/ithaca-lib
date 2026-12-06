// @component artifact-tests
// @purpose   Docasna slozka pro testy artifact: jedinecna pro proces i volani, po testu se smaze.
// @depends   -
//
// Testy NIKDY nezapisuji mimo docasnou slozku. Jmeno obsahuje cislo procesu a pocitadlo, aby se
// nepotkaly testy bezici soucasne (jiny worktree, opakovani v ctest).
#pragma once

#include <atomic>
#include <filesystem>
#include <string>
#include <system_error>

#if defined(_WIN32)
#  include <process.h>
#else
#  include <unistd.h>
#endif

namespace test_support {

inline int processId() {
#if defined(_WIN32)
    return _getpid();
#else
    return static_cast<int>(getpid());
#endif
}

// Slozka <temp>/ithaca-lib-test-<tag>-<pid>-<n>; existuje po dobu zivota objektu.
struct TempDir {
    std::filesystem::path path;

    explicit TempDir(const std::string& tag) {
        static std::atomic<int> counter{0};
        const int number = counter.fetch_add(1);
        path = std::filesystem::temp_directory_path() /
               ("ithaca-lib-test-" + tag + "-" + std::to_string(processId()) + "-" + std::to_string(number));
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
        std::filesystem::create_directories(path, ec);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    // Cesta ke slozce.
    std::string str() const { return path.string(); }
    // Cesta k souboru ve slozce.
    std::string file(const std::string& name) const { return (path / name).string(); }
};

}  // namespace test_support
