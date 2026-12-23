// @component ap_connection-tests
// @purpose   Test ControlConnection::setOwnDeviceName: jmeno zadane, kdyz automat neexistuje (ceka se na dalsi pokus o spojeni), overi format a ucet a ponese ho prvni hello dalsiho spojeni - nad trubkou v pameti.
// @depends   ap_control, ap_transport, ap_connection
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/connection/control_connection.h>
#include <ithaca/ap/control/control_server.h>
#include <ithaca/ap/transport/link_runner.h>
#include <ithaca/ap/transport/memory_link.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <variant>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap;
using ap_test::hexArray;
using ap_test::hexBytes;
using connection::ControlConnection;
using connection::ControlConnectionEvent;

namespace {

using Clock = std::chrono::steady_clock;
constexpr int kLimitMs = 20000;

// Otevreni linky: prvni pokus selze, druhy vyda pripraveny konec trubky (dalsi zase selzou).
// `released` = test uz zadal jmeno; do te doby kazdy pokus selze (automat neexistuje).
transport::LinkOpener laterOpener(std::unique_ptr<transport::Link> link, std::shared_ptr<std::atomic<bool>> released,
                                  std::shared_ptr<std::atomic<int>> attempts) {
    auto shared = std::make_shared<std::unique_ptr<transport::Link>>(std::move(link));
    auto mutex = std::make_shared<std::mutex>();
    return [shared, mutex, released, attempts](net::Waker*) {
        const std::lock_guard<std::mutex> lock(*mutex);
        attempts->fetch_add(1);
        transport::LinkOpenResult result;
        if (released->load() && *shared != nullptr) {
            result.link = std::move(*shared);
        } else {
            result.failure = transport::ConnectFailure::Tcp;
            result.error = makeError(ErrorCode::Io, "the test link is not ready");
        }
        return result;
    };
}

// Otevreni linky: pokusy vydavaji pripravene konce trubek po rade (dalsi selzou).
transport::LinkOpener queueOpener(std::vector<std::unique_ptr<transport::Link>> links) {
    auto shared = std::make_shared<std::vector<std::unique_ptr<transport::Link>>>(std::move(links));
    auto mutex = std::make_shared<std::mutex>();
    return [shared, mutex](net::Waker*) {
        const std::lock_guard<std::mutex> lock(*mutex);
        transport::LinkOpenResult result;
        if (!shared->empty()) {
            result.link = std::move(shared->front());
            shared->erase(shared->begin());
        } else {
            result.failure = transport::ConnectFailure::Tcp;
            result.error = makeError(ErrorCode::Io, "no more test links");
        }
        return result;
    };
}

// Relay v pameti na jednom konci trubky; vede ho vlakno testu.
struct MemoryRelay {
    std::vector<uint8_t>                       service_private_key;
    ap_test::EventLog                          log;
    std::unique_ptr<control::ControlServer>    server;
    std::unique_ptr<transport::Link>           end;

    MemoryRelay(const io::Json& world, std::unique_ptr<transport::Link> link) : end(std::move(link)) {
        service_private_key = hexBytes(world.at("service_private_key"));
        control::ControlServer::Config config;
        config.service_private_key = service_private_key;
        config.logger = &log.logger;
        config.node = "1";
        config.client_address = "127.0.0.1";
        Result<std::unique_ptr<control::ControlServer>> created = control::ControlServer::create(config, transport::systemNowMs());
        REQUIRE(created.ok());
        server = std::move(created.value());
    }
    void step() {
        const transport::LinkEvent event = end->poll(2);
        const uint64_t now = transport::systemNowMs();
        if (event.kind == transport::LinkEvent::Kind::Message) (void)server->receive(event.message, now);
        for (const control::ServerCommand& command : server->takeCommands()) {
            if (command.awaits_result) REQUIRE(server->complete(command.id, control::CommandResult{}, now).ok());
        }
        const std::vector<uint8_t> output = server->takeOutput();
        if (!output.empty()) REQUIRE(end->send(output).ok());
    }
};

// Vede relay, dokud spojeni nehlasi HelloCompleted.
bool helloThrough(ControlConnection& connection, MemoryRelay& relay) {
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
    while (Clock::now() < deadline) {
        relay.step();
        for (const ControlConnectionEvent& got : connection.waitEvents(0)) {
            const auto* client = std::get_if<control::ClientEvent>(&got);
            if (client != nullptr && std::holds_alternative<control::HelloCompleted>(*client)) return true;
        }
    }
    return false;
}

control::DeviceInfo infoOf(const io::Json& world, const char* name) {
    const io::Json& described = world.at("devices").at(name).at("device_info");
    control::DeviceInfo info;
    info.device_name = described.at("device_name").get<std::string>();
    info.os_account = described.at("os_account").get<std::string>();
    info.os_version = described.at("os_version").get<std::string>();
    info.ap_version = described.at("ap_version").get<std::string>();
    return info;
}

bool waitUntil(const std::function<bool()>& done) {
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
    while (!done()) {
        if (Clock::now() >= deadline) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return true;
}

}  // namespace

TEST_CASE("control_connection: own device name set while no client exists goes in the next hello") {
    const io::Json  fixture = ap_test::loadFixture("control-flows.json");
    const io::Json& world = fixture.at("world");
    auto pipe = transport::createMemoryLinkPair();
    std::unique_ptr<transport::Link> relay_end = std::move(pipe.second);
    const std::unique_ptr<crypto::SoftwareDeviceKeys> keys = ap_test::deviceKeys(world.at("devices").at("pc"));

    const std::vector<uint8_t> service_private_key = hexBytes(world.at("service_private_key"));
    control::ControlServer::Config server_config;
    server_config.service_private_key = service_private_key;
    ap_test::EventLog relay_log;
    server_config.logger = &relay_log.logger;
    server_config.node = "1";
    server_config.client_address = "127.0.0.1";
    Result<std::unique_ptr<control::ControlServer>> created = control::ControlServer::create(server_config, transport::systemNowMs());
    REQUIRE(created.ok());
    control::ControlServer& server = *created.value();

    auto released = std::make_shared<std::atomic<bool>>(false);
    auto attempts = std::make_shared<std::atomic<int>>(0);
    ControlConnection::Config config;
    config.relay.host = "relay.example.org";
    config.client.service_key = hexArray<32>(world.at("service_key"));
    config.client.device_keys = keys.get();
    config.client.realm = "ap";
    config.client.device_info = infoOf(world, "pc");
    config.opener = laterOpener(std::move(pipe.first), released, attempts);
    config.reconnect.enabled = true;
    config.reconnect.first_delay_ms = 50;
    config.reconnect.max_delay_ms = 50;
    config.reconnect.jitter = 0.0;
    Result<std::unique_ptr<ControlConnection>> opened = ControlConnection::open(std::move(config));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    ControlConnection& connection = *opened.value();

    // Pokusy selhavaji: automat neexistuje.
    REQUIRE(waitUntil([&] { return attempts->load() >= 1; }));
    CHECK(connection.setOwnDeviceName("").code == ErrorCode::InvalidArgument);
    CHECK(connection.setOwnDeviceName("bad\nname").code == ErrorCode::InvalidArgument);
    REQUIRE(connection.setOwnDeviceName("PC-nove").ok());
    released->store(true);

    // Dalsi pokus otevre trubku; relay vede vlakno testu, dokud nema hello.
    bool hello_done = false;
    const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
    while (!hello_done && Clock::now() < deadline) {
        const transport::LinkEvent event = relay_end->poll(2);
        const uint64_t now = transport::systemNowMs();
        if (event.kind == transport::LinkEvent::Kind::Message) (void)server.receive(event.message, now);
        for (const control::ServerCommand& command : server.takeCommands()) {
            if (command.awaits_result) REQUIRE(server.complete(command.id, control::CommandResult{}, now).ok());
        }
        const std::vector<uint8_t> output = server.takeOutput();
        if (!output.empty()) REQUIRE(relay_end->send(output).ok());
        for (const ControlConnectionEvent& got : connection.waitEvents(0)) {
            const auto* client = std::get_if<control::ClientEvent>(&got);
            if (client != nullptr && std::holds_alternative<control::HelloCompleted>(*client)) hello_done = true;
        }
    }
    REQUIRE(hello_done);
    CHECK(server.deviceInfo().device_name == "PC-nove");
    connection.close();
}

TEST_CASE("control_connection: own device name is refused with an account even while no client exists") {
    const io::Json  fixture = ap_test::loadFixture("control-flows.json");
    const io::Json& world = fixture.at("world");
    const std::unique_ptr<crypto::SoftwareDeviceKeys> keys = ap_test::deviceKeys(world.at("devices").at("pc"));
    auto released = std::make_shared<std::atomic<bool>>(false);
    auto attempts = std::make_shared<std::atomic<int>>(0);
    ControlConnection::Config config;
    config.relay.host = "relay.example.org";
    config.client.service_key = hexArray<32>(world.at("service_key"));
    config.client.device_keys = keys.get();
    config.client.realm = "ap";
    config.client.device_info = infoOf(world, "pc");
    control::ClientAccount account;
    account.user_id = world.at("user_id").get<std::string>();
    account.user_public_key = hexArray<65>(world.at("user_public_key"));
    account.signed_device_list = hexBytes(world.at("signed_list_1"));
    account.wrapped_user_key = hexBytes(world.at("wrapped_for_pc"));
    config.client.account = account;
    config.opener = laterOpener(nullptr, released, attempts);
    config.reconnect.enabled = true;
    config.reconnect.first_delay_ms = 50;
    config.reconnect.max_delay_ms = 50;
    config.reconnect.jitter = 0.0;
    Result<std::unique_ptr<ControlConnection>> opened = ControlConnection::open(std::move(config));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    REQUIRE(waitUntil([&] { return attempts->load() >= 1; }));
    CHECK(opened.value()->setOwnDeviceName("PC-nove").code == ErrorCode::InvalidArgument);
    opened.value()->close();
}

TEST_CASE("control_connection: own device name set after the link closed goes in the hello of the next link") {
    const io::Json  fixture = ap_test::loadFixture("control-flows.json");
    const io::Json& world = fixture.at("world");
    auto first = transport::createMemoryLinkPair();
    auto second = transport::createMemoryLinkPair();
    MemoryRelay relay_a(world, std::move(first.second));
    MemoryRelay relay_b(world, std::move(second.second));
    std::vector<std::unique_ptr<transport::Link>> links;
    links.push_back(std::move(first.first));
    links.push_back(std::move(second.first));
    const std::unique_ptr<crypto::SoftwareDeviceKeys> keys = ap_test::deviceKeys(world.at("devices").at("pc"));

    ControlConnection::Config config;
    config.relay.host = "relay.example.org";
    config.client.service_key = hexArray<32>(world.at("service_key"));
    config.client.device_keys = keys.get();
    config.client.realm = "ap";
    config.client.device_info = infoOf(world, "pc");
    config.opener = queueOpener(std::move(links));
    config.reconnect.enabled = true;
    config.reconnect.first_delay_ms = 300;
    config.reconnect.max_delay_ms = 300;
    config.reconnect.jitter = 0.0;
    Result<std::unique_ptr<ControlConnection>> opened = ControlConnection::open(std::move(config));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    ControlConnection& connection = *opened.value();
    REQUIRE(helloThrough(connection, relay_a));
    const std::string original = relay_a.server->deviceInfo().device_name;

    // Prvni relay zavre linku; jmeno zadane po konci (automat zavreny nebo uz zadny) ponese dalsi linka.
    relay_a.end->close(transport::kCloseNormal);
    REQUIRE(waitUntil([&] {
        for (const ControlConnectionEvent& got : connection.waitEvents(0)) {
            if (std::holds_alternative<connection::LinkDisconnected>(got)) return true;
        }
        return false;
    }));
    REQUIRE(connection.setOwnDeviceName("PC-po-vypadku").ok());
    REQUIRE(helloThrough(connection, relay_b));
    CHECK(original != "PC-po-vypadku");
    CHECK(relay_b.server->deviceInfo().device_name == "PC-po-vypadku");
    connection.close();
}
