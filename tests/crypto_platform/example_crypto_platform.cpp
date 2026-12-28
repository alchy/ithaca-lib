// @component crypto_platform-tests
// @purpose   Prekladany priklad ze stranky docs/api/crypto_platform.md: klice zarizeni a tajemstvi v ulozisti OS.
// @depends   crypto_platform, io
#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/io/private_file.h>

#include "os_keystore/os_keystore_test.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>

using namespace ithaca;

namespace {

// Test bezi s nahodnym jmenem sluzby a slozky (soubehy, polozky po jinem buildu by v Keychain cekaly
// na dialog pristupu) a po sobe uklidi na kazde ceste, i pri chybe.
struct Cleanup {
    std::string service, profile;
    ~Cleanup() {
        crypto::PlatformDeviceKeys::Options options;
        options.service_name = service;
        options.metadata_dir = profile;
        const Result<std::string> id = crypto::PlatformDeviceKeys::profileIdFromDirectory(profile);
        if (id.ok()) {
            options.account_or_profile_id = id.value();
            const Status keys = crypto::PlatformDeviceKeys::deleteKeys(options);
            if (!keys.ok() && keys.code != ErrorCode::Unsupported) std::fprintf(stderr, "uklid klicu: %s\n", keys.message.c_str());
        }
        const Status secret = crypto::PlatformSecretStore::deleteSecret(service, "db-key", profile);
        if (!secret.ok() && secret.code != ErrorCode::Unsupported) std::fprintf(stderr, "uklid tajemstvi: %s\n", secret.message.c_str());
        std::error_code ec;
        std::filesystem::remove_all(profile, ec);
        if (ec) std::fprintf(stderr, "uklid slozky: %s\n", ec.message().c_str());
    }
};

}  // namespace

int main() {
    // Priklad zapisuje do skutecneho uloziste OS: bezi jen na vyzadani (ITHACA_TEST_OS_KEYSTORE=1), jinak
    // vypise znacku a ctest ho hlasi jako Skipped.
    if (!os_keystore_test::optedIn()) {
        (void)os_keystore_test::announceSkipUnlessOptedIn();
        return 0;
    }
    const std::string suffix = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const std::string service = "ithaca.example.test." + suffix;
    const std::string profile = (std::filesystem::temp_directory_path() / ("ithaca-example-profile-" + suffix)).string();
    const Cleanup     cleanup{service, profile};
    // 1. Slozka profilu jen pro uzivatele.
    if (const Status dir = io::ensurePrivateDirectory(profile); !dir.ok()) {
        std::fprintf(stderr, "profil: %s\n", dir.message.c_str());
        return 1;
    }
    // 2. Klice zarizeni v ulozisti OS (Secure Enclave / Keychain, TPM / CNG, Linux: Secret Service / soubor).
    const Result<std::string> profile_id = crypto::PlatformDeviceKeys::profileIdFromDirectory(profile);
    if (!profile_id.ok()) return 1;
    crypto::PlatformDeviceKeys::Options options;
    options.service_name = service;
    options.account_or_profile_id = profile_id.value();
    options.metadata_dir = profile;
    auto keys = crypto::PlatformDeviceKeys::open(options);
    if (!keys.ok()) {
        if (keys.error().code == ErrorCode::Unsupported) return 0;   // system bez uloziste OS (mimo macOS, Windows, Linux)
        std::fprintf(stderr, "klice: %s\n", keys.error().message.c_str());
        return 1;
    }
    std::printf("uloziste klicu: %s (%s, nove: %d)\n", keys.value()->storeKind().c_str(),
                crypto::deviceKeyStorageName(keys.value()->storage()), keys.value()->created() ? 1 : 0);
    // 3. Klic lokalni databaze jako tajemstvi OS.
    const Result<crypto::SecretBytes> db_key = crypto::PlatformSecretStore::loadOrCreateSecret(service, "db-key", profile);
    if (!db_key.ok()) {
        std::fprintf(stderr, "tajemstvi: %s\n", db_key.error().message.c_str());
        return 1;
    }
    // Uklid prikladu (v aplikaci az pri odstraneni profilu).
    const Status deleted_secret = crypto::PlatformSecretStore::deleteSecret(service, "db-key", profile);
    const Status deleted_keys = keys.value()->deleteStoredKeys();
    if (!deleted_secret.ok() || !deleted_keys.ok()) return 1;
    return 0;
}
