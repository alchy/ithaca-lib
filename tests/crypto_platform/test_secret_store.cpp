// @component crypto_platform-tests
// @purpose   Test PlatformSecretStore: ulozeni, nacteni, smazani, fail-closed vstupy a soubezne loadOrCreateSecret (regrese WIP: prepis tajemstvi).
// @depends   crypto_platform
#include <doctest.h>

#include "platform_test_util.h"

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

// Linux: skutecny trezor se v testech nepouziva; viz tests/crypto_platform/linux (doplnek add/linux-keys).
bool supported() {
#if defined(__linux__)
    return false;
#else
    return std::string(PlatformSecretStore::backendName()) != "unsupported";
#endif
}

// Skutecne uloziste OS jen na vyzadani (platform_test::osKeystoreOptIn); jinak se tyto testy preskoci.
bool storeTests() { return supported() && platform_test::osKeystoreOptIn(); }
[[maybe_unused]] const bool kSkipAnnounced = platform_test::announceOsKeystoreSkip(supported());

// Uklid polozky v ulozisti OS i pri selhani testu.
struct Cleanup {
    std::string service, account, dir;
    ~Cleanup() {
        if (storeTests()) {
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

TEST_CASE("secret_store: loadOrCreate vytvori, nacte stejne, prepis a smazani" * doctest::skip(!storeTests())) {
    if (!storeTests()) return;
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

TEST_CASE("secret_store: soubezne loadOrCreate vrati vsem stejne tajemstvi (regrese WIP: druhy zapis prepsal prvni)" * doctest::skip(!storeTests())) {
    if (!storeTests()) return;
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

TEST_CASE("secret_store: bajt 0 ve service nebo account = InvalidArgument (sloty se nepotkaji)") {
    using namespace std::string_literals;
    const std::string dir = (std::filesystem::temp_directory_path() / "ithaca-nul-test").string();
    CHECK(PlatformSecretStore::loadSecret("a\0b"s, "c", dir).error().code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::loadSecret("a", "b\0c"s, dir).error().code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::storeSecret("a", "b\0c"s, dir, std::vector<uint8_t>(4, 1)).code == ErrorCode::InvalidArgument);
}
