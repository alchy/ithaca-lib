// @component apssh_local_ui-tests
// @purpose   Test serveru HTTP mistniho rozhrani: rozbor pozadavku po bajtech a jeho meze, spatne pozadavky, keep-alive, proud udalosti, pomaly klient neblokuje ostatni a mez soubeznych spojeni.
// @depends   apssh_local_web, net
#include <doctest.h>

#include <ithaca/apssh/local_ui/http_server.h>
#include <ithaca/net/socket.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

using namespace ithaca;
using namespace ithaca::apssh::local_ui;

namespace {

using Clock = std::chrono::steady_clock;

std::span<const uint8_t> bytesOf(std::string_view text) { return {reinterpret_cast<const uint8_t*>(text.data()), text.size()}; }

HttpRequestParser::State feedAll(HttpRequestParser& parser, std::string_view text) { return parser.feed(bytesOf(text)); }

// Klient testu: blokujici zapis a cteni nad neblokujicim soketem knihovny.
struct Client {
    net::TcpSocket socket;

    explicit Client(uint16_t port) {
        Result<net::TcpSocket> connected = net::TcpSocket::connect("127.0.0.1", port, {});
        REQUIRE_MESSAGE(connected.ok(), errorText(connected.error()));
        socket = connected.take();
    }

    void send(std::string_view text) {
        size_t offset = 0;
        while (offset < text.size()) {
            const net::IoResult sent = socket.send(bytesOf(text.substr(offset)));
            if (sent.status == net::IoStatus::WouldBlock) {
                (void)socket.wait(false, true, 1000, nullptr);
                continue;
            }
            REQUIRE(sent.status == net::IoStatus::Ok);
            offset += sent.bytes;
        }
    }

    // Cte, dokud text neobsahuje `until` (prazdne = do zavreni spojeni) nebo neuplyne cas.
    std::string read(std::string_view until, int timeout_ms = 5000) {
        std::string text;
        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(timeout_ms);
        while (Clock::now() < deadline) {
            if (!until.empty() && text.find(until) != std::string::npos) break;
            uint8_t buffer[4096];
            const net::IoResult received = socket.receive(buffer);
            if (received.status == net::IoStatus::Ok) {
                text.append(reinterpret_cast<const char*>(buffer), received.bytes);
            } else if (received.status == net::IoStatus::WouldBlock) {
                (void)socket.wait(true, false, 100, nullptr);
            } else {
                break;
            }
        }
        return text;
    }

    // true = protejsek spojeni zavrel (do timeout_ms).
    bool closedByPeer(int timeout_ms = 5000) {
        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(timeout_ms);
        while (Clock::now() < deadline) {
            uint8_t buffer[1024];
            const net::IoResult received = socket.receive(buffer);
            if (received.status == net::IoStatus::Closed || received.status == net::IoStatus::Failed) return true;
            if (received.status == net::IoStatus::WouldBlock) (void)socket.wait(true, false, 100, nullptr);
        }
        return false;
    }
};

std::unique_ptr<HttpServer> startServer(HttpServer::Options options, HttpServer::Handler handler) {
    Result<std::unique_ptr<HttpServer>> server = HttpServer::start(std::move(options), std::move(handler));
    REQUIRE_MESSAGE(server.ok(), errorText(server.error()));
    return server.take();
}

HttpResponse echoPath(const HttpRequest& request) {
    HttpResponse response;
    response.content_type = "text/plain";
    response.body = request.method + " " + request.path + " " + request.body;
    return response;
}

}  // namespace

TEST_CASE("local_ui http: rozbor po bajtech, hlavicky malymi pismeny, telo podle Content-Length, dalsi pozadavek ve stejnych bajtech") {
    const std::string text =
        "POST /api/connect?x=1 HTTP/1.1\r\nHost: 127.0.0.1:5000\r\nContent-Type:  application/json \r\nContent-Length: 2\r\n\r\n{}"
        "GET / HTTP/1.1\r\nHost: a\r\nConnection: close\r\n\r\n";
    HttpRequestParser parser;
    HttpRequestParser::State state = HttpRequestParser::State::NeedMore;
    for (size_t index = 0; index < text.size(); ++index) {
        state = parser.feed(bytesOf(std::string_view(text).substr(index, 1)));
        REQUIRE(state != HttpRequestParser::State::Failed);
    }
    REQUIRE(state == HttpRequestParser::State::Complete);
    const HttpRequest first = parser.take();
    CHECK(first.method == "POST");
    CHECK(first.path == "/api/connect");
    CHECK(first.query == "x=1");
    REQUIRE(first.header("content-type") != nullptr);
    CHECK(*first.header("content-type") == "application/json");
    CHECK(first.header("Content-Type") == nullptr);   // jmena jen malymi pismeny
    CHECK(first.body == "{}");
    CHECK(first.keep_alive);
    REQUIRE(parser.next() == HttpRequestParser::State::Complete);
    const HttpRequest second = parser.take();
    CHECK(second.method == "GET");
    CHECK(second.path == "/");
    CHECK_FALSE(second.keep_alive);
}

TEST_CASE("local_ui http: spatne pozadavky a meze") {
    struct Case {
        std::string text;
        int         status;
        std::string code;
    };
    const std::vector<Case> cases = {
        {"GET /\r\n\r\n", 400, "bad_request"},                                                   // chybi verze
        {"GET / HTTP/2.0\r\nHost: a\r\n\r\n", 505, "version_unsupported"},
        {"GET relative HTTP/1.1\r\nHost: a\r\n\r\n", 400, "bad_request"},                        // cil musi zacinat /
        {"GET / HTTP/1.1\r\nbad header\r\n\r\n", 400, "bad_request"},
        {"GET / HTTP/1.1\nHost: a\n\n", 400, "bad_request"},                                     // jen CRLF
        {"POST / HTTP/1.1\r\nHost: a\r\nTransfer-Encoding: chunked\r\n\r\n", 501, "not_implemented"},
        {"POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 1x\r\n\r\n", 400, "bad_request"},
        {"POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\n", 400, "bad_request"},
        {"POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 70000\r\n\r\n", 413, "body_too_large"},
        {"GET /" + std::string(3000, 'a') + " HTTP/1.1\r\nHost: a\r\n\r\n", 414, "target_too_long"},
        {"GET / HTTP/1.1\r\nX: " + std::string(17 * 1024, 'a') + "\r\n\r\n", 431, "headers_too_large"},
    };
    for (const Case& item : cases) {
        CAPTURE(item.text.substr(0, 60));
        HttpRequestParser parser;
        REQUIRE(feedAll(parser, item.text) == HttpRequestParser::State::Failed);
        CHECK(parser.errorStatus() == item.status);
        CHECK(std::string(parser.errorCode()) == item.code);
    }
    std::string many = "GET / HTTP/1.1\r\n";
    for (int index = 0; index < 70; ++index) many += "X-" + std::to_string(index) + ": a\r\n";
    HttpRequestParser parser;
    CHECK(feedAll(parser, many + "\r\n") == HttpRequestParser::State::Failed);
    CHECK(parser.errorStatus() == 431);
}

TEST_CASE("local_ui http: server na 127.0.0.1, keep-alive, spolecne hlavicky a chybova odpoved rozboru") {
    HttpServer::Options options;
    options.common_headers = {{"X-Content-Type-Options", "nosniff"}};
    options.error_response = [](int status, const char* code) {
        HttpResponse response;
        response.status = status;
        response.content_type = "application/json";
        response.body = std::string("{\"error\":\"") + code + "\"}";
        return response;
    };
    const std::unique_ptr<HttpServer> server = startServer(options, echoPath);
    REQUIRE(server->port() != 0);

    Client client(server->port());
    client.send("GET /a HTTP/1.1\r\nHost: x\r\n\r\n");
    const std::string first = client.read("GET /a ");
    CHECK(first.rfind("HTTP/1.1 200 OK\r\n", 0) == 0);
    CHECK(first.find("X-Content-Type-Options: nosniff\r\n") != std::string::npos);
    // Druhy pozadavek na stejnem spojeni.
    client.send("POST /b HTTP/1.1\r\nHost: x\r\nContent-Length: 3\r\n\r\nabc");
    CHECK(client.read("POST /b abc").find("POST /b abc") != std::string::npos);
    // Spatny pozadavek: chybova odpoved (s hlavickami) a konec spojeni.
    client.send("BROKEN\r\n\r\n");
    const std::string broken = client.read("{\"error\":\"bad_request\"}");
    CHECK(broken.rfind("HTTP/1.1 400 ", 0) == 0);
    CHECK(broken.find("X-Content-Type-Options: nosniff\r\n") != std::string::npos);
    CHECK(client.closedByPeer());
    server->stop();
    server->stop();
}

TEST_CASE("local_ui http: pomaly klient nezdrzi ostatni; nedokonceny pozadavek skonci 408; mez spojeni 503") {
    HttpServer::Options options;
    options.request_timeout_ms = 600;
    options.max_connections = 3;
    const std::unique_ptr<HttpServer> server = startServer(options, echoPath);

    Client slow(server->port());
    slow.send("GET /slow HTTP/1.1\r\nHo");   // zbytek nikdy neprijde
    const Clock::time_point started = Clock::now();
    Client quick(server->port());
    quick.send("GET /quick HTTP/1.1\r\nHost: x\r\n\r\n");
    CHECK(quick.read("GET /quick").find("GET /quick") != std::string::npos);
    CHECK(Clock::now() - started < std::chrono::milliseconds(500));
    CHECK(slow.read(" 408 ", 3000).find("HTTP/1.1 408 ") != std::string::npos);
    // Server po chybove odpovedi chvili docita, co klient posila; skonci, az klient zavre.
    CHECK(slow.closedByPeer());
    slow.socket.close();
    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    // Tri otevrena spojeni (mez), ctvrte dostane 503.
    Client second(server->port());
    second.send("GET /x HTTP/1.1\r\nHost: x\r\n\r\n");
    CHECK(second.read("GET /x").find("GET /x") != std::string::npos);
    Client third(server->port());
    third.send("GET /y HTTP/1.1\r\nHost: x\r\n\r\n");
    CHECK(third.read("GET /y").find("GET /y") != std::string::npos);
    Client fourth(server->port());
    CHECK(fourth.read(" 503 ", 3000).find("HTTP/1.1 503 ") != std::string::npos);
    server->stop();
}

TEST_CASE("local_ui http: proud udalosti posila zpravy a konci s close() i se zastavenim serveru") {
    auto stream = std::make_shared<EventStream>();
    const std::unique_ptr<HttpServer> server = startServer({}, [stream](const HttpRequest&) {
        HttpResponse response;
        response.content_type = "text/event-stream";
        response.stream = stream;
        return response;
    });
    stream->push("{\"a\":1}");
    Client client(server->port());
    client.send("GET /api/events HTTP/1.1\r\nHost: x\r\n\r\n");
    const std::string head = client.read("data: {\"a\":1}\n\n");
    CHECK(head.find("Content-Type: text/event-stream\r\n") != std::string::npos);
    CHECK(head.find("data: {\"a\":1}\n\n") != std::string::npos);
    stream->push("{\"b\":2}");
    CHECK(client.read("data: {\"b\":2}\n\n").find("data: {\"b\":2}") != std::string::npos);
    // Fronta drzi nejvys 4 zpravy: nejstarsi se zahazuje (pomaly prohlizec nezdrzi sluzbu).
    stream->close();
    CHECK(client.closedByPeer());
    CHECK(stream->closed());

    auto second = std::make_shared<EventStream>();
    for (int index = 0; index < 10; ++index) second->push(std::to_string(index));
    const std::unique_ptr<HttpServer> other = startServer({}, [second](const HttpRequest&) {
        HttpResponse response;
        response.content_type = "text/event-stream";
        response.stream = second;
        return response;
    });
    Client reader(other->port());
    reader.send("GET / HTTP/1.1\r\nHost: x\r\n\r\n");
    const std::string queued = reader.read("data: 9\n\n");
    CHECK(queued.find("data: 5\n\n") == std::string::npos);
    CHECK(queued.find("data: 6\n\n") != std::string::npos);
    other->stop();                                   // server konci: proud se zavre
    CHECK(reader.closedByPeer());
    CHECK(second->closed());
}
