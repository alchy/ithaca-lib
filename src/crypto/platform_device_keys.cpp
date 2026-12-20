// @component crypto
// @purpose   Implementace PlatformDeviceKeys pro macOS (Secure Enclave / Keychain), Windows (NCrypt TPM / CNG) a Linux (user keyring).
// @depends   -
// @thread    any
#include <ithaca/crypto/platform_device_keys.h>

#include "platform_store_internal.h"

#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/random.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <utility>
#include <vector>

#if defined(__APPLE__)
#  include <CoreFoundation/CoreFoundation.h>
#  include <Security/Security.h>
#elif defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>

#  include <bcrypt.h>
#  include <ncrypt.h>
#endif

namespace ithaca::crypto {

namespace {

constexpr std::string_view       kSlotDomain    = "ithaca-platform-device-keys/v1";
constexpr std::array<uint8_t, 8> kEnvelopeMagic = {'I', 'T', 'H', 'P', 'D', 'K', 'V', '1'};

enum class BackendId : uint8_t {
    MacosSecureEnclave = 1,
    MacosKeychain      = 2,
    WindowsTpm         = 3,
    WindowsCng         = 4,
    LinuxKeyring       = 5,
    Software           = 6,
};

constexpr uint8_t kFlagNativeHandle   = 0x00;
constexpr uint8_t kFlagWrappedScalars = 0x01;

// Hlavicka: magic (8) + backend (1) + flags (1) + reserved (2) + signing_pub (65) + agreement_pub (65) = 142 B.
constexpr size_t kHeaderSize         = 8 + 1 + 1 + 2 + kP256PublicKeySize + kP256PublicKeySize;
constexpr size_t kNativeEnvelopeSize = kHeaderSize + kSha256Size;                                      // 174 B
constexpr size_t kScalarBlobSize     = 2 * kP256PrivateKeySize;                                        // 64 B
constexpr size_t kWrappedEnvelopeSize = kHeaderSize + kAeadNonceSize + kScalarBlobSize + kAeadTagSize; // 234 B

const char* backendKindName(BackendId id) noexcept {
    switch (id) {
        case BackendId::MacosSecureEnclave: return "macos_secure_enclave";
        case BackendId::MacosKeychain:      return "macos_keychain";
        case BackendId::WindowsTpm:         return "windows_tpm";
        case BackendId::WindowsCng:         return "windows_cng";
        case BackendId::LinuxKeyring:       return "linux_keyring";
        case BackendId::Software:           return "software";
    }
    return "unknown";
}

bool isValidBackendId(uint8_t raw, BackendId& out) noexcept {
    switch (raw) {
        case 1: out = BackendId::MacosSecureEnclave; return true;
        case 2: out = BackendId::MacosKeychain;      return true;
        case 3: out = BackendId::WindowsTpm;         return true;
        case 4: out = BackendId::WindowsCng;         return true;
        case 5: out = BackendId::LinuxKeyring;       return true;
        case 6: out = BackendId::Software;           return true;
        default: return false;
    }
}

Status validateOptions(const PlatformDeviceKeys::Options& options) {
    if (options.service_name.empty()) {
        return makeError(ErrorCode::InvalidArgument, "PlatformDeviceKeys: service_name must not be empty");
    }
    if (options.account_or_profile_id.empty()) {
        return makeError(ErrorCode::InvalidArgument,
                         "PlatformDeviceKeys: account_or_profile_id must not be empty");
    }
    if (options.metadata_dir.empty()) {
        return makeError(ErrorCode::InvalidArgument, "PlatformDeviceKeys: metadata_dir must not be empty");
    }
    return okStatus();
}

Result<std::filesystem::path> envelopePathFor(const PlatformDeviceKeys::Options& options,
                                              std::string&                       full_slot_hex) {
    Result<std::string> slot =
        detail::computeSlotIdHex(kSlotDomain, options.service_name, options.account_or_profile_id);
    if (!slot.ok()) return slot.error();
    full_slot_hex = slot.take();
    const std::string filename = ".ithaca_pdk_" + full_slot_hex.substr(0, 32) + ".bin";
    return detail::fsPathFromUtf8(options.metadata_dir) / detail::fsPathFromUtf8(filename);
}

std::vector<uint8_t> buildEnvelopeAad(BackendId                         backend,
                                      uint8_t                           flags,
                                      const PlatformDeviceKeys::Options& options,
                                      const P256PublicKey&              signing_pub,
                                      const P256PublicKey&              agreement_pub) {
    constexpr std::string_view kPrefix = "ithaca-pdk-envelope/v1";
    std::vector<uint8_t> aad;
    aad.reserve(kPrefix.size() + 3 + options.service_name.size() + 1 +
                options.account_or_profile_id.size() + 1 + signing_pub.size() + agreement_pub.size());
    aad.insert(aad.end(), kPrefix.begin(), kPrefix.end());
    aad.push_back(0);
    aad.push_back(static_cast<uint8_t>(backend));
    aad.push_back(flags);
    aad.insert(aad.end(), options.service_name.begin(), options.service_name.end());
    aad.push_back(0);
    aad.insert(aad.end(), options.account_or_profile_id.begin(), options.account_or_profile_id.end());
    aad.push_back(0);
    aad.insert(aad.end(), signing_pub.begin(), signing_pub.end());
    aad.insert(aad.end(), agreement_pub.begin(), agreement_pub.end());
    return aad;
}

void writeHeaderBytes(std::vector<uint8_t>& out,
                      BackendId             backend,
                      uint8_t               flags,
                      const P256PublicKey&  signing_pub,
                      const P256PublicKey&  agreement_pub) {
    out.insert(out.end(), kEnvelopeMagic.begin(), kEnvelopeMagic.end());
    out.push_back(static_cast<uint8_t>(backend));
    out.push_back(flags);
    out.push_back(0);
    out.push_back(0);
    out.insert(out.end(), signing_pub.begin(), signing_pub.end());
    out.insert(out.end(), agreement_pub.begin(), agreement_pub.end());
}

struct ParsedEnvelopeHeader {
    BackendId     backend = BackendId::Software;
    uint8_t       flags   = 0;
    P256PublicKey signing_pub{};
    P256PublicKey agreement_pub{};
};

Result<ParsedEnvelopeHeader> parseEnvelopeHeader(ByteView raw) {
    if (raw.size() < kHeaderSize ||
        !std::equal(kEnvelopeMagic.begin(), kEnvelopeMagic.end(), raw.begin())) {
        return makeError(ErrorCode::Format, "PlatformDeviceKeys: invalid device key envelope header");
    }
    ParsedEnvelopeHeader hdr;
    if (!isValidBackendId(raw[8], hdr.backend)) {
        return makeError(ErrorCode::Unsupported, "PlatformDeviceKeys: unknown backend id in envelope");
    }
    hdr.flags = raw[9];
    if (raw[10] != 0 || raw[11] != 0) {
        return makeError(ErrorCode::Format, "PlatformDeviceKeys: non-zero reserved header bytes");
    }
    Result<P256PublicKey> sign_pub = p256ParsePublicKey(raw.subspan(12, kP256PublicKeySize));
    if (!sign_pub.ok()) {
        return makeError(ErrorCode::VerificationFailed,
                         "PlatformDeviceKeys: corrupted signing public key in envelope");
    }
    Result<P256PublicKey> agree_pub =
        p256ParsePublicKey(raw.subspan(12 + kP256PublicKeySize, kP256PublicKeySize));
    if (!agree_pub.ok()) {
        return makeError(ErrorCode::VerificationFailed,
                         "PlatformDeviceKeys: corrupted key-agreement public key in envelope");
    }
    hdr.signing_pub = sign_pub.value();
    hdr.agreement_pub = agree_pub.value();
    return hdr;
}

Result<std::vector<uint8_t>> encodeNativeMarkerEnvelope(BackendId                          backend,
                                                        const PlatformDeviceKeys::Options& options,
                                                        const P256PublicKey&               signing_pub,
                                                        const P256PublicKey&               agreement_pub) {
    const std::vector<uint8_t> aad =
        buildEnvelopeAad(backend, kFlagNativeHandle, options, signing_pub, agreement_pub);
    Result<Sha256Digest> digest = sha256(aad);
    if (!digest.ok()) return digest.error();

    std::vector<uint8_t> out;
    out.reserve(kNativeEnvelopeSize);
    writeHeaderBytes(out, backend, kFlagNativeHandle, signing_pub, agreement_pub);
    out.insert(out.end(), digest.value().begin(), digest.value().end());
    return out;
}

Status verifyNativeMarkerEnvelope(const ParsedEnvelopeHeader&        hdr,
                                  const PlatformDeviceKeys::Options& options,
                                  ByteView                           raw) {
    if (hdr.flags != kFlagNativeHandle || raw.size() != kNativeEnvelopeSize) {
        return makeError(ErrorCode::Format, "PlatformDeviceKeys: invalid native key marker size");
    }
    const std::vector<uint8_t> aad =
        buildEnvelopeAad(hdr.backend, kFlagNativeHandle, options, hdr.signing_pub, hdr.agreement_pub);
    Result<Sha256Digest> digest = sha256(aad);
    if (!digest.ok()) return digest.error();
    if (!constantTimeEqual(digest.value(), raw.subspan(kHeaderSize, kSha256Size))) {
        return makeError(ErrorCode::VerificationFailed,
                         "PlatformDeviceKeys: native key marker integrity check failed");
    }
    return okStatus();
}

Result<SecretBytes> deriveSoftwareWrapKey(ByteView nonce, ByteView aad) {
    constexpr std::string_view kIkm = "ithaca-software-fallback-wrap/v1";
    return hkdfSha256(nonce, ByteView(reinterpret_cast<const uint8_t*>(kIkm.data()), kIkm.size()), aad,
                      kAeadKeySize);
}

Result<std::vector<uint8_t>> encodeWrappedScalarsEnvelope(BackendId                          backend,
                                                          const PlatformDeviceKeys::Options& options,
                                                          const P256KeyPair&                 signing,
                                                          const P256KeyPair&                 agreement,
                                                          ByteView                           kek_or_empty_for_sw) {
    std::array<uint8_t, kAeadNonceSize> nonce{};
    if (const Status st = randomBytes(nonce); !st.ok()) return st;

    const std::vector<uint8_t> aad = buildEnvelopeAad(backend, kFlagWrappedScalars, options,
                                                      signing.public_key, agreement.public_key);
    SecretBytes effective_kek;
    if (backend == BackendId::Software) {
        Result<SecretBytes> sw_kek = deriveSoftwareWrapKey(nonce, aad);
        if (!sw_kek.ok()) return sw_kek.error();
        effective_kek = std::move(sw_kek.value());
    } else {
        if (kek_or_empty_for_sw.size() != kAeadKeySize) {
            return makeError(ErrorCode::Internal, "PlatformDeviceKeys: KEK must be 32 bytes");
        }
        effective_kek = SecretBytes(kek_or_empty_for_sw);
    }

    SecretBytes scalars(kScalarBlobSize);
    std::memcpy(scalars.data(), signing.private_key.data(), kP256PrivateKeySize);
    std::memcpy(scalars.data() + kP256PrivateKeySize, agreement.private_key.data(), kP256PrivateKeySize);

    Result<std::vector<uint8_t>> ct =
        aeadSeal(AeadAlgorithm::Aes256Gcm, effective_kek.view(), nonce, aad, scalars.view());
    if (!ct.ok()) return ct.error();

    std::vector<uint8_t> out;
    out.reserve(kWrappedEnvelopeSize);
    writeHeaderBytes(out, backend, kFlagWrappedScalars, signing.public_key, agreement.public_key);
    out.insert(out.end(), nonce.begin(), nonce.end());
    out.insert(out.end(), ct.value().begin(), ct.value().end());
    return out;
}

struct UnwrappedKeyPairs {
    P256KeyPair signing;
    P256KeyPair agreement;
};

Result<UnwrappedKeyPairs> decodeWrappedScalarsEnvelope(const ParsedEnvelopeHeader&        hdr,
                                                       const PlatformDeviceKeys::Options& options,
                                                       ByteView                           raw,
                                                       ByteView                           kek_or_empty_for_sw) {
    if (hdr.flags != kFlagWrappedScalars || raw.size() != kWrappedEnvelopeSize) {
        return makeError(ErrorCode::Format, "PlatformDeviceKeys: invalid wrapped key envelope size");
    }
    const ByteView nonce = raw.subspan(kHeaderSize, kAeadNonceSize);
    const ByteView ct = raw.subspan(kHeaderSize + kAeadNonceSize);
    const std::vector<uint8_t> aad =
        buildEnvelopeAad(hdr.backend, kFlagWrappedScalars, options, hdr.signing_pub, hdr.agreement_pub);

    SecretBytes effective_kek;
    if (hdr.backend == BackendId::Software) {
        Result<SecretBytes> sw_kek = deriveSoftwareWrapKey(nonce, aad);
        if (!sw_kek.ok()) return sw_kek.error();
        effective_kek = std::move(sw_kek.value());
    } else {
        if (kek_or_empty_for_sw.size() != kAeadKeySize) {
            return makeError(ErrorCode::Internal, "PlatformDeviceKeys: KEK must be 32 bytes");
        }
        effective_kek = SecretBytes(kek_or_empty_for_sw);
    }

    Result<SecretBytes> opened =
        aeadOpen(AeadAlgorithm::Aes256Gcm, effective_kek.view(), nonce, aad, ct);
    if (!opened.ok()) return opened.error();
    if (opened.value().size() != kScalarBlobSize) {
        return makeError(ErrorCode::VerificationFailed, "PlatformDeviceKeys: invalid unwrapped scalar size");
    }

    Result<P256KeyPair> signing =
        p256KeyPairFromPrivateKey(opened.value().view().first(kP256PrivateKeySize));
    if (!signing.ok()) {
        return makeError(ErrorCode::VerificationFailed, "PlatformDeviceKeys: invalid unwrapped signing key");
    }
    Result<P256KeyPair> agreement =
        p256KeyPairFromPrivateKey(opened.value().view().subspan(kP256PrivateKeySize));
    if (!agreement.ok()) {
        return makeError(ErrorCode::VerificationFailed,
                         "PlatformDeviceKeys: invalid unwrapped key-agreement key");
    }
    if (!constantTimeEqual(signing.value().public_key, hdr.signing_pub) ||
        !constantTimeEqual(agreement.value().public_key, hdr.agreement_pub)) {
        return makeError(ErrorCode::VerificationFailed,
                         "PlatformDeviceKeys: public keys do not match unwrapped private keys");
    }

    UnwrappedKeyPairs out;
    out.signing = signing.take();
    out.agreement = agreement.take();
    return out;
}

#if defined(__APPLE__)

template <typename Ref>
class CfOwned {
public:
    explicit CfOwned(Ref ref = nullptr) noexcept : ref_(ref) {}
    ~CfOwned() {
        if (ref_ != nullptr) CFRelease(ref_);
    }
    CfOwned(CfOwned&& other) noexcept : ref_(std::exchange(other.ref_, nullptr)) {}
    CfOwned& operator=(CfOwned&& other) noexcept {
        if (this != &other) {
            reset();
            ref_ = std::exchange(other.ref_, nullptr);
        }
        return *this;
    }
    CfOwned(const CfOwned&) = delete;
    CfOwned& operator=(const CfOwned&) = delete;

    void reset() noexcept {
        if (ref_ != nullptr) {
            CFRelease(ref_);
            ref_ = nullptr;
        }
    }
    Ref  get() const noexcept { return ref_; }
    Ref* out() noexcept {
        reset();
        return &ref_;
    }
    explicit operator bool() const noexcept { return ref_ != nullptr; }

private:
    Ref ref_ = nullptr;
};

std::string cfErrorText(CFErrorRef err, long* code_out = nullptr) {
    if (err == nullptr) {
        if (code_out != nullptr) *code_out = 0;
        return "unknown CFError";
    }
    const long code = static_cast<long>(CFErrorGetCode(err));
    if (code_out != nullptr) *code_out = code;
    const CfOwned<CFStringRef> desc(CFErrorCopyDescription(err));
    char buf[512] = {};
    if (desc && CFStringGetCString(desc.get(), buf, sizeof(buf), kCFStringEncodingUTF8)) {
        return std::string(buf) + " (code " + std::to_string(code) + ")";
    }
    return "CFError code " + std::to_string(code);
}

bool isSecureEnclaveUnavailableCode(long code) noexcept {
    // -34018 = errSecMissingEntitlement (CLI / CTest / ad-hoc binarka bez Apple provisioning profilu),
    // -4 = errSecUnimplemented, -50 = errSecParam, -25291 = errSecNotAvailable, -25303 = errSecNoSuchAttr.
    return code == -34018 || code == errSecUnimplemented || code == errSecParam ||
           code == errSecNotAvailable || code == errSecNoSuchAttr;
}

std::string macosKekAccount(const std::string& slot_hex) { return "ithaca.pdk.kek.v1:" + slot_hex; }
std::string macosSeSignTag(const std::string& slot_hex) { return "ithaca.pdk.se.sign.v1:" + slot_hex; }
std::string macosSeAgreeTag(const std::string& slot_hex) { return "ithaca.pdk.se.agree.v1:" + slot_hex; }

CfOwned<CFDataRef> makeTagData(std::string_view tag) {
    return CfOwned<CFDataRef>(
        CFDataCreate(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(tag.data()),
                     static_cast<CFIndex>(tag.size())));
}

// Hleda existujici klic v Secure Enclave podle tagu.
// Vraci: Ok(SecKeyRef), NotFound, Unsupported (chybi entitlement -34018), nebo Device.
Result<CfOwned<SecKeyRef>> loadSecureEnclaveKey(std::string_view tag) {
    const CfOwned<CFDataRef> tag_data = makeTagData(tag);
    if (!tag_data) return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");

    CfOwned<CFMutableDictionaryRef> query(
        CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
                                  &kCFTypeDictionaryKeyCallBacks,
                                  &kCFTypeDictionaryValueCallBacks));
    if (!query) return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");
    CFDictionarySetValue(query.get(), kSecClass, kSecClassKey);
    CFDictionarySetValue(query.get(), kSecAttrKeyType, kSecAttrKeyTypeECSECPrimeRandom);
    CFDictionarySetValue(query.get(), kSecAttrTokenID, kSecAttrTokenIDSecureEnclave);
    CFDictionarySetValue(query.get(), kSecAttrApplicationTag, tag_data.get());
    CFDictionarySetValue(query.get(), kSecReturnRef, kCFBooleanTrue);
    CFDictionarySetValue(query.get(), kSecMatchLimit, kSecMatchLimitOne);

    CFTypeRef result_ref = nullptr;
    const OSStatus st = SecItemCopyMatching(query.get(), &result_ref);
    if (st == errSecItemNotFound) {
        return makeError(ErrorCode::NotFound, "macos_secure_enclave: key not found");
    }
    if (isSecureEnclaveUnavailableCode(static_cast<long>(st))) {
        return makeError(ErrorCode::Unsupported,
                         "macos_secure_enclave: unavailable or missing entitlement (OSStatus " +
                             std::to_string(static_cast<long>(st)) + ")");
    }
    if (st != errSecSuccess || result_ref == nullptr) {
        if (result_ref != nullptr) CFRelease(result_ref);
        return makeError(ErrorCode::Device,
                         "macos_secure_enclave: SecItemCopyMatching failed (OSStatus " +
                             std::to_string(static_cast<long>(st)) + ")");
    }
    if (CFGetTypeID(result_ref) != SecKeyGetTypeID()) {
        CFRelease(result_ref);
        return makeError(ErrorCode::Format, "macos_secure_enclave: returned object is not SecKeyRef");
    }
    return CfOwned<SecKeyRef>(static_cast<SecKeyRef>(const_cast<void*>(result_ref)));
}

Status deleteSecureEnclaveKey(std::string_view tag, bool must_have_entitlement) {
    const CfOwned<CFDataRef> tag_data = makeTagData(tag);
    if (!tag_data) return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");

    CfOwned<CFMutableDictionaryRef> query(
        CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
                                  &kCFTypeDictionaryKeyCallBacks,
                                  &kCFTypeDictionaryValueCallBacks));
    if (!query) return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");
    CFDictionarySetValue(query.get(), kSecClass, kSecClassKey);
    CFDictionarySetValue(query.get(), kSecAttrKeyType, kSecAttrKeyTypeECSECPrimeRandom);
    CFDictionarySetValue(query.get(), kSecAttrTokenID, kSecAttrTokenIDSecureEnclave);
    CFDictionarySetValue(query.get(), kSecAttrApplicationTag, tag_data.get());

    const OSStatus st = SecItemDelete(query.get());
    if (st == errSecSuccess || st == errSecItemNotFound) return okStatus();
    if (!must_have_entitlement && isSecureEnclaveUnavailableCode(static_cast<long>(st))) {
        return okStatus();
    }
    return makeError(ErrorCode::Device,
                     "macos_secure_enclave: SecItemDelete failed (OSStatus " +
                         std::to_string(static_cast<long>(st)) + ")");
}

Result<CfOwned<SecKeyRef>> createSecureEnclaveKey(std::string_view tag) {
    const CfOwned<CFDataRef> tag_data = makeTagData(tag);
    int key_bits = 256;
    const CfOwned<CFNumberRef> bits_num(CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &key_bits));
    if (!tag_data || !bits_num) {
        return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");
    }

    CfOwned<CFErrorRef> ac_err;
    const CfOwned<SecAccessControlRef> access(
        SecAccessControlCreateWithFlags(kCFAllocatorDefault,
                                        kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly,
                                        kSecAccessControlPrivateKeyUsage,
                                        ac_err.out()));
    if (!access) {
        long code = 0;
        const std::string text = cfErrorText(ac_err.get(), &code);
        return makeError(isSecureEnclaveUnavailableCode(code) ? ErrorCode::Unsupported : ErrorCode::Device,
                         "macos_secure_enclave: SecAccessControlCreateWithFlags failed: " + text);
    }

    CfOwned<CFMutableDictionaryRef> priv_attrs(
        CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
                                  &kCFTypeDictionaryKeyCallBacks,
                                  &kCFTypeDictionaryValueCallBacks));
    CfOwned<CFMutableDictionaryRef> attrs(
        CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
                                  &kCFTypeDictionaryKeyCallBacks,
                                  &kCFTypeDictionaryValueCallBacks));
    if (!priv_attrs || !attrs) {
        return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");
    }

    CFDictionarySetValue(priv_attrs.get(), kSecAttrIsPermanent, kCFBooleanTrue);
    CFDictionarySetValue(priv_attrs.get(), kSecAttrApplicationTag, tag_data.get());
    CFDictionarySetValue(priv_attrs.get(), kSecAttrAccessControl, access.get());

    CFDictionarySetValue(attrs.get(), kSecAttrKeyType, kSecAttrKeyTypeECSECPrimeRandom);
    CFDictionarySetValue(attrs.get(), kSecAttrKeySizeInBits, bits_num.get());
    CFDictionarySetValue(attrs.get(), kSecAttrTokenID, kSecAttrTokenIDSecureEnclave);
    CFDictionarySetValue(attrs.get(), kSecPrivateKeyAttrs, priv_attrs.get());

    CfOwned<CFErrorRef> key_err;
    CfOwned<SecKeyRef> priv_key(SecKeyCreateRandomKey(attrs.get(), key_err.out()));
    if (!priv_key) {
        long code = 0;
        const std::string text = cfErrorText(key_err.get(), &code);
        return makeError(isSecureEnclaveUnavailableCode(code) ? ErrorCode::Unsupported : ErrorCode::Device,
                         "macos_secure_enclave: SecKeyCreateRandomKey failed: " + text);
    }
    return priv_key;
}

Result<P256PublicKey> extractSecKeyPublicKey(SecKeyRef priv_key) {
    const CfOwned<SecKeyRef> pub_key(SecKeyCopyPublicKey(priv_key));
    if (!pub_key) {
        return makeError(ErrorCode::Device, "macos_secure_enclave: SecKeyCopyPublicKey returned null");
    }
    CfOwned<CFErrorRef> err;
    const CfOwned<CFDataRef> data(SecKeyCopyExternalRepresentation(pub_key.get(), err.out()));
    if (!data) {
        return makeError(ErrorCode::Device,
                         "macos_secure_enclave: SecKeyCopyExternalRepresentation failed: " +
                             cfErrorText(err.get()));
    }
    const ByteView view(CFDataGetBytePtr(data.get()), static_cast<size_t>(CFDataGetLength(data.get())));
    return p256ParsePublicKey(view);
}

Result<P256Signature> signWithSecKey(SecKeyRef priv_key, ByteView message) {
    const CfOwned<CFDataRef> msg_data(
        CFDataCreate(kCFAllocatorDefault, message.empty() ? reinterpret_cast<const UInt8*>("") : message.data(),
                     static_cast<CFIndex>(message.size())));
    if (!msg_data) return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");

    CfOwned<CFErrorRef> err;
    const CfOwned<CFDataRef> der_sig(
        SecKeyCreateSignature(priv_key, kSecKeyAlgorithmECDSASignatureMessageX962SHA256,
                              msg_data.get(), err.out()));
    if (!der_sig) {
        return makeError(ErrorCode::Device,
                         "macos_secure_enclave: SecKeyCreateSignature failed: " + cfErrorText(err.get()));
    }
    const ByteView der_view(CFDataGetBytePtr(der_sig.get()),
                            static_cast<size_t>(CFDataGetLength(der_sig.get())));
    return p256DerToRaw64LowS(der_view);
}

Result<SecretBytes> agreeWithSecKey(SecKeyRef priv_key, ByteView peer_public_key) {
    Result<P256PublicKey> validated = p256ParsePublicKey(peer_public_key);
    if (!validated.ok()) return validated.error();

    const CfOwned<CFDataRef> peer_data(
        CFDataCreate(kCFAllocatorDefault, validated.value().data(),
                     static_cast<CFIndex>(validated.value().size())));
    int key_bits = 256;
    const CfOwned<CFNumberRef> bits_num(CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &key_bits));
    CfOwned<CFMutableDictionaryRef> pub_attrs(
        CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
                                  &kCFTypeDictionaryKeyCallBacks,
                                  &kCFTypeDictionaryValueCallBacks));
    CfOwned<CFMutableDictionaryRef> params(
        CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
                                  &kCFTypeDictionaryKeyCallBacks,
                                  &kCFTypeDictionaryValueCallBacks));
    if (!peer_data || !bits_num || !pub_attrs || !params) {
        return makeError(ErrorCode::Internal, "macos_secure_enclave: out of memory");
    }
    CFDictionarySetValue(pub_attrs.get(), kSecAttrKeyType, kSecAttrKeyTypeECSECPrimeRandom);
    CFDictionarySetValue(pub_attrs.get(), kSecAttrKeyClass, kSecAttrKeyClassPublic);
    CFDictionarySetValue(pub_attrs.get(), kSecAttrKeySizeInBits, bits_num.get());

    CfOwned<CFErrorRef> import_err;
    const CfOwned<SecKeyRef> peer_key(
        SecKeyCreateWithData(peer_data.get(), pub_attrs.get(), import_err.out()));
    if (!peer_key) {
        return makeError(ErrorCode::InvalidArgument,
                         "macos_secure_enclave: invalid peer public key: " + cfErrorText(import_err.get()));
    }

    CfOwned<CFErrorRef> agree_err;
    const CfOwned<CFDataRef> shared_data(
        SecKeyCopyKeyExchangeResult(priv_key, kSecKeyAlgorithmECDHKeyExchangeStandard,
                                    peer_key.get(), params.get(), agree_err.out()));
    if (!shared_data) {
        return makeError(ErrorCode::Device,
                         "macos_secure_enclave: SecKeyCopyKeyExchangeResult failed: " +
                             cfErrorText(agree_err.get()));
    }
    if (static_cast<size_t>(CFDataGetLength(shared_data.get())) != kP256SharedSecretSize) {
        return makeError(ErrorCode::Internal, "macos_secure_enclave: unexpected ECDH output size");
    }
    return SecretBytes(ByteView(CFDataGetBytePtr(shared_data.get()), kP256SharedSecretSize));
}

#elif defined(_WIN32)

struct NcryptProviderGuard {
    NCRYPT_PROV_HANDLE handle = 0;
    ~NcryptProviderGuard() {
        if (handle != 0) (void)NCryptFreeObject(handle);
    }
    NcryptProviderGuard() noexcept = default;
    NcryptProviderGuard(NcryptProviderGuard&& other) noexcept
        : handle(std::exchange(other.handle, 0)) {}
    NcryptProviderGuard& operator=(NcryptProviderGuard&& other) noexcept {
        if (this != &other) {
            if (handle != 0) (void)NCryptFreeObject(handle);
            handle = std::exchange(other.handle, 0);
        }
        return *this;
    }
    NcryptProviderGuard(const NcryptProviderGuard&) = delete;
    NcryptProviderGuard& operator=(const NcryptProviderGuard&) = delete;
};

struct NcryptKeyGuard {
    NCRYPT_KEY_HANDLE handle = 0;
    ~NcryptKeyGuard() { reset(); }
    NcryptKeyGuard() noexcept = default;
    NcryptKeyGuard(NcryptKeyGuard&& other) noexcept : handle(std::exchange(other.handle, 0)) {}
    NcryptKeyGuard& operator=(NcryptKeyGuard&& other) noexcept {
        if (this != &other) {
            reset();
            handle = std::exchange(other.handle, 0);
        }
        return *this;
    }
    NcryptKeyGuard(const NcryptKeyGuard&) = delete;
    NcryptKeyGuard& operator=(const NcryptKeyGuard&) = delete;

    void reset() noexcept {
        if (handle != 0) {
            (void)NCryptFreeObject(handle);
            handle = 0;
        }
    }
};

struct NcryptSecretGuard {
    NCRYPT_SECRET_HANDLE handle = 0;
    ~NcryptSecretGuard() {
        if (handle != 0) (void)NCryptFreeObject(handle);
    }
};

std::wstring wideAscii(std::string_view ascii) {
    return std::wstring(ascii.begin(), ascii.end());
}

std::wstring windowsSignKeyName(const std::string& slot_hex) {
    return L"ithaca.pdk.sign.v1." + wideAscii(slot_hex);
}

std::wstring windowsAgreeKeyName(const std::string& slot_hex) {
    return L"ithaca.pdk.agree.v1." + wideAscii(slot_hex);
}

std::string ncryptStatusHex(SECURITY_STATUS st) {
    char buf[32] = {};
    std::snprintf(buf, sizeof(buf), "0x%08lX", static_cast<unsigned long>(st));
    return std::string(buf);
}

bool isTpmProviderUnavailable(SECURITY_STATUS st) noexcept {
    return st == NTE_DEVICE_NOT_READY || st == NTE_PROV_TYPE_NOT_DEF ||
           st == NTE_NOT_SUPPORTED || st == NTE_BAD_PROVIDER || st == NTE_INVALID_PARAMETER;
}

bool isNcryptKeyNotFound(SECURITY_STATUS st) noexcept {
    return st == NTE_BAD_KEYSET || st == NTE_NOT_FOUND;
}

Result<P256PublicKey> exportNcryptPublicKey(NCRYPT_KEY_HANDLE key) {
    std::array<uint8_t, sizeof(BCRYPT_ECCKEY_BLOB) + 64> blob{};
    DWORD out_len = 0;
    const SECURITY_STATUS st =
        NCryptExportKey(key, 0, BCRYPT_ECCPUBLIC_BLOB, nullptr, blob.data(),
                        static_cast<DWORD>(blob.size()), &out_len, NCRYPT_SILENT_FLAG);
    if (st != ERROR_SUCCESS || out_len != blob.size()) {
        return makeError(ErrorCode::Device,
                         "windows_ncrypt: NCryptExportKey failed (" + ncryptStatusHex(st) + ")");
    }
    const auto* hdr = reinterpret_cast<const BCRYPT_ECCKEY_BLOB*>(blob.data());
    if (hdr->cbKey != 32) {
        return makeError(ErrorCode::Format, "windows_ncrypt: unexpected ECC cbKey");
    }
    P256PublicKey pub{};
    pub[0] = 0x04;
    std::memcpy(pub.data() + 1, blob.data() + sizeof(BCRYPT_ECCKEY_BLOB), 64);
    return p256ParsePublicKey(pub);
}

Result<P256Signature> signWithNcrypt(NCRYPT_KEY_HANDLE sign_key, ByteView message) {
    Result<Sha256Digest> digest = sha256(message);
    if (!digest.ok()) return digest.error();

    P256Signature raw_sig{};
    DWORD out_len = 0;
    const SECURITY_STATUS st =
        NCryptSignHash(sign_key, nullptr, const_cast<PBYTE>(digest.value().data()),
                       static_cast<DWORD>(digest.value().size()), raw_sig.data(),
                       static_cast<DWORD>(raw_sig.size()), &out_len, NCRYPT_SILENT_FLAG);
    if (st != ERROR_SUCCESS || out_len != raw_sig.size()) {
        return makeError(ErrorCode::Device,
                         "windows_ncrypt: NCryptSignHash failed (" + ncryptStatusHex(st) + ")");
    }
    return p256NormalizeLowS(raw_sig);
}

Result<SecretBytes> agreeWithNcrypt(NCRYPT_PROV_HANDLE prov,
                                    NCRYPT_KEY_HANDLE  agree_key,
                                    ByteView           peer_public_key) {
    Result<P256PublicKey> validated = p256ParsePublicKey(peer_public_key);
    if (!validated.ok()) return validated.error();

    std::array<uint8_t, sizeof(BCRYPT_ECCKEY_BLOB) + 64> blob{};
    auto* hdr = reinterpret_cast<BCRYPT_ECCKEY_BLOB*>(blob.data());
    hdr->dwMagic = BCRYPT_ECDH_PUBLIC_P256_MAGIC;
    hdr->cbKey = 32;
    std::memcpy(blob.data() + sizeof(BCRYPT_ECCKEY_BLOB), validated.value().data() + 1, 64);

    NcryptKeyGuard peer_handle;
    SECURITY_STATUS st =
        NCryptImportKey(prov, 0, BCRYPT_ECCPUBLIC_BLOB, nullptr, &peer_handle.handle,
                        blob.data(), static_cast<DWORD>(blob.size()), NCRYPT_SILENT_FLAG);
    if (st != ERROR_SUCCESS) {
        return makeError(ErrorCode::Device,
                         "windows_ncrypt: NCryptImportKey failed (" + ncryptStatusHex(st) + ")");
    }

    NcryptSecretGuard secret_handle;
    st = NCryptSecretAgreement(agree_key, peer_handle.handle, &secret_handle.handle, NCRYPT_SILENT_FLAG);
    if (st != ERROR_SUCCESS) {
        return makeError(ErrorCode::Device,
                         "windows_ncrypt: NCryptSecretAgreement failed (" + ncryptStatusHex(st) + ")");
    }

    SecretBytes shared(kP256SharedSecretSize);
    DWORD derived_len = 0;
    st = NCryptDeriveKey(secret_handle.handle, BCRYPT_KDF_RAW_SECRET, nullptr, shared.data(),
                         static_cast<DWORD>(shared.size()), &derived_len, 0);
    if (st != ERROR_SUCCESS || derived_len != kP256SharedSecretSize) {
        return makeError(ErrorCode::Device,
                         "windows_ncrypt: NCryptDeriveKey(BCRYPT_KDF_RAW_SECRET) failed (" +
                             ncryptStatusHex(st) + ")");
    }
    // BCRYPT_KDF_RAW_SECRET vraci surovy sekret v little-endian poradi; protokol i RFC 5903 vyzaduji big-endian.
    std::reverse(shared.data(), shared.data() + shared.size());
    return shared;
}

void deleteNcryptKeyIfPresent(LPCWSTR provider_name, const std::wstring& key_name) {
    NcryptProviderGuard prov;
    if (NCryptOpenStorageProvider(&prov.handle, provider_name, 0) != ERROR_SUCCESS) return;
    NCRYPT_KEY_HANDLE key = 0;
    if (NCryptOpenKey(prov.handle, &key, key_name.c_str(), 0, NCRYPT_SILENT_FLAG) == ERROR_SUCCESS &&
        key != 0) {
        // NCryptDeleteKey uvolni handle klice samo.
        (void)NCryptDeleteKey(key, NCRYPT_SILENT_FLAG);
    }
}

#elif defined(__linux__)

std::string linuxPdkKeyringDesc(const std::string& slot_hex) {
    return "ithaca.pdk.kek.v1:" + slot_hex;
}

#endif

}  // namespace

struct PlatformDeviceKeys::Impl {
    mutable std::mutex mutex;
    Options            options;
    std::string        slot_hex;
    std::filesystem::path envelope_path;
    BackendId          backend = BackendId::Software;
    bool               created = false;
    bool               deleted = false;

    P256PublicKey signing_pub{};
    P256PublicKey agreement_pub{};

    // Pro obalkova uloziste (MacosKeychain, LinuxKeyring, Software); vynuluje se pri zaniku i deleteKeys().
    SecretBytes signing_priv;
    SecretBytes agreement_priv;

#if defined(__APPLE__)
    CfOwned<SecKeyRef> se_sign_key;
    CfOwned<SecKeyRef> se_agree_key;
#elif defined(_WIN32)
    NcryptProviderGuard ncrypt_prov;
    NcryptKeyGuard      ncrypt_sign_key;
    NcryptKeyGuard      ncrypt_agree_key;
#endif
};

PlatformDeviceKeys::PlatformDeviceKeys(std::unique_ptr<Impl> impl) noexcept
    : impl_(std::move(impl)) {}

PlatformDeviceKeys::~PlatformDeviceKeys() = default;

Result<std::string> PlatformDeviceKeys::profileIdFromDirectory(std::string_view profile_dir) {
    if (profile_dir.empty()) {
        return makeError(ErrorCode::InvalidArgument,
                         "PlatformDeviceKeys::profileIdFromDirectory: profile_dir must not be empty");
    }
    const std::filesystem::path raw = detail::fsPathFromUtf8(profile_dir);
    std::error_code ec;
    std::filesystem::path canonical = std::filesystem::weakly_canonical(raw, ec);
    if (ec || canonical.empty()) {
        canonical = std::filesystem::absolute(raw, ec);
        if (ec || canonical.empty()) canonical = raw;
        canonical = canonical.lexically_normal();
    }
    const std::string utf8 = detail::utf8FromFsPath(canonical);
    Result<Sha256Digest> digest =
        sha256(ByteView(reinterpret_cast<const uint8_t*>(utf8.data()), utf8.size()));
    if (!digest.ok()) return digest.error();
    return detail::toHexLower(digest.value());
}

Status PlatformDeviceKeys::deleteKeys(const Options& options) {
    if (const Status valid = validateOptions(options); !valid.ok()) return valid;
    std::string slot_hex;
    Result<std::filesystem::path> env_path = envelopePathFor(options, slot_hex);
    if (!env_path.ok()) return env_path.error();

    // Zjisti, zda existujici obalka explicitne ukazuje na Secure Enclave / TPM / CNG.
    BackendId recorded_backend = BackendId::Software;
    bool has_recorded_backend = false;
    Result<std::vector<uint8_t>> existing_raw = detail::readPrivateEnvelopeChecked(env_path.value());
    if (existing_raw.ok()) {
        Result<ParsedEnvelopeHeader> hdr = parseEnvelopeHeader(existing_raw.value());
        if (hdr.ok()) {
            recorded_backend = hdr.value().backend;
            has_recorded_backend = true;
        }
    }
    (void)has_recorded_backend;
    (void)recorded_backend;

    Status first_err = okStatus();

#if defined(__APPLE__)
    const bool must_have_se = has_recorded_backend && recorded_backend == BackendId::MacosSecureEnclave;
    if (const Status st = deleteSecureEnclaveKey(macosSeSignTag(slot_hex), must_have_se);
        !st.ok() && first_err.ok()) {
        first_err = st;
    }
    if (const Status st = deleteSecureEnclaveKey(macosSeAgreeTag(slot_hex), must_have_se);
        !st.ok() && first_err.ok()) {
        first_err = st;
    }
    if (const Status st =
            detail::macosKeychainDeleteGenericPassword(options.service_name, macosKekAccount(slot_hex));
        !st.ok() && first_err.ok()) {
        first_err = st;
    }
#elif defined(_WIN32)
    deleteNcryptKeyIfPresent(MS_PLATFORM_CRYPTO_PROVIDER, windowsSignKeyName(slot_hex));
    deleteNcryptKeyIfPresent(MS_PLATFORM_CRYPTO_PROVIDER, windowsAgreeKeyName(slot_hex));
    deleteNcryptKeyIfPresent(MS_KEY_STORAGE_PROVIDER, windowsSignKeyName(slot_hex));
    deleteNcryptKeyIfPresent(MS_KEY_STORAGE_PROVIDER, windowsAgreeKeyName(slot_hex));
#elif defined(__linux__)
    const Status kr = detail::linuxKeyringDeleteUserKey(linuxPdkKeyringDesc(slot_hex));
    if (!kr.ok()) {
        // Unsupported (seccomp) ignorujeme jen tehdy, pokud obalka nebyla linux_keyring.
        if (!(kr.code == ErrorCode::Unsupported &&
              (!has_recorded_backend || recorded_backend != BackendId::LinuxKeyring)) &&
            first_err.ok()) {
            first_err = kr;
        }
    }
#endif

    if (const Status rm = detail::scrubAndRemoveFile(env_path.value()); !rm.ok() && first_err.ok()) {
        first_err = rm;
    }
    return first_err;
}

Result<std::unique_ptr<PlatformDeviceKeys>> PlatformDeviceKeys::open(const Options& options) {
    if (const Status valid = validateOptions(options); !valid.ok()) return valid;

    auto impl = std::make_unique<Impl>();
    impl->options = options;
    Result<std::filesystem::path> env_path = envelopePathFor(options, impl->slot_hex);
    if (!env_path.ok()) return env_path.error();
    impl->envelope_path = env_path.take();

    // 1. Zkontroluj, zda uz v metadata_dir existuje obalka / znacka klicu!
    Result<std::vector<uint8_t>> existing_env = detail::readPrivateEnvelopeChecked(impl->envelope_path);
    if (existing_env.ok()) {
        // REZIM NACTENI (LOAD): existujici identita se NIKDY nedegraduje ani neregeneruje!
        Result<ParsedEnvelopeHeader> hdr = parseEnvelopeHeader(existing_env.value());
        if (!hdr.ok()) return hdr.error();
        impl->backend = hdr.value().backend;
        impl->signing_pub = hdr.value().signing_pub;
        impl->agreement_pub = hdr.value().agreement_pub;

        if (impl->backend == BackendId::Software) {
            if (!options.allow_software_fallback) {
                return makeError(
                    ErrorCode::Unsupported,
                    "PlatformDeviceKeys: software fallback keys present but allow_software_fallback is false");
            }
            Result<UnwrappedKeyPairs> pairs =
                decodeWrappedScalarsEnvelope(hdr.value(), options, existing_env.value(), ByteView());
            if (!pairs.ok()) return pairs.error();
            impl->signing_priv = std::move(pairs.value().signing.private_key);
            impl->agreement_priv = std::move(pairs.value().agreement.private_key);
            return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));
        }

#if defined(__APPLE__)
        if (impl->backend == BackendId::MacosSecureEnclave) {
            if (const Status marker =
                    verifyNativeMarkerEnvelope(hdr.value(), options, existing_env.value());
                !marker.ok()) {
                return marker;
            }
            Result<CfOwned<SecKeyRef>> se_sign = loadSecureEnclaveKey(macosSeSignTag(impl->slot_hex));
            if (!se_sign.ok()) {
                return makeError(ErrorCode::Device,
                                 "macos_secure_enclave: failed to load existing signing key (" +
                                     se_sign.error().message + ")");
            }
            Result<CfOwned<SecKeyRef>> se_agree = loadSecureEnclaveKey(macosSeAgreeTag(impl->slot_hex));
            if (!se_agree.ok()) {
                return makeError(ErrorCode::Device,
                                 "macos_secure_enclave: failed to load existing key-agreement key (" +
                                     se_agree.error().message + ")");
            }
            Result<P256PublicKey> actual_sign = extractSecKeyPublicKey(se_sign.value().get());
            Result<P256PublicKey> actual_agree = extractSecKeyPublicKey(se_agree.value().get());
            if (!actual_sign.ok() || !actual_agree.ok() ||
                !constantTimeEqual(actual_sign.value(), impl->signing_pub) ||
                !constantTimeEqual(actual_agree.value(), impl->agreement_pub)) {
                return makeError(ErrorCode::VerificationFailed,
                                 "macos_secure_enclave: Secure Enclave public keys do not match profile marker");
            }
            impl->se_sign_key = se_sign.take();
            impl->se_agree_key = se_agree.take();
            return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));
        }

        if (impl->backend == BackendId::MacosKeychain) {
            Result<SecretBytes> kek = detail::macosKeychainLoadGenericPassword(
                options.service_name, macosKekAccount(impl->slot_hex));
            if (!kek.ok()) {
                if (kek.error().code == ErrorCode::NotFound) {
                    return makeError(
                        ErrorCode::Device,
                        "macos_keychain: KEK missing from Keychain for existing device key envelope");
                }
                return kek.error();
            }
            if (kek.value().size() != kAeadKeySize) {
                return makeError(ErrorCode::Format, "macos_keychain: KEK in Keychain has invalid length");
            }
            Result<UnwrappedKeyPairs> pairs =
                decodeWrappedScalarsEnvelope(hdr.value(), options, existing_env.value(), kek.value().view());
            if (!pairs.ok()) return pairs.error();
            impl->signing_priv = std::move(pairs.value().signing.private_key);
            impl->agreement_priv = std::move(pairs.value().agreement.private_key);
            return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));
        }

        return makeError(ErrorCode::Unsupported,
                         "PlatformDeviceKeys: envelope belongs to a non-macOS backend");

#elif defined(_WIN32)
        if (impl->backend != BackendId::WindowsTpm && impl->backend != BackendId::WindowsCng) {
            return makeError(ErrorCode::Unsupported,
                             "PlatformDeviceKeys: envelope belongs to a non-Windows backend");
        }
        if (const Status marker =
                verifyNativeMarkerEnvelope(hdr.value(), options, existing_env.value());
            !marker.ok()) {
            return marker;
        }
        const LPCWSTR prov_name = impl->backend == BackendId::WindowsTpm ? MS_PLATFORM_CRYPTO_PROVIDER
                                                                         : MS_KEY_STORAGE_PROVIDER;
        SECURITY_STATUS st = NCryptOpenStorageProvider(&impl->ncrypt_prov.handle, prov_name, 0);
        if (st != ERROR_SUCCESS) {
            return makeError(ErrorCode::Device,
                             std::string(backendKindName(impl->backend)) +
                                 ": NCryptOpenStorageProvider failed for existing keys (" +
                                 ncryptStatusHex(st) + ")");
        }
        st = NCryptOpenKey(impl->ncrypt_prov.handle, &impl->ncrypt_sign_key.handle,
                           windowsSignKeyName(impl->slot_hex).c_str(), 0, NCRYPT_SILENT_FLAG);
        if (st != ERROR_SUCCESS) {
            return makeError(ErrorCode::Device,
                             std::string(backendKindName(impl->backend)) +
                                 ": failed to open existing signing key (" + ncryptStatusHex(st) + ")");
        }
        st = NCryptOpenKey(impl->ncrypt_prov.handle, &impl->ncrypt_agree_key.handle,
                           windowsAgreeKeyName(impl->slot_hex).c_str(), 0, NCRYPT_SILENT_FLAG);
        if (st != ERROR_SUCCESS) {
            return makeError(ErrorCode::Device,
                             std::string(backendKindName(impl->backend)) +
                                 ": failed to open existing key-agreement key (" + ncryptStatusHex(st) + ")");
        }
        Result<P256PublicKey> actual_sign = exportNcryptPublicKey(impl->ncrypt_sign_key.handle);
        Result<P256PublicKey> actual_agree = exportNcryptPublicKey(impl->ncrypt_agree_key.handle);
        if (!actual_sign.ok() || !actual_agree.ok() ||
            !constantTimeEqual(actual_sign.value(), impl->signing_pub) ||
            !constantTimeEqual(actual_agree.value(), impl->agreement_pub)) {
            return makeError(ErrorCode::VerificationFailed,
                             "windows_ncrypt: KSP public keys do not match profile marker");
        }
        return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));

#elif defined(__linux__)
        if (impl->backend != BackendId::LinuxKeyring) {
            return makeError(ErrorCode::Unsupported,
                             "PlatformDeviceKeys: envelope belongs to a non-Linux backend");
        }
        Result<SecretBytes> kek = detail::linuxKeyringLoadUserKey(linuxPdkKeyringDesc(impl->slot_hex));
        if (!kek.ok()) {
            if (kek.error().code == ErrorCode::NotFound) {
                return makeError(
                    ErrorCode::Device,
                    "linux_keyring: KEK missing from user keyring for existing device key envelope");
            }
            return kek.error();
        }
        if (kek.value().size() != kAeadKeySize) {
            return makeError(ErrorCode::Format, "linux_keyring: KEK in user keyring has invalid length");
        }
        Result<UnwrappedKeyPairs> pairs =
            decodeWrappedScalarsEnvelope(hdr.value(), options, existing_env.value(), kek.value().view());
        if (!pairs.ok()) return pairs.error();
        impl->signing_priv = std::move(pairs.value().signing.private_key);
        impl->agreement_priv = std::move(pairs.value().agreement.private_key);
        return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));

#else
        return makeError(ErrorCode::Unsupported, "PlatformDeviceKeys: unsupported operating system");
#endif
    }

    // Pokud cteni obalky selhalo jinak nez NotFound (napr. porusena opravneni 0644, symlink, I/O chyba),
    // okamzite selhat fail-closed!
    if (existing_env.error().code != ErrorCode::NotFound) {
        return existing_env.error();
    }

    // 2. Zde vime, ze soubor obalky/metadat v metadata_dir NEEXISTUJE.
    // Nejprve zkontrolujeme, zda v OS ulozisti nezustal osirely klic bez metadat (fail-closed!),
    // a pri create_if_missing == false vratime NotFound.
    auto createSoftwareFallback = [&]() -> Result<std::unique_ptr<PlatformDeviceKeys>> {
        Result<P256KeyPair> signing = p256GenerateKeyPair();
        if (!signing.ok()) return signing.error();
        Result<P256KeyPair> agreement = p256GenerateKeyPair();
        if (!agreement.ok()) return agreement.error();

        Result<std::vector<uint8_t>> env = encodeWrappedScalarsEnvelope(
            BackendId::Software, options, signing.value(), agreement.value(), ByteView());
        if (!env.ok()) return env.error();
        if (const Status written = detail::writePrivateEnvelopeAtomic(impl->envelope_path, env.value());
            !written.ok()) {
            return written;
        }
        impl->backend = BackendId::Software;
        impl->created = true;
        impl->signing_pub = signing.value().public_key;
        impl->agreement_pub = agreement.value().public_key;
        impl->signing_priv = std::move(signing.value().private_key);
        impl->agreement_priv = std::move(agreement.value().private_key);
        return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));
    };

#if defined(__APPLE__)
    // Zkontroluj osirele klice v SE (pokud mame entitlement) a v Keychain.
    bool se_entitled_and_ready = options.use_secure_enclave;
    if (options.use_secure_enclave) {
        Result<CfOwned<SecKeyRef>> probe_se_sign = loadSecureEnclaveKey(macosSeSignTag(impl->slot_hex));
        if (probe_se_sign.ok()) {
            return makeError(ErrorCode::Format,
                             "macos_secure_enclave: Secure Enclave key exists without profile metadata");
        }
        if (probe_se_sign.error().code == ErrorCode::Unsupported) {
            se_entitled_and_ready = false;
        } else if (probe_se_sign.error().code != ErrorCode::NotFound) {
            return probe_se_sign.error();
        } else {
            Result<CfOwned<SecKeyRef>> probe_se_agree =
                loadSecureEnclaveKey(macosSeAgreeTag(impl->slot_hex));
            if (probe_se_agree.ok()) {
                return makeError(ErrorCode::Format,
                                 "macos_secure_enclave: Secure Enclave key exists without profile metadata");
            }
            if (probe_se_agree.error().code != ErrorCode::NotFound) {
                return probe_se_agree.error();
            }
        }
    }

    Result<SecretBytes> probe_kc =
        detail::macosKeychainLoadGenericPassword(options.service_name, macosKekAccount(impl->slot_hex));
    if (probe_kc.ok()) {
        return makeError(ErrorCode::Format,
                         "macos_keychain: Keychain KEK already exists but profile key envelope is missing");
    }
    if (probe_kc.error().code != ErrorCode::NotFound) {
        // Keychain zamceny nebo nedostupny -> fail-closed!
        if (!options.allow_software_fallback) return probe_kc.error();
    }

    if (!options.create_if_missing) {
        return makeError(ErrorCode::NotFound, "PlatformDeviceKeys: device keys do not exist");
    }

    // Pokus 1: Secure Enclave (kdyz je povoleno a proces ma entitlement + cip SE).
    if (se_entitled_and_ready) {
        Result<CfOwned<SecKeyRef>> se_sign = createSecureEnclaveKey(macosSeSignTag(impl->slot_hex));
        if (se_sign.ok()) {
            Result<CfOwned<SecKeyRef>> se_agree = createSecureEnclaveKey(macosSeAgreeTag(impl->slot_hex));
            if (!se_agree.ok()) {
                (void)deleteSecureEnclaveKey(macosSeSignTag(impl->slot_hex), false);
                if (se_agree.error().code != ErrorCode::Unsupported) return se_agree.error();
            } else {
                Result<P256PublicKey> sign_pub = extractSecKeyPublicKey(se_sign.value().get());
                Result<P256PublicKey> agree_pub = extractSecKeyPublicKey(se_agree.value().get());
                if (!sign_pub.ok() || !agree_pub.ok()) {
                    (void)deleteSecureEnclaveKey(macosSeSignTag(impl->slot_hex), false);
                    (void)deleteSecureEnclaveKey(macosSeAgreeTag(impl->slot_hex), false);
                    return !sign_pub.ok() ? sign_pub.error() : agree_pub.error();
                }

                // Self-test podpisu (Low-S) a ECDH pred zapsanim metadat.
                constexpr std::string_view kProbeText = "ithaca-pdk-se-selftest/v1";
                const ByteView probe_msg(reinterpret_cast<const uint8_t*>(kProbeText.data()),
                                         kProbeText.size());
                Result<P256Signature> sig = signWithSecKey(se_sign.value().get(), probe_msg);
                Result<P256KeyPair> eph = p256GenerateKeyPair();
                if (!sig.ok() || !eph.ok() || !p256Verify(sign_pub.value(), probe_msg, sig.value()).ok()) {
                    (void)deleteSecureEnclaveKey(macosSeSignTag(impl->slot_hex), false);
                    (void)deleteSecureEnclaveKey(macosSeAgreeTag(impl->slot_hex), false);
                    return makeError(ErrorCode::Device, "macos_secure_enclave: key self-test failed");
                }
                Result<SecretBytes> se_shared =
                    agreeWithSecKey(se_agree.value().get(), eph.value().public_key);
                Result<SecretBytes> sw_shared =
                    p256SharedSecret(eph.value().private_key.view(), agree_pub.value());
                if (!se_shared.ok() || !sw_shared.ok() ||
                    !constantTimeEqual(se_shared.value().view(), sw_shared.value().view())) {
                    (void)deleteSecureEnclaveKey(macosSeSignTag(impl->slot_hex), false);
                    (void)deleteSecureEnclaveKey(macosSeAgreeTag(impl->slot_hex), false);
                    return makeError(ErrorCode::Device, "macos_secure_enclave: ECDH self-test failed");
                }

                Result<std::vector<uint8_t>> marker = encodeNativeMarkerEnvelope(
                    BackendId::MacosSecureEnclave, options, sign_pub.value(), agree_pub.value());
                if (!marker.ok()) {
                    (void)deleteSecureEnclaveKey(macosSeSignTag(impl->slot_hex), false);
                    (void)deleteSecureEnclaveKey(macosSeAgreeTag(impl->slot_hex), false);
                    return marker.error();
                }
                if (const Status written =
                        detail::writePrivateEnvelopeAtomic(impl->envelope_path, marker.value());
                    !written.ok()) {
                    (void)deleteSecureEnclaveKey(macosSeSignTag(impl->slot_hex), false);
                    (void)deleteSecureEnclaveKey(macosSeAgreeTag(impl->slot_hex), false);
                    return written;
                }

                impl->backend = BackendId::MacosSecureEnclave;
                impl->created = true;
                impl->signing_pub = sign_pub.value();
                impl->agreement_pub = agree_pub.value();
                impl->se_sign_key = se_sign.take();
                impl->se_agree_key = se_agree.take();
                return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));
            }
        } else if (se_sign.error().code != ErrorCode::Unsupported) {
            return se_sign.error();
        }
    }

    // Pokus 2: macOS Keychain 256bitovy KEK + AES-256-GCM obalka (funguje v .app i v CLI / CTest bez -34018).
    Result<SecretBytes> kek = randomSecret(kAeadKeySize);
    if (!kek.ok()) return kek.error();
    Result<P256KeyPair> signing = p256GenerateKeyPair();
    if (!signing.ok()) return signing.error();
    Result<P256KeyPair> agreement = p256GenerateKeyPair();
    if (!agreement.ok()) return agreement.error();

    const Status kc_stored = detail::macosKeychainStoreGenericPassword(
        options.service_name, macosKekAccount(impl->slot_hex), kek.value().view());
    if (!kc_stored.ok()) {
        if (options.allow_software_fallback) return createSoftwareFallback();
        return kc_stored;
    }

    Result<std::vector<uint8_t>> env = encodeWrappedScalarsEnvelope(
        BackendId::MacosKeychain, options, signing.value(), agreement.value(), kek.value().view());
    if (!env.ok()) {
        (void)detail::macosKeychainDeleteGenericPassword(options.service_name,
                                                         macosKekAccount(impl->slot_hex));
        return env.error();
    }
    if (const Status written = detail::writePrivateEnvelopeAtomic(impl->envelope_path, env.value());
        !written.ok()) {
        (void)detail::macosKeychainDeleteGenericPassword(options.service_name,
                                                         macosKekAccount(impl->slot_hex));
        return written;
    }

    impl->backend = BackendId::MacosKeychain;
    impl->created = true;
    impl->signing_pub = signing.value().public_key;
    impl->agreement_pub = agreement.value().public_key;
    impl->signing_priv = std::move(signing.value().private_key);
    impl->agreement_priv = std::move(agreement.value().private_key);
    return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));

#elif defined(_WIN32)
    const std::wstring sign_name = windowsSignKeyName(impl->slot_hex);
    const std::wstring agree_name = windowsAgreeKeyName(impl->slot_hex);

    // Zkontroluj, zda v TPM nebo CNG KSP nelezi osirely klic bez metadat.
    for (const LPCWSTR prov_name : {MS_PLATFORM_CRYPTO_PROVIDER, MS_KEY_STORAGE_PROVIDER}) {
        NcryptProviderGuard probe_prov;
        const SECURITY_STATUS pst = NCryptOpenStorageProvider(&probe_prov.handle, prov_name, 0);
        if (pst != ERROR_SUCCESS) {
            if (prov_name == MS_PLATFORM_CRYPTO_PROVIDER && isTpmProviderUnavailable(pst)) continue;
            if (!options.allow_software_fallback) {
                return makeError(ErrorCode::Device,
                                 "windows_ncrypt: NCryptOpenStorageProvider failed (" +
                                     ncryptStatusHex(pst) + ")");
            }
            continue;
        }
        for (const std::wstring* kname : {&sign_name, &agree_name}) {
            NcryptKeyGuard probe_key;
            const SECURITY_STATUS kst =
                NCryptOpenKey(probe_prov.handle, &probe_key.handle, kname->c_str(), 0, NCRYPT_SILENT_FLAG);
            if (kst == ERROR_SUCCESS) {
                return makeError(ErrorCode::Format,
                                 "windows_ncrypt: persisted key already exists without profile metadata");
            }
            if (!isNcryptKeyNotFound(kst)) {
                if (prov_name == MS_PLATFORM_CRYPTO_PROVIDER && isTpmProviderUnavailable(kst)) break;
                return makeError(ErrorCode::Device,
                                 "windows_ncrypt: unexpected NCryptOpenKey error (" +
                                     ncryptStatusHex(kst) + ")");
            }
        }
    }

    if (!options.create_if_missing) {
        return makeError(ErrorCode::NotFound, "PlatformDeviceKeys: device keys do not exist");
    }

    auto tryCreateNcryptBackend =
        [&](LPCWSTR prov_name, BackendId candidate_backend, bool allow_provider_fallback) -> Status {
        NcryptProviderGuard prov;
        SECURITY_STATUS st = NCryptOpenStorageProvider(&prov.handle, prov_name, 0);
        if (st != ERROR_SUCCESS) {
            if (allow_provider_fallback && isTpmProviderUnavailable(st)) {
                return makeError(ErrorCode::Unsupported, "TPM 2.0 provider unavailable");
            }
            return makeError(ErrorCode::Device,
                             "windows_ncrypt: NCryptOpenStorageProvider failed (" +
                                 ncryptStatusHex(st) + ")");
        }

        auto createNonExportableKey = [&](const std::wstring& name,
                                          LPCWSTR             alg,
                                          NcryptKeyGuard&     out_key) -> Status {
            SECURITY_STATUS kst =
                NCryptCreatePersistedKey(prov.handle, &out_key.handle, alg, name.c_str(), 0, 0);
            if (kst != ERROR_SUCCESS) {
                if (allow_provider_fallback && isTpmProviderUnavailable(kst)) {
                    return makeError(ErrorCode::Unsupported, "TPM 2.0 algorithm unavailable");
                }
                return makeError(ErrorCode::Device,
                                 "windows_ncrypt: NCryptCreatePersistedKey failed (" +
                                     ncryptStatusHex(kst) + ")");
            }
            DWORD export_policy = 0;   // zadny NCRYPT_ALLOW_EXPORT_FLAG -> neexportovatelny soukromy klic!
            (void)NCryptSetProperty(out_key.handle, NCRYPT_EXPORT_POLICY_PROPERTY,
                                    reinterpret_cast<PBYTE>(&export_policy), sizeof(export_policy),
                                    NCRYPT_PERSIST_FLAG);
            kst = NCryptFinalizeKey(out_key.handle, NCRYPT_SILENT_FLAG);
            if (kst != ERROR_SUCCESS) {
                out_key.reset();
                if (allow_provider_fallback && isTpmProviderUnavailable(kst)) {
                    return makeError(ErrorCode::Unsupported, "TPM 2.0 key finalize unavailable");
                }
                return makeError(ErrorCode::Device,
                                 "windows_ncrypt: NCryptFinalizeKey failed (" + ncryptStatusHex(kst) + ")");
            }
            return okStatus();
        };

        NcryptKeyGuard sign_key;
        if (const Status s1 = createNonExportableKey(sign_name, BCRYPT_ECDSA_P256_ALGORITHM, sign_key);
            !s1.ok()) {
            deleteNcryptKeyIfPresent(prov_name, sign_name);
            return s1;
        }
        NcryptKeyGuard agree_key;
        if (const Status s2 = createNonExportableKey(agree_name, BCRYPT_ECDH_P256_ALGORITHM, agree_key);
            !s2.ok()) {
            sign_key.reset();
            deleteNcryptKeyIfPresent(prov_name, sign_name);
            deleteNcryptKeyIfPresent(prov_name, agree_name);
            return s2;
        }

        Result<P256PublicKey> sign_pub = exportNcryptPublicKey(sign_key.handle);
        Result<P256PublicKey> agree_pub = exportNcryptPublicKey(agree_key.handle);
        if (!sign_pub.ok() || !agree_pub.ok()) {
            sign_key.reset();
            agree_key.reset();
            deleteNcryptKeyIfPresent(prov_name, sign_name);
            deleteNcryptKeyIfPresent(prov_name, agree_name);
            return !sign_pub.ok() ? sign_pub.error() : agree_pub.error();
        }

        // Self-test podpisu (Low-S) i ECDH (kontrola endianity BCRYPT_KDF_RAW_SECRET!).
        constexpr std::string_view kProbeText = "ithaca-pdk-ncrypt-selftest/v1";
        const ByteView probe_msg(reinterpret_cast<const uint8_t*>(kProbeText.data()), kProbeText.size());
        Result<P256Signature> sig = signWithNcrypt(sign_key.handle, probe_msg);
        Result<P256KeyPair> eph = p256GenerateKeyPair();
        Result<SecretBytes> nc_shared =
            eph.ok() ? agreeWithNcrypt(prov.handle, agree_key.handle, eph.value().public_key)
                     : Result<SecretBytes>(eph.error());
        Result<SecretBytes> sw_shared =
            eph.ok() ? p256SharedSecret(eph.value().private_key.view(), agree_pub.value())
                     : Result<SecretBytes>(eph.error());
        if (!sig.ok() || !nc_shared.ok() || !sw_shared.ok() ||
            !p256Verify(sign_pub.value(), probe_msg, sig.value()).ok() ||
            !constantTimeEqual(nc_shared.value().view(), sw_shared.value().view())) {
            sign_key.reset();
            agree_key.reset();
            deleteNcryptKeyIfPresent(prov_name, sign_name);
            deleteNcryptKeyIfPresent(prov_name, agree_name);
            if (allow_provider_fallback) {
                return makeError(ErrorCode::Unsupported, "TPM 2.0 ECDH raw derivation unsupported");
            }
            return makeError(ErrorCode::Device, "windows_ncrypt: key self-test failed");
        }

        Result<std::vector<uint8_t>> marker = encodeNativeMarkerEnvelope(
            candidate_backend, options, sign_pub.value(), agree_pub.value());
        if (!marker.ok()) {
            sign_key.reset();
            agree_key.reset();
            deleteNcryptKeyIfPresent(prov_name, sign_name);
            deleteNcryptKeyIfPresent(prov_name, agree_name);
            return marker.error();
        }
        if (const Status written = detail::writePrivateEnvelopeAtomic(impl->envelope_path, marker.value());
            !written.ok()) {
            sign_key.reset();
            agree_key.reset();
            deleteNcryptKeyIfPresent(prov_name, sign_name);
            deleteNcryptKeyIfPresent(prov_name, agree_name);
            return written;
        }

        impl->backend = candidate_backend;
        impl->created = true;
        impl->signing_pub = sign_pub.value();
        impl->agreement_pub = agree_pub.value();
        impl->ncrypt_prov = std::move(prov);
        impl->ncrypt_sign_key = std::move(sign_key);
        impl->ncrypt_agree_key = std::move(agree_key);
        return okStatus();
    };

    Status tpm_status = tryCreateNcryptBackend(MS_PLATFORM_CRYPTO_PROVIDER, BackendId::WindowsTpm, true);
    if (tpm_status.ok()) {
        return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));
    }
    if (tpm_status.code != ErrorCode::Unsupported) {
        return tpm_status;
    }

    Status cng_status = tryCreateNcryptBackend(MS_KEY_STORAGE_PROVIDER, BackendId::WindowsCng, false);
    if (cng_status.ok()) {
        return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));
    }
    if (options.allow_software_fallback) return createSoftwareFallback();
    return cng_status;

#elif defined(__linux__)
    const std::string kr_desc = linuxPdkKeyringDesc(impl->slot_hex);
    Result<SecretBytes> probe_kr = detail::linuxKeyringLoadUserKey(kr_desc);
    if (probe_kr.ok()) {
        return makeError(ErrorCode::Format,
                         "linux_keyring: user keyring KEK already exists without profile key envelope");
    }
    if (probe_kr.error().code != ErrorCode::NotFound) {
        if (!options.allow_software_fallback) return probe_kr.error();
        if (!options.create_if_missing) {
            return makeError(ErrorCode::NotFound, "PlatformDeviceKeys: device keys do not exist");
        }
        return createSoftwareFallback();
    }

    if (!options.create_if_missing) {
        return makeError(ErrorCode::NotFound, "PlatformDeviceKeys: device keys do not exist");
    }

    Result<SecretBytes> kek = randomSecret(kAeadKeySize);
    if (!kek.ok()) return kek.error();
    Result<P256KeyPair> signing = p256GenerateKeyPair();
    if (!signing.ok()) return signing.error();
    Result<P256KeyPair> agreement = p256GenerateKeyPair();
    if (!agreement.ok()) return agreement.error();

    const Status kr_stored = detail::linuxKeyringStoreUserKey(kr_desc, kek.value().view());
    if (!kr_stored.ok()) {
        if (options.allow_software_fallback) return createSoftwareFallback();
        return kr_stored;
    }

    Result<std::vector<uint8_t>> env = encodeWrappedScalarsEnvelope(
        BackendId::LinuxKeyring, options, signing.value(), agreement.value(), kek.value().view());
    if (!env.ok()) {
        (void)detail::linuxKeyringDeleteUserKey(kr_desc);
        return env.error();
    }
    if (const Status written = detail::writePrivateEnvelopeAtomic(impl->envelope_path, env.value());
        !written.ok()) {
        (void)detail::linuxKeyringDeleteUserKey(kr_desc);
        return written;
    }

    impl->backend = BackendId::LinuxKeyring;
    impl->created = true;
    impl->signing_pub = signing.value().public_key;
    impl->agreement_pub = agreement.value().public_key;
    impl->signing_priv = std::move(signing.value().private_key);
    impl->agreement_priv = std::move(agreement.value().private_key);
    return std::unique_ptr<PlatformDeviceKeys>(new PlatformDeviceKeys(std::move(impl)));

#else
    if (!options.create_if_missing) {
        return makeError(ErrorCode::NotFound, "PlatformDeviceKeys: device keys do not exist");
    }
    if (options.allow_software_fallback) return createSoftwareFallback();
    return makeError(ErrorCode::Unsupported, "PlatformDeviceKeys: unsupported operating system");
#endif
}

Result<P256Signature> PlatformDeviceKeys::sign(ByteView message) {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->deleted) {
        return makeError(ErrorCode::Device, "PlatformDeviceKeys::sign: keys have been deleted");
    }
#if defined(__APPLE__)
    if (impl_->backend == BackendId::MacosSecureEnclave) {
        return signWithSecKey(impl_->se_sign_key.get(), message);
    }
#elif defined(_WIN32)
    if (impl_->backend == BackendId::WindowsTpm || impl_->backend == BackendId::WindowsCng) {
        return signWithNcrypt(impl_->ncrypt_sign_key.handle, message);
    }
#endif
    return p256Sign(impl_->signing_priv.view(), message);
}

P256PublicKey PlatformDeviceKeys::signingPublicKey() const {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->signing_pub;
}

Result<SecretBytes> PlatformDeviceKeys::agree(ByteView peer_public_key) {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->deleted) {
        return makeError(ErrorCode::Device, "PlatformDeviceKeys::agree: keys have been deleted");
    }
#if defined(__APPLE__)
    if (impl_->backend == BackendId::MacosSecureEnclave) {
        return agreeWithSecKey(impl_->se_agree_key.get(), peer_public_key);
    }
#elif defined(_WIN32)
    if (impl_->backend == BackendId::WindowsTpm || impl_->backend == BackendId::WindowsCng) {
        return agreeWithNcrypt(impl_->ncrypt_prov.handle, impl_->ncrypt_agree_key.handle, peer_public_key);
    }
#endif
    return p256SharedSecret(impl_->agreement_priv.view(), peer_public_key);
}

P256PublicKey PlatformDeviceKeys::keyAgreementPublicKey() const {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->agreement_pub;
}

std::string PlatformDeviceKeys::storeKind() const {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    return backendKindName(impl_->backend);
}

bool PlatformDeviceKeys::created() const noexcept {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->created;
}

Status PlatformDeviceKeys::deleteKeys() {
    const std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->deleted) return okStatus();

    impl_->signing_priv = SecretBytes();
    impl_->agreement_priv = SecretBytes();
#if defined(__APPLE__)
    impl_->se_sign_key.reset();
    impl_->se_agree_key.reset();
#elif defined(_WIN32)
    impl_->ncrypt_sign_key.reset();
    impl_->ncrypt_agree_key.reset();
    impl_->ncrypt_prov = NcryptProviderGuard();
#endif

    const Status st = deleteKeys(impl_->options);
    impl_->deleted = true;
    return st;
}

}  // namespace ithaca::crypto
