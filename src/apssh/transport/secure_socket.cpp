// @component apssh_transport
// @purpose   Implementace SecureSocket: spojeni TCP, handshake TLS s mezi, prevod chyb na duvod selhani spojeni.
// @depends   core, net
// @thread    any
#include "secure_socket.h"

#include "proxy_tunnel.h"

#include <ithaca/core/version.h>
#include <ithaca/net/system_proxy.h>

#include <algorithm>
#include <utility>

namespace ithaca::apssh::transport {

int millisecondsUntil(SteadyClock::time_point deadline) noexcept {
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - SteadyClock::now()).count();
    return left <= 0 ? 0 : static_cast<int>(std::min<long long>(left, 0x7fffffff));
}

std::string userAgentOf(const TransportOptions& options) {
    if (!options.user_agent.empty()) return options.user_agent;
    return std::string("apssh/") + core::versionString();
}

namespace {

crypto::StreamResult streamResult(const net::IoResult& result) noexcept {
    switch (result.status) {
        case net::IoStatus::Ok:         return {crypto::StreamStatus::Ok, result.bytes};
        case net::IoStatus::WouldBlock: return {crypto::StreamStatus::WouldBlock, 0};
        case net::IoStatus::Closed:     return {crypto::StreamStatus::Closed, 0};
        case net::IoStatus::Failed:     break;
    }
    return {crypto::StreamStatus::Failed, 0};
}

// Ceka na soket podle toho, co TLS chce. Chyba: Timeout, Cancelled, Io.
Status waitFor(net::TcpSocket& socket, crypto::TlsStatus want, SteadyClock::time_point deadline, net::Waker* cancel) {
    const int remaining = millisecondsUntil(deadline);
    if (remaining == 0) return makeError(ErrorCode::Timeout, "timed out");
    const net::WaitResult waited = socket.wait(want == crypto::TlsStatus::WantRead, want == crypto::TlsStatus::WantWrite, remaining, cancel);
    if (waited.woken) return makeError(ErrorCode::Cancelled, "cancelled");
    if (waited.failed) return makeError(ErrorCode::Io, "connection failed");
    if (waited.timed_out) return makeError(ErrorCode::Timeout, "timed out");
    return okStatus();
}

}  // namespace

SecureSocket::~SecureSocket() {
    tls_.reset();   // TLS pred soketem (drzi ukazatel na proud)
    socket_.close();
}

crypto::StreamResult SecureSocket::send(crypto::ByteView data) { return streamResult(socket_.send(data)); }

crypto::StreamResult SecureSocket::receive(std::span<uint8_t> buffer) { return streamResult(socket_.receive(buffer)); }

SecureSocket::OpenResult SecureSocket::open(const RelayAddress& address, const TransportOptions& options,
                                            SteadyClock::time_point deadline, net::Waker* cancel) {
    OpenResult result;
    const auto failureOf = [](const Error& error) {
        switch (error.code) {
            case ErrorCode::NotFound:  return ConnectFailure::Dns;
            case ErrorCode::Timeout:
            case ErrorCode::Cancelled: return ConnectFailure::Timeout;
            default:                   return ConnectFailure::Tcp;
        }
    };
    const Result<std::vector<net::ProxyStep>> steps = net::proxySteps(
        address.host, address.port, options.proxy, std::max(1, std::min(options.connect_timeout_ms, millisecondsUntil(deadline))), cancel);
    if (!steps.ok()) {
        result.failure = steps.error().code == ErrorCode::Cancelled ? ConnectFailure::Timeout : ConnectFailure::Proxy;
        result.error = steps.error();
        return result;
    }
    net::TcpSocket socket;
    std::string    via;
    for (const net::ProxyStep& step : steps.value()) {
        if (step.direct) {
            net::ConnectOptions connect;
            connect.timeout_ms = std::max(1, std::min(options.connect_timeout_ms, millisecondsUntil(deadline)));
            Result<net::TcpSocket> connected = net::TcpSocket::connect(address.host, address.port, connect, cancel);
            if (connected.ok()) {
                socket = connected.take();
                break;
            }
            result.error = connected.error();
            result.failure = failureOf(connected.error());
        } else {
            TunnelTarget target{address.host, address.port, userAgentOf(options), options.proxy_password};
            bool reached = false;
            Result<net::TcpSocket> tunnel =
                openProxyTunnel(step, target, deadline, options.connect_timeout_ms, cancel, reached);
            if (tunnel.ok()) {
                socket = tunnel.take();
                via = step.text();
                break;
            }
            result.error = makeError(tunnel.error().code, "proxy " + step.text() + ": " + tunnel.error().message);
            result.failure = tunnel.error().code == ErrorCode::Cancelled ? ConnectFailure::Timeout : ConnectFailure::Proxy;
            if (reached) break;   // dalsi polozka seznamu jen po selhani jmena nebo TCP
        }
        if (result.failure == ConnectFailure::Timeout && millisecondsUntil(deadline) == 0) break;
    }
    if (!socket.isOpen()) {
        net::forgetProxies();   // pristi pokus zjisti nastaveni znovu
        return result;
    }
    result.failure = ConnectFailure::None;
    result.error = Error{};
    if (options.on_proxy) options.on_proxy(via);
    std::unique_ptr<SecureSocket> secure(new SecureSocket());
    secure->socket_ = std::move(socket);
    secure->proxy_ = via;

    crypto::TlsClient::Config config;
    config.server_name = address.host;
    config.trust = options.trust;
    config.stream = secure.get();
    Result<std::unique_ptr<crypto::TlsClient>> tls = crypto::TlsClient::create(config);
    if (!tls.ok()) {
        result.failure = tls.error().code == ErrorCode::NotFound ? ConnectFailure::Certificate : ConnectFailure::Tls;
        result.error = tls.error();
        return result;
    }
    secure->tls_ = tls.take();
    for (;;) {
        const crypto::TlsStatus status = secure->tls_->handshake();
        if (status == crypto::TlsStatus::Ok) break;
        if (status == crypto::TlsStatus::WantRead || status == crypto::TlsStatus::WantWrite) {
            const Status waited = waitFor(secure->socket_, status, deadline, cancel);
            if (waited.ok()) continue;
            result.failure = waited.code == ErrorCode::Io ? ConnectFailure::Tls : ConnectFailure::Timeout;
            result.error = makeError(waited.code, "TLS handshake: " + waited.message);
            return result;
        }
        result.failure = secure->tls_->failure() == crypto::TlsFailure::Certificate ? ConnectFailure::Certificate : ConnectFailure::Tls;
        result.error = secure->tls_->error();
        return result;
    }
    result.socket = std::move(secure);
    return result;
}

Status SecureSocket::writeAll(ByteView data, SteadyClock::time_point deadline, net::Waker* cancel) {
    while (!data.empty()) {
        const crypto::TlsResult written = tls_->write(data);
        if (written.status == crypto::TlsStatus::Ok) {
            data = data.subspan(written.bytes);
            continue;
        }
        if (written.status == crypto::TlsStatus::WantRead || written.status == crypto::TlsStatus::WantWrite) {
            const Status waited = waitFor(socket_, written.status, deadline, cancel);
            if (!waited.ok()) return waited;
            continue;
        }
        return makeError(ErrorCode::Io, "connection was lost while sending");
    }
    return okStatus();
}

Result<size_t> SecureSocket::readSome(std::span<uint8_t> buffer, SteadyClock::time_point deadline, net::Waker* cancel) {
    for (;;) {
        const crypto::TlsResult got = tls_->read(buffer);
        if (got.status == crypto::TlsStatus::Ok) return got.bytes;
        if (got.status == crypto::TlsStatus::Closed) return size_t{0};
        if (got.status == crypto::TlsStatus::WantRead || got.status == crypto::TlsStatus::WantWrite) {
            const Status waited = waitFor(socket_, got.status, deadline, cancel);
            if (!waited.ok()) return waited;
            continue;
        }
        return makeError(ErrorCode::Io, "connection was lost while receiving");
    }
}

void SecureSocket::shutdown() noexcept {
    if (tls_ != nullptr) (void)tls_->closeNotify();
    socket_.shutdownSend();
    socket_.close();
}

std::string SecureSocket::description() const {
    std::string text = proxy_.empty() ? socket_.peerAddress() : "via proxy " + proxy_;
    const std::string version = tls_ != nullptr ? tls_->protocolVersion() : std::string();
    if (!version.empty()) text += ", " + version;
    return text;
}

}  // namespace ithaca::apssh::transport
