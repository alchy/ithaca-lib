// @component ap_profile-tests
// @purpose   Test profilu zarizeni: zalozeni a nove otevreni, prava souboru, zamek proti druhemu otevreni, poskozene soubory, ucet a seznam s pravidly prijeti, pripnuti klice sluzby a chyba pri jeho zmene.
// @depends   io, crypto, ap_secure, ap_identity, ap_profile
#include <doctest.h>

#include "../../io/io_test_dir.h"

#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/profile/profile.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/secret_wrap.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/io/json_file.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/private_file.h>
#include <ithaca/io/vfs.h>

#include <filesystem>
#include <fstream>
#if !defined(_WIN32)
#  include <unistd.h>   // geteuid: root cte i soubor bez prav
#endif
#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap;

namespace {

const char* const kUserId = "u_0123456789abcdef0123456789abcdef";

std::unique_ptr<profile::Profile> openProfile(const std::string& directory) {
    profile::Profile::Options options;
    options.directory = directory;
    Result<std::unique_ptr<profile::Profile>> opened = profile::Profile::open(options);
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    return opened.take();
}

// Soubor bez prav ke cteni (POSIX). false = test to tu overit nemuze (Windows, root cte vse).
// Preskoceni je videt ve vystupu testu (MESSAGE "skipped: ...").
bool makeUnreadable(const std::filesystem::path& path) {
#if defined(_WIN32)
    (void)path;
    MESSAGE("skipped: unreadable file needs POSIX permissions");
    return false;
#else
    if (::geteuid() == 0) {
        MESSAGE("skipped: running as root, an unreadable file cannot be simulated");
        return false;
    }
    std::filesystem::permissions(path, std::filesystem::perms::none);
    return true;
#endif
}

Error openError(const std::string& directory, bool create = true) {
    profile::Profile::Options options;
    options.directory = directory;
    options.create = create;
    const Result<std::unique_ptr<profile::Profile>> opened = profile::Profile::open(options);
    REQUIRE_FALSE(opened.ok());
    return opened.error();
}

void writeText(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
    REQUIRE(file.good());
}

io::Json readJson(const std::string& path) {
    const Result<std::string> text = io::readText(io::nativeVfs(), path);
    REQUIRE_MESSAGE(text.ok(), errorText(text.error()));
    Result<io::Json> parsed = io::parseJson(text.value());
    REQUIRE(parsed.ok());
    return parsed.take();
}

// Ucet s uzivatelskym klicem: prvni seznam s timto zarizenim a dalsi verze.
struct TestAccount {
    crypto::P256KeyPair    user;
    control::ClientAccount account;
    std::string            realm = "ap";

    explicit TestAccount(profile::Profile& device, const std::string& name = "PC-pracovna") {
        Result<crypto::P256KeyPair> pair = crypto::p256GenerateKeyPair();
        REQUIRE(pair.ok());
        user = pair.take();
        const Result<crypto::P256Signature> signature =
            secure::signKeyAgreementKeyForAccount(device.deviceKeys(), realm, kUserId);
        REQUIRE(signature.ok());
        identity::NewDevice entry;
        entry.name = name;
        entry.signing_key = device.deviceKeys().signingPublicKey();
        entry.key_agreement_key = device.deviceKeys().keyAgreementPublicKey();
        entry.key_agreement_signature = signature.value();
        const Result<identity::SignedListResult> list =
            identity::createFirstDeviceList(kUserId, realm, entry, 1700000000, user.private_key.view());
        REQUIRE_MESSAGE(list.ok(), errorText(list.error()));
        const Result<std::vector<uint8_t>> wrapped = secure::wrapUserKey(
            user.private_key.view(), realm, kUserId, entry.signing_key, entry.key_agreement_key, entry.key_agreement_signature);
        REQUIRE(wrapped.ok());
        account.user_id = kUserId;
        account.user_public_key = user.public_key;
        account.signed_device_list = list.value().signed_device_list;
        account.wrapped_user_key = wrapped.value();
    }

    // Dalsi verze seznamu: toto zarizeni dostane nove jmeno.
    std::vector<uint8_t> renamed(const std::vector<uint8_t>& held_signed, const control::DeviceId& device_id, const std::string& name) {
        const Result<identity::SignedDeviceList> held = identity::decodeSignedDeviceList(held_signed);
        REQUIRE(held.ok());
        const Result<identity::SignedListResult> next =
            identity::renameDeviceInList(held.value().list_bytes, device_id, name, 1700000100, user.private_key.view());
        REQUIRE_MESSAGE(next.ok(), errorText(next.error()));
        return next.value().signed_device_list;
    }
};

crypto::X25519PublicKey serviceKey(uint8_t seed) {
    crypto::X25519PublicKey key{};
    for (size_t index = 0; index < key.size(); ++index) key[index] = static_cast<uint8_t>(seed + index);
    return key;
}

transport::RelayAddress relay(const std::string& text) {
    const Result<transport::RelayAddress> parsed = transport::RelayAddress::parse(text);
    REQUIRE(parsed.ok());
    return parsed.value();
}

}  // namespace

TEST_CASE("profile: zalozeni vytvori identitu a soubory; nove otevreni nacte totez") {
    test_support::TempDir dir("ap-profile");
    control::DeviceId device_id{};
    crypto::P256PublicKey signing_key{};
    std::string name;
    {
        const std::unique_ptr<profile::Profile> created = openProfile(dir.str());
        CHECK(created->created());
        CHECK(created->registrationState() == profile::RegistrationState::Unregistered);
        CHECK_FALSE(created->account().has_value());
        CHECK_FALSE(created->servicePin().has_value());
        CHECK(std::string(created->keyStore()) == "software");
        device_id = created->deviceId();
        signing_key = created->deviceKeys().signingPublicKey();
        CHECK(secure::deviceIdOf(signing_key).valueOr({}) == device_id);

        const profile::Settings settings = created->settings();
        name = settings.name;
        CHECK_FALSE(name.empty());
        CHECK(settings.realm == "ap");
        CHECK(settings.relay.empty());
        CHECK(settings.device_class == control::DeviceClass::Computer);
        CHECK(settings.role == control::DeviceRole::Both);
        const control::DeviceInfo info = created->deviceInfo();
        CHECK(info.device_name == name);
        CHECK_FALSE(info.os_account.empty());
        CHECK_FALSE(info.os_version.empty());
        CHECK(info.ap_version == profile::libraryVersion());

        // Klice podepisuji a podpis plati.
        const std::vector<uint8_t> message = {1, 2, 3};
        const Result<crypto::P256Signature> signature = created->deviceKeys().sign(message);
        REQUIRE(signature.ok());
        CHECK(crypto::p256Verify(signing_key, message, signature.value()).ok());
    }
    // Soubory: stav, klice, nastaveni, zamek; soukrome soubory jsou jen pro uzivatele.
    for (const char* file : {"ap.device.json", "ap.device_keys", "ap.json", "ap.lock"}) {
        CAPTURE(file);
        CHECK(std::filesystem::is_regular_file(dir.path / file));
    }
    CHECK(io::isPrivateFile(dir.file("ap.device_keys")).valueOr(false));
    CHECK(io::isPrivateFile(dir.file("ap.device.json")).valueOr(false));
    CHECK(std::filesystem::file_size(dir.path / "ap.device_keys") == 8 + 1 + 64 + 4);

    // Citelne soubory nenesou soukromy klic: stav ma jen odkaz na uloziste.
    const io::Json state = readJson(dir.file("ap.device.json"));
    CHECK(state.at("format_version") == 1);
    CHECK(state.at("signing_key_ref") == "software:ap.device_keys");
    CHECK(state.at("registration_state") == "unregistered");
    const io::Json settings = readJson(dir.file("ap.json"));
    CHECK(settings.at("name") == name);

    const std::unique_ptr<profile::Profile> reopened = openProfile(dir.str());
    CHECK_FALSE(reopened->created());
    CHECK(reopened->deviceId() == device_id);
    CHECK(reopened->deviceKeys().signingPublicKey() == signing_key);
    CHECK(reopened->settings().name == name);
}

TEST_CASE("profile: zamek - druhe otevreni teze slozky selze, jina slozka je jine zarizeni") {
    test_support::TempDir dir("ap-profile-lock");
    test_support::TempDir other("ap-profile-lock-other");
    std::unique_ptr<profile::Profile> first = openProfile(dir.str());

    const Error busy = openError(dir.str());
    CHECK(busy.code == ErrorCode::Busy);
    CHECK(busy.message.find("in use") != std::string::npos);

    const std::unique_ptr<profile::Profile> second = openProfile(other.str());
    CHECK(second->deviceId() != first->deviceId());

    first.reset();
    CHECK(openProfile(dir.str())->deviceId() != second->deviceId());
}

TEST_CASE("profile: create = false vyzaduje existujici profil") {
    test_support::TempDir dir("ap-profile-nocreate");
    const Error missing = openError(dir.str(), false);
    CHECK(missing.code == ErrorCode::NotFound);
    CHECK_FALSE(std::filesystem::exists(dir.path / "ap.device.json"));

    { openProfile(dir.str()); }
    profile::Profile::Options options;
    options.directory = dir.str();
    options.create = false;
    CHECK(profile::Profile::open(options).ok());
}

TEST_CASE("profile: vychozi realm volí aplikace, uzivatel ho prepise") {
    test_support::TempDir dir("ap-profile-realm");
    profile::Profile::Options options;
    options.directory = dir.str();
    options.default_realm = "firma-app";
    {
        const auto opened = profile::Profile::open(options);
        REQUIRE(opened.ok());
        CHECK(opened.value()->settings().realm == "firma-app");
        CHECK(opened.value()->setSetting("realm", "jiny").ok());
    }
    CHECK(profile::Profile::open(options).value()->settings().realm == "jiny");   // ulozena volba uzivatele ma prednost
    test_support::TempDir plain("ap-profile-realm-plain");
    CHECK(openProfile(plain.str())->settings().realm == "ap");                    // bez volby aplikace vychozi knihovny
}

TEST_CASE("profile: nastaveni se uklada a overuje") {
    test_support::TempDir dir("ap-profile-settings");
    {
        const std::unique_ptr<profile::Profile> opened = openProfile(dir.str());
        CHECK(opened->setSetting("name", "PC-pracovna").ok());
        // Znaky C1 a ridici znaky smeru textu jmeno odmitne (v okne by otocily nebo skryly text).
        for (const char* hidden : {"PC\xC2\x85x", "PC\xE2\x80\xAEx", "PC\xE2\x81\xA6x", "PC\xE2\x80\x8Fx", "PC\xD8\x9Cx"}) {
            CAPTURE(hidden);
            CHECK(opened->setSetting("name", hidden).code == ErrorCode::InvalidArgument);
        }
        CHECK(opened->setSetting("name", "Počítač – kancelář").ok());   // bezne znaky mimo ASCII ano
        CHECK(opened->setSetting("name", "PC-pracovna").ok());
        CHECK(opened->setSetting("relay", "relay.example.org:8443").ok());
        CHECK(opened->setSetting("role", "server").ok());
        CHECK(opened->setSetting("device_class", "phone").ok());
        CHECK(opened->setSetting("log.level", "debug").ok());
        CHECK(opened->setSetting("realm", "firma").ok());
        CHECK(opened->settings().language == "en");          // vychozi jazyk textu je anglictina
        CHECK(opened->setSetting("language", "cs").ok());

        for (const auto& [key, value] : std::vector<std::pair<std::string, std::string>>{
                 {"name", ""}, {"name", std::string(65, 'x')}, {"name", "a\nb"}, {"relay", "https://relay.example.org"},
                 {"role", "admin"}, {"device_class", "tablet"}, {"log.level", "loud"}, {"language", "de"}, {"realm", "Firma"}, {"unknown", "x"}}) {
            CAPTURE(key);
            CAPTURE(value);
            CHECK(opened->setSetting(key, value).code == ErrorCode::InvalidArgument);
        }
    }
    const std::unique_ptr<profile::Profile> reopened = openProfile(dir.str());
    const profile::Settings settings = reopened->settings();
    CHECK(settings.name == "PC-pracovna");
    CHECK(settings.relay == "relay.example.org:8443");
    CHECK(settings.role == control::DeviceRole::Server);
    CHECK(settings.device_class == control::DeviceClass::Phone);
    CHECK(settings.log_level == "debug");
    CHECK(settings.realm == "firma");
    CHECK(settings.language == "cs");
}

TEST_CASE("profile: poskozene soubory jsou citelna chyba, nikdy nova identita") {
    test_support::TempDir dir("ap-profile-damage");
    control::DeviceId device_id{};
    {
        const std::unique_ptr<profile::Profile> created = openProfile(dir.str());
        device_id = created->deviceId();
    }
    const std::string state_path = dir.file("ap.device.json");
    const std::string keys_path = dir.file("ap.device_keys");
    const std::string settings_path = dir.file("ap.json");
    const std::string state_text = io::readText(io::nativeVfs(), state_path).valueOr("");
    const std::vector<uint8_t> keys_bytes = io::readAll(io::nativeVfs(), keys_path).valueOr({});
    const std::string settings_text = io::readText(io::nativeVfs(), settings_path).valueOr("");
    REQUIRE_FALSE(state_text.empty());
    REQUIRE(keys_bytes.size() == 77);

    const auto restore = [&] {
        writeText(state_path, state_text);
        // Klice jako soukromy soubor (writePrivateFile): smazany a znovu zapsany soubor by mel prava umask.
        std::filesystem::remove(keys_path);
        REQUIRE(io::writePrivateFile(keys_path, crypto::ByteView(keys_bytes.data(), keys_bytes.size())).ok());
        writeText(settings_path, settings_text);
    };

    SUBCASE("stav neni JSON") {
        writeText(state_path, "{ this is not json");
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::Format);
        CHECK(error.message.find("ap.device.json") != std::string::npos);
        // Aplikace podle predpony rozlisuje poskozeni od chyby nastaveni (#557).
        CHECK(error.message.rfind("profile is damaged: ", 0) == 0);
    }
    SUBCASE("prilis velke nastaveni = chyba nastaveni, ne poskozeni (#557)") {
        // Obsah se cte tolerantne a chybejici / necitelny soubor = prazdna vrstva; selze jen cteni nad limit.
        std::filesystem::resize_file(settings_path, io::kDefaultReadLimit + 1);   // limit se overi pred ctenim
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::Format);
        CHECK(error.message.rfind("settings file is invalid: ", 0) == 0);
        CHECK(error.message.find("ap.json") != std::string::npos);
        CHECK(error.message.find("profile is damaged") == std::string::npos);
    }
    SUBCASE("necitelny stav = Io bez predpony poskozeni, opakovani po oprave prav projde") {
        if (makeUnreadable(state_path)) {
            const Error error = openError(dir.str());
            CHECK(error.code == ErrorCode::Io);
            CHECK(error.message.find("ap.device.json") != std::string::npos);
            CHECK(error.message.find("profile is damaged") == std::string::npos);
            std::filesystem::permissions(state_path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
            CHECK(openProfile(dir.str()) != nullptr);
        }
    }
    SUBCASE("prilis velky stav = poskozeni") {
        std::filesystem::resize_file(state_path, (1u << 20) + 1);
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::Format);
        CHECK(error.message.rfind("profile is damaged: ", 0) == 0);
    }
    SUBCASE("stav ma novejsi verzi formatu") {
        io::Json state = io::parseJson(state_text).take();
        state["format_version"] = 2;
        writeText(state_path, io::dumpJson(state));
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::Unsupported);
        CHECK(error.message.find("format version 2") != std::string::npos);
    }
    SUBCASE("stav patri jinym klicum") {
        io::Json state = io::parseJson(state_text).take();
        state["device_id"] = std::string(64, 'a');
        writeText(state_path, io::dumpJson(state));
        CHECK(openError(dir.str()).code == ErrorCode::Format);
    }
    SUBCASE("soubor klicu ma zmeneny bajt (kontrolni soucet)") {
        std::vector<uint8_t> damaged = keys_bytes;
        damaged[20] ^= 0x01;
        writeText(keys_path, std::string(damaged.begin(), damaged.end()));
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::Format);
        CHECK(error.message.find("ap.device_keys") != std::string::npos);
    }
    SUBCASE("soubor klicu je zkraceny nebo cizi") {
        writeText(keys_path, std::string(keys_bytes.begin(), keys_bytes.begin() + 40));
        CHECK(openError(dir.str()).code == ErrorCode::Format);
        writeText(keys_path, "not a key file at all");
        CHECK(openError(dir.str()).code == ErrorCode::Format);
    }
#ifndef _WIN32
    // Klice se ctou fail-closed jako protejsek writePrivateFile: siroka prava ani odkaz se neprijmou.
    SUBCASE("soubor klicu citelny pro ostatni je chyba") {
        std::filesystem::permissions(keys_path, std::filesystem::perms::others_read, std::filesystem::perm_options::add);
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::Format);
        CHECK(error.message.find("ap.device_keys") != std::string::npos);
        CHECK(error.message.find("not private") != std::string::npos);   // prava, ne poskozeny obsah
        std::filesystem::permissions(keys_path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
    }
    SUBCASE("soubor klicu jako symbolicky odkaz je chyba") {
        const std::string target = dir.file("keys-elsewhere");
        std::filesystem::rename(keys_path, target);
        std::filesystem::create_symlink(target, keys_path);
        CHECK(openError(dir.str()).code == ErrorCode::Format);
        std::filesystem::remove(keys_path);
        std::filesystem::rename(target, keys_path);
    }
#endif
    SUBCASE("soubor klicu chybi: profil se nezalozi znovu") {
        std::filesystem::remove(keys_path);
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::Format);
        CHECK(error.message.find("missing") != std::string::npos);
        CHECK_FALSE(std::filesystem::exists(keys_path));
    }
    SUBCASE("soubor stavu chybi: profil se nezalozi znovu") {
        std::filesystem::remove(state_path);
        CHECK(openError(dir.str()).code == ErrorCode::Format);
    }
    SUBCASE("nastaveni ma neplatnou hodnotu") {
        writeText(settings_path, R"({"name": "PC", "role": "admin"})");
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::Format);
        CHECK(error.message.find("role") != std::string::npos);
    }

    // Po oprave souboru je profil zpet se stejnou identitou.
    restore();
    CHECK(openProfile(dir.str())->deviceId() == device_id);
}

TEST_CASE("profile: ucet se ulozi, nacte a seznam se meni jen podle pravidel prijeti") {
    test_support::TempDir dir("ap-profile-account");
    std::vector<uint8_t> version_1;
    std::vector<uint8_t> version_2;
    std::vector<uint8_t> version_3;
    {
        const std::unique_ptr<profile::Profile> opened = openProfile(dir.str());
        TestAccount world(*opened);
        version_1 = world.account.signed_device_list;

        // Seznam bez uctu ulozit nejde.
        CHECK(opened->storeDeviceList(version_1).code == ErrorCode::InvalidArgument);

        // Ucet s cizim klicem (seznam nesedi k uzivatelskemu klici) se neulozi.
        control::ClientAccount foreign = world.account;
        foreign.user_public_key = crypto::p256GenerateKeyPair().take().public_key;
        CHECK(opened->storeAccount(foreign, "ap").code == ErrorCode::VerificationFailed);
        CHECK(opened->registrationState() == profile::RegistrationState::Unregistered);
        // Seznam jineho realmu take ne.
        CHECK(opened->storeAccount(world.account, "jiny").code == ErrorCode::VerificationFailed);

        REQUIRE_MESSAGE(opened->storeAccount(world.account, "ap").ok(), "storeAccount");
        CHECK(opened->registrationState() == profile::RegistrationState::Registered);
        CHECK(opened->highestDeviceListVersion() == 1);
        CHECK(opened->accountRealm() == "ap");

        // Ucet zamyka relay, realm a tridu zarizeni.
        CHECK(opened->setSetting("relay", "relay.example.org").code == ErrorCode::InvalidArgument);
        CHECK(opened->setSetting("realm", "jiny").code == ErrorCode::InvalidArgument);
        CHECK(opened->setSetting("device_class", "phone").code == ErrorCode::InvalidArgument);

        version_2 = world.renamed(version_1, opened->deviceId(), "PC-doma");
        version_3 = world.renamed(version_2, opened->deviceId(), "PC-chalupa");
        CHECK(opened->storeDeviceList(version_2).ok());
        CHECK(opened->highestDeviceListVersion() == 2);
        CHECK(opened->storeDeviceList(version_2).ok());                                     // beze zmeny
        CHECK(opened->storeDeviceList(version_1).code == ErrorCode::VerificationFailed);    // starsi
        // Jina verze 2 (rozdvojeni).
        const std::vector<uint8_t> fork = world.renamed(version_1, opened->deviceId(), "PC-jinak");
        const Status forked = opened->storeDeviceList(fork);
        CHECK(forked.code == ErrorCode::VerificationFailed);
        CHECK(forked.message.find("fork") != std::string::npos);
        // Poskozeny podpis.
        std::vector<uint8_t> tampered = version_3;
        tampered.back() ^= 0x01;
        CHECK(opened->storeDeviceList(tampered).code == ErrorCode::VerificationFailed);
        CHECK(opened->account()->signed_device_list == version_2);
    }
    CHECK(io::isPrivateFile(dir.file("ap.user_key.wrapped")).valueOr(false));
    CHECK(std::filesystem::file_size(dir.path / "ap.user_key.wrapped") == 113);
    CHECK(io::isPrivateFile(dir.file("ap.device_list.cbor")).valueOr(false));

    {
        const std::unique_ptr<profile::Profile> reopened = openProfile(dir.str());
        CHECK(reopened->registrationState() == profile::RegistrationState::Registered);
        REQUIRE(reopened->account().has_value());
        CHECK(reopened->account()->user_id == kUserId);
        CHECK(reopened->account()->signed_device_list == version_2);
        CHECK(reopened->account()->wrapped_user_key.size() == 113);
        CHECK(reopened->highestDeviceListVersion() == 2);

        // Stav "lost" se ulozi; soubory uctu zustavaji.
        CHECK(reopened->setAccountLost(true).ok());
        CHECK(reopened->registrationState() == profile::RegistrationState::Lost);
        CHECK(reopened->account().has_value());
    }
    {
        const std::unique_ptr<profile::Profile> lost = openProfile(dir.str());
        CHECK(lost->registrationState() == profile::RegistrationState::Lost);
        CHECK(lost->setAccountLost(false).ok());
    }

    SUBCASE("podstrceny starsi seznam na disku (navrat zpet) je chyba") {
        std::ofstream(dir.file("ap.device_list.cbor"), std::ios::binary | std::ios::trunc)
            .write(reinterpret_cast<const char*>(version_1.data()), static_cast<std::streamsize>(version_1.size()));
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::VerificationFailed);
        CHECK(error.message.find("rollback") != std::string::npos);
    }
    SUBCASE("poskozeny seznam na disku je chyba") {
        writeText(dir.file("ap.device_list.cbor"), "garbage");
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::VerificationFailed);
        // #557: chyba radi profil z doby pred verzi 4 (seznam ap-ka/1) zalozit znovu.
        CHECK(error.message.find("must be created again") != std::string::npos);
        CHECK(error.message.rfind("profile is damaged: ", 0) == 0);
    }
    SUBCASE("chybejici seznam na disku je chyba") {
        std::filesystem::remove(dir.path / "ap.device_list.cbor");
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::Format);
        CHECK(error.message.rfind("profile is damaged: ", 0) == 0);
        CHECK(error.message.find("is missing") != std::string::npos);
    }
    SUBCASE("necitelny seznam na disku = Io bez predpony poskozeni") {
        if (makeUnreadable(dir.path / "ap.device_list.cbor")) {
            const Error error = openError(dir.str());
            CHECK(error.code == ErrorCode::Io);
            CHECK(error.message.find("ap.device_list.cbor") != std::string::npos);
            CHECK(error.message.find("profile is damaged") == std::string::npos);
            std::filesystem::permissions(dir.path / "ap.device_list.cbor",
                                         std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
        }
    }
    SUBCASE("slozka na miste seznamu = poskozeni (neni obycejny soubor)") {
        std::filesystem::remove(dir.path / "ap.device_list.cbor");
        std::filesystem::create_directory(dir.path / "ap.device_list.cbor");
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::Format);
        CHECK(error.message.rfind("profile is damaged: ", 0) == 0);
        CHECK(error.message.find("is not a regular file") != std::string::npos);
    }
    SUBCASE("obaleny klic spatne delky je chyba") {
        writeText(dir.file("ap.user_key.wrapped"), "short");
        CHECK(openError(dir.str()).code == ErrorCode::Format);
    }
#ifndef _WIN32
    SUBCASE("obaleny klic citelny pro ostatni je chyba") {
        std::filesystem::permissions(dir.path / "ap.user_key.wrapped", std::filesystem::perms::others_read,
                                     std::filesystem::perm_options::add);
        const Error error = openError(dir.str());
        CHECK(error.code == ErrorCode::Format);
        CHECK(error.message.find("ap.user_key.wrapped") != std::string::npos);
        CHECK(error.message.find("not private") != std::string::npos);
    }
#endif
    SUBCASE("smazani uctu necha identitu a pripnuty klic") {
        const std::unique_ptr<profile::Profile> opened = openProfile(dir.str());
        const control::DeviceId device_id = opened->deviceId();
        CHECK(opened->clearAccount().ok());
        CHECK(opened->registrationState() == profile::RegistrationState::Unregistered);
        CHECK_FALSE(opened->account().has_value());
        CHECK(opened->deviceId() == device_id);
        CHECK_FALSE(std::filesystem::exists(dir.path / "ap.device_list.cbor"));
        CHECK_FALSE(std::filesystem::exists(dir.path / "ap.user_key.wrapped"));
        CHECK(opened->setSetting("realm", "jiny").ok());
    }
}

TEST_CASE("profile: klic sluzby se pripne pri prvnim pouziti a jeho zmena je chyba") {
    test_support::TempDir dir("ap-profile-pin");
    const crypto::X25519PublicKey key_a = serviceKey(1);
    const crypto::X25519PublicKey key_b = serviceKey(2);
    {
        const std::unique_ptr<profile::Profile> opened = openProfile(dir.str());
        REQUIRE(opened->pinServiceKey(relay("relay.example.org"), key_a).ok());
        REQUIRE(opened->servicePin().has_value());
        CHECK(opened->servicePin()->relay == "relay.example.org:443");
        CHECK(opened->servicePin()->service_key == key_a);
        CHECK(opened->servicePin()->fingerprint == secure::serviceKeyFingerprint(key_a).valueOr({}));
        CHECK(opened->pinServiceKey(relay("relay.example.org:443"), key_a).ok());   // stejny klic: beze zmeny

        // Jiny klic tehoz relay: tvrda chyba, pripnuty klic zustava.
        const Status changed = opened->pinServiceKey(relay("relay.example.org"), key_b);
        CHECK(changed.code == ErrorCode::VerificationFailed);
        CHECK(changed.message.find("different service key") != std::string::npos);
        CHECK(opened->servicePin()->service_key == key_a);
    }
    {
        const std::unique_ptr<profile::Profile> reopened = openProfile(dir.str());
        REQUIRE(reopened->servicePin().has_value());
        CHECK(reopened->servicePin()->service_key == key_a);
        CHECK(reopened->pinServiceKey(relay("relay.example.org"), key_b).code == ErrorCode::VerificationFailed);

        // Profil bez uctu smi prejit k jinemu relay (pripne se jeho klic) a klic zapomenout.
        CHECK(reopened->pinServiceKey(relay("jiny.example.org"), key_b).ok());
        CHECK(reopened->servicePin()->relay == "jiny.example.org:443");
        CHECK(reopened->forgetServicePin().ok());
        CHECK_FALSE(reopened->servicePin().has_value());
        CHECK(reopened->pinServiceKey(relay("relay.example.org"), key_a).ok());

        // S uctem uz ne: ucet patri relay, jehoz klic je pripnuty.
        TestAccount world(*reopened);
        REQUIRE(reopened->storeAccount(world.account, "ap").ok());
        CHECK(reopened->pinServiceKey(relay("jiny.example.org"), key_b).code == ErrorCode::InvalidArgument);
        CHECK(reopened->pinServiceKey(relay("relay.example.org"), key_b).code == ErrorCode::VerificationFailed);
        CHECK(reopened->forgetServicePin().code == ErrorCode::InvalidArgument);
        CHECK(reopened->servicePin()->service_key == key_a);
    }
}

TEST_CASE("profile: promenna ITHACA_CONFIG_DIR urcuje slozku, kdyz neni zadana") {
    test_support::TempDir dir("ap-profile-env");
#if defined(_WIN32)
    REQUIRE(_putenv_s("ITHACA_CONFIG_DIR", dir.str().c_str()) == 0);
#else
    REQUIRE(setenv("ITHACA_CONFIG_DIR", dir.str().c_str(), 1) == 0);
#endif
    {
        Result<std::unique_ptr<profile::Profile>> opened = profile::Profile::open();
        REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
        CHECK(std::filesystem::equivalent(opened.value()->directory(), dir.path));
    }
    CHECK(std::filesystem::is_regular_file(dir.path / "ap.device.json"));
#if defined(_WIN32)
    _putenv_s("ITHACA_CONFIG_DIR", "");
#else
    unsetenv("ITHACA_CONFIG_DIR");
#endif
}

TEST_CASE("profile: injektovane HW DeviceKeys nevytvari ap.device_keys a overuji device_id pri znovuotevreni") {
    test_support::TempDir dir("ap-profile-hw-keys");
    auto generated = crypto::SoftwareDeviceKeys::generate();
    REQUIRE(generated.ok());
    std::shared_ptr<crypto::DeviceKeys> injected = generated.take();
    const Result<control::DeviceId> expected_id = secure::deviceIdOf(injected->signingPublicKey());
    REQUIRE(expected_id.ok());

    {
        profile::Profile::Options options;
        options.directory = dir.str();
        options.device_keys = injected;
        Result<std::unique_ptr<profile::Profile>> opened = profile::Profile::open(options);
        REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
        CHECK(opened.value()->created());
        CHECK(opened.value()->deviceId() == expected_id.value());
        CHECK(std::string(opened.value()->keyStore()) == "external");
        CHECK_FALSE(std::filesystem::exists(dir.path / "ap.device_keys"));
        CHECK(std::filesystem::is_regular_file(dir.path / "ap.device.json"));
    }

    // Znovuotevreni se stejnymi klici projde.
    {
        profile::Profile::Options options;
        options.directory = dir.str();
        options.create = false;
        options.device_keys = injected;
        Result<std::unique_ptr<profile::Profile>> reopened = profile::Profile::open(options);
        REQUIRE_MESSAGE(reopened.ok(), errorText(reopened.error()));
        CHECK_FALSE(reopened.value()->created());
        CHECK(reopened.value()->deviceId() == expected_id.value());
        CHECK(std::string(reopened.value()->keyStore()) == "external");
    }

    // Znovuotevreni s jinymi klici musi selhat.
    {
        auto other_gen = crypto::SoftwareDeviceKeys::generate();
        REQUIRE(other_gen.ok());
        profile::Profile::Options options;
        options.directory = dir.str();
        options.create = false;
        options.device_keys = other_gen.take();
        Result<std::unique_ptr<profile::Profile>> wrong = profile::Profile::open(options);
        REQUIRE_FALSE(wrong.ok());
        CHECK(wrong.error().code == ErrorCode::Format);
    }
}

TEST_CASE("profile: po releaseFiles kazdy zapis vrati InvalidArgument a nic se nezapise; zamek drzi") {
    test_support::TempDir dir("ap-profile-released");
    const std::unique_ptr<profile::Profile> opened = openProfile(dir.str());
    const TestAccount test(*opened);
    opened->releaseFiles();
    CHECK(opened->filesReleased());
    auto released = [](const Status& status) {
        return status.code == ErrorCode::InvalidArgument && status.message.find("released") != std::string::npos;
    };
    CHECK(released(opened->setSetting("name", "PC-po")));
    CHECK(released(opened->storeAccount(test.account, test.realm)));
    CHECK(released(opened->storeDeviceList(test.account.signed_device_list)));
    CHECK(released(opened->setAccountLost(true)));
    CHECK(released(opened->clearAccount()));
    CHECK(released(opened->pinServiceKey(relay("relay.example.org"), serviceKey(1))));
    CHECK(released(opened->forgetServicePin()));
    CHECK(opened->registrationState() == profile::RegistrationState::Unregistered);   // ucet se neulozil
    CHECK(openError(dir.str()).code == ErrorCode::Busy);   // zamek profilu drzi dal
}

TEST_CASE("profile: rotateUnregisteredKeys obmeni identitu jen pred registraci") {
    test_support::TempDir dir("ap-profile-rotate-unreg");
    control::DeviceId first_id{};
    control::DeviceId second_id{};
    {
        const std::unique_ptr<profile::Profile> opened = openProfile(dir.str());
        first_id = opened->deviceId();
        REQUIRE(opened->rotateUnregisteredKeys().ok());
        second_id = opened->deviceId();
        CHECK(second_id != first_id);

        const TestAccount test(*opened);
        REQUIRE(opened->storeAccount(test.account, test.realm).ok());
        CHECK(opened->rotateUnregisteredKeys().code == ErrorCode::InvalidArgument);
        CHECK(opened->deviceId() == second_id);
    }
    const std::unique_ptr<profile::Profile> reopened = openProfile(dir.str());
    CHECK(reopened->deviceId() == second_id);
}
