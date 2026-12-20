// @component crypto
// @purpose   PlatformDeviceKeys: hardwarove / OS uloziste klicu zarizeni P-256 (Secure Enclave / Keychain, TPM / CNG, Linux keyring).
// @depends   core
// @thread    any
//
// Cross-platformni produkcni implementace portu DeviceKeys pro desktop (C-07):
//   macOS:    Secure Enclave ("macos_secure_enclave", vyzaduje provisioning entitlement), pri -34018
//             nebo chybejicim SE jen pri PRVNIM vytvoreni 256bitovy KEK v macOS Keychain
//             ("macos_keychain") + atomicka AEAD obalka AES-256-GCM (0600) s vazbou AAD,
//   Windows:  NCrypt TPM 2.0 MS_PLATFORM_CRYPTO_PROVIDER ("windows_tpm"), pri nedostupnem TPM jen
//             pri PRVNIM vytvoreni neexportovatelny MS_KEY_STORAGE_PROVIDER ("windows_cng"),
//   Linux:    256bitovy KEK v jadernem user keyringu @u (KEY_SPEC_USER_KEYRING, prime syscally
//             SYS_add_key / SYS_keyctl bez externich knihoven; "linux_keyring") + AEAD obalka 0600,
//   fallback: "software" POUZE pokud allow_software_fallback == true (vychozi je false = fail-closed!).
//
// Invarianty bezpecnosti:
//   - Zadne soukrome skalary P-256 se na zadne platforme nepisou v otevrenem tvaru na disk.
//   - Jakmile v `metadata_dir` existuje znacka/obalka klicu (nebo v OS ulozisti existuje klic bez
//     metadat), selhani otevreni OS uloziste (zamceny Keychain, prechodna chyba TPM, chybejici KEK,
//     porusena znacka AEAD) VZDY selze fail-closed a NIKDY mlcky nevygeneruje novou identitu ani
//     neprejde na slabsi uloziste.
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/secret_bytes.h>

#include <memory>
#include <string>
#include <string_view>

namespace ithaca::crypto {

class PlatformDeviceKeys final : public DeviceKeys {
public:
    struct Options {
        std::string service_name;                      // napr. "ithaca.device" nebo identifikator sluzby
        std::string account_or_profile_id;             // napr. profileIdFromDirectory(profile_dir)
        std::string metadata_dir;                      // slozka profilu pro verejna metadata / obalku
        bool        create_if_missing = true;          // false = chybejici klice vrati NotFound
        bool        allow_software_fallback = false;   // vychozi false = fail-closed v produkci!
        bool        use_secure_enclave = true;         // macOS: zkusit Secure Enclave pred Keychain KEK
    };

    // Otevre existujici klice zarizeni (podle znacky v `metadata_dir` fail-closed), nebo pri
    // neexistenci a `create_if_missing == true` vytvori novou dvojici klicu P-256.
    // Chyba: InvalidArgument, NotFound, VerificationFailed, Format, Unsupported, Device, Io, Internal.
    static Result<std::unique_ptr<PlatformDeviceKeys>> open(const Options& options);

    // Odvodi stabilni identifikator profilu (64 malych hex znaku SHA-256 kanonicke cesty slozky),
    // aby vice profilu jednoho uzivatele na jednom stroji nikdy nekolidovalo.
    static Result<std::string> profileIdFromDirectory(std::string_view profile_dir);

    // Trvale smaze klice pro zadane volby z OS uloziste (Keychain / Secure Enclave / NCrypt /
    // Linux keyring) i soubory metadat/obalky v `metadata_dir` (idempotentni).
    static Status deleteKeys(const Options& options);

    ~PlatformDeviceKeys() override;
    PlatformDeviceKeys(const PlatformDeviceKeys&) = delete;
    PlatformDeviceKeys& operator=(const PlatformDeviceKeys&) = delete;

    Result<P256Signature> sign(ByteView message) override;
    P256PublicKey         signingPublicKey() const override;
    Result<SecretBytes>   agree(ByteView peer_public_key) override;
    P256PublicKey         keyAgreementPublicKey() const override;
    Status                deleteStoredKeys() override { return deleteKeys(); }

    // Druh aktivniho uloziste: "macos_secure_enclave", "macos_keychain",
    // "windows_tpm", "windows_cng", "linux_keyring" nebo "software".
    std::string storeKind() const;

    // true, pokud byly klice vytvoreny pri tomto volani open().
    bool created() const noexcept;

    // Trvale smaze klice z OS uloziste i zabalenou obalku na disku a zneplatni tuto instanci.
    Status deleteKeys();

private:
    struct Impl;
    explicit PlatformDeviceKeys(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> impl_;
};

}  // namespace ithaca::crypto
