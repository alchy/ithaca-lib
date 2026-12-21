// @component crypto_platform
// @purpose   Adapter uloziste OS pro macOS: tajemstvi v Keychain (generic password) a par klicu P-256 v Secure Enclave.
// @depends   core, crypto
// @thread    any
//
// Prevzato z WIP (audit-fixes, src/crypto/platform_store_internal.cpp a platform_device_keys.cpp, casti
// __APPLE__) a upraveno: zapis "jen kdyz chybi" (SecItemAdd bez prepisu), mazani hlasi chybu, kdyz
// polozky po opakovani zustanou, klic sifrujici klic (KEK) + obalka na disku nahrazeny primo polozkou Keychain.
// Vsechna volani Keychain (generic password) v procesu radi jeden mutex (viz loadSecret).
#include "os_store.h"

#include <ithaca/core/result.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/platform_secret_store.h>
#include <ithaca/crypto/secret_bytes.h>

#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>

#include <mutex>
#include <string>
#include <utility>

namespace ithaca::crypto::platform {

namespace {

// Vlastnik reference CoreFoundation (CFRelease pri zaniku). Podobny Owned v crypto/system_trust_macos.cpp
// je lokalni v jinem souboru hlavniho stromu ithaca-lib (add-only: ten se nemeni); sdilena sablona = navrh do backlogu.
template <typename Ref>
class CfOwned {
public:
    explicit CfOwned(Ref ref = nullptr) noexcept : ref_(ref) {}
    ~CfOwned() { reset(); }
    CfOwned(CfOwned&& other) noexcept : ref_(std::exchange(other.ref_, nullptr)) {}
    CfOwned& operator=(CfOwned&& other) noexcept {
        if (this != &other) {
            reset();
            ref_ = std::exchange(other.ref_, nullptr);
        }
        return *this;
    }
    CfOwned(const CfOwned&)            = delete;
    CfOwned& operator=(const CfOwned&) = delete;

    void reset() noexcept {
        if (ref_ != nullptr) CFRelease(ref_);
        ref_ = nullptr;
    }
    Ref  get() const noexcept { return ref_; }
    Ref  release() noexcept { return std::exchange(ref_, nullptr); }
    Ref* out() noexcept {
        reset();
        return &ref_;
    }
    explicit operator bool() const noexcept { return ref_ != nullptr; }

private:
    Ref ref_ = nullptr;
};

std::mutex& keychainMutex() {
    static std::mutex mutex;
    return mutex;
}

std::string statusText(OSStatus status) { return "OSStatus " + std::to_string(static_cast<long>(status)); }

CfOwned<CFMutableDictionaryRef> newDictionary() {
    return CfOwned<CFMutableDictionaryRef>(
        CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
}

CfOwned<CFStringRef> cfString(std::string_view text) {
    return CfOwned<CFStringRef>(CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(text.data()),
                                                        static_cast<CFIndex>(text.size()), kCFStringEncodingUTF8, false));
}

CfOwned<CFDataRef> cfData(ByteView bytes) {
    static const UInt8 kEmpty = 0;
    return CfOwned<CFDataRef>(
        CFDataCreate(kCFAllocatorDefault, bytes.empty() ? &kEmpty : bytes.data(), static_cast<CFIndex>(bytes.size())));
}

// Dotaz na polozku generic password (service, account).
Result<CfOwned<CFMutableDictionaryRef>> passwordQuery(const SecretSlot& slot) {
    CfOwned<CFStringRef>            service = cfString(slot.service);
    CfOwned<CFStringRef>            account = cfString(slot.account);
    CfOwned<CFMutableDictionaryRef> query = newDictionary();
    // CFStringCreateWithBytes vraci NULL hlavne pro neplatne UTF-8 (alokace par bajtu prakticky neselze).
    if (!service || !account) return makeError(ErrorCode::InvalidArgument, "macos_keychain: service or account is not valid UTF-8");
    if (!query) return makeError(ErrorCode::Internal, "macos_keychain: out of memory");
    CFDictionarySetValue(query.get(), kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query.get(), kSecAttrService, service.get());
    CFDictionarySetValue(query.get(), kSecAttrAccount, account.get());
    return query;
}

// SecItemAdd; errSecDuplicateItem vraci jako false.
Result<bool> addPassword(const SecretSlot& slot, ByteView secret) {
    Result<CfOwned<CFMutableDictionaryRef>> attributes = passwordQuery(slot);
    if (!attributes.ok()) return attributes.error();
    CfOwned<CFDataRef> data = cfData(secret);
    if (!data) return makeError(ErrorCode::Internal, "macos_keychain: out of memory");
    CFDictionarySetValue(attributes.value().get(), kSecAttrAccessible, kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly);
    CFDictionarySetValue(attributes.value().get(), kSecValueData, data.get());
    const OSStatus status = SecItemAdd(attributes.value().get(), nullptr);
    if (status == errSecDuplicateItem) return false;
    if (status != errSecSuccess) return makeError(ErrorCode::Device, "macos_keychain: SecItemAdd failed (" + statusText(status) + ")");
    return true;
}

// -34018 errSecMissingEntitlement: proces bez entitlementu (CLI, test, adhoc podpis) Secure Enclave nesmi.
// errSecParam a errSecNoSuchAttr vraci SecKeyCreateRandomKey, kdyz stroj nebo SDK atribut
// kSecAttrTokenIDSecureEnclave nezna (Mac bez cipu T2/Apple Silicon): i to znamena "cip neni".
// Stejne se cte i vysledek hledani a mazani klice v cipu (dotaz nese tentyz atribut). Existujici znacku
// to nezrusi: device_keys.cpp z Unsupported u druhu ze znacky dela Device a text nese kod OSStatus.
bool secureEnclaveUnavailable(long code) noexcept {
    return code == -34018 || code == errSecUnimplemented || code == errSecNotAvailable || code == errSecParam ||
           code == errSecNoSuchAttr;
}

std::string cfErrorText(CFErrorRef error, long* code_out) {
    const long code = error != nullptr ? static_cast<long>(CFErrorGetCode(error)) : 0;
    if (code_out != nullptr) *code_out = code;
    return "CFError " + std::to_string(code);   // popis chyby muze byt lokalizovany a dlouhy: jen kod
}

std::string signTag(std::string_view slot_hex) { return "ithaca.pdk.se.sign.v1:" + std::string(slot_hex); }
std::string agreeTag(std::string_view slot_hex) { return "ithaca.pdk.se.agree.v1:" + std::string(slot_hex); }

CfOwned<CFMutableDictionaryRef> enclaveKeyQuery(CFDataRef tag) {
    CfOwned<CFMutableDictionaryRef> query = newDictionary();
    if (!query) return query;
    CFDictionarySetValue(query.get(), kSecClass, kSecClassKey);
    CFDictionarySetValue(query.get(), kSecAttrKeyType, kSecAttrKeyTypeECSECPrimeRandom);
    CFDictionarySetValue(query.get(), kSecAttrTokenID, kSecAttrTokenIDSecureEnclave);
    CFDictionarySetValue(query.get(), kSecAttrApplicationTag, tag);
    return query;
}

// NotFound = klic neni; Unsupported = Secure Enclave pro tento proces neni.
Result<CfOwned<SecKeyRef>> loadEnclaveKey(const std::string& tag) {
    CfOwned<CFDataRef> tag_data = cfData(ByteView(reinterpret_cast<const uint8_t*>(tag.data()), tag.size()));
    CfOwned<CFMutableDictionaryRef> query = tag_data ? enclaveKeyQuery(tag_data.get()) : CfOwned<CFMutableDictionaryRef>();
    if (!query) return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");
    CFDictionarySetValue(query.get(), kSecReturnRef, kCFBooleanTrue);
    CFDictionarySetValue(query.get(), kSecMatchLimit, kSecMatchLimitOne);
    CFTypeRef      found = nullptr;
    const OSStatus status = SecItemCopyMatching(query.get(), &found);
    CfOwned<CFTypeRef> owned(found);
    if (status == errSecItemNotFound) return makeError(ErrorCode::NotFound, "macos_secure_enclave: key not found");
    if (secureEnclaveUnavailable(status)) {
        return makeError(ErrorCode::Unsupported, "macos_secure_enclave: not available to this process (" + statusText(status) + ")");
    }
    if (status != errSecSuccess) return makeError(ErrorCode::Device, "macos_secure_enclave: SecItemCopyMatching failed (" + statusText(status) + ")");
    if (!owned || CFGetTypeID(owned.get()) != SecKeyGetTypeID()) {
        return makeError(ErrorCode::Format, "macos_secure_enclave: stored item is not a key");
    }
    return CfOwned<SecKeyRef>(static_cast<SecKeyRef>(const_cast<void*>(owned.release())));
}

Status deleteEnclaveKey(const std::string& tag) {
    CfOwned<CFDataRef> tag_data = cfData(ByteView(reinterpret_cast<const uint8_t*>(tag.data()), tag.size()));
    CfOwned<CFMutableDictionaryRef> query = tag_data ? enclaveKeyQuery(tag_data.get()) : CfOwned<CFMutableDictionaryRef>();
    if (!query) return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");
    const OSStatus status = SecItemDelete(query.get());
    if (status == errSecSuccess || status == errSecItemNotFound) return okStatus();
    // Proces bez entitlementu nevidi, zda klic existuje (mohl ho zalozit podepsany build): Unsupported,
    // o tom, zda to vadi, rozhoduje volajici podle znacky profilu (PlatformDeviceKeys::deleteKeys).
    if (secureEnclaveUnavailable(status)) {
        return makeError(ErrorCode::Unsupported, "macos_secure_enclave: cannot delete, not available to this process (" + statusText(status) + ")");
    }
    return makeError(ErrorCode::Device, "macos_secure_enclave: SecItemDelete failed (" + statusText(status) + ")");
}

Result<CfOwned<SecKeyRef>> createEnclaveKey(const std::string& tag) {
    CfOwned<CFDataRef> tag_data = cfData(ByteView(reinterpret_cast<const uint8_t*>(tag.data()), tag.size()));
    int                bits = 256;
    CfOwned<CFNumberRef> bits_number(CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &bits));
    CfOwned<CFErrorRef>  access_error;
    CfOwned<SecAccessControlRef> access(SecAccessControlCreateWithFlags(
        kCFAllocatorDefault, kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly, kSecAccessControlPrivateKeyUsage, access_error.out()));
    if (!access) {
        long              code = 0;
        const std::string text = cfErrorText(access_error.get(), &code);
        return makeError(secureEnclaveUnavailable(code) ? ErrorCode::Unsupported : ErrorCode::Device,
                         "macos_secure_enclave: SecAccessControlCreateWithFlags failed (" + text + ")");
    }
    CfOwned<CFMutableDictionaryRef> private_attributes = newDictionary();
    CfOwned<CFMutableDictionaryRef> attributes = newDictionary();
    if (!tag_data || !bits_number || !private_attributes || !attributes) {
        return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");
    }
    CFDictionarySetValue(private_attributes.get(), kSecAttrIsPermanent, kCFBooleanTrue);
    CFDictionarySetValue(private_attributes.get(), kSecAttrApplicationTag, tag_data.get());
    CFDictionarySetValue(private_attributes.get(), kSecAttrAccessControl, access.get());
    CFDictionarySetValue(attributes.get(), kSecAttrKeyType, kSecAttrKeyTypeECSECPrimeRandom);
    CFDictionarySetValue(attributes.get(), kSecAttrKeySizeInBits, bits_number.get());
    CFDictionarySetValue(attributes.get(), kSecAttrTokenID, kSecAttrTokenIDSecureEnclave);
    CFDictionarySetValue(attributes.get(), kSecPrivateKeyAttrs, private_attributes.get());
    CfOwned<CFErrorRef> key_error;
    CfOwned<SecKeyRef>  key(SecKeyCreateRandomKey(attributes.get(), key_error.out()));
    if (!key) {
        long              code = 0;
        const std::string text = cfErrorText(key_error.get(), &code);
        return makeError(secureEnclaveUnavailable(code) ? ErrorCode::Unsupported : ErrorCode::Device,
                         "macos_secure_enclave: SecKeyCreateRandomKey failed (" + text + ")");
    }
    return key;
}

Result<P256PublicKey> publicKeyOf(SecKeyRef private_key) {
    CfOwned<SecKeyRef> public_key(SecKeyCopyPublicKey(private_key));
    if (!public_key) return makeError(ErrorCode::Device, "macos_secure_enclave: SecKeyCopyPublicKey returned nothing");
    CfOwned<CFErrorRef> error;
    CfOwned<CFDataRef>  data(SecKeyCopyExternalRepresentation(public_key.get(), error.out()));
    if (!data) {
        return makeError(ErrorCode::Device, "macos_secure_enclave: SecKeyCopyExternalRepresentation failed (" +
                                                cfErrorText(error.get(), nullptr) + ")");
    }
    return p256ParsePublicKey(ByteView(CFDataGetBytePtr(data.get()), static_cast<size_t>(CFDataGetLength(data.get()))));
}

class EnclaveKeyPair final : public NativeKeyPair {
public:
    EnclaveKeyPair(CfOwned<SecKeyRef> sign_key, CfOwned<SecKeyRef> agree_key, P256PublicKey sign_public, P256PublicKey agree_public)
        : sign_key_(std::move(sign_key)), agree_key_(std::move(agree_key)), sign_public_(sign_public), agree_public_(agree_public) {}

    Result<P256Signature> sign(ByteView message) override {
        CfOwned<CFDataRef> data = cfData(message);
        if (!data) return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");
        CfOwned<CFErrorRef> error;
        CfOwned<CFDataRef>  der(SecKeyCreateSignature(sign_key_.get(), kSecKeyAlgorithmECDSASignatureMessageX962SHA256, data.get(),
                                                      error.out()));
        if (!der) return makeError(ErrorCode::Device, "macos_secure_enclave: SecKeyCreateSignature failed (" + cfErrorText(error.get(), nullptr) + ")");
        return p256DerToRaw64LowS(ByteView(CFDataGetBytePtr(der.get()), static_cast<size_t>(CFDataGetLength(der.get()))));
    }

    Result<SecretBytes> agree(const P256PublicKey& peer) override {
        int                  bits = 256;
        CfOwned<CFNumberRef> bits_number(CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &bits));
        CfOwned<CFDataRef>   peer_data = cfData(peer);
        CfOwned<CFMutableDictionaryRef> peer_attributes = newDictionary();
        CfOwned<CFMutableDictionaryRef> parameters = newDictionary();
        if (!bits_number || !peer_data || !peer_attributes || !parameters) {
            return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");
        }
        CFDictionarySetValue(peer_attributes.get(), kSecAttrKeyType, kSecAttrKeyTypeECSECPrimeRandom);
        CFDictionarySetValue(peer_attributes.get(), kSecAttrKeyClass, kSecAttrKeyClassPublic);
        CFDictionarySetValue(peer_attributes.get(), kSecAttrKeySizeInBits, bits_number.get());
        CfOwned<CFErrorRef> import_error;
        CfOwned<SecKeyRef>  peer_key(SecKeyCreateWithData(peer_data.get(), peer_attributes.get(), import_error.out()));
        if (!peer_key) {
            return makeError(ErrorCode::InvalidArgument, "macos_secure_enclave: invalid peer public key (" +
                                                             cfErrorText(import_error.get(), nullptr) + ")");
        }
        CfOwned<CFErrorRef> error;
        CfOwned<CFDataRef>  shared(SecKeyCopyKeyExchangeResult(agree_key_.get(), kSecKeyAlgorithmECDHKeyExchangeStandard, peer_key.get(),
                                                               parameters.get(), error.out()));
        if (!shared) {
            return makeError(ErrorCode::Device, "macos_secure_enclave: SecKeyCopyKeyExchangeResult failed (" +
                                                    cfErrorText(error.get(), nullptr) + ")");
        }
        if (static_cast<size_t>(CFDataGetLength(shared.get())) != kP256SharedSecretSize) {
            return makeError(ErrorCode::Internal, "macos_secure_enclave: unexpected ECDH output size");
        }
        return SecretBytes(ByteView(CFDataGetBytePtr(shared.get()), kP256SharedSecretSize));
    }

    P256PublicKey signingPublicKey() const override { return sign_public_; }
    P256PublicKey agreementPublicKey() const override { return agree_public_; }

private:
    CfOwned<SecKeyRef> sign_key_;
    CfOwned<SecKeyRef> agree_key_;
    P256PublicKey      sign_public_;
    P256PublicKey      agree_public_;
};

constexpr std::string_view kEnclaveKind = "macos_secure_enclave";

Result<std::unique_ptr<NativeKeyPair>> pairOf(CfOwned<SecKeyRef> sign_key, CfOwned<SecKeyRef> agree_key) {
    const Result<P256PublicKey> sign_public = publicKeyOf(sign_key.get());
    if (!sign_public.ok()) return sign_public.error();
    const Result<P256PublicKey> agree_public = publicKeyOf(agree_key.get());
    if (!agree_public.ok()) return agree_public.error();
    return std::unique_ptr<NativeKeyPair>(
        new EnclaveKeyPair(std::move(sign_key), std::move(agree_key), sign_public.value(), agree_public.value()));
}

}  // namespace

// ---- Tajemstvi: Keychain ------------------------------------------------------------------------

const char* secretBackendName() noexcept { return "macos_keychain"; }

Status storeSecret(const SecretSlot& slot, ByteView secret) {
    const std::lock_guard<std::mutex> lock(keychainMutex());
    const Result<bool> added = addPassword(slot, secret);
    if (!added.ok()) return added.error();
    if (added.value()) return okStatus();
    Result<CfOwned<CFMutableDictionaryRef>> query = passwordQuery(slot);
    if (!query.ok()) return query.error();
    CfOwned<CFMutableDictionaryRef> update = newDictionary();
    CfOwned<CFDataRef>              data = cfData(secret);
    if (!update || !data) return makeError(ErrorCode::Internal, "macos_keychain: out of memory");
    CFDictionarySetValue(update.get(), kSecValueData, data.get());
    const OSStatus status = SecItemUpdate(query.value().get(), update.get());
    if (status != errSecSuccess) return makeError(ErrorCode::Device, "macos_keychain: SecItemUpdate failed (" + statusText(status) + ")");
    return okStatus();
}

Result<bool> storeSecretIfAbsent(const SecretSlot& slot, ByteView secret) {
    const std::lock_guard<std::mutex> lock(keychainMutex());
    return addPassword(slot, secret);   // Keychain sam odmitne duplicitu (i z jineho procesu)
}

Result<SecretBytes> loadSecret(const SecretSlot& slot) {
    // Starsi (souborova) klicenka zatuhla pri soubeznem SecItemCopyMatching a SecItemAdd z vice vlaken
    // (test secret_store: soubezne loadOrCreate): vsechna volani Keychain v procesu jdou postupne.
    const std::lock_guard<std::mutex> lock(keychainMutex());
    Result<CfOwned<CFMutableDictionaryRef>> query = passwordQuery(slot);
    if (!query.ok()) return query.error();
    CFDictionarySetValue(query.value().get(), kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(query.value().get(), kSecMatchLimit, kSecMatchLimitOne);
    CFTypeRef      found = nullptr;
    const OSStatus status = SecItemCopyMatching(query.value().get(), &found);
    CfOwned<CFTypeRef> owned(found);
    if (status == errSecItemNotFound) return makeError(ErrorCode::NotFound, "macos_keychain: secret not found");
    if (status != errSecSuccess) {
        return makeError(ErrorCode::Device, "macos_keychain: SecItemCopyMatching failed (" + statusText(status) + ")");
    }
    if (!owned || CFGetTypeID(owned.get()) != CFDataGetTypeID()) return makeError(ErrorCode::Format, "macos_keychain: stored item is not data");
    const CFDataRef data = static_cast<CFDataRef>(owned.get());
    const CFIndex   length = CFDataGetLength(data);
    if (length <= 0 || static_cast<size_t>(length) > kMaxPlatformSecretSize) return makeError(ErrorCode::Format, "macos_keychain: stored secret has invalid length");
    return SecretBytes(ByteView(CFDataGetBytePtr(data), static_cast<size_t>(length)));
}

Status deleteSecret(const SecretSlot& slot) {
    const std::lock_guard<std::mutex> lock(keychainMutex());
    Result<CfOwned<CFMutableDictionaryRef>> query = passwordQuery(slot);
    if (!query.ok()) return query.error();
    // SecItemDelete muze smazat jen jednu z vice shodnych polozek: opakovat az do errSecItemNotFound.
    for (int attempt = 0; attempt < 16; ++attempt) {
        const OSStatus status = SecItemDelete(query.value().get());
        if (status == errSecItemNotFound) return okStatus();
        if (status != errSecSuccess) return makeError(ErrorCode::Device, "macos_keychain: SecItemDelete failed (" + statusText(status) + ")");
    }
    return makeError(ErrorCode::Device, "macos_keychain: secret still present after repeated deletion");
}

// ---- Klice: Secure Enclave ----------------------------------------------------------------------

std::vector<NativeKind> nativeKinds() { return {NativeKind{"macos_secure_enclave", true}}; }

const char* secretHeldKind() noexcept { return "macos_keychain"; }

Result<std::unique_ptr<NativeKeyPair>> openNative(std::string_view kind, std::string_view slot_hex) {
    if (kind != kEnclaveKind) return makeError(ErrorCode::Unsupported, "unknown native key kind on macOS");
    Result<CfOwned<SecKeyRef>> sign_key = loadEnclaveKey(signTag(slot_hex));
    Result<CfOwned<SecKeyRef>> agree_key = loadEnclaveKey(agreeTag(slot_hex));
    const Status presence = classifyPairPresence(sign_key.ok() ? okStatus() : Status(sign_key.error()),
                                                 agree_key.ok() ? okStatus() : Status(agree_key.error()), kind);
    if (!presence.ok()) return presence;
    return pairOf(sign_key.take(), agree_key.take());
}

Result<std::unique_ptr<NativeKeyPair>> createNative(std::string_view kind, std::string_view slot_hex) {
    if (kind != kEnclaveKind) return makeError(ErrorCode::Unsupported, "unknown native key kind on macOS");
    Result<CfOwned<SecKeyRef>> sign_key = createEnclaveKey(signTag(slot_hex));
    if (!sign_key.ok()) return sign_key.error();
    Result<CfOwned<SecKeyRef>> agree_key = createEnclaveKey(agreeTag(slot_hex));
    if (!agree_key.ok()) {
        const Status cleanup = deleteEnclaveKey(signTag(slot_hex));
        if (!cleanup.ok()) {
            return makeError(agree_key.error().code, agree_key.error().message + "; cleanup failed: " + cleanup.message);
        }
        return agree_key.error();
    }
    Result<std::unique_ptr<NativeKeyPair>> pair = pairOf(sign_key.take(), agree_key.take());
    if (!pair.ok()) {
        // Oba klice v cipu uz jsou: uklidit, chyba uklidu se pripoji.
        const Status cleanup = deleteNative(kind, slot_hex);
        if (!cleanup.ok()) return makeError(pair.error().code, pair.error().message + "; cleanup failed: " + cleanup.message);
    }
    return pair;
}

Status deleteNative(std::string_view kind, std::string_view slot_hex) {
    if (kind != kEnclaveKind) return makeError(ErrorCode::Unsupported, "unknown native key kind on macOS");
    const Status sign = deleteEnclaveKey(signTag(slot_hex));
    const Status agree = deleteEnclaveKey(agreeTag(slot_hex));
    if (sign.ok()) return agree;
    if (agree.ok()) return sign;
    return makeError(sign.code, sign.message + "; " + agree.message);   // obe chyby, zadna se nezahodi
}

}  // namespace ithaca::crypto::platform
