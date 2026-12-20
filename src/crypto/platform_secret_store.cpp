// @component crypto
// @purpose   Implementace PlatformSecretStore nad macOS Keychain, Windows DPAPI a Linux kernel user keyringem.
// @depends   -
// @thread    any
#include <ithaca/crypto/platform_secret_store.h>

#include "platform_store_internal.h"

#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/random.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>

#  include <wincrypt.h>
#endif

namespace ithaca::crypto {

namespace {

constexpr std::string_view kSlotDomain = "ithaca-platform-secret-store/v1";

#if defined(_WIN32) || defined(__linux__)
constexpr std::array<uint8_t, 8> kEnvelopeMagic = {'I', 'T', 'H', 'P', 'S', 'S', 'V', '1'};
#endif

Status validateNames(std::string_view service, std::string_view account, std::string_view metadata_dir,
                     bool require_dir) {
    if (service.empty()) {
        return makeError(ErrorCode::InvalidArgument, "PlatformSecretStore: service must not be empty");
    }
    if (account.empty()) {
        return makeError(ErrorCode::InvalidArgument, "PlatformSecretStore: account must not be empty");
    }
    if (require_dir && metadata_dir.empty()) {
        return makeError(ErrorCode::InvalidArgument, "PlatformSecretStore: metadata_dir must not be empty");
    }
    return okStatus();
}

Result<std::filesystem::path> envelopePathFor(std::string_view service,
                                              std::string_view account,
                                              std::string_view metadata_dir,
                                              std::string*     full_slot_hex = nullptr) {
    Result<std::string> slot = detail::computeSlotIdHex(kSlotDomain, service, account);
    if (!slot.ok()) return slot.error();
    if (full_slot_hex != nullptr) *full_slot_hex = slot.value();
    const std::string filename = ".ithaca_pss_" + slot.value().substr(0, 32) + ".bin";
    return detail::fsPathFromUtf8(metadata_dir) / detail::fsPathFromUtf8(filename);
}

#if defined(_WIN32)

std::vector<uint8_t> buildDpapiEntropy(std::string_view service, std::string_view account) {
    constexpr std::string_view kPrefix = "ithaca-dpapi-secret/v1";
    std::vector<uint8_t> entropy;
    entropy.reserve(kPrefix.size() + 1 + service.size() + 1 + account.size());
    entropy.insert(entropy.end(), kPrefix.begin(), kPrefix.end());
    entropy.push_back(0);
    entropy.insert(entropy.end(), service.begin(), service.end());
    entropy.push_back(0);
    entropy.insert(entropy.end(), account.begin(), account.end());
    return entropy;
}

#elif defined(__linux__)

std::vector<uint8_t> buildLinuxAad(std::string_view service, std::string_view account) {
    constexpr std::string_view kPrefix = "ithaca-pss-envelope/v1";
    std::vector<uint8_t> aad;
    aad.reserve(kPrefix.size() + 1 + service.size() + 1 + account.size());
    aad.insert(aad.end(), kPrefix.begin(), kPrefix.end());
    aad.push_back(0);
    aad.insert(aad.end(), service.begin(), service.end());
    aad.push_back(0);
    aad.insert(aad.end(), account.begin(), account.end());
    return aad;
}

std::string linuxKeyringDesc(const std::string& slot_hex) {
    return "ithaca.pss.kek.v1:" + slot_hex;
}

#endif

}  // namespace

std::string PlatformSecretStore::backendName() {
#if defined(__APPLE__)
    return "macos_keychain";
#elif defined(_WIN32)
    return "windows_dpapi";
#elif defined(__linux__)
    return "linux_keyring";
#else
    return "unsupported";
#endif
}

Result<SecretBytes> PlatformSecretStore::loadOrCreateSecret(std::string_view service,
                                                            std::string_view account,
                                                            std::string_view metadata_dir,
                                                            size_t           size_bytes) {
    if (size_bytes == 0 || size_bytes > kMaxPlatformSecretSize) {
        return makeError(ErrorCode::InvalidArgument,
                         "PlatformSecretStore::loadOrCreateSecret: size_bytes out of range");
    }
    Result<SecretBytes> existing = loadSecret(service, account, metadata_dir);
    if (existing.ok()) {
        if (existing.value().size() != size_bytes) {
            return makeError(ErrorCode::Format,
                             "PlatformSecretStore::loadOrCreateSecret: stored secret size mismatch");
        }
        return existing;
    }
    if (existing.error().code != ErrorCode::NotFound) {
        return existing.error();
    }

    Result<SecretBytes> fresh = randomSecret(size_bytes);
    if (!fresh.ok()) return fresh.error();
    const Status stored = storeSecret(service, account, metadata_dir, fresh.value().view());
    if (!stored.ok()) return stored;
    return fresh;
}

Status PlatformSecretStore::storeSecret(std::string_view service,
                                        std::string_view account,
                                        std::string_view metadata_dir,
                                        ByteView         secret) {
    if (secret.empty() || secret.size() > kMaxPlatformSecretSize) {
        return makeError(ErrorCode::InvalidArgument,
                         "PlatformSecretStore::storeSecret: secret size must be 1..4096 bytes");
    }

#if defined(__APPLE__)
    if (const Status names = validateNames(service, account, metadata_dir, false); !names.ok()) {
        return names;
    }
    return detail::macosKeychainStoreGenericPassword(service, account, secret);

#elif defined(_WIN32)
    if (const Status names = validateNames(service, account, metadata_dir, true); !names.ok()) {
        return names;
    }
    Result<std::filesystem::path> path = envelopePathFor(service, account, metadata_dir);
    if (!path.ok()) return path.error();

    std::vector<uint8_t> entropy = buildDpapiEntropy(service, account);
    DATA_BLOB in_blob{static_cast<DWORD>(secret.size()), const_cast<BYTE*>(secret.data())};
    DATA_BLOB entropy_blob{static_cast<DWORD>(entropy.size()), entropy.data()};
    DATA_BLOB out_blob{};
    if (!CryptProtectData(&in_blob, L"ithaca-secret", &entropy_blob, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &out_blob)) {
        return makeError(ErrorCode::Device,
                         "windows_dpapi: CryptProtectData failed (Windows error " +
                             std::to_string(GetLastError()) + ")");
    }

    std::vector<uint8_t> envelope;
    envelope.reserve(kEnvelopeMagic.size() + out_blob.cbData);
    envelope.insert(envelope.end(), kEnvelopeMagic.begin(), kEnvelopeMagic.end());
    envelope.insert(envelope.end(), out_blob.pbData, out_blob.pbData + out_blob.cbData);
    secureZero(out_blob.pbData, out_blob.cbData);
    LocalFree(out_blob.pbData);

    return detail::writePrivateEnvelopeAtomic(path.value(), envelope);

#elif defined(__linux__)
    if (const Status names = validateNames(service, account, metadata_dir, true); !names.ok()) {
        return names;
    }
    std::string slot_hex;
    Result<std::filesystem::path> path = envelopePathFor(service, account, metadata_dir, &slot_hex);
    if (!path.ok()) return path.error();

    const std::string desc = linuxKeyringDesc(slot_hex);
    Result<SecretBytes> kek = detail::linuxKeyringLoadUserKey(desc);
    if (!kek.ok()) {
        if (kek.error().code != ErrorCode::NotFound) return kek.error();
        Result<SecretBytes> fresh_kek = randomSecret(kAeadKeySize);
        if (!fresh_kek.ok()) return fresh_kek.error();
        const Status added = detail::linuxKeyringStoreUserKey(desc, fresh_kek.value().view());
        if (!added.ok()) return added;
        kek = std::move(fresh_kek);
    } else if (kek.value().size() != kAeadKeySize) {
        return makeError(ErrorCode::Format, "linux_keyring: stored KEK has invalid length");
    }

    std::array<uint8_t, kAeadNonceSize> nonce{};
    if (const Status st = randomBytes(nonce); !st.ok()) return st;
    const std::vector<uint8_t> aad = buildLinuxAad(service, account);
    Result<std::vector<uint8_t>> sealed =
        aeadSeal(AeadAlgorithm::Aes256Gcm, kek.value().view(), nonce, aad, secret);
    if (!sealed.ok()) return sealed.error();

    std::vector<uint8_t> envelope;
    envelope.reserve(kEnvelopeMagic.size() + nonce.size() + sealed.value().size());
    envelope.insert(envelope.end(), kEnvelopeMagic.begin(), kEnvelopeMagic.end());
    envelope.insert(envelope.end(), nonce.begin(), nonce.end());
    envelope.insert(envelope.end(), sealed.value().begin(), sealed.value().end());

    return detail::writePrivateEnvelopeAtomic(path.value(), envelope);

#else
    (void)service;
    (void)account;
    (void)metadata_dir;
    return makeError(ErrorCode::Unsupported, "PlatformSecretStore: unsupported operating system");
#endif
}

Result<SecretBytes> PlatformSecretStore::loadSecret(std::string_view service,
                                                    std::string_view account,
                                                    std::string_view metadata_dir) {
#if defined(__APPLE__)
    if (const Status names = validateNames(service, account, metadata_dir, false); !names.ok()) {
        return names;
    }
    return detail::macosKeychainLoadGenericPassword(service, account);

#elif defined(_WIN32)
    if (const Status names = validateNames(service, account, metadata_dir, true); !names.ok()) {
        return names;
    }
    Result<std::filesystem::path> path = envelopePathFor(service, account, metadata_dir);
    if (!path.ok()) return path.error();

    Result<std::vector<uint8_t>> raw = detail::readPrivateEnvelopeChecked(path.value());
    if (!raw.ok()) return raw.error();
    const std::vector<uint8_t>& bytes = raw.value();
    if (bytes.size() <= kEnvelopeMagic.size() ||
        !std::equal(kEnvelopeMagic.begin(), kEnvelopeMagic.end(), bytes.begin())) {
        return makeError(ErrorCode::Format, "windows_dpapi: invalid secret envelope header");
    }

    std::vector<uint8_t> entropy = buildDpapiEntropy(service, account);
    DATA_BLOB in_blob{static_cast<DWORD>(bytes.size() - kEnvelopeMagic.size()),
                      const_cast<BYTE*>(bytes.data() + kEnvelopeMagic.size())};
    DATA_BLOB entropy_blob{static_cast<DWORD>(entropy.size()), entropy.data()};
    DATA_BLOB out_blob{};
    if (!CryptUnprotectData(&in_blob, nullptr, &entropy_blob, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &out_blob)) {
        return makeError(ErrorCode::VerificationFailed,
                         "windows_dpapi: CryptUnprotectData failed (Windows error " +
                             std::to_string(GetLastError()) + ")");
    }
    if (out_blob.cbData == 0 || out_blob.cbData > kMaxPlatformSecretSize) {
        if (out_blob.pbData != nullptr) {
            secureZero(out_blob.pbData, out_blob.cbData);
            LocalFree(out_blob.pbData);
        }
        return makeError(ErrorCode::Format, "windows_dpapi: unprotected secret has invalid length");
    }
    SecretBytes secret(ByteView(out_blob.pbData, out_blob.cbData));
    secureZero(out_blob.pbData, out_blob.cbData);
    LocalFree(out_blob.pbData);
    return secret;

#elif defined(__linux__)
    if (const Status names = validateNames(service, account, metadata_dir, true); !names.ok()) {
        return names;
    }
    std::string slot_hex;
    Result<std::filesystem::path> path = envelopePathFor(service, account, metadata_dir, &slot_hex);
    if (!path.ok()) return path.error();

    Result<std::vector<uint8_t>> raw = detail::readPrivateEnvelopeChecked(path.value());
    if (!raw.ok()) return raw.error();
    const std::vector<uint8_t>& bytes = raw.value();
    if (bytes.size() < kEnvelopeMagic.size() + kAeadNonceSize + kAeadTagSize + 1 ||
        !std::equal(kEnvelopeMagic.begin(), kEnvelopeMagic.end(), bytes.begin())) {
        return makeError(ErrorCode::Format, "linux_keyring: invalid secret envelope format");
    }

    Result<SecretBytes> kek = detail::linuxKeyringLoadUserKey(linuxKeyringDesc(slot_hex));
    if (!kek.ok()) {
        // Obalka na disku existuje: chybejici KEK v jadernem keyringu NENI NotFound, ale fail-closed Device!
        if (kek.error().code == ErrorCode::NotFound) {
            return makeError(ErrorCode::Device,
                             "linux_keyring: KEK missing from user keyring while encrypted secret envelope exists");
        }
        return kek.error();
    }
    if (kek.value().size() != kAeadKeySize) {
        return makeError(ErrorCode::Format, "linux_keyring: KEK in user keyring has invalid length");
    }

    const ByteView nonce(bytes.data() + kEnvelopeMagic.size(), kAeadNonceSize);
    const ByteView ct(bytes.data() + kEnvelopeMagic.size() + kAeadNonceSize,
                      bytes.size() - kEnvelopeMagic.size() - kAeadNonceSize);
    const std::vector<uint8_t> aad = buildLinuxAad(service, account);
    return aeadOpen(AeadAlgorithm::Aes256Gcm, kek.value().view(), nonce, aad, ct);

#else
    (void)service;
    (void)account;
    (void)metadata_dir;
    return makeError(ErrorCode::Unsupported, "PlatformSecretStore: unsupported operating system");
#endif
}

Status PlatformSecretStore::deleteSecret(std::string_view service,
                                         std::string_view account,
                                         std::string_view metadata_dir) {
#if defined(__APPLE__)
    if (const Status names = validateNames(service, account, metadata_dir, false); !names.ok()) {
        return names;
    }
    const Status kc = detail::macosKeychainDeleteGenericPassword(service, account);
    if (!metadata_dir.empty()) {
        Result<std::filesystem::path> path = envelopePathFor(service, account, metadata_dir);
        if (path.ok()) (void)detail::scrubAndRemoveFile(path.value());
    }
    return kc;

#elif defined(_WIN32)
    if (const Status names = validateNames(service, account, metadata_dir, true); !names.ok()) {
        return names;
    }
    Result<std::filesystem::path> path = envelopePathFor(service, account, metadata_dir);
    if (!path.ok()) return path.error();
    return detail::scrubAndRemoveFile(path.value());

#elif defined(__linux__)
    if (const Status names = validateNames(service, account, metadata_dir, true); !names.ok()) {
        return names;
    }
    std::string slot_hex;
    Result<std::filesystem::path> path = envelopePathFor(service, account, metadata_dir, &slot_hex);
    if (!path.ok()) return path.error();
    const Status kr = detail::linuxKeyringDeleteUserKey(linuxKeyringDesc(slot_hex));
    const Status rm = detail::scrubAndRemoveFile(path.value());
    if (!kr.ok()) return kr;
    return rm;

#else
    (void)service;
    (void)account;
    (void)metadata_dir;
    return makeError(ErrorCode::Unsupported, "PlatformSecretStore: unsupported operating system");
#endif
}

}  // namespace ithaca::crypto
