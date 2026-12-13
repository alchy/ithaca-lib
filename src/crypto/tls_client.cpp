// @component crypto
// @purpose   Klient TLS nad mbedTLS: neblokujici handshake, cteni a zapis pres port ByteStream, overeni certifikatu serveru.
// @depends   -
// @thread    any
//
// Jedine misto, kde se potkava mbedTLS (ssl, x509) s porty knihovny. Volani mbedTLS jdou pod
// zamkem komponenty (PsaSession): TLS 1.3 pocita pres PSA Crypto a mbedTLS je prelozene bez
// vlastnich zamku. Zadne volani pod zamkem neceka na sit - proud pod TLS je neblokujici.
//
// Overeni certifikatu (zpetne volani verifyCallback):
//   testovaci koren, Linux   retez overi mbedTLS proti zadanym korenum;
//   Windows, macOS           mbedTLS zadne koreny nema; u certifikatu serveru se cely retez, ktery
//                            server poslal, preda ulozisti systemu (mimo zamek) a jeho verdikt
//                            nahradi verdikt o retezu. Jmeno a platnost hlida mbedTLS i system.
#include <ithaca/crypto/tls.h>

#include "psa_support.h"
#include "tls_internal.h"

#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>

#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

namespace ithaca::crypto {

namespace {

// Chyby proudu pro mbedTLS (hodnoty jako v mbedtls/net_sockets.h; modul NET_C neni prelozen).
constexpr int kStreamReceiveFailed = -0x004C;
constexpr int kStreamSendFailed = -0x004E;

std::string hexCode(int code) {
    char text[32];
    std::snprintf(text, sizeof(text), "-0x%04X", static_cast<unsigned>(-code));
    return text;
}

// Popis priznaku overeni certifikatu anglicky pro log.
std::string verifyFlagsText(uint32_t flags) {
    std::string text;
    const auto add = [&](uint32_t flag, const char* name) {
        if ((flags & flag) == 0) return;
        if (!text.empty()) text += ", ";
        text += name;
        flags &= ~flag;
    };
    add(MBEDTLS_X509_BADCERT_CN_MISMATCH, "name does not match");
    add(MBEDTLS_X509_BADCERT_EXPIRED, "expired");
    add(MBEDTLS_X509_BADCERT_FUTURE, "not yet valid");
    add(MBEDTLS_X509_BADCERT_NOT_TRUSTED, "issuer is not trusted");
    add(MBEDTLS_X509_BADCERT_REVOKED, "revoked");
    if (flags != 0) {
        if (!text.empty()) text += ", ";
        text += "not acceptable (flags " + std::to_string(flags) + ")";
    }
    return text;
}

int randomCallback(void*, unsigned char* output, size_t size) {
    // Zamek komponenty drzi volajici (kazde volani mbedtls_ssl_* je pod PsaSession).
    return psa_generate_random(output, size) == PSA_SUCCESS ? 0 : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

#if defined(_WIN32) || defined(__APPLE__)
// Windows a macOS: mbedTLS nedostane zadne koreny - retez posuzuje system.
int noRootsCallback(void*, const mbedtls_x509_crt*, mbedtls_x509_crt** candidates) {
    *candidates = nullptr;
    return 0;
}
#endif

}  // namespace

TlsTrust::Root::~Root() {
    detail::PsaSession session;
    mbedtls_x509_crt_free(&chain);
}

TlsTrust TlsTrust::system() { return TlsTrust(); }

Result<TlsTrust> TlsTrust::testRoot(ByteView certificate) {
    if (certificate.empty()) return makeError(ErrorCode::Format, "test root certificate is empty");
    auto root = std::make_shared<Root>();
    int  parsed = 0;
    {
        detail::PsaSession session;
        if (!session.ok()) return session.error();
        // PEM musi byt pro mbedTLS ukoncene nulou; DER se pozna podle prvniho bajtu (SEQUENCE).
        if (certificate[0] == 0x30) {
            parsed = mbedtls_x509_crt_parse_der(&root->chain, certificate.data(), certificate.size());
        } else {
            std::vector<unsigned char> text(certificate.begin(), certificate.end());
            text.push_back(0);
            parsed = mbedtls_x509_crt_parse(&root->chain, text.data(), text.size());
        }
    }
    if (parsed != 0) return makeError(ErrorCode::Format, "test root is not an X.509 certificate (mbedTLS " + hexCode(parsed) + ")");
    TlsTrust trust;
    trust.root_ = std::move(root);
    return trust;
}

struct TlsClient::Impl {
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config  conf;
    ByteStream*         stream = nullptr;
    std::string         server_name;
    std::shared_ptr<const TlsTrust::Root> roots;   // koreny pro mbedTLS; nullptr = retez posoudi system
    detail::PsaSession* session = nullptr;         // zamek drzeny prave bezicim volanim
    TlsFailure          failure = TlsFailure::None;
    Error               error;
    uint32_t            verify_flags = 0;          // sjednoceni priznaku ze zpetneho volani
    std::string         system_verdict;            // text odmitnuti ulozistem systemu
    bool                stream_failed = false;
    bool                stream_closed = false;
    bool                handshake_done = false;

    Impl() {
        mbedtls_ssl_init(&ssl);
        mbedtls_ssl_config_init(&conf);
    }

    static int sendCallback(void* context, const unsigned char* data, size_t size) {
        auto* self = static_cast<Impl*>(context);
        const StreamResult result = self->stream->send(ByteView(data, size));
        if (result.status == StreamStatus::Ok) return static_cast<int>(result.bytes);
        if (result.status == StreamStatus::WouldBlock) return MBEDTLS_ERR_SSL_WANT_WRITE;
        self->stream_failed = true;
        return kStreamSendFailed;
    }

    static int receiveCallback(void* context, unsigned char* data, size_t size) {
        auto* self = static_cast<Impl*>(context);
        const StreamResult result = self->stream->receive(std::span<uint8_t>(data, size));
        if (result.status == StreamStatus::Ok) return static_cast<int>(result.bytes);
        if (result.status == StreamStatus::WouldBlock) return MBEDTLS_ERR_SSL_WANT_READ;
        if (result.status == StreamStatus::Closed) {
            self->stream_closed = true;
            return 0;   // mbedTLS: konec proudu
        }
        self->stream_failed = true;
        return kStreamReceiveFailed;
    }

    static int verifyCallback(void* context, mbedtls_x509_crt* certificate, int depth, uint32_t* flags) {
        auto* self = static_cast<Impl*>(context);
#if defined(_WIN32) || defined(__APPLE__)
        if (self->roots == nullptr) {
            if (depth > 0) {
                *flags = 0;   // o retezu rozhodne system u certifikatu serveru (hloubka 0, vola se posledni)
                return 0;
            }
            // Certifikat serveru je hlava seznamu, ktery server poslal.
            std::vector<ByteView> chain;
            for (const mbedtls_x509_crt* entry = certificate; entry != nullptr; entry = entry->next) {
                chain.emplace_back(entry->raw.p, entry->raw.len);
            }
            // Dotaz na system smi trvat (sit) - mimo zamek komponenty.
            if (self->session != nullptr) self->session->unlock();
            const Status verdict = detail::verifyChainWithSystem(chain, self->server_name);
            if (self->session != nullptr) self->session->relock();
            // Jmeno a platnost hlida i mbedTLS; verdikt o retezu je systemu.
            *flags &= (MBEDTLS_X509_BADCERT_CN_MISMATCH | MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE);
            if (!verdict.ok()) {
                *flags |= MBEDTLS_X509_BADCERT_NOT_TRUSTED;
                self->system_verdict = verdict.message;
            }
        }
#else
        (void)certificate;
        (void)depth;
#endif
        self->verify_flags |= *flags;
        return 0;
    }

    // Zapise chybu podle navratove hodnoty mbedTLS a stavu proudu.
    void fail(int code, const char* operation) {
        if (failure != TlsFailure::None) return;
        const bool x509_error = code <= -0x2000 && code > -0x3000;
        if (verify_flags != 0 || x509_error || code == MBEDTLS_ERR_SSL_BAD_CERTIFICATE) {
            failure = TlsFailure::Certificate;
            std::string text = "server certificate was rejected: " + verifyFlagsText(verify_flags);
            if (!system_verdict.empty()) text += " (" + system_verdict + ")";
            error = makeError(ErrorCode::VerificationFailed, text);
        } else if (stream_failed || stream_closed || code == MBEDTLS_ERR_SSL_CONN_EOF) {
            failure = TlsFailure::Transport;
            error = makeError(ErrorCode::Io, std::string(operation) + ": connection was lost");
        } else {
            failure = TlsFailure::Protocol;
            error = makeError(ErrorCode::Format, std::string(operation) + " failed (mbedTLS " + hexCode(code) + ")");
        }
    }
};

TlsClient::TlsClient(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

TlsClient::~TlsClient() {
    {
        detail::PsaSession session;
        mbedtls_ssl_free(&impl_->ssl);
        mbedtls_ssl_config_free(&impl_->conf);
    }
    impl_.reset();   // koreny se uvolnuji az po pusteni zamku
}

Result<std::unique_ptr<TlsClient>> TlsClient::create(const Config& config) {
    if (config.server_name.empty() || config.stream == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "TLS client needs a server name and a stream");
    }
    auto impl = std::make_unique<Impl>();
    impl->stream = config.stream;
    impl->server_name = config.server_name;
    impl->roots = config.trust.root();
#if !defined(_WIN32) && !defined(__APPLE__)
    if (impl->roots == nullptr) {
        auto roots = detail::systemRoots();
        if (!roots.ok()) return roots.error();
        impl->roots = roots.take();
    }
#endif

    int         code = 0;
    const char* step = "";
    {
        detail::PsaSession session;
        if (!session.ok()) return session.error();
        mbedtls_ssl_config& conf = impl->conf;
        step = "mbedtls_ssl_config_defaults";
        code = mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
        if (code == 0) {
            mbedtls_ssl_conf_min_tls_version(&conf, MBEDTLS_SSL_VERSION_TLS1_2);
            mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_REQUIRED);   // overeni nejde vypnout
            mbedtls_ssl_conf_rng(&conf, randomCallback, nullptr);
            mbedtls_ssl_conf_verify(&conf, Impl::verifyCallback, impl.get());
            if (impl->roots != nullptr) {
                // mbedTLS koreny nemeni; rozhrani jen nema const.
                mbedtls_ssl_conf_ca_chain(&conf, const_cast<mbedtls_x509_crt*>(&impl->roots->chain), nullptr);
            } else {
#if defined(_WIN32) || defined(__APPLE__)
                mbedtls_ssl_conf_ca_cb(&conf, noRootsCallback, nullptr);
#endif
            }
            step = "mbedtls_ssl_setup";
            code = mbedtls_ssl_setup(&impl->ssl, &conf);
        }
        if (code == 0) {
            step = "mbedtls_ssl_set_hostname";
            code = mbedtls_ssl_set_hostname(&impl->ssl, impl->server_name.c_str());
        }
        if (code == 0) mbedtls_ssl_set_bio(&impl->ssl, impl.get(), Impl::sendCallback, Impl::receiveCallback, nullptr);
    }
    if (code != 0) {
        const Error error = makeError(ErrorCode::Internal, std::string(step) + " failed (mbedTLS " + hexCode(code) + ")");
        std::unique_ptr<TlsClient> cleanup(new TlsClient(std::move(impl)));   // uvolni kontext pod zamkem
        return error;
    }
    return std::unique_ptr<TlsClient>(new TlsClient(std::move(impl)));
}

TlsStatus TlsClient::handshake() {
    Impl& impl = *impl_;
    if (impl.failure != TlsFailure::None) return TlsStatus::Failed;
    if (impl.handshake_done) return TlsStatus::Ok;
    detail::PsaSession session;
    if (!session.ok()) {
        impl.failure = TlsFailure::Protocol;
        impl.error = session.error();
        return TlsStatus::Failed;
    }
    impl.session = &session;
    const int code = mbedtls_ssl_handshake(&impl.ssl);
    impl.session = nullptr;
    if (code == 0) {
        impl.handshake_done = true;
        return TlsStatus::Ok;
    }
    if (code == MBEDTLS_ERR_SSL_WANT_READ) return TlsStatus::WantRead;
    if (code == MBEDTLS_ERR_SSL_WANT_WRITE) return TlsStatus::WantWrite;
    impl.fail(code, "TLS handshake");
    return TlsStatus::Failed;
}

TlsResult TlsClient::read(std::span<uint8_t> buffer) {
    Impl& impl = *impl_;
    if (impl.failure != TlsFailure::None || !impl.handshake_done) return {TlsStatus::Failed, 0};
    if (buffer.empty()) return {TlsStatus::Ok, 0};
    detail::PsaSession session;
    for (;;) {
        const int code = mbedtls_ssl_read(&impl.ssl, buffer.data(), buffer.size());
        if (code > 0) return {TlsStatus::Ok, static_cast<size_t>(code)};
        if (code == MBEDTLS_ERR_SSL_WANT_READ) return {TlsStatus::WantRead, 0};
        if (code == MBEDTLS_ERR_SSL_WANT_WRITE) return {TlsStatus::WantWrite, 0};
#if defined(MBEDTLS_SSL_SESSION_TICKETS)
        if (code == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET) continue;
#endif
        // Konec proudu bez close_notify hlasi vrstva nad TLS podle sveho protokolu (WebSocket
        // bez zaviraciho ramce = utnuti), proto se tu nerozlisuje.
        if (code == 0 || code == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY || code == MBEDTLS_ERR_SSL_CONN_EOF) {
            return {TlsStatus::Closed, 0};
        }
        impl.fail(code, "TLS read");
        return {TlsStatus::Failed, 0};
    }
}

TlsResult TlsClient::write(ByteView data) {
    Impl& impl = *impl_;
    if (impl.failure != TlsFailure::None || !impl.handshake_done) return {TlsStatus::Failed, 0};
    if (data.empty()) return {TlsStatus::Ok, 0};
    detail::PsaSession session;
    const int code = mbedtls_ssl_write(&impl.ssl, data.data(), data.size());
    if (code > 0) return {TlsStatus::Ok, static_cast<size_t>(code)};
    if (code == MBEDTLS_ERR_SSL_WANT_READ) return {TlsStatus::WantRead, 0};
    if (code == MBEDTLS_ERR_SSL_WANT_WRITE) return {TlsStatus::WantWrite, 0};
    impl.fail(code, "TLS write");
    return {TlsStatus::Failed, 0};
}

TlsStatus TlsClient::closeNotify() {
    Impl& impl = *impl_;
    if (impl.failure != TlsFailure::None || !impl.handshake_done) return TlsStatus::Failed;
    detail::PsaSession session;
    const int code = mbedtls_ssl_close_notify(&impl.ssl);
    if (code == 0) return TlsStatus::Ok;
    if (code == MBEDTLS_ERR_SSL_WANT_READ) return TlsStatus::WantRead;
    if (code == MBEDTLS_ERR_SSL_WANT_WRITE) return TlsStatus::WantWrite;
    return TlsStatus::Failed;   // spojeni uz stejne konci; chyba se nezapisuje
}

bool TlsClient::hasBufferedData() const {
    if (!impl_->handshake_done) return false;
    detail::PsaSession session;
    return mbedtls_ssl_check_pending(&impl_->ssl) != 0;
}

TlsFailure TlsClient::failure() const noexcept { return impl_->failure; }

const Error& TlsClient::error() const noexcept { return impl_->error; }

std::string TlsClient::protocolVersion() const {
    if (!impl_->handshake_done) return {};
    detail::PsaSession session;
    const char* name = mbedtls_ssl_get_version(&impl_->ssl);
    return name != nullptr ? name : "";
}

std::string TlsClient::cipherSuite() const {
    if (!impl_->handshake_done) return {};
    detail::PsaSession session;
    const char* name = mbedtls_ssl_get_ciphersuite(&impl_->ssl);
    return name != nullptr ? name : "";
}

}  // namespace ithaca::crypto
