// @component ap_connection-tests
// @purpose   Sitovy test klienta WebSocketu pres TLS proti testovacimu serveru na 127.0.0.1: prenos, fragmenty, ping/pong, kody zavreni, overeni certifikatu, casove meze, odpovedi HTTP, klient HTTP a compat.
// @depends   net, ap_transport, ap_connection
#include <doctest.h>

#include "network_test_util.h"

#include <ithaca/ap/connection/compat.h>
#include <ithaca/ap/transport/http_client.h>
#include <ithaca/ap/transport/websocket_link.h>
#include <ithaca/net/socket.h>

#include <chrono>
#include <string>
#include <thread>

using namespace network_test;
using transport::ConnectFailure;
using transport::LinkCloseCause;
using transport::LinkEvent;
using transport::LinkOpenResult;

namespace {

LinkOpenResult openPath(const std::string& path, const transport::TransportOptions& options = testOptions(),
                        const std::string& port_name = "good") {
    return transport::openWebSocketLink(server(port_name), path, options);
}

std::unique_ptr<transport::Link> mustOpen(const std::string& path, const transport::TransportOptions& options = testOptions(),
                                          const std::string& port_name = "good") {
    LinkOpenResult opened = openPath(path, options, port_name);
    REQUIRE_MESSAGE(opened.link != nullptr, errorText(opened.error));
    CHECK(opened.failure == ConnectFailure::None);
    return std::move(opened.link);
}

// Ocekava konec linky s danou pricinou a kodem.
void checkClosed(transport::Link& link, LinkCloseCause cause, uint16_t code) {
    const LinkEvent event = nextEvent(link);
    REQUIRE(event.kind == LinkEvent::Kind::Closed);
    CAPTURE(event.closed.detail);
    CHECK(event.closed.cause == cause);
    CHECK(event.closed.code == code);
    // Dalsi poll vraci totez a send selze.
    CHECK(link.poll(0).kind == LinkEvent::Kind::Closed);
    CHECK(link.send(bytesOf("x")).code == ErrorCode::Io);
}

}  // namespace

TEST_CASE("websocket_link: echo pres TLS 1.3 i 1.2, radne zavreni") {
    for (const char* port_name : {"good", "tls12"}) {
        CAPTURE(port_name);
        std::unique_ptr<transport::Link> link = mustOpen("/echo", testOptions(), port_name);
        const std::string description = link->description();
        CAPTURE(description);
        CHECK(description.find("127.0.0.1:") == 0);
        CHECK(description.find(std::string(port_name) == "tls12" ? "TLSv1.2" : "TLSv1.3") != std::string::npos);

        CHECK(link->poll(0).kind == LinkEvent::Kind::None);
        CHECK(link->send({}).code == ErrorCode::InvalidArgument);
        for (const size_t size : {size_t{1}, size_t{125}, size_t{126}, size_t{65535}, size_t{65536}}) {
            CAPTURE(size);
            const Bytes message = pattern(size, static_cast<unsigned>(size));
            REQUIRE(link->send(message).ok());
            const LinkEvent event = nextEvent(*link);
            REQUIRE(event.kind == LinkEvent::Kind::Message);
            CHECK(event.message == message);
        }
        // Vic zprav za sebou zachova poradi.
        for (int index = 0; index < 20; ++index) REQUIRE(link->send(bytesOf("m" + std::to_string(index))).ok());
        for (int index = 0; index < 20; ++index) CHECK(textOf(nextEvent(*link).message) == "m" + std::to_string(index));

        link->close(transport::kCloseNormal);
        checkClosed(*link, LinkCloseCause::Local, transport::kCloseNormal);
    }
}

TEST_CASE("websocket_link: velka zprava 1 MiB tam i zpet") {
    transport::TransportOptions options = testOptions();
    options.max_message_size = 1u << 20;
    std::unique_ptr<transport::Link> link = mustOpen("/echo", options);
    const Bytes message = pattern(1u << 20, 7);
    REQUIRE(link->send(message).ok());
    CHECK(link->pendingBytes() <= message.size() + 14);
    const LinkEvent event = nextEvent(*link, 20000);
    REQUIRE(event.kind == LinkEvent::Kind::Message);
    CHECK(event.message == message);
    CHECK(link->pendingBytes() == 0);
}

TEST_CASE("websocket_link: zprava ve fragmentech s pingem uprostred") {
    std::unique_ptr<transport::Link> link = mustOpen("/echo-fragmented");
    for (const size_t size : {size_t{2}, size_t{1000}, size_t{200000}}) {
        CAPTURE(size);
        const Bytes message = pattern(size, 3);
        REQUIRE(link->send(message).ok());
        const LinkEvent event = nextEvent(*link);
        REQUIRE(event.kind == LinkEvent::Kind::Message);
        CHECK(event.message == message);
    }
}

TEST_CASE("websocket_link: ping serveru dostane pong se stejnym obsahem") {
    std::unique_ptr<transport::Link> link = mustOpen("/ping");
    const LinkEvent event = nextEvent(*link);
    REQUIRE(event.kind == LinkEvent::Kind::Message);
    CHECK(textOf(event.message) == "pong-ok");
}

TEST_CASE("websocket_link: keepalive posila ping po dobe ticha") {
    transport::TransportOptions options = testOptions();
    options.ping_interval_ms = 150;
    std::unique_ptr<transport::Link> link = mustOpen("/count-pings", options);
    const LinkEvent event = nextEvent(*link);
    REQUIRE(event.kind == LinkEvent::Kind::Message);
    CHECK(textOf(event.message) == "2-pings");
}

TEST_CASE("websocket_link: zprava prijata hned za odpovedi HTTP se neztrati") {
    std::unique_ptr<transport::Link> link = mustOpen("/early");
    CHECK(textOf(nextEvent(*link).message) == "early");
}

TEST_CASE("websocket_link: kody zavreni od serveru") {
    for (const uint16_t code : {uint16_t{1000}, uint16_t{1001}, transport::kCloseTokenInvalid, transport::kClosePairTimeout}) {
        CAPTURE(code);
        std::unique_ptr<transport::Link> link = mustOpen("/close/" + std::to_string(code));
        checkClosed(*link, LinkCloseCause::Peer, code);
    }
}

TEST_CASE("websocket_link: poruseni protokolu serverem") {
    SUBCASE("textova zprava = zavreni kodem 1003") {
        std::unique_ptr<transport::Link> link = mustOpen("/text");
        checkClosed(*link, LinkCloseCause::ProtocolViolation, transport::kCloseUnsupportedData);
    }
    SUBCASE("maskovany ramec = 1002") {
        std::unique_ptr<transport::Link> link = mustOpen("/masked");
        checkClosed(*link, LinkCloseCause::ProtocolViolation, transport::kCloseProtocolError);
    }
    SUBCASE("zprava nad mez = 1009; na mezi projde") {
        transport::TransportOptions options = testOptions();
        options.max_message_size = 5000;
        std::unique_ptr<transport::Link> exact = mustOpen("/big/5000", options);
        const LinkEvent event = nextEvent(*exact);
        REQUIRE(event.kind == LinkEvent::Kind::Message);
        CHECK(event.message.size() == 5000);
        std::unique_ptr<transport::Link> over = mustOpen("/big/5001", options);
        checkClosed(*over, LinkCloseCause::ProtocolViolation, transport::kCloseMessageTooBig);
    }
}

TEST_CASE("websocket_link: server utne spojeni uprostred") {
    std::unique_ptr<transport::Link> link = mustOpen("/drop");
    REQUIRE(link->send(bytesOf("now drop")).ok());
    checkClosed(*link, LinkCloseCause::Network, transport::kCloseAbnormal);
}

TEST_CASE("websocket_link: certifikat se overuje") {
    SUBCASE("jine jmeno v certifikatu") {
        const LinkOpenResult opened = openPath("/echo", testOptions(), "wrong_name");
        CHECK(opened.link == nullptr);
        CHECK(opened.failure == ConnectFailure::Certificate);
        CHECK(opened.error.code == ErrorCode::VerificationFailed);
        CAPTURE(opened.error.message);
        CHECK(opened.error.message.find("name") != std::string::npos);
    }
    SUBCASE("prosly certifikat") {
        const LinkOpenResult opened = openPath("/echo", testOptions(), "expired");
        CHECK(opened.link == nullptr);
        CHECK(opened.failure == ConnectFailure::Certificate);
        CHECK(opened.error.code == ErrorCode::VerificationFailed);
        CAPTURE(opened.error.message);
        CHECK(opened.error.message.find("expired") != std::string::npos);
    }
    SUBCASE("autorita, ktere test neveri") {
        const LinkOpenResult opened = openPath("/echo", testOptions(), "other_root");
        CHECK(opened.link == nullptr);
        CHECK(opened.failure == ConnectFailure::Certificate);
        CHECK(opened.error.code == ErrorCode::VerificationFailed);
    }
    SUBCASE("testovaci koren v DER; jiny koren server neoveri") {
        transport::TransportOptions options = testOptions();
        options.trust = testTrust("test-root.der");
        CHECK(openPath("/echo", options).link != nullptr);
        options.trust = testTrust("other-root.pem");
        CHECK(openPath("/echo", options).failure == ConnectFailure::Certificate);
        CHECK(openPath("/echo", options, "other_root").link != nullptr);
    }
    SUBCASE("uloziste systemu testovaci autoritu nezna - spojeni se neotevre") {
        // Vychozi duvera (system): certifikat testovaci autority nesmi projit na zadnem systemu.
        transport::TransportOptions options = testOptions();
        options.trust = crypto::TlsTrust::system();
        const LinkOpenResult opened = openPath("/echo", options);
        CHECK(opened.link == nullptr);
        CHECK(opened.failure == ConnectFailure::Certificate);
        CAPTURE(opened.error.message);
        CHECK(opened.error.code == ErrorCode::VerificationFailed);
    }
    SUBCASE("jmeno localhost (certifikat ho nese) - adresy jmena se zkousi po rade") {
        // Server posloucha jen na 127.0.0.1; kdyz system vrati i ::1, prvni pokus selze a druhy projde.
        const LinkOpenResult opened = transport::openWebSocketLink(server("good", "localhost"), "/echo", testOptions());
        REQUIRE_MESSAGE(opened.link != nullptr, errorText(opened.error));
    }
    SUBCASE("vadny testovaci koren se odmitne uz pri nacteni") {
        CHECK_FALSE(crypto::TlsTrust::testRoot(bytesOf("not a certificate")).ok());
        CHECK_FALSE(crypto::TlsTrust::testRoot({}).ok());
    }
}

TEST_CASE("websocket_link: selhani spojeni a casove meze") {
    SUBCASE("na portu nikdo neposloucha") {
        const LinkOpenResult opened = openPath("/echo", testOptions(), "refused");
        CHECK(opened.link == nullptr);
        CHECK(opened.failure == ConnectFailure::Tcp);
    }
    SUBCASE("server mlci - vyprsi mez otevreni") {
        transport::TransportOptions options = testOptions();
        options.open_timeout_ms = 400;
        const auto started = std::chrono::steady_clock::now();
        const LinkOpenResult opened = openPath("/echo", options, "silent");
        const auto elapsed = std::chrono::steady_clock::now() - started;
        CHECK(opened.link == nullptr);
        CHECK(opened.failure == ConnectFailure::Timeout);
        CHECK(opened.error.code == ErrorCode::Timeout);
        CHECK(elapsed >= std::chrono::milliseconds(350));
        CHECK(elapsed < std::chrono::seconds(5));
    }
    SUBCASE("otevirani jde prerusit budikem") {
        Result<std::unique_ptr<net::Waker>> waker = net::Waker::create();
        REQUIRE(waker.ok());
        transport::TransportOptions options = testOptions();
        options.open_timeout_ms = 20000;
        std::thread other([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            waker.value()->wake();
        });
        const auto started = std::chrono::steady_clock::now();
        const LinkOpenResult opened = transport::openWebSocketLink(server("silent"), "/echo", options, waker.value().get());
        other.join();
        CHECK(opened.link == nullptr);
        CHECK(opened.failure == ConnectFailure::Timeout);
        CHECK(opened.error.code == ErrorCode::Cancelled);
        CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(5));
    }
    SUBCASE("probuzeni otevrene linky z jineho vlakna") {
        std::unique_ptr<transport::Link> link = mustOpen("/echo");
        std::thread other([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            link->wake();
        });
        CHECK(link->poll(10000).kind == LinkEvent::Kind::Woken);
        other.join();
        CHECK(link->poll(0).kind == LinkEvent::Kind::None);
    }
}

TEST_CASE("websocket_link: odpoved HTTP jina nez prechod na WebSocket") {
    for (const char* path : {"/http/404", "/http/403", "/http/200", "/http/502", "/bad-accept", "/with-extension"}) {
        CAPTURE(path);
        const LinkOpenResult opened = openPath(path);
        CHECK(opened.link == nullptr);
        CHECK(opened.failure == ConnectFailure::WebSocket);
        CHECK(opened.error.code == ErrorCode::Format);
    }
    const LinkOpenResult not_found = openPath("/http/404");
    CHECK(not_found.error.message.find("404") != std::string::npos);
}

TEST_CASE("http_client: GET s delkou, po castech, do konce spojeni a meze") {
    const transport::TransportOptions options = testOptions();
    ConnectFailure failure = ConnectFailure::Tcp;

    Result<transport::HttpResponse> missing = transport::httpGet(server(), "/nothing-here", options, &failure);
    REQUIRE_MESSAGE(missing.ok(), errorText(missing.error()));
    CHECK(failure == ConnectFailure::None);
    CHECK(missing.value().head.status == 404);
    CHECK(missing.value().body == "{\"error\":\"not found\"}");
    CHECK(missing.value().head.header("content-type") == "application/json");

    Result<transport::HttpResponse> chunked = transport::httpGet(server(), "/http-chunked", options);
    REQUIRE_MESSAGE(chunked.ok(), errorText(chunked.error()));
    CHECK(chunked.value().body == "{\"chunked\": true}");

    Result<transport::HttpResponse> until_close = transport::httpGet(server(), "/http-close", options);
    REQUIRE_MESSAGE(until_close.ok(), errorText(until_close.error()));
    CHECK(until_close.value().body == "{\"until\":\"close\"}");

    // Mez tela: presne na mezi projde, nad ni chyba Format.
    transport::TransportOptions small = options;
    small.max_http_body_size = 1000;
    CHECK(transport::httpGet(server(), "/http-big/1000", small).value().body.size() == 1000);
    const Result<transport::HttpResponse> big = transport::httpGet(server(), "/http-big/1001", small, &failure);
    REQUIRE_FALSE(big.ok());
    CHECK(big.error().code == ErrorCode::Format);

    CHECK(transport::httpGet(server(), "no-slash", options).error().code == ErrorCode::InvalidArgument);
    CHECK(transport::httpGet(server(), "/with space", options).error().code == ErrorCode::InvalidArgument);
    transport::TransportOptions bad_ua = options;
    bad_ua.user_agent = "ap/1.0\r\nX-Injected: 1";
    CHECK(transport::httpGet(server(), "/ap/v1/compat", bad_ua).error().code == ErrorCode::InvalidArgument);
    bad_ua.user_agent = "ap/1.0\x7f";
    CHECK(transport::httpGet(server(), "/ap/v1/compat", bad_ua).error().code == ErrorCode::InvalidArgument);

    // Vlastni Accept (DoH u Cloudflare zada application/dns-json): projde; CR/LF nebo prazdna = InvalidArgument.
    const Result<transport::HttpResponse> dns_json = transport::httpGet(server(), "/http-chunked", "application/dns-json", options);
    REQUIRE_MESSAGE(dns_json.ok(), errorText(dns_json.error()));
    CHECK(dns_json.value().body == "{\"chunked\": true}");
    // Server vrati, co prislo v hlavicce Accept: vychozi application/json, pretizeni vlastni hodnotu.
    CHECK(transport::httpGet(server(), "/echo-accept", options).value().body == "{\"accept\": \"application/json\"}");
    CHECK(transport::httpGet(server(), "/echo-accept", "application/dns-json", options).value().body ==
          "{\"accept\": \"application/dns-json\"}");
    CHECK(transport::httpGet(server(), "/http-chunked", "a\r\nX-Injected: 1", options).error().code == ErrorCode::InvalidArgument);
    CHECK(transport::httpGet(server(), "/http-chunked", "", options).error().code == ErrorCode::InvalidArgument);

    // Stejne overeni certifikatu jako u WebSocketu.
    const Result<transport::HttpResponse> wrong = transport::httpGet(server("wrong_name"), "/ap/v1/compat", options, &failure);
    REQUIRE_FALSE(wrong.ok());
    CHECK(wrong.error().code == ErrorCode::VerificationFailed);
    CHECK(failure == ConnectFailure::Certificate);

    // Explicitni connect_host: TCP se pripoji na 127.0.0.1 bez DNS, ale TLS SNI / overeni certifikatu
    // a hlavicka Host stale pouzivaji relay.host.
    const Result<transport::HttpResponse> direct_ip =
        transport::httpGet(server("good", "localhost"), "/echo-accept", "application/dns-json", "127.0.0.1", options, &failure);
    REQUIRE_MESSAGE(direct_ip.ok(), errorText(direct_ip.error()));
    CHECK(failure == ConnectFailure::None);
    CHECK(direct_ip.value().body == "{\"accept\": \"application/dns-json\"}");

    // Pokud relay.host neodpovida certifikatu serveru, overeni musi selhat i kdyz connect_host (127.0.0.1) v certifikatu je!
    const Result<transport::HttpResponse> mismatch_sni =
        transport::httpGet(server("good", "not-in-cert.example.test"), "/echo-accept", "application/dns-json", "127.0.0.1",
                           options, &failure);
    REQUIRE_FALSE(mismatch_sni.ok());
    CHECK(mismatch_sni.error().code == ErrorCode::VerificationFailed);
    CHECK(failure == ConnectFailure::Certificate);
}

TEST_CASE("compat: odpoved relay, nekompatibilni verze, omezeni dotazu, spatna verze") {
    const transport::TransportOptions options = testOptions();
    const Result<connection::Compat> compat = connection::fetchCompat(server(), "0.1.0", options);
    REQUIRE_MESSAGE(compat.ok(), errorText(compat.error()));
    CHECK(compat.value().compatible);
    CHECK(compat.value().relay_version == "0.1.0");
    CHECK(compat.value().minimum_client_version == "0.1.0");
    // Klic testovaciho serveru (verejny klic sluzby sveta vektoru) prisel v prostredi.
    static const char* const kDigits = "0123456789abcdef";
    std::string service_key;
    for (const uint8_t byte : compat.value().service_key) {
        service_key += kDigits[byte >> 4];
        service_key += kDigits[byte & 15];
    }
    CHECK(service_key == environment("AP_TEST_SERVICE_KEY"));

    const Result<connection::Compat> old = connection::fetchCompat(server(), "0.0.1", options);
    REQUIRE(old.ok());
    CHECK_FALSE(old.value().compatible);

    CHECK(connection::fetchCompat(server(), "9.9.9", options).error().code == ErrorCode::Busy);
    // Spatny tvar verze se odmitne driv, nez se otevre spojeni.
    ConnectFailure failure = ConnectFailure::Tcp;
    CHECK(connection::fetchCompat(server("refused"), "1.2", options, &failure).error().code == ErrorCode::InvalidArgument);
    CHECK(failure == ConnectFailure::None);
    CHECK(connection::fetchCompat(server(), "1.2.x", options).error().code == ErrorCode::InvalidArgument);
    CHECK(connection::fetchCompat(server(), "1.2.3&x=1", options).error().code == ErrorCode::InvalidArgument);

    CHECK(connection::fetchCompat(server("refused"), "0.1.0", options, &failure).error().code == ErrorCode::Io);
    CHECK(failure == ConnectFailure::Tcp);
    CHECK(connection::fetchCompat(server("expired"), "0.1.0", options, &failure).error().code == ErrorCode::VerificationFailed);
    CHECK(failure == ConnectFailure::Certificate);
}

TEST_CASE("datova noha testovaciho serveru: vic nez 4 KiB dat pred sparovanim = zavreni kodem 1009") {
    transport::LinkOpenResult opened = transport::openWebSocketLink(server(), "/ap/v1/leg/held", testOptions());
    REQUIRE_MESSAGE(opened.link != nullptr, errorText(opened.error));
    REQUIRE(opened.link->send(Bytes(32, 0x11)).ok());        // token
    REQUIRE(opened.link->send(pattern(4096)).ok());          // presne mez: server data drzi
    REQUIRE(opened.link->send(pattern(1)).ok());             // prvni bajt nad mez
    const transport::LinkEvent event = nextEvent(*opened.link);
    REQUIRE(event.kind == transport::LinkEvent::Kind::Closed);
    CHECK(event.closed.code == 1009);
}
