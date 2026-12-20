// @component crypto
// @purpose   PlatformSecretStore: uloziste tajemstvi operacniho systemu (macOS Keychain, Windows DPAPI, Linux kernel keyring).
// @depends   core
// @thread    any
//
// Bezpecne ulozeni kratkych tajemstvi (napr. 32B master klic lokalni databaze AeadVfs nebo KEK pro
// TOTP VaultKeyPort) bez jedineho bajtu tajemstvi v otevrenem tvaru na disku:
//   macOS:    polozka v Keychain (kSecClassGenericPassword, AfterFirstUnlockThisDeviceOnly),
//   Windows: obalka DPAPI (CryptProtectData / CryptUnprotectData, CRYPTPROTECT_UI_FORBIDDEN +
//            entropie service+account) zapsana atomicky s uzivatelskym DACL v `metadata_dir`,
//   Linux:   nahodny 32B KEK v jadernem user keyringu (@u, KEY_SPEC_USER_KEYRING) + obalka
//            AES-256-GCM s vazbou AAD zapsana atomicky (0600) v `metadata_dir`.
//
// Vsechna selhani (zamceny Keychain, poskozena obalka, chybejici KEK pri existujici obalce,
// nesoulad delky) jsou fail-closed: loadOrCreateSecret vytvori nove tajemstvi VYHRADNE tehdy,
// kdyz zadne tajemstvi jeste neexistuje (ErrorCode::NotFound).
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
    PlatformSecretStore() noexcept = default;

    // Nacte existujici tajemstvi o delce `size_bytes`, nebo pri NotFound vygeneruje a ulozi nove.
    // Pri jakekoli jine chybe (Device, VerificationFailed, Format, Io) selze fail-closed a
    // existujici tajemstvi nikdy neprepise.
    static Result<SecretBytes> loadOrCreateSecret(std::string_view service,
                                                  std::string_view account,
                                                  std::string_view metadata_dir,
                                                  size_t           size_bytes = kDefaultPlatformSecretSize);

    // Ulozi nebo atomicky aktualizuje tajemstvi v ulozisti OS.
    // Chyba: InvalidArgument (prazdne jmeno nebo tajemstvi mimo 1..kMaxPlatformSecretSize),
    // Unsupported (blokovany keyring), Device, Io, Internal.
    static Status storeSecret(std::string_view service,
                              std::string_view account,
                              std::string_view metadata_dir,
                              ByteView         secret);

    // Nacte ulozene tajemstvi.
    // Chyba: NotFound (neexistuje), VerificationFailed (porusena integrita nebo opravneni obalky),
    // Format, Unsupported, Device, InvalidArgument, Io, Internal.
    static Result<SecretBytes> loadSecret(std::string_view service,
                                          std::string_view account,
                                          std::string_view metadata_dir);

    // Trvale smaze tajemstvi z uloziste OS i obalku v `metadata_dir` (idempotentni pri NotFound).
    static Status deleteSecret(std::string_view service,
                               std::string_view account,
                               std::string_view metadata_dir);

    // Jmeno backendu aktualni platformy: "macos_keychain", "windows_dpapi" nebo "linux_keyring".
    static std::string backendName();
};

}  // namespace ithaca::crypto
