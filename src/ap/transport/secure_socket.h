// @component ap_transport
// @purpose   Soket TCP s klientem TLS: otevreni s casovou mezi a rozlisenim duvodu selhani, neblokujici cteni a zapis, pomocne blokujici operace.
// @depends   net, crypto
// @thread    any
//
// Vnitrni hlavicka transportu (neni v include/). Spolecny zaklad klienta HTTP i WebSocketu.
#pragma once

#include <ithaca/ap/transport/http_client.h>
#include <ithaca/ap/transport/link.h>
#include <ithaca/ap/transport/relay_address.h>
#include <ithaca/ap/transport/transport_options.h>
#include <ithaca/crypto/tls.h>
#include <ithaca/net/socket.h>

#include <chrono>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ithaca::ap::transport {

using SteadyClock = std::chrono::steady_clock;

// Zbyvajici cas do meze v ms (0 = uz uplynula).
int millisecondsUntil(SteadyClock::time_point deadline) noexcept;
// Hlavicka User-Agent podle voleb.
std::string userAgentOf(const TransportOptions& options);
// Zda je `host` verejne DNS jmeno (ne IP literal, ne .localhost/.local/.test/.invalid/.example).
bool isPublicDnsHost(std::string_view host) noexcept;
// Rozbor odpovedi DoH JSON (application/dns-json) pro A (1) a AAAA (28): vraci platne ciselne
// IP literaly overene pres AI_NUMERICHOST (CNAME a neplatne hodnoty ignoruje).
std::vector<std::string> parseDohAddressResponse(std::string_view json_body);
// Interni HTTP GET s existujici casovou mezi a budikem zruseni (pouziva httpGet i zalozni DoH).
Result<HttpResponse> httpGetBounded(const RelayAddress& relay, std::string_view path_and_query, std::string_view accept,
                                    std::string_view connect_host, const TransportOptions& options,
                                    SteadyClock::time_point deadline, net::Waker* cancel,
                                    ConnectFailure* failure = nullptr);

class SecureSocket final : private crypto::ByteStream {
public:
    struct OpenResult {
        std::unique_ptr<SecureSocket> socket;
        ConnectFailure                failure = ConnectFailure::None;
        Error                         error;
    };
    // Spoji TCP (pri primem spojeni na `connect_host`, je-li neprazdny; jinak `address.host`)
    // a dokonci handshake TLS (SNI a overeni certifikatu vzdy pro `address.host`) do `deadline`.
    static OpenResult open(const RelayAddress& address, const TransportOptions& options, SteadyClock::time_point deadline,
                           net::Waker* cancel, std::string_view connect_host = {});
    ~SecureSocket() override;

    // Neblokujici operace TLS.
    crypto::TlsResult read(std::span<uint8_t> buffer) { return tls_->read(buffer); }
    crypto::TlsResult write(ByteView data) { return tls_->write(data); }
    bool hasBufferedData() const { return tls_->hasBufferedData(); }
    net::WaitResult wait(bool want_read, bool want_write, int timeout_ms, net::Waker* waker) noexcept {
        return socket_.wait(want_read, want_write, timeout_ms, waker);
    }
    const Error& tlsError() const noexcept { return tls_->error(); }

    // Blokujici pomocnici s mezi (handshake HTTP). Chyby: Timeout, Cancelled, Io.
    Status writeAll(ByteView data, SteadyClock::time_point deadline, net::Waker* cancel);
    // Precte aspon 1 bajt; 0 = protejsek zavrel.
    Result<size_t> readSome(std::span<uint8_t> buffer, SteadyClock::time_point deadline, net::Waker* cancel);

    // Radny konec: close_notify (bez cekani) a zavreni soketu.
    void shutdown() noexcept;
    // "203.0.113.7:443, TLSv1.3".
    std::string description() const;
    // "host:port" pouzite proxy; prazdne = napremo.
    const std::string& proxy() const noexcept { return proxy_; }

private:
    SecureSocket() = default;
    crypto::StreamResult send(crypto::ByteView data) override;
    crypto::StreamResult receive(std::span<uint8_t> buffer) override;

    net::TcpSocket                     socket_;
    std::unique_ptr<crypto::TlsClient> tls_;
    std::string                        proxy_;
};

}  // namespace ithaca::ap::transport
