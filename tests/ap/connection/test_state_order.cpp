// @component apssh_connection-tests
// @purpose   Test zaruky "stav drive nez udalost": po precteni udalosti ControlConnection i SessionConnection uz state() nese zmenu, kterou udalost hlasi - nad trubkou v pameti, protistranu krok po kroku vede vlakno testu.
// @depends   apssh_control, apssh_transport, apssh_connection
//
// Bez site a bez cekani na cas: jedinou zmenu stavu spojeni vzdy vyvola vlakno testu (posle bajty,
// zavre trubku) a pak ceka na udalost s vlastni mezi. Mezi udalosti a dotazem na stav se tedy nic
// dalsiho nedeje; stav cteny PO udalosti ji musi odpovidat.
#include <doctest.h>

#include "../support/apssh_test_util.h"

#include <ithaca/apssh/connection/control_connection.h>
#include <ithaca/apssh/connection/session_connection.h>
#include <ithaca/apssh/control/control_server.h>
#include <ithaca/apssh/transport/link_runner.h>
#include <ithaca/apssh/transport/memory_link.h>

#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <variant>
#include <vector>

using namespace ithaca;
using namespace ithaca::apssh;
using apssh_test::hexArray;
using apssh_test::hexBytes;
using connection::ControlConnection;
using connection::ControlConnectionEvent;
using connection::SessionConnection;

namespace {

using Clock = std::chrono::steady_clock;
constexpr int kLimitMs = 20000;   // vlastni mez cekani na udalost (bezne jednotky milisekund)

// Otevreni linky: prvni pokus vyda pripraveny konec trubky, dalsi selzou.
transport::LinkOpener onceOpener(std::unique_ptr<transport::Link> link) {
    auto shared = std::make_shared<std::unique_ptr<transport::Link>>(std::move(link));
    auto mutex = std::make_shared<std::mutex>();
    return [shared, mutex](net::Waker*) {
        const std::lock_guard<std::mutex> lock(*mutex);
        transport::LinkOpenResult result;
        if (*shared != nullptr) {
            result.link = std::move(*shared);
        } else {
            result.failure = transport::ConnectFailure::Tcp;
            result.error = makeError(ErrorCode::Io, "the test link was already used");
        }
        return result;
    };
}

struct World {
    io::Json        fixture = apssh_test::loadFixture("control-flows.json");
    const io::Json& world = fixture.at("world");

    control::DeviceInfo info(const char* name) const {
        const io::Json& described = world.at("devices").at(name).at("device_info");
        control::DeviceInfo info;
        info.device_name = described.at("device_name").get<std::string>();
        info.os_account = described.at("os_account").get<std::string>();
        info.os_version = described.at("os_version").get<std::string>();
        info.apssh_version = described.at("apssh_version").get<std::string>();
        return info;
    }
    control::DeviceId deviceId(const char* name) const { return hexArray<32>(world.at("devices").at(name).at("device_id")); }
};

}  // namespace

TEST_CASE("control_connection: stav cteny po udalosti uz nese jeji zmenu (otevreni, hello, konec linky, zastaveni)") {
    const World world;
    // Vicekrat za sebou: poradi "stav, pak udalost" nesmi zaviset na tom, jak se vlakna potkaji.
    for (int round = 0; round < 10; ++round) {
        CAPTURE(round);
        auto pipe = transport::createMemoryLinkPair();
        std::unique_ptr<transport::Link> relay_end = std::move(pipe.second);
        const std::unique_ptr<crypto::SoftwareDeviceKeys> keys = apssh_test::deviceKeys(world.world.at("devices").at("pc"));

        // Konfigurace relay drzi klic jen jako pohled: vektor musi prezit create().
        const std::vector<uint8_t> service_private_key = hexBytes(world.world.at("service_private_key"));
        control::ControlServer::Config server_config;
        server_config.service_private_key = service_private_key;
        apssh_test::EventLog relay_log;
        server_config.logger = &relay_log.logger;
        server_config.node = "1";
        server_config.client_address = "127.0.0.1";
        Result<std::unique_ptr<control::ControlServer>> created = control::ControlServer::create(server_config, transport::systemNowMs());
        REQUIRE(created.ok());
        control::ControlServer& server = *created.value();

        ControlConnection::Config config;
        config.relay.host = "relay.example.org";
        config.client.service_key = hexArray<32>(world.world.at("service_key"));
        config.client.device_keys = keys.get();
        config.client.realm = "apssh";
        config.client.device_info = world.info("pc");
        config.opener = onceOpener(std::move(pipe.first));
        config.reconnect.enabled = false;
        Result<std::unique_ptr<ControlConnection>> opened = ControlConnection::open(std::move(config));
        REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
        ControlConnection& connection = *opened.value();

        bool relay_open = true;
        // Jeden krok relay: co prislo z trubky, da automatu, vyridi prikazy a odesle vystup.
        const auto relayStep = [&] {
            if (!relay_open) return;
            const transport::LinkEvent event = relay_end->poll(2);
            const uint64_t now = transport::systemNowMs();
            if (event.kind == transport::LinkEvent::Kind::Message) (void)server.receive(event.message, now);
            for (const control::ServerCommand& command : server.takeCommands()) {
                if (command.awaits_result) REQUIRE(server.complete(command.id, control::CommandResult{}, now).ok());
            }
            const std::vector<uint8_t> output = server.takeOutput();
            if (!output.empty()) REQUIRE(relay_end->send(output).ok());
        };
        // Ceka na udalost, kterou `matches` pozna; udalosti bere po jedne v poradi (zbytek davky
        // zustava pro dalsi cekani). Mezitim vede relay.
        std::vector<ControlConnectionEvent> queue;
        size_t                              next = 0;
        const auto waitFor = [&](auto matches) {
            const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
            for (;;) {
                while (next < queue.size()) {
                    if (matches(queue[next++])) return true;
                }
                relayStep();
                for (ControlConnectionEvent& event : connection.waitEvents(relay_open ? 0 : 50)) queue.push_back(std::move(event));
                if (next >= queue.size() && Clock::now() >= deadline) {
                    std::string names;
                    for (const ControlConnectionEvent& event : queue) names += std::string(connection::controlConnectionEventName(event)) + " ";
                    for (const apssh_test::LoggedEvent& logged : relay_log.events) names += "\n  relay: " + logged.message;
                    MESSAGE("events so far: " << names << "\n  relay closed: " << server.isClosed());
                    return false;
                }
            }
        };

        // 1) Linka je otevrena.
        REQUIRE(waitFor([](const ControlConnectionEvent& event) { return std::holds_alternative<connection::LinkOpened>(event); }));
        CHECK(connection.state().link == ControlConnection::LinkPhase::Open);
        CHECK(connection.state().attempt == 1);

        // 2) hello je vyrizene.
        REQUIRE(waitFor([](const ControlConnectionEvent& event) {
            const auto* client = std::get_if<control::ClientEvent>(&event);
            return client != nullptr && std::holds_alternative<control::HelloCompleted>(*client);
        }));
        {
            const ControlConnection::State state = connection.state();
            CHECK(state.link == ControlConnection::LinkPhase::Open);
            CHECK(state.client == control::ControlClient::State::Ready);
            CHECK_FALSE(state.registered);
            CHECK(state.device_id == world.deviceId("pc"));
        }

        // 3) Relay zavre trubku: po udalosti o konci linky uz stav otevrenou linku nehlasi.
        relay_end->close(transport::kCloseNormal);
        relay_open = false;
        relay_end.reset();
        control::CloseReason reason = control::CloseReason::None;
        REQUIRE(waitFor([&](const ControlConnectionEvent& event) {
            const auto* closed = std::get_if<connection::LinkDisconnected>(&event);
            if (closed != nullptr) reason = closed->reason;
            return closed != nullptr;
        }));
        {
            const ControlConnection::State state = connection.state();
            CHECK(state.link != ControlConnection::LinkPhase::Open);
            CHECK(state.client == control::ControlClient::State::Closed);
            CHECK(state.close_reason == reason);
            CHECK(reason != control::CloseReason::None);
        }

        // 4) Bez opakovani pokusu spojeni konci: po posledni udalosti je stav Stopped.
        REQUIRE(waitFor([](const ControlConnectionEvent& event) { return std::holds_alternative<connection::ConnectionStopped>(event); }));
        CHECK(connection.state().link == ControlConnection::LinkPhase::Stopped);
        // Operace nad zastavenym spojenim selze hned.
        CHECK(connection.sendHello().code == ErrorCode::Io);
    }
}

TEST_CASE("session_connection: stav cteny po udalosti uz nese jeji zmenu (otevreni relace, zavreni, konec vlakna)") {
    const World world;
    for (int round = 0; round < 5; ++round) {
        CAPTURE(round);
        const std::unique_ptr<crypto::SoftwareDeviceKeys> pc_keys = apssh_test::deviceKeys(world.world.at("devices").at("pc"));
        const std::unique_ptr<crypto::SoftwareDeviceKeys> mac_keys = apssh_test::deviceKeys(world.world.at("devices").at("mac"));
        auto pc_pipe = transport::createMemoryLinkPair();
        auto mac_pipe = transport::createMemoryLinkPair();
        // "Relay" = vlakno testu: z kazde nohy zahodi prvni zpravu (token) a dal preleva bajty.
        std::unique_ptr<transport::Link> far[2] = {std::move(pc_pipe.second), std::move(mac_pipe.second)};
        bool token_seen[2] = {false, false};
        bool far_open = true;

        const auto sessionConfig = [&](control::SessionRole role, crypto::DeviceKeys* keys, const char* peer,
                                       std::unique_ptr<transport::Link> link) {
            SessionConnection::Config config;
            config.relay.host = "relay.example.org";
            config.session.role = role;
            config.session.session_id = hexArray<16>(world.world.at("session_id"));
            config.session.session_token = hexArray<32>(world.world.at(role == control::SessionRole::Caller ? "caller_token" : "target_token"));
            config.session.peer_device_id = world.deviceId(peer);
            config.session.leg_node = "1";
            config.session.device_keys = keys;
            config.session.account.user_public_key = hexArray<65>(world.world.at("user_public_key"));
            config.session.account.user_id = world.world.at("user_id").get<std::string>();
            config.session.account.realm = "apssh";
            config.session.signed_device_list = hexBytes(world.world.at("signed_list_2"));
            config.opener = onceOpener(std::move(link));
            return config;
        };
        Result<std::unique_ptr<SessionConnection>> pc =
            SessionConnection::open(sessionConfig(control::SessionRole::Caller, pc_keys.get(), "mac", std::move(pc_pipe.first)));
        Result<std::unique_ptr<SessionConnection>> mac =
            SessionConnection::open(sessionConfig(control::SessionRole::Target, mac_keys.get(), "pc", std::move(mac_pipe.first)));
        REQUIRE_MESSAGE(pc.ok(), errorText(pc.error()));
        REQUIRE_MESSAGE(mac.ok(), errorText(mac.error()));

        const auto relayStep = [&] {
            if (!far_open) return;
            for (int side = 0; side < 2; ++side) {
                const transport::LinkEvent event = far[side]->poll(1);
                if (event.kind == transport::LinkEvent::Kind::Message) {
                    if (!token_seen[side]) {
                        CHECK(event.message.size() == 32);
                        token_seen[side] = true;
                    } else {
                        REQUIRE(far[1 - side]->send(event.message).ok());
                    }
                } else if (event.kind == transport::LinkEvent::Kind::Closed) {
                    // Konec jedne nohy ukonci i druhou (jako relay).
                    far[1 - side]->close(transport::kCloseNormal);
                    far_open = false;
                    return;
                }
            }
        };
        struct Seen {
            bool opened = false;
            bool closed = false;
            bool stopped = false;
        };
        Seen seen[2];
        SessionConnection* sessions[2] = {pc.value().get(), mac.value().get()};
        // Precte davku jedne strany a hned po kazde udalosti, ktera meni stav, stav overi.
        const auto read = [&](int side) {
            SessionConnection::Batch batch = sessions[side]->wait(far_open ? 0 : 20);
            for (const connection::SessionConnectionEvent& event : batch.events) {
                const auto* session = std::get_if<control::SessionEvent>(&event);
                if (session == nullptr) continue;
                if (std::holds_alternative<control::SessionOpened>(*session)) seen[side].opened = true;
                if (std::holds_alternative<control::SessionClosed>(*session)) seen[side].closed = true;
            }
            seen[side].stopped = seen[side].stopped || batch.stopped;
            const SessionConnection::State state = sessions[side]->state();
            // Zadna z techto zmen se nevraci: stav musi byt aspon tak daleko jako prectene udalosti.
            if (seen[side].opened && !seen[side].closed && !seen[side].stopped) CHECK(state.session == control::DeviceSession::State::Open);
            if (seen[side].closed) CHECK(state.session == control::DeviceSession::State::Closed);
            if (seen[side].stopped) {
                CHECK(state.stopped);
                CHECK(state.session == control::DeviceSession::State::Closed);
            }
        };
        const auto runUntil = [&](auto done) {
            const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(kLimitMs);
            while (!done()) {
                relayStep();
                read(0);
                read(1);
                if (Clock::now() >= deadline) return false;
            }
            return true;
        };

        REQUIRE(runUntil([&] { return seen[0].opened && seen[1].opened; }));
        CHECK(sessions[0]->state().peer_device_id == world.deviceId("mac"));
        // Volajici relaci radne zavre: cil dostane session_closed a obe vlakna skonci.
        sessions[0]->close();
        REQUIRE(runUntil([&] { return seen[1].closed && seen[0].stopped && seen[1].stopped; }));
        CHECK(sessions[0]->send(std::vector<uint8_t>{1}).code != ErrorCode::Ok);
    }
}
