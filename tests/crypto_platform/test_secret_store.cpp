// @component crypto_platform-tests
// @purpose   Test PlatformSecretStore bez zapisu do uloziste OS: jmeno backendu, fail-closed vstupy, Unsupported bez uloziste. Testy se skutecnym ulozistem: os_keystore/test_secret_store.cpp.
// @depends   crypto_platform
#include <doctest.h>

#include "platform_test_util.h"

#include <ithaca/crypto/platform_secret_store.h>

#include <filesystem>
#include <string>
#include <vector>

using namespace ithaca;
using crypto::PlatformSecretStore;

namespace {

// Linux: skutecny trezor se v testech nepouziva; viz tests/crypto_platform/linux (doplnek add/linux-keys).
bool supported() {
#if defined(__linux__)
    return false;
#else
    return std::string(PlatformSecretStore::backendName()) != "unsupported";
#endif
}

}  // namespace

TEST_CASE("secret_store: jmeno backendu podle platformy") {
#if defined(__APPLE__)
    CHECK(std::string(PlatformSecretStore::backendName()) == "macos_keychain");
#elif defined(_WIN32)
    CHECK(std::string(PlatformSecretStore::backendName()) == "windows_dpapi");
#elif defined(__linux__)
    // Jmeno zavisi na trezoru (dotaz na D-Bus); overuje ho tests/crypto_platform/linux s fake trezorem.
#else
    CHECK(std::string(PlatformSecretStore::backendName()) == "unsupported");
#endif
}

TEST_CASE("secret_store: neplatne vstupy jsou InvalidArgument na vsech platformach (regrese WIP: macOS nekontroloval metadata_dir)") {
    const std::vector<uint8_t> secret(32, 0x42);
    CHECK(PlatformSecretStore::storeSecret("", "a", "/tmp/x", secret).code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::storeSecret("s", "", "/tmp/x", secret).code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::storeSecret("s", "a", "", secret).code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::storeSecret("s", "a", "/tmp/x", {}).code == ErrorCode::InvalidArgument);
    const std::vector<uint8_t> too_big(crypto::kMaxPlatformSecretSize + 1, 1);
    CHECK(PlatformSecretStore::storeSecret("s", "a", "/tmp/x", too_big).code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::loadOrCreateSecret("s", "a", "/tmp/x", 0).error().code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::loadSecret("s", "a", "").error().code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::deleteSecret("s", "", "/tmp/x").code == ErrorCode::InvalidArgument);
}

TEST_CASE("secret_store: bez uloziste OS vse vraci Unsupported, nikdy soubor s tajemstvim") {
#if defined(__linux__)
    return;   // Linux ma uloziste (linux_keyring / linux_file), viz tests/crypto_platform/linux
#endif
    if (supported()) return;
    platform_test::TempDir dir("pss-none");
    CHECK(PlatformSecretStore::loadOrCreateSecret("s", "a", dir.str()).error().code == ErrorCode::Unsupported);
    CHECK_FALSE(std::filesystem::exists(dir.path));
}

TEST_CASE("secret_store: bajt 0 ve service nebo account = InvalidArgument (sloty se nepotkaji)") {
    using namespace std::string_literals;
    const std::string dir = (std::filesystem::temp_directory_path() / "ithaca-nul-test").string();
    CHECK(PlatformSecretStore::loadSecret("a\0b"s, "c", dir).error().code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::loadSecret("a", "b\0c"s, dir).error().code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::storeSecret("a", "b\0c"s, dir, std::vector<uint8_t>(4, 1)).code == ErrorCode::InvalidArgument);
}
