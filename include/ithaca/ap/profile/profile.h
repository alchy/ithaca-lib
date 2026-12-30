// @component ap_profile
// @purpose   Profil zarizeni na disku: klice zarizeni (softwarove uloziste), nastaveni, ucet, podepsany seznam zarizeni a pripnuty klic sluzby relay; atomicke zapisy, zamek proti druhemu procesu.
// @depends   core, crypto, ap_secure, ap_control, ap_transport
// @thread    any
//
// Profil = jedna slozka (spolecna slozka konfigurace z util/config_dir.h, soubory s predponou
// `ap.`); kazda slozka je samostatne zarizeni s vlastni identitou. Slozku urcuje, v tomto
// poradi: Options::directory, promenna ITHACA_CONFIG_DIR, vychozi mistni slozka uzivatele
// (Windows %LOCALAPPDATA%\.ithaca-config, macOS ~/Library/Application Support/.ithaca-config,
// Linux ~/.config/.ithaca-config).
//
//   ap.lock              zamek profilu: profil smi mit otevreny jediny objekt (i mezi procesy)
//   ap.json              nastaveni, ktere voli uzivatel (plochy JSON, io::LayeredConfig): name,
//                           device_class, role, relay, realm, log.level, language; kazdy klic jde prepsat
//                           promennou prostredi AP_<KLIC>. Zadne tajemstvi.
//   ap.device.json       stav, ktery pise jen knihovna (plochy JSON): format_version, device_id,
//                           signing_key_ref, key_agreement_key_ref, os_account, relay, service_key,
//                           service_key_fingerprint, realm, registration_state, user_id,
//                           user_public_key, highest_device_list_version
//   ap.device_keys       softwarove uloziste klicu zarizeni (M1a, zarizeni bez cipu): soukrome
//                           klice; soubor jen pro uzivatele (0600 / ACL)
//   ap.user_key.wrapped  uzivatelsky klic obaleny pro dohodovy klic tohoto zarizeni (113 B)
//   ap.device_list.cbor  posledni prijaty podepsany seznam zarizeni (signed_device_list)
//
// Vsechny soubory krome ap.json se pisou atomicky s pravy jen pro uzivatele
// (io::writePrivateFile). Format ma verzi (format_version); novejsi verzi knihovna odmitne,
// poskozeny soubor hlasi chybou se jmenem souboru - nikdy ho mlcky nenahradi novym.
//
// Duvera: klic sluzby relay se pripne pri prvnim pouziti (pinServiceKey) a jeho zmena je tvrda
// chyba; seznam zarizeni se uklada jen pres pravidla prijeti (ap-registry.md, kap. 4) proti
// drzenemu seznamu a profil odmitne seznam starsi, nez jaky uz videl (highest_device_list_version).
//
// Vlakna: metody smi volat libovolne vlakno (vnitrni zamek); deviceKeys() vraci klice bezpecne
// pro soubezna volani. Mimo RT (I/O).
#pragma once

#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/control/messages.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/ap/transport/relay_address.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/x25519.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::io {
class FileLock;
class LayeredConfig;
}  // namespace ithaca::io

namespace ithaca::ap::profile {

// Predpona vsech souboru profilu (ap.device.json, ap.json, ap.lock, ap.log, ...). Slozku profilu
// voli aplikace (Options::directory); knihovna jmeno aplikace nezna.
inline constexpr const char* kFilePrefix = "ap";
// Verze formatu souboru profilu, kterou tato knihovna pise a nejvyssi, kterou cte.
inline constexpr uint32_t kFormatVersion = 1;
// Vychozi realm noveho profilu.
inline constexpr const char* kDefaultRealm = "ap";

// Vztah zarizeni k uctu, jak ho drzi profil.
enum class RegistrationState : uint8_t {
    Unregistered,   // zarizeni zadny ucet nema
    Registered,     // profil drzi ucet (user_id, uzivatelsky klic, seznam)
    Lost,           // profil ucet drzi, ale relay zarizeni v uctu nezna (odvolano, ucet zalozen znovu)
};
// "unregistered", "registered", "lost". Vlakno: libovolne, RT-SAFE.
const char* registrationStateName(RegistrationState state) noexcept;

// Nastaveni, ktere voli uzivatel (ap.json po prepsani z prostredi).
struct Settings {
    std::string          name;                                             // jmeno zarizeni (1-64 B UTF-8)
    control::DeviceClass device_class = control::DeviceClass::Computer;
    control::DeviceRole  role = control::DeviceRole::Both;
    std::string          relay;                                            // "relay.example.org[:port]"; prazdne = nezadano
    std::string          realm = kDefaultRealm;
    std::string          log_level = "info";
    std::string          language = "en";                                  // jazyk textu pro uzivatele: "en" | "cs"
    std::string          proxy = "auto";                                   // HTTP proxy k relay: auto | none | http://[uzivatel@]host:port
    std::string          direct = "auto";                                  // prima cesta mezi zarizenimi (UDP): auto | off
    // Uzivatel se rucne odpojil ("connection.user_disconnected": "true" | "false"). Knihovna ho jen
    // uklada (connect() ho nekontroluje); aplikace podle nej po restartu nepripojuje sama (napr.
    // buzeni z pozadi). Meni se i za beziciho spojeni.
    bool                 user_disconnected = false;
};

// Pripnuty klic sluzby relay.
struct ServicePin {
    std::string             relay;          // adresa relay, ke ktere klic patri ("host:port")
    crypto::X25519PublicKey service_key{};
    secure::Fingerprint     fingerprint{};  // otisk klice (ukazuje se uzivateli)
};

class Profile {
public:
    struct Options {
        std::string directory;       // slozka profilu (voli aplikace); prazdna = ITHACA_CONFIG_DIR, jinak vychozi
        bool        create = true;   // false = profil musi existovat (jinak NotFound)
        // Realm, ve kterem se zarizeni registruje, dokud ho uzivatel nezmeni (nastaveni `realm`).
        // Voli aplikace; prazdny = kDefaultRealm. Knihovna jmena aplikaci nezna.
        std::string default_realm;
        // Volitelne vnejsi klice zarizeni (HW uloziste / Secure Enclave / TPM / Keystore).
        // nullptr = vychozi softwarove uloziste v souboru ap.device_keys.
        std::shared_ptr<crypto::DeviceKeys> device_keys;
        // Volitelne jmeno vnejsiho uloziste klicu (prazdne = "external" pri device_keys != nullptr).
        std::string external_key_store_name;
    };

    // Otevre profil a zamkne ho; chybejici profil zalozi (nove klice zarizeni, vychozi nastaveni).
    // Chyba: Busy (profil ma otevreny jiny proces nebo objekt), NotFound (create = false a profil
    // neni), Format (poskozeny soubor - text rika ktery), Unsupported (novejsi format_version),
    // VerificationFailed (ulozeny seznam neprojde podpisem nebo je starsi, nez profil uz videl),
    // Io (slozku nebo soubor nejde vytvorit / zapsat; existujici stav nebo seznam zarizeni nejde precist -
    // prava, I/O, zamek jineho programu: text bez predpony "profile is damaged", opakovani muze projit),
    // Internal. Predpona "profile is damaged" = chybejici soubor nebo neplatny obsah.
    static Result<std::unique_ptr<Profile>> open(const Options& options);
    static Result<std::unique_ptr<Profile>> open() { return open(Options{}); }
    ~Profile();
    Profile(const Profile&) = delete;
    Profile& operator=(const Profile&) = delete;

    // ---- Identita zarizeni ----
    const std::string&       directory() const noexcept { return directory_; }
    // Profil vznikl timto otevrenim.
    bool                     created() const noexcept { return created_; }
    // Klice zarizeni; ziji s profilem a snesou soubezna volani z vice vlaken.
    crypto::DeviceKeys&      deviceKeys() noexcept { return *keys_; }
    const control::DeviceId& deviceId() const noexcept { return device_id_; }
    // Kde lezi soukrome klice: "software" (soubor v profilu), "external" nebo jmeno vnejsiho uloziste.
    const char*              keyStore() const noexcept {
        if (external_keys_ == nullptr) return "software";
        return external_key_store_name_.empty() ? "external" : external_key_store_name_.c_str();
    }
    const std::string&       osAccount() const noexcept { return os_account_; }
    // Udaje zarizeni pro `hello` (jmeno, trida a role z nastaveni; ucet a verze OS, verze knihovny).
    control::DeviceInfo      deviceInfo() const;

    // ---- Nastaveni (ap.json) ----
    Settings settings() const;
    // Zapise jeden klic nastaveni: "name", "device_class" (computer | phone), "role" (client |
    // server | both), "relay", "realm", "log.level", "language" (en | cs), "proxy" (tvar overuje zarizeni), "direct" (auto | off). Chyba: InvalidArgument (neznamy klic nebo
    // neplatna hodnota; relay a realm registrovaneho profilu menit nejde), Io.
    Status   setSetting(std::string_view key, std::string_view value);

    // ---- Ucet ----
    RegistrationState                     registrationState() const;
    // Ucet pro ControlClient::Config (i ve stavu Lost); nullopt = zarizeni ucet nema.
    std::optional<control::ClientAccount> account() const;
    // Realm a relay, ke kterym ucet patri (prazdne bez uctu).
    std::string                           accountRealm() const;
    uint32_t                              highestDeviceListVersion() const;
    // Ulozi ucet po registraci nebo pridani zarizeni (seznam overi proti uzivatelskemu klici uctu).
    // Chyba: InvalidArgument (chybi user_id, realm), VerificationFailed (seznam neplati pro tento
    // ucet), Io.
    Status storeAccount(const control::ClientAccount& account, std::string_view realm);
    // Ulozi novejsi seznam zarizeni: pravidla prijeti proti drzenemu seznamu; `accepted` se zapise,
    // `unchanged` nic nemeni. Chyba: InvalidArgument (profil nema ucet), VerificationFailed
    // (older, fork, broken_chain, bad_signature, wrong_account, invalid - text rika ktere), Io.
    Status storeDeviceList(control::ByteView signed_device_list);
    // Relay zarizeni v uctu nezna / znovu zna (soubory uctu zustavaji). Chyba: Io.
    Status setAccountLost(bool lost);
    // Smaze ucet z profilu (identita zarizeni a pripnuty klic sluzby zustavaji). Chyba: Io.
    Status clearAccount();
    // Vymeni softwarove klice a device_id neregistrovaneho profilu (napr. po bye_revoked z
    // nedokonceneho parovani, ktere druhe zarizeni schvalilo a pak odvolalo). Chyba:
    // InvalidArgument (profil uz drzi ucet nebo uvolnil soubory), Unsupported (vnejsi HW klice), Io.
    Status rotateUnregisteredKeys();

    // ---- Klic sluzby relay ----
    std::optional<ServicePin> servicePin() const;
    // Pripnuti pri prvnim pouziti: bez pripnuteho klice (nebo s klicem jineho relay u profilu bez
    // uctu) klic ulozi; stejny klic stejneho relay nic nemeni.
    // Chyba: VerificationFailed (relay ukazuje jiny klic, nez je pripnuty - text nese oba otisky),
    // InvalidArgument (profil s uctem patri jinemu relay), Io.
    Status pinServiceKey(const transport::RelayAddress& relay, const crypto::X25519PublicKey& service_key);
    // Zapomene pripnuty klic (dalsi spojeni pripne klic znovu). Jen profil bez uctu.
    // Chyba: InvalidArgument (profil ma ucet), Io.
    Status forgetServicePin();

    // ---- Uvolneni souboru (add-only) ----
    // Profil prestane zapisovat: soubory profilu se budou mazat (wipe). Zamek profilu zustava drzeny
    // (druhe otevreni = Busy); jeho soubor jde smazat i drzeny (na Windows sdileni pro mazani a
    // io::shredFile s POSIX semantikou). Potom kazdy zapis (setSetting, storeAccount, storeDeviceList, setAccountLost,
    // clearAccount, pinServiceKey, forgetServicePin) vrati InvalidArgument "the profile files were
    // released" a nic nezapise; cteni vraci posledni stav v pameti. Idempotentni. Vlakno: libovolne.
    void releaseFiles();
    bool filesReleased() const;

private:
    Profile();
    Status create();
    Status load();
    Status loadSettings();
    Status loadAccount();
    Status writeState();
    std::string file(const char* suffix) const;

    std::string                        directory_;
    bool                               created_ = false;
    std::unique_ptr<io::FileLock>      lock_;
    std::shared_ptr<crypto::DeviceKeys> external_keys_;
    std::string                         external_key_store_name_;
    std::unique_ptr<crypto::DeviceKeys> keys_;
    control::DeviceId                  device_id_{};
    std::string                        os_account_;
    std::string                        default_realm_;

    mutable std::mutex                 mutex_;          // vse niz
    bool                               files_released_ = false;
    std::unique_ptr<io::LayeredConfig> config_;
    RegistrationState                  state_ = RegistrationState::Unregistered;
    std::optional<control::ClientAccount> account_;
    std::string                        account_realm_;
    uint32_t                           highest_version_ = 0;
    std::optional<ServicePin>          pin_;
};

// Jmeno pocitace, ucet OS, pod kterym proces bezi, a verze OS ("Windows 10.0.26100",
// "Linux 6.12.0") - vychozi hodnoty noveho profilu a pole device_info. Nezname = "unknown".
// Vlakno: libovolne mimo RT.
std::string hostName();
std::string osAccountName();
std::string osVersion();
// Verze knihovny "hlavni.mensi.oprava" (device_info.ap_version a dotaz compat).
std::string libraryVersion();

}  // namespace ithaca::ap::profile
