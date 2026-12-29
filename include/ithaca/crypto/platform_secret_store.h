// @component crypto_platform
// @purpose   PlatformSecretStore: kratke tajemstvi (napr. 32B klic lokalni databaze) v ulozisti operacniho systemu, bez bajtu tajemstvi v otevrenem tvaru na disku.
// @depends   core, crypto
// @thread    any
//
// Doplnek S19 bod 18. Kde tajemstvi lezi (backendName()):
//   macOS    "macos_keychain"  polozka Keychain (kSecClassGenericPassword, AfterFirstUnlockThisDeviceOnly);
//                              `metadata_dir` se nepouziva, ale kvuli prenositelnosti musi byt neprazdna
//   Windows  "windows_dpapi"   obalka DPAPI (CryptProtectData, entropie = jmeno sluzby a uctu) v souboru
//                              <metadata_dir>/.ithaca_pss_<32 hex>.bin s ACL jen pro uzivatele
//   Linux    "linux_keyring"   systemovy trezor Secret Service (libsecret-1), kdyz je dostupny;
//                              jinak "linux_file" v <metadata_dir>/.ithaca_pss_<32 hex>.bin s pravy 0600
//   jinde    "unsupported"     kazda operace vraci Unsupported
//
// Tajemstvi identifikuje dvojice (service, account). Selhani se nikdy neresi novym tajemstvim:
// loadOrCreateSecret vytvori nove VYHRADNE tehdy, kdyz zadne neexistuje (NotFound); zamceny Keychain,
// poskozena obalka nebo cizi prava vraci chybu a ulozene tajemstvi zustane netknute.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <string>
#include <string_view>

namespace ithaca::crypto {

inline constexpr size_t kDefaultPlatformSecretSize = 32;
inline constexpr size_t kMaxPlatformSecretSize     = 4096;

class PlatformSecretStore {
public:
    PlatformSecretStore() = delete;   // jen staticke funkce

    // Nacte tajemstvi; kdyz neexistuje, vygeneruje nahodne o delce `size_bytes` a ulozi ho.
    // Soubezne volani z vice vlaken nebo procesu vrati vsem stejne tajemstvi (zapis "jen kdyz chybi").
    // Chyba: InvalidArgument (prazdne jmeno, metadata_dir nebo size_bytes mimo 1..kMaxPlatformSecretSize),
    // Format (ulozene tajemstvi ma jinou delku nez size_bytes), dale chyby loadSecret / storeSecret.
    static Result<SecretBytes> loadOrCreateSecret(std::string_view service, std::string_view account,
                                                  std::string_view metadata_dir,
                                                  size_t           size_bytes = kDefaultPlatformSecretSize);

    // Ulozi tajemstvi; existujici pod stejnym jmenem prepise (atomicky).
    // Chyba: InvalidArgument (prazdne jmeno, metadata_dir nebo tajemstvi mimo 1..kMaxPlatformSecretSize),
    // Unsupported (platforma), Device (uloziste OS operaci odmitlo, napr. zamceny Keychain), Io (soubor obalky).
    static Status storeSecret(std::string_view service, std::string_view account, std::string_view metadata_dir,
                              ByteView secret);

    // Nacte ulozene tajemstvi.
    // Chyba: NotFound (neni ulozeno), VerificationFailed (obalka nejde rozsifrovat nebo nema prava jen pro
    // uzivatele), Format (poskozena obalka), Unsupported, Device, InvalidArgument, Io.
    static Result<SecretBytes> loadSecret(std::string_view service, std::string_view account,
                                          std::string_view metadata_dir);

    // Smaze tajemstvi z uloziste OS i obalku na disku. Neexistujici tajemstvi neni chyba.
    // Linux: chybi-li obalka v metadata_dir, nedostupny (zamceny) Secret Service = Device - bez obalky nejde
    // poznat, zda v nem tajemstvi bylo; Secret Service, ktery na systemu neni, = ok.
    // Chyba: InvalidArgument, Unsupported, Device, Io.
    static Status deleteSecret(std::string_view service, std::string_view account, std::string_view metadata_dir);

    // "macos_keychain", "windows_dpapi", "linux_keyring", "linux_file" nebo "unsupported". Chybu nehlasi.
    static const char* backendName() noexcept;
};

}  // namespace ithaca::crypto
