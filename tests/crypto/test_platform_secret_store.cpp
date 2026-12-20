// @component crypto-tests
// @purpose   Test PlatformSecretStore: ulozeni, aktualizace, persistence, fail-closed pri chybe, nulovy plaintext na disku a ciste mazani.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/crypto/random.h>
#include <ithaca/crypto/secret_bytes.h>

#include "crypto_test_util.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

using namespace ithaca;
using crypto::PlatformSecretStore;
using crypto_test::repeated;
using crypto_test::toHex;

namespace {

std::string uniqueToken() {
    std::array<uint8_t, 12> raw{};
    REQUIRE(crypto::randomBytes(raw).ok());
    return toHex(raw);
}

struct ScopedSecretTestSlot {
    std::string           service;
    std::string           account;
    std::filesystem::path dir;
    std::string           dir_utf8;

    explicit ScopedSecretTestSlot(const char* label) {
        const std::string tok = uniqueToken();
        service = "ithaca.test.pss." + std::string(label);
        account = "slot-" + tok;
        dir = std::filesystem::temp_directory_path() / ("ithaca_pss_test_" + tok);
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        const std::u8string u8 = dir.u8string();
        dir_utf8.assign(reinterpret_cast<const char*>(u8.data()), u8.size());
    }

    ~ScopedSecretTestSlot() {
        (void)PlatformSecretStore::deleteSecret(service, account, dir_utf8);
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }
};

// Prohleda kazdy soubor v `dir` a overi, ze v nem nikde nelezi podposloupnost `needle` (>= 8 B).
bool anyFileContainsSubsequence(const std::filesystem::path& dir, crypto::ByteView needle) {
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec)) return false;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        std::ifstream in(entry.path(), std::ios::binary);
        std::vector<uint8_t> content((std::istreambuf_iterator<char>(in)),
                                     std::istreambuf_iterator<char>());
        if (content.size() < needle.size()) continue;
        const auto it = std::search(content.begin(), content.end(), needle.begin(), needle.end());
        if (it != content.end()) return true;
    }
    return false;
}

}  // namespace

TEST_CASE("PlatformSecretStore: backendName odpovida aktualni platforme") {
    const std::string backend = PlatformSecretStore::backendName();
#if defined(__APPLE__)
    CHECK(backend == "macos_keychain");
#elif defined(_WIN32)
    CHECK(backend == "windows_dpapi");
#elif defined(__linux__)
    CHECK(backend == "linux_keyring");
#endif
}

TEST_CASE("PlatformSecretStore: ulozeni, nacteni, aktualizace, nulovy plaintext na disku a ciste smazani") {
    ScopedSecretTestSlot slot("roundtrip");

    // Pred ulozenim -> NotFound.
    const auto missing = PlatformSecretStore::loadSecret(slot.service, slot.account, slot.dir_utf8);
    REQUIRE_FALSE(missing.ok());
    CHECK(missing.error().code == ErrorCode::NotFound);

    // Ulozeni znameho 32B tajemstvi.
    std::array<uint8_t, 32> secret_v1{};
    for (size_t i = 0; i < secret_v1.size(); ++i) {
        secret_v1[i] = static_cast<uint8_t>(0xA5u ^ static_cast<uint8_t>(i * 7u));
    }
    REQUIRE(PlatformSecretStore::storeSecret(slot.service, slot.account, slot.dir_utf8, secret_v1).ok());

    // Na disku nesmi lezet ani 8B cast otevreneho tajemstvi!
    CHECK_FALSE(anyFileContainsSubsequence(slot.dir, crypto::ByteView(secret_v1.data(), 8)));
    CHECK_FALSE(anyFileContainsSubsequence(slot.dir, crypto::ByteView(secret_v1.data() + 16, 16)));

    const auto loaded_v1 = PlatformSecretStore::loadSecret(slot.service, slot.account, slot.dir_utf8);
    REQUIRE(loaded_v1.ok());
    CHECK(crypto::constantTimeEqual(loaded_v1.value().view(), secret_v1));

    // Aktualizace (SecItemUpdate / atomicke prepsani obalky) na 48B tajemstvi.
    std::array<uint8_t, 48> secret_v2{};
    for (size_t i = 0; i < secret_v2.size(); ++i) {
        secret_v2[i] = static_cast<uint8_t>(0x3Cu + static_cast<uint8_t>(i));
    }
    REQUIRE(PlatformSecretStore::storeSecret(slot.service, slot.account, slot.dir_utf8, secret_v2).ok());
    CHECK_FALSE(anyFileContainsSubsequence(slot.dir, crypto::ByteView(secret_v2.data(), 8)));

    const auto loaded_v2 = PlatformSecretStore::loadSecret(slot.service, slot.account, slot.dir_utf8);
    REQUIRE(loaded_v2.ok());
    CHECK(crypto::constantTimeEqual(loaded_v2.value().view(), secret_v2));

    // Trvale smazani a idempotence druheho smazani.
    REQUIRE(PlatformSecretStore::deleteSecret(slot.service, slot.account, slot.dir_utf8).ok());
    CHECK(PlatformSecretStore::loadSecret(slot.service, slot.account, slot.dir_utf8).error().code ==
          ErrorCode::NotFound);
    CHECK(PlatformSecretStore::deleteSecret(slot.service, slot.account, slot.dir_utf8).ok());
}

TEST_CASE("PlatformSecretStore::loadOrCreateSecret: trvalost a fail-closed pri nesouladu delky") {
    ScopedSecretTestSlot slot_a("create_a");
    ScopedSecretTestSlot slot_b("create_b");

    const auto created_a =
        PlatformSecretStore::loadOrCreateSecret(slot_a.service, slot_a.account, slot_a.dir_utf8, 32);
    REQUIRE(created_a.ok());
    REQUIRE(created_a.value().size() == 32);

    // Opakovane volani vrati bajtove shodne 32B tajemstvi.
    const auto reloaded_a =
        PlatformSecretStore::loadOrCreateSecret(slot_a.service, slot_a.account, slot_a.dir_utf8, 32);
    REQUIRE(reloaded_a.ok());
    CHECK(crypto::constantTimeEqual(created_a.value().view(), reloaded_a.value().view()));

    // Jiny ucet ma nezavisle nahodne tajemstvi.
    const auto created_b =
        PlatformSecretStore::loadOrCreateSecret(slot_b.service, slot_b.account, slot_b.dir_utf8, 32);
    REQUIRE(created_b.ok());
    CHECK_FALSE(crypto::constantTimeEqual(created_a.value().view(), created_b.value().view()));

    // Pozadavek na jinou delku (napr. 16 B misto ulozenych 32 B) selze fail-closed (Format)
    // a puvodni 32B klic zustane nedotceny!
    const auto mismatch =
        PlatformSecretStore::loadOrCreateSecret(slot_a.service, slot_a.account, slot_a.dir_utf8, 16);
    REQUIRE_FALSE(mismatch.ok());
    CHECK(mismatch.error().code == ErrorCode::Format);

    const auto intact = PlatformSecretStore::loadSecret(slot_a.service, slot_a.account, slot_a.dir_utf8);
    REQUIRE(intact.ok());
    CHECK(crypto::constantTimeEqual(intact.value().view(), created_a.value().view()));

    REQUIRE(PlatformSecretStore::deleteSecret(slot_a.service, slot_a.account, slot_a.dir_utf8).ok());
    REQUIRE(PlatformSecretStore::deleteSecret(slot_b.service, slot_b.account, slot_b.dir_utf8).ok());
}

TEST_CASE("PlatformSecretStore: validace neplatnych parametru") {
    ScopedSecretTestSlot slot("invalid");

    CHECK(PlatformSecretStore::loadSecret("", slot.account, slot.dir_utf8).error().code ==
          ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::loadSecret(slot.service, "", slot.dir_utf8).error().code ==
          ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::storeSecret(slot.service, slot.account, slot.dir_utf8, {}).code ==
          ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::storeSecret(
              slot.service, slot.account, slot.dir_utf8,
              repeated(0x11, crypto::kMaxPlatformSecretSize + 1))
              .code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::loadOrCreateSecret(slot.service, slot.account, slot.dir_utf8, 0)
              .error()
              .code == ErrorCode::InvalidArgument);
    CHECK(PlatformSecretStore::loadOrCreateSecret(
              slot.service, slot.account, slot.dir_utf8, crypto::kMaxPlatformSecretSize + 1)
              .error()
              .code == ErrorCode::InvalidArgument);
}
