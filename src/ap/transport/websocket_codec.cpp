// @component ap_transport
// @purpose   Implementace kodeku WebSocketu: base64 a SHA-1 pro handshake, maskovani a rozbor ramcu, hlavicka HTTP.
// @depends   -
// @thread    any
//
// SHA-1 je tu jen kvuli Sec-WebSocket-Accept (RFC 6455, 4.2.2) - je to kontrola, ze odpovida
// server WebSocketu, ne kryptografie; proto neni v komponente crypto a mbedTLS ho nema zapnuty.
#include <ithaca/ap/transport/websocket_codec.h>

#include <algorithm>
#include <cctype>
#include <cstring>

namespace ithaca::ap::transport {

namespace {

constexpr char kBase64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
constexpr char kAcceptGuid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

std::string base64(std::span<const uint8_t> data) {
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    size_t index = 0;
    for (; index + 3 <= data.size(); index += 3) {
        const uint32_t group = (uint32_t{data[index]} << 16) | (uint32_t{data[index + 1]} << 8) | data[index + 2];
        out += kBase64[(group >> 18) & 63];
        out += kBase64[(group >> 12) & 63];
        out += kBase64[(group >> 6) & 63];
        out += kBase64[group & 63];
    }
    const size_t rest = data.size() - index;
    if (rest == 1) {
        const uint32_t group = uint32_t{data[index]} << 16;
        out += kBase64[(group >> 18) & 63];
        out += kBase64[(group >> 12) & 63];
        out += "==";
    } else if (rest == 2) {
        const uint32_t group = (uint32_t{data[index]} << 16) | (uint32_t{data[index + 1]} << 8);
        out += kBase64[(group >> 18) & 63];
        out += kBase64[(group >> 12) & 63];
        out += kBase64[(group >> 6) & 63];
        out += '=';
    }
    return out;
}

uint32_t rotateLeft(uint32_t value, int bits) noexcept { return (value << bits) | (value >> (32 - bits)); }

// SHA-1 (FIPS 180-4) nad kratkym textem.
std::array<uint8_t, 20> sha1(std::string_view text) {
    uint32_t state[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
    std::vector<uint8_t> message(text.begin(), text.end());
    const uint64_t bit_length = uint64_t{message.size()} * 8;
    message.push_back(0x80);
    while (message.size() % 64 != 56) message.push_back(0);
    for (int shift = 56; shift >= 0; shift -= 8) message.push_back(static_cast<uint8_t>(bit_length >> shift));

    for (size_t block = 0; block < message.size(); block += 64) {
        uint32_t words[80];
        for (int index = 0; index < 16; ++index) {
            const uint8_t* bytes = &message[block + static_cast<size_t>(index) * 4];
            words[index] = (uint32_t{bytes[0]} << 24) | (uint32_t{bytes[1]} << 16) | (uint32_t{bytes[2]} << 8) | bytes[3];
        }
        for (int index = 16; index < 80; ++index) {
            words[index] = rotateLeft(words[index - 3] ^ words[index - 8] ^ words[index - 14] ^ words[index - 16], 1);
        }
        uint32_t a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
        for (int index = 0; index < 80; ++index) {
            uint32_t function = 0;
            uint32_t constant = 0;
            if (index < 20) {
                function = (b & c) | (~b & d);
                constant = 0x5A827999u;
            } else if (index < 40) {
                function = b ^ c ^ d;
                constant = 0x6ED9EBA1u;
            } else if (index < 60) {
                function = (b & c) | (b & d) | (c & d);
                constant = 0x8F1BBCDCu;
            } else {
                function = b ^ c ^ d;
                constant = 0xCA62C1D6u;
            }
            const uint32_t next = rotateLeft(a, 5) + function + e + constant + words[index];
            e = d;
            d = c;
            c = rotateLeft(b, 30);
            b = a;
            a = next;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
    }
    std::array<uint8_t, 20> digest{};
    for (int index = 0; index < 5; ++index) {
        digest[static_cast<size_t>(index) * 4] = static_cast<uint8_t>(state[index] >> 24);
        digest[static_cast<size_t>(index) * 4 + 1] = static_cast<uint8_t>(state[index] >> 16);
        digest[static_cast<size_t>(index) * 4 + 2] = static_cast<uint8_t>(state[index] >> 8);
        digest[static_cast<size_t>(index) * 4 + 3] = static_cast<uint8_t>(state[index]);
    }
    return digest;
}

std::string lowered(std::string_view text) {
    std::string out(text);
    for (char& character : out) character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    return out;
}

std::string_view trimmed(std::string_view text) noexcept {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
    return text;
}

// Kody, ktere smi nest zaviraci ramec (RFC 6455, 7.4.1 a 7.4.2).
bool validCloseCode(uint16_t code) noexcept {
    if (code >= 3000 && code <= 4999) return true;
    return (code >= 1000 && code <= 1003) || (code >= 1007 && code <= 1014);
}

// Duvod zavreni do logu: jen tisknutelne ASCII (text prichazi od protejsku).
std::string printable(std::span<const uint8_t> bytes) {
    std::string out;
    for (const uint8_t byte : bytes) out += (byte >= 0x20 && byte < 0x7F) ? static_cast<char>(byte) : '?';
    return out;
}

}  // namespace

std::string webSocketKey(std::span<const uint8_t, 16> random) { return base64(random); }

std::string webSocketAccept(std::string_view key) {
    const std::array<uint8_t, 20> digest = sha1(std::string(key) + kAcceptGuid);
    return base64(digest);
}

void appendWebSocketFrame(std::vector<uint8_t>& out, WebSocketOpcode opcode, std::span<const uint8_t> payload,
                          std::array<uint8_t, 4> mask) {
    out.reserve(out.size() + payload.size() + 14);
    out.push_back(static_cast<uint8_t>(0x80 | static_cast<uint8_t>(opcode)));   // FIN, bez RSV
    const uint64_t size = payload.size();
    if (size <= 125) {
        out.push_back(static_cast<uint8_t>(0x80 | size));                       // MASK
    } else if (size <= 0xFFFF) {
        out.push_back(0x80 | 126);
        out.push_back(static_cast<uint8_t>(size >> 8));
        out.push_back(static_cast<uint8_t>(size));
    } else {
        out.push_back(0x80 | 127);
        for (int shift = 56; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(size >> shift));
    }
    out.insert(out.end(), mask.begin(), mask.end());
    const size_t start = out.size();
    out.insert(out.end(), payload.begin(), payload.end());
    for (size_t index = 0; index < payload.size(); ++index) out[start + index] ^= mask[index % 4];
}

std::vector<uint8_t> webSocketClosePayload(uint16_t code, std::string_view reason) {
    std::vector<uint8_t> payload{static_cast<uint8_t>(code >> 8), static_cast<uint8_t>(code)};
    reason = reason.substr(0, kWebSocketControlMax - 2);
    payload.insert(payload.end(), reason.begin(), reason.end());
    return payload;
}

void WebSocketParser::feed(std::span<const uint8_t> bytes) {
    if (finished_) return;
    if (offset_ > 0 && offset_ == buffer_.size()) {
        buffer_.clear();
        offset_ = 0;
    } else if (offset_ > (1u << 16)) {
        buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(offset_));
        offset_ = 0;
    }
    buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());
}

bool WebSocketParser::violation(WebSocketEvent& event, uint16_t code, const char* reason) {
    finished_ = true;
    event = WebSocketEvent{};
    event.kind = WebSocketEvent::Kind::Violation;
    event.code = code;
    event.reason = reason;
    return true;
}

bool WebSocketParser::next(WebSocketEvent& event) {
    for (;;) {
        if (finished_) return false;
        const size_t available = buffer_.size() - offset_;
        if (available < 2) return false;
        const uint8_t* frame = buffer_.data() + offset_;
        const bool     fin = (frame[0] & 0x80) != 0;
        const uint8_t  opcode = frame[0] & 0x0F;
        if ((frame[0] & 0x70) != 0) return violation(event, 1002, "reserved bits are set (no extension was negotiated)");
        if ((frame[1] & 0x80) != 0) return violation(event, 1002, "server frame is masked");
        uint64_t size = frame[1] & 0x7F;
        size_t   header = 2;
        if (size == 126) {
            if (available < 4) return false;
            size = (uint64_t{frame[2]} << 8) | frame[3];
            header = 4;
            if (size < 126) return violation(event, 1002, "frame length is not minimal");
        } else if (size == 127) {
            if (available < 10) return false;
            size = 0;
            for (int index = 0; index < 8; ++index) size = (size << 8) | frame[2 + index];
            header = 10;
            if (size <= 0xFFFF || (size >> 63) != 0) return violation(event, 1002, "frame length is not valid");
        }
        const bool control = (opcode & 0x08) != 0;
        if (control) {
            if (!fin || size > kWebSocketControlMax) return violation(event, 1002, "control frame is fragmented or too long");
            if (opcode != 0x8 && opcode != 0x9 && opcode != 0xA) return violation(event, 1002, "unknown control frame");
        } else {
            if (opcode == 0x1) return violation(event, 1003, "text message (the protocol is binary)");
            if (opcode != 0x0 && opcode != 0x2) return violation(event, 1002, "unknown data frame");
            if (opcode == 0x0 && !in_message_) return violation(event, 1002, "continuation without a message");
            if (opcode == 0x2 && in_message_) return violation(event, 1002, "new message inside a fragmented message");
            if (size > max_message_size_ || message_.size() + size > max_message_size_) {
                return violation(event, 1009, "message is too big");
            }
        }
        if (available - header < size) return false;   // telo jeste neni cele
        const std::span<const uint8_t> payload(frame + header, static_cast<size_t>(size));
        offset_ += header + static_cast<size_t>(size);

        event = WebSocketEvent{};
        if (opcode == 0x9 || opcode == 0xA) {
            event.kind = opcode == 0x9 ? WebSocketEvent::Kind::Ping : WebSocketEvent::Kind::Pong;
            event.payload.assign(payload.begin(), payload.end());
            return true;
        }
        if (opcode == 0x8) {
            if (payload.size() == 1) return violation(event, 1002, "close frame with a one-byte body");
            event.kind = WebSocketEvent::Kind::Close;
            event.code = 1005;
            if (payload.size() >= 2) {
                event.code = static_cast<uint16_t>((uint16_t{payload[0]} << 8) | payload[1]);
                if (!validCloseCode(event.code)) return violation(event, 1002, "close code is not valid");
                event.reason = printable(payload.subspan(2));
            }
            finished_ = true;
            return true;
        }
        // Datovy ramec: cela zprava, nebo dalsi fragment.
        if (fin && !in_message_) {
            event.kind = WebSocketEvent::Kind::Binary;
            event.payload.assign(payload.begin(), payload.end());
            return true;
        }
        if (!in_message_) {
            fragment_count_ = 1;
        } else {
            ++fragment_count_;
            if (fragment_count_ > kMaxFragments) return violation(event, 1009, "too many message fragments");
        }
        message_.insert(message_.end(), payload.begin(), payload.end());
        in_message_ = !fin;
        if (fin) {
            fragment_count_ = 0;
            event.kind = WebSocketEvent::Kind::Binary;
            event.payload = std::move(message_);
            message_.clear();
            return true;
        }
    }
}

namespace {

// Jmena hlavicek jsou ulozena malymi pismeny; hledane jmeno smi byt jakkoli.
bool sameHeaderName(std::string_view stored, std::string_view wanted) noexcept {
    return stored.size() == wanted.size() &&
           std::equal(stored.begin(), stored.end(), wanted.begin(),
                      [](char left, char right) { return left == static_cast<char>(std::tolower(static_cast<unsigned char>(right))); });
}

}  // namespace

std::string_view HttpHead::header(std::string_view name) const noexcept {
    for (const auto& [key, value] : headers) {
        if (sameHeaderName(key, name)) return value;
    }
    return {};
}

bool HttpHead::has(std::string_view name) const noexcept {
    return std::any_of(headers.begin(), headers.end(), [&](const auto& entry) { return sameHeaderName(entry.first, name); });
}

Result<HttpHead> parseHttpHead(std::string_view text) {
    HttpHead head;
    size_t   line_end = text.find("\r\n");
    const std::string_view status_line = text.substr(0, line_end);
    // "HTTP/1.1 101 Switching Protocols"
    if (status_line.size() < 12 || status_line.substr(0, 7) != "HTTP/1." || status_line[8] != ' ') {
        return makeError(ErrorCode::Format, "response is not HTTP/1.x");
    }
    for (size_t index = 9; index < 12; ++index) {
        if (status_line[index] < '0' || status_line[index] > '9') return makeError(ErrorCode::Format, "HTTP status is not a number");
        head.status = head.status * 10 + (status_line[index] - '0');
    }
    if (status_line.size() > 12 && status_line[12] != ' ') return makeError(ErrorCode::Format, "HTTP status is not a number");
    while (line_end != std::string_view::npos) {
        const size_t start = line_end + 2;
        line_end = text.find("\r\n", start);
        const std::string_view line = text.substr(start, line_end == std::string_view::npos ? std::string_view::npos : line_end - start);
        if (line.empty()) continue;
        const size_t colon = line.find(':');
        if (colon == std::string_view::npos || colon == 0 || line[0] == ' ' || line[0] == '\t') {
            return makeError(ErrorCode::Format, "HTTP header line is not valid");
        }
        std::string name = lowered(line.substr(0, colon));
        if (name.find_first_of(" \t") != std::string::npos) return makeError(ErrorCode::Format, "HTTP header name is not valid");
        const std::string_view value = trimmed(line.substr(colon + 1));
        auto found = std::find_if(head.headers.begin(), head.headers.end(), [&](const auto& entry) { return entry.first == name; });
        if (found != head.headers.end()) {
            found->second += ", ";
            found->second += value;
        } else {
            head.headers.emplace_back(std::move(name), std::string(value));
        }
    }
    return head;
}

bool httpListHasToken(std::string_view list, std::string_view token) noexcept {
    while (!list.empty()) {
        const size_t comma = list.find(',');
        const std::string_view item = trimmed(list.substr(0, comma));
        if (item.size() == token.size() &&
            std::equal(item.begin(), item.end(), token.begin(),
                       [](char left, char right) { return std::tolower(static_cast<unsigned char>(left)) == right; })) {
            return true;
        }
        if (comma == std::string_view::npos) break;
        list.remove_prefix(comma + 1);
    }
    return false;
}

std::string webSocketRequest(std::string_view host_header, std::string_view path, std::string_view key,
                             std::string_view user_agent) {
    for (const char character : user_agent) {
        const auto byte = static_cast<unsigned char>(character);
        if (byte < 0x20 || byte == 0x7F) return {};
    }
    std::string request;
    request += "GET ";
    request += path;
    request += " HTTP/1.1\r\nHost: ";
    request += host_header;
    request += "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: ";
    request += key;
    request += "\r\nSec-WebSocket-Version: 13\r\n";
    if (!user_agent.empty()) {
        request += "User-Agent: ";
        request += user_agent;
        request += "\r\n";
    }
    request += "\r\n";
    return request;
}

Status checkWebSocketResponse(const HttpHead& head, std::string_view key) {
    if (head.status != 101) return makeError(ErrorCode::Format, "HTTP status " + std::to_string(head.status));
    if (!httpListHasToken(head.header("upgrade"), "websocket")) return makeError(ErrorCode::Format, "response has no Upgrade: websocket");
    if (!httpListHasToken(head.header("connection"), "upgrade")) return makeError(ErrorCode::Format, "response has no Connection: upgrade");
    if (head.header("sec-websocket-accept") != webSocketAccept(key)) {
        return makeError(ErrorCode::Format, "Sec-WebSocket-Accept does not match the key");
    }
    if (head.has("sec-websocket-extensions")) return makeError(ErrorCode::Format, "server selected an extension that was not offered");
    if (head.has("sec-websocket-protocol")) return makeError(ErrorCode::Format, "server selected a subprotocol that was not offered");
    return okStatus();
}

}  // namespace ithaca::ap::transport
