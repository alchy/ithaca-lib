// @component ap_transport
// @purpose   Rozbor adresy relay, hlavicka Host, cesta datove nohy a jmena vyctu transportu.
// @depends   -
// @thread    any
#include <ithaca/ap/transport/link.h>
#include <ithaca/ap/transport/relay_address.h>

#include <algorithm>

namespace ithaca::ap::transport {

namespace {

Error invalidAddress(const char* reason) {
    return makeError(ErrorCode::InvalidArgument, std::string("relay address: ") + reason);
}

bool hostCharacter(char character) noexcept {
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
           (character >= '0' && character <= '9') || character == '.' || character == '-';
}

bool addressCharacter(char character) noexcept {   // IPv6 v zavorkach
    return (character >= 'a' && character <= 'f') || (character >= 'A' && character <= 'F') ||
           (character >= '0' && character <= '9') || character == ':' || character == '.';
}

Result<uint16_t> parsePort(std::string_view text) {
    if (text.empty() || text.size() > 5) return invalidAddress("port is not valid");
    uint32_t port = 0;
    for (const char character : text) {
        if (character < '0' || character > '9') return invalidAddress("port is not valid");
        port = port * 10 + static_cast<uint32_t>(character - '0');
    }
    if (port == 0 || port > 65535) return invalidAddress("port is not valid");
    return static_cast<uint16_t>(port);
}

}  // namespace

const char* connectFailureName(ConnectFailure failure) noexcept {
    switch (failure) {
        case ConnectFailure::None:        return "";
        case ConnectFailure::Dns:         return "dns";
        case ConnectFailure::Tcp:         return "tcp";
        case ConnectFailure::Tls:         return "tls";
        case ConnectFailure::Certificate: return "certificate";
        case ConnectFailure::WebSocket:   return "websocket";
        case ConnectFailure::Timeout:     return "timeout";
        case ConnectFailure::Proxy:       return "proxy";
    }
    return "";
}

const char* linkCloseCauseName(LinkCloseCause cause) noexcept {
    switch (cause) {
        case LinkCloseCause::Local:             return "local";
        case LinkCloseCause::Peer:              return "peer";
        case LinkCloseCause::Network:           return "network";
        case LinkCloseCause::ProtocolViolation: return "protocol";
    }
    return "";
}

Result<RelayAddress> RelayAddress::parse(std::string_view text) {
    RelayAddress address;
    if (text.empty()) return invalidAddress("is empty");
    if (text.size() > 300) return invalidAddress("is too long");
    std::string_view port;
    if (text.front() == '[') {
        const size_t close = text.find(']');
        if (close == std::string_view::npos) return invalidAddress("IPv6 address has no closing bracket");
        const std::string_view host = text.substr(1, close - 1);
        if (host.empty() || !std::all_of(host.begin(), host.end(), addressCharacter)) return invalidAddress("IPv6 address is not valid");
        address.host = std::string(host);
        const std::string_view rest = text.substr(close + 1);
        if (!rest.empty()) {
            if (rest.front() != ':') return invalidAddress("unexpected text after the IPv6 address");
            port = rest.substr(1);
            if (port.empty()) return invalidAddress("port is not valid");
        }
    } else {
        const size_t colon = text.find(':');
        const std::string_view host = text.substr(0, colon);
        if (host.empty() || host.size() > 253 || !std::all_of(host.begin(), host.end(), hostCharacter)) {
            return invalidAddress("host must be a DNS name or an IP address without scheme and path");
        }
        if (host.front() == '-' || host.front() == '.' || host.back() == '-' || host.find("..") != std::string_view::npos) {
            return invalidAddress("host name is not valid");
        }
        address.host = std::string(host);
        if (colon != std::string_view::npos) {
            port = text.substr(colon + 1);
            if (port.empty()) return invalidAddress("port is not valid");
        }
    }
    if (!port.empty()) {
        const Result<uint16_t> parsed = parsePort(port);
        if (!parsed.ok()) return parsed.error();
        address.port = parsed.value();
    }
    return address;
}

std::string RelayAddress::hostHeader() const {
    const bool ipv6 = host.find(':') != std::string::npos;
    std::string text = ipv6 ? "[" + host + "]" : host;
    if (port != kDefaultRelayPort) text += ":" + std::to_string(port);
    return text;
}

std::string RelayAddress::display() const {
    const bool ipv6 = host.find(':') != std::string::npos;
    return (ipv6 ? "[" + host + "]" : host) + ":" + std::to_string(port);
}

bool RelayAddress::sameEndpoint(const RelayAddress& other) const noexcept {
    if (port != other.port || host.size() != other.host.size()) return false;
    for (size_t i = 0; i < host.size(); ++i) {
        char a = host[i];
        char b = other.host[i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

Result<std::string> legPath(std::string_view leg_node) {
    const bool valid = !leg_node.empty() && leg_node.size() <= 16 &&
                       std::all_of(leg_node.begin(), leg_node.end(), [](char character) {
                           return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9');
                       });
    if (!valid) return makeError(ErrorCode::InvalidArgument, "leg node must be 1-16 characters a-z, 0-9");
    return "/ap/v1/leg/" + std::string(leg_node);
}

}  // namespace ithaca::ap::transport
