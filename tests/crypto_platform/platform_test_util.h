// @component crypto_platform-tests
// @purpose   Pomocnici testu uloziste OS: docasna slozka, jedinecne jmeno sluzby (polozky Keychain se nepotkaji mezi behy) a volba "jen na vyzadani" (ITHACA_TEST_OS_KEYSTORE=1).
// @depends   -
#pragma once

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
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

// Testy, ktere zapisuji do skutecneho uloziste OS (macOS Keychain uzivatele, Windows DPAPI / CNG), bezi jen
// na vyzadani: promenna prostredi ITHACA_TEST_OS_KEYSTORE=1. Bezny beh testu do uloziste OS nikdy nezapisuje.
inline constexpr const char* kOsKeystoreSkipMarker = "ITHACA_OS_KEYSTORE_SKIPPED";

inline bool osKeystoreOptIn() {
    const char* value = std::getenv("ITHACA_TEST_OS_KEYSTORE");
    return value != nullptr && std::string(value) == "1";
}

// Na platforme s ulozistem OS bez vyzadani vypise znacku kOsKeystoreSkipMarker: ctest pak test hlasi
// jako Skipped (SKIP_REGULAR_EXPRESSION v tests/crypto_platform/CMakeLists.txt), ne jako prosly.
// Vraci true (pro inicializaci promenne v oboru souboru, jednou na proces).
inline bool announceOsKeystoreSkip(bool store_available) {
    if (store_available && !osKeystoreOptIn()) {
        std::printf("%s: testy uloziste OS se preskakuji (spustit: ITHACA_TEST_OS_KEYSTORE=1)\n", kOsKeystoreSkipMarker);
        std::fflush(stdout);
    }
    return true;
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
