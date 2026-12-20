// @component crypto_platform
// @purpose   PlatformSecretStore: kontrola vstupu, jmeno slotu a pravidlo "nove tajemstvi jen kdyz zadne neni" nad adapterem uloziste OS.
// @depends   core, util, io, crypto
// @thread    any
//
// Prevzato z WIP (audit-fixes, src/crypto/platform_secret_store.cpp) a upraveno: OS cast je v adapterech
// os_store_*.cpp, loadOrCreateSecret uz neprepisuje tajemstvi zapsane soubezne jinym procesem.
#include <ithaca/crypto/platform_secret_store.h>

#include "os_store.h"

#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/random.h>
#include <ithaca/io/private_file.h>
#include <ithaca/util/utf8_path.h>

#include <fstream>

#include <string>
#include <vector>

namespace ithaca::crypto {

namespace platform {

Result<std::string> slotHex(std::string_view domain, std::string_view service, std::string_view account) {
    std::vector<uint8_t> material;
    material.reserve(domain.size() + service.size() + account.size() + 2);
    material.insert(material.end(), domain.begin(), domain.end());
    material.push_back(0);
    material.insert(material.end(), service.begin(), service.end());
    material.push_back(0);
    material.insert(material.end(), account.begin(), account.end());
    const Result<Sha256Digest> digest = sha256(material);
    if (!digest.ok()) return digest.error();
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(digest.value().size() * 2);
    for (const uint8_t byte : digest.value()) {
        out.push_back(kDigits[byte >> 4]);
        out.push_back(kDigits[byte & 0x0F]);
    }
    return out;
}

Result<std::vector<uint8_t>> readPrivateSmallFile(const std::string& path, size_t max_bytes) {
    const Result<bool> is_private = io::isPrivateFile(path);
    if (!is_private.ok()) return is_private.error();
    if (!is_private.value()) return makeError(ErrorCode::VerificationFailed, "file is not private to the user: " + path);
    std::ifstream in(util::u8path(path), std::ios::binary);
    if (!in) return makeError(ErrorCode::Io, "cannot open " + path);
    std::vector<uint8_t> bytes;
    char                 chunk[4096];
    while (in.read(chunk, sizeof(chunk)) || in.gcount() > 0) {
        bytes.insert(bytes.end(), chunk, chunk + in.gcount());
        if (bytes.size() > max_bytes) return makeError(ErrorCode::Format, "file is larger than expected: " + path);
    }
    if (in.bad()) return makeError(ErrorCode::Io, "cannot read " + path);
    return bytes;
}

}  // namespace platform

namespace {

constexpr std::string_view kSlotDomain = "ithaca-platform-secret-store/v1";

// Stejna pravidla na vsech platformach (WIP kontroloval metadata_dir jen mimo macOS: kod odladeny na
// Macu by na Windows selhal az v provozu).
Result<platform::SecretSlot> slotOf(std::string_view service, std::string_view account, std::string_view metadata_dir) {
    if (service.empty()) return makeError(ErrorCode::InvalidArgument, "PlatformSecretStore: service is empty");
    if (account.empty()) return makeError(ErrorCode::InvalidArgument, "PlatformSecretStore: account is empty");
    if (metadata_dir.empty()) return makeError(ErrorCode::InvalidArgument, "PlatformSecretStore: metadata_dir is empty");
    Result<std::string> hex = platform::slotHex(kSlotDomain, service, account);
    if (!hex.ok()) return hex.error();
    return platform::SecretSlot{std::string(service), std::string(account), std::string(metadata_dir), hex.take()};
}

Status checkSize(size_t size) {
    if (size == 0 || size > kMaxPlatformSecretSize) {
        return makeError(ErrorCode::InvalidArgument, "PlatformSecretStore: secret size must be 1.." +
                                                         std::to_string(kMaxPlatformSecretSize) + " bytes");
    }
    return okStatus();
}

}  // namespace

const char* PlatformSecretStore::backendName() noexcept { return platform::secretBackendName(); }

Result<SecretBytes> PlatformSecretStore::loadOrCreateSecret(std::string_view service, std::string_view account,
                                                            std::string_view metadata_dir, size_t size_bytes) {
    if (const Status size = checkSize(size_bytes); !size.ok()) return size;
    const Result<platform::SecretSlot> slot = slotOf(service, account, metadata_dir);
    if (!slot.ok()) return slot.error();
    // Dva pokusy: kdyz mezi nactenim a zapisem tajemstvi ulozi nekdo jiny, druhe nacteni ho vrati.
    for (int attempt = 0; attempt < 2; ++attempt) {
        Result<SecretBytes> existing = platform::loadSecret(slot.value());
        if (existing.ok()) {
            if (existing.value().size() != size_bytes) {
                return makeError(ErrorCode::Format, "PlatformSecretStore: stored secret has " +
                                                        std::to_string(existing.value().size()) + " bytes, expected " +
                                                        std::to_string(size_bytes));
            }
            return existing;
        }
        if (existing.error().code != ErrorCode::NotFound) return existing.error();   // fail-closed
        Result<SecretBytes> fresh = randomSecret(size_bytes);
        if (!fresh.ok()) return fresh.error();
        const Result<bool> stored = platform::storeSecretIfAbsent(slot.value(), fresh.value().view());
        if (!stored.ok()) return stored.error();
        if (stored.value()) return fresh;
        // Uz existovalo (soubezny zapis): nacist ulozene, nase nove se zahodi (SecretBytes ho vynuluje).
    }
    return makeError(ErrorCode::Busy, "PlatformSecretStore: secret appeared and disappeared during creation");
}

Status PlatformSecretStore::storeSecret(std::string_view service, std::string_view account, std::string_view metadata_dir,
                                        ByteView secret) {
    if (const Status size = checkSize(secret.size()); !size.ok()) return size;
    const Result<platform::SecretSlot> slot = slotOf(service, account, metadata_dir);
    if (!slot.ok()) return slot.error();
    return platform::storeSecret(slot.value(), secret);
}

Result<SecretBytes> PlatformSecretStore::loadSecret(std::string_view service, std::string_view account,
                                                    std::string_view metadata_dir) {
    const Result<platform::SecretSlot> slot = slotOf(service, account, metadata_dir);
    if (!slot.ok()) return slot.error();
    return platform::loadSecret(slot.value());
}

Status PlatformSecretStore::deleteSecret(std::string_view service, std::string_view account, std::string_view metadata_dir) {
    const Result<platform::SecretSlot> slot = slotOf(service, account, metadata_dir);
    if (!slot.ok()) return slot.error();
    return platform::deleteSecret(slot.value());
}

}  // namespace ithaca::crypto
