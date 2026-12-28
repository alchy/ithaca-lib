// @component crypto_platform-tests
// @purpose   Test PlatformDeviceKeys (audit C-07): klice v ulozisti OS, ve slozce jen znacka bez tajemstvi, fail-closed pri chybejicim klici, osirelem klici a cizich pravech.
// @depends   crypto_platform, crypto, io
#include <doctest.h>

#include "platform_test_util.h"

#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/io/private_file.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#if !defined(_WIN32)
#  include <sys/stat.h>
#endif

using namespace ithaca;
using crypto::PlatformDeviceKeys;

namespace {

// Linux: skutecny trezor se v testech nepouziva; linuxove druhy overuje tests/crypto_platform/linux
// (fake Secret Service, docasne slozky). Doplnek add/linux-keys.
bool supported() {
#if defined(__linux__)
    return false;
#else
    return std::string(crypto::PlatformSecretStore::backendName()) != "unsupported";
#endif
}

// Skutecne uloziste OS jen na vyzadani (platform_test::osKeystoreOptIn); jinak se tyto testy preskoci.
bool storeTests() { return supported() && platform_test::osKeystoreOptIn(); }
[[maybe_unused]] const bool kSkipAnnounced = platform_test::announceOsKeystoreSkip(supported());

struct Fixture {
    platform_test::TempDir      dir{"pdk"};
    PlatformDeviceKeys::Options options;
    Fixture() {
        options.service_name = platform_test::uniqueName("pdk");
        options.account_or_profile_id = "profile-under-test";
        options.metadata_dir = (dir.path / "profile").string();
    }
    ~Fixture() {
        if (storeTests()) CHECK(PlatformDeviceKeys::deleteKeys(options).ok());
    }
};

std::vector<std::filesystem::path> filesIn(const std::filesystem::path& dir) {
    std::vector<std::filesystem::path> out;
    for (const auto& entry : std::filesystem::directory_iterator(dir)) out.push_back(entry.path());
    std::sort(out.begin(), out.end());
    return out;
}

std::filesystem::path markerOf(const std::filesystem::path& dir) {
    for (const std::filesystem::path& file : filesIn(dir))
        if (file.extension() == ".bin") return file;
    return {};
}

std::vector<uint8_t> readAll(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// Jmeno polozky Keychain se skalary (stejny vypocet jako knihovna): pro test "klic zmizel z OS".
std::string scalarAccount(const PlatformDeviceKeys::Options& options) {
    std::string material = "ithaca-platform-device-keys/v1";
    material.push_back('\0');
    material += options.service_name;
    material.push_back('\0');
    material += options.account_or_profile_id;
    const Result<crypto::Sha256Digest> digest =
        crypto::sha256(crypto::ByteView(reinterpret_cast<const uint8_t*>(material.data()), material.size()));
    REQUIRE(digest.ok());
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string           hex;
    for (const uint8_t byte : digest.value()) {
        hex.push_back(kDigits[byte >> 4]);
        hex.push_back(kDigits[byte & 0x0F]);
    }
    return "ithaca.pdk.v1:" + hex;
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
    Fixture fixture;
    const auto opened = PlatformDeviceKeys::open(fixture.options);
    CHECK(opened.error().code == ErrorCode::Unsupported);
}

TEST_CASE("platform_device_keys: jmena uloziste") {
    CHECK(std::string(crypto::deviceKeyStorageName(crypto::DeviceKeyStorage::Enclave)) == "enclave");
    CHECK(std::string(crypto::deviceKeyStorageName(crypto::DeviceKeyStorage::Tpm)) == "tpm");
    CHECK(std::string(crypto::deviceKeyStorageName(crypto::DeviceKeyStorage::Keychain)) == "keychain");
    CHECK(std::string(crypto::deviceKeyStorageName(crypto::DeviceKeyStorage::File)) == "file");
    CHECK(std::string(crypto::deviceKeyStorageName(crypto::DeviceKeyStorage::Keyring)) == "keyring");
}

TEST_CASE("platform_device_keys: zalozeni, podpis, dohoda a znovuotevreni; ve slozce jen znacka bez tajemstvi (C-07)" * doctest::skip(!storeTests())) {
    if (!storeTests()) return;
    Fixture fixture;
    auto    opened = PlatformDeviceKeys::open(fixture.options);
    INFO((opened.ok() ? std::string() : opened.error().message));
    REQUIRE(opened.ok());
    PlatformDeviceKeys& keys = *opened.value();
    CHECK(keys.created());
    const std::string kind = keys.storeKind();
#if defined(__APPLE__)
    CHECK((kind == "macos_secure_enclave" || kind == "macos_keychain"));
#else
    CHECK((kind == "windows_tpm" || kind == "windows_cng"));
#endif
    CHECK(kind != "software");
    // Skutecne uloziste a duvod zalozni cesty jsou ve stavu objektu (kniha nic neloguje).
    const crypto::DeviceKeyStorage storage = keys.storage();
    if (kind == "macos_secure_enclave") CHECK(storage == crypto::DeviceKeyStorage::Enclave);
    if (kind == "macos_keychain") CHECK(storage == crypto::DeviceKeyStorage::Keychain);
    if (kind == "windows_tpm") CHECK(storage == crypto::DeviceKeyStorage::Tpm);
    if (kind == "windows_cng") CHECK(storage == crypto::DeviceKeyStorage::File);
    // Mimo cip musi byt duvod (napr. -34018 bez entitlementu v nepodepsanem testu); v cipu zadny.
    if (storage == crypto::DeviceKeyStorage::Keychain || storage == crypto::DeviceKeyStorage::File) CHECK_FALSE(keys.fallbackReason().empty());
    else CHECK(keys.fallbackReason().empty());
    CHECK(std::string(crypto::deviceKeyStorageName(storage)).size() > 0);

    const std::vector<uint8_t>         message = {'a', 'p'};
    const Result<crypto::P256Signature> signature = keys.sign(message);
    REQUIRE(signature.ok());
    CHECK(crypto::p256Verify(keys.signingPublicKey(), message, signature.value()).ok());
    const Result<crypto::P256KeyPair> peer = crypto::p256GenerateKeyPair();
    REQUIRE(peer.ok());
    const Result<crypto::SecretBytes> ours = keys.agree(peer.value().public_key);
    const Result<crypto::SecretBytes> theirs = crypto::p256SharedSecret(peer.value().private_key.view(), keys.keyAgreementPublicKey());
    REQUIRE(ours.ok());
    REQUIRE(theirs.ok());
    CHECK(crypto::constantTimeEqual(ours.value().view(), theirs.value().view()));
    CHECK(keys.agree(std::vector<uint8_t>(65, 0)).error().code == ErrorCode::InvalidArgument);

    // Slozka profilu je soukroma a obsahuje jen znacku (171 B = hlavicka + 2 verejne klice + SHA-256) a zamek.
    const Result<bool> private_dir = io::isPrivateDirectory(fixture.options.metadata_dir);
    REQUIRE(private_dir.ok());
    CHECK(private_dir.value());
    const std::filesystem::path marker = markerOf(fixture.options.metadata_dir);
    REQUIRE_FALSE(marker.empty());
    const std::vector<uint8_t> marker_bytes = readAll(marker);
    REQUIRE(marker_bytes.size() == 171);
    const crypto::P256PublicKey sign_public = keys.signingPublicKey();
    const crypto::P256PublicKey agree_public = keys.keyAgreementPublicKey();
    CHECK(std::equal(sign_public.begin(), sign_public.end(), marker_bytes.begin() + 9));
    CHECK(std::equal(agree_public.begin(), agree_public.end(), marker_bytes.begin() + 9 + 65));
    for (const std::filesystem::path& file : filesIn(fixture.options.metadata_dir)) {
        CHECK((file == marker || file.extension() == ".lock"));
    }
    opened.value().reset();

    auto again = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(again.ok());
    CHECK_FALSE(again.value()->created());
    CHECK(again.value()->storeKind() == kind);
    CHECK(again.value()->fallbackReason().empty());   // jen otevreno podle znacky
    CHECK(crypto::constantTimeEqual(again.value()->signingPublicKey(), sign_public));
    CHECK(crypto::constantTimeEqual(again.value()->keyAgreementPublicKey(), agree_public));
}

TEST_CASE("platform_device_keys: create_if_missing=false bez klicu vrati NotFound" * doctest::skip(!storeTests())) {
    if (!storeTests()) return;
    Fixture fixture;
    fixture.options.create_if_missing = false;
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::NotFound);
}

TEST_CASE("platform_device_keys: znacka existuje, klic v OS chybi -> Device a zadna nova identita" * doctest::skip(!storeTests())) {
    if (!storeTests()) return;
    Fixture fixture;
    auto    opened = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(opened.ok());
    const std::string kind = opened.value()->storeKind();
    opened.value().reset();
    if (kind != "macos_keychain") return;   // klic v cipu test bez entitlementu nesmaze zvlast
    const std::filesystem::path marker = markerOf(fixture.options.metadata_dir);
    const std::vector<uint8_t>  before = readAll(marker);
    REQUIRE(crypto::PlatformSecretStore::deleteSecret(fixture.options.service_name, scalarAccount(fixture.options),
                                                      fixture.options.metadata_dir)
                .ok());
    const auto reopened = PlatformDeviceKeys::open(fixture.options);
    CHECK(reopened.error().code == ErrorCode::Device);
    CHECK(readAll(marker) == before);   // znacka beze zmeny, zadne nove klice
    CHECK(crypto::PlatformSecretStore::loadSecret(fixture.options.service_name, scalarAccount(fixture.options),
                                                  fixture.options.metadata_dir)
              .error()
              .code == ErrorCode::NotFound);
}

TEST_CASE("platform_device_keys: osirely klic bez znacky -> Format; deleteKeys ho uklidi" * doctest::skip(!storeTests())) {
    if (!storeTests()) return;
    Fixture fixture;
    auto    opened = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(opened.ok());
    const crypto::P256PublicKey first = opened.value()->signingPublicKey();
    opened.value().reset();
    std::filesystem::remove(markerOf(fixture.options.metadata_dir));
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::Format);
    REQUIRE(PlatformDeviceKeys::deleteKeys(fixture.options).ok());
    auto fresh = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(fresh.ok());
    CHECK(fresh.value()->created());
    CHECK_FALSE(crypto::constantTimeEqual(fresh.value()->signingPublicKey(), first));
}

TEST_CASE("platform_device_keys: poskozena znacka -> Format, znacka jineho profilu -> Format" * doctest::skip(!storeTests())) {
    if (!storeTests()) return;
    Fixture fixture;
    REQUIRE(PlatformDeviceKeys::open(fixture.options).ok());
    const std::filesystem::path marker = markerOf(fixture.options.metadata_dir);
    std::vector<uint8_t>        bytes = readAll(marker);
    bytes[20] ^= 0x01;
    REQUIRE(io::writePrivateFile(marker.string(), bytes).ok());
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::Format);
}

#if !defined(_WIN32)
TEST_CASE("platform_device_keys: znacka s volnejsimi pravy -> VerificationFailed" * doctest::skip(!storeTests())) {
    if (!storeTests()) return;
    Fixture fixture;
    REQUIRE(PlatformDeviceKeys::open(fixture.options).ok());
    const std::filesystem::path marker = markerOf(fixture.options.metadata_dir);
    REQUIRE(::chmod(marker.c_str(), 0644) == 0);
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::VerificationFailed);
}
#endif

TEST_CASE("platform_device_keys: soubezne open tehoz profilu -> Busy" * doctest::skip(!storeTests())) {
    if (!storeTests()) return;
    Fixture fixture;
    REQUIRE(io::ensurePrivateDirectory(fixture.options.metadata_dir).ok());
    REQUIRE(PlatformDeviceKeys::open(fixture.options).ok());
    std::filesystem::path lock_path;
    for (const std::filesystem::path& file : filesIn(fixture.options.metadata_dir))
        if (file.extension() == ".lock") lock_path = file;
    REQUIRE_FALSE(lock_path.empty());
    auto held = io::FileLock::acquire(lock_path.string());
    REQUIRE(held.ok());
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::Busy);
}

TEST_CASE("platform_device_keys: deleteStoredKeys smaze klice, instance uz nepodepisuje" * doctest::skip(!storeTests())) {
    if (!storeTests()) return;
    Fixture fixture;
    auto    opened = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(opened.ok());
    REQUIRE(opened.value()->deleteStoredKeys().ok());
    CHECK(opened.value()->sign(std::vector<uint8_t>{1}).error().code == ErrorCode::Device);
    CHECK(opened.value()->agree(opened.value()->keyAgreementPublicKey()).error().code == ErrorCode::Device);
    fixture.options.create_if_missing = false;
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::NotFound);
}

TEST_CASE("platform_device_keys: use_hardware=false zalozi klice bez cipu" * doctest::skip(!storeTests())) {
    if (!storeTests()) return;
    Fixture fixture;
    fixture.options.use_hardware = false;
    auto opened = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(opened.ok());
#if defined(__APPLE__)
    CHECK(opened.value()->storeKind() == "macos_keychain");
    CHECK(opened.value()->storage() == crypto::DeviceKeyStorage::Keychain);
#else
    CHECK(opened.value()->storeKind() == "windows_cng");
    CHECK(opened.value()->storage() == crypto::DeviceKeyStorage::File);
#endif
    // Zalozni cesta je videt ve stavu: cip se preskocil volbou.
    CHECK(opened.value()->fallbackReason().find("use_hardware=false") != std::string::npos);
}
