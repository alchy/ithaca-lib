// @component net-tests
// @purpose   Test soketu TCP na 127.0.0.1: spojeni, prenos obema smery, radny konec, odmitnute spojeni, budik prerusi cekani i spojovani.
// @depends   net
#include <doctest.h>

#include <ithaca/net/socket.h>

#include <array>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;
using namespace ithaca::net;

namespace {

// Odesle vse (ceka na misto v soketu).
bool sendAll(TcpSocket& socket, std::span<const uint8_t> data) {
    while (!data.empty()) {
        const IoResult sent = socket.send(data);
        if (sent.status == IoStatus::Ok) {
            data = data.subspan(sent.bytes);
        } else if (sent.status == IoStatus::WouldBlock) {
            if (socket.wait(false, true, 5000, nullptr).timed_out) return false;
        } else {
            return false;
        }
    }
    return true;
}

// Precte presne `size` bajtu (nebo min, kdyz protejsek zavre).
std::vector<uint8_t> receiveExactly(TcpSocket& socket, size_t size) {
    std::vector<uint8_t> out;
    std::array<uint8_t, 4096> buffer{};
    while (out.size() < size) {
        const IoResult got = socket.receive(std::span<uint8_t>(buffer.data(), std::min(buffer.size(), size - out.size())));
        if (got.status == IoStatus::Ok) {
            out.insert(out.end(), buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(got.bytes));
        } else if (got.status == IoStatus::WouldBlock) {
            if (socket.wait(true, false, 5000, nullptr).timed_out) break;
        } else {
            break;
        }
    }
    return out;
}

}  // namespace

TEST_CASE("net: spojeni na 127.0.0.1, prenos obema smery a radny konec") {
    Result<TcpListener> listener = TcpListener::listen("127.0.0.1", 0);
    REQUIRE(listener.ok());
    REQUIRE(listener.value().port() != 0);

    Result<TcpSocket> client = TcpSocket::connect("127.0.0.1", listener.value().port(), ConnectOptions{});
    REQUIRE(client.ok());
    Result<TcpSocket> server = listener.value().accept(5000);
    REQUIRE(server.ok());
    CHECK(client.value().peerAddress() == "127.0.0.1:" + std::to_string(listener.value().port()));

    // Nic neprislo: cteni neblokuje.
    std::array<uint8_t, 16> small{};
    CHECK(client.value().receive(small).status == IoStatus::WouldBlock);
    CHECK(client.value().wait(true, false, 20, nullptr).timed_out);

    std::vector<uint8_t> data(300000);
    for (size_t index = 0; index < data.size(); ++index) data[index] = static_cast<uint8_t>(index * 7);
    std::thread writer([&] { CHECK(sendAll(client.value(), data)); });
    const std::vector<uint8_t> received = receiveExactly(server.value(), data.size());
    writer.join();
    CHECK(received == data);

    const std::array<uint8_t, 3> answer{1, 2, 3};
    REQUIRE(sendAll(server.value(), answer));
    CHECK(receiveExactly(client.value(), 3) == std::vector<uint8_t>{1, 2, 3});

    // Radny konec smeru: protejsek precte Closed.
    server.value().shutdownSend();
    REQUIRE(client.value().wait(true, false, 5000, nullptr).readable);
    CHECK(client.value().receive(small).status == IoStatus::Closed);
    client.value().close();
    CHECK_FALSE(client.value().isOpen());
    CHECK(client.value().send(answer).status == IoStatus::Failed);
}

TEST_CASE("net: na portu nikdo neposloucha - spojeni selze chybou Io") {
    uint16_t port = 0;
    {
        Result<TcpListener> listener = TcpListener::listen("127.0.0.1", 0);
        REQUIRE(listener.ok());
        port = listener.value().port();
    }
    ConnectOptions options;
    options.timeout_ms = 5000;
    const Result<TcpSocket> client = TcpSocket::connect("127.0.0.1", port, options);
    REQUIRE_FALSE(client.ok());
    CHECK(client.error().code == ErrorCode::Io);
}

TEST_CASE("net: spatne parametry") {
    CHECK(TcpSocket::connect("", 443, ConnectOptions{}).error().code == ErrorCode::InvalidArgument);
    CHECK(TcpSocket::connect("127.0.0.1", 0, ConnectOptions{}).error().code == ErrorCode::InvalidArgument);
    CHECK_FALSE(TcpListener::listen("not an address", 0).ok());
}

TEST_CASE("net: budik prerusi cekani na soket i cekani na spojeni") {
    Result<std::unique_ptr<Waker>> waker = Waker::create();
    REQUIRE(waker.ok());
    CHECK_FALSE(waker.value()->wait(10));

    Result<TcpListener> listener = TcpListener::listen("127.0.0.1", 0);
    REQUIRE(listener.ok());
    Result<TcpSocket> client = TcpSocket::connect("127.0.0.1", listener.value().port(), ConnectOptions{});
    REQUIRE(client.ok());

    const auto started = std::chrono::steady_clock::now();
    std::thread other([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        waker.value()->wake();
    });
    const WaitResult waited = client.value().wait(true, false, 10000, waker.value().get());
    other.join();
    CHECK(waited.woken);
    CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(5));
    // Budik zustava nastaveny do reset().
    CHECK(waker.value()->wait(0));
    waker.value()->reset();
    CHECK_FALSE(waker.value()->wait(0));

    // accept() s budikem: probuzeni = Cancelled.
    waker.value()->wake();
    Result<TcpSocket> first = listener.value().accept(1000);   // spojeni z connect() vyse
    REQUIRE(first.ok());
    const Result<TcpSocket> none = listener.value().accept(10000, waker.value().get());
    REQUIRE_FALSE(none.ok());
    CHECK(none.error().code == ErrorCode::Cancelled);
    waker.value()->reset();
    CHECK(listener.value().accept(20).error().code == ErrorCode::Timeout);
}

TEST_CASE("net: par spojenych soketu prenasi bajty obema smery; release() preda popisovac") {
    Result<std::pair<net::TcpSocket, net::TcpSocket>> made = net::TcpSocket::pair();
    REQUIRE(made.ok());
    net::TcpSocket& left = made.value().first;
    net::TcpSocket& right = made.value().second;
    REQUIRE(left.isOpen());
    REQUIRE(right.isOpen());

    const uint8_t there[] = {1, 2, 3, 4, 5};
    const net::IoResult sent = left.send(there);
    REQUIRE(sent.status == net::IoStatus::Ok);
    CHECK(sent.bytes == sizeof(there));
    REQUIRE(right.wait(true, false, 5000, nullptr).readable);
    uint8_t buffer[16] = {};
    const net::IoResult got = right.receive(buffer);
    REQUIRE(got.status == net::IoStatus::Ok);
    CHECK(got.bytes == sizeof(there));
    CHECK(buffer[4] == 5);

    const uint8_t back[] = {9};
    REQUIRE(right.send(back).status == net::IoStatus::Ok);
    REQUIRE(left.wait(true, false, 5000, nullptr).readable);
    CHECK(left.receive(buffer).bytes == 1);
    CHECK(buffer[0] == 9);
    // Bez dat se cteni hned vrati (oba konce jsou neblokujici).
    CHECK(left.receive(buffer).status == net::IoStatus::WouldBlock);

    // Zavreni jednoho konce pozna druhy jako konec proudu.
    right.close();
    REQUIRE(left.wait(true, false, 5000, nullptr).readable);
    CHECK(left.receive(buffer).status != net::IoStatus::Ok);

    // release(): soket se vzda popisovace a uz ho nezavre.
    const net::SocketHandle handle = left.release();
    CHECK(handle != net::kNoSocket);
    CHECK_FALSE(left.isOpen());
    CHECK(left.release() == net::kNoSocket);
    net::TcpSocket empty;
    CHECK(empty.release() == net::kNoSocket);
}

TEST_CASE("net: rychla cesta ciselneho IP literalu (IPv4 i IPv6) a preklad jmena localhost") {
    // IPv4 literal: AI_NUMERICHOST bez vlakna a bez DNS.
    Result<TcpListener> v4 = TcpListener::listen("127.0.0.1", 0);
    REQUIRE(v4.ok());
    const auto started = std::chrono::steady_clock::now();
    Result<TcpSocket> c4 = TcpSocket::connect("127.0.0.1", v4.value().port(), ConnectOptions{});
    REQUIRE(c4.ok());
    CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(2));
    CHECK(c4.value().peerAddress() == "127.0.0.1:" + std::to_string(v4.value().port()));
    REQUIRE(v4.value().accept(2000).ok());

    // Hostname "localhost": projde asynchronni cestou prekladu jmena.
    Result<TcpSocket> by_name = TcpSocket::connect("localhost", v4.value().port(), ConnectOptions{});
    REQUIRE(by_name.ok());
    REQUIRE(v4.value().accept(2000).ok());

    // IPv6 literal "::1", pokud ma system IPv6 smycku.
    Result<TcpListener> v6 = TcpListener::listen("::1", 0);
    if (v6.ok()) {
        Result<TcpSocket> c6 = TcpSocket::connect("::1", v6.value().port(), ConnectOptions{});
        REQUIRE(c6.ok());
        CHECK(c6.value().peerAddress() == "[::1]:" + std::to_string(v6.value().port()));
        REQUIRE(v6.value().accept(2000).ok());
    }
}

TEST_CASE("net: preklad neexistujiciho jmena respektuje casovou mez a budik zruseni") {
    // Predem probuzeny budik zrusi spojeni (i pred DNS) okamzite.
    Result<std::unique_ptr<Waker>> waker = Waker::create();
    REQUIRE(waker.ok());
    waker.value()->wake();
    {
        ConnectOptions opts;
        opts.timeout_ms = 5000;
        const auto started = std::chrono::steady_clock::now();
        const Result<TcpSocket> cancelled_ip = TcpSocket::connect("127.0.0.1", 1, opts, waker.value().get());
        REQUIRE_FALSE(cancelled_ip.ok());
        CHECK(cancelled_ip.error().code == ErrorCode::Cancelled);
        CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(2));

        const Result<TcpSocket> cancelled_dns =
            TcpSocket::connect("nonexistent.ithaca.invalid", 443, opts, waker.value().get());
        REQUIRE_FALSE(cancelled_dns.ok());
        CHECK(cancelled_dns.error().code == ErrorCode::Cancelled);
        CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(2));
    }

    // Ohranicena casova mez na neexistujici .invalid domenu: skonci do 2 s chybou NotFound nebo Timeout.
    {
        ConnectOptions opts;
        opts.timeout_ms = 300;
        const auto started = std::chrono::steady_clock::now();
        const Result<TcpSocket> failed = TcpSocket::connect("nonexistent.ithaca.invalid", 443, opts);
        const auto elapsed = std::chrono::steady_clock::now() - started;
        REQUIRE_FALSE(failed.ok());
        CHECK((failed.error().code == ErrorCode::NotFound || failed.error().code == ErrorCode::Timeout));
        CHECK(elapsed < std::chrono::seconds(2));
    }
}
