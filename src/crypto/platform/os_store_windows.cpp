// @component crypto_platform
// @purpose   Adapter uloziste OS pro Windows: tajemstvi v obalce DPAPI (soubor jen pro uzivatele) a par klicu P-256 v NCrypt (TPM 2.0, jinak softwarovy KSP).
// @depends   util, io, crypto
// @thread    any
//
// Prevzato z WIP (audit-fixes, src/crypto/platform_secret_store.cpp a platform_device_keys.cpp, casti
// _WIN32) a opraveno: mazani klicu vraci chybu (WIP ji zahazoval a "wipe" hlasil uspech), nastaveni
// zakazu exportu se kontroluje, obalka se zapisuje pres io::writePrivateFile, "jen kdyz chybi" =
// presun bez prepisu. NA WINDOWS NESPUSTENO (viz docs/api/crypto_platform.md, rizika).
#include "os_store.h"

#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/random.h>
#include <ithaca/io/private_file.h>
#include <ithaca/util/utf8_path.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#  define NOMINMAX
#endif
#include <windows.h>

#include <bcrypt.h>
#include <dpapi.h>
#include <ncrypt.h>

// Starsi hlavicky SDK a mingw-w64 tyto konstanty nemaji (hodnoty podle winerror.h a bcrypt.h Windows 10 SDK).
#ifndef TPM_E_DISABLED
#  define TPM_E_DISABLED static_cast<SECURITY_STATUS>(0x80280001L)
#endif
#ifndef TPM_E_DEACTIVATED
#  define TPM_E_DEACTIVATED static_cast<SECURITY_STATUS>(0x80280006L)
#endif
#ifndef BCRYPT_KDF_RAW_SECRET
#  define BCRYPT_KDF_RAW_SECRET L"TRUNCATE"
#endif

namespace ithaca::crypto::platform {

namespace {

constexpr std::array<uint8_t, 8> kEnvelopeMagic = {'I', 'T', 'H', 'P', 'S', 'S', 'D', '1'};
constexpr size_t                 kMaxEnvelopeSize = 65536;

std::string windowsError(DWORD code) { return "Windows error " + std::to_string(code); }

std::string ncryptStatus(SECURITY_STATUS status) {
    char text[16] = {};
    std::snprintf(text, sizeof(text), "0x%08lX", static_cast<unsigned long>(status));
    return text;
}

// Soubor obalky: <metadata_dir>/.ithaca_pss_<prvnich 32 hex>.bin
std::string envelopePath(const SecretSlot& slot) {
    return util::u8str(util::u8path(slot.metadata_dir) / (".ithaca_pss_" + slot.slot_hex.substr(0, 32) + ".bin"));
}

// Entropie DPAPI: obalku jedne dvojice (service, account) nejde rozbalit pod jinym jmenem.
std::vector<uint8_t> entropyOf(const SecretSlot& slot) {
    constexpr std::string_view kPrefix = "ithaca-dpapi-secret/v1";
    std::vector<uint8_t>       entropy(kPrefix.begin(), kPrefix.end());
    entropy.push_back(0);
    entropy.insert(entropy.end(), slot.service.begin(), slot.service.end());
    entropy.push_back(0);
    entropy.insert(entropy.end(), slot.account.begin(), slot.account.end());
    return entropy;
}

Result<std::vector<uint8_t>> sealEnvelope(const SecretSlot& slot, ByteView secret) {
    std::vector<uint8_t> entropy = entropyOf(slot);
    DATA_BLOB input{static_cast<DWORD>(secret.size()), const_cast<BYTE*>(secret.data())};
    DATA_BLOB entropy_blob{static_cast<DWORD>(entropy.size()), entropy.data()};
    DATA_BLOB output{};
    if (!CryptProtectData(&input, L"ithaca-secret", &entropy_blob, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        return makeError(ErrorCode::Device, "windows_dpapi: CryptProtectData failed (" + windowsError(GetLastError()) + ")");
    }
    std::vector<uint8_t> envelope(kEnvelopeMagic.begin(), kEnvelopeMagic.end());
    envelope.insert(envelope.end(), output.pbData, output.pbData + output.cbData);
    LocalFree(output.pbData);   // sifrovany text, neni tajemstvi
    return envelope;
}

}  // namespace

// ---- Tajemstvi: DPAPI ---------------------------------------------------------------------------

const char* secretBackendName() noexcept { return "windows_dpapi"; }

Status storeSecret(const SecretSlot& slot, ByteView secret) {
    if (const Status dir = io::ensurePrivateDirectory(slot.metadata_dir); !dir.ok()) return dir;
    const Result<std::vector<uint8_t>> envelope = sealEnvelope(slot, secret);
    if (!envelope.ok()) return envelope.error();
    return io::writePrivateFile(envelopePath(slot), envelope.value());
}

Result<bool> storeSecretIfAbsent(const SecretSlot& slot, ByteView secret) {
    if (const Status dir = io::ensurePrivateDirectory(slot.metadata_dir); !dir.ok()) return dir;
    const Result<std::vector<uint8_t>> envelope = sealEnvelope(slot, secret);
    if (!envelope.ok()) return envelope.error();
    // Zapis do jedinecneho docasneho souboru a presun BEZ prepisu: soubezny zapis jineho procesu
    // vyhraje a my ho nacteme (MoveFileExW bez MOVEFILE_REPLACE_EXISTING selze s ERROR_ALREADY_EXISTS).
    std::array<uint8_t, 8> nonce{};
    if (const Status random = randomBytes(nonce); !random.ok()) return random;
    std::string temp = envelopePath(slot) + ".new.";
    // Hex rucne: crypto_platform smi jen core/log/util/io/crypto a hex je az v ap_codec (layers.json).
    for (const uint8_t byte : nonce) {
        static constexpr char kDigits[] = "0123456789abcdef";
        temp.push_back(kDigits[byte >> 4]);
        temp.push_back(kDigits[byte & 0x0F]);
    }
    if (const Status written = io::writePrivateFile(temp, envelope.value()); !written.ok()) return written;
    const std::wstring wide_temp = util::u8path(temp).wstring();
    const std::wstring wide_target = util::u8path(envelopePath(slot)).wstring();
    if (MoveFileExW(wide_temp.c_str(), wide_target.c_str(), MOVEFILE_WRITE_THROUGH)) return true;
    const DWORD code = GetLastError();
    // Docasna obalka se musi smazat: kdyz to nejde, je to Io i pri soubehu (soubor by na disku zustal).
    if (!DeleteFileW(wide_temp.c_str())) {
        return makeError(ErrorCode::Io, "windows_dpapi: cannot remove temporary envelope (" + windowsError(GetLastError()) + ")");
    }
    if (code == ERROR_ALREADY_EXISTS || code == ERROR_FILE_EXISTS) return false;
    return makeError(ErrorCode::Io, "windows_dpapi: cannot move envelope into place (" + windowsError(code) + ")");
}

Result<SecretBytes> loadSecret(const SecretSlot& slot) {
    Result<std::vector<uint8_t>> read = readPrivateSmallFile(envelopePath(slot), kMaxEnvelopeSize);
    if (!read.ok()) return read.error();   // NotFound = neni ulozeno
    std::vector<uint8_t>& bytes = read.value();
    if (bytes.size() <= kEnvelopeMagic.size() || !std::equal(kEnvelopeMagic.begin(), kEnvelopeMagic.end(), bytes.begin())) {
        return makeError(ErrorCode::Format, "windows_dpapi: invalid envelope header");
    }
    std::vector<uint8_t> entropy = entropyOf(slot);
    DATA_BLOB input{static_cast<DWORD>(bytes.size() - kEnvelopeMagic.size()), bytes.data() + kEnvelopeMagic.size()};
    DATA_BLOB entropy_blob{static_cast<DWORD>(entropy.size()), entropy.data()};
    DATA_BLOB output{};
    if (!CryptUnprotectData(&input, nullptr, &entropy_blob, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        return makeError(ErrorCode::VerificationFailed, "windows_dpapi: CryptUnprotectData failed (" + windowsError(GetLastError()) + ")");
    }
    if (output.cbData == 0 || output.cbData > 4096) {
        secureZero(output.pbData, output.cbData);
        LocalFree(output.pbData);
        return makeError(ErrorCode::Format, "windows_dpapi: secret has invalid length");
    }
    SecretBytes secret(ByteView(output.pbData, output.cbData));
    secureZero(output.pbData, output.cbData);
    LocalFree(output.pbData);
    return secret;
}

Status deleteSecret(const SecretSlot& slot) {
    std::error_code ec;
    const bool      removed = std::filesystem::remove(util::u8path(envelopePath(slot)), ec);
    if (ec) return makeError(ErrorCode::Io, "windows_dpapi: cannot delete envelope (" + ec.message() + ")");
    (void)removed;   // neexistujici obalka neni chyba (smazano uz drive)
    return okStatus();
}

// ---- Klice: NCrypt ------------------------------------------------------------------------------

namespace {

// Vlastnik handle NCrypt (NCryptFreeObject pri zaniku).
template <typename Handle>
class NcryptOwned {
public:
    NcryptOwned() noexcept = default;
    ~NcryptOwned() { reset(); }
    NcryptOwned(NcryptOwned&& other) noexcept : handle_(std::exchange(other.handle_, 0)) {}
    NcryptOwned& operator=(NcryptOwned&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = std::exchange(other.handle_, 0);
        }
        return *this;
    }
    NcryptOwned(const NcryptOwned&)            = delete;
    NcryptOwned& operator=(const NcryptOwned&) = delete;

    void    reset() noexcept {
        if (handle_ != 0) NCryptFreeObject(handle_);   // uvolneni handle nema co hlasit
        handle_ = 0;
    }
    Handle  get() const noexcept { return handle_; }
    Handle* out() noexcept {
        reset();
        return &handle_;
    }
    Handle  release() noexcept { return std::exchange(handle_, 0); }

private:
    Handle handle_ = 0;
};

using Provider = NcryptOwned<NCRYPT_PROV_HANDLE>;
using Key      = NcryptOwned<NCRYPT_KEY_HANDLE>;
using Secret   = NcryptOwned<NCRYPT_SECRET_HANDLE>;

constexpr std::string_view kTpmKind = "windows_tpm";
constexpr std::string_view kCngKind = "windows_cng";

LPCWSTR providerOf(std::string_view kind) { return kind == kTpmKind ? MS_PLATFORM_CRYPTO_PROVIDER : MS_KEY_STORAGE_PROVIDER; }

std::wstring keyName(const char* role, std::string_view slot_hex) {
    std::wstring name = L"ithaca.pdk.";
    for (const char* c = role; *c != '\0'; ++c) name.push_back(static_cast<wchar_t>(*c));
    name += L".v1.";
    for (const char c : slot_hex) name.push_back(static_cast<wchar_t>(c));
    return name;
}

// TPM chybi, je vypnuty nebo P-256 nepodporuje: zkusi se dalsi druh.
bool providerUnavailable(SECURITY_STATUS status) noexcept {
    return status == NTE_DEVICE_NOT_READY || status == NTE_PROV_TYPE_NOT_DEF || status == NTE_NOT_SUPPORTED ||
           status == NTE_BAD_PROVIDER || status == NTE_PROVIDER_DLL_FAIL || status == TPM_E_DEACTIVATED ||
           status == TPM_E_DISABLED || status == NTE_DEVICE_NOT_FOUND;
}

// NTE_BAD_KEYSET / NTE_NOT_FOUND = klic neexistuje (rozliseni od prechodne chyby TPM, audit C-07).
bool keyMissing(SECURITY_STATUS status) noexcept { return status == NTE_BAD_KEYSET || status == NTE_NOT_FOUND; }

Result<Provider> openProvider(std::string_view kind) {
    Provider              provider;
    const SECURITY_STATUS status = NCryptOpenStorageProvider(provider.out(), providerOf(kind), 0);
    if (status == ERROR_SUCCESS) return provider;
    if (providerUnavailable(status)) {
        return makeError(ErrorCode::Unsupported, std::string(kind) + ": key storage provider unavailable (" + ncryptStatus(status) + ")");
    }
    return makeError(ErrorCode::Device, std::string(kind) + ": NCryptOpenStorageProvider failed (" + ncryptStatus(status) + ")");
}

Result<P256PublicKey> exportPublic(NCRYPT_KEY_HANDLE key) {
    std::array<uint8_t, sizeof(BCRYPT_ECCKEY_BLOB) + 64> blob{};
    DWORD                                                size = 0;
    const SECURITY_STATUS status = NCryptExportKey(key, 0, BCRYPT_ECCPUBLIC_BLOB, nullptr, blob.data(),
                                                   static_cast<DWORD>(blob.size()), &size, NCRYPT_SILENT_FLAG);
    if (status != ERROR_SUCCESS || size != blob.size()) {
        return makeError(ErrorCode::Device, "windows_ncrypt: NCryptExportKey failed (" + ncryptStatus(status) + ")");
    }
    BCRYPT_ECCKEY_BLOB header{};
    std::memcpy(&header, blob.data(), sizeof(header));
    if (header.cbKey != 32) return makeError(ErrorCode::Format, "windows_ncrypt: unexpected key size");
    P256PublicKey key_bytes{};
    key_bytes[0] = 0x04;   // nekomprimovany bod SEC1: 04 || X || Y
    std::memcpy(key_bytes.data() + 1, blob.data() + sizeof(BCRYPT_ECCKEY_BLOB), 64);
    return p256ParsePublicKey(key_bytes);
}

class NcryptKeyPair final : public NativeKeyPair {
public:
    NcryptKeyPair(Provider provider, Key sign_key, Key agree_key, P256PublicKey sign_public, P256PublicKey agree_public)
        : provider_(std::move(provider)),
          sign_key_(std::move(sign_key)),
          agree_key_(std::move(agree_key)),
          sign_public_(sign_public),
          agree_public_(agree_public) {}

    Result<P256Signature> sign(ByteView message) override {
        const Result<Sha256Digest> digest = sha256(message);
        if (!digest.ok()) return digest.error();
        P256Signature         raw{};
        DWORD                 size = 0;
        const SECURITY_STATUS status =
            NCryptSignHash(sign_key_.get(), nullptr, const_cast<PBYTE>(digest.value().data()), static_cast<DWORD>(digest.value().size()),
                           raw.data(), static_cast<DWORD>(raw.size()), &size, NCRYPT_SILENT_FLAG);
        if (status != ERROR_SUCCESS || size != raw.size()) {
            return makeError(ErrorCode::Device, "windows_ncrypt: NCryptSignHash failed (" + ncryptStatus(status) + ")");
        }
        return p256NormalizeLowS(raw);   // NCrypt vraci r || s bez normalizace Low-S
    }

    Result<SecretBytes> agree(const P256PublicKey& peer) override {
        std::array<uint8_t, sizeof(BCRYPT_ECCKEY_BLOB) + 64> blob{};
        BCRYPT_ECCKEY_BLOB                                   header{BCRYPT_ECDH_PUBLIC_P256_MAGIC, 32};
        std::memcpy(blob.data(), &header, sizeof(header));
        std::memcpy(blob.data() + sizeof(header), peer.data() + 1, 64);
        Key             peer_key;
        SECURITY_STATUS status = NCryptImportKey(provider_.get(), 0, BCRYPT_ECCPUBLIC_BLOB, nullptr, peer_key.out(), blob.data(),
                                                 static_cast<DWORD>(blob.size()), NCRYPT_SILENT_FLAG);
        if (status != ERROR_SUCCESS) return makeError(ErrorCode::InvalidArgument, "windows_ncrypt: NCryptImportKey failed (" + ncryptStatus(status) + ")");
        Secret secret;
        status = NCryptSecretAgreement(agree_key_.get(), peer_key.get(), secret.out(), NCRYPT_SILENT_FLAG);
        if (status != ERROR_SUCCESS) return makeError(ErrorCode::Device, "windows_ncrypt: NCryptSecretAgreement failed (" + ncryptStatus(status) + ")");
        SecretBytes shared(kP256SharedSecretSize);
        DWORD       size = 0;
        status = NCryptDeriveKey(secret.get(), BCRYPT_KDF_RAW_SECRET, nullptr, shared.data(), static_cast<DWORD>(shared.size()), &size, 0);
        if (status != ERROR_SUCCESS || size != kP256SharedSecretSize) {
            return makeError(ErrorCode::Device, "windows_ncrypt: NCryptDeriveKey(RAW_SECRET) failed (" + ncryptStatus(status) + ")");
        }
        // BCRYPT_KDF_RAW_SECRET vraci X v little-endian, protokol chce big-endian (overuje samotest).
        std::reverse(shared.data(), shared.data() + shared.size());
        return shared;
    }

    P256PublicKey signingPublicKey() const override { return sign_public_; }
    P256PublicKey agreementPublicKey() const override { return agree_public_; }

private:
    Provider      provider_;
    Key           sign_key_;
    Key           agree_key_;
    P256PublicKey sign_public_;
    P256PublicKey agree_public_;
};

Status deleteKeyIfPresent(NCRYPT_PROV_HANDLE provider, const std::wstring& name, std::string_view kind) {
    Key                   key;
    const SECURITY_STATUS status = NCryptOpenKey(provider, key.out(), name.c_str(), 0, NCRYPT_SILENT_FLAG);
    if (keyMissing(status)) return okStatus();
    if (status != ERROR_SUCCESS) return makeError(ErrorCode::Device, std::string(kind) + ": NCryptOpenKey failed (" + ncryptStatus(status) + ")");
    // NCryptDeleteKey handle uvolni i pri chybe: vlastnictvi predat.
    const SECURITY_STATUS deleted = NCryptDeleteKey(key.release(), NCRYPT_SILENT_FLAG);
    if (deleted != ERROR_SUCCESS) return makeError(ErrorCode::Device, std::string(kind) + ": NCryptDeleteKey failed (" + ncryptStatus(deleted) + ")");
    return okStatus();
}

Result<Key> createKey(NCRYPT_PROV_HANDLE provider, LPCWSTR algorithm, const std::wstring& name, std::string_view kind) {
    Key             key;
    SECURITY_STATUS status = NCryptCreatePersistedKey(provider, key.out(), algorithm, name.c_str(), 0, 0);
    if (status != ERROR_SUCCESS) {
        if (providerUnavailable(status)) return makeError(ErrorCode::Unsupported, std::string(kind) + ": P-256 not supported (" + ncryptStatus(status) + ")");
        // Klic se stejnym jmenem uz je: nikdy ho neprepisovat ani nemazat (volajici rozhodne).
        if (status == NTE_EXISTS) return makeError(ErrorCode::Device, std::string(kind) + ": a key with this name already exists");
        return makeError(ErrorCode::Device, std::string(kind) + ": NCryptCreatePersistedKey failed (" + ncryptStatus(status) + ")");
    }
    DWORD export_policy = 0;   // bez NCRYPT_ALLOW_EXPORT_FLAG: soukromy klic nejde vyvezt
    status = NCryptSetProperty(key.get(), NCRYPT_EXPORT_POLICY_PROPERTY, reinterpret_cast<PBYTE>(&export_policy), sizeof(export_policy),
                               NCRYPT_PERSIST_FLAG | NCRYPT_SILENT_FLAG);
    if (status != ERROR_SUCCESS) {
        return makeError(ErrorCode::Device, std::string(kind) + ": cannot set non-exportable policy (" + ncryptStatus(status) + ")");
    }
    // Predpoklad (dokumentace CNG, na Windows zatim neovereno): klic se trvale ulozi az v NCryptFinalizeKey,
    // takze chyba pred ni ani v ni nic trvaleho nezanecha.
    status = NCryptFinalizeKey(key.get(), NCRYPT_SILENT_FLAG);
    if (status != ERROR_SUCCESS) {
        if (providerUnavailable(status)) return makeError(ErrorCode::Unsupported, std::string(kind) + ": key finalize unavailable (" + ncryptStatus(status) + ")");
        return makeError(ErrorCode::Device, std::string(kind) + ": NCryptFinalizeKey failed (" + ncryptStatus(status) + ")");
    }
    // Zakaz vyvozu overit zpetnym ctenim (poskytovatel mohl vlastnost tise ignorovat).
    DWORD read_policy = 0;
    DWORD read_size = 0;
    status = NCryptGetProperty(key.get(), NCRYPT_EXPORT_POLICY_PROPERTY, reinterpret_cast<PBYTE>(&read_policy), sizeof(read_policy),
                               &read_size, NCRYPT_SILENT_FLAG);
    if (status != ERROR_SUCCESS || read_size != sizeof(read_policy) ||
        (read_policy & (NCRYPT_ALLOW_EXPORT_FLAG | NCRYPT_ALLOW_PLAINTEXT_EXPORT_FLAG)) != 0) {
        // Klic uz je trvale ulozen: smazat ho tady (createNative ho nevidi), chyba mazani se pripoji.
        // Poskytovatel cteni vlastnosti neumi (NTE_NOT_SUPPORTED apod.): zakaz vyvozu nejde potvrdit, druh
        // se bere jako nepodporovany (Unsupported -> volajici zkusi dalsi druh), ne jako chyba cipu.
        const bool unsupported = status != ERROR_SUCCESS && providerUnavailable(status);
        std::string message = std::string(kind) + ": the new key is exportable or its policy cannot be read (" + ncryptStatus(status) + ")";
        const SECURITY_STATUS deleted = NCryptDeleteKey(key.release(), NCRYPT_SILENT_FLAG);
        if (deleted != ERROR_SUCCESS) message += "; cleanup failed: NCryptDeleteKey (" + ncryptStatus(deleted) + ")";
        return makeError(unsupported ? ErrorCode::Unsupported : ErrorCode::Device, message);
    }
    return key;
}

Result<std::unique_ptr<NativeKeyPair>> pairOf(Provider provider, Key sign_key, Key agree_key) {
    const Result<P256PublicKey> sign_public = exportPublic(sign_key.get());
    if (!sign_public.ok()) return sign_public.error();
    const Result<P256PublicKey> agree_public = exportPublic(agree_key.get());
    if (!agree_public.ok()) return agree_public.error();
    return std::unique_ptr<NativeKeyPair>(
        new NcryptKeyPair(std::move(provider), std::move(sign_key), std::move(agree_key), sign_public.value(), agree_public.value()));
}

bool knownKind(std::string_view kind) { return kind == kTpmKind || kind == kCngKind; }

}  // namespace

std::vector<NativeKind> nativeKinds() { return {NativeKind{"windows_tpm", true}, NativeKind{"windows_cng", false}}; }

const char* secretHeldKind() noexcept { return nullptr; }

Result<std::unique_ptr<NativeKeyPair>> openNative(std::string_view kind, std::string_view slot_hex) {
    if (!knownKind(kind)) return makeError(ErrorCode::Unsupported, "unknown native key kind on Windows");
    Result<Provider> provider = openProvider(kind);
    if (!provider.ok()) return provider.error();
    Key sign_key;
    Key agree_key;
    int missing = 0;
    for (auto [key, role] : {std::pair<Key*, const char*>{&sign_key, "sign"}, std::pair<Key*, const char*>{&agree_key, "agree"}}) {
        const SECURITY_STATUS status =
            NCryptOpenKey(provider.value().get(), key->out(), keyName(role, slot_hex).c_str(), 0, NCRYPT_SILENT_FLAG);
        if (keyMissing(status)) {
            ++missing;
            continue;
        }
        if (status != ERROR_SUCCESS) {
            // Prechodna chyba TPM neni "klic chybi": fail-closed Device, nikdy nova identita.
            return makeError(ErrorCode::Device, std::string(kind) + ": NCryptOpenKey failed (" + ncryptStatus(status) + ")");
        }
    }
    if (missing == 2) return makeError(ErrorCode::NotFound, std::string(kind) + ": key not found");
    // Pulka paru (pad mezi zalozenim klicu): Format, ne NotFound - jinak by open() zakladal znovu.
    if (missing == 1) return makeError(ErrorCode::Format, std::string(kind) + ": partial key pair (call deleteKeys)");
    return pairOf(provider.take(), std::move(sign_key), std::move(agree_key));
}

Result<std::unique_ptr<NativeKeyPair>> createNative(std::string_view kind, std::string_view slot_hex) {
    if (!knownKind(kind)) return makeError(ErrorCode::Unsupported, "unknown native key kind on Windows");
    Result<Provider> provider = openProvider(kind);
    if (!provider.ok()) return provider.error();
    Result<Key> sign_key = createKey(provider.value().get(), BCRYPT_ECDSA_P256_ALGORITHM, keyName("sign", slot_hex), kind);
    Result<Key> agree_key = sign_key.ok() ? createKey(provider.value().get(), BCRYPT_ECDH_P256_ALGORITHM, keyName("agree", slot_hex), kind)
                                          : Result<Key>(sign_key.error());
    if (!sign_key.ok() || !agree_key.ok()) {
        Error failure = !sign_key.ok() ? sign_key.error() : agree_key.error();
        // Uklid jen klicu, ktere toto volani samo zalozilo (cizi klic stejneho jmena zustava);
        // chyba uklidu se pripoji, nezahodi.
        if (sign_key.ok()) {
            sign_key.value().reset();
            const Status cleanup = deleteKeyIfPresent(provider.value().get(), keyName("sign", slot_hex), kind);
            if (!cleanup.ok()) failure.message += "; cleanup failed: " + cleanup.message;
        }
        return failure;
    }
    Result<std::unique_ptr<NativeKeyPair>> pair = pairOf(provider.take(), sign_key.take(), agree_key.take());
    if (!pair.ok()) {
        // Oba klice zalozilo toto volani: smazat je (deleteNative otevre poskytovatele znovu), jinak by
        // dalsi createNative narazil na NTE_EXISTS. Chyba uklidu se pripoji.
        const Status cleanup = deleteNative(kind, slot_hex);
        if (!cleanup.ok()) return makeError(pair.error().code, pair.error().message + "; cleanup failed: " + cleanup.message);
    }
    return pair;
}

Status deleteNative(std::string_view kind, std::string_view slot_hex) {
    if (!knownKind(kind)) return makeError(ErrorCode::Unsupported, "unknown native key kind on Windows");
    Result<Provider> provider = openProvider(kind);
    // Bez poskytovatele (napr. TPM neni) vraci Unsupported; zda to vadi, rozhoduje deleteKeys podle znacky.
    if (!provider.ok()) return provider.error();
    const Status sign = deleteKeyIfPresent(provider.value().get(), keyName("sign", slot_hex), kind);
    const Status agree = deleteKeyIfPresent(provider.value().get(), keyName("agree", slot_hex), kind);
    if (sign.ok()) return agree;
    if (agree.ok()) return sign;
    return makeError(sign.code, sign.message + "; " + agree.message);   // obe chyby, zadna se nezahodi
}

}  // namespace ithaca::crypto::platform
