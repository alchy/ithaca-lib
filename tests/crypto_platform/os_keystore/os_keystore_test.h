// @component crypto_platform-tests
// @purpose   Testy se skutecnym ulozistem OS jen na vyzadani (ITHACA_TEST_OS_KEYSTORE=1): je uloziste, je vyzadano, znacka pro ctest Skipped.
// @depends   crypto_platform
#pragma once

#include <ithaca/crypto/platform_secret_store.h>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace os_keystore_test {

// Znacka na stdout: ctest pak test hlasi jako Skipped (SKIP_REGULAR_EXPRESSION v tests/crypto_platform/CMakeLists.txt).
inline constexpr const char* kSkipMarker = "ITHACA_OS_KEYSTORE_SKIPPED";

// Uzivatel testy uloziste OS vyzadal (ITHACA_TEST_OS_KEYSTORE=1).
inline bool optedIn() {
    const char* value = std::getenv("ITHACA_TEST_OS_KEYSTORE");
    return value != nullptr && std::string(value) == "1";
}

// Platforma ma skutecne uloziste OS, ktere tyto testy zkouseji (macOS Keychain, Windows DPAPI / CNG).
// Linux: skutecny trezor se v testech nepouziva; linuxove druhy overuje tests/crypto_platform/linux
// (falesny Secret Service).
inline bool storeAvailable() {
#if defined(__linux__)
    return false;
#else
    return std::string(ithaca::crypto::PlatformSecretStore::backendName()) != "unsupported";
#endif
}

// Testovy pripad smi sahnout na uloziste OS: uloziste je a uzivatel ho vyzadal.
inline bool runStoreCases() { return storeAvailable() && optedIn(); }

// Znacka pro ctest Skipped (na vsech platformach), kdyz program nespusti zadny pripad s ulozistem:
// bez vyzadani, nebo na platforme bez uloziste OS (Linux, viz storeAvailable). Vraci true (pro
// inicializaci promenne v oboru souboru, jednou na proces).
inline bool announceSkip(bool skipped) {
    if (skipped) {
        std::printf("%s: testy uloziste OS se preskakuji (%s)\n", kSkipMarker,
                    optedIn() ? "uloziste OS na teto platforme testy nepouzivaji" : "spustit: ITHACA_TEST_OS_KEYSTORE=1");
        std::fflush(stdout);
    }
    return true;
}

}  // namespace os_keystore_test
