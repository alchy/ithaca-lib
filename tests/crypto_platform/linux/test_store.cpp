// @component crypto_platform-tests
// @purpose   Test PlatformDeviceKeys a PlatformSecretStore s linuxovym adapterem a fake Secret Service: trezor -> linux_keyring, bez trezoru -> linux_file s duvodem, zamceny trezor = Device, nikdy tiche oslabeni u ulozenych dat.
// @depends   crypto_platform, io
//
// Bezi na Linuxu proti ithaca::crypto_platform a na macOS proti ithaca_crypto_platform_linux_sim (stejne
// zdroje s linuxovym adapterem). Skutecny trezor se nepouzije: kazdy test podstrci FakeSecretService.
#include <doctest.h>

#include "../platform_test_util.h"
#include "fake_secret_service.h"
#include "linux_store.h"

#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/io/private_file.h>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <sys/stat.h>

using namespace ithaca;
using crypto::PlatformDeviceKeys;
using crypto::PlatformSecretStore;
using platform_test::FakeSecretService;

namespace {

// Podstrci fake trezor adapteru a po testu vrati systemovy.
struct FakeService {
    std::shared_ptr<FakeSecretService> fake = std::make_shared<FakeSecretService>();
    FakeService() { crypto::platform::linux_store::setSecretServiceForTesting(fake); }
    ~FakeService() { crypto::platform::linux_store::setSecretServiceForTesting(nullptr); }
};

struct KeysFixture {
    FakeService                 service;
    platform_test::TempDir      dir{"linux-pdk"};
    PlatformDeviceKeys::Options options;
    KeysFixture() {
        options.service_name = platform_test::uniqueName("linux-pdk");
        options.account_or_profile_id = "profile-under-test";
        options.metadata_dir = (dir.path / "profile").string();
    }
};

std::vector<std::filesystem::path> filesWith(const std::string& dir, const std::string& extension) {
    std::vector<std::filesystem::path> out;
    for (const auto& entry : std::filesystem::directory_iterator(dir))
        if (entry.path().extension() == extension) out.push_back(entry.path());
    return out;
}

std::vector<uint8_t> readAll(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

bool directoryContains(const std::string& dir, crypto::ByteView needle) {
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        const std::vector<uint8_t> bytes = readAll(entry.path());
        if (std::search(bytes.begin(), bytes.end(), needle.begin(), needle.end()) != bytes.end()) return true;
    }
    return false;
}

mode_t modeOf(const std::filesystem::path& path) {
    struct stat info {};
    REQUIRE(::lstat(path.c_str(), &info) == 0);
    return info.st_mode & 07777;
}

void checkWorks(PlatformDeviceKeys& keys) {
    const std::vector<uint8_t> message{1, 2, 3};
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
}

}  // namespace

// ---- Klice zarizeni ------------------------------------------------------------------------------

TEST_CASE("linux keys: trezor je -> linux_keyring, ve slozce jen znacka, znovuotevreni, smazani") {
    KeysFixture           fixture;
    crypto::P256PublicKey first{};
    {
        auto opened = PlatformDeviceKeys::open(fixture.options);
        INFO((opened.ok() ? std::string() : opened.error().message));
        REQUIRE(opened.ok());
        CHECK(opened.value()->storeKind() == "linux_keyring");
        CHECK(opened.value()->storage() == crypto::DeviceKeyStorage::Keyring);
        CHECK(opened.value()->created());
        CHECK(opened.value()->fallbackReason().empty());
        checkWorks(*opened.value());
        first = opened.value()->signingPublicKey();
    }   // zavrit (zamek profilu)
    CHECK(fixture.service.fake->itemCount() == 1);
    CHECK(filesWith(fixture.options.metadata_dir, ".key").empty());   // zadne skalary na disku
    for (const std::vector<uint8_t>& value : fixture.service.fake->values()) {
        CHECK_FALSE(directoryContains(fixture.options.metadata_dir, crypto::ByteView(value.data(), value.size())));
    }

    fixture.options.create_if_missing = false;
    auto again = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(again.ok());
    CHECK_FALSE(again.value()->created());
    CHECK(again.value()->signingPublicKey() == first);
    REQUIRE(again.value()->deleteStoredKeys().ok());
    CHECK(fixture.service.fake->itemCount() == 0);
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::NotFound);
}

TEST_CASE("linux keys: trezor neni -> linux_file 0600 s duvodem; pozdeji dostupny trezor nic nemeni") {
    KeysFixture fixture;
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    crypto::P256PublicKey first{};
    {
        auto opened = PlatformDeviceKeys::open(fixture.options);
        INFO((opened.ok() ? std::string() : opened.error().message));
        REQUIRE(opened.ok());
        CHECK(opened.value()->storeKind() == "linux_file");
        CHECK(opened.value()->storage() == crypto::DeviceKeyStorage::File);
        CHECK(opened.value()->fallbackReason().find("linux_keyring") != std::string::npos);
        checkWorks(*opened.value());
        first = opened.value()->signingPublicKey();
    }
    const std::vector<std::filesystem::path> key_files = filesWith(fixture.options.metadata_dir, ".key");
    REQUIRE(key_files.size() == 1);
    CHECK(modeOf(key_files.front()) == 0600);
    CHECK(modeOf(fixture.options.metadata_dir) == 0700);
    // Trezor se objevil: profil zustava v souboru (rozhoduje znacka), nic se nepresouva.
    fixture.service.fake->setState(FakeSecretService::State::Available);
    auto again = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(again.ok());
    CHECK(again.value()->storeKind() == "linux_file");
    CHECK(again.value()->fallbackReason().empty());
    CHECK(again.value()->signingPublicKey() == first);
    CHECK(fixture.service.fake->itemCount() == 0);
    REQUIRE(again.value()->deleteStoredKeys().ok());
    CHECK(filesWith(fixture.options.metadata_dir, ".key").empty());
}

TEST_CASE("linux keys: znacka linux_keyring a nedostupny trezor = Device, nikdy soubor ani nova identita") {
    KeysFixture fixture;
    {
        auto opened = PlatformDeviceKeys::open(fixture.options);
        REQUIRE(opened.ok());
        REQUIRE(opened.value()->storeKind() == "linux_keyring");
    }
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::Device);
    fixture.service.fake->setState(FakeSecretService::State::Locked);
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::Device);
    CHECK(filesWith(fixture.options.metadata_dir, ".key").empty());
    // Klic zmizel z trezoru: Device, ne nove klice.
    fixture.service.fake->setState(FakeSecretService::State::Available);
    fixture.service.fake->wipeAll();
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::Device);
    CHECK(fixture.service.fake->itemCount() == 0);
    // Smazani s nedostupnym trezorem a znackou linux_keyring hlasi chybu a znacku necha.
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    CHECK_FALSE(PlatformDeviceKeys::deleteKeys(fixture.options).ok());
    CHECK(filesWith(fixture.options.metadata_dir, ".bin").size() == 1);
    fixture.service.fake->setState(FakeSecretService::State::Available);
    CHECK(PlatformDeviceKeys::deleteKeys(fixture.options).ok());
    CHECK(filesWith(fixture.options.metadata_dir, ".bin").empty());
}

TEST_CASE("linux keys: allow_software_file = false - bez trezoru Unsupported a nic, s trezorem linux_keyring") {
    KeysFixture fixture;
    fixture.options.allow_software_file = false;
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    const auto refused = PlatformDeviceKeys::open(fixture.options);
    REQUIRE_FALSE(refused.ok());
    CHECK(refused.error().code == ErrorCode::Unsupported);
    CHECK(refused.error().message.find("allow_software_file=false") != std::string::npos);
    CHECK(filesWith(fixture.options.metadata_dir, ".key").empty());
    CHECK(filesWith(fixture.options.metadata_dir, ".bin").empty());
    fixture.service.fake->setState(FakeSecretService::State::Available);
    auto opened = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(opened.ok());
    CHECK(opened.value()->storeKind() == "linux_keyring");
}

TEST_CASE("linux keys: allow_software_file = false odmitne i existujici profil linux_file a nic nesmaze") {
    KeysFixture fixture;
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    { REQUIRE(PlatformDeviceKeys::open(fixture.options).ok()); }
    fixture.options.allow_software_file = false;
    auto refused = PlatformDeviceKeys::open(fixture.options);
    REQUIRE_FALSE(refused.ok());
    CHECK(refused.error().code == ErrorCode::Unsupported);
    CHECK(filesWith(fixture.options.metadata_dir, ".key").size() == 1);
    fixture.options.allow_software_file = true;
    auto again = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(again.ok());
    CHECK(again.value()->storeKind() == "linux_file");
    // Prechod na trezor: vedome smazani a nove zalozeni.
    again.value().reset();
    REQUIRE(PlatformDeviceKeys::deleteKeys(fixture.options).ok());
    fixture.service.fake->setState(FakeSecretService::State::Available);
    fixture.options.allow_software_file = false;
    auto moved = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(moved.ok());
    CHECK(moved.value()->storeKind() == "linux_keyring");
}

TEST_CASE("linux keys: zamceny trezor pri zakladani = Device, zadna zaloha do souboru") {
    KeysFixture fixture;
    fixture.service.fake->setState(FakeSecretService::State::Locked);
    const auto opened = PlatformDeviceKeys::open(fixture.options);
    REQUIRE_FALSE(opened.ok());
    CHECK(opened.error().code == ErrorCode::Device);
    CHECK(filesWith(fixture.options.metadata_dir, ".key").empty());
    CHECK(filesWith(fixture.options.metadata_dir, ".bin").empty());
}

TEST_CASE("linux keys: soubor klicu s volnymi pravy, odkazem nebo poskozeny = fail-closed") {
    KeysFixture fixture;
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    { REQUIRE(PlatformDeviceKeys::open(fixture.options).ok()); }
    const std::filesystem::path key_file = filesWith(fixture.options.metadata_dir, ".key").front();
    const std::vector<uint8_t>  original = readAll(key_file);

    REQUIRE(::chmod(key_file.c_str(), 0644) == 0);
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::VerificationFailed);
    REQUIRE(::chmod(key_file.c_str(), 0600) == 0);

    std::vector<uint8_t> corrupted = original;
    corrupted[20] ^= 0x01;
    REQUIRE(io::writePrivateFile(key_file.string(), corrupted).ok());
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::Format);

    const std::filesystem::path elsewhere = fixture.dir.path / "elsewhere.key";
    REQUIRE(io::writePrivateFile(elsewhere.string(), original).ok());
    std::filesystem::remove(key_file);
    std::filesystem::create_symlink(elsewhere, key_file);
    CHECK_FALSE(PlatformDeviceKeys::open(fixture.options).ok());
    CHECK_FALSE(PlatformDeviceKeys::deleteKeys(fixture.options).ok());   // odkaz se nemaze
    CHECK(std::filesystem::exists(elsewhere));
    std::filesystem::remove(key_file);
    // Soubor klicu zmizel, znacka zustala: Device, ne nove klice.
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::Device);
    CHECK(filesWith(fixture.options.metadata_dir, ".key").empty());
}

TEST_CASE("linux keys: osirely soubor klicu bez znacky = Format; uklidi ho deleteKeys") {
    KeysFixture fixture;
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    { REQUIRE(PlatformDeviceKeys::open(fixture.options).ok()); }
    for (const std::filesystem::path& marker : filesWith(fixture.options.metadata_dir, ".bin")) std::filesystem::remove(marker);
    CHECK(PlatformDeviceKeys::open(fixture.options).error().code == ErrorCode::Format);
    REQUIRE(PlatformDeviceKeys::deleteKeys(fixture.options).ok());
    CHECK(filesWith(fixture.options.metadata_dir, ".key").empty());
    auto fresh = PlatformDeviceKeys::open(fixture.options);
    REQUIRE(fresh.ok());
    CHECK(fresh.value()->created());
}

TEST_CASE("linux keys: cislo druhu ve znacce je trvale (5 linux_keyring, 6 linux_file)") {
    KeysFixture fixture;
    { REQUIRE(PlatformDeviceKeys::open(fixture.options).ok()); }
    std::vector<uint8_t> marker = readAll(filesWith(fixture.options.metadata_dir, ".bin").front());
    REQUIRE(marker.size() > 8);
    CHECK(marker[8] == 5);
    REQUIRE(PlatformDeviceKeys::deleteKeys(fixture.options).ok());
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    { REQUIRE(PlatformDeviceKeys::open(fixture.options).ok()); }
    marker = readAll(filesWith(fixture.options.metadata_dir, ".bin").front());
    CHECK(marker[8] == 6);
}

// ---- Tajemstvi -----------------------------------------------------------------------------------

struct SecretFixture {
    FakeService            service;
    platform_test::TempDir dir{"linux-pss"};
    std::string            name = platform_test::uniqueName("linux-pss");
    std::string            profile;
    SecretFixture() { profile = (dir.path / "profile").string(); }
};

TEST_CASE("linux secret: trezor je -> tajemstvi jen v trezoru, ve slozce ukazatel; smazani uklidi oboje") {
    SecretFixture fixture;
    CHECK(std::string(PlatformSecretStore::backendName()) == "linux_keyring");
    Result<crypto::SecretBytes> first = PlatformSecretStore::loadOrCreateSecret(fixture.name, "acc", fixture.profile);
    REQUIRE(first.ok());
    CHECK(fixture.service.fake->itemCount() == 1);
    CHECK_FALSE(directoryContains(fixture.profile, first.value().view()));
    Result<crypto::SecretBytes> again = PlatformSecretStore::loadSecret(fixture.name, "acc", fixture.profile);
    REQUIRE(again.ok());
    CHECK(crypto::constantTimeEqual(first.value().view(), again.value().view()));
    // Prepis: nova polozka, stara smazana.
    const std::vector<uint8_t> replacement(48, 0x5A);
    REQUIRE(PlatformSecretStore::storeSecret(fixture.name, "acc", fixture.profile, replacement).ok());
    CHECK(fixture.service.fake->itemCount() == 1);
    Result<crypto::SecretBytes> replaced = PlatformSecretStore::loadSecret(fixture.name, "acc", fixture.profile);
    REQUIRE(replaced.ok());
    CHECK(crypto::constantTimeEqual(replaced.value().view(), replacement));
    REQUIRE(PlatformSecretStore::deleteSecret(fixture.name, "acc", fixture.profile).ok());
    CHECK(fixture.service.fake->itemCount() == 0);
    CHECK(PlatformSecretStore::loadSecret(fixture.name, "acc", fixture.profile).error().code == ErrorCode::NotFound);
}

TEST_CASE("linux secret: ukazatel a nedostupny nebo zamceny trezor = Device; nikdy nove tajemstvi ani presun do souboru") {
    SecretFixture fixture;
    Result<crypto::SecretBytes> first = PlatformSecretStore::loadOrCreateSecret(fixture.name, "acc", fixture.profile);
    REQUIRE(first.ok());
    for (const FakeSecretService::State state : {FakeSecretService::State::Missing, FakeSecretService::State::Locked}) {
        fixture.service.fake->setState(state);
        CHECK(PlatformSecretStore::loadSecret(fixture.name, "acc", fixture.profile).error().code == ErrorCode::Device);
        CHECK(PlatformSecretStore::loadOrCreateSecret(fixture.name, "acc", fixture.profile).error().code == ErrorCode::Device);
        CHECK(PlatformSecretStore::storeSecret(fixture.name, "acc", fixture.profile, std::vector<uint8_t>(32, 1)).code == ErrorCode::Device);
        CHECK_FALSE(PlatformSecretStore::deleteSecret(fixture.name, "acc", fixture.profile).ok());
    }
    fixture.service.fake->setState(FakeSecretService::State::Available);
    Result<crypto::SecretBytes> still = PlatformSecretStore::loadSecret(fixture.name, "acc", fixture.profile);
    REQUIRE(still.ok());
    CHECK(crypto::constantTimeEqual(first.value().view(), still.value().view()));
    // Polozka zmizela z trezoru: Device, ne NotFound (jinak by loadOrCreate zalozil nove tajemstvi).
    fixture.service.fake->wipeAll();
    CHECK(PlatformSecretStore::loadSecret(fixture.name, "acc", fixture.profile).error().code == ErrorCode::Device);
    CHECK(PlatformSecretStore::loadOrCreateSecret(fixture.name, "acc", fixture.profile).error().code == ErrorCode::Device);
    REQUIRE(PlatformSecretStore::deleteSecret(fixture.name, "acc", fixture.profile).ok());
}

TEST_CASE("linux secret: smazani bez zaznamu ve slozce (profil uz smazany) a zamceny trezor = Device, polozka zustane") {
    SecretFixture fixture;
    REQUIRE(PlatformSecretStore::loadOrCreateSecret(fixture.name, "acc", fixture.profile).ok());
    REQUIRE(fixture.service.fake->itemCount() == 1);
    std::filesystem::remove_all(fixture.profile);   // zaznam s ukazatelem zmizel se slozkou
    fixture.service.fake->setState(FakeSecretService::State::Locked);
    CHECK(PlatformSecretStore::deleteSecret(fixture.name, "acc", fixture.profile).code == ErrorCode::Device);
    fixture.service.fake->setState(FakeSecretService::State::Available);
    CHECK(fixture.service.fake->itemCount() == 1);   // nic se nepredstiralo
    REQUIRE(PlatformSecretStore::deleteSecret(fixture.name, "acc", fixture.profile).ok());
    CHECK(fixture.service.fake->itemCount() == 0);
    // Trezor na systemu neni: bez zaznamu neni co mazat.
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    CHECK(PlatformSecretStore::deleteSecret(fixture.name, "acc", fixture.profile).ok());
}

TEST_CASE("linux secret: trezor neni -> soubor 0600 (linux_file); pozdeji dostupny trezor ho cte dal") {
    SecretFixture fixture;
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    CHECK(std::string(PlatformSecretStore::backendName()) == "linux_file");
    Result<crypto::SecretBytes> first = PlatformSecretStore::loadOrCreateSecret(fixture.name, "acc", fixture.profile);
    REQUIRE(first.ok());
    const std::vector<std::filesystem::path> files = filesWith(fixture.profile, ".bin");
    REQUIRE(files.size() == 1);
    CHECK(modeOf(files.front()) == 0600);
    CHECK(modeOf(fixture.profile) == 0700);
    fixture.service.fake->setState(FakeSecretService::State::Available);
    Result<crypto::SecretBytes> again = PlatformSecretStore::loadOrCreateSecret(fixture.name, "acc", fixture.profile);
    REQUIRE(again.ok());
    CHECK(crypto::constantTimeEqual(first.value().view(), again.value().view()));
    CHECK(fixture.service.fake->itemCount() == 0);
    // Smazani souboroveho tajemstvi neblokuje zamceny trezor.
    fixture.service.fake->setState(FakeSecretService::State::Locked);
    REQUIRE(PlatformSecretStore::deleteSecret(fixture.name, "acc", fixture.profile).ok());
    CHECK(filesWith(fixture.profile, ".bin").empty());
}

TEST_CASE("linux secret: zamceny trezor pri zakladani = Device, nic se nezalozi") {
    SecretFixture fixture;
    fixture.service.fake->setState(FakeSecretService::State::Locked);
    CHECK(PlatformSecretStore::loadOrCreateSecret(fixture.name, "acc", fixture.profile).error().code == ErrorCode::Device);
    CHECK(filesWith(fixture.profile, ".bin").empty());
}

TEST_CASE("linux secret: zaznam jineho slotu, poskozeny zaznam a volna prava = fail-closed") {
    SecretFixture fixture;
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    REQUIRE(PlatformSecretStore::loadOrCreateSecret(fixture.name, "a", fixture.profile).ok());
    REQUIRE(PlatformSecretStore::loadOrCreateSecret(fixture.name, "b", fixture.profile).ok());
    std::vector<std::filesystem::path> files = filesWith(fixture.profile, ".bin");
    REQUIRE(files.size() == 2);
    // Prohozene soubory: kontrolni soucet je vazany na (service, account) -> Format.
    const std::vector<uint8_t> first = readAll(files[0]);
    const std::vector<uint8_t> second = readAll(files[1]);
    REQUIRE(io::writePrivateFile(files[0].string(), second).ok());
    REQUIRE(io::writePrivateFile(files[1].string(), first).ok());
    CHECK(PlatformSecretStore::loadSecret(fixture.name, "a", fixture.profile).error().code == ErrorCode::Format);
    CHECK(PlatformSecretStore::loadOrCreateSecret(fixture.name, "a", fixture.profile).error().code == ErrorCode::Format);
    REQUIRE(::chmod(files[0].c_str(), 0644) == 0);
    REQUIRE(::chmod(files[1].c_str(), 0644) == 0);
    CHECK(PlatformSecretStore::loadSecret(fixture.name, "a", fixture.profile).error().code == ErrorCode::VerificationFailed);
    CHECK(PlatformSecretStore::loadSecret(fixture.name, "b", fixture.profile).error().code == ErrorCode::VerificationFailed);
}

TEST_CASE("linux secret: soubezne loadOrCreate vrati vsem stejne tajemstvi (trezor i soubor)") {
    for (const FakeSecretService::State state : {FakeSecretService::State::Available, FakeSecretService::State::Missing}) {
        SecretFixture fixture;
        fixture.service.fake->setState(state);
        REQUIRE(io::ensurePrivateDirectory(fixture.profile).ok());
        constexpr int                         kThreads = 8;
        std::vector<std::vector<uint8_t>>     seen(kThreads);
        std::atomic<int>                      failures{0};
        std::vector<std::thread>              threads;
        for (int index = 0; index < kThreads; ++index) {
            threads.emplace_back([&, index] {
                Result<crypto::SecretBytes> secret = PlatformSecretStore::loadOrCreateSecret(fixture.name, "acc", fixture.profile);
                if (!secret.ok()) {
                    failures.fetch_add(1);
                    return;
                }
                seen[index].assign(secret.value().data(), secret.value().data() + secret.value().size());
            });
        }
        for (std::thread& thread : threads) thread.join();
        CHECK(failures.load() == 0);
        for (const std::vector<uint8_t>& value : seen) CHECK(value == seen.front());
        // Porazeni zakladatele v trezoru sve polozky uklidili.
        CHECK(fixture.service.fake->itemCount() == (state == FakeSecretService::State::Available ? 1u : 0u));
        CHECK(filesWith(fixture.profile, ".bin").size() == 1);
    }
}

TEST_CASE("linux keys: trezor zmizi mezi probe a zapisem = Device, nikdy souborova zaloha (review 1c)") {
    KeysFixture fixture;
    fixture.service.fake->failAfterProbe(true);
    const auto opened = PlatformDeviceKeys::open(fixture.options);
    REQUIRE_FALSE(opened.ok());
    CHECK(opened.error().code == ErrorCode::Device);
    if (std::filesystem::exists(fixture.options.metadata_dir)) {
        CHECK(filesWith(fixture.options.metadata_dir, ".key").empty());
        CHECK(filesWith(fixture.options.metadata_dir, ".bin").empty());
    }
}

TEST_CASE("linux secret: trezor zmizi mezi probe a zapisem = Device, zadny soubor s tajemstvim (review 1c)") {
    SecretFixture fixture;
    fixture.service.fake->failAfterProbe(true);
    CHECK(PlatformSecretStore::loadOrCreateSecret(fixture.name, "acc", fixture.profile).error().code == ErrorCode::Device);
    CHECK(PlatformSecretStore::storeSecret(fixture.name, "acc", fixture.profile, std::vector<uint8_t>(32, 7)).code == ErrorCode::Device);
    CHECK(filesWith(fixture.profile, ".bin").empty());
}

TEST_CASE("linux secret: poskozeny zaznam a trezor neni = Device (zadny tichy prechod do souboru, review 9b)") {
    SecretFixture fixture;
    REQUIRE(PlatformSecretStore::loadOrCreateSecret(fixture.name, "acc", fixture.profile).ok());   // ukazatel do trezoru
    std::vector<std::filesystem::path> files = filesWith(fixture.profile, ".bin");
    REQUIRE(files.size() == 1);
    REQUIRE(io::writePrivateFile(files[0].string(), std::vector<uint8_t>(40, 0xEE)).ok());
    fixture.service.fake->setState(FakeSecretService::State::Missing);
    CHECK(PlatformSecretStore::storeSecret(fixture.name, "acc", fixture.profile, std::vector<uint8_t>(32, 3)).code == ErrorCode::Device);
    fixture.service.fake->setState(FakeSecretService::State::Available);
    REQUIRE(PlatformSecretStore::storeSecret(fixture.name, "acc", fixture.profile, std::vector<uint8_t>(32, 3)).ok());
    CHECK(PlatformSecretStore::loadSecret(fixture.name, "acc", fixture.profile).ok());
}

TEST_CASE("linux secret: soubezne storeSecret a deleteSecret nenechaji visici ukazatel (review 5)") {
    SecretFixture fixture;
    for (int round = 0; round < 20; ++round) {
        std::thread writer([&] { (void)PlatformSecretStore::storeSecret(fixture.name, "acc", fixture.profile, std::vector<uint8_t>(32, 9)); });
        std::thread remover([&] { (void)PlatformSecretStore::deleteSecret(fixture.name, "acc", fixture.profile); });
        writer.join();
        remover.join();
        // Bud tajemstvi plati, nebo neni; nikdy ukazatel na smazanou polozku (Device).
        const Result<crypto::SecretBytes> loaded = PlatformSecretStore::loadSecret(fixture.name, "acc", fixture.profile);
        CHECK((loaded.ok() || loaded.error().code == ErrorCode::NotFound));
    }
}
