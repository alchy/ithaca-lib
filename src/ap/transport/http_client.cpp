// @component ap_transport
// @purpose   Implementace GET pres TLS: zadost, hlavicka odpovedi, telo podle Content-Length, po castech nebo do konce spojeni.
// @depends   -
// @thread    any
#include <ithaca/ap/transport/http_client.h>

#include "secure_socket.h"

#include <algorithm>
#include <array>
#include <optional>

namespace ithaca::ap::transport {

namespace {

constexpr size_t kHeadMax = 16u << 10;

Error tooBig() { return makeError(ErrorCode::Format, "HTTP response body is larger than the limit"); }

// Rozlozi telo prenasene po castech. nullopt = jeste neni cele; Error = vadny tvar.
Result<std::optional<std::string>> decodeChunked(std::string_view raw, size_t limit) {
    std::string body;
    size_t      position = 0;
    for (;;) {
        const size_t line_end = raw.find("\r\n", position);
        if (line_end == std::string_view::npos) return std::optional<std::string>();
        std::string_view size_text = raw.substr(position, line_end - position);
        size_text = size_text.substr(0, size_text.find(';'));   // rozsireni casti se ignoruji
        if (size_text.empty() || size_text.size() > 8) return makeError(ErrorCode::Format, "HTTP chunk size is not valid");
        size_t size = 0;
        for (const char character : size_text) {
            int digit = -1;
            if (character >= '0' && character <= '9') digit = character - '0';
            if (character >= 'a' && character <= 'f') digit = character - 'a' + 10;
            if (character >= 'A' && character <= 'F') digit = character - 'A' + 10;
            if (digit < 0) return makeError(ErrorCode::Format, "HTTP chunk size is not valid");
            size = size * 16 + static_cast<size_t>(digit);
        }
        position = line_end + 2;
        if (size == 0) {
            // Posledni cast: nasleduji nepovinne hlavicky a prazdny radek.
            if (raw.find("\r\n", position) == std::string_view::npos) return std::optional<std::string>();
            return std::optional<std::string>(std::move(body));
        }
        if (size > limit || body.size() > limit - size) return tooBig();
        if (raw.size() < position || raw.size() - position < 2 || raw.size() - position - 2 < size) {
            return std::optional<std::string>();
        }
        body.append(raw.substr(position, size));
        if (raw.substr(position + size, 2) != "\r\n") return makeError(ErrorCode::Format, "HTTP chunk is not terminated");
        position += size + 2;
    }
}

}  // namespace

Result<HttpResponse> httpGet(const RelayAddress& relay, std::string_view path_and_query, const TransportOptions& options,
                             ConnectFailure* failure) {
    return httpGet(relay, path_and_query, "application/json", std::string_view{}, options, failure);
}

Result<HttpResponse> httpGet(const RelayAddress& relay, std::string_view path_and_query, std::string_view accept,
                             const TransportOptions& options, ConnectFailure* failure) {
    return httpGet(relay, path_and_query, accept, std::string_view{}, options, failure);
}

Result<HttpResponse> httpGet(const RelayAddress& relay, std::string_view path_and_query, std::string_view accept,
                             std::string_view connect_host, const TransportOptions& options, ConnectFailure* failure) {
    const SteadyClock::time_point deadline =
        SteadyClock::now() + std::chrono::milliseconds(std::max(options.open_timeout_ms, 1));
    return httpGetBounded(relay, path_and_query, accept, connect_host, options, deadline, nullptr, failure);
}

Result<HttpResponse> httpGetBounded(const RelayAddress& relay, std::string_view path_and_query, std::string_view accept,
                                    std::string_view connect_host, const TransportOptions& options,
                                    SteadyClock::time_point deadline, net::Waker* cancel, ConnectFailure* failure) {
    ConnectFailure ignored = ConnectFailure::None;
    ConnectFailure& reason = failure != nullptr ? *failure : ignored;
    reason = ConnectFailure::None;
    const bool path_valid = !path_and_query.empty() && path_and_query.front() == '/' &&
                            std::all_of(path_and_query.begin(), path_and_query.end(),
                                        [](char character) { return character > 0x20 && character < 0x7F; });
    if (!path_valid) return makeError(ErrorCode::InvalidArgument, "HTTP path must start with '/' and be printable ASCII");
    // Accept jde do hlavicky: jen tisknutelne ASCII bez CR/LF (jinak by slo podvrhnout dalsi hlavicky).
    const bool accept_valid = !accept.empty() && std::all_of(accept.begin(), accept.end(),
                                                             [](char character) { return character >= 0x20 && character < 0x7F; });
    if (!accept_valid) return makeError(ErrorCode::InvalidArgument, "HTTP Accept must be non-empty printable ASCII");
    const std::string user_agent = userAgentOf(options);
    const bool ua_valid = std::all_of(user_agent.begin(), user_agent.end(), [](char character) {
        const auto byte = static_cast<unsigned char>(character);
        return byte >= 0x20 && byte != 0x7F;
    });
    if (!ua_valid) return makeError(ErrorCode::InvalidArgument, "HTTP User-Agent contains control characters");

    SecureSocket::OpenResult opened = SecureSocket::open(relay, options, deadline, cancel, connect_host);
    if (opened.socket == nullptr) {
        reason = opened.failure;
        return opened.error;
    }
    SecureSocket& socket = *opened.socket;

    std::string request;
    request += "GET ";
    request += path_and_query;
    request += " HTTP/1.1\r\nHost: " + relay.hostHeader() + "\r\nAccept: " + std::string(accept) + "\r\nConnection: close\r\nUser-Agent: " +
               user_agent + "\r\n\r\n";
    const auto fail = [&](const Error& error) -> Error {
        reason = (error.code == ErrorCode::Timeout || error.code == ErrorCode::Cancelled)
                     ? ConnectFailure::Timeout
                     : (error.code == ErrorCode::Format ? ConnectFailure::WebSocket : ConnectFailure::Tcp);
        socket.shutdown();
        return error;
    };
    const Status sent = socket.writeAll(ByteView(reinterpret_cast<const uint8_t*>(request.data()), request.size()), deadline, cancel);
    if (!sent.ok()) return fail(sent);

    // Hlavicka; co prislo za ni, uz je telo.
    std::string               raw;
    std::array<uint8_t, 4096> chunk{};
    size_t                    head_end = std::string::npos;
    bool                      closed = false;
    while (head_end == std::string::npos) {
        if (raw.size() > kHeadMax) return fail(makeError(ErrorCode::Format, "HTTP response header is too long"));
        const Result<size_t> got = socket.readSome(chunk, deadline, cancel);
        if (!got.ok()) return fail(got.error());
        if (got.value() == 0) return fail(makeError(ErrorCode::Format, "connection closed before the HTTP response header"));
        raw.append(reinterpret_cast<const char*>(chunk.data()), got.value());
        head_end = raw.find("\r\n\r\n");
    }
    Result<HttpHead> head = parseHttpHead(std::string_view(raw).substr(0, head_end));
    if (!head.ok()) return fail(head.error());
    HttpResponse response;
    response.head = head.take();
    raw.erase(0, head_end + 4);

    const size_t limit = options.max_http_body_size;
    const bool   chunked = httpListHasToken(response.head.header("transfer-encoding"), "chunked");
    size_t       length = std::string::npos;   // npos = do konce spojeni
    if (!chunked && response.head.has("content-length")) {
        const std::string_view text = response.head.header("content-length");
        if (text.empty() || text.size() > 9 || !std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; })) {
            return fail(makeError(ErrorCode::Format, "Content-Length is not valid"));
        }
        length = 0;
        for (const char character : text) length = length * 10 + static_cast<size_t>(character - '0');
        if (length > limit) return fail(tooBig());
    }
    const bool no_body = response.head.status == 204 || response.head.status == 304 || response.head.status / 100 == 1;
    if (no_body) length = 0;

    for (;;) {
        if (chunked && !no_body) {
            Result<std::optional<std::string>> decoded = decodeChunked(raw, limit);
            if (!decoded.ok()) return fail(decoded.error());
            if (decoded.value().has_value()) {
                response.body = std::move(*decoded.value());
                break;
            }
            if (closed) return fail(makeError(ErrorCode::Format, "connection closed inside the HTTP response body"));
        } else if (length != std::string::npos) {
            if (raw.size() >= length) {
                response.body = raw.substr(0, length);
                break;
            }
            if (closed) return fail(makeError(ErrorCode::Format, "connection closed inside the HTTP response body"));
        } else if (closed) {
            response.body = std::move(raw);
            break;
        }
        if (raw.size() > limit + kHeadMax) return fail(tooBig());
        const Result<size_t> got = socket.readSome(chunk, deadline, cancel);
        if (!got.ok()) return fail(got.error());
        if (got.value() == 0) {
            closed = true;
        } else {
            raw.append(reinterpret_cast<const char*>(chunk.data()), got.value());
        }
    }
    if (response.body.size() > limit) return fail(tooBig());
    socket.shutdown();
    return response;
}

}  // namespace ithaca::ap::transport
