// @component apssh_transport-tests
// @purpose   Test adresy relay: rozbor jmena, adresy a portu, hlavicka Host, cesta datove nohy a jmena vyctu podle katalogu logu.
// @depends   apssh_transport
#include <doctest.h>

#include <ithaca/apssh/transport/link.h>
#include <ithaca/apssh/transport/relay_address.h>

#include <ostream>
#include <string>
#include <string_view>

using namespace ithaca;
using namespace ithaca::apssh::transport;

TEST_CASE("relay_address: platne tvary") {
    const Result<RelayAddress> name = RelayAddress::parse("relay.example.org");
    REQUIRE(name.ok());
    CHECK(name.value().host == "relay.example.org");
    CHECK(name.value().port == 443);
    CHECK(name.value().hostHeader() == "relay.example.org");
    CHECK(name.value().display() == "relay.example.org:443");

    const Result<RelayAddress> with_port = RelayAddress::parse("relay.example.org:8443");
    REQUIRE(with_port.ok());
    CHECK(with_port.value().port == 8443);
    CHECK(with_port.value().hostHeader() == "relay.example.org:8443");

    const Result<RelayAddress> ipv4 = RelayAddress::parse("203.0.113.7:443");
    REQUIRE(ipv4.ok());
    CHECK(ipv4.value().host == "203.0.113.7");

    const Result<RelayAddress> ipv6 = RelayAddress::parse("[2001:db8::1]:8443");
    REQUIRE(ipv6.ok());
    CHECK(ipv6.value().host == "2001:db8::1");
    CHECK(ipv6.value().port == 8443);
    CHECK(ipv6.value().hostHeader() == "[2001:db8::1]:8443");
    CHECK(ipv6.value().display() == "[2001:db8::1]:8443");
    CHECK(RelayAddress::parse("[::1]").value().port == 443);
}

TEST_CASE("relay_address: neplatne tvary") {
    for (const char* text : {"", "https://relay.example.org", "relay.example.org/path", "relay.example.org:", "relay.example.org:0",
                             "relay.example.org:65536", "relay.example.org:44a", "relay example.org", "[::1", "[::1]x", "[]",
                             "relay.example.org:443:1", "user@relay.example.org", "-relay.example.org", "relay..example.org"}) {
        CAPTURE(text);
        const Result<RelayAddress> parsed = RelayAddress::parse(text);
        REQUIRE_FALSE(parsed.ok());
        CHECK(parsed.error().code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("relay_address: cesta datove nohy prijme jen uzel z a-z, 0-9") {
    CHECK(legPath("n1").value() == "/apssh/v1/leg/n1");
    CHECK(legPath("abcdefgh12345678").value() == "/apssh/v1/leg/abcdefgh12345678");
    for (const char* node : {"", "N1", "a/b", "../x", "a b", "abcdefgh123456789", "a?b", "a%2f"}) {
        CAPTURE(node);
        CHECK(legPath(node).error().code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("relay_address: jmena vyctu odpovidaji katalogu logu") {
    CHECK(std::string(connectFailureName(ConnectFailure::Dns)) == "dns");
    CHECK(std::string(connectFailureName(ConnectFailure::Tcp)) == "tcp");
    CHECK(std::string(connectFailureName(ConnectFailure::Tls)) == "tls");
    CHECK(std::string(connectFailureName(ConnectFailure::Certificate)) == "certificate");
    CHECK(std::string(connectFailureName(ConnectFailure::WebSocket)) == "websocket");
    CHECK(std::string(connectFailureName(ConnectFailure::Timeout)) == "timeout");
    CHECK(std::string(linkCloseCauseName(LinkCloseCause::Peer)) == "peer");
}
