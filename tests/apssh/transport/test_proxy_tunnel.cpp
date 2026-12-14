// @component apssh_transport-tests
// @purpose   CONNECT proti zkusebni proxy v procesu: tunel, Basic, odmitnuti, prvni kolo NTLM, vadne a mlcici odpovedi.
// @depends   net, core
// @thread    test
#include "../../../src/apssh/transport/proxy_tunnel.h"

#include <ithaca/core/result.h>
#include <ithaca/net/socket.h>
#include <ithaca/net/system_proxy.h>

#include <doctest.h>

#include <array>
#include <thread>
#include <vector>

namespace transport = ithaca::apssh::transport;
namespace net = ithaca::net;
using ithaca::ErrorCode;

namespace {

// Zadost az po prazdny radek; "" = spojeni skoncilo.
std::string readRequest(net::TcpSocket& socket) {
    std::string               text;
    std::array<uint8_t, 4096> chunk{};
    for (int i = 0; i < 200 && text.find("\r\n\r\n") == std::string::npos; ++i) {
        const net::IoResult got = socket.receive(chunk);
        if (got.status == net::IoStatus::Ok) text.append(reinterpret_cast<const char*>(chunk.data()), got.bytes);
        else if (got.status == net::IoStatus::WouldBlock) (void)socket.wait(true, false, 50, nullptr);
        else break;
    }
    return text;
}

void reply(net::TcpSocket& socket, const std::string& text) {
    (void)socket.send({reinterpret_cast<const uint8_t*>(text.data()), text.size()});
}

// Proxy, ktera postupne prijima spojeni a na zadosti odpovida odpovedmi v poradi. Odpoved zacinajici
// "!" po sobe spojeni zavre.
struct FakeProxy {
    net::TcpListener         listener;
    std::vector<std::string> requests;
    std::thread              thread;

    explicit FakeProxy(std::vector<std::string> answers) {
        auto opened = net::TcpListener::listen("127.0.0.1", 0);
        REQUIRE(opened.ok());
        listener = std::move(opened.value());
        thread = std::thread([this, answers = std::move(answers)] {
            size_t next = 0;
            while (next < answers.size()) {
                auto accepted = listener.accept(2000);
                if (!accepted.ok()) return;
                net::TcpSocket socket = accepted.take();
                while (next < answers.size()) {
                    const std::string request = readRequest(socket);
                    if (request.empty()) break;
                    requests.push_back(request);
                    std::string answer = answers[next++];
                    const bool close = !answer.empty() && answer.front() == '!';
                    if (close) answer.erase(0, 1);
                    reply(socket, answer);
                    if (close) break;
                }
                if (next >= answers.size()) (void)readRequest(socket);   // drz, dokud klient nezavre
            }
        });
    }
    ~FakeProxy() {
        if (thread.joinable()) thread.join();
    }
};

net::ProxyStep step(uint16_t port, const std::string& user = "", net::ProxySource source = net::ProxySource::Setting) {
    return net::ProxyStep{false, "127.0.0.1", port, user, source};
}

ithaca::Result<net::TcpSocket> open(const net::ProxyStep& proxy, const std::string& password = "", int timeout_ms = 5000,
                                    net::Waker* cancel = nullptr) {
    bool reached = false;
    const transport::TunnelTarget target{"relay.example.org", 443, "apssh/test", password};
    return transport::openProxyTunnel(proxy, target, std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms), 2000,
                                      cancel, reached);
}

const char* kOk = "HTTP/1.1 200 Connection established\r\n\r\n";

}  // namespace

TEST_CASE("an open proxy gives a tunnel") {
    FakeProxy proxy({"HTTP/1.0 200 OK\r\nX-Note: 1\r\n\r\n"});
    {
        const auto tunnel = open(step(proxy.listener.port()));
        REQUIRE(tunnel.ok());
    }
    proxy.thread.join();
    REQUIRE(proxy.requests.size() == 1);
    CHECK(proxy.requests[0].rfind("CONNECT relay.example.org:443 HTTP/1.1\r\n", 0) == 0);
    CHECK(proxy.requests[0].find("Proxy-Authorization") == std::string::npos);
}

TEST_CASE("Basic: the body of 407 is skipped and the same connection is used") {
    FakeProxy proxy({"HTTP/1.1 407 Auth\r\nProxy-Authenticate: Negotiate\r\nProxy-Authenticate: Basic realm=\"x\"\r\nContent-Length: 5\r\n\r\nhello", kOk});
    {
        const auto tunnel = open(step(proxy.listener.port(), "jan"), "tajne");
        REQUIRE(tunnel.ok());
    }
    proxy.thread.join();
    REQUIRE(proxy.requests.size() == 2);
    CHECK(proxy.requests[0].find("Proxy-Authorization") == std::string::npos);      // udaje jen po 407
    CHECK(proxy.requests[1].find("Proxy-Authorization: Basic amFuOnRham5l\r\n") != std::string::npos);
}

TEST_CASE("several challenges in one header and a chunked 407 with trailers") {
    FakeProxy proxy({"HTTP/1.1 407 Auth\r\nProxy-Authenticate: Negotiate, Basic realm=\"a, b\"\r\nTransfer-Encoding: chunked\r\n\r\n"
                     "5\r\nhello\r\n0\r\nX-Trailer: 1\r\n\r\n", kOk});
    CHECK(open(step(proxy.listener.port(), "jan"), "tajne").ok());
    proxy.thread.join();
    CHECK(proxy.requests.size() == 2);
}

TEST_CASE("Basic: a 407 body without a length means a new connection") {
    FakeProxy proxy({"!HTTP/1.1 407 Auth\r\nProxy-Authenticate: Basic\r\n\r\n<html>", kOk});
    CHECK(open(step(proxy.listener.port(), "jan"), "tajne").ok());
}

TEST_CASE("Basic: a proxy that closes after 407 gets a new connection") {
    FakeProxy proxy({"!HTTP/1.1 407 Auth\r\nProxy-Authenticate: Basic\r\nConnection: close\r\n\r\n", kOk});
    CHECK(open(step(proxy.listener.port(), "jan"), "tajne").ok());
}

TEST_CASE("a wrong password, a missing password and a refusal are reported without the secret") {
    const std::string challenge = "HTTP/1.1 407 Auth\r\nProxy-Authenticate: Basic\r\nContent-Length: 0\r\n\r\n";
    {
        FakeProxy  proxy({challenge, challenge});
        const auto tunnel = open(step(proxy.listener.port(), "jan"), "tajne");
        REQUIRE_FALSE(tunnel.ok());
        CHECK(tunnel.error().code == ErrorCode::VerificationFailed);
        CHECK(tunnel.error().message.find("tajne") == std::string::npos);
    }
    {
        FakeProxy  proxy({challenge});
        const auto tunnel = open(step(proxy.listener.port(), "jan"));
        REQUIRE_FALSE(tunnel.ok());
        CHECK(tunnel.error().message.find("password") != std::string::npos);
    }
    {
        FakeProxy  proxy({"HTTP/1.1 403 Forbidden\r\n\r\n"});
        const auto tunnel = open(step(proxy.listener.port()));
        REQUIRE_FALSE(tunnel.ok());
        CHECK(tunnel.error().message.find("403") != std::string::npos);
    }
}

TEST_CASE("the Windows account is not offered to a proxy from the environment or WPAD") {
    const std::string challenge = "HTTP/1.1 407 Auth\r\nProxy-Authenticate: NTLM\r\nContent-Length: 0\r\n\r\n";
    for (const net::ProxySource source : {net::ProxySource::Environment, net::ProxySource::Wpad}) {
        FakeProxy  proxy({challenge});
        const auto tunnel = open(step(proxy.listener.port(), "", source));
        REQUIRE_FALSE(tunnel.ok());
        CHECK(tunnel.error().code == ErrorCode::VerificationFailed);
        proxy.thread.join();
        CHECK(proxy.requests.size() == 1);
    }
}

#if defined(_WIN32)
TEST_CASE("NTLM starts with the Windows account for a proxy from the settings") {
    FakeProxy proxy({"HTTP/1.1 407 Auth\r\nProxy-Authenticate: NTLM\r\nContent-Length: 0\r\n\r\n", "HTTP/1.1 403 No\r\n\r\n"});
    CHECK_FALSE(open(step(proxy.listener.port())).ok());
    proxy.thread.join();
    REQUIRE(proxy.requests.size() == 2);
    CHECK(proxy.requests[1].find("Proxy-Authorization: NTLM TlRMTVNTUAAB") != std::string::npos);   // NTLMSSP, zprava 1
}
#endif

TEST_CASE("bad and silent answers end in an error") {
    const std::vector<std::string> answers = {"SSH-2.0-nonsense\r\n\r\n", "HTTP/1.1 200 OK\r\n\r\nextra",
                                              "HTTP/1.1 200 OK\r\nX: " + std::string(20000, 'a') + "\r\n\r\n"};
    for (const std::string& answer : answers) {
        FakeProxy  proxy({answer});
        const auto tunnel = open(step(proxy.listener.port()));
        REQUIRE_FALSE(tunnel.ok());
        CHECK(tunnel.error().code == ErrorCode::Format);
    }
    {
        FakeProxy  proxy({""});
        const auto tunnel = open(step(proxy.listener.port()), "", 300);
        REQUIRE_FALSE(tunnel.ok());
        CHECK(tunnel.error().code == ErrorCode::Timeout);
    }
    {
        FakeProxy proxy({""});
        auto      waker = net::Waker::create();
        REQUIRE(waker.ok());
        waker.value()->wake();
        const auto tunnel = open(step(proxy.listener.port()), "", 5000, waker.value().get());
        REQUIRE_FALSE(tunnel.ok());
        CHECK(tunnel.error().code == ErrorCode::Cancelled);
    }
}
