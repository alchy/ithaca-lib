// @component ap_transport
// @purpose   CONNECT pres HTTP proxy: zadost, cteni hlavicek s mezi, dopiti tela 407 a overovaci kola.
// @depends   core, crypto, net
// @thread    any
#include "proxy_tunnel.h"

#include "proxy_auth.h"

#include <ithaca/crypto/secret_bytes.h>

#include <ithaca/core/result.h>
#include <ithaca/net/socket.h>
#include <ithaca/net/system_proxy.h>

#include <algorithm>
#include <array>
#include <vector>

namespace ithaca::ap::transport {
namespace {

using Clock = std::chrono::steady_clock;

constexpr size_t kHeadMax = 16 * 1024;
constexpr size_t kBodyMax = 64 * 1024;
constexpr int    kRounds = 4;   // bez udaju + nejvys tri kola overeni

int left(Clock::time_point deadline) {
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
    return ms <= 0 ? 0 : static_cast<int>(std::min<long long>(ms, 0x7fffffff));
}

constexpr char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string encode(std::span<const uint8_t> data) {
    std::string result;
    for (size_t i = 0; i < data.size(); i += 3) {
        const size_t   rest = data.size() - i;
        const uint32_t block = (data[i] << 16) | (rest > 1 ? data[i + 1] << 8 : 0) | (rest > 2 ? data[i + 2] : 0);
        result += kAlphabet[(block >> 18) & 63];
        result += kAlphabet[(block >> 12) & 63];
        result += rest > 1 ? kAlphabet[(block >> 6) & 63] : '=';
        result += rest > 2 ? kAlphabet[block & 63] : '=';
    }
    return result;
}

std::vector<uint8_t> decode(std::string_view text) {
    std::vector<uint8_t> result;
    uint32_t             block = 0;
    int                  bits = 0;
    for (const char c : text) {
        const char* found = std::find(kAlphabet, kAlphabet + 64, c);
        if (found == kAlphabet + 64) break;
        block = (block << 6) | static_cast<uint32_t>(found - kAlphabet);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            result.push_back(static_cast<uint8_t>((block >> bits) & 0xff));
        }
    }
    return result;
}

std::string lower(std::string_view text) {
    std::string result(text);
    for (char& c : result)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return result;
}

struct Head {
    int                      status = 0;
    bool                     close = false;
    bool                     chunked = false;
    bool                     has_length = false;
    size_t                   length = 0;
    std::vector<std::string> challenges;   // hodnoty vsech Proxy-Authenticate
};

bool parseHead(std::string_view text, Head& head) {
    if (text.rfind("HTTP/1.", 0) != 0 || text.size() < 12 || text[8] != ' ') return false;
    for (size_t i = 9; i < 12; ++i) {
        if (text[i] < '0' || text[i] > '9') return false;
        head.status = head.status * 10 + (text[i] - '0');
    }
    head.close = text[7] == '0';
    for (size_t at = text.find("\r\n"); at != std::string_view::npos; at = text.find("\r\n", at)) {
        at += 2;
        const std::string_view line = text.substr(at, text.find("\r\n", at) - at);
        const size_t           colon = line.find(':');
        if (colon == std::string_view::npos) continue;
        const std::string name = lower(line.substr(0, colon));
        std::string_view  value = line.substr(colon + 1);
        while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) value.remove_prefix(1);
        while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) value.remove_suffix(1);
        if (name == "proxy-authenticate") head.challenges.emplace_back(value);
        else if (name == "connection" || name == "proxy-connection") head.close = lower(value).find("close") != std::string::npos;
        else if (name == "transfer-encoding") head.chunked = lower(value).find("chunked") != std::string::npos;
        else if (name == "content-length") {
            head.has_length = true;
            head.length = 0;
            for (const char c : value) {
                if (c < '0' || c > '9' || head.length > kBodyMax) break;
                head.length = head.length * 10 + static_cast<size_t>(c - '0');
            }
        }
    }
    return true;
}

// Vyzva schematu `scheme`: true a `token` (muze byt prazdny), kdyz ji proxy nabizi. Jedna hlavicka
// muze nest vic vyzev oddelenych carkou (mimo uvozovky); parametry ("realm=...") nazev schematu nejsou.
bool offered(const Head& head, std::string_view scheme, std::string& token) {
    for (const std::string& header : head.challenges) {
        bool   quoted = false;
        size_t from = 0;
        for (size_t i = 0; i <= header.size(); ++i) {
            if (i < header.size() && header[i] == '"') quoted = !quoted;
            if (i < header.size() && (quoted || header[i] != ',')) continue;
            std::string_view text = std::string_view(header).substr(from, i - from);
            from = i + 1;
            while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
            while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
            const size_t space = text.find(' ');
            if (lower(text.substr(0, space)) != lower(scheme)) continue;
            token = space == std::string_view::npos ? std::string() : std::string(text.substr(space + 1));
            return true;
        }
    }
    return false;
}

class Stream {
public:
    Stream(net::TcpSocket& socket, Clock::time_point deadline, net::Waker* cancel) : socket_(socket), deadline_(deadline), cancel_(cancel) {}

    Status send(std::string_view text) {
        std::span<const uint8_t> data(reinterpret_cast<const uint8_t*>(text.data()), text.size());
        while (!data.empty()) {
            const net::IoResult sent = socket_.send(data);
            if (sent.status == net::IoStatus::Ok) {
                data = data.subspan(sent.bytes);
                continue;
            }
            if (sent.status != net::IoStatus::WouldBlock) return makeError(ErrorCode::Io, "the proxy closed the connection");
            if (const Status waited = wait(false); !waited.ok()) return waited;
        }
        return okStatus();
    }

    // Prida do bufferu dalsi data.
    Status more() {
        std::array<uint8_t, 2048> chunk{};
        for (;;) {
            const net::IoResult got = socket_.receive(chunk);
            if (got.status == net::IoStatus::Ok) {
                buffer.append(reinterpret_cast<const char*>(chunk.data()), got.bytes);
                return okStatus();
            }
            if (got.status != net::IoStatus::WouldBlock) return makeError(ErrorCode::Io, "the proxy closed the connection");
            if (const Status waited = wait(true); !waited.ok()) return waited;
        }
    }

    std::string buffer;

private:
    Status wait(bool read) {
        const int remaining = left(deadline_);
        if (remaining == 0) return makeError(ErrorCode::Timeout, "the proxy does not answer");
        const net::WaitResult waited = socket_.wait(read, !read, remaining, cancel_);
        if (waited.woken) return makeError(ErrorCode::Cancelled, "cancelled");
        if (waited.failed) return makeError(ErrorCode::Io, "connection to the proxy failed");
        if (waited.timed_out) return makeError(ErrorCode::Timeout, "the proxy does not answer");
        return okStatus();
    }

    net::TcpSocket&   socket_;
    Clock::time_point deadline_;
    net::Waker*       cancel_;
};

// Docte telo odpovedi 407, aby slo stejnym spojenim pokracovat. false = nejde (pak nove spojeni).
bool drain(Stream& stream, const Head& head) {
    // Radek zakonceny CRLF od zacatku bufferu; false = nedorazil.
    const auto line = [&](std::string& out) {
        size_t end = stream.buffer.find("\r\n");
        while (end == std::string::npos) {
            if (stream.buffer.size() > kBodyMax || !stream.more().ok()) return false;
            end = stream.buffer.find("\r\n");
        }
        out = stream.buffer.substr(0, end);
        stream.buffer.erase(0, end + 2);
        return true;
    };
    const auto skip = [&](size_t count) {
        while (stream.buffer.size() < count) {
            if (!stream.more().ok()) return false;
        }
        stream.buffer.erase(0, count);
        return true;
    };
    if (head.chunked) {
        std::string text;
        for (size_t total = 0;;) {
            if (!line(text)) return false;
            size_t size = 0, digits = 0;
            for (const char c : text) {
                const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                if (digit < 0 || size > kBodyMax) break;
                size = size * 16 + static_cast<size_t>(digit);
                ++digits;
            }
            total += size;
            if (digits == 0 || total > kBodyMax) return false;
            if (size == 0) break;
            if (!skip(size + 2)) return false;
        }
        do {   // zapati az po prazdny radek
            if (!line(text)) return false;
        } while (!text.empty());
        return stream.buffer.empty();
    }
    // Bez udane delky telo konci az zavrenim spojeni.
    if (!head.has_length || head.length > kBodyMax) return false;
    return skip(head.length) && stream.buffer.empty();
}

}  // namespace

Result<net::TcpSocket> openProxyTunnel(const net::ProxyStep& proxy, const TunnelTarget& target, Clock::time_point deadline,
                                       int connect_timeout_ms, net::Waker* cancel, bool& connected) {
    connected = false;
    const auto connect = [&]() -> Result<net::TcpSocket> {
        net::ConnectOptions options;
        options.timeout_ms = std::max(1, std::min(connect_timeout_ms, left(deadline)));
        return net::TcpSocket::connect(proxy.host, proxy.port, options, cancel);
    };
    Result<net::TcpSocket> first = connect();
    if (!first.ok()) return first.error();
    connected = true;
    net::TcpSocket socket = first.take();

    const std::string authority =
        (target.host.find(':') != std::string::npos ? "[" + target.host + "]" : target.host) + ":" + std::to_string(target.port);
    // Zadna cast zadosti nesmi nest ridici znaky (vlozeni dalsi hlavicky).
    for (const std::string* part : {&authority, &target.user_agent}) {
        if (std::any_of(part->begin(), part->end(), [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7f; }))
            return makeError(ErrorCode::InvalidArgument, "invalid characters in the request for the proxy");
    }
    // Ucet Windows jen pro proxy, kterou urcil uzivatel nebo spravce - ne promenna prostredi ani WPAD.
    const bool system_account = proxy.source == net::ProxySource::Setting || proxy.source == net::ProxySource::SystemManual ||
                                proxy.source == net::ProxySource::PacUrl;
    const auto denied = [](std::string text) { return makeError(ErrorCode::VerificationFailed, std::move(text)); };

    std::unique_ptr<ProxyAuth> auth;
    std::string                scheme;          // zvolene schema po prvni 407
    std::string                authorization;   // hodnota pro dalsi zadost
    struct WipeGuard {
        std::string& value;
        ~WipeGuard() {
            if (!value.empty()) crypto::secureZero(value.data(), value.size());
        }
    };
    const WipeGuard wipe_authorization{authorization};
    bool                       sent_token = false;
    for (int round = 0; round < kRounds; ++round) {
        Stream      stream(socket, deadline, cancel);
        std::string request;
        const WipeGuard wipe_request{request};
        request.reserve(128 + authority.size() * 2 + target.user_agent.size() + authorization.size());
        request += "CONNECT ";
        request += authority;
        request += " HTTP/1.1\r\nHost: ";
        request += authority;
        request += "\r\nUser-Agent: ";
        request += target.user_agent;
        request += "\r\nProxy-Connection: keep-alive\r\n";
        if (!authorization.empty()) {
            request += "Proxy-Authorization: ";
            request += authorization;
            request += "\r\n";
        }
        request += "\r\n";
        if (const Status sent = stream.send(request); !sent.ok()) return Error{sent.code, sent.message};
        size_t end = std::string::npos;
        while (end == std::string::npos) {
            if (stream.buffer.size() > kHeadMax) return makeError(ErrorCode::Format, "the proxy answer is too long");
            if (const Status got = stream.more(); !got.ok()) return Error{got.code, got.message};
            end = stream.buffer.find("\r\n\r\n");
        }
        Head head;
        if (!parseHead(std::string_view(stream.buffer).substr(0, end + 2), head))
            return makeError(ErrorCode::Format, "the proxy answer is not HTTP");
        stream.buffer.erase(0, end + 4);
        if (head.status >= 200 && head.status < 300) {
            // Za hlavickou nesmi nic byt: data od cile prijdou az po nasem TLS.
            if (!stream.buffer.empty()) return makeError(ErrorCode::Format, "the proxy sent data before the tunnel was used");
            return socket;
        }
        if (head.status != 407) return denied("the proxy refused the connection (HTTP " + std::to_string(head.status) + ")");

        std::string challenge;
        if (scheme.empty()) {
            if (!proxy.user.empty()) {
                if (!offered(head, "Basic", challenge)) return denied("the proxy does not accept a user name and password (Basic)");
                if (target.password.empty()) return denied("the proxy needs a password");
                scheme = "Basic";
            } else if (system_account) {
                for (const char* candidate : {"Negotiate", "NTLM"}) {
                    if (!offered(head, candidate, challenge)) continue;
                    auth = createSystemProxyAuth(candidate, proxy.host);
                    if (auth) {
                        scheme = candidate;
                        break;
                    }
                }
            }
            if (scheme.empty())
                return denied(system_account ? "the proxy asks for a login that is not available (set the proxy with a user name)"
                                             : "the proxy asks for a login; set it explicitly (--proxy) to use your account");
            challenge.clear();
        } else if (scheme == "Basic") {
            return denied("the proxy refused the user name or password");
        } else {
            if (!offered(head, scheme, challenge) || challenge.empty()) return denied("the proxy refused the Windows login");
        }

        const bool reusable = !head.close && drain(stream, head);
        if (!reusable) {
            // Uprostred vymeny NTLM / Negotiate je overeni vazane na spojeni.
            if (sent_token && scheme != "Basic") return denied("the proxy closed the connection during the login");
            Result<net::TcpSocket> again = connect();
            if (!again.ok()) return again.error();
            socket = again.take();
        }
        if (scheme == "Basic") {
            std::string pair;
            const WipeGuard wipe_pair{pair};
            pair.reserve(proxy.user.size() + 1 + target.password.size());
            pair += proxy.user;
            pair += ':';
            pair += target.password;
            std::string encoded = encode({reinterpret_cast<const uint8_t*>(pair.data()), pair.size()});
            const WipeGuard wipe_encoded{encoded};
            if (!authorization.empty()) crypto::secureZero(authorization.data(), authorization.size());
            authorization.clear();
            authorization.reserve(6 + encoded.size());
            authorization += "Basic ";
            authorization += encoded;
        } else {
            const Result<std::vector<uint8_t>> token = auth->next(decode(challenge));
            if (!token.ok()) return token.error();
            std::string encoded = encode(token.value());
            const WipeGuard wipe_encoded{encoded};
            if (!authorization.empty()) crypto::secureZero(authorization.data(), authorization.size());
            authorization.clear();
            authorization.reserve(scheme.size() + 1 + encoded.size());
            authorization += scheme;
            authorization += ' ';
            authorization += encoded;
        }
        sent_token = true;
    }
    return denied("the proxy login did not finish");
}

}  // namespace ithaca::ap::transport
