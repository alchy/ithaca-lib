// @component crypto_platform-tests
// @purpose   Test PlatformSecretStore se skutecnym ulozistem OS, jen na vyzadani: ulozeni, nacteni, smazani a soubezne loadOrCreateSecret (regrese WIP: prepis tajemstvi).
// @depends   crypto_platform
#include <doctest.h>

#include "../platform_test_util.h"
#include "os_keystore_test.h"

#include <ithaca/crypto/platform_secret_store.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;
using crypto::PlatformSecretStore;

namespace {

[[maybe_unused]] const bool kSkipAnnounced = os_keystore_test::announceSkip(!os_keystore_test::runStoreCases());

// Uklid polozky v ulozisti OS i pri selhani testu.
struct Cleanup {
    std::string service, account, dir;
    ~Cleanup() {
        if (os_keystore_test::runStoreCases()) {
            const Status deleted = PlatformSecretStore::deleteSecret(service, account, dir);
            CHECK(deleted.ok());
        }
    }
};

// Zadny soubor ve slozce neobsahuje bajty tajemstvi v otevrenem tvaru.
bool directoryContains(const std::filesystem::path& dir, const crypto::SecretBytes& secret) {
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec)) return false;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir)) {
        if (!entry.is_regular_file()) continue;
        std::ifstream              in(entry.path(), std::ios::binary);
        const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const auto view = secret.view();
        if (std::search(bytes.begin(), bytes.end(), view.begin(), view.end()) != bytes.end()) return true;
    }
    return false;
}

}  // namespace

TEST_CASE("secret_store: loadOrCreate vytvori, nacte stejne, prepis a smazani" * doctest::skip(!os_keystore_test::runStoreCases())) {
    if (!os_keystore_test::runStoreCases()) return;
    platform_test::TempDir dir("pss");
    Cleanup                cleanup{platform_test::uniqueName("pss"), "profile-1", dir.str()};

    CHECK(PlatformSecretStore::loadSecret(cleanup.service, cleanup.account, dir.str()).error().code == ErrorCode::NotFound);
    Result<crypto::SecretBytes> first = PlatformSecretStore::loadOrCreateSecret(cleanup.service, cleanup.account, dir.str());
    REQUIRE(first.ok());
    CHECK(first.value().size() == crypto::kDefaultPlatformSecretSize);
    Result<crypto::SecretBytes> again = PlatformSecretStore::loadOrCreateSecret(cleanup.service, cleanup.account, dir.str());
    REQUIRE(again.ok());
    CHECK(crypto::constantTimeEqual(first.value().view(), again.value().view()));
    CHECK_FALSE(directoryContains(dir.path, first.value()));

    // Jina delka nez ulozena = Format, ulozene tajemstvi se neprepise.
    CHECK(PlatformSecretStore::loadOrCreateSecret(cleanup.service, cleanup.account, dir.str(), 16).error().code == ErrorCode::Format);
    Result<crypto::SecretBytes> still = PlatformSecretStore::loadSecret(cleanup.service, cleanup.account, dir.str());
    REQUIRE(still.ok());
    CHECK(crypto::constantTimeEqual(first.value().view(), still.value().view()));

    const std::vector<uint8_t> replacement(48, 0x5A);
    REQUIRE(PlatformSecretStore::storeSecret(cleanup.service, cleanup.account, dir.str(), replacement).ok());
    Result<crypto::SecretBytes> replaced = PlatformSecretStore::loadSecret(cleanup.service, cleanup.account, dir.str());
    REQUIRE(replaced.ok());
    CHECK(crypto::constantTimeEqual(replaced.value().view(), replacement));

    REQUIRE(PlatformSecretStore::deleteSecret(cleanup.service, cleanup.account, dir.str()).ok());
    CHECK(PlatformSecretStore::loadSecret(cleanup.service, cleanup.account, dir.str()).error().code == ErrorCode::NotFound);
    CHECK(PlatformSecretStore::deleteSecret(cleanup.service, cleanup.account, dir.str()).ok());   // idempotentni
}

TEST_CASE("secret_store: soubezne loadOrCreate vrati vsem stejne tajemstvi (regrese WIP: druhy zapis prepsal prvni)" * doctest::skip(!os_keystore_test::runStoreCases())) {
    if (!os_keystore_test::runStoreCases()) return;
    platform_test::TempDir dir("pss-race");
    Cleanup                cleanup{platform_test::uniqueName("pss-race"), "profile-race", dir.str()};
    constexpr int          kThreads = 8;
    std::vector<std::vector<uint8_t>> seen(kThreads);
    std::vector<ErrorCode>            codes(kThreads, ErrorCode::Ok);
    std::vector<std::thread>          threads;
    for (int index = 0; index < kThreads; ++index) {
        threads.emplace_back([&, index] {
            Result<crypto::SecretBytes> secret = PlatformSecretStore::loadOrCreateSecret(cleanup.service, cleanup.account, dir.str());
            if (!secret.ok()) {
                codes[index] = secret.error().code;
                return;
            }
            seen[index].assign(secret.value().view().begin(), secret.value().view().end());
        });
    }
    for (std::thread& thread : threads) thread.join();
    for (int index = 0; index < kThreads; ++index) {
        CHECK(codes[index] == ErrorCode::Ok);
        CHECK(seen[index] == seen[0]);
    }
    Result<crypto::SecretBytes> stored = PlatformSecretStore::loadSecret(cleanup.service, cleanup.account, dir.str());
    REQUIRE(stored.ok());
    CHECK(crypto::constantTimeEqual(stored.value().view(), seen[0]));
}
