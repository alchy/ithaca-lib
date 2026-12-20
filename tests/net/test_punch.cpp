// @component net-tests
// @purpose   Zkouska prime cesty UDP na vlastnim pocitaci: dve strany se najdou; cizi token neodpovida.
// @depends   net, core
// @thread    test
#include <ithaca/core/result.h>
#include <ithaca/net/punch.h>

#include <doctest.h>

#include <thread>

namespace net = ithaca::net;

namespace {
net::Endpoint loopback(uint16_t port) { return net::Endpoint{{127, 0, 0, 1}, port}; }

std::pair<net::PunchResult, net::PunchResult> meet(uint8_t first_token, uint8_t second_token) {
    net::UdpProbe first, second;
    REQUIRE(first.open().ok());
    REQUIRE(second.open().ok());
    net::PunchOptions one, two;
    one.duration_ms = two.duration_ms = 800;
    one.interval_ms = two.interval_ms = 50;
    one.allow_loopback = two.allow_loopback = true;
    one.token[0] = first_token;
    two.token[0] = second_token;
    const net::Endpoint to_second = loopback(second.localPort()), to_first = loopback(first.localPort());
    net::PunchResult    other;
    std::thread         thread([&] { other = second.punch({&to_first, 1}, two); });
    const net::PunchResult mine = first.punch({&to_second, 1}, one);
    thread.join();
    return {mine, other};
}
}  // namespace

TEST_CASE("two sides with the same token find each other") {
    const auto [mine, other] = meet(7, 7);
    CHECK(mine.connected);
    CHECK(other.connected);
    CHECK(mine.heard);
    CHECK(mine.peer.address == loopback(0).address);
}

TEST_CASE("a packet with another token is not answered") {
    const auto [mine, other] = meet(7, 8);
    CHECK_FALSE(mine.connected);
    CHECK_FALSE(mine.heard);
    CHECK_FALSE(other.heard);
    CHECK(mine.received == 0);
    CHECK(mine.sent > 0);
}

TEST_CASE("endpoint text and local candidates") {
    CHECK(net::Endpoint{{192, 0, 2, 1}, 4000}.text() == "192.0.2.1:4000");
    net::UdpProbe probe;
    REQUIRE(probe.open().ok());
    for (const net::Endpoint& candidate : probe.localCandidates()) {
        CHECK(candidate.address[0] != 127);
        CHECK(candidate.port == probe.localPort());
    }
}

TEST_CASE("unsafe peer candidates are rejected by default") {
    CHECK_FALSE(net::isAllowedPeerCandidate(net::Endpoint{{192, 0, 2, 1}, 0}));
    CHECK_FALSE(net::isAllowedPeerCandidate(net::Endpoint{{0, 0, 0, 0}, 4000}));
    CHECK_FALSE(net::isAllowedPeerCandidate(net::Endpoint{{0, 1, 2, 3}, 4000}));
    CHECK_FALSE(net::isAllowedPeerCandidate(net::Endpoint{{127, 0, 0, 1}, 4000}));
    CHECK(net::isAllowedPeerCandidate(net::Endpoint{{127, 0, 0, 1}, 4000}, true));
    CHECK_FALSE(net::isAllowedPeerCandidate(net::Endpoint{{169, 254, 10, 20}, 4000}));
    CHECK_FALSE(net::isAllowedPeerCandidate(net::Endpoint{{224, 0, 0, 1}, 4000}));
    CHECK_FALSE(net::isAllowedPeerCandidate(net::Endpoint{{239, 255, 255, 250}, 4000}));
    CHECK_FALSE(net::isAllowedPeerCandidate(net::Endpoint{{240, 0, 0, 1}, 4000}));
    CHECK_FALSE(net::isAllowedPeerCandidate(net::Endpoint{{255, 255, 255, 255}, 4000}));
    CHECK(net::isAllowedPeerCandidate(net::Endpoint{{192, 0, 2, 1}, 4000}));
    CHECK(net::isAllowedPeerCandidate(net::Endpoint{{10, 0, 0, 5}, 4000}));

    // Ve vychozim rezimu (allow_loopback = false) punch na 127.0.0.1 nic neposle.
    net::UdpProbe first, second;
    REQUIRE(first.open().ok());
    REQUIRE(second.open().ok());
    net::PunchOptions options;
    options.duration_ms = 120;
    options.interval_ms = 20;
    const net::Endpoint bad[] = {
        loopback(second.localPort()),
        net::Endpoint{{0, 0, 0, 0}, 4000},
        net::Endpoint{{169, 254, 1, 1}, 4000},
        net::Endpoint{{224, 0, 0, 1}, 4000},
        net::Endpoint{{255, 255, 255, 255}, 4000},
        net::Endpoint{{192, 0, 2, 1}, 0},
    };
    const net::PunchResult result = first.punch(bad, options);
    CHECK(result.sent == 0);
    CHECK_FALSE(result.connected);
    CHECK_FALSE(result.heard);
}

TEST_CASE("UdpProbe drains 1000 empty 0-byte UDP datagrams without starving a valid datagram") {
    net::UdpProbe sender, receiver;
    REQUIRE(sender.open().ok());
    REQUIRE(receiver.open().ok());

    const net::Endpoint dst = loopback(receiver.localPort());
    for (int i = 0; i < 1000; ++i) {
        sender.sendDatagram(dst, {});
    }
    const std::array<uint8_t, 5> valid = {'h', 'e', 'l', 'l', 'o'};
    sender.sendDatagram(dst, valid);

    std::array<uint8_t, 64> buf{};
    net::Endpoint from{};
    const int got = receiver.receiveDatagram(buf, from, 500, nullptr, nullptr);
    REQUIRE(got == static_cast<int>(valid.size()));
    CHECK(std::equal(valid.begin(), valid.end(), buf.begin()));
    CHECK(from.port == sender.localPort());
}
