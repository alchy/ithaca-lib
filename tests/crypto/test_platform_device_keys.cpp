// @component crypto-tests
// @purpose   Test PlatformDeviceKeys: perzistence v OS ulozisti, podpis/ECDH, nulovy plaintext na disku, fail-closed pri poskozeni a ciste smazani.
// @depends   crypto, core
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/crypto/random.h>
#include <ithaca/crypto/secret_bytes.h>

#include "crypto_test_util.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#if !defined(_WIN32)
#  include <sys/stat.h>
#endif

using namespace ithaca;
using crypto::PlatformDeviceKeys;
using crypto_test::bytesOf;
using crypto_test::toHex;

namespace {

std::string uniqueToken() {
    std::array<uint8_t, 12> raw{};
    REQUIRE(crypto::randomBytes(raw).ok());
    return toHex(raw);
}

std::string pathToUtf8(const std::filesystem::path& path) {
    const std::u8string u8 = path.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

struct ScopedPdkTestProfile {
    std::filesystem::path       dir;
    PlatformDeviceKeys::Options options;

    explicit ScopedPdkTestProfile(const char* label) {
        const std::string tok = uniqueToken();
        dir = std::filesystem::temp_directory_path() / ("ithaca_pdk_test_" + std::string(label) + "_" + tok);
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);

        options.metadata_dir = pathToUtf8(dir);
        options.service_name = "ithaca.test.pdk";
        const auto pid = PlatformDeviceKeys::profileIdFromDirectory(options.metadata_dir);
        REQUIRE(pid.ok());
        options.account_or_profile_id = pid.value();
        options.create_if_missing = true;
        options.allow_software_fallback = false;
    }

    ~ScopedPdkTestProfile() {
        (void)PlatformDeviceKeys::deleteKeys(options);
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }

    std::vector<std::filesystem::path> envelopeFiles() const {
        std::vector<std::filesystem::path> files;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (entry.is_regular_file(ec)) files.push_back(entry.path());
        }
        return files;
    }
};

}  // namespace

TEST_CASE("PlatformDeviceKeys::profileIdFromDirectory: kanonicky SHA-256 identifikator profilu") {
    ScopedPdkTestProfile prof_a("pid_a");
    ScopedPdkTestProfile prof_b("pid_b");

    const auto id_a1 = PlatformDeviceKeys::profileIdFromDirectory(prof_a.options.metadata_dir);
    const auto id_a2 = PlatformDeviceKeys::profileIdFromDirectory(prof_a.options.metadata_dir + "/.");
    const auto id_b = PlatformDeviceKeys::profileIdFromDirectory(prof_b.options.metadata_dir);
    REQUIRE(id_a1.ok());
    REQUIRE(id_a2.ok());
    REQUIRE(id_b.ok());
    CHECK(id_a1.value().size() == 64);
    CHECK(id_a1.value() == id_a2.value());
    CHECK(id_a1.value() != id_b.value());
    CHECK(PlatformDeviceKeys::profileIdFromDirectory("").error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("PlatformDeviceKeys: zivotni cyklus v OS ulozisti, podpis Low-S, ECDH, soukrome soubory a deleteKeys") {
    ScopedPdkTestProfile prof("lifecycle");

    // 1. Bez existujicich klicu a create_if_missing = false -> NotFound.
    PlatformDeviceKeys::Options probe_opts = prof.options;
    probe_opts.create_if_missing = false;
    const auto missing = PlatformDeviceKeys::open(probe_opts);
    REQUIRE_FALSE(missing.ok());
    CHECK(missing.error().code == ErrorCode::NotFound);

    // 2. Vytvoreni v produkcnim fail-closed rezimu (allow_software_fallback == false).
    auto created = PlatformDeviceKeys::open(prof.options);
    REQUIRE(created.ok());
    CHECK(created.value()->created());
    const std::string kind = created.value()->storeKind();
    CHECK(kind != "software");
#if defined(__APPLE__)
    CHECK((kind == "macos_keychain" || kind == "macos_secure_enclave"));
#elif defined(_WIN32)
    CHECK((kind == "windows_tpm" || kind == "windows_cng"));
#elif defined(__linux__)
    CHECK(kind == "linux_keyring");
#endif

    const crypto::P256PublicKey sign_pub = created.value()->signingPublicKey();
    const crypto::P256PublicKey agree_pub = created.value()->keyAgreementPublicKey();
    CHECK(sign_pub != agree_pub);
    CHECK(crypto::p256ParsePublicKey(sign_pub).ok());
    CHECK(crypto::p256ParsePublicKey(agree_pub).ok());

    // 3. Overeni souboru v metadata_dir: hlavicka ITHPDKV1, prava 0600, zadny otevreny format klicu.
    const auto files = prof.envelopeFiles();
    REQUIRE(files.size() == 1);
#if !defined(_WIN32)
    struct stat st {};
    REQUIRE(::stat(files[0].string().c_str(), &st) == 0);
    CHECK((st.st_mode & 0777) == 0600);
#endif
    {
        std::ifstream in(files[0], std::ios::binary);
        const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)),
                                       std::istreambuf_iterator<char>());
        REQUIRE(raw.size() >= 8);
        CHECK(std::string(reinterpret_cast<const char*>(raw.data()), 8) == "ITHPDKV1");
    }

    // 4. Podpis ECDSA-P256-SHA256 projde prisnym Low-S p256Verify.
    const std::vector<uint8_t> msg = bytesOf("ap/1 e2e" "init" "platform device keys test");
    const auto sig = created.value()->sign(msg);
    REQUIRE(sig.ok());
    CHECK(crypto::p256Verify(sign_pub, msg, sig.value()).ok());
    CHECK(crypto::p256Verify(agree_pub, msg, sig.value()).code == ErrorCode::VerificationFailed);

    // 5. ECDH agree da stejne tajemstvi jako p256SharedSecret s jednorazovym klicem protejsku.
    const auto ephemeral = crypto::p256GenerateKeyPair();
    REQUIRE(ephemeral.ok());
    const auto dev_shared = created.value()->agree(ephemeral.value().public_key);
    const auto peer_shared =
        crypto::p256SharedSecret(ephemeral.value().private_key.view(), agree_pub);
    REQUIRE(dev_shared.ok());
    REQUIRE(peer_shared.ok());
    CHECK(crypto::constantTimeEqual(dev_shared.value().view(), peer_shared.value().view()));

    // Neplatny bod protejsku -> InvalidArgument.
    std::vector<uint8_t> bad_peer(ephemeral.value().public_key.begin(),
                                  ephemeral.value().public_key.end());
    bad_peer.back() ^= 0x01;
    CHECK(created.value()->agree(bad_peer).error().code == ErrorCode::InvalidArgument);

    // 6. Znovuotevreni (perzistence identickych klicu napric instancemi).
    created.value().reset();
    auto reopened = PlatformDeviceKeys::open(probe_opts);
    REQUIRE(reopened.ok());
    CHECK_FALSE(reopened.value()->created());
    CHECK(reopened.value()->storeKind() == kind);
    CHECK(reopened.value()->signingPublicKey() == sign_pub);
    CHECK(reopened.value()->keyAgreementPublicKey() == agree_pub);

    const auto sig2 = reopened.value()->sign(msg);
    REQUIRE(sig2.ok());
    CHECK(crypto::p256Verify(sign_pub, msg, sig2.value()).ok());

    // 7. Trvale smazani pres polymorfni port DeviceKeys::deleteStoredKeys() / deleteKeys().
    crypto::DeviceKeys& base_ref = *reopened.value();
    REQUIRE(base_ref.deleteStoredKeys().ok());
    CHECK(reopened.value()->sign(msg).error().code == ErrorCode::Device);
    CHECK(reopened.value()->agree(ephemeral.value().public_key).error().code == ErrorCode::Device);
    CHECK(prof.envelopeFiles().empty());

    // Po smazani create_if_missing = false vrati NotFound; create_if_missing = true zalozi novou identitu.
    CHECK(PlatformDeviceKeys::open(probe_opts).error().code == ErrorCode::NotFound);

    auto fresh = PlatformDeviceKeys::open(prof.options);
    REQUIRE(fresh.ok());
    CHECK(fresh.value()->created());
    CHECK(fresh.value()->signingPublicKey() != sign_pub);
    REQUIRE(fresh.value()->deleteKeys().ok());
}

TEST_CASE("PlatformDeviceKeys: izolace vice profilu pod stejnou service_name") {
    ScopedPdkTestProfile prof_1("iso_1");
    ScopedPdkTestProfile prof_2("iso_2");

    auto k1 = PlatformDeviceKeys::open(prof_1.options);
    auto k2 = PlatformDeviceKeys::open(prof_2.options);
    REQUIRE(k1.ok());
    REQUIRE(k2.ok());
    CHECK(k1.value()->signingPublicKey() != k2.value()->signingPublicKey());
    CHECK(k1.value()->keyAgreementPublicKey() != k2.value()->keyAgreementPublicKey());

    // Smazani profilu 1 nijak neovlivni profil 2.
    REQUIRE(k1.value()->deleteKeys().ok());
    k2.value().reset();

    PlatformDeviceKeys::Options load_2 = prof_2.options;
    load_2.create_if_missing = false;
    auto k2_reloaded = PlatformDeviceKeys::open(load_2);
    REQUIRE(k2_reloaded.ok());
    REQUIRE(k2_reloaded.value()->deleteKeys().ok());
}

TEST_CASE("PlatformDeviceKeys: fail-closed detekce pozmeneni obalky, opravneni a chybejiciho OS klice") {
    ScopedPdkTestProfile prof("tamper");

    auto initial = PlatformDeviceKeys::open(prof.options);
    REQUIRE(initial.ok());
    const std::string kind = initial.value()->storeKind();
    initial.value().reset();

    const auto files = prof.envelopeFiles();
    REQUIRE(files.size() == 1);
    const std::filesystem::path env_file = files[0];

    std::vector<uint8_t> original_bytes;
    {
        std::ifstream in(env_file, std::ios::binary);
        original_bytes.assign((std::istreambuf_iterator<char>(in)),
                              std::istreambuf_iterator<char>());
    }
    REQUIRE(original_bytes.size() >= 174);

    // 1. Preklopeni 1 bitu na konci obalky (AEAD tag / SHA-256 vazba) -> fail-closed VerificationFailed
    // (NIKDY nesmi mlcky vygenerovat novy klic, i kdyz create_if_missing == true!).
    {
        std::vector<uint8_t> tampered = original_bytes;
        tampered.back() ^= 0x01;
        std::ofstream out(env_file, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(tampered.data()),
                  static_cast<std::streamsize>(tampered.size()));
    }
    const auto tampered_open = PlatformDeviceKeys::open(prof.options);
    REQUIRE_FALSE(tampered_open.ok());
    CHECK(tampered_open.error().code == ErrorCode::VerificationFailed);

    // Vrat puvodni bajty -> opet se nacte v poradku.
    {
        std::ofstream out(env_file, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(original_bytes.data()),
                  static_cast<std::streamsize>(original_bytes.size()));
    }

#if !defined(_WIN32)
    // 2. Uvolnena opravneni souboru (0644 misto 0600) -> fail-closed VerificationFailed!
    REQUIRE(::chmod(env_file.string().c_str(), 0644) == 0);
    const auto loose_perms = PlatformDeviceKeys::open(prof.options);
    REQUIRE_FALSE(loose_perms.ok());
    CHECK(loose_perms.error().code == ErrorCode::VerificationFailed);
    REQUIRE(::chmod(env_file.string().c_str(), 0600) == 0);
#endif

    // Over, ze po oprave opravneni i bajtu klice stale funguji.
    auto verified = PlatformDeviceKeys::open(prof.options);
    REQUIRE(verified.ok());
    verified.value().reset();

    // 3. Smazani POUZE souboru obalky pri ponechanem klici v OS ulozisti -> fail-closed Format
    // (nikdy neprepsat osirely OS klic!).
    {
        std::error_code ec;
        std::filesystem::remove(env_file, ec);
    }
    const auto orphan_os_key = PlatformDeviceKeys::open(prof.options);
    REQUIRE_FALSE(orphan_os_key.ok());
    CHECK(orphan_os_key.error().code == ErrorCode::Format);

    // Obnov obalku, smaz OS klic i obalku, pak znovu vytvor a otestuj opacny pripad (chybi OS klic).
    REQUIRE(PlatformDeviceKeys::deleteKeys(prof.options).ok());
    auto recreated = PlatformDeviceKeys::open(prof.options);
    REQUIRE(recreated.ok());
    recreated.value().reset();

    const auto files2 = prof.envelopeFiles();
    REQUIRE(files2.size() == 1);
    std::vector<uint8_t> saved_env2;
    {
        std::ifstream in(files2[0], std::ios::binary);
        saved_env2.assign((std::istreambuf_iterator<char>(in)),
                          std::istreambuf_iterator<char>());
    }
    // Smaz vse (vcetne OS klice) a pak vrat na disk jen samotnou obalku bez OS klice!
    REQUIRE(PlatformDeviceKeys::deleteKeys(prof.options).ok());
    {
        std::ofstream out(files2[0], std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(saved_env2.data()),
                  static_cast<std::streamsize>(saved_env2.size()));
    }
#if !defined(_WIN32)
    REQUIRE(::chmod(files2[0].string().c_str(), 0600) == 0);
#endif
    const auto missing_os_key = PlatformDeviceKeys::open(prof.options);
    REQUIRE_FALSE(missing_os_key.ok());
    CHECK(missing_os_key.error().code == ErrorCode::Device);
    (void)kind;
}

TEST_CASE("PlatformDeviceKeys: validace voleb a vazba AAD na service_name a account_or_profile_id") {
    ScopedPdkTestProfile prof("binding");

    PlatformDeviceKeys::Options bad = prof.options;
    bad.service_name.clear();
    CHECK(PlatformDeviceKeys::open(bad).error().code == ErrorCode::InvalidArgument);

    bad = prof.options;
    bad.account_or_profile_id.clear();
    CHECK(PlatformDeviceKeys::open(bad).error().code == ErrorCode::InvalidArgument);

    bad = prof.options;
    bad.metadata_dir.clear();
    CHECK(PlatformDeviceKeys::open(bad).error().code == ErrorCode::InvalidArgument);

    // Zkopiruj obalku profilu A na jmeno slotu profilu B -> vazba AAD selze s VerificationFailed/Device.
    ScopedPdkTestProfile prof_other("binding_other");
    auto created = PlatformDeviceKeys::open(prof.options);
    REQUIRE(created.ok());
    created.value().reset();

    auto created_other = PlatformDeviceKeys::open(prof_other.options);
    REQUIRE(created_other.ok());
    created_other.value().reset();

    const auto files_a = prof.envelopeFiles();
    const auto files_b = prof_other.envelopeFiles();
    REQUIRE(files_a.size() == 1);
    REQUIRE(files_b.size() == 1);
    {
        std::ifstream in(files_a[0], std::ios::binary);
        const std::vector<uint8_t> bytes_a((std::istreambuf_iterator<char>(in)),
                                           std::istreambuf_iterator<char>());
        std::ofstream out(files_b[0], std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes_a.data()),
                  static_cast<std::streamsize>(bytes_a.size()));
    }
    const auto swapped = PlatformDeviceKeys::open(prof_other.options);
    REQUIRE_FALSE(swapped.ok());
    CHECK(swapped.error().code == ErrorCode::VerificationFailed);
}
