// @component crypto_platform
// @purpose   Vnitrni port uloziste OS pro PlatformSecretStore a PlatformDeviceKeys; adaptery os_store_macos / os_store_windows / os_store_none.
// @depends   core, crypto
// @thread    any
//
// Spolecna logika (pravidla fail-closed, znacka, samotest) je v secret_store.cpp a device_keys.cpp;
// adapter jen vola API systemu a vraci chyby jako hodnoty. Prave jeden adapter se prelozi (CMake).
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/secret_bytes.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::crypto::platform {

// SHA-256(domain 0 service 0 account) jako 64 malych hex znaku: jmeno slotu v ulozisti OS i souboru.
// Bajt 0 ve service nebo account = InvalidArgument (jinak by se dvojice mohly potkat).
// (Vlastni hex: ap_codec je ve vyssi vrstve, core hex nema.) Implementace: secret_store.cpp.
Result<std::string> slotHex(std::string_view domain, std::string_view service, std::string_view account);

// Precte maly soubor, ktery smi cist jen uzivatel procesu. NotFound = neni; VerificationFailed = ma
// volnejsi prava; Format = vetsi nez max_bytes; Io. Implementace: os_store_common.cpp.
// Cte pres io::readPrivateFile; vlastni je jen mapovani volnych prav na VerificationFailed.
Result<std::vector<uint8_t>> readPrivateSmallFile(const std::string& path, size_t max_bytes);

// Vysledek otevreni obou klicu paru v cipu: oba ok -> ok; oba NotFound -> NotFound; jen jeden NotFound
// a druhy ok -> Format (pulka paru); jinak jina chyba (Device, Unsupported). Adaptery ho pouzivaji
// v openNative, test ho overuje bez cipu. Implementace: os_store_common.cpp.
Status classifyPairPresence(const Status& sign, const Status& agree, std::string_view kind);

// ---- Tajemstvi ----------------------------------------------------------------------------------

struct SecretSlot {
    std::string service;
    std::string account;
    std::string metadata_dir;   // Windows: slozka obalky; macOS: nepouzita
    std::string slot_hex;       // SHA-256(domena, service, account) hex - jmeno souboru obalky
};

const char* secretBackendName() noexcept;
// Ulozi tajemstvi a existujici prepise.
Status storeSecret(const SecretSlot& slot, ByteView secret);
// Ulozi tajemstvi jen tehdy, kdyz zadne neexistuje: true = ulozeno, false = uz existovalo (nic nezmeneno).
Result<bool> storeSecretIfAbsent(const SecretSlot& slot, ByteView secret);
// NotFound = neexistuje.
Result<SecretBytes> loadSecret(const SecretSlot& slot);
// Neexistujici tajemstvi neni chyba.
Status deleteSecret(const SecretSlot& slot);

// ---- Klice v cipu (Secure Enclave, TPM, softwarovy KSP) ------------------------------------------

// Par klicu, ktery podepisuje a dohaduje uloziste OS; soukromy klic proces nevidi.
class NativeKeyPair {
public:
    virtual ~NativeKeyPair() = default;
    virtual Result<P256Signature> sign(ByteView message) = 0;
    virtual Result<SecretBytes>   agree(const P256PublicKey& peer) = 0;
    virtual P256PublicKey         signingPublicKey() const = 0;
    virtual P256PublicKey         agreementPublicKey() const = 0;
};

// Druhy klicu v cipu teto platformy v poradi pokusu: macOS {"macos_secure_enclave"}, Windows
// {"windows_tpm", "windows_cng"}, jinde prazdne. `hardware` = true u druhu, ktery je cip
// (preskoci se pri PlatformDeviceKeys::Options::use_hardware == false).
struct NativeKind {
    const char* name;
    bool        hardware;
};
std::vector<NativeKind> nativeKinds();

// Druh, kde soukrome skalary drzi uloziste tajemstvi OS (macOS "macos_keychain"); nullptr = neni.
const char* secretHeldKind() noexcept;

// Otevre ulozeny par. NotFound = neni ani jeden klic; Format = jen pulka paru; Unsupported = druh na tomto stroji nejde (napr. bez entitlementu).
Result<std::unique_ptr<NativeKeyPair>> openNative(std::string_view kind, std::string_view slot_hex);
// Zalozi novy par. Unsupported = druh na tomto stroji nejde (zkusi se dalsi).
Result<std::unique_ptr<NativeKeyPair>> createNative(std::string_view kind, std::string_view slot_hex);
// Smaze par; neexistujici par neni chyba. Druh, ktery tento proces nevidi (bez entitlementu, bez TPM),
// vrati Unsupported - zda to vadi, rozhoduje PlatformDeviceKeys::deleteKeys podle znacky.
Status deleteNative(std::string_view kind, std::string_view slot_hex);

// ---- Doplnek add/linux-keys: klice druhu, ktery potrebuje slozku profilu ---------------------------
// Totez co openNative / createNative / deleteNative, navic se slozkou profilu (metadata_dir), kam druh
// smi ukladat sve soubory (Linux "linux_file": skalary v souboru profilu). PlatformDeviceKeys vola jen
// tyto varianty. macOS, Windows a os_store_none slozku nepotrebuji a jen preposilaji na funkce vyse.
Result<std::unique_ptr<NativeKeyPair>> openNativeAt(std::string_view kind, std::string_view slot_hex,
                                                    std::string_view metadata_dir);
Result<std::unique_ptr<NativeKeyPair>> createNativeAt(std::string_view kind, std::string_view slot_hex,
                                                      std::string_view metadata_dir);
Status deleteNativeAt(std::string_view kind, std::string_view slot_hex, std::string_view metadata_dir);

}  // namespace ithaca::crypto::platform
