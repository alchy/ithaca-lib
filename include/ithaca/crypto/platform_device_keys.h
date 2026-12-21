// @component crypto_platform
// @purpose   PlatformDeviceKeys: adapter portu DeviceKeys nad ulozistem klicu OS (Secure Enclave / Keychain, TPM / CNG, Linux Secret Service); na Linuxu bez trezoru softwarove klice v souboru profilu ("linux_file").
// @depends   core, crypto
// @thread    any
//
// Doplnek S19 bod 17 (nalez auditu C-07: klice zarizeni byly na desktopu softwarove soubory).
// Kde klice lezi (storeKind(), jmena = KeyStoreKind kanonu):
//   "macos_secure_enclave"  oba klice P-256 v Secure Enclave; vyzaduje podepsanou aplikaci s entitlementem
//                           (bez nej, napr. CLI nebo test, OS vrati -34018 a pouzije se Keychain)
//   "macos_keychain"        oba soukrome skalary jako jedna polozka Keychain; v pameti procesu jen po dobu
//                           zivota objektu (vynuluji se)
//   "windows_tpm"           neexportovatelne klice v TPM 2.0 (NCrypt Microsoft Platform Crypto Provider)
//   "windows_cng"           neexportovatelne klice v softwarovem KSP (NCrypt), kdyz TPM neni
//   "linux_keyring"         oba soukrome skalary jako jedna polozka Secret Service (D-Bus, napr. GNOME
//                           Keyring; libsecret pri prekladu); v pameti procesu jako u macos_keychain
//   "linux_file"            Linux bez trezoru (server bez grafiky, preklad bez libsecret): oba skalary
//                           v souboru <metadata_dir>/.ithaca_pdk_<id>.key, prava 0600, slozka 0700.
//                           SOFTWAROVE uloziste: chrani jen pred jinymi ucty, ne pred spravcem stroje.
//                           Zakladaji se jen tehdy, kdyz "linux_keyring" vrati Unsupported (trezor neni);
//                           duvod je ve fallbackReason(). Zamceny trezor je chyba, ne duvod pro soubor.
//   jine systemy            Unsupported (trvale uloziste OS neni; viz docs/api/crypto_platform.md)
// Mimo "linux_file" tato trida softwarove klice v souboru nevytvori; testy maji SoftwareDeviceKeys.
// Android (Keystore) a iOS: klice drzi aplikace a predava je pres ap_device_keys_callbacks (ap_c.h).
//
// V `metadata_dir` lezi jen znacka (verejne klice a druh uloziste, soubor jen pro uzivatele). Pravidla:
//   - znacka existuje   -> klice se jen otevrou; chybi-li v OS nebo nesedi-li, chyba (Device /
//                          VerificationFailed), NIKDY nova identita ani slabsi uloziste;
//   - znacka neexistuje, ale klic v OS ano -> Format (osirely klic; uklidi ho deleteKeys);
//   - nic neexistuje    -> nove klice (create_if_missing), znacka se zapise az po samotestu klicu.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/secret_bytes.h>

#include <memory>
#include <string>
#include <string_view>

namespace ithaca::crypto {

// Skutecne uloziste klicu zarizeni (pro stav a log aplikace; kniha nic neloguje):
//   Enclave  = macos_secure_enclave, Tpm = windows_tpm, Keychain = macos_keychain,
//   File     = windows_cng (softwarovy KSP, klice v souboru profilu Windows chranene DPAPI) a
//              linux_file (skalary v souboru profilu 0600),
//   Keyring  = linux_keyring (doplnek add/linux-keys; hodnota pridana na konec vyctu).
enum class DeviceKeyStorage { Enclave, Tpm, Keychain, File, Keyring };

// "enclave" | "tpm" | "keychain" | "file" | "keyring". Chybu nehlasi.
const char* deviceKeyStorageName(DeviceKeyStorage storage) noexcept;

class PlatformDeviceKeys final : public DeviceKeys {
public:
    struct Options {
        std::string service_name;            // jmeno sluzby v ulozisti OS, napr. "ithaca.device"
        std::string account_or_profile_id;   // rozlisi profily, napr. profileIdFromDirectory(slozka_profilu)
        std::string metadata_dir;            // slozka pro znacku; zalozi se jako soukroma (io::ensurePrivateDirectory)
        bool        create_if_missing = true;   // false: kdyz klice nejsou, NotFound
        bool        use_hardware = true;        // jen pri zakladani; false: rovnou macos_keychain / windows_cng. Existujici znacka se otevre v ulozisti, ktere uvadi.
        // Doplnek add/linux-keys: false = softwarove klice v souboru ("linux_file") se nepouziji. Bez
        // trezoru open() vrati Unsupported a nic nezalozi; existujici profil linux_file take Unsupported
        // (nic se nesmaze, prechod na trezor = deleteKeys + novy open). deleteKeys volbu ignoruje.
        bool        allow_software_file = true;
    };

    // Otevre klice podle znacky, nebo zalozi nove (pravidla vyse). Behem open drzi zamek
    // <metadata_dir>/.ithaca_pdk_<id>.lock, soubezne open tehoz profilu vrati Busy.
    // Chyba: InvalidArgument (prazdna volba), NotFound (klice nejsou a create_if_missing == false),
    // Busy, Device (uloziste OS selhalo nebo klic ke znacce chybi), VerificationFailed (klic v OS
    // nesedi ke znacce nebo znacka nema prava jen pro uzivatele), Format (poskozena znacka, osirely klic),
    // Unsupported (platforma bez uloziste), Io, Internal (selhani SHA-256, nahody nebo samotestu P-256).
    static Result<std::unique_ptr<PlatformDeviceKeys>> open(const Options& options);

    // Id profilu: 64 malych hex znaku SHA-256 absolutni normalizovane cesty slozky (ruzne profily
    // jednoho uzivatele se nepotkaji). Chyba: InvalidArgument (prazdna cesta).
    static Result<std::string> profileIdFromDirectory(std::string_view profile_dir);

    // Smaze klice z uloziste OS (vsechny druhy, ktere na platforme existuji) i znacku. Co neexistuje,
    // neni chyba. Vraci prvni chybu, ale zkusi smazat vse. Kdyz se nepodari smazat klice druhu, ktery
    // uvadi znacka, znacka zustane (dalsi volani chybu hlasi znovu). Druh, ktery proces nevidi
    // (bez entitlementu, bez TPM), je Unsupported jen kdyz ho uvadi znacka. Bere zamek profilu jako open().
    // Chyba: InvalidArgument, Busy, Unsupported, Device, Io.
    static Status deleteKeys(const Options& options);

    ~PlatformDeviceKeys() override;
    PlatformDeviceKeys(const PlatformDeviceKeys&)            = delete;
    PlatformDeviceKeys& operator=(const PlatformDeviceKeys&) = delete;

    // Port DeviceKeys. Po deleteStoredKeys() vraci sign a agree chybu Device.
    Result<P256Signature> sign(ByteView message) override;
    P256PublicKey         signingPublicKey() const override;
    Result<SecretBytes>   agree(ByteView peer_public_key) override;
    P256PublicKey         keyAgreementPublicKey() const override;
    Status                deleteStoredKeys() override;   // = deleteKeys(options) teto instance

    // Druh uloziste (jmena vyse). Chybu nehlasi.
    std::string storeKind() const;
    // true: klice vznikly v tomto open(). Chybu nehlasi.
    bool created() const;
    // Skutecne uloziste (podle storeKind()). Chybu nehlasi.
    DeviceKeyStorage storage() const;
    // Proc klice nejsou v cipu, kdyz open() pri zalozeni presel na zalozni uloziste (Keychain, File):
    // texty chyb cipu (napr. -34018 bez entitlementu, errSecParam) nebo "use_hardware=false"; na Linuxu
    // proc ne trezor (napr. "linux_keyring: Secret Service unavailable (no D-Bus session bus)"). Prazdne =
    // bez zalozni cesty nebo klice jen otevrene podle znacky. Bez tajemstvi. Chybu nehlasi.
    std::string fallbackReason() const;

private:
    struct Impl;
    explicit PlatformDeviceKeys(std::unique_ptr<Impl> impl) noexcept;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ithaca::crypto
