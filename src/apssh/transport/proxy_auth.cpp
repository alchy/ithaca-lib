// @component apssh_transport
// @purpose   Negotiate / NTLM pres SSPI s uctem prihlaseneho uzivatele Windows; bez delegovani.
// @depends   core
// @thread    any
#include "proxy_auth.h"

#include <ithaca/core/result.h>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  define SECURITY_WIN32
#  include <windows.h>
#  include <security.h>
#endif

namespace ithaca::apssh::transport {

#if defined(_WIN32)
namespace {

class SspiAuth final : public ProxyAuth {
public:
    ~SspiAuth() override {
        if (has_context_) DeleteSecurityContext(&context_);
        if (has_credentials_) FreeCredentialsHandle(&credentials_);
    }

    bool start(const std::string& scheme, const std::string& proxy_host) {
        std::wstring package(scheme.begin(), scheme.end());
        target_ = L"HTTP/" + std::wstring(proxy_host.begin(), proxy_host.end());
        TimeStamp expiry{};
        has_credentials_ = AcquireCredentialsHandleW(nullptr, package.data(), SECPKG_CRED_OUTBOUND, nullptr, nullptr, nullptr, nullptr,
                                                     &credentials_, &expiry) == SEC_E_OK;
        return has_credentials_;
    }

    Result<std::vector<uint8_t>> next(std::span<const uint8_t> challenge) override {
        std::vector<uint8_t> input(challenge.begin(), challenge.end());
        SecBuffer     in{static_cast<unsigned long>(input.size()), SECBUFFER_TOKEN, input.data()};
        SecBufferDesc in_list{SECBUFFER_VERSION, 1, &in};
        std::vector<uint8_t> output(48 * 1024);
        SecBuffer     out{static_cast<unsigned long>(output.size()), SECBUFFER_TOKEN, output.data()};
        SecBufferDesc out_list{SECBUFFER_VERSION, 1, &out};
        unsigned long attributes = 0;
        TimeStamp     expiry{};
        // Zadne ISC_REQ_DELEGATE: proxy nesmi jednat nasim jmenem jinde.
        SECURITY_STATUS status = InitializeSecurityContextW(
            &credentials_, has_context_ ? &context_ : nullptr, target_.data(), ISC_REQ_CONNECTION, 0, SECURITY_NATIVE_DREP,
            input.empty() ? nullptr : &in_list, 0, &context_, &out_list, &attributes, &expiry);
        if (status == SEC_I_COMPLETE_NEEDED || status == SEC_I_COMPLETE_AND_CONTINUE) {
            if (CompleteAuthToken(&context_, &out_list) != SEC_E_OK) return makeError(ErrorCode::Io, "Windows authentication failed");
            status = status == SEC_I_COMPLETE_NEEDED ? SEC_E_OK : SEC_I_CONTINUE_NEEDED;
        }
        if (status != SEC_E_OK && status != SEC_I_CONTINUE_NEEDED) return makeError(ErrorCode::Io, "Windows authentication failed");
        has_context_ = true;
        output.resize(out.cbBuffer);
        return output;
    }

private:
    CredHandle   credentials_{};
    CtxtHandle   context_{};
    std::wstring target_;
    bool         has_credentials_ = false;
    bool         has_context_ = false;
};

}  // namespace

std::unique_ptr<ProxyAuth> createSystemProxyAuth(const std::string& scheme, const std::string& proxy_host) {
    auto auth = std::make_unique<SspiAuth>();
    if (!auth->start(scheme, proxy_host)) return nullptr;
    return auth;
}

#else

std::unique_ptr<ProxyAuth> createSystemProxyAuth(const std::string&, const std::string&) { return nullptr; }

#endif

}  // namespace ithaca::apssh::transport
