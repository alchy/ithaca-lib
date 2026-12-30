// @component ap_profile
// @purpose   Profil zarizeni na disku: zalozeni a nacteni slozky profilu, softwarove uloziste klicu, ucet a seznam zarizeni s pravidly prijeti, pripnuti klice sluzby.
// @depends   core, util, io, crypto, ap_codec, ap_secure, ap_identity
// @thread    any
#include <ithaca/ap/profile/profile.h>

#include <ithaca/ap/codec/text.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/core/version.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/io/json_file.h>
#include <ithaca/io/layered_config.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/private_file.h>
#include <ithaca/util/config_dir.h>
#include <ithaca/util/crc32.h>
#include <ithaca/util/utf8_path.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <system_error>
#include <tuple>
#include <utility>

namespace ithaca::ap::profile {

namespace {

constexpr const char* kLockSuffix = ".lock";
constexpr const char* kSettingsSuffix = ".json";
constexpr const char* kStateSuffix = ".device.json";
constexpr const char* kKeysSuffix = ".device_keys";
constexpr const char* kUserKeySuffix = ".user_key.wrapped";
constexpr const char* kListSuffix = ".device_list.cbor";
constexpr const char* kSoftwareKeyRef = "software:ap.device_keys";
constexpr const char* kEnvPrefix = "AP";

// Soubor klicu: "APDEVKEY" || verze (1 B) || podpisovy a dohodovy soukromy klic (64 B) || CRC-32 (4 B, LE).
constexpr std::array<uint8_t, 8> kKeysMagic = {'A', 'P', 'S', 'S', 'H', 'K', 'E', 'Y'};
constexpr uint8_t kKeysVersion = 1;
constexpr size_t  kKeysFileSize = kKeysMagic.size() + 1 + crypto::kSoftwareDeviceKeysSerializedSize + 4;
constexpr size_t  kWrappedUserKeySize = 113;

Error fail(ErrorCode code, const std::string& text) { return makeError(code, text); }
// Zapis po Profile::releaseFiles (soubory profilu uz nepatri tomuto objektu, slozka se maze).
Error filesReleasedError() { return makeError(ErrorCode::InvalidArgument, "the profile files were released"); }

bool fileExists(const std::string& path) {
    std::error_code ec;
    return std::filesystem::is_regular_file(util::u8path(path), ec);
}

// Je soubor na ceste jiste nepritomny? Jen "neexistuje" (ENOENT, visici odkaz); chyba stat (napr. slozka
// bez prava hledani) = nevime, tedy ne "chybi".
bool surelyMissing(const std::string& path) {
    std::error_code ec;
    const std::filesystem::file_status status = std::filesystem::status(util::u8path(path), ec);
    if (ec && ec != std::errc::no_such_file_or_directory) return false;
    return status.type() == std::filesystem::file_type::not_found;
}

// Selhane cteni souboru stavu nebo seznamu zarizeni. Predpona "profile is damaged" (aplikace radi zarizeni
// nastavit znovu) jen pro soubor, ktery chybel pred ctenim i po nem (missing_before z surelyMissing pred
// ctenim - atomicka vymena souboru behem cteni tak neni "chybi"), soubor, ktery neni obycejny, a soubor
// nad limit cteni. Jina chyba cteni (prava, I/O, soubor zamceny jinym programem) = Io bez predpony:
// opakovani muze projit, profil se nema zakladat znovu. Vfs hlasi kazde selhani otevreni jako NotFound,
// proto se trida chyby urcuje ze stavu souboru, ne z kodu.
Error readFailure(const std::string& path, const Error& error, bool missing_before) {
    const std::string damaged = "profile is damaged: " + path;
    if (missing_before && surelyMissing(path)) return fail(ErrorCode::Format, damaged + " is missing");
    std::error_code ec;
    const std::filesystem::file_status status = std::filesystem::status(util::u8path(path), ec);
    if (!ec && std::filesystem::exists(status) && !std::filesystem::is_regular_file(status)) {
        return fail(ErrorCode::Format, damaged + " is not a regular file");
    }
    // readAll vraci InvalidArgument jen pro soubor nad limit (overeno pred ctenim).
    if (error.code == ErrorCode::InvalidArgument) return fail(ErrorCode::Format, damaged + " is too large (" + error.message + ")");
    return fail(ErrorCode::Io, "cannot read profile file " + path + " (" + error.message +
                                   "); check its permissions and whether another program holds it, then retry");
}

void removeFile(const std::string& path) {
    std::error_code ec;
    std::filesystem::remove(util::u8path(path), ec);
}

// Klice zarizeni bezpecne pro soubezna volani (ridici spojeni a relace maji kazde sve vlakno).
class LockedDeviceKeys final : public crypto::DeviceKeys {
public:
    explicit LockedDeviceKeys(std::shared_ptr<crypto::DeviceKeys> keys) : keys_(std::move(keys)) {}

    Result<crypto::P256Signature> sign(crypto::ByteView message) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        return keys_->sign(message);
    }
    crypto::P256PublicKey signingPublicKey() const override {
        const std::lock_guard<std::mutex> lock(mutex_);
        return keys_->signingPublicKey();
    }
    Result<crypto::SecretBytes> agree(crypto::ByteView peer_public_key) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        return keys_->agree(peer_public_key);
    }
    crypto::P256PublicKey keyAgreementPublicKey() const override {
        const std::lock_guard<std::mutex> lock(mutex_);
        return keys_->keyAgreementPublicKey();
    }
    Status deleteStoredKeys() override {
        const std::lock_guard<std::mutex> lock(mutex_);
        return keys_->deleteStoredKeys();
    }
    Status rotateStoredKeys() override {
        const std::lock_guard<std::mutex> lock(mutex_);
        return keys_->rotateStoredKeys();
    }
    void replace(std::shared_ptr<crypto::DeviceKeys> keys) {
        const std::lock_guard<std::mutex> lock(mutex_);
        keys_ = std::move(keys);
    }

private:
    mutable std::mutex                  mutex_;
    std::shared_ptr<crypto::DeviceKeys> keys_;
};

Status writeKeys(const std::string& path, const crypto::SoftwareDeviceKeys& keys) {
    const crypto::SecretBytes serialized = keys.serialize();
    crypto::SecretBytes       content(kKeysFileSize);
    uint8_t*                  out = content.data();
    std::memcpy(out, kKeysMagic.data(), kKeysMagic.size());
    out[kKeysMagic.size()] = kKeysVersion;
    std::memcpy(out + kKeysMagic.size() + 1, serialized.data(), serialized.size());
    const uint32_t crc = util::crc32(out, kKeysFileSize - 4);
    for (size_t index = 0; index < 4; ++index) out[kKeysFileSize - 4 + index] = static_cast<uint8_t>(crc >> (8 * index));
    return io::writePrivateFile(path, content.view());
}

Result<std::unique_ptr<crypto::SoftwareDeviceKeys>> readKeys(const std::string& path) {
    // readPrivateFileInto: fail-closed na odkaz, cizi soubor a siroka prava (protejsek writePrivateFile).
    // Buffer 4096 B (jako drive): soubor novejsiho formatu jine velikosti se pak hlasi jako Unsupported.
    // SecretBytes buffer vynuluje pri kazdem navratu, i po chybe cteni s castecne prepsanym obsahem.
    crypto::SecretBytes buffer(4096);
    Result<size_t> read = io::readPrivateFileInto(path, buffer.mutableView());
    // Text "not private" odlisi prava / odkaz od poskozeneho obsahu: profil se pak nema mazat, jen opravit
    // prava (napr. po obnove ze zalohy s 0644).
    if (!read.ok()) {
        return fail(ErrorCode::Format, "profile key file is not private or not readable (fix owner and permissions, "
                                       "do not delete the profile): " + path + " (" + read.error().message + ")");
    }
    const std::span<uint8_t> bytes = buffer.mutableView().first(read.value());
    const auto damaged = [&](const char* what) {
        return fail(ErrorCode::Format, "profile is damaged: " + path + " " + what);
    };
    if (bytes.size() < kKeysMagic.size() + 1 || !std::equal(kKeysMagic.begin(), kKeysMagic.end(), bytes.begin())) {
        return damaged("is not a device key file");
    }
    if (bytes[kKeysMagic.size()] != kKeysVersion) {
        return fail(ErrorCode::Unsupported, "device key file " + path + " has a newer format than this library reads");
    }
    if (bytes.size() != kKeysFileSize) return damaged("has a wrong size");
    uint32_t stored = 0;
    for (size_t index = 0; index < 4; ++index) stored |= static_cast<uint32_t>(bytes[kKeysFileSize - 4 + index]) << (8 * index);
    if (stored != util::crc32(bytes.data(), kKeysFileSize - 4)) return damaged("has a wrong checksum");
    Result<std::unique_ptr<crypto::SoftwareDeviceKeys>> keys = crypto::SoftwareDeviceKeys::fromSerialized(
        crypto::ByteView(bytes.data() + kKeysMagic.size() + 1, crypto::kSoftwareDeviceKeysSerializedSize));
    if (!keys.ok()) return fail(ErrorCode::Format, "profile is damaged: " + path + " does not hold valid keys");
    return keys;
}

bool validDeviceClass(std::string_view value) { return value == "computer" || value == "phone"; }
bool validRole(std::string_view value) { return value == "client" || value == "server" || value == "both"; }
bool validLogLevel(std::string_view value) {
    return value == "debug" || value == "info" || value == "warning" || value == "error" || value == "off";
}
bool validLanguage(std::string_view value) { return value == "en" || value == "cs"; }
// Realm: [a-z][a-z0-9-]{0,31} (ap-registry.md).
bool validRealm(std::string_view value) {
    if (value.empty() || value.size() > 32 || value[0] < 'a' || value[0] > 'z') return false;
    return std::all_of(value.begin(), value.end(),
                       [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
}
// Jmeno zarizeni: 1-64 B platneho UTF-8 bez ridicich znaku.
bool validName(std::string_view value) {
    if (value.empty() || value.size() > identity::kDeviceNameMaxBytes || !codec::isValidUtf8(value)) return false;
    return std::none_of(value.begin(), value.end(), [](char c) {
        const auto byte = static_cast<unsigned char>(c);
        return byte < 0x20 || byte == 0x7f;
    });
}

// Delka znaku C1 (U+0080-U+009F) nebo ridiciho znaku smeru textu (U+061C, U+200E-F, U+202A-E,
// U+2066-9) na pozici `at` platneho UTF-8; 0 = neni. Takove znaky by v seznamu zarizeni nebo v okne
// prevratily nebo skryly okolni text.
size_t hiddenControlAt(std::string_view value, size_t at) {
    const auto byte = [&](size_t index) { return index < value.size() ? static_cast<unsigned char>(value[index]) : 0; };
    if (byte(at) == 0xC2 && byte(at + 1) >= 0x80 && byte(at + 1) <= 0x9F) return 2;
    if (byte(at) == 0xD8 && byte(at + 1) == 0x9C) return 2;
    if (byte(at) == 0xE2 && byte(at + 1) == 0x80 && (byte(at + 2) == 0x8E || byte(at + 2) == 0x8F || (byte(at + 2) >= 0xAA && byte(at + 2) <= 0xAE))) return 3;
    if (byte(at) == 0xE2 && byte(at + 1) == 0x81 && byte(at + 2) >= 0xA6 && byte(at + 2) <= 0xA9) return 3;
    return 0;
}

// Nove jmeno (nastaveni): navic bez C1 a ridicich znaku smeru. Pri nacteni profilu plati mirnejsi
// validName (starsi profily), seznam od relay se kontroluje podle protokolu.
bool validNewName(std::string_view value) {
    if (!validName(value)) return false;
    for (size_t at = 0; at < value.size(); ++at) {
        if (hiddenControlAt(value, at) != 0) return false;
    }
    return true;
}

// Text z prostredi (jmeno pocitace, ucet) jako platne jmeno: bez ridicich znaku, nejvys 64 B.
std::string limitedName(std::string name) {
    for (char& c : name) {
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) c = ' ';
    }
    if (!codec::isValidUtf8(name)) name = "device";
    for (size_t at = 0; at < name.size(); ++at) {
        if (const size_t length = hiddenControlAt(name, at)) name.replace(at, length, " ");
    }
    while (name.size() > identity::kDeviceNameMaxBytes) {
        // orez po celych znacich UTF-8
        size_t cut = name.size() - 1;
        while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xC0) == 0x80) --cut;
        name.erase(cut);
    }
    return name.empty() ? std::string("device") : name;
}

Result<identity::ListDecision> checkList(control::ByteView signed_list, const control::ClientAccount& account,
                                         const std::string& realm, control::ByteView held_list_bytes) {
    identity::Account known;
    known.user_public_key = account.user_public_key;
    known.user_id = account.user_id;
    known.realm = realm;
    return identity::acceptDeviceList(signed_list, known, held_list_bytes);
}

}  // namespace

const char* registrationStateName(RegistrationState state) noexcept {
    switch (state) {
        case RegistrationState::Unregistered: return "unregistered";
        case RegistrationState::Registered:   return "registered";
        case RegistrationState::Lost:         return "lost";
    }
    return "unregistered";
}

std::string libraryVersion() {
    return std::to_string(ITHACA_LIB_VERSION_MAJOR) + "." + std::to_string(ITHACA_LIB_VERSION_MINOR) + "." +
           std::to_string(ITHACA_LIB_VERSION_PATCH);
}

Profile::Profile() = default;
Profile::~Profile() = default;

std::string Profile::file(const char* suffix) const {
    return util::u8str(util::u8path(directory_) / (std::string(kFilePrefix) + suffix));
}

Result<std::unique_ptr<Profile>> Profile::open(const Options& options) {
    std::unique_ptr<Profile> profile(new Profile());
    profile->default_realm_ = options.default_realm.empty() ? std::string(kDefaultRealm) : options.default_realm;
    profile->external_keys_ = options.device_keys;
    profile->external_key_store_name_ = options.external_key_store_name;
    if (!options.create) {
        // Bez zakladani: soubor stavu uz musi existovat (appDirs nize by slozku vytvoril).
        std::string directory = options.directory;
        if (directory.empty()) {
            const char* env = std::getenv(util::kConfigDirEnv);   // NOLINT(concurrency-mt-unsafe)
            directory = env != nullptr && env[0] != '\0' ? std::string(env)
                                                         : util::defaultConfigDirCandidates(util::ConfigDirScope::Local).primary;
        }
        profile->directory_ = directory;
        if (directory.empty() || !fileExists(profile->file(kStateSuffix))) {
            return fail(ErrorCode::NotFound, "no ap profile in " + (directory.empty() ? std::string("(unknown folder)") : directory));
        }
    }
    const Result<util::AppDirs> dirs = util::appDirs(kFilePrefix, options.directory, util::ConfigDirScope::Local);
    if (!dirs.ok()) return dirs.error();
    profile->directory_ = dirs.value().config_dir;

    Result<std::unique_ptr<io::FileLock>> lock = io::FileLock::acquire(profile->file(kLockSuffix));
    if (!lock.ok()) {
        if (lock.error().code == ErrorCode::Busy) {
            return fail(ErrorCode::Busy, "profile " + profile->directory_ + " is in use by another ap process");
        }
        return lock.error();
    }
    profile->lock_ = lock.take();
    profile->os_account_ = limitedName(osAccountName());

    const bool has_state = fileExists(profile->file(kStateSuffix));
    const bool has_keys = fileExists(profile->file(kKeysSuffix));
    if (profile->external_keys_ != nullptr) {
        if (!has_state && has_keys) {
            // Osirely soubor softwarovych klicu bez stavu: nikdy mlcky nezakladat novy profil.
            return fail(ErrorCode::Format, "profile is damaged: " + profile->file(kStateSuffix) + " is missing");
        }
        if (!has_state) {
            const Status created = profile->create();
            if (!created.ok()) return created;
        }
    } else {
        if (!has_state && !has_keys) {
            const Status created = profile->create();
            if (!created.ok()) return created;
        } else if (!has_state || !has_keys) {
            // Polovina identity: nikdy mlcky nezakladat novou (ucet by zustal viset na ztracenem klici).
            return fail(ErrorCode::Format, "profile is damaged: " + profile->file(has_state ? kKeysSuffix : kStateSuffix) + " is missing");
        }
    }
    const Status loaded = profile->load();
    if (!loaded.ok()) return loaded;
    return profile;
}

Status Profile::create() {
    std::unique_ptr<crypto::SoftwareDeviceKeys> software_keys;
    crypto::P256PublicKey signing_key{};
    if (external_keys_ != nullptr) {
        signing_key = external_keys_->signingPublicKey();
    } else {
        Result<std::unique_ptr<crypto::SoftwareDeviceKeys>> keys = crypto::SoftwareDeviceKeys::generate();
        if (!keys.ok()) return keys.error();
        software_keys = keys.take();
        signing_key = software_keys->signingPublicKey();
    }
    const Result<control::DeviceId> device_id = secure::deviceIdOf(signing_key);
    if (!device_id.ok()) return device_id.error();
    device_id_ = device_id.value();
    // Vychozi jmeno se zapise hned: zmena jmena pocitace nesmi zmenit jmeno registrovaneho zarizeni.
    const Status settings = loadSettings();
    if (!settings.ok()) return settings;
    if (config_->layerOf("name") == io::ConfigLayer::Default) {
        const Status named = config_->setUser("name", config_->getString("name"));
        if (!named.ok()) return named;
    }
    // Poradi: klice, nakonec stav - profil bez souboru stavu se pri dalsim otevreni hlasi jako poskozeny.
    if (software_keys != nullptr) {
        const Status written = writeKeys(file(kKeysSuffix), *software_keys);
        if (!written.ok()) return written;
    }
    created_ = true;
    return writeState();
}

Status Profile::loadSettings() {
    config_ = std::make_unique<io::LayeredConfig>();
    config_->setDefault("name", limitedName(hostName() + " (" + os_account_ + ")"));
    config_->setDefault("device_class", "computer");
    config_->setDefault("role", "both");
    config_->setDefault("relay", "");
    config_->setDefault("realm", default_realm_);
    config_->setDefault("log.level", "info");
    config_->setDefault("language", "en");
    config_->setDefault("proxy", "auto");
    config_->setDefault("direct", "auto");
    config_->setDefault("connection.user_disconnected", "false");
    const Status loaded = config_->loadUser(io::nativeVfs(), file(kSettingsSuffix));
    // Nastaveni se cte tolerantne (FlatJson, chybejici / necitelny soubor = prazdna vrstva); selze jen
    // cteni nad limit nebo chyba cteni otevreneho souboru. To neni poskozeni
    // profilu - aplikace by podle predpony "profile is damaged" radila zarizeni nastavit znovu.
    if (!loaded.ok()) return fail(ErrorCode::Format, "settings file is invalid: " + file(kSettingsSuffix) + " (" + loaded.message + ")");
    config_->applyEnvironment(kEnvPrefix);
    // `proxy` z AP_PROXY by se tvarilo jako volba uzivatele (dostalo by ucet Windows a heslo):
    // z prostredi se cte jen HTTPS_PROXY, a to jako zdroj prostredi.
    if (config_->layerOf("proxy") == io::ConfigLayer::Override) {
        io::LayeredConfig stored;
        stored.setDefault("proxy", "auto");
        (void)stored.loadUser(io::nativeVfs(), file(kSettingsSuffix));
        config_->setOverride("proxy", stored.getString("proxy"));
    }
    const auto invalid = [&](const char* key) {
        return fail(ErrorCode::Format,
                    "setting `" + std::string(key) + "` in " + file(kSettingsSuffix) + " (or its AP_* variable) is not valid");
    };
    const std::string relay = config_->getString("relay");
    if (!validName(config_->getString("name"))) return invalid("name");
    if (!validDeviceClass(config_->getString("device_class"))) return invalid("device_class");
    if (!validRole(config_->getString("role"))) return invalid("role");
    if (!validRealm(config_->getString("realm"))) return invalid("realm");
    if (!validLogLevel(config_->getString("log.level"))) return invalid("log.level");
    if (!validLanguage(config_->getString("language"))) return invalid("language");
    if (!relay.empty() && !transport::RelayAddress::parse(relay).ok()) return invalid("relay");
    return okStatus();
}

Status Profile::load() {
    if (config_ == nullptr) {
        const Status settings = loadSettings();
        if (!settings.ok()) return settings;
    }
    const std::string state_path = file(kStateSuffix);
    const auto damaged = [&](const std::string& what) { return fail(ErrorCode::Format, "profile is damaged: " + state_path + " " + what); };

    const bool state_missing = surelyMissing(state_path);
    const Result<std::string> text = io::readText(io::nativeVfs(), state_path, 1u << 20);
    if (!text.ok()) return readFailure(state_path, text.error(), state_missing);
    const Result<io::Json> parsed = io::parseJson(text.value());
    if (!parsed.ok() || !parsed.value().is_object()) return damaged("is not a JSON object");
    const io::Json& state = parsed.value();
    const auto textOf = [&](const char* key) -> std::string {
        const auto found = state.find(key);
        return found != state.end() && found->is_string() ? found->get<std::string>() : std::string();
    };
    const auto found_version = state.find("format_version");
    if (found_version == state.end() || !found_version->is_number_unsigned()) return damaged("has no format_version");
    const uint64_t version = found_version->get<uint64_t>();
    if (version == 0) return damaged("has an invalid format_version");
    if (version > kFormatVersion) {
        return fail(ErrorCode::Unsupported, "profile " + directory_ + " has format version " + std::to_string(version) +
                                                ", this library reads up to " + std::to_string(kFormatVersion));
    }

    // Klice a identita.
    std::shared_ptr<crypto::DeviceKeys> loaded_keys;
    if (external_keys_ != nullptr) {
        loaded_keys = external_keys_;
    } else {
        Result<std::unique_ptr<crypto::SoftwareDeviceKeys>> keys = readKeys(file(kKeysSuffix));
        if (!keys.ok()) return keys.error();
        loaded_keys = keys.take();
    }
    const Result<control::DeviceId> device_id = secure::deviceIdOf(loaded_keys->signingPublicKey());
    if (!device_id.ok()) return device_id.error();
    if (textOf("device_id") != codec::toHexLower(device_id.value())) return damaged("does not belong to the device keys of this profile");
    device_id_ = device_id.value();
    keys_ = std::make_unique<LockedDeviceKeys>(std::move(loaded_keys));

    // Pripnuty klic sluzby.
    const std::string service_key = textOf("service_key");
    if (!service_key.empty()) {
        const Result<std::vector<uint8_t>> key = codec::fromHex(service_key);
        ServicePin pin;
        pin.relay = textOf("relay");
        if (!key.ok() || key.value().size() != pin.service_key.size() || pin.relay.empty()) {
            return damaged("has an invalid service_key or relay");
        }
        std::copy(key.value().begin(), key.value().end(), pin.service_key.begin());
        const Result<secure::Fingerprint> fingerprint = secure::serviceKeyFingerprint(pin.service_key);
        if (!fingerprint.ok()) return fingerprint.error();
        pin.fingerprint = fingerprint.value();
        pin_ = std::move(pin);
    }

    // Ucet.
    const std::string registration = textOf("registration_state");
    if (registration == "unregistered") {
        state_ = RegistrationState::Unregistered;
        return okStatus();
    }
    if (registration != "registered" && registration != "lost") return damaged("has an unknown registration_state");
    state_ = registration == "lost" ? RegistrationState::Lost : RegistrationState::Registered;
    control::ClientAccount account;
    account.user_id = textOf("user_id");
    account_realm_ = textOf("realm");
    const Result<std::vector<uint8_t>> user_key = codec::fromHex(textOf("user_public_key"));
    if (account.user_id.empty() || !validRealm(account_realm_) || !user_key.ok() ||
        user_key.value().size() != account.user_public_key.size()) {
        return damaged("has an invalid account (user_id, realm, user_public_key)");
    }
    std::copy(user_key.value().begin(), user_key.value().end(), account.user_public_key.begin());
    const auto found_highest = state.find("highest_device_list_version");
    if (found_highest == state.end() || !found_highest->is_number_unsigned() || found_highest->get<uint64_t>() > 0xFFFFFFFFull) {
        return damaged("has an invalid highest_device_list_version");
    }
    highest_version_ = static_cast<uint32_t>(found_highest->get<uint64_t>());
    account_ = std::move(account);
    return loadAccount();
}

// Soubory uctu: seznam zarizeni (povinny) a obaleny uzivatelsky klic (chybi u telefonu).
Status Profile::loadAccount() {
    const std::string list_path = file(kListSuffix);
    const bool list_missing = surelyMissing(list_path);
    Result<std::vector<uint8_t>> list = io::readAll(io::nativeVfs(), list_path, 1u << 20);
    if (!list.ok()) return readFailure(list_path, list.error(), list_missing);
    const Result<identity::ListDecision> decision = checkList(list.value(), *account_, account_realm_, {});
    if (!decision.ok()) return decision.error();
    if (decision.value().verdict != identity::ListVerdict::Accepted) {
        // Profil z doby pred ridicimi zpravami verze 4 ma seznam se zaznamy ap-ka/1 (bez vazby na ucet):
        // ten uz neplati nikde a nemigruje se (relay ucty s nim maze) - profil je treba zalozit znovu.
        // Stary tvar knihovna od neplatneho zamerne nerozlisuje (secure/signatures.cpp), proto napoveda.
        return fail(ErrorCode::VerificationFailed, "profile is damaged: " + list_path + " is not a valid device list of this account (" +
                                                       identity::listVerdictName(decision.value().verdict) +
                                                       "); a profile created before control protocol version 4 (ap-ka/1 "
                                                       "device list) cannot be migrated and must be created again");
    }
    if (decision.value().list.version < highest_version_) {
        return fail(ErrorCode::VerificationFailed,
                    "profile is damaged: " + list_path + " holds version " + std::to_string(decision.value().list.version) +
                        ", the profile has already seen version " + std::to_string(highest_version_) + " (rollback)");
    }
    account_->signed_device_list = list.take();
    const std::string key_path = file(kUserKeySuffix);
    if (fileExists(key_path)) {
        // Obaleny klic neni tajemstvi, ale zapisuje ho writePrivateFile: cteni stejne fail-closed (odkaz, prava).
        Result<std::vector<uint8_t>> wrapped = io::readPrivateFile(key_path, 4096);
        if (!wrapped.ok()) {
            return fail(ErrorCode::Format, "profile key file is not private or not readable (fix owner and permissions, "
                                           "do not delete the profile): " + key_path + " (" + wrapped.error().message + ")");
        }
        if (wrapped.value().size() != kWrappedUserKeySize) {
            return fail(ErrorCode::Format, "profile is damaged: " + key_path + " is not a wrapped user key (113 bytes)");
        }
        account_->wrapped_user_key = wrapped.take();
    }
    return okStatus();
}

// Zapise ap.device.json podle stavu v pameti. Vola se se zamcenym mutex_ (nebo pri otevirani).
Status Profile::writeState() {
    io::Json state = io::Json::object();
    state["format_version"] = kFormatVersion;
    state["device_id"] = codec::toHexLower(device_id_);
    const char* key_ref = external_keys_ != nullptr ? "external" : kSoftwareKeyRef;
    state["signing_key_ref"] = key_ref;
    state["key_agreement_key_ref"] = key_ref;
    state["os_account"] = os_account_;
    state["relay"] = pin_.has_value() ? pin_->relay : std::string();
    state["service_key"] = pin_.has_value() ? codec::toHexLower(pin_->service_key) : std::string();
    state["service_key_fingerprint"] = pin_.has_value() ? codec::toHexLower(pin_->fingerprint) : std::string();
    state["registration_state"] = registrationStateName(state_);
    state["realm"] = account_realm_;
    state["user_id"] = account_.has_value() ? account_->user_id : std::string();
    state["user_public_key"] = account_.has_value() ? codec::toHexLower(account_->user_public_key) : std::string();
    state["highest_device_list_version"] = highest_version_;
    const std::string text = io::dumpJson(state) + "\n";
    return io::writePrivateFile(file(kStateSuffix), control::ByteView(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
}

control::DeviceInfo Profile::deviceInfo() const {
    const Settings current = settings();
    control::DeviceInfo info;
    info.device_name = current.name;
    info.device_class = current.device_class;
    info.role = current.role;
    info.os_account = os_account_;
    info.os_version = limitedName(osVersion());
    info.ap_version = libraryVersion();
    return info;
}

Settings Profile::settings() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    Settings out;
    out.name = config_->getString("name");
    out.device_class = config_->getString("device_class") == "phone" ? control::DeviceClass::Phone : control::DeviceClass::Computer;
    const std::string role = config_->getString("role");
    out.role = role == "client" ? control::DeviceRole::Client : (role == "server" ? control::DeviceRole::Server : control::DeviceRole::Both);
    out.relay = config_->getString("relay");
    out.realm = config_->getString("realm");
    out.log_level = config_->getString("log.level");
    out.language = config_->getString("language");
    out.proxy = config_->getString("proxy");
    out.direct = config_->getString("direct");
    out.user_disconnected = config_->getString("connection.user_disconnected") == "true";
    return out;
}

void Profile::releaseFiles() {
    const std::lock_guard<std::mutex> lock(mutex_);
    // Zamek zustava drzeny (druhe otevreni profilu dal = Busy); soubor zamku jde smazat i drzeny
    // (POSIX; Windows: sdileni pro mazani a mazani s POSIX semantikou, io::shredFile).
    files_released_ = true;
}

bool Profile::filesReleased() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return files_released_;
}

Status Profile::setSetting(std::string_view key, std::string_view value) {
    const auto invalid = [&](const char* why) { return fail(ErrorCode::InvalidArgument, "setting `" + std::string(key) + "`: " + why); };
    const std::lock_guard<std::mutex> lock(mutex_);
    if (files_released_) return filesReleasedError();
    const bool has_account = state_ != RegistrationState::Unregistered;
    if (key == "name") {
        if (!validNewName(value)) return invalid("device name must be 1-64 bytes of UTF-8 without control characters");
    } else if (key == "device_class") {
        if (!validDeviceClass(value)) return invalid("must be computer or phone");
        if (has_account) return invalid("cannot be changed while the profile holds an account");
    } else if (key == "role") {
        if (!validRole(value)) return invalid("must be client, server or both");
    } else if (key == "relay") {
        if (!value.empty() && !transport::RelayAddress::parse(value).ok()) return invalid("is not a relay address");
        if (has_account) return invalid("cannot be changed while the profile holds an account");
    } else if (key == "realm") {
        if (!validRealm(value)) return invalid("is not a realm name");
        if (has_account) return invalid("cannot be changed while the profile holds an account");
    } else if (key == "log.level") {
        if (!validLogLevel(value)) return invalid("must be debug, info, warning, error or off");
    } else if (key == "language") {
        if (!validLanguage(value)) return invalid("must be en or cs");
    } else if (key == "direct") {
        if (value != "auto" && value != "off") return invalid("must be auto or off");
    } else if (key == "connection.user_disconnected") {
        if (value != "true" && value != "false") return invalid("must be true or false");
    } else if (key == "proxy") {
        if (value.size() > 300 || std::any_of(value.begin(), value.end(), [](char c) { return static_cast<unsigned char>(c) <= 0x20; }))
            return invalid("must be auto, none or http://[user@]host:port");
    } else {
        return invalid("unknown setting");
    }
    const std::string name(key);
    const Status written = config_->setUser(name, std::string(value));
    // Prepsani z prostredi by novou hodnotu zakrylo jen do pristiho otevreni: plati posledni zapis.
    if (written.ok() && config_->layerOf(name) == io::ConfigLayer::Override) config_->setOverride(name, std::string(value));
    return written;
}

RegistrationState Profile::registrationState() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

std::optional<control::ClientAccount> Profile::account() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return account_;
}

std::string Profile::accountRealm() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return account_realm_;
}

uint32_t Profile::highestDeviceListVersion() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return highest_version_;
}

Status Profile::storeAccount(const control::ClientAccount& account, std::string_view realm) {
    if (account.user_id.empty() || !validRealm(realm)) return fail(ErrorCode::InvalidArgument, "account needs user_id and realm");
    if (!account.wrapped_user_key.empty() && account.wrapped_user_key.size() != kWrappedUserKeySize) {
        return fail(ErrorCode::InvalidArgument, "wrapped user key must have 113 bytes");
    }
    const Result<identity::ListDecision> decision = checkList(account.signed_device_list, account, std::string(realm), {});
    if (!decision.ok()) return decision.error();
    if (decision.value().verdict != identity::ListVerdict::Accepted) {
        return fail(ErrorCode::VerificationFailed, std::string("device list is not valid for this account (") +
                                                       identity::listVerdictName(decision.value().verdict) + ")");
    }
    const std::lock_guard<std::mutex> lock(mutex_);
    if (files_released_) return filesReleasedError();
    // Poradi: soubory uctu, nakonec stav (teprve ten rika, ze ucet plati).
    Status written = io::writePrivateFile(file(kListSuffix), account.signed_device_list);
    if (!written.ok()) return written;
    if (account.wrapped_user_key.empty()) {
        removeFile(file(kUserKeySuffix));
    } else {
        written = io::writePrivateFile(file(kUserKeySuffix), account.wrapped_user_key);
        if (!written.ok()) return written;
    }
    const auto previous = std::make_tuple(state_, account_, account_realm_, highest_version_);
    state_ = RegistrationState::Registered;
    account_ = account;
    account_realm_ = std::string(realm);
    highest_version_ = decision.value().list.version;   // novy ucet (i po zalozeni znovu) zacina svou verzi
    written = writeState();
    if (!written.ok()) std::tie(state_, account_, account_realm_, highest_version_) = previous;
    return written;
}

Status Profile::storeDeviceList(control::ByteView signed_device_list) {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (files_released_) return filesReleasedError();
    if (!account_.has_value()) return fail(ErrorCode::InvalidArgument, "profile holds no account");
    const Result<identity::SignedDeviceList> held = identity::decodeSignedDeviceList(account_->signed_device_list);
    if (!held.ok()) return fail(ErrorCode::Internal, "held device list cannot be decoded");
    const Result<identity::ListDecision> decision = checkList(signed_device_list, *account_, account_realm_, held.value().list_bytes);
    if (!decision.ok()) return decision.error();
    const identity::ListVerdict verdict = decision.value().verdict;
    if (verdict == identity::ListVerdict::Unchanged) return okStatus();
    if (verdict != identity::ListVerdict::Accepted || decision.value().list.version < highest_version_) {
        return fail(ErrorCode::VerificationFailed,
                    std::string("device list was not accepted (") +
                        (verdict == identity::ListVerdict::Accepted ? "older" : identity::listVerdictName(verdict)) + ")");
    }
    const Status written = io::writePrivateFile(file(kListSuffix), signed_device_list);
    if (!written.ok()) return written;
    account_->signed_device_list.assign(signed_device_list.begin(), signed_device_list.end());
    const uint32_t previous = highest_version_;
    highest_version_ = decision.value().list.version;
    const Status state = writeState();
    if (!state.ok()) highest_version_ = previous;   // seznam na disku je novejsi nez stav: pri nacteni projde
    return state;
}

Status Profile::setAccountLost(bool lost) {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (files_released_) return filesReleasedError();
    if (!account_.has_value()) return okStatus();
    const RegistrationState wanted = lost ? RegistrationState::Lost : RegistrationState::Registered;
    if (state_ == wanted) return okStatus();
    const RegistrationState previous = state_;
    state_ = wanted;
    const Status written = writeState();
    if (!written.ok()) state_ = previous;
    return written;
}

Status Profile::clearAccount() {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (files_released_) return filesReleasedError();
    const auto previous = std::make_tuple(state_, account_, account_realm_, highest_version_);
    state_ = RegistrationState::Unregistered;
    account_.reset();
    account_realm_.clear();
    highest_version_ = 0;
    const Status written = writeState();
    if (!written.ok()) {
        std::tie(state_, account_, account_realm_, highest_version_) = previous;
        return written;
    }
    removeFile(file(kUserKeySuffix));
    removeFile(file(kListSuffix));
    return okStatus();
}

Status Profile::rotateUnregisteredKeys() {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (files_released_) return filesReleasedError();
    if (state_ != RegistrationState::Unregistered || account_.has_value()) {
        return fail(ErrorCode::InvalidArgument, "cannot rotate device keys of a profile with an account");
    }
    if (external_keys_ != nullptr) {
        if (keys_ == nullptr) return fail(ErrorCode::InvalidArgument, "external device keys are not initialized");
        const Status rotated = keys_->rotateStoredKeys();
        if (!rotated.ok()) return rotated;
        const Result<control::DeviceId> next_id = secure::deviceIdOf(keys_->signingPublicKey());
        if (!next_id.ok()) return next_id.error();
        const control::DeviceId previous_id = device_id_;
        device_id_ = next_id.value();
        const Status state_written = writeState();
        if (!state_written.ok()) {
            device_id_ = previous_id;
            return state_written;
        }
        return okStatus();
    }
    Result<std::unique_ptr<crypto::SoftwareDeviceKeys>> generated = crypto::SoftwareDeviceKeys::generate();
    if (!generated.ok()) return generated.error();
    const Result<control::DeviceId> next_id = secure::deviceIdOf(generated.value()->signingPublicKey());
    if (!next_id.ok()) return next_id.error();

    const Status keys_written = writeKeys(file(kKeysSuffix), *generated.value());
    if (!keys_written.ok()) return keys_written;

    const control::DeviceId previous_id = device_id_;
    device_id_ = next_id.value();
    const Status state_written = writeState();
    if (!state_written.ok()) {
        device_id_ = previous_id;
        return state_written;
    }
    std::shared_ptr<crypto::DeviceKeys> shared_keys(generated.take().release());
    if (auto* locked = dynamic_cast<LockedDeviceKeys*>(keys_.get())) {
        locked->replace(std::move(shared_keys));
    } else {
        keys_ = std::make_unique<LockedDeviceKeys>(std::move(shared_keys));
    }
    return okStatus();
}

std::optional<ServicePin> Profile::servicePin() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return pin_;
}

Status Profile::pinServiceKey(const transport::RelayAddress& relay, const crypto::X25519PublicKey& service_key) {
    const Result<secure::Fingerprint> fingerprint = secure::serviceKeyFingerprint(service_key);
    if (!fingerprint.ok()) return fingerprint.error();
    const std::string address = relay.display();
    const std::lock_guard<std::mutex> lock(mutex_);
    if (files_released_) return filesReleasedError();
    if (pin_.has_value() && pin_->relay == address) {
        if (crypto::constantTimeEqual(pin_->service_key, service_key)) return okStatus();
        return fail(ErrorCode::VerificationFailed,
                    "relay " + address + " presents a different service key than the pinned one (pinned " +
                        secure::fingerprintShort(pin_->fingerprint) + ", presented " + secure::fingerprintShort(fingerprint.value()) +
                        ") - the connection was refused");
    }
    if (pin_.has_value() && state_ != RegistrationState::Unregistered) {
        return fail(ErrorCode::InvalidArgument, "profile holds an account at relay " + pin_->relay + ", not at " + address);
    }
    const std::optional<ServicePin> previous = pin_;
    pin_ = ServicePin{address, service_key, fingerprint.value()};
    const Status written = writeState();
    if (!written.ok()) pin_ = previous;
    return written;
}

Status Profile::forgetServicePin() {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (files_released_) return filesReleasedError();
    if (state_ != RegistrationState::Unregistered) {
        return fail(ErrorCode::InvalidArgument, "the service key of a profile with an account cannot be forgotten");
    }
    const std::optional<ServicePin> previous = pin_;
    pin_.reset();
    const Status written = writeState();
    if (!written.ok()) pin_ = previous;
    return written;
}

}  // namespace ithaca::ap::profile
