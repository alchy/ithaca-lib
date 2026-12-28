// @component crypto_platform-tests
// @purpose   Test PlatformDeviceKeys bez zapisu do uloziste OS: neplatne volby, Unsupported bez uloziste, jmena uloziste. Testy se skutecnym ulozistem: os_keystore/test_device_keys.cpp.
// @depends   crypto_platform
#include <doctest.h>

#include "platform_test_util.h"

#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>

#include <string>

using namespace ithaca;
using crypto::PlatformDeviceKeys;

namespace {

// Linux: skutecny trezor se v testech nepouziva; linuxove druhy overuje tests/crypto_platform/linux.
bool supported() {
#if defined(__linux__)
    return false;
#else
    return std::string(crypto::PlatformSecretStore::backendName()) != "unsupported";
#endif
}

}  // namespace

TEST_CASE("platform_device_keys: neplatne volby a id profilu") {
    PlatformDeviceKeys::Options empty;
    CHECK(PlatformDeviceKeys::open(empty).error().code == ErrorCode::InvalidArgument);
    CHECK(PlatformDeviceKeys::deleteKeys(empty).code == ErrorCode::InvalidArgument);
    CHECK(PlatformDeviceKeys::profileIdFromDirectory("").error().code == ErrorCode::InvalidArgument);
    const Result<std::string> a = PlatformDeviceKeys::profileIdFromDirectory("/tmp/ithaca-a");
    const Result<std::string> a2 = PlatformDeviceKeys::profileIdFromDirectory("/tmp/./ithaca-a");
    const Result<std::string> b = PlatformDeviceKeys::profileIdFromDirectory("/tmp/ithaca-b");
    REQUIRE(a.ok());
    REQUIRE(a2.ok());
    REQUIRE(b.ok());
    CHECK(a.value().size() == 64);
    CHECK(a.value() == a2.value());
    CHECK(a.value() != b.value());
}

TEST_CASE("platform_device_keys: bez uloziste OS Unsupported, nikdy softwarove klice (C-07)") {
#if defined(__linux__)
    return;   // Linux ma uloziste (linux_keyring / linux_file), viz tests/crypto_platform/linux
#endif
    if (supported()) return;
    platform_test::TempDir      dir{"pdk"};
    PlatformDeviceKeys::Options options;
    options.service_name = platform_test::uniqueName("pdk");
    options.account_or_profile_id = "profile-under-test";
    options.metadata_dir = (dir.path / "profile").string();
    const auto opened = PlatformDeviceKeys::open(options);
    CHECK(opened.error().code == ErrorCode::Unsupported);
}

TEST_CASE("platform_device_keys: jmena uloziste") {
    CHECK(std::string(crypto::deviceKeyStorageName(crypto::DeviceKeyStorage::Enclave)) == "enclave");
    CHECK(std::string(crypto::deviceKeyStorageName(crypto::DeviceKeyStorage::Tpm)) == "tpm");
    CHECK(std::string(crypto::deviceKeyStorageName(crypto::DeviceKeyStorage::Keychain)) == "keychain");
    CHECK(std::string(crypto::deviceKeyStorageName(crypto::DeviceKeyStorage::File)) == "file");
    CHECK(std::string(crypto::deviceKeyStorageName(crypto::DeviceKeyStorage::Keyring)) == "keyring");
}
