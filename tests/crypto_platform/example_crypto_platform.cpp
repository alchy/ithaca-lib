// @component crypto_platform-tests
// @purpose   Prekladany priklad ze stranky docs/api/crypto_platform.md: klice zarizeni a tajemstvi v ulozisti OS.
// @depends   crypto_platform, io
#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/io/private_file.h>

#include <cstdio>
#include <filesystem>
#include <string>

using namespace ithaca;

int main() {
    const std::string profile = (std::filesystem::temp_directory_path() / "ithaca-example-profile").string();
    // 1. Slozka profilu jen pro uzivatele.
    if (const Status dir = io::ensurePrivateDirectory(profile); !dir.ok()) {
        std::fprintf(stderr, "profil: %s\n", dir.message.c_str());
        return 1;
    }
    // 2. Klice zarizeni v ulozisti OS (Secure Enclave / Keychain, TPM / CNG).
    const Result<std::string> profile_id = crypto::PlatformDeviceKeys::profileIdFromDirectory(profile);
    if (!profile_id.ok()) return 1;
    crypto::PlatformDeviceKeys::Options options;
    options.service_name = "ithaca.example";
    options.account_or_profile_id = profile_id.value();
    options.metadata_dir = profile;
    auto keys = crypto::PlatformDeviceKeys::open(options);
    if (!keys.ok()) {
        if (keys.error().code == ErrorCode::Unsupported) return 0;   // Linux: uloziste OS zatim neni
        std::fprintf(stderr, "klice: %s\n", keys.error().message.c_str());
        return 1;
    }
    std::printf("uloziste klicu: %s (nove: %d)\n", keys.value()->storeKind().c_str(), keys.value()->created() ? 1 : 0);
    // 3. Klic lokalni databaze jako tajemstvi OS.
    const Result<crypto::SecretBytes> db_key = crypto::PlatformSecretStore::loadOrCreateSecret("ithaca.example", "db-key", profile);
    if (!db_key.ok()) {
        std::fprintf(stderr, "tajemstvi: %s\n", db_key.error().message.c_str());
        return 1;
    }
    // Uklid prikladu (v aplikaci az pri odstraneni profilu).
    const Status deleted_secret = crypto::PlatformSecretStore::deleteSecret("ithaca.example", "db-key", profile);
    const Status deleted_keys = keys.value()->deleteStoredKeys();
    if (!deleted_secret.ok() || !deleted_keys.ok()) return 1;
    std::error_code ec;
    std::filesystem::remove_all(profile, ec);
    return 0;
}
