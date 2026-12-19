// @component ap_transport-tests
// @purpose   Test kodeku WebSocketu bez site: klic a Accept podle RFC 6455, stavba maskovanych ramcu, rozbor ramcu serveru vcetne fragmentu a vsech poruseni protokolu, hlavicka HTTP.
// @depends   ap_transport
#include <doctest.h>

#include <ithaca/ap/transport/link.h>
#include <ithaca/ap/transport/websocket_codec.h>

#include <array>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::transport;

namespace {

using Bytes = std::vector<uint8_t>;

Bytes bytesOf(std::string_view text) { return Bytes(text.begin(), text.end()); }

// Ramec serveru (nemaskovany).
Bytes serverFrame(uint8_t first, const Bytes& payload) {
    Bytes out{first};
    if (payload.size() < 126) {
        out.push_back(static_cast<uint8_t>(payload.size()));
    } else if (payload.size() <= 0xFFFF) {
        out.push_back(126);
        out.push_back(static_cast<uint8_t>(payload.size() >> 8));
        out.push_back(static_cast<uint8_t>(payload.size()));
    } else {
        out.push_back(127);
        for (int shift = 56; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(static_cast<uint64_t>(payload.size()) >> shift));
    }
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

std::vector<WebSocketEvent> parseAll(const Bytes& bytes, size_t limit = 1u << 20) {
    WebSocketParser parser(limit);
    parser.feed(bytes);
    std::vector<WebSocketEvent> events;
    WebSocketEvent event;
    while (parser.next(event)) events.push_back(event);
    return events;
}

// Ocekava jedine poruseni protokolu s danym kodem.
void checkViolation(const Bytes& bytes, uint16_t code, size_t limit = 1u << 20) {
    const std::vector<WebSocketEvent> events = parseAll(bytes, limit);
    REQUIRE(!events.empty());
    CHECK(events.back().kind == WebSocketEvent::Kind::Violation);
    CHECK(events.back().code == code);
    CHECK_FALSE(events.back().reason.empty());
}

}  // namespace

TEST_CASE("websocket: klic a Accept podle prikladu z RFC 6455") {
    // RFC 6455, kap. 1.3: nonce "the sample nonce".
    const Bytes nonce = bytesOf("the sample nonce");
    const std::string key = webSocketKey(std::span<const uint8_t, 16>(nonce.data(), 16));
    CHECK(key == "dGhlIHNhbXBsZSBub25jZQ==");
    CHECK(webSocketAccept(key) == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");
}

TEST_CASE("websocket: zadost o prechod a kontrola odpovedi") {
    const std::string key = "dGhlIHNhbXBsZSBub25jZQ==";
    const std::string request = webSocketRequest("relay.example.org", "/ap/v1/control", key, "ap/0.1.0");
    CHECK(request.find("GET /ap/v1/control HTTP/1.1\r\n") == 0);
    CHECK(request.find("Host: relay.example.org\r\n") != std::string::npos);
    CHECK(request.find("Upgrade: websocket\r\n") != std::string::npos);
    CHECK(request.find("Sec-WebSocket-Key: " + key + "\r\n") != std::string::npos);
    CHECK(request.find("Sec-WebSocket-Version: 13\r\n") != std::string::npos);
    CHECK(request.find("Sec-WebSocket-Extensions") == std::string::npos);
    CHECK(request.substr(request.size() - 4) == "\r\n\r\n");

    const auto check = [&](const std::string& head_text) {
        const Result<HttpHead> head = parseHttpHead(head_text);
        REQUIRE(head.ok());
        return checkWebSocketResponse(head.value(), key);
    };
    const std::string good = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: WebSocket\r\nConnection: keep-alive, Upgrade\r\n"
                             "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=";
    CHECK(check(good).ok());
    CHECK(check("HTTP/1.1 200 OK\r\nUpgrade: websocket\r\nConnection: Upgrade").code == ErrorCode::Format);
    CHECK(check("HTTP/1.1 101 X\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=").code == ErrorCode::Format);
    CHECK(check("HTTP/1.1 101 X\r\nUpgrade: websocket\r\nSec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=").code == ErrorCode::Format);
    CHECK(check("HTTP/1.1 101 X\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: AAAA").code == ErrorCode::Format);
    CHECK(check(good + "\r\nSec-WebSocket-Extensions: permessage-deflate").code == ErrorCode::Format);
    CHECK(check(good + "\r\nSec-WebSocket-Protocol: chat").code == ErrorCode::Format);
}

TEST_CASE("websocket: hlavicka HTTP") {
    const Result<HttpHead> head = parseHttpHead("HTTP/1.1 404 Not Found\r\nContent-Type: application/json\r\nX-Empty:\r\ncontent-length:  17 ");
    REQUIRE(head.ok());
    CHECK(head.value().status == 404);
    CHECK(head.value().header("content-type") == "application/json");
    CHECK(head.value().header("Content-Length") == "17");
    CHECK(head.value().has("x-empty"));
    CHECK_FALSE(head.value().has("missing"));
    CHECK(head.value().header("missing").empty());

    CHECK_FALSE(parseHttpHead("").ok());
    CHECK_FALSE(parseHttpHead("SSH-2.0-OpenSSH").ok());
    CHECK_FALSE(parseHttpHead("HTTP/1.1 abc").ok());
    CHECK_FALSE(parseHttpHead("HTTP/1.1 200 OK\r\nno colon here").ok());
    CHECK_FALSE(parseHttpHead("HTTP/1.1 200 OK\r\nBad Name: x").ok());

    CHECK(httpListHasToken("keep-alive, Upgrade", "upgrade"));
    CHECK(httpListHasToken("chunked", "chunked"));
    CHECK_FALSE(httpListHasToken("upgraded", "upgrade"));
    CHECK_FALSE(httpListHasToken("", "upgrade"));
}

TEST_CASE("websocket: ramec klienta je maskovany a ma nejkratsi delku") {
    const std::array<uint8_t, 4> mask{0x37, 0xfa, 0x21, 0x3d};
    // RFC 6455, kap. 5.7: maskovane "Hello" (tam jako text; binarni ramec ma jen jiny opcode).
    Bytes out;
    appendWebSocketFrame(out, WebSocketOpcode::Binary, bytesOf("Hello"), mask);
    CHECK(out == Bytes{0x82, 0x85, 0x37, 0xfa, 0x21, 0x3d, 0x7f, 0x9f, 0x4d, 0x51, 0x58});

    Bytes medium;
    appendWebSocketFrame(medium, WebSocketOpcode::Binary, Bytes(126, 0), mask);
    CHECK(medium.size() == 2 + 2 + 4 + 126);
    CHECK(medium[1] == (0x80 | 126));
    CHECK(medium[2] == 0);
    CHECK(medium[3] == 126);

    Bytes large;
    appendWebSocketFrame(large, WebSocketOpcode::Binary, Bytes(65536, 0), mask);
    CHECK(large.size() == 2 + 8 + 4 + 65536);
    CHECK(large[1] == (0x80 | 127));
    CHECK(large[7] == 1);

    // Ramce se pridavaji za sebe.
    appendWebSocketFrame(out, WebSocketOpcode::Ping, {}, mask);
    CHECK(out.size() == 11 + 6);
    CHECK(out[11] == 0x89);
    CHECK(out[12] == 0x80);

    CHECK(webSocketClosePayload(1000, "") == Bytes{0x03, 0xE8});
    CHECK(webSocketClosePayload(4001, "no") == Bytes{0x0F, 0xA1, 'n', 'o'});
}

TEST_CASE("websocket: rozbor zprav, fragmentu a ridicich ramcu") {
    Bytes stream = serverFrame(0x82, bytesOf("one"));
    const Bytes two(70000, 0x5A);
    // Fragmentovana zprava s pingem uprostred a prazdnym fragmentem.
    const Bytes part1(two.begin(), two.begin() + 300);
    const Bytes part2(two.begin() + 300, two.end());
    for (const Bytes& piece : {serverFrame(0x02, part1), serverFrame(0x89, bytesOf("p")), serverFrame(0x00, {}),
                               serverFrame(0x80, part2), serverFrame(0x8A, {}), serverFrame(0x88, Bytes{0x0F, 0xA2, 'x'})}) {
        stream.insert(stream.end(), piece.begin(), piece.end());
    }

    // Po jednom bajtu: rozbor nesmi zaviset na hranicich cteni.
    WebSocketParser parser(1u << 20);
    std::vector<WebSocketEvent> events;
    WebSocketEvent event;
    for (const uint8_t byte : stream) {
        parser.feed(std::span<const uint8_t>(&byte, 1));
        while (parser.next(event)) events.push_back(event);
    }
    REQUIRE(events.size() == 5);
    CHECK(events[0].kind == WebSocketEvent::Kind::Binary);
    CHECK(events[0].payload == bytesOf("one"));
    CHECK(events[1].kind == WebSocketEvent::Kind::Ping);
    CHECK(events[1].payload == bytesOf("p"));
    CHECK(events[2].kind == WebSocketEvent::Kind::Binary);
    CHECK(events[2].payload == two);
    CHECK(events[3].kind == WebSocketEvent::Kind::Pong);
    CHECK(events[4].kind == WebSocketEvent::Kind::Close);
    CHECK(events[4].code == kClosePairTimeout);
    CHECK(events[4].reason == "x");
    CHECK(parser.finished());

    // Zaviraci ramec bez tela = kod 1005.
    const std::vector<WebSocketEvent> bare = parseAll(serverFrame(0x88, {}));
    REQUIRE(bare.size() == 1);
    CHECK(bare[0].kind == WebSocketEvent::Kind::Close);
    CHECK(bare[0].code == kCloseNoStatus);

    // Zprava presne na mezi projde.
    CHECK(parseAll(serverFrame(0x82, Bytes(1000, 1)), 1000).front().kind == WebSocketEvent::Kind::Binary);
}

TEST_CASE("websocket: poruseni protokolu") {
    SUBCASE("textova zprava = 1003") { checkViolation(serverFrame(0x81, bytesOf("text")), kCloseUnsupportedData); }
    SUBCASE("maskovany ramec serveru") { checkViolation(Bytes{0x82, 0x81, 1, 2, 3, 4, 0}, kCloseProtocolError); }
    SUBCASE("rezervovany bit (rozsireni se nevyjednava)") { checkViolation(serverFrame(0xC2, bytesOf("x")), kCloseProtocolError); }
    SUBCASE("neznamy datovy ramec") { checkViolation(serverFrame(0x83, {}), kCloseProtocolError); }
    SUBCASE("neznamy ridici ramec") { checkViolation(serverFrame(0x8B, {}), kCloseProtocolError); }
    SUBCASE("fragmentovany ping") { checkViolation(serverFrame(0x09, {}), kCloseProtocolError); }
    SUBCASE("ping delsi nez 125") { checkViolation(serverFrame(0x89, Bytes(126, 0)), kCloseProtocolError); }
    SUBCASE("pokracovani bez zpravy") { checkViolation(serverFrame(0x80, bytesOf("x")), kCloseProtocolError); }
    SUBCASE("nova zprava uvnitr fragmentovane") {
        Bytes stream = serverFrame(0x02, bytesOf("a"));
        const Bytes second = serverFrame(0x82, bytesOf("b"));
        stream.insert(stream.end(), second.begin(), second.end());
        checkViolation(stream, kCloseProtocolError);
    }
    SUBCASE("delka neni nejkratsi (16 bitu)") { checkViolation(Bytes{0x82, 126, 0, 5, 1, 2, 3, 4, 5}, kCloseProtocolError); }
    SUBCASE("delka neni nejkratsi (64 bitu)") { checkViolation(Bytes{0x82, 127, 0, 0, 0, 0, 0, 0, 0, 5}, kCloseProtocolError); }
    SUBCASE("delka s nejvyssim bitem") { checkViolation(Bytes{0x82, 127, 0x80, 0, 0, 0, 0, 0, 0, 0}, kCloseProtocolError); }
    SUBCASE("zprava nad mez = 1009, uz podle hlavicky") {
        // Jen hlavicka ramce: velikost se odmitne driv, nez telo prijde.
        checkViolation(Bytes{0x82, 127, 0, 0, 0, 0, 0x7F, 0xFF, 0xFF, 0xFF}, kCloseMessageTooBig, 1000);
        checkViolation(serverFrame(0x82, Bytes(1001, 0)), kCloseMessageTooBig, 1000);
    }
    SUBCASE("fragmenty dohromady nad mez = 1009") {
        Bytes stream = serverFrame(0x02, Bytes(600, 0));
        const Bytes second = serverFrame(0x80, Bytes(600, 0));
        stream.insert(stream.end(), second.begin(), second.end());
        checkViolation(stream, kCloseMessageTooBig, 1000);
    }
    SUBCASE("zaviraci ramec s jednim bajtem") { checkViolation(serverFrame(0x88, Bytes{0x03}), kCloseProtocolError); }
    SUBCASE("zaviraci kod, ktery se posilat nesmi") {
        checkViolation(serverFrame(0x88, Bytes{0x03, 0xED}), kCloseProtocolError);   // 1005
        checkViolation(serverFrame(0x88, Bytes{0x00, 0x01}), kCloseProtocolError);   // 1
    }
    SUBCASE("po poruseni rozbor konci") {
        WebSocketParser parser(100);
        parser.feed(serverFrame(0x81, bytesOf("t")));
        parser.feed(serverFrame(0x82, bytesOf("b")));
        WebSocketEvent event;
        REQUIRE(parser.next(event));
        CHECK(event.kind == WebSocketEvent::Kind::Violation);
        CHECK(parser.finished());
        CHECK_FALSE(parser.next(event));
    }
    SUBCASE("limit fragmentu jedne zpravy (kMaxFragments = 256): 256 projde, 257 je 1009") {
        // 256 fragmentu (1 prvni + 255 pokracovacich, posledni FIN) projde.
        WebSocketParser ok_parser(1024);
        ok_parser.feed(serverFrame(0x02, Bytes{1}));
        for (size_t i = 1; i + 1 < WebSocketParser::kMaxFragments; ++i) ok_parser.feed(serverFrame(0x00, {}));
        ok_parser.feed(serverFrame(0x80, Bytes{2}));
        WebSocketEvent ok_event;
        REQUIRE(ok_parser.next(ok_event));
        CHECK(ok_event.kind == WebSocketEvent::Kind::Binary);
        CHECK(ok_event.payload == Bytes{1, 2});

        // 257 fragmentu prekroci limit -> poruseni 1009.
        WebSocketParser fail_parser(1024);
        fail_parser.feed(serverFrame(0x02, {}));
        for (size_t i = 1; i < WebSocketParser::kMaxFragments; ++i) fail_parser.feed(serverFrame(0x00, {}));
        fail_parser.feed(serverFrame(0x80, {}));
        WebSocketEvent fail_event;
        REQUIRE(fail_parser.next(fail_event));
        CHECK(fail_event.kind == WebSocketEvent::Kind::Violation);
        CHECK(fail_event.code == kCloseMessageTooBig);
    }
}

TEST_CASE("websocket: webSocketRequest odmita ridici znaky v User-Agent") {
    const std::string key = webSocketKey(std::array<uint8_t, 16>{1});
    CHECK_FALSE(webSocketRequest("relay.example.org", "/ap/v1/control", key, "ap/1.0").empty());
    CHECK(webSocketRequest("relay.example.org", "/ap/v1/control", key, "bad\r\nX-Injected: 1").empty());
    CHECK(webSocketRequest("relay.example.org", "/ap/v1/control", key, "bad\nline").empty());
    CHECK(webSocketRequest("relay.example.org", "/ap/v1/control", key, std::string_view("bad\0nul", 7)).empty());
    CHECK(webSocketRequest("relay.example.org", "/ap/v1/control", key, "bad\x7f" "del").empty());
}
