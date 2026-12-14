// @component apssh_transport-tests
// @purpose   Linka po UDP: prenos pres ztraty, prehazeni a duplicity, cizi datagramy, zavreni z obou stran, ticho.
// @depends   apssh_transport, net, core
// @thread    test
#include <ithaca/apssh/transport/udp_link.h>

#include <ithaca/core/result.h>
#include <ithaca/net/punch.h>

#include <doctest.h>

#include <atomic>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

namespace transport = ithaca::apssh::transport;
namespace net = ithaca::net;

namespace {

net::Endpoint loopback(uint16_t port) { return net::Endpoint{{127, 0, 0, 1}, port}; }

std::shared_ptr<net::UdpProbe> socket() {
    auto probe = std::make_shared<net::UdpProbe>();
    REQUIRE(probe->open().ok());
    return probe;
}

// Prostrednik mezi obema konci: zahazuje, zdvojuje a zdrzuje datagramy.
struct Lossy {
    std::shared_ptr<net::UdpProbe> middle = socket();
    uint16_t                       a = 0;
    uint16_t                       b = 0;
    int                            drop_percent = 0;
    std::atomic<bool>              stop{false};
    std::thread                    thread;

    void run() {
        thread = std::thread([this] {
            std::mt19937                       random(7);
            std::vector<uint8_t>               held;
            uint16_t                           held_to = 0;
            std::array<uint8_t, 2048>          buffer{};
            while (!stop.load()) {
                net::Endpoint from;
                const int     got = middle->receiveDatagram(buffer, from, 5, nullptr, nullptr);
                if (got <= 0) continue;
                const uint16_t to = from.port == a ? b : a;
                if (static_cast<int>(random() % 100) < drop_percent) continue;
                const std::span<const uint8_t> data(buffer.data(), static_cast<size_t>(got));
                if (held.empty() && random() % 10 == 0) {   // prehazeni: tenhle az za pristim
                    held.assign(data.begin(), data.end());
                    held_to = to;
                    continue;
                }
                middle->sendDatagram(loopback(to), data);
                if (random() % 20 == 0) middle->sendDatagram(loopback(to), data);
                if (!held.empty()) {
                    middle->sendDatagram(loopback(held_to), held);
                    held.clear();
                }
            }
        });
    }
    ~Lossy() {
        stop.store(true);
        if (thread.joinable()) thread.join();
    }
};

struct Pair {
    std::shared_ptr<net::UdpProbe>   one = socket();
    std::shared_ptr<net::UdpProbe>   two = socket();
    std::unique_ptr<transport::Link> caller;
    std::unique_ptr<transport::Link> callee;   // skutecny typ UdpLink

    explicit Pair(const Lossy* lossy = nullptr, int dead_after_ms = 20000, uint8_t other_key = 0) {
        const auto make = [&](std::shared_ptr<net::UdpProbe> own, uint16_t peer, bool initiator, uint8_t key) {
            transport::UdpLinkOptions options;
            options.socket = std::move(own);
            options.candidates = {loopback(9), loopback(peer)};   // prvni kandidat nikdo neposlouchá
            options.key.fill(key);
            options.initiator = initiator;
            options.drop_first_message = false;
            options.ping_interval_ms = 100;
            options.dead_after_ms = dead_after_ms;
            auto link = transport::createUdpLink(std::move(options));
            REQUIRE(link.ok());
            return std::unique_ptr<transport::Link>(link.take());
        };
        const uint16_t to_two = lossy != nullptr ? lossy->middle->localPort() : two->localPort();
        const uint16_t to_one = lossy != nullptr ? lossy->middle->localPort() : one->localPort();
        caller = make(one, to_two, true, 1);
        callee = make(two, to_one, false, static_cast<uint8_t>(1 + other_key));
    }
};

// Obsluhuje obe strany, dokud `done` nevrati true (nejdele `rounds` kol).
template <class Done>
bool pump(Pair& pair, std::string& to_callee, std::string& to_caller, Done done, int rounds = 4000) {
    for (int i = 0; i < rounds && !done(); ++i) {
        for (auto* side : {&pair.caller, &pair.callee}) {
            const transport::LinkEvent event = (*side)->poll(1);
            if (event.kind == transport::LinkEvent::Kind::Message)
                (side == &pair.caller ? to_caller : to_callee).append(event.message.begin(), event.message.end());
        }
    }
    return done();
}

transport::ByteView bytes(const std::string& text) { return {reinterpret_cast<const uint8_t*>(text.data()), text.size()}; }

std::string pattern(size_t size, char seed) {
    std::string out(size, seed);
    for (size_t i = 0; i < size; ++i) out[i] = static_cast<char>(seed + static_cast<char>(i * 31 + i / 977));
    return out;
}

bool isClosed(transport::Link& link, transport::LinkClosed& out, int rounds = 3000) {
    for (int i = 0; i < rounds; ++i) {
        const transport::LinkEvent event = link.poll(2);
        if (event.kind == transport::LinkEvent::Kind::Closed) {
            out = event.closed;
            return true;
        }
    }
    return false;
}

}  // namespace

TEST_CASE("both sides find the path and keep the address") {
    Pair        pair;
    std::string up, down;
    REQUIRE(pump(pair, up, down, [&] {
        return static_cast<transport::UdpLink&>(*pair.caller).ready() && static_cast<transport::UdpLink&>(*pair.callee).ready();
    }));
    CHECK(static_cast<transport::UdpLink&>(*pair.caller).peer() == loopback(pair.two->localPort()));
    CHECK(static_cast<transport::UdpLink&>(*pair.callee).peer() == loopback(pair.one->localPort()));
    CHECK(pair.caller->description() == "direct " + loopback(pair.two->localPort()).text());
}

TEST_CASE("both directions arrive whole and in order") {
    Pair              pair;
    const std::string up = pattern(3u << 20, 'a');
    const std::string down = pattern(100000, 'b');
    for (size_t at = 0; at < up.size(); at += 65536) REQUIRE(pair.caller->send(bytes(up.substr(at, 65536))).ok());
    REQUIRE(pair.callee->send(bytes(down)).ok());
    std::string got_up, got_down;
    CHECK(pump(pair, got_up, got_down, [&] { return got_up.size() >= up.size() && got_down.size() >= down.size(); }, 20000));
    CHECK(got_up == up);
    CHECK(got_down == down);
}

TEST_CASE("loss, reordering and duplicates do not change the data") {
    Lossy lossy;
    lossy.drop_percent = 8;
    Pair pair(&lossy);
    lossy.a = pair.one->localPort();
    lossy.b = pair.two->localPort();
    lossy.run();
    const std::string up = pattern(200000, 'c');
    for (size_t at = 0; at < up.size(); at += 50000) REQUIRE(pair.caller->send(bytes(up.substr(at, 50000))).ok());
    std::string got_up, got_down;
    CHECK(pump(pair, got_up, got_down, [&] { return got_up.size() >= up.size(); }, 30000));
    CHECK(got_up == up);
}

TEST_CASE("datagrams without the right tag are ignored") {
    Pair pair(nullptr, 20000, 1);   // jiny klic na druhe strane
    REQUIRE(pair.caller->send(bytes("secret")).ok());
    const auto stranger = socket();
    const std::vector<uint8_t> junk(100, 0x11);
    stranger->sendDatagram(loopback(pair.two->localPort()), junk);
    std::string got_up, got_down;
    CHECK_FALSE(pump(pair, got_up, got_down, [&] { return !got_up.empty(); }, 200));
}

TEST_CASE("closing delivers the data first and reports the code to the peer") {
    for (const bool caller_closes : {true, false}) {
        Pair  pair;
        auto& closer = caller_closes ? pair.caller : pair.callee;
        auto& other = caller_closes ? pair.callee : pair.caller;
        const std::string data = pattern(300000, 'd');
        for (size_t at = 0; at < data.size(); at += 60000) REQUIRE(closer->send(bytes(data.substr(at, 60000))).ok());
        closer->close(transport::kCloseNormal);
        std::string           got;
        transport::LinkClosed closed;
        bool                  ended = false;
        for (int i = 0; i < 10000 && !ended; ++i) {
            (void)closer->poll(1);
            const transport::LinkEvent event = other->poll(1);
            if (event.kind == transport::LinkEvent::Kind::Message) got.append(event.message.begin(), event.message.end());
            if (event.kind == transport::LinkEvent::Kind::Closed) {
                closed = event.closed;
                ended = true;
            }
        }
        REQUIRE(ended);
        CHECK(got == data);
        CHECK(closed.cause == transport::LinkCloseCause::Peer);
        CHECK(closed.code == transport::kCloseNormal);
        CHECK_FALSE(closer->send(bytes("late")).ok());
    }
}

TEST_CASE("data waits for a slow reader after the peer has closed, and a token can be dropped") {
    Pair  pair(nullptr, 300);
    auto& caller = static_cast<transport::UdpLink&>(*pair.caller);
    caller.dropNextMessage();
    REQUIRE(caller.send(bytes("token")).ok());
    REQUIRE(caller.send(bytes("payload")).ok());
    pair.callee->setReceiving(false);
    caller.close(transport::kCloseNormal);
    for (int i = 0; i < 100; ++i) {
        (void)pair.caller->poll(2);
        (void)pair.callee->poll(2);
    }
    for (int i = 0; i < 200; ++i) (void)pair.callee->poll(5);   // dele nez mez ticha
    pair.callee->setReceiving(true);
    const transport::LinkEvent first = pair.callee->poll(100);
    REQUIRE(first.kind == transport::LinkEvent::Kind::Message);
    CHECK(std::string(first.message.begin(), first.message.end()) == "payload");
}

TEST_CASE("a silent peer ends the link as a network failure") {
    Pair                  pair(nullptr, 300);
    std::string           up, down;
    REQUIRE(pump(pair, up, down, [&] { return static_cast<transport::UdpLink&>(*pair.caller).ready(); }));
    transport::LinkClosed closed;
    REQUIRE(isClosed(*pair.caller, closed));   // druha strana se neobsluhuje
    CHECK(closed.cause == transport::LinkCloseCause::Network);
}

TEST_CASE("a wake-up interrupts the wait and the first message can be dropped") {
    Pair pair;
    pair.caller->wake();
    CHECK(pair.caller->poll(5000).kind == transport::LinkEvent::Kind::Woken);

    transport::UdpLinkOptions options;
    options.socket = socket();
    options.candidates = {loopback(pair.two->localPort())};
    options.drop_first_message = true;
    auto link = transport::createUdpLink(std::move(options));
    REQUIRE(link.ok());
    REQUIRE(link.value()->send(bytes("token of the relay leg")).ok());
    CHECK(link.value()->pendingBytes() == 0);
}
