// @component ap_transport-tests
// @purpose   Linka po UDP: prenos pres ztraty, prehazeni a duplicity, cizi datagramy, zavreni z obou stran, ticho, mereni propustnosti (loopback, zpozdeni, omezena linka) a ceny znacky datagramu.
// @depends   ap_transport, net, core, crypto
// @thread    test
#include <ithaca/ap/transport/udp_link.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/net/punch.h>

#include <doctest.h>

#include <atomic>
#include <deque>
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

namespace transport = ithaca::ap::transport;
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

// Prostrednik se zpozdenim (jednosmerne `delay_ms`) a nepovinnym omezenim rychlosti (bajty za sekundu, 0 = bez).
struct DelayLine {
    std::shared_ptr<net::UdpProbe> middle = socket();
    uint16_t                       a = 0;
    uint16_t                       b = 0;
    int                            delay_ms = 0;
    double                         rate = 0;          // bajtu za sekundu (0 = bez omezeni); za mezi fronty se zahazuje
    size_t                         queue_limit = 64u << 10;
    std::atomic<bool>              stop{false};
    std::thread                    thread;

    void run() {
        thread = std::thread([this] {
            struct Held {
                std::chrono::steady_clock::time_point at;
                uint16_t                              to;
                std::vector<uint8_t>                  data;
            };
            std::deque<Held>          queue;
            auto                      free_at = std::chrono::steady_clock::now();
            std::array<uint8_t, 2048> buffer{};
            while (!stop.load()) {
                net::Endpoint from;
                const int     got = middle->receiveDatagram(buffer, from, queue.empty() ? 5 : 0, nullptr, nullptr);
                const auto    now = std::chrono::steady_clock::now();
                if (got > 0) {
                    auto at = now;
                    if (rate > 0) {
                        const auto start = std::max(now, free_at);
                        if (std::chrono::duration<double>(start - now).count() * rate > static_cast<double>(queue_limit)) continue;   // fronta plna
                        free_at = start + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(got / rate));
                        at = free_at;
                    }
                    queue.push_back({at + std::chrono::milliseconds(delay_ms), from.port == a ? b : a, {buffer.begin(), buffer.begin() + got}});
                }
                while (!queue.empty() && queue.front().at <= now) {
                    middle->sendDatagram(loopback(queue.front().to), queue.front().data);
                    queue.pop_front();
                }
            }
        });
    }
    ~DelayLine() {
        stop.store(true);
        if (thread.joinable()) thread.join();
    }
};

struct Pair {
    std::shared_ptr<net::UdpProbe>   one = socket();
    std::shared_ptr<net::UdpProbe>   two = socket();
    std::unique_ptr<transport::Link> caller;
    std::unique_ptr<transport::Link> callee;   // skutecny typ UdpLink

    explicit Pair(const Lossy* lossy = nullptr, int dead_after_ms = 20000, uint8_t other_key = 0, const DelayLine* delayed = nullptr) {
        const auto make = [&](std::shared_ptr<net::UdpProbe> own, uint16_t peer, bool initiator, uint8_t key) {
            transport::UdpLinkOptions options;
            options.socket = std::move(own);
            options.candidates = {loopback(9), loopback(peer)};   // prvni kandidat nikdo neposlouchá
            options.key.fill(key);
            options.initiator = initiator;
            options.drop_first_message = false;
            options.allow_loopback = true;
            options.ping_interval_ms = 100;
            options.dead_after_ms = dead_after_ms;
            auto link = transport::createUdpLink(std::move(options));
            REQUIRE(link.ok());
            return std::unique_ptr<transport::Link>(link.take());
        };
        const uint16_t to_two = lossy != nullptr ? lossy->middle->localPort() : delayed != nullptr ? delayed->middle->localPort() : two->localPort();
        const uint16_t to_one = lossy != nullptr ? lossy->middle->localPort() : delayed != nullptr ? delayed->middle->localPort() : one->localPort();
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

    // Nulovy klic se odmita.
    {
        transport::UdpLinkOptions zero_key_options;
        zero_key_options.socket = socket();
        zero_key_options.candidates = {loopback(pair.two->localPort())};
        zero_key_options.allow_loopback = true;
        CHECK(transport::createUdpLink(std::move(zero_key_options)).error().code == ithaca::ErrorCode::InvalidArgument);
    }

    transport::UdpLinkOptions options;
    options.socket = socket();
    options.candidates = {loopback(pair.two->localPort())};
    options.drop_first_message = true;
    options.allow_loopback = true;
    options.key.fill(0x5a);
    auto link = transport::createUdpLink(std::move(options));
    REQUIRE(link.ok());
    REQUIRE(link.value()->send(bytes("token of the relay leg")).ok());
    CHECK(link.value()->pendingBytes() == 0);
}

// Mereni propustnosti: stejny vzor jako `connect --size` (jedna strana posila 64 KiB zpravy, druha je vraci)
// a jedno vlakno na stranu jako vlakno spojeni (odeslani a poll v jedne smycce, zpetny tlak 4 MiB).
// `delay_ms` = jednosmerne zpozdeni site mezi stranami. Vraci MiB/s v jednom smeru.
double echoThroughput(int delay_ms, size_t total, double line_rate = 0) {
    constexpr size_t kMessage = 64u << 10;
    constexpr size_t kBacklog = 4u << 20;
    DelayLine        line;
    line.delay_ms = delay_ms;
    line.rate = line_rate;
    line.a = 0;
    Pair pair(nullptr, 20000, 0, delay_ms > 0 || line_rate > 0 ? &line : nullptr);
    if (delay_ms > 0 || line_rate > 0) {
        line.a = pair.one->localPort();
        line.b = pair.two->localPort();
        line.run();
    }
    std::atomic<bool> stop{false};
    const std::string data = pattern(total, 'a');
    std::string       back;
    back.reserve(total);
    std::thread callee([&] {
        while (!stop.load()) {
            const transport::LinkEvent event = pair.callee->poll(20);
            if (event.kind == transport::LinkEvent::Kind::Message) (void)pair.callee->send(event.message);
            else if (event.kind == transport::LinkEvent::Kind::Closed) break;
        }
    });
    while (!static_cast<transport::UdpLink&>(*pair.caller).ready()) (void)pair.caller->poll(5);
    const auto started = std::chrono::steady_clock::now();
    size_t     sent = 0;
    const auto limit = started + std::chrono::seconds(120);
    while (back.size() < total && std::chrono::steady_clock::now() < limit) {
        while (sent < total && pair.caller->pendingBytes() < kBacklog) {
            const size_t size = std::min(kMessage, total - sent);
            REQUIRE(pair.caller->send({reinterpret_cast<const uint8_t*>(data.data()) + sent, size}).ok());
            sent += size;
        }
        const transport::LinkEvent event = pair.caller->poll(20);
        if (event.kind == transport::LinkEvent::Kind::Message) back.append(event.message.begin(), event.message.end());
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    stop.store(true);
    callee.join();
    REQUIRE(back == data);
    const double rate = static_cast<double>(total) / (1024.0 * 1024.0) / seconds;
    std::printf("udp_link echo of %zu MiB, one-way delay %d ms, link %.1f MiB/s: %.2f s, %.2f MiB/s in each direction\n", total >> 20, delay_ms, line_rate / 1048576.0, seconds, rate);
    return rate;
}

TEST_CASE("throughput of the direct path over loopback (echo of 8 MiB in 64 KiB messages)") {
    CHECK(echoThroughput(0, 8u << 20) > 3.0);   // dolni mez proti regresi (zmereno mnohem vic)
}

TEST_CASE("throughput of the direct path over a limited line (Wi-Fi like: 3 ms, 4 MiB/s each way, short queue)") {
    CHECK(echoThroughput(3, 8u << 20, 4.0 * 1048576) > 0.5);
}

TEST_CASE("throughput of the direct path with a 3 ms one-way delay") {
    CHECK(echoThroughput(3, 8u << 20) > 1.5);
}

// Cena znacky datagramu (HMAC-SHA256 nad 1200 B), ktera se pocita pri kazdem odeslani i prijmu.
TEST_CASE("cost of the datagram tag") {
    std::array<uint8_t, 32>   key{};
    std::array<uint8_t, 1200> packet{};
    const auto                started = std::chrono::steady_clock::now();
    constexpr int             kRounds = 20000;
    for (int i = 0; i < kRounds; ++i) REQUIRE(ithaca::crypto::hmacSha256(key, packet).ok());
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    std::printf("datagram tag: %.2f us per 1200 B datagram, %.1f MiB/s\n", seconds * 1e6 / kRounds,
                kRounds * 1200.0 / (1024.0 * 1024.0) / seconds);
}

TEST_CASE("replayed datagrams and foreign source packets after nomination are rejected") {
    Pair        pair;
    std::string up, down;
    REQUIRE(pump(pair, up, down, [&] {
        return static_cast<transport::UdpLink&>(*pair.caller).ready() && static_cast<transport::UdpLink&>(*pair.callee).ready();
    }));

    // Odvodime smerovy klic caller -> callee stejne jako UdpLink (klic vyplneny 1, smer 'i').
    std::array<uint8_t, 32> master_key{};
    master_key.fill(1);
    const std::array<uint8_t, 9> label = {'a', 'p', '-', 'u', 'd', 'p', '-', '1', 'i'};
    const auto derived = ithaca::crypto::hmacSha256(master_key, label);
    REQUIRE(derived.ok());
    const auto& send_key = derived.value();

    const auto makePacket = [&](uint64_t seq, uint8_t type, std::span<const uint8_t> body) {
        std::vector<uint8_t> packet(16 + 8 + 1 + body.size(), 0);
        for (size_t i = 0; i < 8; ++i) packet[16 + i] = static_cast<uint8_t>(seq >> (56 - 8 * i));
        packet[24] = type;
        if (!body.empty()) std::memcpy(packet.data() + 25, body.data(), body.size());
        const auto tag = ithaca::crypto::hmacSha256(send_key, std::span<const uint8_t>(packet).subspan(16));
        REQUIRE(tag.ok());
        std::memcpy(packet.data(), tag.value().data(), 16);
        return packet;
    };
    const std::array<uint8_t, 2> close_body = {static_cast<uint8_t>(transport::kCloseNormal >> 8),
                                               static_cast<uint8_t>(transport::kCloseNormal & 0xFF)};

    const net::Endpoint callee_ep = loopback(pair.two->localPort());

    // 1) Paket s platnym HMAC a novym sekvencnim cislem, ale z cizi zdrojove adresy po nominaci -> musi se zahodit
    //    a nesmi posunout anti-replay okno.
    const auto stranger = socket();
    stranger->sendDatagram(callee_ep, makePacket(50000, 3 /* kClose */, close_body));
    for (int i = 0; i < 20; ++i) CHECK(pair.callee->poll(2).kind != transport::LinkEvent::Kind::Closed);

    // 2) Nejdriv dorucime platny kPing se seq=10 ze spravne adresy (oznaci se v okne), pak zkusime
    //    prehrat seq=10 jako kClose -> anti-replay musi paket zahodit.
    pair.one->sendDatagram(callee_ep, makePacket(10, 2 /* kPing */, {}));
    for (int i = 0; i < 10; ++i) CHECK(pair.callee->poll(2).kind != transport::LinkEvent::Kind::Closed);
    pair.one->sendDatagram(callee_ep, makePacket(10, 3 /* kClose */, close_body));
    for (int i = 0; i < 20; ++i) CHECK(pair.callee->poll(2).kind != transport::LinkEvent::Kind::Closed);

    // Linka dal funguje a prenasi data.
    REQUIRE(pair.caller->send(bytes("still-alive")).ok());
    std::string got_up, got_down;
    CHECK(pump(pair, got_up, got_down, [&] { return got_up == "still-alive"; }, 500));
}

TEST_CASE("unsafe peer candidates are filtered when allow_loopback is false") {
    auto one = socket();
    auto two = socket();
    transport::UdpLinkOptions opts_a;
    opts_a.socket = one;
    opts_a.candidates = {loopback(two->localPort()), net::Endpoint{{0, 0, 0, 0}, 4000},
                         net::Endpoint{{169, 254, 1, 1}, 4000}, net::Endpoint{{224, 0, 0, 1}, 4000},
                         net::Endpoint{{255, 255, 255, 255}, 4000}, net::Endpoint{{192, 0, 2, 1}, 0}};
    opts_a.key.fill(2);
    opts_a.initiator = true;
    opts_a.allow_loopback = false;
    opts_a.probe_interval_ms = 20;
    auto link_a = transport::createUdpLink(std::move(opts_a));
    REQUIRE(link_a.ok());

    for (int i = 0; i < 10; ++i) (void)link_a.value()->poll(10);
    std::array<uint8_t, 128> buf{};
    net::Endpoint from;
    CHECK(two->receiveDatagram(buf, from, 20, nullptr, nullptr) == 0);
    CHECK_FALSE(link_a.value()->ready());
}

TEST_CASE("KCP stream mode rejects 0-byte and fragmented push segments and detects permanent rmt_wnd == 0 stall") {
    Pair pair(nullptr, 120);
    std::string up, down;
    REQUIRE(pump(pair, up, down, [&] {
        return static_cast<transport::UdpLink&>(*pair.caller).ready() &&
               static_cast<transport::UdpLink&>(*pair.callee).ready();
    }));

    std::array<uint8_t, 32> master_key{};
    master_key.fill(1);
    const std::array<uint8_t, 9> label_i = {'a', 'p', '-', 'u', 'd', 'p', '-', '1', 'i'};
    const auto derived = ithaca::crypto::hmacSha256(master_key, label_i);
    REQUIRE(derived.ok());
    const auto& caller_send_key = derived.value();

    const auto makePacket = [&](uint64_t seq, uint8_t type, std::span<const uint8_t> body) {
        std::vector<uint8_t> packet(16 + 8 + 1 + body.size(), 0);
        for (size_t i = 0; i < 8; ++i) packet[16 + i] = static_cast<uint8_t>(seq >> (56 - 8 * i));
        packet[24] = type;
        if (!body.empty()) std::memcpy(packet.data() + 25, body.data(), body.size());
        const auto tag = ithaca::crypto::hmacSha256(caller_send_key, std::span<const uint8_t>(packet).subspan(16));
        REQUIRE(tag.ok());
        std::memcpy(packet.data(), tag.value().data(), 16);
        return packet;
    };
    const auto makeKcpSegment = [](uint8_t cmd, uint8_t frg, uint16_t wnd, uint32_t sn, std::span<const uint8_t> payload) {
        std::vector<uint8_t> seg(24 + payload.size(), 0);
        seg[0] = 1;  // conv = 1 LE
        seg[4] = cmd;
        seg[5] = frg;
        seg[6] = static_cast<uint8_t>(wnd & 0xFF);
        seg[7] = static_cast<uint8_t>(wnd >> 8);
        seg[12] = static_cast<uint8_t>(sn & 0xFF);
        seg[13] = static_cast<uint8_t>((sn >> 8) & 0xFF);
        seg[14] = static_cast<uint8_t>((sn >> 16) & 0xFF);
        seg[15] = static_cast<uint8_t>((sn >> 24) & 0xFF);
        const uint32_t len = static_cast<uint32_t>(payload.size());
        seg[20] = static_cast<uint8_t>(len & 0xFF);
        seg[21] = static_cast<uint8_t>((len >> 8) & 0xFF);
        seg[22] = static_cast<uint8_t>((len >> 16) & 0xFF);
        seg[23] = static_cast<uint8_t>((len >> 24) & 0xFF);
        if (!payload.empty()) std::memcpy(seg.data() + 24, payload.data(), payload.size());
        return seg;
    };

    const net::Endpoint callee_ep = loopback(pair.two->localPort());
    // 1. Podvrzeny 0-byte IKCP_CMD_PUSH (81) a fragmentovany IKCP_CMD_PUSH (frg=1) ve stream modu nesmi zablokovat frontu!
    //    Sekvencni cisla drzet blizko aktualniho okna (napr. 10 a 11), aby neposunula 64paketove anti-replay okno mimo caller!
    pair.one->sendDatagram(callee_ep, makePacket(10, 1 /* kData */, makeKcpSegment(81, 0, 1024, 0, {})));
    const std::array<uint8_t, 3> frag_payload = {'b', 'a', 'd'};
    pair.one->sendDatagram(callee_ep, makePacket(11, 1 /* kData */, makeKcpSegment(81, 1, 1024, 0, frag_payload)));
    for (int i = 0; i < 5; ++i) (void)pair.callee->poll(2);

    // Normalni zprava po odmitnutych segmentech projde bez problemu.
    REQUIRE(pair.caller->send(bytes("stream-ok")).ok());
    CHECK(pump(pair, up, down, [&] { return up == "stream-ok"; }, 500));

    // 2. Trvaly zero-window stall (rmt_wnd == 0 pri cekajicich datech dele nez dead_after_ms = 120 ms),
    //    zatimco protejsek dal posila ping/WINS s wnd=0, takze last_heard_ nevyprsi: linka se oznaci za mrtvou.
    REQUIRE(pair.callee->send(bytes("blocked-by-zero-window")).ok());
    uint64_t seq = 20;
    bool closed_network = false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(1000);
    while (std::chrono::steady_clock::now() < deadline) {
        pair.one->sendDatagram(callee_ep, makePacket(seq++, 1 /* kData */, makeKcpSegment(84 /* IKCP_CMD_WINS */, 0, 0, 0, {})));
        const transport::LinkEvent ev = pair.callee->poll(15);
        if (ev.kind == transport::LinkEvent::Kind::Closed) {
            closed_network = (ev.closed.cause == transport::LinkCloseCause::Network);
            break;
        }
    }
    CHECK(closed_network);
}

TEST_CASE("UdpLink delivers valid message promptly even behind 1000 empty 0-byte UDP datagrams") {
    Pair pair;
    std::string up, down;
    REQUIRE(pump(pair, up, down, [&] {
        return static_cast<transport::UdpLink&>(*pair.caller).ready() &&
               static_cast<transport::UdpLink&>(*pair.callee).ready();
    }));

    const auto flooder = socket();
    const net::Endpoint callee_ep = loopback(pair.two->localPort());
    for (int i = 0; i < 1000; ++i) {
        flooder->sendDatagram(callee_ep, {});
    }
    REQUIRE(pair.caller->send(bytes("after-empty-flood")).ok());
    CHECK(pump(pair, up, down, [&] { return up == "after-empty-flood"; }, 200));
}
