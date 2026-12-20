// @component crypto_platform-tests
// @purpose   Pomocnici testu uloziste OS: docasna slozka a jedinecne jmeno sluzby (polozky Keychain se nepotkaji mezi behy).
// @depends   -
#pragma once

#include <atomic>
#include <chrono>
#include <filesystem>
#include <string>
#include <system_error>

#if defined(_WIN32)
#  include <process.h>
#else
#  include <unistd.h>
#endif

namespace platform_test {

inline int processId() {
#if defined(_WIN32)
    return _getpid();
#else
    return static_cast<int>(getpid());
#endif
}

inline std::string uniqueName(const std::string& tag) {
    static std::atomic<int> counter{0};
    const auto              now = std::chrono::steady_clock::now().time_since_epoch().count();
    return "ithaca.test." + tag + "." + std::to_string(processId()) + "." + std::to_string(now) + "." +
           std::to_string(counter.fetch_add(1));
}

// Slozka <temp>/<jedinecne jmeno>; smaze se pri zaniku.
struct TempDir {
    std::filesystem::path path;
    explicit TempDir(const std::string& tag) {
        path = std::filesystem::temp_directory_path() / uniqueName(tag);
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
    TempDir(const TempDir&)            = delete;
    TempDir& operator=(const TempDir&) = delete;
    std::string str() const { return path.string(); }
};

}  // namespace platform_test
