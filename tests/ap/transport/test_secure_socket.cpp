// @component ap_transport-tests
// @purpose   Unit testy rozboru DoH A/AAAA JSON odpovedi, rozliseni verejnych DNS jmen a connect_host pres proxy v SecureSocket.
// @depends   net, core
// @thread    test
#include "../../../src/ap/transport/secure_socket.h"

#include <ithaca/core/result.h>
#include <ithaca/net/socket.h>

#include <doctest.h>

#include <array>
#include <string>
#include <thread>
#include <vector>

namespace transport = ithaca::ap::transport;
namespace net = ithaca::net;

TEST_CASE("secure_socket: isPublicDnsHost odfiltruje IP literaly, lokalni a rezervovane domeny") {
    for (const char* non_public : {
             "",
             ".",
             "localhost",
             "LOCALHOST",
             "127.0.0.1",
             "1.1.1.1",
             "8.8.8.8",
             "0x7f.0.0.1",
             "::1",
             "[::1]",
             "2606:4700:4700::1111",
             "relay.example.org:443",
             "intranet",
             "ap.localhost",
             "relay.local",
             "relay.example.test",
             "bad.invalid",
             "relay.example",
             "-bad.example.org",
             "bad-.example.org",
             "a..b.example.org",
         }) {
        CAPTURE(non_public);
        CHECK_FALSE(transport::isPublicDnsHost(non_public));
    }

    CHECK(transport::isPublicDnsHost("relay.example.org"));
    CHECK(transport::isPublicDnsHost("Relay.Example.Org."));
    CHECK(transport::isPublicDnsHost("cloudflare-dns.com"));
    CHECK(transport::isPublicDnsHost("dns.google"));
}

TEST_CASE("secure_socket: parseDohAddressResponse vybere platne A a AAAA zaznamy a ignoruje CNAME i vadne IP") {
    // 1. Typicka odpoved Cloudflare/Google: CNAME (5) + dva A (1) + AAAA (28) + duplikat.
    {
        const std::string body =
            R"({"Status":0,"TC":false,"RD":true,"RA":true,"AD":true,)"
            R"("Question":[{"name":"relay.example.org","type":1}],)"
            R"("Answer":[)"
            R"({"name":"relay.example.org.","type":5,"TTL":300,"data":"edge.example.net."},)"
            R"({"name":"edge.example.net.","type":1,"TTL":60,"data":"203.0.113.7"},)"
            R"({"name":"edge.example.net.","type":1,"TTL":60,"data":"198.51.100.42"},)"
            R"({"name":"edge.example.net.","type":1,"TTL":60,"data":"203.0.113.7"},)"
            R"({"name":"edge.example.net.","type":28,"TTL":60,"data":"2001:db8::7"}]})";
        const std::vector<std::string> ips = transport::parseDohAddressResponse(body);
        CHECK(ips == std::vector<std::string>{"203.0.113.7", "198.51.100.42", "2001:db8::7"});
    }

    // 2. Obracene poradi klicu (Answer pred Status, data pred type) a vnorene nezname objekty/cisla.
    {
        const std::string body =
            R"({"Comment":"escaped \"quote\" \u0041","Authority":[{"nested":[1, -2.5e+1, true, false, null]}],)"
            R"("Answer":[{"data":"2001:db8::1","type":28}],"Status":0})";
        const std::vector<std::string> ips = transport::parseDohAddressResponse(body);
        CHECK(ips == std::vector<std::string>{"2001:db8::1"});
    }

    // 3. Vadne data v A/AAAA (hostname, port, zone ID, neplatna IP, zamenena rodina IPv4/IPv6) se zahodi.
    {
        const std::string body =
            R"({"Status":0,"Answer":[)"
            R"({"type":1,"data":"evil.example.org"},)"
            R"({"type":1,"data":"203.0.113.7:443"},)"
            R"({"type":1,"data":"999.999.999.999"},)"
            R"({"type":1,"data":"2001:db8::1"},)"
            R"({"type":28,"data":"203.0.113.7"},)"
            R"({"type":28,"data":"fe80::1%eth0"},)"
            R"({"type":16,"data":"\"v=ap1; key=00\""},)"
            R"({"type":1,"data":"203.0.113.9"}]})";
        const std::vector<std::string> ips = transport::parseDohAddressResponse(body);
        CHECK(ips == std::vector<std::string>{"203.0.113.9"});
    }
}

TEST_CASE("secure_socket: parseDohAddressResponse odmita chyby DNS, uriznute a vadne JSON odpovedi") {
    CHECK(transport::parseDohAddressResponse("").empty());
    CHECK(transport::parseDohAddressResponse("not json").empty());
    CHECK(transport::parseDohAddressResponse("{}").empty());
    CHECK(transport::parseDohAddressResponse(R"({"Status":3,"Answer":[{"type":1,"data":"203.0.113.7"}]})").empty());
    CHECK(transport::parseDohAddressResponse(R"({"Status":2})").empty());
    CHECK(transport::parseDohAddressResponse(R"({"Status":0,"TC":true,"Answer":[{"type":1,"data":"203.0.113.7"}]})").empty());
    CHECK(transport::parseDohAddressResponse(R"({"Status":0,"Answer":null})").empty());
    CHECK(transport::parseDohAddressResponse(R"({"Status":0,"Answer":[]})").empty());
    CHECK(transport::parseDohAddressResponse(R"({"Status":0,"Answer":[{"type":1,"data":"203.0.113.7"}]} trailing)").empty());
    // Hluboke vnoreni nesmi shodit zasobnik.
    std::string deep = R"({"Status":0,"x":)";
    for (int i = 0; i < 64; ++i) deep += '[';
    for (int i = 0; i < 64; ++i) deep += ']';
    deep += '}';
    CHECK(transport::parseDohAddressResponse(deep).empty());
}

TEST_CASE("secure_socket: pres HTTP proxy pouzije tunel CONNECT vzdy address.host, nikoli connect_host") {
    auto listener = net::TcpListener::listen("127.0.0.1", 0);
    REQUIRE(listener.ok());
    const uint16_t proxy_port = listener.value().port();

    std::string received_request;
    std::thread proxy_thread([&] {
        auto accepted = listener.value().accept(3000);
        if (!accepted.ok()) return;
        net::TcpSocket sock = accepted.take();
        std::array<uint8_t, 4096> buf{};
        for (int i = 0; i < 100 && received_request.find("\r\n\r\n") == std::string::npos; ++i) {
            const net::IoResult got = sock.receive(buf);
            if (got.status == net::IoStatus::Ok) {
                received_request.append(reinterpret_cast<const char*>(buf.data()), got.bytes);
            } else if (got.status == net::IoStatus::WouldBlock) {
                (void)sock.wait(true, false, 50, nullptr);
            } else {
                break;
            }
        }
        const std::string reply = "HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        (void)sock.send({reinterpret_cast<const uint8_t*>(reply.data()), reply.size()});
    });

    transport::TransportOptions opts;
    opts.proxy = "http://127.0.0.1:" + std::to_string(proxy_port);
    opts.connect_timeout_ms = 2000;
    opts.open_timeout_ms = 3000;
    transport::ConnectFailure failure = transport::ConnectFailure::None;
    const auto response = transport::httpGet(transport::RelayAddress{"cloudflare-dns.com", 443},
                                             "/dns-query?name=_ap.relay.example.org&type=TXT", "application/dns-json",
                                             "1.1.1.1", opts, &failure);
    proxy_thread.join();

    REQUIRE_FALSE(response.ok());
    CHECK(failure == transport::ConnectFailure::Proxy);
    INFO(received_request);
    CHECK(received_request.find("CONNECT cloudflare-dns.com:443 HTTP/1.1\r\n") == 0);
    CHECK(received_request.find("1.1.1.1") == std::string::npos);
}
