// @component ap_transport
// @purpose   Implementace SecureSocket: spojeni TCP, zalozni DoH preklad pri selhani systemoveho DNS, handshake TLS s mezi, prevod chyb na duvod selhani spojeni.
// @depends   core, net
// @thread    any
#include "secure_socket.h"

#include "proxy_tunnel.h"

#include <ithaca/core/version.h>
#include <ithaca/net/system_proxy.h>

#include <algorithm>
#include <climits>
#include <cstdint>
#include <utility>
#include <vector>

#if defined(_WIN32)
#  include <winsock2.h>
#  include <ws2tcpip.h>
#else
#  include <netdb.h>
#  include <sys/socket.h>
#  include <sys/types.h>
#endif

namespace ithaca::ap::transport {

int millisecondsUntil(SteadyClock::time_point deadline) noexcept {
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - SteadyClock::now()).count();
    return left <= 0 ? 0 : static_cast<int>(std::min<long long>(left, 0x7fffffff));
}

std::string userAgentOf(const TransportOptions& options) {
    if (!options.user_agent.empty()) return options.user_agent;
    return std::string("ap/") + core::versionString();
}

namespace {

bool isAsciiDigit(char c) noexcept { return c >= '0' && c <= '9'; }

bool isAsciiHex(char c) noexcept {
    return isAsciiDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

char toAsciiLowerChar(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

bool equalsIgnoreCase(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (toAsciiLowerChar(a[i]) != toAsciiLowerChar(b[i])) return false;
    }
    return true;
}

#if defined(_WIN32)
bool wsaReady() noexcept {
    static const bool ready = [] {
        WSADATA data{};
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return ready;
}
#else
bool wsaReady() noexcept { return true; }
#endif

// Overi, ze `text` je platny ciselny IP literal pro dany DNS typ (1 = A / IPv4, 28 = AAAA / IPv6).
// Prijima jen kanonicke znaky bez zone ID (`%`) a potvrzuje pres getaddrinfo(AI_NUMERICHOST).
bool isValidIpLiteralForType(std::string_view text, int rr_type) noexcept {
    if (text.empty() || text.size() > 64) return false;
    int family = AF_UNSPEC;
    if (rr_type == 1) {
        family = AF_INET;
        bool has_dot = false;
        for (const char c : text) {
            if (c == '.') has_dot = true;
            else if (!isAsciiDigit(c)) return false;
        }
        if (!has_dot) return false;
    } else if (rr_type == 28) {
        family = AF_INET6;
        bool has_colon = false;
        for (const char c : text) {
            if (c == ':') has_colon = true;
            else if (!isAsciiHex(c) && c != '.') return false;
        }
        if (!has_colon) return false;
    } else {
        return false;
    }
    if (!wsaReady()) return false;
    addrinfo hints{};
    hints.ai_family = family;
    hints.ai_flags = AI_NUMERICHOST;
    addrinfo* result = nullptr;
    const std::string copy(text);
    if (getaddrinfo(copy.c_str(), nullptr, &hints, &result) != 0 || result == nullptr) return false;
    freeaddrinfo(result);
    return true;
}

// Kompaktni rekurzivni rozbor JSON (RFC 8259) pro odpovedi DoH application/dns-json bez zavislosti na io/json.
struct JsonReader {
    const char* ptr = nullptr;
    const char* end = nullptr;

    void skipWs() noexcept {
        while (ptr < end && (*ptr == ' ' || *ptr == '\t' || *ptr == '\r' || *ptr == '\n')) ++ptr;
    }

    bool consume(char ch) noexcept {
        skipWs();
        if (ptr < end && *ptr == ch) {
            ++ptr;
            return true;
        }
        return false;
    }

    bool skipLiteral(const char* lit) noexcept {
        skipWs();
        while (*lit != '\0') {
            if (ptr >= end || *ptr != *lit) return false;
            ++ptr;
            ++lit;
        }
        return true;
    }

    bool parseHex4(uint32_t& out) noexcept {
        if (end - ptr < 4) return false;
        uint32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = *ptr++;
            uint32_t digit = 0;
            if (c >= '0' && c <= '9') digit = static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') digit = static_cast<uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') digit = static_cast<uint32_t>(c - 'A' + 10);
            else return false;
            value = (value << 4) | digit;
        }
        out = value;
        return true;
    }

    static void appendUtf8(std::string& out, uint32_t cp) {
        if (cp <= 0x7F) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    bool parseStringImpl(std::string* out) {
        skipWs();
        if (ptr >= end || *ptr != '"') return false;
        ++ptr;
        if (out != nullptr) out->clear();
        while (ptr < end) {
            const char c = *ptr++;
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c == '\\') {
                if (ptr >= end) return false;
                const char esc = *ptr++;
                char decoded = '\0';
                switch (esc) {
                    case '"':  decoded = '"'; break;
                    case '\\': decoded = '\\'; break;
                    case '/':  decoded = '/'; break;
                    case 'b':  decoded = '\b'; break;
                    case 'f':  decoded = '\f'; break;
                    case 'n':  decoded = '\n'; break;
                    case 'r':  decoded = '\r'; break;
                    case 't':  decoded = '\t'; break;
                    case 'u': {
                        uint32_t cp = 0;
                        if (!parseHex4(cp)) return false;
                        if (cp >= 0xD800 && cp <= 0xDBFF) {
                            if (end - ptr < 2 || ptr[0] != '\\' || ptr[1] != 'u') return false;
                            ptr += 2;
                            uint32_t low = 0;
                            if (!parseHex4(low) || low < 0xDC00 || low > 0xDFFF) return false;
                            cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                        } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                            return false;
                        }
                        if (out != nullptr) {
                            if (out->size() > 4096) return false;
                            appendUtf8(*out, cp);
                        }
                        continue;
                    }
                    default:
                        return false;
                }
                if (out != nullptr) {
                    if (out->size() > 4096) return false;
                    out->push_back(decoded);
                }
            } else if (out != nullptr) {
                if (out->size() > 4096) return false;
                out->push_back(c);
            }
        }
        return false;
    }

    bool parseString(std::string& out) { return parseStringImpl(&out); }
    bool skipString() { return parseStringImpl(nullptr); }

    bool parseInt(int& out) noexcept {
        skipWs();
        if (ptr >= end) return false;
        const char* start = ptr;
        bool negative = false;
        if (*ptr == '-') {
            negative = true;
            ++ptr;
            if (ptr >= end) return false;
        }
        int64_t value = 0;
        if (*ptr == '0') {
            ++ptr;
            if (ptr < end && isAsciiDigit(*ptr)) return false;
        } else if (*ptr >= '1' && *ptr <= '9') {
            while (ptr < end && isAsciiDigit(*ptr)) {
                value = value * 10 + (*ptr - '0');
                if (value > static_cast<int64_t>(INT_MAX) + 1) return false;
                ++ptr;
            }
        } else {
            return false;
        }
        if (ptr < end && (*ptr == '.' || *ptr == 'e' || *ptr == 'E')) {
            ptr = start;
            return false;
        }
        if (negative) {
            value = -value;
            if (value < INT_MIN) return false;
        } else if (value > INT_MAX) {
            return false;
        }
        out = static_cast<int>(value);
        return true;
    }

    bool skipNumber() noexcept {
        skipWs();
        if (ptr >= end) return false;
        if (*ptr == '-') ++ptr;
        if (ptr >= end) return false;
        if (*ptr == '0') {
            ++ptr;
        } else if (*ptr >= '1' && *ptr <= '9') {
            while (ptr < end && isAsciiDigit(*ptr)) ++ptr;
        } else {
            return false;
        }
        if (ptr < end && *ptr == '.') {
            ++ptr;
            if (ptr >= end || !isAsciiDigit(*ptr)) return false;
            while (ptr < end && isAsciiDigit(*ptr)) ++ptr;
        }
        if (ptr < end && (*ptr == 'e' || *ptr == 'E')) {
            ++ptr;
            if (ptr < end && (*ptr == '+' || *ptr == '-')) ++ptr;
            if (ptr >= end || !isAsciiDigit(*ptr)) return false;
            while (ptr < end && isAsciiDigit(*ptr)) ++ptr;
        }
        return true;
    }

    bool skipValue(int depth) {
        if (depth > 32) return false;
        skipWs();
        if (ptr >= end) return false;
        switch (*ptr) {
            case '"': return skipString();
            case 't': return skipLiteral("true");
            case 'f': return skipLiteral("false");
            case 'n': return skipLiteral("null");
            case '{': {
                ++ptr;
                if (consume('}')) return true;
                for (;;) {
                    if (!skipString() || !consume(':') || !skipValue(depth + 1)) return false;
                    if (consume(',')) continue;
                    return consume('}');
                }
            }
            case '[': {
                ++ptr;
                if (consume(']')) return true;
                for (;;) {
                    if (!skipValue(depth + 1)) return false;
                    if (consume(',')) continue;
                    return consume(']');
                }
            }
            default:
                if (*ptr == '-' || isAsciiDigit(*ptr)) return skipNumber();
                return false;
        }
    }
};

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

// Zalozni preklad A/AAAA pres HTTPS DoH primo na 1.1.1.1 (Cloudflare) a 8.8.8.8 (Google), kdyz
// mistni systemovy UDP DNS selze nebo vyprsi. Vola httpGetBounded s neprazdnym `connect_host`,
// takze nikdy nevola sebe sama rekurzivne a neposila zadny UDP DNS paket.
std::vector<std::string> resolveViaDoh(std::string_view host, const TransportOptions& options,
                                       SteadyClock::time_point deadline, net::Waker* cancel, bool& cancelled) {
    cancelled = false;
    const int total_remaining = millisecondsUntil(deadline);
    if (total_remaining <= 250) return {};

    if (!host.empty() && host.back() == '.') host.remove_suffix(1);
    std::string lower_host;
    lower_host.reserve(host.size());
    for (const char c : host) lower_host.push_back(toAsciiLowerChar(c));
    if (lower_host.empty()) return {};

    // Rezervujeme cast zbyvajiciho casu pro DoH, aby zbyl cas na TCP + TLS k cili.
    const int                     doh_budget_ms = std::min(std::max(total_remaining / 2, 200), 4000);
    const SteadyClock::time_point doh_deadline = SteadyClock::now() + std::chrono::milliseconds(doh_budget_ms);

    struct Resolver {
        const char* host;
        const char* connect_ip;
        const char* path_prefix;
    };
    static constexpr Resolver kResolvers[2] = {
        {"cloudflare-dns.com", "1.1.1.1", "/dns-query?name="},
        {"dns.google", "8.8.8.8", "/resolve?name="},
    };

    TransportOptions doh_options;
    doh_options.trust = crypto::TlsTrust::system();
    doh_options.proxy = "none";   // jsme uz v prime vetvi (step.direct): prime TCP bez proxy
    doh_options.max_http_body_size = 16u << 10;
    const std::string ua = userAgentOf(options);
    const bool        ua_valid = std::all_of(ua.begin(), ua.end(), [](char character) {
        const auto byte = static_cast<unsigned char>(character);
        return byte >= 0x20 && byte != 0x7F;
    });
    if (ua_valid) doh_options.user_agent = ua;

    std::vector<std::string> addresses;
    const auto appendUnique = [&](const std::vector<std::string>& parsed) {
        for (const std::string& ip : parsed) {
            if (std::find(addresses.begin(), addresses.end(), ip) == addresses.end()) {
                addresses.push_back(ip);
            }
        }
    };

    for (size_t i = 0; i < 2; ++i) {
        const int left_for_doh = millisecondsUntil(doh_deadline);
        if (left_for_doh <= 50) break;
        const int                     resolver_budget = std::max(50, left_for_doh / static_cast<int>(2 - i));
        const SteadyClock::time_point resolver_deadline =
            std::min(doh_deadline, SteadyClock::now() + std::chrono::milliseconds(resolver_budget));

        const RelayAddress resolver_addr{kResolvers[i].host, 443};
        bool               resolver_reachable = false;
        for (const char* rr_type : {"A", "AAAA"}) {
            const int query_left = millisecondsUntil(resolver_deadline);
            if (query_left <= 50) break;
            doh_options.connect_timeout_ms = query_left;
            doh_options.open_timeout_ms = query_left;

            const std::string          path = std::string(kResolvers[i].path_prefix) + lower_host + "&type=" + rr_type;
            const Result<HttpResponse> response =
                httpGetBounded(resolver_addr, path, "application/dns-json", kResolvers[i].connect_ip, doh_options,
                               resolver_deadline, cancel, nullptr);
            if (!response.ok()) {
                if (response.error().code == ErrorCode::Cancelled) {
                    cancelled = true;
                    return {};
                }
                if (!resolver_reachable) break;   // resolver se nepodarilo spojit ani pro A -> zkusit dalsi
                continue;
            }
            if (response.value().head.status != 200) {
                if (!resolver_reachable) break;
                continue;
            }
            resolver_reachable = true;
            appendUnique(parseDohAddressResponse(response.value().body));
        }
        if (!addresses.empty()) return addresses;
    }
    return addresses;
}

}  // namespace

bool isPublicDnsHost(std::string_view host) noexcept {
    if (host.empty()) return false;
    if (host.find(':') != std::string_view::npos || host.find('[') != std::string_view::npos ||
        host.find(']') != std::string_view::npos) {
        return false;
    }
    if (host.back() == '.') host.remove_suffix(1);
    if (host.empty() || host.size() > 253) return false;
    if (host.front() == '.' || host.back() == '.') return false;

    size_t           label_count = 0;
    std::string_view last_label;
    bool             all_ipv4_like = true;
    size_t           pos = 0;

    while (pos <= host.size()) {
        const size_t           dot = host.find('.', pos);
        const std::string_view label = dot == std::string_view::npos ? host.substr(pos) : host.substr(pos, dot - pos);
        if (label.empty() || label.size() > 63) return false;
        if (label.front() == '-' || label.back() == '-') return false;
        for (const char c : label) {
            const bool alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
            if (!alpha && !isAsciiDigit(c) && c != '-') return false;
        }
        const bool numeric_label = std::all_of(label.begin(), label.end(), isAsciiDigit);
        const bool hex_label = label.size() > 2 && label[0] == '0' && (label[1] == 'x' || label[1] == 'X') &&
                               std::all_of(label.begin() + 2, label.end(), isAsciiHex);
        if (!numeric_label && !hex_label) all_ipv4_like = false;
        last_label = label;
        ++label_count;
        if (dot == std::string_view::npos) break;
        pos = dot + 1;
    }

    if (label_count < 2 || all_ipv4_like) return false;
    if (std::all_of(last_label.begin(), last_label.end(), isAsciiDigit)) return false;
    if (equalsIgnoreCase(last_label, "localhost") || equalsIgnoreCase(last_label, "local") ||
        equalsIgnoreCase(last_label, "test") || equalsIgnoreCase(last_label, "invalid") ||
        equalsIgnoreCase(last_label, "example")) {
        return false;
    }
    return true;
}

std::vector<std::string> parseDohAddressResponse(std::string_view json_body) {
    JsonReader reader{json_body.data(), json_body.data() + json_body.size()};
    if (!reader.consume('{')) return {};

    bool                     has_status = false;
    int                      status = -1;
    bool                     truncated = false;
    std::vector<std::string> ips;

    if (!reader.consume('}')) {
        for (;;) {
            std::string key;
            if (!reader.parseString(key) || !reader.consume(':')) return {};
            if (key == "Status") {
                int val = 0;
                if (!reader.parseInt(val)) return {};
                status = val;
                has_status = true;
            } else if (key == "TC") {
                reader.skipWs();
                if (reader.ptr < reader.end && *reader.ptr == 't') {
                    if (!reader.skipLiteral("true")) return {};
                    truncated = true;
                } else if (reader.ptr < reader.end && *reader.ptr == 'f') {
                    if (!reader.skipLiteral("false")) return {};
                    truncated = false;
                } else {
                    int val = 0;
                    if (!reader.parseInt(val)) return {};
                    truncated = val != 0;
                }
            } else if (key == "Answer") {
                reader.skipWs();
                if (reader.ptr < reader.end && *reader.ptr == 'n') {
                    if (!reader.skipLiteral("null")) return {};
                } else {
                    if (!reader.consume('[')) return {};
                    if (!reader.consume(']')) {
                        for (;;) {
                            if (!reader.consume('{')) return {};
                            bool        has_type = false;
                            int         rr_type = 0;
                            bool        has_data = false;
                            std::string rr_data;
                            if (!reader.consume('}')) {
                                for (;;) {
                                    std::string field;
                                    if (!reader.parseString(field) || !reader.consume(':')) return {};
                                    reader.skipWs();
                                    if (field == "type") {
                                        int t = 0;
                                        if (!reader.parseInt(t)) return {};
                                        rr_type = t;
                                        has_type = true;
                                    } else if (field == "data" && reader.ptr < reader.end && *reader.ptr == '"') {
                                        if (!reader.parseString(rr_data)) return {};
                                        has_data = true;
                                    } else {
                                        if (!reader.skipValue(2)) return {};
                                    }
                                    if (reader.consume(',')) continue;
                                    if (!reader.consume('}')) return {};
                                    break;
                                }
                            }
                            if (has_type && has_data && (rr_type == 1 || rr_type == 28) &&
                                isValidIpLiteralForType(rr_data, rr_type)) {
                                if (std::find(ips.begin(), ips.end(), rr_data) == ips.end()) {
                                    ips.push_back(std::move(rr_data));
                                }
                            }
                            if (reader.consume(',')) continue;
                            if (!reader.consume(']')) return {};
                            break;
                        }
                    }
                }
            } else {
                if (!reader.skipValue(1)) return {};
            }
            if (reader.consume(',')) continue;
            if (!reader.consume('}')) return {};
            break;
        }
    }
    reader.skipWs();
    if (reader.ptr != reader.end) return {};
    if (!has_status || status != 0 || truncated) return {};
    return ips;
}

SecureSocket::~SecureSocket() {
    tls_.reset();   // TLS pred soketem (drzi ukazatel na proud)
    socket_.close();
}

crypto::StreamResult SecureSocket::send(crypto::ByteView data) { return streamResult(socket_.send(data)); }

crypto::StreamResult SecureSocket::receive(std::span<uint8_t> buffer) { return streamResult(socket_.receive(buffer)); }

SecureSocket::OpenResult SecureSocket::open(const RelayAddress& address, const TransportOptions& options,
                                            SteadyClock::time_point deadline, net::Waker* cancel,
                                            std::string_view connect_host) {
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
            const std::string target_host = connect_host.empty() ? address.host : std::string(connect_host);
            const bool        can_doh_fallback =
                connect_host.empty() && options.trust.isSystem() && isPublicDnsHost(address.host);

            const int remaining_before = millisecondsUntil(deadline);
            int       direct_timeout = std::max(1, std::min(options.connect_timeout_ms, remaining_before));
            if (can_doh_fallback && remaining_before > 500 && remaining_before - direct_timeout < 3000) {
                direct_timeout = std::max(1, std::min(direct_timeout, remaining_before / 2));
            }
            net::ConnectOptions connect;
            connect.timeout_ms = direct_timeout;
            Result<net::TcpSocket> connected = net::TcpSocket::connect(target_host, address.port, connect, cancel);
            if (connected.ok()) {
                socket = connected.take();
                break;
            }
            result.error = connected.error();
            result.failure = failureOf(connected.error());

            // Selhani / vyprseni mistniho UDP DNS pro verejne jmeno: zalozni HTTPS DoH A/AAAA primo na
            // 1.1.1.1 / 8.8.8.8 (bez rekurze, protoze DoH dotaz posila neprazdne connect_host).
            const bool dns_or_timeout =
                connected.error().code == ErrorCode::NotFound || connected.error().code == ErrorCode::Timeout;
            if (can_doh_fallback && dns_or_timeout && millisecondsUntil(deadline) > 250) {
                bool                           doh_cancelled = false;
                const std::vector<std::string> fallback_ips =
                    resolveViaDoh(address.host, options, deadline, cancel, doh_cancelled);
                if (doh_cancelled) {
                    result.error = makeError(ErrorCode::Cancelled, "connect was cancelled");
                    result.failure = ConnectFailure::Timeout;
                    break;
                }
                if (!fallback_ips.empty()) {
                    const size_t total = fallback_ips.size();
                    for (size_t i = 0; i < total; ++i) {
                        const int rem = millisecondsUntil(deadline);
                        if (rem <= 0) {
                            result.error = makeError(ErrorCode::Timeout, "connect timed out");
                            result.failure = ConnectFailure::Timeout;
                            break;
                        }
                        net::ConnectOptions ip_connect;
                        ip_connect.timeout_ms = std::max(
                            1, std::min(options.connect_timeout_ms, std::max(1, rem / static_cast<int>(total - i))));
                        Result<net::TcpSocket> ip_socket =
                            net::TcpSocket::connect(fallback_ips[i], address.port, ip_connect, cancel);
                        if (ip_socket.ok()) {
                            socket = ip_socket.take();
                            break;
                        }
                        result.error = ip_socket.error();
                        result.failure = failureOf(ip_socket.error());
                        if (ip_socket.error().code == ErrorCode::Cancelled) break;
                    }
                    if (socket.isOpen()) break;
                }
            }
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

}  // namespace ithaca::ap::transport
