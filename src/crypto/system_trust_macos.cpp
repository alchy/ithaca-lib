// @component crypto
// @purpose   macOS: overeni retezu certifikatu serveru ulozistem duvery systemu (Security.framework, politika SSL).
// @depends   -
// @thread    any
//
// SecTrustEvaluateWithError posoudi certifikat serveru a zbytek retezu, ktery server poslal,
// politikou SSL pro jmeno serveru proti korenum systemu a klicenek (vcetne firemnich CA z profilu).
// Vola se z vlakna spojeni, nikdy z hlavniho vlakna (vyhodnoceni smi sahat na sit).
#include "tls_internal.h"

#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>

namespace ithaca::crypto::detail {

namespace {

// Drzitel odkazu CoreFoundation: uvolni pri zaniku.
template <typename Reference>
class Owned {
public:
    explicit Owned(Reference reference = nullptr) noexcept : reference_(reference) {}
    ~Owned() {
        if (reference_ != nullptr) CFRelease(reference_);
    }
    Owned(const Owned&) = delete;
    Owned& operator=(const Owned&) = delete;

    Reference  get() const noexcept { return reference_; }
    Reference* out() noexcept { return &reference_; }
    explicit   operator bool() const noexcept { return reference_ != nullptr; }

private:
    Reference reference_;
};

std::string textOf(CFStringRef string) {
    if (string == nullptr) return {};
    char buffer[512] = {};
    if (!CFStringGetCString(string, buffer, sizeof(buffer), kCFStringEncodingUTF8)) return {};
    return buffer;
}

}  // namespace

Status verifyChainWithSystem(const std::vector<ByteView>& chain, const std::string& server_name) {
    if (chain.empty() || chain[0].empty()) return makeError(ErrorCode::VerificationFailed, "system trust: server sent no certificate");

    Owned<CFMutableArrayRef> certificates(CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks));
    if (!certificates) return makeError(ErrorCode::Internal, "system trust: out of memory");
    for (size_t index = 0; index < chain.size(); ++index) {
        Owned<CFDataRef> data(CFDataCreate(kCFAllocatorDefault, chain[index].data(), static_cast<CFIndex>(chain[index].size())));
        if (!data) return makeError(ErrorCode::Internal, "system trust: out of memory");
        Owned<SecCertificateRef> certificate(SecCertificateCreateWithData(kCFAllocatorDefault, data.get()));
        if (!certificate) {
            if (index == 0) return makeError(ErrorCode::VerificationFailed, "system trust: server certificate cannot be read");
            continue;   // vadny certifikat navic v retezu jen vynechame
        }
        CFArrayAppendValue(certificates.get(), certificate.get());
    }

    Owned<CFStringRef> name(CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(server_name.data()),
                                                    static_cast<CFIndex>(server_name.size()), kCFStringEncodingUTF8, false));
    if (!name) return makeError(ErrorCode::VerificationFailed, "system trust: server name is not valid text");
    Owned<SecPolicyRef> policy(SecPolicyCreateSSL(true, name.get()));
    if (!policy) return makeError(ErrorCode::Internal, "system trust: the SSL policy is not available");

    Owned<SecTrustRef> trust;
    if (SecTrustCreateWithCertificates(certificates.get(), policy.get(), trust.out()) != errSecSuccess || !trust) {
        return makeError(ErrorCode::Internal, "system trust: cannot evaluate the certificate chain");
    }
    Owned<CFErrorRef> failure;
    if (SecTrustEvaluateWithError(trust.get(), failure.out())) return okStatus();

    std::string reason = "certificate chain is not acceptable";
    if (failure) {
        Owned<CFStringRef> description(CFErrorCopyDescription(failure.get()));
        const std::string text = textOf(description.get());
        if (!text.empty()) reason = text;
        reason += " (code " + std::to_string(static_cast<long>(CFErrorGetCode(failure.get()))) + ")";
    }
    return makeError(ErrorCode::VerificationFailed, "system trust: " + reason);
}

}  // namespace ithaca::crypto::detail
