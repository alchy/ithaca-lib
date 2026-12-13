// @component net-tests
// @purpose   Prekladany priklad ze stranky docs/api/net.md: naslouchani na 127.0.0.1, spojeni, neblokujici odeslani a prijem s cekanim.
// @depends   net
#include <doctest.h>

#include <ithaca/net/socket.h>

#include <array>
#include <string>

using namespace ithaca;

TEST_CASE("priklad net: spojeni na 127.0.0.1 a jedna zprava") {
    // Server: nahodny volny port na smycce.
    Result<net::TcpListener> listener = net::TcpListener::listen("127.0.0.1", 0);
    REQUIRE(listener.ok());

    // Klient: spojeni podle jmena nebo adresy s casovou mezi.
    net::ConnectOptions options;
    options.timeout_ms = 5000;
    Result<net::TcpSocket> client = net::TcpSocket::connect("127.0.0.1", listener.value().port(), options);
    REQUIRE(client.ok());
    Result<net::TcpSocket> server = listener.value().accept(5000);
    REQUIRE(server.ok());

    // Soket neblokuje: send / receive vraci WouldBlock a ceka se ve wait().
    const std::string text = "hello";
    const net::IoResult sent = client.value().send(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
    REQUIRE(sent.status == net::IoStatus::Ok);

    std::array<uint8_t, 64> buffer{};
    std::string received;
    while (received.size() < text.size()) {
        const net::IoResult got = server.value().receive(buffer);
        if (got.status == net::IoStatus::Ok) {
            received.append(reinterpret_cast<const char*>(buffer.data()), got.bytes);
        } else if (got.status == net::IoStatus::WouldBlock) {
            REQUIRE_FALSE(server.value().wait(true, false, 5000, nullptr).timed_out);
        } else {
            FAIL("connection ended");
        }
    }
    CHECK(received == text);
}
