// @component crypto
// @purpose   Vnitrni pomocnici ulozist platformy: atomicke soubory 0600/ACL, macOS Keychain a Linux user keyring.
// @depends   core
// @thread    any
#pragma once

#include <ithaca/core/result.h>
#include <ithaca/crypto/secret_bytes.h>

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::crypto::detail {

std::filesystem::path fsPathFromUtf8(std::string_view utf8);
std::string           utf8FromFsPath(const std::filesystem::path& path);
std::string           toHexLower(ByteView bytes);

// SHA-256(domain || '\0' || service || '\0' || account) jako 64 malych hex znaku.
Result<std::string> computeSlotIdHex(std::string_view domain,
                                     std::string_view service,
                                     std::string_view account);

// Atomicky zapise `data` do `target` s opravnenimi jen pro aktualniho uzivatele (POSIX 0600,
// Windows chraneny DACL). Predem vytvori rodicovskou slozku, pokud neexistuje.
Status writePrivateEnvelopeAtomic(const std::filesystem::path& target, ByteView data);

// Nacte privatni obalku z `target`. Chyba: NotFound (soubor neexistuje), VerificationFailed
// (soubor je symlink nebo ma priliz volna opravneni), Format (soubor presahuje max_bytes), Io.
Result<std::vector<uint8_t>> readPrivateEnvelopeChecked(const std::filesystem::path& target,
                                                        size_t                       max_bytes = 65536);

// Prepise obsah nulami (best-effort) a smaze soubor; neexistujici soubor = okStatus().
Status scrubAndRemoveFile(const std::filesystem::path& target);

#if defined(__APPLE__)
Status              macosKeychainStoreGenericPassword(std::string_view service,
                                                      std::string_view account,
                                                      ByteView         secret);
Result<SecretBytes> macosKeychainLoadGenericPassword(std::string_view service,
                                                     std::string_view account);
Status              macosKeychainDeleteGenericPassword(std::string_view service,
                                                       std::string_view account);
#endif

#if defined(__linux__)
Status              linuxKeyringStoreUserKey(std::string_view description, ByteView secret);
Result<SecretBytes> linuxKeyringLoadUserKey(std::string_view description);
Status              linuxKeyringDeleteUserKey(std::string_view description);
#endif

}  // namespace ithaca::crypto::detail
