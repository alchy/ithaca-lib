// @component crypto
// @purpose   Windows: overeni retezu certifikatu serveru ulozistem duvery systemu (CryptoAPI, politika SSL).
// @depends   -
// @thread    any
//
// CertGetCertificateChain postavi retez z certifikatu serveru a z toho, co server poslal (docasne
// uloziste v pameti), proti korenum systemu - vcetne firemnich CA z politiky a automatickeho
// doplneni korenu. CertVerifyCertificateChainPolicy pak retez posoudi politikou SSL pro jmeno
// serveru (duvera, platnost, pouziti, jmeno).
//
// Odvolani certifikatu: jen z toho, co ma system v mezipameti (zadne dotazy na sit pri kazdem
// spojeni - stejne jako vychozi chovani zasobniku HTTP systemu); neznamy stav odvolani neni chyba,
// zname odvolani chyba je.
#include "tls_internal.h"

#include <windows.h>

#include <wincrypt.h>

#include <cstdio>

namespace ithaca::crypto::detail {

namespace {

std::wstring wideOf(const std::string& text) {
    if (text.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(size > 0 ? size : 0), L'\0');
    if (size > 0) MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), size);
    return wide;
}

std::string policyErrorText(DWORD error) {
    const char* reason = "certificate chain is not acceptable";
    switch (static_cast<HRESULT>(error)) {
        case CERT_E_UNTRUSTEDROOT:   reason = "root is not trusted by the system"; break;
        case CERT_E_CHAINING:        reason = "chain to a trusted root cannot be built"; break;
        case CERT_E_CN_NO_MATCH:     reason = "name does not match"; break;
        case CERT_E_EXPIRED:         reason = "expired or not yet valid"; break;
        case CERT_E_WRONG_USAGE:     reason = "certificate is not valid for a TLS server"; break;
        case CERT_E_REVOKED:
        case CRYPT_E_REVOKED:        reason = "revoked"; break;
        case TRUST_E_CERT_SIGNATURE: reason = "signature is not valid"; break;
        default: break;
    }
    char code[32];
    std::snprintf(code, sizeof(code), "0x%08lX", static_cast<unsigned long>(error));
    return std::string("system trust: ") + reason + " (" + code + ")";
}

struct StoreCloser {
    HCERTSTORE store = nullptr;
    ~StoreCloser() {
        if (store != nullptr) CertCloseStore(store, 0);
    }
};
struct CertificateCloser {
    PCCERT_CONTEXT certificate = nullptr;
    ~CertificateCloser() {
        if (certificate != nullptr) CertFreeCertificateContext(certificate);
    }
};
struct ChainCloser {
    PCCERT_CHAIN_CONTEXT chain = nullptr;
    ~ChainCloser() {
        if (chain != nullptr) CertFreeCertificateChain(chain);
    }
};

}  // namespace

Status verifyChainWithSystem(const std::vector<ByteView>& chain, const std::string& server_name) {
    if (chain.empty() || chain[0].empty()) return makeError(ErrorCode::VerificationFailed, "system trust: server sent no certificate");

    StoreCloser store;
    store.store = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, CERT_STORE_DEFER_CLOSE_UNTIL_LAST_FREE_FLAG, nullptr);
    if (store.store == nullptr) return makeError(ErrorCode::Internal, "system trust: cannot open a certificate store");
    CertificateCloser leaf;
    for (size_t index = 0; index < chain.size(); ++index) {
        if (!CertAddEncodedCertificateToStore(store.store, X509_ASN_ENCODING, chain[index].data(),
                                              static_cast<DWORD>(chain[index].size()), CERT_STORE_ADD_ALWAYS,
                                              index == 0 ? &leaf.certificate : nullptr)) {
            if (index == 0) return makeError(ErrorCode::VerificationFailed, "system trust: server certificate cannot be read");
            // Vadny certifikat navic v retezu jen vynechame; bez nej retez bud vyjde, nebo ne.
        }
    }

    // Pouziti: overeni serveru (a starsi rovnocenne identifikatory, jak je zna politika SSL).
    char  server_auth[] = szOID_PKIX_KP_SERVER_AUTH;
    char  server_gated[] = szOID_SERVER_GATED_CRYPTO;
    char  netscape_gated[] = szOID_SGC_NETSCAPE;
    LPSTR usages[] = {server_auth, server_gated, netscape_gated};
    CERT_CHAIN_PARA chain_parameters{};
    chain_parameters.cbSize = sizeof(chain_parameters);
    chain_parameters.RequestedUsage.dwType = USAGE_MATCH_TYPE_OR;
    chain_parameters.RequestedUsage.Usage.cUsageIdentifier = static_cast<DWORD>(sizeof(usages) / sizeof(usages[0]));
    chain_parameters.RequestedUsage.Usage.rgpszUsageIdentifier = usages;

    ChainCloser built;
    const DWORD flags = CERT_CHAIN_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT | CERT_CHAIN_REVOCATION_CHECK_CACHE_ONLY;
    if (!CertGetCertificateChain(nullptr, leaf.certificate, nullptr, store.store, &chain_parameters, flags, nullptr, &built.chain)) {
        return makeError(ErrorCode::VerificationFailed, policyErrorText(GetLastError()));
    }

    std::wstring name = wideOf(server_name);
    SSL_EXTRA_CERT_CHAIN_POLICY_PARA ssl_policy{};
    ssl_policy.cbSize = sizeof(ssl_policy);
    ssl_policy.dwAuthType = AUTHTYPE_SERVER;
    ssl_policy.fdwChecks = 0;                 // nic se nepromiji
    ssl_policy.pwszServerName = name.data();
    CERT_CHAIN_POLICY_PARA policy{};
    policy.cbSize = sizeof(policy);
    policy.dwFlags = CERT_CHAIN_POLICY_IGNORE_ALL_REV_UNKNOWN_FLAGS;   // neznamy stav odvolani neni chyba
    policy.pvExtraPolicyPara = &ssl_policy;
    CERT_CHAIN_POLICY_STATUS status{};
    status.cbSize = sizeof(status);
    if (!CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, built.chain, &policy, &status)) {
        return makeError(ErrorCode::Internal, "system trust: the SSL chain policy is not available");
    }
    if (status.dwError != 0) return makeError(ErrorCode::VerificationFailed, policyErrorText(status.dwError));
    return okStatus();
}

}  // namespace ithaca::crypto::detail
