// @component ap_connection-tests
// @purpose   Sitovy test ridiciho spojeni a relace: ControlConnection proti ControlServer knihovny za testovacim serverem TLS + WebSocket, vypadek a nove spojeni, konec bez opakovani, relace dvou zarizeni pres hloupou datovou nohu, kody 4001 a 4002, propustnost relace nad primou linkou UDP.
// @depends   ap_control, ap_transport, ap_connection, net
//
// "Relay" testu ma dve casti: testovaci server v Pythonu (TLS, WebSocket, trubka a datova noha -
// bajty jen preposila) a BackendRelay v tomto souboru, ktery se k trubce pripoji z druhe strany a
// drzi za ni automat ControlServer. Zarizeni tak mluvi skutecnym WebSocketem pres TLS s automatem
// knihovny, jako by to byl relay.
#include <doctest.h>

#include "../support/ap_test_util.h"
#include "../../io/io_test_dir.h"
#include "network_test_util.h"

#include <ithaca/ap/connection/control_connection.h>
#include <ithaca/ap/device/device.h>
#include <ithaca/ap/connection/session_connection.h>
#include <ithaca/ap/control/control_server.h>
#include <ithaca/ap/transport/link_runner.h>
#include <ithaca/ap/transport/udp_link.h>
#include <ithaca/net/punch.h>
#include <ithaca/ap/transport/websocket_link.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <type_traits>
#include <variant>
#include <vector>

using namespace network_test;
using ap_test::hexArray;
using ap_test::hexBytes;
using connection::ControlConnection;
using connection::ControlConnectionEvent;
using connection::SessionConnection;
using connection::SessionConnectionEvent;

namespace {

// ---- Relay testu: ControlServer za trubkou testovaciho serveru ----------------------------------------

class BackendRelay {
public:
    explicit BackendRelay(const io::Json& world) : world_(world) {
        service_private_key_ = hexBytes(world.at("service_private_key"));
        thread_ = std::thread([this] { run(); });
    }
    ~BackendRelay() {
        stop_ = true;
        thread_.join();
    }

    // Pripravi jedno misto pro spojeni zarizeni: otevre druhou stranu trubky a ceka na ni.
    void addSlot() {
        std::string failure;
        call([&] {
            transport::LinkOpenResult opened = transport::openWebSocketLink(server(), "/backend/control", testOptions());
            if (opened.link == nullptr) {
                failure = errorText(opened.error);
                return;
            }
            control::ControlServer::Config config;
            config.service_private_key = service_private_key_;
            config.node = world_.at("node").get<std::string>();
            config.client_address = "127.0.0.1";
            auto created = control::ControlServer::create(config, transport::systemNowMs());
            if (!created.ok()) {
                failure = errorText(created.error());
                return;
            }
            auto slot = std::make_unique<Slot>();
            slot->link = std::move(opened.link);
            slot->server = created.take();
            slots_.push_back(std::move(slot));
        });
        REQUIRE_MESSAGE(failure.empty(), failure);
    }
    // Vypadek site: spojeni zaniknou bez zaviraciho ramce.
    void dropAll() {
        call([this] { slots_.clear(); });
    }
    // Relay posle vsem spojenim `bye` s danym duvodem.
    void byeAll(control::ByeReason reason) {
        call([this, reason] {
            for (auto& slot : slots_) slot->server->close(reason);
        });
    }
    size_t online() {
        size_t count = 0;
        call([&] {
            for (auto& slot : slots_) count += slot->online ? 1 : 0;
        });
        return count;
    }
    // Chyby vlakna relay (doctest se smi volat jen z vlakna testu).
    std::vector<std::string> failures() {
        std::lock_guard<std::mutex> lock(mutex_);
        return failures_;
    }

private:
    struct Slot {
        std::unique_ptr<transport::Link>        link;
        std::unique_ptr<control::ControlServer> server;
        bool                                    online = false;
        bool                                    closing = false;
    };

    // Spusti ulohu na vlaknu relay a pocka na ni.
    void call(const std::function<void()>& task) {
        std::promise<void> done;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            tasks_.push_back([&] {
                task();
                done.set_value();
            });
        }
        done.get_future().get();
    }

    void fail(std::string text) {
        std::lock_guard<std::mutex> lock(mutex_);
        failures_.push_back(std::move(text));
    }

    void run() {
        while (!stop_) {
            std::vector<std::function<void()>> tasks;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                tasks.swap(tasks_);
            }
            for (auto& task : tasks) task();
            bool busy = false;
            for (size_t index = 0; index < slots_.size();) {
                Slot& slot = *slots_[index];
                const uint64_t now = transport::systemNowMs();
                const transport::LinkEvent event = slot.link->poll(0);
                if (event.kind == transport::LinkEvent::Kind::Closed) {
                    slots_.erase(slots_.begin() + static_cast<std::ptrdiff_t>(index));
                    continue;
                }
                if (event.kind == transport::LinkEvent::Kind::Message) {
                    busy = true;
                    (void)slot.server->receive(event.message, now);
                }
                slot.server->tick(now);
                for (control::ServerCommand& command : slot.server->takeCommands()) handle(slot, command, now);
                ++index;
            }
            // Vystup az po vsech prikazech (oznameni jinym spojenim).
            for (auto& slot : slots_) {
                const std::vector<uint8_t> output = slot->server->takeOutput();
                if (!output.empty()) {
                    busy = true;
                    (void)slot->link->send(output);
                }
                if (slot->server->isClosed() && !slot->closing) {
                    slot->closing = true;
                    slot->link->close(transport::kCloseNormal);
                }
            }
            if (!busy) std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        slots_.clear();
    }

    void handle(Slot& slot, const control::ServerCommand& command, uint64_t now) {
        control::CommandResult result;
        if (std::holds_alternative<control::LookupDevice>(command.body)) {
            // Ucet sveta vektoru: zna zarizeni ze seznamu signed_list_2 (pc a mac).
            const control::DeviceId device_id = slot.server->deviceId();
            for (const char* name : {"pc", "mac"}) {
                if (hexArray<32>(world_.at("devices").at(name).at("device_id")) == device_id) {
                    result.account = control::ServerAccount{world_.at("user_id").get<std::string>(),
                                                            hexArray<65>(world_.at("user_public_key")),
                                                            hexBytes(world_.at("signed_list_2"))};
                }
            }
        } else if (std::holds_alternative<control::SessionReady>(command.body)) {
            slot.online = true;
        } else if (std::holds_alternative<control::StartRegistration>(command.body)) {
            result.id = hexArray<16>(world_.at("registration_id"));
            result.registration_code = world_.at("registration_code").get<std::string>();
            result.expires_at = now / 1000 + 1800;
        } else if (const auto* open = std::get_if<control::OpenSession>(&command.body)) {
            Slot* target = nullptr;
            for (auto& other : slots_) {
                if (other->online && other->server->deviceId() == open->target_device_id) target = other.get();
            }
            if (target == nullptr) {
                result.status = control::CommandStatus::PeerOffline;
            } else {
                result.id = hexArray<16>(world_.at("session_id"));
                result.session_token = hexArray<32>(world_.at("caller_token"));
                result.leg_node = world_.at("leg_node").get<std::string>();
                control::IncomingSession incoming;
                incoming.session_id = result.id;
                incoming.from_device_id = slot.server->deviceId();
                incoming.application = open->application;
                incoming.session_token = hexArray<32>(world_.at("target_token"));
                incoming.leg_node = result.leg_node;
                const Status completed = slot.server->complete(command.id, result, now);
                if (!completed.ok()) fail("open_session: " + errorText(completed));
                const Status notified = target->server->notify(incoming);
                if (!notified.ok()) fail("incoming_session: " + errorText(notified));
                return;
            }
        } else if (std::holds_alternative<control::CloseTransport>(command.body)) {
            slot.online = false;
        }
        if (command.awaits_result) {
            const Status completed = slot.server->complete(command.id, result, now);
            if (!completed.ok()) fail(std::string(control::commandName(command.body)) + ": " + errorText(completed));
        }
    }

    const io::Json&                    world_;
    std::vector<uint8_t>               service_private_key_;
    std::vector<std::unique_ptr<Slot>> slots_;      // jen vlakno relay
    std::mutex                         mutex_;      // tasks_, failures_
    std::vector<std::function<void()>> tasks_;
    std::vector<std::string>           failures_;
    std::atomic<bool>                  stop_{false};
    std::thread                        thread_;
};

// ---- Zarizeni ze sveta vektoru ------------------------------------------------------------------------

struct Device {
    std::unique_ptr<crypto::SoftwareDeviceKeys> keys;
    control::DeviceInfo                         info;
    control::DeviceId                           device_id{};
    // Log zarizeni; pisi do nej vlakna spojeni, cte se az po jejich konci (close()).
    ap_test::EventLog                        log;

    bool logged(const std::string& event_name) {
        const std::string needle = "{\"event\":\"" + event_name + "\"";
        return std::any_of(log.events.begin(), log.events.end(),
                           [&](const ap_test::LoggedEvent& event) { return event.message.find(needle) == 0; });
    }
};

struct World {
    io::Json fixture = ap_test::loadFixture("control-flows.json");
    const io::Json& world() const { return fixture.at("world"); }

    std::unique_ptr<Device> device(const std::string& name) const {
        const io::Json& described = world().at("devices").at(name);
        auto device = std::make_unique<Device>();
        device->keys = ap_test::deviceKeys(described);
        const io::Json& info = described.at("device_info");
        device->info.device_name = info.at("device_name").get<std::string>();
        device->info.device_class =
            info.at("device_class").get<std::string>() == "phone" ? control::DeviceClass::Phone : control::DeviceClass::Computer;
        const std::string role = info.at("role").get<std::string>();
        device->info.role = role == "client" ? control::DeviceRole::Client
                                             : (role == "server" ? control::DeviceRole::Server : control::DeviceRole::Both);
        device->info.os_account = info.at("os_account").get<std::string>();
        device->info.os_version = info.at("os_version").get<std::string>();
        device->info.ap_version = info.at("ap_version").get<std::string>();
        device->device_id = hexArray<32>(described.at("device_id"));
        return device;
    }

    // Konfigurace ridiciho spojeni zarizeni; `registered` = drzi ucet se seznamem signed_list_2.
    ControlConnection::Config config(Device& device, bool registered, const char* wrapped_key = "wrapped_for_pc") const {
        ControlConnection::Config config;
        config.relay = server();
        config.transport = testOptions();
        config.client.service_key = hexArray<32>(world().at("service_key"));
        config.client.device_keys = device.keys.get();
        config.client.logger = &device.log.logger;
        config.client.realm = world().at("realm").get<std::string>();
        config.client.device_info = device.info;
        if (registered) {
            control::ClientAccount account;
            account.user_id = world().at("user_id").get<std::string>();
            account.user_public_key = hexArray<65>(world().at("user_public_key"));
            account.signed_device_list = hexBytes(world().at("signed_list_2"));
            account.wrapped_user_key = hexBytes(world().at(wrapped_key));
            config.client.account = std::move(account);
        }
        config.reconnect.first_delay_ms = 100;
        config.reconnect.max_delay_ms = 400;
        return config;
    }
};

// Je `Event` primo jednou z moznosti variantu?
template <typename Event, typename Variant>
struct IsAlternative : std::false_type {};
template <typename Event, typename... Types>
struct IsAlternative<Event, std::variant<Types...>> : std::bool_constant<(std::is_same_v<Event, Types> || ...)> {};

// Vybere z udalosti tu hledaneho typu - primo, nebo zabalenou udalost automatu.
template <typename Event>
const Event* pick(const ControlConnectionEvent& event) {
    if constexpr (IsAlternative<Event, ControlConnectionEvent>::value) {
        return std::get_if<Event>(&event);
    } else {
        const auto* client = std::get_if<control::ClientEvent>(&event);
        return client != nullptr ? std::get_if<Event>(client) : nullptr;
    }
}

// Ceka na udalost daneho typu (udalost spojeni nebo automatu); vse prijate pridava do `seen`.
template <typename Event>
std::optional<Event> waitFor(ControlConnection& connection, std::vector<ControlConnectionEvent>& seen, int timeout_ms = 10000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    size_t checked = 0;
    for (;;) {
        for (; checked < seen.size(); ++checked) {
            if (const Event* wanted = pick<Event>(seen[checked])) return *wanted;
        }
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        std::vector<ControlConnectionEvent> events = connection.waitEvents(static_cast<int>(std::clamp<long long>(left, 0, 200)));
        if (events.empty() && left <= 0) return std::nullopt;
        for (ControlConnectionEvent& event : events) seen.push_back(std::move(event));
    }
}

std::vector<std::string> namesOf(const std::vector<ControlConnectionEvent>& events) {
    std::vector<std::string> names;
    for (const ControlConnectionEvent& event : events) names.emplace_back(connection::controlConnectionEventName(event));
    return names;
}

// Stav relace nasbirany z davek wait().
struct SessionLog {
    std::vector<SessionConnectionEvent> events;
    Bytes                               data;
    bool                                stopped = false;

    template <typename Event>
    const Event* find() const {
        for (const SessionConnectionEvent& event : events) {
            if constexpr (IsAlternative<Event, SessionConnectionEvent>::value) {
                if (const auto* direct = std::get_if<Event>(&event)) return direct;
            } else {
                if (const auto* session = std::get_if<control::SessionEvent>(&event)) {
                    if (const auto* wanted = std::get_if<Event>(session)) return wanted;
                }
            }
        }
        return nullptr;
    }
    std::vector<std::string> names() const {
        std::vector<std::string> out;
        for (const SessionConnectionEvent& event : events) out.emplace_back(connection::sessionConnectionEventName(event));
        return out;
    }
};

// Sbira davky, dokud `done` nerekne dost (nebo nevyprsi cas).
bool collectUntil(SessionConnection& session, SessionLog& log, const std::function<bool()>& done, int timeout_ms = 15000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (!done()) {
        if (std::chrono::steady_clock::now() >= deadline) return false;
        SessionConnection::Batch batch = session.wait(100);
        for (SessionConnectionEvent& event : batch.events) log.events.push_back(std::move(event));
        log.data.insert(log.data.end(), batch.data.begin(), batch.data.end());
        log.stopped = log.stopped || batch.stopped;
    }
    return true;
}

}  // namespace

TEST_CASE("control_connection: handshake, hello a operace pres skutecny WebSocket; radne zavreni") {
    const World world;
    BackendRelay relay(world.world());
    std::unique_ptr<Device> notebook = world.device("notebook");

    relay.addSlot();
    Result<std::unique_ptr<ControlConnection>> opened = ControlConnection::open(world.config(*notebook, false));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    ControlConnection& connection = *opened.value();
    std::vector<ControlConnectionEvent> seen;

    const std::optional<control::HelloCompleted> hello = waitFor<control::HelloCompleted>(connection, seen);
    REQUIRE(hello.has_value());
    CHECK(hello->device_state == control::DeviceState::Unregistered);
    CHECK(relay.online() == 1);

    const std::vector<std::string> names = namesOf(seen);
    REQUIRE(names.size() >= 3);
    CHECK(names[0] == "link_connecting");
    CHECK(names[1] == "link_opened");
    CHECK(names.back() == "hello_completed");
    const auto* link_opened = std::get_if<connection::LinkOpened>(&seen[1]);
    REQUIRE(link_opened != nullptr);
    CHECK(link_opened->attempt == 1);
    CHECK(link_opened->description.find("TLSv1.3") != std::string::npos);

    ControlConnection::State state = connection.state();
    CHECK(state.link == ControlConnection::LinkPhase::Open);
    CHECK(state.client == control::ControlClient::State::Ready);
    CHECK_FALSE(state.registered);
    CHECK(state.device_id == notebook->device_id);

    // Operace automatu: registrace dojde k relay a vrati se udalost s kodem.
    REQUIRE(connection.startRegistration(world.world().at("email").get<std::string>()).ok());
    const std::optional<control::RegistrationCreated> created = waitFor<control::RegistrationCreated>(connection, seen);
    REQUIRE(created.has_value());
    CHECK(created->registration_code == world.world().at("registration_code").get<std::string>());
    // Chyba automatu se vraci volajicimu (neregistrovane zarizeni se spojit nemuze).
    CHECK_FALSE(connection.confirmDeviceAdd("123456").ok());
    CHECK_FALSE(connection.connect(notebook->device_id, "ssh").ok());

    connection.close();
    connection.close();   // opakovane volani nic nedela
    REQUIRE(waitFor<connection::ConnectionStopped>(connection, seen, 0).has_value());
    const std::optional<control::ConnectionClosed> closed = waitFor<control::ConnectionClosed>(connection, seen, 0);
    REQUIRE(closed.has_value());
    CHECK(closed->reason == control::CloseReason::Local);
    state = connection.state();
    CHECK(state.link == ControlConnection::LinkPhase::Stopped);
    CHECK(state.close_reason == control::CloseReason::Local);
    CHECK(connection.startRegistration("a@example.org").code == ErrorCode::Io);
    CHECK(connection.waitEvents(0).empty());
    CHECK(relay.failures().empty());

    // Log transportu podle katalogu.
    CHECK(notebook->logged("control_connecting"));
    CHECK(notebook->logged("control_connected"));
    CHECK(notebook->logged("control_disconnected"));
    CHECK(notebook->logged("hello_completed"));
    CHECK_FALSE(notebook->logged("control_retry_scheduled"));
}

TEST_CASE("control_connection: vypadek site - nove spojeni s rostouci prodlevou a novym handshakem") {
    const World world;
    BackendRelay relay(world.world());
    std::unique_ptr<Device> pc = world.device("pc");

    relay.addSlot();
    Result<std::unique_ptr<ControlConnection>> opened = ControlConnection::open(world.config(*pc, true));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    ControlConnection& connection = *opened.value();
    std::vector<ControlConnectionEvent> seen;
    const std::optional<control::HelloCompleted> first = waitFor<control::HelloCompleted>(connection, seen);
    REQUIRE(first.has_value());
    CHECK(first->device_state == control::DeviceState::Registered);
    CHECK(connection.state().registered);
    CHECK(connection.state().device_list_version == 2);

    // Vypadek: relay zmizi bez zaviraciho ramce.
    relay.dropAll();
    seen.clear();
    const std::optional<connection::LinkDisconnected> lost = waitFor<connection::LinkDisconnected>(connection, seen);
    REQUIRE(lost.has_value());
    CHECK(lost->cause == transport::LinkCloseCause::Network);
    CHECK(lost->reason == control::CloseReason::Network);
    const std::optional<control::ConnectionClosed> closed = waitFor<control::ConnectionClosed>(connection, seen, 0);
    REQUIRE(closed.has_value());
    CHECK(closed->reason == control::CloseReason::Network);
    const std::optional<connection::RetryScheduled> retry = waitFor<connection::RetryScheduled>(connection, seen);
    REQUIRE(retry.has_value());
    CHECK(retry->attempt == 2);
    CHECK(retry->delay_ms >= 80);
    CHECK(retry->delay_ms <= 120);
    // Mezi spojenimi operace selzou hned (nic se neuklada na pozdeji).
    CHECK(connection.sendHello().code == ErrorCode::Io);

    // Relay je zpet: zarizeni se samo spoji a znovu projde handshake a hello.
    relay.addSlot();
    seen.clear();
    const std::optional<control::HelloCompleted> second = waitFor<control::HelloCompleted>(connection, seen);
    REQUIRE(second.has_value());
    CHECK(second->device_state == control::DeviceState::Registered);
    const std::optional<connection::LinkOpened> reopened = waitFor<connection::LinkOpened>(connection, seen, 0);
    REQUIRE(reopened.has_value());
    CHECK(reopened->attempt == 2);
    CHECK(connection.state().link == ControlConnection::LinkPhase::Open);

    // `bye` s duvodem replaced: jine spojeni tehoz zarizeni ma prednost - dal se nezkousi.
    relay.byeAll(control::ByeReason::Replaced);
    seen.clear();
    REQUIRE(waitFor<connection::ConnectionStopped>(connection, seen).has_value());
    const std::optional<control::ConnectionClosed> replaced = waitFor<control::ConnectionClosed>(connection, seen, 0);
    REQUIRE(replaced.has_value());
    CHECK(replaced->reason == control::CloseReason::ByeReplaced);
    CHECK_FALSE(waitFor<connection::RetryScheduled>(connection, seen, 0).has_value());
    CHECK(connection.state().link == ControlConnection::LinkPhase::Stopped);
    CHECK(connection.state().close_reason == control::CloseReason::ByeReplaced);
    connection.close();
    CHECK(relay.failures().empty());

    CHECK(pc->logged("control_retry_scheduled"));
    CHECK(pc->logged("control_disconnected"));
}

TEST_CASE("control_connection: relay neni dostupny - pokusy se opakuji a zavreni je okamzite") {
    const World world;
    std::unique_ptr<Device> pc = world.device("pc");
    ControlConnection::Config config = world.config(*pc, true);
    config.relay = server("refused");
    Result<std::unique_ptr<ControlConnection>> opened = ControlConnection::open(std::move(config));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    ControlConnection& connection = *opened.value();
    std::vector<ControlConnectionEvent> seen;
    const std::optional<connection::LinkConnectFailed> failed = waitFor<connection::LinkConnectFailed>(connection, seen);
    REQUIRE(failed.has_value());
    CHECK(failed->attempt == 1);
    CHECK(failed->failure == transport::ConnectFailure::Tcp);
    CHECK_FALSE(failed->detail.empty());
    const std::optional<connection::RetryScheduled> retry = waitFor<connection::RetryScheduled>(connection, seen);
    REQUIRE(retry.has_value());
    CHECK(retry->attempt == 2);
    CHECK(connection.startRegistration("a@example.org").code == ErrorCode::Io);

    const auto started = std::chrono::steady_clock::now();
    connection.close();
    CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(4));
    CHECK(connection.state().link == ControlConnection::LinkPhase::Stopped);
    CHECK(pc->logged("control_connect_failed"));
}

TEST_CASE("control_connection: spatna konfigurace se vraci hned") {
    const World world;
    std::unique_ptr<Device> pc = world.device("pc");
    ControlConnection::Config no_keys = world.config(*pc, false);
    no_keys.client.device_keys = nullptr;
    CHECK(ControlConnection::open(std::move(no_keys)).error().code == ErrorCode::InvalidArgument);
    ControlConnection::Config no_relay = world.config(*pc, false);
    no_relay.relay.host.clear();
    CHECK(ControlConnection::open(std::move(no_relay)).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("session_connection: relace dvou zarizeni pres datovou nohu - 1 MiB obema smery, radne zavreni") {
    const World world;
    BackendRelay relay(world.world());
    std::unique_ptr<Device> pc = world.device("pc");
    std::unique_ptr<Device> mac = world.device("mac");

    relay.addSlot();
    auto pc_opened = ControlConnection::open(world.config(*pc, true, "wrapped_for_pc"));
    REQUIRE_MESSAGE(pc_opened.ok(), errorText(pc_opened.error()));
    ControlConnection& pc_control = *pc_opened.value();
    std::vector<ControlConnectionEvent> pc_seen;
    REQUIRE(waitFor<control::HelloCompleted>(pc_control, pc_seen).has_value());

    relay.addSlot();
    auto mac_opened = ControlConnection::open(world.config(*mac, true, "wrapped_for_mac"));
    REQUIRE_MESSAGE(mac_opened.ok(), errorText(mac_opened.error()));
    ControlConnection& mac_control = *mac_opened.value();
    std::vector<ControlConnectionEvent> mac_seen;
    REQUIRE(waitFor<control::HelloCompleted>(mac_control, mac_seen).has_value());
    REQUIRE(relay.online() == 2);

    // PC se chce spojit s Macem: relay vyda tokeny, obe strany otevrou svou nohu.
    REQUIRE(pc_control.connect(mac->device_id, "ssh").ok());
    const std::optional<control::ConnectAccepted> accepted = waitFor<control::ConnectAccepted>(pc_control, pc_seen);
    REQUIRE(accepted.has_value());
    const std::optional<control::IncomingSessionReceived> incoming = waitFor<control::IncomingSessionReceived>(mac_control, mac_seen);
    REQUIRE(incoming.has_value());
    CHECK(incoming->from_device_id == pc->device_id);
    CHECK(incoming->application == "ssh");

    auto caller_opened = pc_control.openSession(*accepted);
    REQUIRE_MESSAGE(caller_opened.ok(), errorText(caller_opened.error()));
    auto target_opened = mac_control.openSession(*incoming);
    REQUIRE_MESSAGE(target_opened.ok(), errorText(target_opened.error()));
    SessionConnection& caller = *caller_opened.value();
    SessionConnection& target = *target_opened.value();
    CHECK(caller.state().role == control::SessionRole::Caller);
    CHECK(target.state().role == control::SessionRole::Target);
    CHECK(caller.state().leg_node == world.world().at("leg_node").get<std::string>());
    CHECK(caller.state().peer_device_id == mac->device_id);

    SessionLog caller_log;
    SessionLog target_log;
    REQUIRE(collectUntil(caller, caller_log, [&] { return caller_log.find<control::SessionOpened>() != nullptr; }));
    REQUIRE(collectUntil(target, target_log, [&] { return target_log.find<control::SessionOpened>() != nullptr; }));
    CHECK(caller_log.find<control::SessionOpened>()->peer_device_id == mac->device_id);
    CHECK(target_log.find<control::SessionOpened>()->peer_device_id == pc->device_id);
    CHECK(caller_log.names().front() == "link_connecting");
    CHECK(caller_log.find<connection::LinkOpened>() != nullptr);
    CHECK(caller.state().session == control::DeviceSession::State::Open);

    // 1 MiB kazdym smerem zaroven (odesilani bezi ve vlastnich vlaknech, prijem tady).
    const Bytes to_target = pattern(1u << 20, 1);
    const Bytes to_caller = pattern((1u << 20) + 12345, 2);
    std::atomic<bool> caller_sent{false};
    std::atomic<bool> target_sent{false};
    std::thread caller_writer([&] { caller_sent = caller.send(to_target).ok(); });
    std::thread target_writer([&] { target_sent = target.send(to_caller).ok(); });
    const bool caller_got = collectUntil(caller, caller_log, [&] { return caller_log.data.size() >= to_caller.size(); }, 30000);
    const bool target_got = collectUntil(target, target_log, [&] { return target_log.data.size() >= to_target.size(); }, 30000);
    caller_writer.join();
    target_writer.join();
    CHECK(caller_sent.load());
    CHECK(target_sent.load());
    REQUIRE(caller_got);
    REQUIRE(target_got);
    CHECK(caller_log.data == to_caller);
    CHECK(target_log.data == to_target);
    CHECK(caller.state().bytes_sent == to_target.size());
    CHECK(target.state().bytes_received == to_target.size());

    // Mala zprava po velke (poradi) a radne zavreni volajicim.
    target_log.data.clear();
    REQUIRE(caller.send(bytesOf("last words")).ok());
    REQUIRE(collectUntil(target, target_log, [&] { return target_log.data.size() >= 10; }));
    CHECK(textOf(target_log.data) == "last words");

    caller.close();
    REQUIRE(collectUntil(target, target_log, [&] { return target_log.stopped; }));
    const control::SessionClosed* target_closed = target_log.find<control::SessionClosed>();
    REQUIRE(target_closed != nullptr);
    CHECK(target_closed->clean);
    CHECK(target_closed->reason == control::CloseReason::Peer);
    REQUIRE(collectUntil(caller, caller_log, [&] { return caller_log.stopped; }));
    const control::SessionClosed* caller_closed = caller_log.find<control::SessionClosed>();
    REQUIRE(caller_closed != nullptr);
    CHECK(caller_closed->clean);
    CHECK(caller_closed->reason == control::CloseReason::Local);
    CHECK(caller.send(bytesOf("after close")).code == ErrorCode::Io);
    CHECK(caller.state().stopped);
    CHECK(target_log.names().back() == "connection_stopped");
    target.close();

    // Relace je na ridicim spojeni nezavisla: to celou dobu zilo.
    CHECK(pc_control.state().client == control::ControlClient::State::Ready);
    pc_control.close();
    mac_control.close();
    CHECK(relay.failures().empty());
    CHECK(pc->logged("leg_connecting"));
    CHECK(pc->logged("leg_connected"));
    CHECK(pc->logged("leg_closed"));
    CHECK(mac->logged("leg_connected"));
    CHECK(pc->logged("e2e_handshake_completed"));
}

TEST_CASE("session_connection: relay odmitne token (4001), druha noha neprijde (4002), vadny uzel nohy") {
    const World world;
    BackendRelay relay(world.world());
    std::unique_ptr<Device> pc = world.device("pc");
    relay.addSlot();
    auto opened = ControlConnection::open(world.config(*pc, true));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    ControlConnection& control_connection = *opened.value();
    std::vector<ControlConnectionEvent> seen;
    REQUIRE(waitFor<control::HelloCompleted>(control_connection, seen).has_value());

    control::ConnectAccepted accepted;
    accepted.target_device_id = hexArray<32>(world.world().at("devices").at("mac").at("device_id"));
    accepted.session_id = hexArray<16>(world.world().at("session_id"));
    accepted.session_token = hexArray<32>(world.world().at("caller_token"));

    SUBCASE("token odmitnut: zavreni kodem 4001") {
        accepted.session_token.fill(0xEE);   // token, ktery testovaci server odmita
        accepted.leg_node = "rejected";
        auto session = control_connection.openSession(accepted);
        REQUIRE_MESSAGE(session.ok(), errorText(session.error()));
        SessionLog log;
        REQUIRE(collectUntil(*session.value(), log, [&] { return log.stopped; }));
        const connection::LinkDisconnected* closed = log.find<connection::LinkDisconnected>();
        REQUIRE(closed != nullptr);
        CHECK(closed->code == transport::kCloseTokenInvalid);
        CHECK(closed->reason == control::CloseReason::TokenInvalid);
        const control::SessionFailed* failed = log.find<control::SessionFailed>();
        REQUIRE(failed != nullptr);
        CHECK(failed->transport_reason == control::CloseReason::TokenInvalid);
        CHECK(session.value()->send(bytesOf("x")).code == ErrorCode::Io);
    }
    SUBCASE("druha noha neprijde: zavreni kodem 4002") {
        accepted.leg_node = "lonely";
        auto session = control_connection.openSession(accepted);
        REQUIRE_MESSAGE(session.ok(), errorText(session.error()));
        // Pred overenim protejsku data nejdou.
        CHECK(session.value()->send(bytesOf("too early")).code == ErrorCode::InvalidArgument);
        SessionLog log;
        REQUIRE(collectUntil(*session.value(), log, [&] { return log.stopped; }));
        const connection::LinkDisconnected* closed = log.find<connection::LinkDisconnected>();
        REQUIRE(closed != nullptr);
        CHECK(closed->code == transport::kClosePairTimeout);
        CHECK(closed->reason == control::CloseReason::PairTimeout);
        const control::SessionFailed* failed = log.find<control::SessionFailed>();
        REQUIRE(failed != nullptr);
        CHECK(failed->transport_reason == control::CloseReason::PairTimeout);
    }
    SUBCASE("uzel nohy od relay se overuje driv, nez se pouzije v adrese") {
        for (const char* node : {"", "../control", "a/b", "UPPER", "seventeenletters17"}) {
            CAPTURE(node);
            accepted.leg_node = node;
            CHECK(control_connection.openSession(accepted).error().code == ErrorCode::InvalidArgument);
        }
    }
    SUBCASE("relace se sebou samym se neotevre") {
        accepted.leg_node = "self";
        accepted.target_device_id = pc->device_id;
        CHECK(control_connection.openSession(accepted).error().code == ErrorCode::VerificationFailed);
    }
    control_connection.close();
    CHECK(control_connection.openSession(accepted).error().code == ErrorCode::Io);
    CHECK(relay.failures().empty());
}

// Cela vrstva relace (Noise, ramce, zpetny tlak, vlakno spojeni) nad primou linkou UDP na loopbacku:
// kolik MiB/s dava cely zasobnik bez site, aby se omezeni nehledalo jen v KCP.
TEST_CASE("session_connection: relace nad primou linkou UDP - propustnost 8 MiB obema smery") {
    const World world;
    BackendRelay relay(world.world());
    std::unique_ptr<Device> pc = world.device("pc");
    std::unique_ptr<Device> mac = world.device("mac");

    relay.addSlot();
    auto pc_opened = ControlConnection::open(world.config(*pc, true, "wrapped_for_pc"));
    REQUIRE_MESSAGE(pc_opened.ok(), errorText(pc_opened.error()));
    ControlConnection& pc_control = *pc_opened.value();
    std::vector<ControlConnectionEvent> pc_seen;
    REQUIRE(waitFor<control::HelloCompleted>(pc_control, pc_seen).has_value());
    relay.addSlot();
    auto mac_opened = ControlConnection::open(world.config(*mac, true, "wrapped_for_mac"));
    REQUIRE_MESSAGE(mac_opened.ok(), errorText(mac_opened.error()));
    ControlConnection& mac_control = *mac_opened.value();
    std::vector<ControlConnectionEvent> mac_seen;
    REQUIRE(waitFor<control::HelloCompleted>(mac_control, mac_seen).has_value());

    REQUIRE(pc_control.connect(mac->device_id, "ssh").ok());
    const std::optional<control::ConnectAccepted> accepted = waitFor<control::ConnectAccepted>(pc_control, pc_seen);
    REQUIRE(accepted.has_value());
    const std::optional<control::IncomingSessionReceived> incoming = waitFor<control::IncomingSessionReceived>(mac_control, mac_seen);
    REQUIRE(incoming.has_value());

    // Dve linky UDP na 127.0.0.1; prvni zprava (token nohy pro relay) se zahodi jako v Device.
    auto one = std::make_shared<net::UdpProbe>();
    auto two = std::make_shared<net::UdpProbe>();
    REQUIRE(one->open().ok());
    REQUIRE(two->open().ok());
    const auto make = [](std::shared_ptr<net::UdpProbe> own, uint16_t peer, bool initiator) {
        transport::UdpLinkOptions options;
        options.socket = std::move(own);
        options.candidates = {net::Endpoint{{127, 0, 0, 1}, peer}};
        options.key.fill(7);
        options.initiator = initiator;
        options.drop_first_message = true;
        options.allow_loopback = true;
        auto link = transport::createUdpLink(std::move(options));
        REQUIRE(link.ok());
        return std::shared_ptr<std::unique_ptr<transport::Link>>(
            std::make_shared<std::unique_ptr<transport::Link>>(std::unique_ptr<transport::Link>(link.take())));
    };
    const auto wrap = [](std::shared_ptr<std::unique_ptr<transport::Link>> link) {
        return [link](transport::LinkOpener) -> transport::LinkOpener {
            return [link](net::Waker*) {
                transport::LinkOpenResult result;
                result.link = std::move(*link);
                return result;
            };
        };
    };
    auto caller_opened = pc_control.openSession(*accepted, wrap(make(one, two->localPort(), true)));
    REQUIRE_MESSAGE(caller_opened.ok(), errorText(caller_opened.error()));
    auto target_opened = mac_control.openSession(*incoming, wrap(make(two, one->localPort(), false)));
    REQUIRE_MESSAGE(target_opened.ok(), errorText(target_opened.error()));
    SessionConnection& caller = *caller_opened.value();
    SessionConnection& target = *target_opened.value();
    SessionLog         caller_log;
    SessionLog         target_log;
    REQUIRE(collectUntil(caller, caller_log, [&] { return caller_log.find<control::SessionOpened>() != nullptr; }));
    REQUIRE(collectUntil(target, target_log, [&] { return target_log.find<control::SessionOpened>() != nullptr; }));

    // Jako `connect --size`: volajici posila a zaroven prijima; cil vraci, co dostal.
    constexpr size_t  kTotal = 8u << 20;
    const Bytes       payload = pattern(kTotal, 3);
    std::atomic<bool> stop_echo{false};
    std::thread       echo([&] {
        while (!stop_echo.load()) {
            const SessionConnection::Batch batch = target.wait(50);
            if (!batch.data.empty() && !target.send(batch.data).ok()) break;
            if (batch.stopped) break;
        }
    });
    const auto started = std::chrono::steady_clock::now();
    std::thread writer([&] {
        for (size_t at = 0; at < kTotal; at += 65536) (void)caller.send(control::ByteView(payload.data() + at, std::min<size_t>(65536, kTotal - at)));
    });
    const bool got = collectUntil(caller, caller_log, [&] { return caller_log.data.size() >= kTotal; }, 60000);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    writer.join();
    stop_echo.store(true);
    echo.join();
    REQUIRE(got);
    CHECK(caller_log.data == payload);
    const double rate = static_cast<double>(kTotal) / (1024.0 * 1024.0) / seconds;
    std::printf("session over the direct path (loopback), echo of 8 MiB: %.2f s, %.2f MiB/s in each direction\n", seconds, rate);
    CHECK(rate > 1.0);
    caller.close();
    target.close();
    pc_control.close();
    mac_control.close();
}

TEST_CASE("device: Zero-TOFU primary_service_key_pin mismatch fails with VerificationFailed without TOFU") {
    test_support::TempDir dir("ap-device-zero-tofu");
    World                 world;
    crypto::X25519PublicKey real_key = hexArray<32>(world.world().at("service_key"));
    crypto::X25519PublicKey wrong_key = real_key;
    wrong_key[0] ^= 0xFF;

    device::Device::Options opts;
    opts.directory = dir.str();
    opts.transport = testOptions();
    opts.primary_service_key_pin = wrong_key;
    auto opened = device::Device::open(std::move(opts));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<device::Device> dev = opened.take();

    REQUIRE(dev->setSetting("relay", server().display()).ok());
    // Mismatched primary pin must fail immediately with VerificationFailed and NOT pin anything on disk.
    const Status mismatch = dev->connect();
    CHECK(mismatch.code == ErrorCode::VerificationFailed);
    CHECK_FALSE(dev->status().service_pin.has_value());

    // Setting the exact matching pin allows connect() to pass compat + pin check.
    REQUIRE(dev->setPrimaryServiceKeyPin(real_key).ok());
    const Status matched = dev->connect();
    REQUIRE_MESSAGE(matched.ok(), errorText(matched));
    CHECK(dev->status().service_pin.has_value());
    CHECK(dev->status().service_pin->service_key == real_key);
    dev->disconnect();
}
