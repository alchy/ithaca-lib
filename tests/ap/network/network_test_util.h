// @component apssh_connection-tests
// @purpose   Pomocnici sitovych testu apssh: porty testovaciho serveru z promennych prostredi, duvera v testovaci korenovy certifikat, volby transportu, cekani na zpravu linky.
// @depends   crypto, apssh_transport
//
// Sitove testy bezi pod tests/apssh/transport/run_with_test_server.py, ktery spusti testovaci
// server TLS + WebSocket na 127.0.0.1 a porty preda v promennych APSSH_TEST_PORT_*. Bez nich
// testy SELZOU (nepreskakuji se).
#pragma once

#include <chrono>
#include <doctest.h>

#include <ithaca/apssh/transport/link.h>
#include <ithaca/apssh/transport/relay_address.h>
#include <ithaca/apssh/transport/transport_options.h>
#include <ithaca/crypto/tls.h>

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace network_test {

using namespace ithaca;
using namespace ithaca::apssh;
using Bytes = std::vector<uint8_t>;

inline std::string environment(const char* name) {
    const char* value = std::getenv(name);   // NOLINT(concurrency-mt-unsafe) - test cte prostredi pred startem vlaken
    REQUIRE_MESSAGE(value != nullptr, "missing environment variable " << name
                                          << " - run the test through tests/apssh/transport/run_with_test_server.py");
    return value;
}

// Port testovaciho serveru: "good", "tls12", "wrong_name", "expired", "other_root", "silent", "refused".
inline uint16_t port(const std::string& name) {
    std::string variable = "APSSH_TEST_PORT_";
    for (const char character : name) variable += static_cast<char>(character >= 'a' && character <= 'z' ? character - 32 : character);
    return static_cast<uint16_t>(std::stoi(environment(variable.c_str())));
}

inline transport::RelayAddress server(const std::string& port_name = "good", const std::string& host = "127.0.0.1") {
    transport::RelayAddress address;
    address.host = host;
    address.port = port(port_name);
    return address;
}

inline Bytes readFile(const std::string& name) {
    const std::string path = environment("APSSH_TEST_TLS_DIR") + "/" + name;
    std::ifstream file(path, std::ios::binary);
    REQUIRE_MESSAGE(file.good(), "cannot read " << path);
    return Bytes(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

// Duvera v TESTOVACI korenovy certifikat (tests/fixtures/apssh/tls).
inline crypto::TlsTrust testTrust(const std::string& file = "test-root.pem") {
    Result<crypto::TlsTrust> trust = crypto::TlsTrust::testRoot(readFile(file));
    REQUIRE_MESSAGE(trust.ok(), errorText(trust.error()));
    return trust.take();
}

inline transport::TransportOptions testOptions() {
    transport::TransportOptions options;
    options.trust = testTrust();
    options.connect_timeout_ms = 5000;
    options.open_timeout_ms = 8000;
    return options;
}

inline Bytes bytesOf(std::string_view text) { return Bytes(text.begin(), text.end()); }
inline std::string textOf(const Bytes& bytes) { return std::string(bytes.begin(), bytes.end()); }

// Vzor dat: bajt i = (i * 31 + seed) % 251.
inline Bytes pattern(size_t size, unsigned seed = 0) {
    Bytes data(size);
    for (size_t index = 0; index < size; ++index) data[index] = static_cast<uint8_t>((index * 31 + seed) % 251);
    return data;
}

// Dalsi udalost linky krome probuzeni; None = do `timeout_ms` nic neprislo.
// Ceka na zpravu nebo konec linky. poll() se smi vratit s None i pred uplynutim casu (kdyz se
// behem cekani vyprazdni fronta k odeslani - zpetny tlak), proto se ceka do vlastni meze.
inline transport::LinkEvent nextEvent(transport::Link& link, int timeout_ms = 8000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    for (;;) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        transport::LinkEvent event = link.poll(left > 0 ? static_cast<int>(left) : 0);
        if (event.kind == transport::LinkEvent::Kind::Message || event.kind == transport::LinkEvent::Kind::Closed) return event;
        if (left <= 0) return transport::LinkEvent{};
    }
}

}  // namespace network_test
