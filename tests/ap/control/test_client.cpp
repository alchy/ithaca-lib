// @component ap_control-tests
// @purpose   Test ControlClient: stavy operaci, navazani na pending po vypadku, odmitnuti vadnych zadosti a zprav, keepalive a konce spojeni.
// @depends   ap_identity, crypto, ap_secure
#include <doctest.h>

#include "control_test_relay.h"

#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/relay_channel.h>
#include <ithaca/ap/secure/secret_wrap.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/p256.h>

#include <string>
#include <vector>

using namespace control_test;

namespace {

struct Scenario {
    io::Json  fixture = ap_test::loadFixture("control-flows.json");
    TestRelay relay{fixture};

    Connection& registered(const std::string& name, const char* list, const char* wrapped) {
        // Jmeno spojeni "pc-2" = dalsi spojeni zarizeni "pc".
        const std::string peer = name.substr(0, name.find('-'));
        return relay.open(name, peer, relay.clientAccount(relay.bytes(list), relay.bytes(wrapped)));
    }
    bool logged(const std::string& device, const std::string& part) {
        for (const ap_test::LoggedEvent& event : relay.peer(device).log.events) {
            if (event.message.find(part) != std::string::npos) return true;
        }
        return false;
    }
    bool audited(const std::string& part) {
        for (const ap_test::LoggedEvent& event : relay.log.events) {
            if (event.message.find(part) != std::string::npos) return true;
        }
        return false;
    }
};

// Rucni relay: obal relay z knihovny, ridici zpravy posila test sam.
struct RawRelay {
    io::Json                                    fixture = ap_test::loadFixture("control-flows.json");
    const io::Json&                             world = fixture.at("world");
    ap_test::EventLog                        log;
    std::unique_ptr<crypto::SoftwareDeviceKeys> keys = ap_test::deviceKeys(world.at("devices").at("pc"));
    secure::QueuedRandomSource                  random;
    std::vector<uint8_t>                        service_private_key = hexBytes(world.at("service_private_key"));
    std::unique_ptr<secure::RelayChannelServer> channel;
    std::unique_ptr<ControlClient>              client;
    uint64_t                                    now = 1797120000000;

    explicit RawRelay(bool handshake = true) {
        random.push(hexBytes(world.at("devices").at("pc").at("noise_ephemeral_private_key")));
        ControlClient::Config config;
        config.service_key = hexArray<32>(world.at("service_key"));
        config.device_keys = keys.get();
        config.random = &random;
        config.logger = &log.logger;
        config.realm = "ap";
        config.device_info.device_name = "PC-pracovna";
        config.device_info.os_account = "tomas";
        config.device_info.os_version = "Windows 11 26100";
        config.device_info.ap_version = "1.0.0";
        auto created = ControlClient::create(config, now);
        REQUIRE_MESSAGE(created.ok(), errorText(created.error()));
        client = created.take();
        secure::RelayChannelServer::Config server;
        server.service_private_key = service_private_key;
        channel = secure::RelayChannelServer::create(server, now).take();
        if (handshake) {
            flush();
            flush();
            REQUIRE(client->state() == ControlClient::State::Hello);
        }
    }
    void flush() {
        const std::vector<uint8_t> to_relay = client->takeOutput();
        if (!to_relay.empty()) (void)channel->receive(to_relay, now);
        const std::vector<uint8_t> to_device = channel->takeOutput();
        if (!to_device.empty()) (void)client->receive(to_device, now);
    }
    void send(const Result<std::vector<uint8_t>>& plaintext) {
        REQUIRE(plaintext.ok());
        REQUIRE(channel->sendMessage(plaintext.value()).ok());
        flush();
    }
    std::vector<DecodedMessage> received() {
        flush();
        std::vector<DecodedMessage> messages;
        for (const std::vector<uint8_t>& plaintext : channel->takeMessages()) messages.push_back(decodeMessage(plaintext));
        return messages;
    }
    // Odpovi na hello (request_id 1) stavem unregistered.
    void answerHello() {
        const std::vector<DecodedMessage> messages = received();
        REQUIRE(messages.size() == 1);
        REQUIRE(std::holds_alternative<Hello>(messages[0].request.body));
        send(encodeResult(messages[0].request.request_id, HelloResult{}));
        REQUIRE(client->state() == ControlClient::State::Ready);
        (void)client->takeEvents();
    }
    bool logged(const std::string& part) const {
        for (const ap_test::LoggedEvent& event : log.events) {
            if (event.message.find(part) != std::string::npos) return true;
        }
        return false;
    }
    CloseReason closed() {
        for (const ClientEvent& event : client->takeEvents()) {
            if (const auto* closed = std::get_if<ConnectionClosed>(&event)) return closed->reason;
        }
        return CloseReason::None;
    }
};

}  // namespace

TEST_CASE("ap_control client: operations need the right state") {
    Scenario s;
    SUBCASE("before hello completes") {
        Connection& pc = s.relay.open("pc", "pc", std::nullopt, false);
        CHECK(pc.client->state() == ControlClient::State::Handshake);
        CHECK(pc.client->startRegistration("tomas@firma.cz", s.relay.now_ms).code == ErrorCode::InvalidArgument);
        CHECK_FALSE(pc.client->sendHello(s.relay.now_ms).ok());
        CHECK(pc.client->nextWakeMs() > s.relay.now_ms);
    }
    SUBCASE("unregistered device") {
        Connection& pc = s.relay.open("pc", "pc");
        CHECK_FALSE(pc.client->connect(s.relay.peer("mac").device_id, "apssh", s.relay.now_ms).ok());
        CHECK_FALSE(pc.client->approveDeviceAdd(s.relay.id16("pairing_id"), s.relay.now_ms).ok());
        CHECK_FALSE(pc.client->rejectDeviceAdd(s.relay.id16("pairing_id"), s.relay.now_ms).ok());
        CHECK_FALSE(pc.client->confirmRegistration("492817", s.relay.now_ms).ok());
        CHECK_FALSE(pc.client->cancelRegistration(s.relay.now_ms).ok());
        CHECK_FALSE(pc.client->confirmDeviceAdd("305561", s.relay.now_ms).ok());
        CHECK_FALSE(pc.client->confirmPairingCode(s.relay.now_ms).ok());
        CHECK_FALSE(pc.client->discardDeviceAdd().ok());
        CHECK_FALSE(pc.client->startRegistration("tomas", s.relay.now_ms).ok());
        CHECK(pc.client->deviceList() == nullptr);
        s.relay.pump();
        CHECK(pc.wire.size() == 2);   // jen hello a odpoved
    }
    SUBCASE("registered device") {
        s.relay.addAccount(s.relay.bytes("signed_list_1"));
        Connection& pc = s.registered("pc", "signed_list_1", "wrapped_for_pc");
        CHECK_FALSE(pc.client->startRegistration("tomas@firma.cz", s.relay.now_ms).ok());
        CHECK_FALSE(pc.client->startDeviceAdd("tomas@firma.cz", s.relay.now_ms).ok());
        CHECK_FALSE(pc.client->approveDeviceAdd(s.relay.id16("pairing_id"), s.relay.now_ms).ok());
        CHECK(pc.client->userId() == s.relay.text("user_id"));
        REQUIRE(pc.client->deviceList() != nullptr);
        CHECK(pc.client->deviceList()->list().version == 1);
    }
}

TEST_CASE("ap_control client: configuration is checked") {
    Scenario s;
    Peer& pc = s.relay.peer("pc");
    ControlClient::Config config;
    config.service_key = hexArray<32>(s.relay.world.at("service_key"));
    config.device_keys = pc.keys.get();
    config.realm = "ap";
    config.device_info = pc.info;
    CHECK(ControlClient::create(config, 0).ok());
    SUBCASE("no identity") {
        config.device_keys = nullptr;
        CHECK(ControlClient::create(config, 0).error().code == ErrorCode::InvalidArgument);
    }
    SUBCASE("realm") {
        config.realm = "Ap";
        CHECK_FALSE(ControlClient::create(config, 0).ok());
    }
    SUBCASE("device_info") {
        config.device_info.ap_version = "1.0";
        CHECK_FALSE(ControlClient::create(config, 0).ok());
    }
    SUBCASE("held list of another account") {
        ClientAccount account = s.relay.clientAccount(s.relay.bytes("signed_list_1"), s.relay.bytes("wrapped_for_pc"));
        account.user_id = "u_00000000000000000000000000000000";
        config.account = account;
        CHECK_FALSE(ControlClient::create(config, 0).ok());
    }
}

TEST_CASE("ap_control client: hello failures") {
    Scenario s;
    SUBCASE("unknown realm") {
        s.relay.client_realm = "jinde";
        Connection& pc = s.relay.open("pc", "pc");
        const OperationFailed* failed = pc.last<OperationFailed>();
        REQUIRE(failed != nullptr);
        CHECK(failed->operation == MessageType::Hello);
        CHECK(failed->error.code == ProtocolError::RealmUnknown);
        CHECK(pc.client->state() == ControlClient::State::Hello);
        CHECK(s.logged("pc", "{\"event\":\"hello_failed\",\"realm\":\"jinde\",\"error_code\":\"realm_unknown\"}"));
        CHECK(s.audited("\"event\":\"hello_rejected\""));
    }
    SUBCASE("no common version") {
        s.relay.client_versions = {7};
        Connection& pc = s.relay.open("pc", "pc");
        REQUIRE(pc.last<OperationFailed>() != nullptr);
        CHECK(pc.last<OperationFailed>()->error.code == ProtocolError::VersionIncompatible);
    }
}

TEST_CASE("ap_control client: lists at hello") {
    Scenario s;
    SUBCASE("the relay holds a newer list") {
        s.relay.addAccount(s.relay.bytes("signed_list_2"));
        Connection& pc = s.registered("pc", "signed_list_1", "wrapped_for_pc");
        REQUIRE(pc.last<DeviceListChanged>() != nullptr);
        CHECK(pc.last<DeviceListChanged>()->version == 2);
        CHECK(ap_test::toHex(pc.last<DeviceListChanged>()->signed_device_list) == s.relay.text("signed_list_2"));
        CHECK(pc.client->deviceList()->list().version == 2);
    }
    SUBCASE("the device holds a newer list: the relay stores it and tells the others") {
        s.relay.addAccount(s.relay.bytes("signed_list_1"));
        Connection& old = s.registered("pc", "signed_list_1", "wrapped_for_pc");
        // MacBook neni v seznamu, ktery relay drzi, ale jeho novejsi seznam plati.
        s.relay.override_next.clear();
        Connection& mac = s.registered("mac", "signed_list_2", "wrapped_for_mac");
        // Relay MacBook podle sveho seznamu nezna: zustava neregistrovany a prisel o registraci.
        REQUIRE(mac.last<HelloCompleted>() != nullptr);
        CHECK(mac.last<HelloCompleted>()->device_state == DeviceState::Unregistered);
        CHECK(mac.last<HelloCompleted>()->registration_lost);
        CHECK(s.logged("mac", "\"event\":\"registration_lost\""));
        CHECK(old.client->deviceList()->list().version == 1);
    }
    SUBCASE("a member with a newer list") {
        s.relay.addAccount(s.relay.bytes("signed_list_1"));
        Connection& pc = s.registered("pc", "signed_list_2", "wrapped_for_pc");
        CHECK(pc.last<HelloCompleted>()->device_state == DeviceState::Registered);
        CHECK(s.relay.account()->list.version == 2);
        CHECK(s.audited("\"event\":\"device_list_stored\""));
        CHECK(pc.client->deviceList()->list().version == 2);
    }
}

TEST_CASE("ap_control client: registration continues after an outage") {
    Scenario s;
    Connection& pc = s.relay.open("pc", "pc");
    REQUIRE(pc.client->startRegistration(s.relay.text("email"), s.relay.now_ms).ok());
    s.relay.pump();
    s.relay.confirmEmail(pc);
    s.relay.drop(pc);
    REQUIRE(pc.last<ConnectionClosed>() != nullptr);
    CHECK(pc.last<ConnectionClosed>()->reason == CloseReason::Network);

    SUBCASE("waiting for the code") {
        Connection& again = s.relay.open("pc-2", "pc");
        const HelloCompleted* hello = again.last<HelloCompleted>();
        REQUIRE(hello != nullptr);
        REQUIRE(hello->pending.has_value());
        CHECK(hello->pending->kind == PendingKind::Registration);
        CHECK(hello->pending->state == PendingState::WaitingCode);
        again.random.push(s.relay.bytes("user_private_scalar"));
        again.random.push(s.relay.bytes("self_wrap_ephemeral_scalar"));
        REQUIRE(again.client->confirmRegistration(s.relay.text("registration_totp"), s.relay.now_ms).ok());
        s.relay.pump();
        REQUIRE(again.last<RegistrationCompleted>() != nullptr);
        CHECK(ap_test::toHex(again.last<RegistrationCompleted>()->signed_device_list) == s.relay.text("signed_list_1"));
    }
    SUBCASE("the code was accepted, the reply got lost: account_init goes by itself") {
        s.relay.setRegistrationState(pc.peer->device_id, PendingState::WaitingAccountInit);
        Connection& again = s.relay.open("pc-2", "pc", std::nullopt, false);
        again.random.push(s.relay.bytes("user_private_scalar"));
        again.random.push(s.relay.bytes("self_wrap_ephemeral_scalar"));
        s.relay.pump();
        REQUIRE(again.last<HelloCompleted>() != nullptr);
        CHECK(again.last<HelloCompleted>()->pending->state == PendingState::WaitingAccountInit);
        REQUIRE(again.last<RegistrationCompleted>() != nullptr);
        CHECK(again.client->isRegistered());
        CHECK(again.server->deviceState() == DeviceState::Registered);
    }
    SUBCASE("a new register replaces the old one") {
        Connection& again = s.relay.open("pc-2", "pc");
        REQUIRE(again.client->startRegistration(s.relay.text("email"), s.relay.now_ms).ok());
        s.relay.pump();
        REQUIRE(again.last<RegistrationCreated>() != nullptr);
        CHECK_FALSE(again.client->confirmRegistration(s.relay.text("registration_totp"), s.relay.now_ms).ok());
    }
}

TEST_CASE("ap_control client: the result of device add waits for the pairing code") {
    Scenario s;
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_1"));
    relay.at(500);
    Connection& pc = s.registered("pc", "signed_list_1", "wrapped_for_pc");
    relay.at(540);
    Connection& mac = relay.open("mac", "mac");
    REQUIRE(mac.client->startDeviceAdd(relay.text("email"), relay.now_ms).ok());
    relay.pump();

    SUBCASE("wrong code from the phone can be repeated") {
        REQUIRE(mac.client->confirmDeviceAdd("000000", relay.now_ms).ok());
        relay.pump();
        REQUIRE(mac.last<OperationFailed>() != nullptr);
        CHECK(mac.last<OperationFailed>()->error.code == ProtocolError::BadCode);
        CHECK(pc.last<DeviceAddRequested>() == nullptr);
        REQUIRE(mac.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        relay.pump();
        CHECK(mac.last<DeviceAddCodeReady>() != nullptr);
        CHECK(pc.last<DeviceAddRequested>() != nullptr);
    }
    SUBCASE("not confirmed: nothing is accepted; discard ends the operation") {
        REQUIRE(mac.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        relay.pump();
        relay.at(600);
        pc.random.push(relay.bytes("wrap_ephemeral_scalar"));
        REQUIRE(pc.client->approveDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
        relay.pump();
        CHECK(mac.last<DeviceAddCompleted>() == nullptr);
        CHECK_FALSE(mac.client->isRegistered());
        CHECK(mac.client->deviceList() == nullptr);
        REQUIRE(mac.client->discardDeviceAdd().ok());
        relay.pump();
        const DeviceAddEnded* ended = mac.last<DeviceAddEnded>();
        REQUIRE(ended != nullptr);
        CHECK(ended->end == DeviceAddEnd::Discarded);
        CHECK(ended->discard_reason == "not_confirmed");
        CHECK(s.logged("mac", "\"event\":\"device_add_discarded\""));
        CHECK_FALSE(mac.client->confirmPairingCode(relay.now_ms).ok());
        CHECK(mac.client->deviceList() == nullptr);
    }
    SUBCASE("a request with a key agreement key the device did not sign is rejected by itself") {
        relay.pending_key_agreement_key = relay.peer("notebook").keys->keyAgreementPublicKey();
        REQUIRE(mac.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        relay.pump();
        CHECK(pc.last<DeviceAddRequested>() == nullptr);
        CHECK(s.logged("pc", "\"reason\":\"key_agreement_signature_invalid\""));
        const DeviceAddEnded* ended = mac.last<DeviceAddEnded>();
        REQUIRE(ended != nullptr);
        CHECK(ended->end == DeviceAddEnd::Rejected);
        CHECK_FALSE(pc.client->approveDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
    }
    SUBCASE("no computer online") {
        relay.drop(pc);
        REQUIRE(mac.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        relay.pump();
        REQUIRE(mac.last<OperationFailed>() != nullptr);
        CHECK(mac.last<OperationFailed>()->error.code == ProtocolError::PeerOffline);
        // Jde to zkusit znovu, az bude pocitac pripojeny.
        Connection& back = s.registered("pc-2", "signed_list_1", "wrapped_for_pc");
        REQUIRE(mac.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        relay.pump();
        CHECK(back.last<DeviceAddRequested>() != nullptr);
    }
    SUBCASE("a decision is sent once") {
        REQUIRE(mac.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        relay.pump();
        REQUIRE(pc.client->rejectDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
        CHECK_FALSE(pc.client->rejectDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
        CHECK_FALSE(pc.client->approveDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
    }
}

TEST_CASE("ap_control client: incoming_session from a contact needs the pinned list and an enabled application") {
    Scenario s;
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_2"));
    // Kontakt: cizi ucet, jehoz jedine zarizeni je "notebook" ze sveta vektoru.
    const crypto::P256KeyPair other_user = crypto::p256GenerateKeyPair().take();
    Peer& notebook = relay.peer("notebook");
    identity::NewDevice entry;
    entry.name = "Notebook";
    entry.signing_key = notebook.keys->signingPublicKey();
    entry.key_agreement_key = notebook.keys->keyAgreementPublicKey();
    entry.key_agreement_signature = secure::signKeyAgreementKey(*notebook.keys).value();
    const auto contact_list = identity::createFirstDeviceList("u_0123456789abcdef0123456789abcdef", "realm", entry, 1797120000,
                                                              other_user.private_key.view());
    REQUIRE(contact_list.ok());
    identity::ContactDirectory directory;
    IncomingSession incoming;
    incoming.session_id = relay.id16("session_id");
    incoming.application = "chat";
    incoming.leg_node = "1";
    incoming.from_device_id = notebook.device_id;

    SUBCASE("without a directory or enabled applications the contact is refused") {
        Connection& mac = s.registered("mac", "signed_list_2", "wrapped_for_mac");
        REQUIRE(directory.pin(other_user.public_key, contact_list.value().signed_device_list).ok());
        REQUIRE(mac.server->notify(incoming).ok());
        relay.pump();
        CHECK(mac.last<IncomingSessionReceived>() == nullptr);
        CHECK(s.logged("mac", "\"reason\":\"not_contact\""));
    }
    SUBCASE("an enabled application from a pinned contact is accepted and carries the contact account") {
        relay.peer("mac").contacts = &directory;
        relay.peer("mac").contact_applications = {"chat"};
        REQUIRE(directory.pin(other_user.public_key, contact_list.value().signed_device_list).ok());
        Connection& mac = s.registered("mac", "signed_list_2", "wrapped_for_mac");
        REQUIRE(mac.server->notify(incoming).ok());
        relay.pump();
        REQUIRE(mac.last<IncomingSessionReceived>() != nullptr);
        CHECK(mac.last<IncomingSessionReceived>()->peer_user_id == "u_0123456789abcdef0123456789abcdef");
        // Jina aplikace, nebo kontakt smazan z registru: odmitnuto.
        mac.events.clear();
        incoming.application = "apssh";
        REQUIRE(mac.server->notify(incoming).ok());
        relay.pump();
        CHECK(mac.last<IncomingSessionReceived>() == nullptr);
        incoming.application = "chat";
        CHECK(directory.remove("u_0123456789abcdef0123456789abcdef"));
        REQUIRE(mac.server->notify(incoming).ok());
        relay.pump();
        CHECK(mac.last<IncomingSessionReceived>() == nullptr);
    }
    SUBCASE("the session config is built only for the contact of an enabled application") {
        relay.peer("pc").contacts = &directory;
        relay.peer("pc").contact_applications = {"chat"};
        REQUIRE(directory.pin(other_user.public_key, contact_list.value().signed_device_list).ok());
        Connection& pc = s.registered("pc", "signed_list_2", "wrapped_for_pc");
        ConnectAccepted accepted;
        accepted.target_device_id = notebook.device_id;
        accepted.session_id = relay.id16("session_id");
        accepted.session_token = {};
        accepted.leg_node = "1";
        accepted.application = "chat";
        CHECK(pc.client->sessionConfig(accepted).ok());
        accepted.application = "apssh";
        CHECK_FALSE(pc.client->sessionConfig(accepted).ok());
        accepted.application = "";
        CHECK_FALSE(pc.client->sessionConfig(accepted).ok());
    }
}

TEST_CASE("ap_control client: incoming_session is checked against the held list") {
    Scenario s;
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_2"));
    IncomingSession incoming;
    incoming.session_id = relay.id16("session_id");
    incoming.application = "apssh";
    incoming.leg_node = "1";
    SUBCASE("from a device outside the list, and from itself") {
        Connection& mac = s.registered("mac", "signed_list_2", "wrapped_for_mac");
        incoming.from_device_id = relay.peer("notebook").device_id;
        REQUIRE(mac.server->notify(incoming).ok());
        relay.pump();
        CHECK(mac.last<IncomingSessionReceived>() == nullptr);
        CHECK(s.logged("mac", "\"reason\":\"not_contact\""));
        incoming.from_device_id = mac.peer->device_id;
        REQUIRE(mac.server->notify(incoming).ok());
        relay.pump();
        CHECK(mac.last<IncomingSessionReceived>() == nullptr);
        CHECK(s.logged("mac", "\"reason\":\"self\""));
        CHECK(mac.client->state() == ControlClient::State::Ready);
    }
    SUBCASE("a device with the role client takes no sessions") {
        relay.peer("mac").info.role = DeviceRole::Client;
        Connection& pc = s.registered("pc", "signed_list_2", "wrapped_for_pc");
        Connection& mac = s.registered("mac", "signed_list_2", "wrapped_for_mac");
        // Relay to odmitne uz pri connect ...
        REQUIRE(pc.client->connect(mac.peer->device_id, "apssh", relay.now_ms).ok());
        relay.pump();
        REQUIRE(pc.last<OperationFailed>() != nullptr);
        CHECK(pc.last<OperationFailed>()->error.code == ProtocolError::NotAllowed);
        // ... a zarizeni samo, kdyby relay zadost presto poslal.
        incoming.from_device_id = pc.peer->device_id;
        REQUIRE(mac.server->notify(incoming).ok());
        relay.pump();
        CHECK(mac.last<IncomingSessionReceived>() == nullptr);
        CHECK(s.logged("mac", "\"reason\":\"role_client\""));
        // Bez volby aplikace zarizeni odmitne i aplikace, ktere relay na klienta pusti (chat, direct).
        for (const char* application : {"chat", "direct"}) {
            CAPTURE(application);
            incoming.application = application;
            REQUIRE(mac.server->notify(incoming).ok());
            relay.pump();
            CHECK(mac.last<IncomingSessionReceived>() == nullptr);
        }
    }
    SUBCASE("a device with the role client takes the applications its application allows") {
        relay.peer("mac").info.role = DeviceRole::Client;
        relay.peer("mac").client_role_applications = {"chat", "direct"};
        Connection& pc = s.registered("pc", "signed_list_2", "wrapped_for_pc");
        Connection& mac = s.registered("mac", "signed_list_2", "wrapped_for_mac");
        incoming.from_device_id = pc.peer->device_id;
        for (const char* application : {"chat", "direct"}) {
            CAPTURE(application);
            incoming.application = application;
            REQUIRE(mac.server->notify(incoming).ok());
            relay.pump();
            REQUIRE(mac.last<IncomingSessionReceived>() != nullptr);
            CHECK(mac.last<IncomingSessionReceived>()->application == application);
        }
        incoming.application = "apssh";
        mac.events.clear();
        REQUIRE(mac.server->notify(incoming).ok());
        relay.pump();
        CHECK(mac.last<IncomingSessionReceived>() == nullptr);
        CHECK(s.logged("mac", "\"reason\":\"role_client\""));
        REQUIRE(pc.client->connect(mac.peer->device_id, "chat", relay.now_ms).ok());
        relay.pump();
        CHECK(mac.last<IncomingSessionReceived>()->application == "chat");
    }
}

TEST_CASE("ap_control client: devices_status") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_2"));
    Connection& pc = s.registered("pc", "signed_list_2", "wrapped_for_pc");
    const io::Json messages = ap_test::loadFixture("messages.json");
    for (const io::Json& example : messages.at("messages")) {
        if (example.at("name").get<std::string>() != "devices_status") continue;
        const DecodedMessage decoded = decodeMessage(hexBytes(example.at("cbor")));
        REQUIRE(decoded.failure == DecodeFailure::None);
        REQUIRE(pc.server->notify(decoded.notification).ok());
    }
    s.relay.pump();
    const DevicesStatusReceived* status = pc.last<DevicesStatusReceived>();
    REQUIRE(status != nullptr);
    REQUIRE(status->devices.size() == 2);
    CHECK(status->devices[0].online);
    CHECK(status->devices[0].recent_addresses.size() == 2);
    CHECK(status->devices[1].device_info.role == DeviceRole::Client);
    CHECK(s.logged("pc", "{\"event\":\"devices_status_received\",\"device_count\":2,\"online_count\":1}"));
}

TEST_CASE("ap_control client: rename and revoke a device of the account") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_2"));
    Connection& pc = s.registered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.registered("mac", "signed_list_2", "wrapped_for_mac");
    const DeviceId pc_id = s.relay.peer("pc").device_id;
    const DeviceId mac_id = s.relay.peer("mac").device_id;
    REQUIRE(pc.client->deviceList() != nullptr);
    const uint32_t version = pc.client->deviceList()->list().version;
    const size_t hellos = pc.count<HelloCompleted>();

    SUBCASE("rename: a new signed version, a new hello, the other device learns it from the relay") {
        REQUIRE(pc.client->renameDevice(mac_id, "Mac-novy", s.relay.now_ms).ok());
        // The list is held at once; one change at a time - the next one waits for the hello on its way.
        CHECK(pc.client->deviceList()->list().version == version + 1);
        CHECK(pc.client->renameDevice(mac_id, "Mac-jeste", s.relay.now_ms).code == ErrorCode::InvalidArgument);
        s.relay.pump();
        REQUIRE(pc.last<DeviceListChanged>() != nullptr);
        CHECK(pc.last<DeviceListChanged>()->version == version + 1);
        CHECK(pc.count<HelloCompleted>() == hellos + 1);
        CHECK(pc.client->isRegistered());
        CHECK(s.relay.account()->signed_list == pc.last<DeviceListChanged>()->signed_device_list);
        REQUIRE(mac.last<DeviceListChanged>() != nullptr);
        CHECK(mac.last<DeviceListChanged>()->version == version + 1);
        bool renamed = false;
        for (const identity::DeviceEntry& entry : mac.client->deviceList()->list().devices) {
            renamed = renamed || (entry.device_id == mac_id && entry.name == "Mac-novy");
        }
        CHECK(renamed);
        CHECK(s.logged("pc", "\"event\":\"device_list_signed\""));

        // Own name: the next hello carries it in device_info.
        REQUIRE(pc.client->renameDevice(pc_id, "PC-novy", s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(pc.server->deviceInfo().device_name == "PC-novy");
        CHECK(pc.client->deviceList()->list().version == version + 2);
    }
    SUBCASE("revoke: the device is gone from the list held by the relay") {
        REQUIRE(pc.client->revokeDevice(mac_id, s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(pc.count<HelloCompleted>() == hellos + 1);
        const identity::DeviceList& list = pc.client->deviceList()->list();
        CHECK(list.version == version + 1);
        REQUIRE(list.devices.size() == 1);
        CHECK(list.devices[0].device_id == pc_id);
        CHECK(s.relay.account()->signed_list == pc.last<DeviceListChanged>()->signed_device_list);
        // The revoked device is no longer a target.
        CHECK(pc.client->connect(mac_id, "aptest", s.relay.now_ms).code == ErrorCode::InvalidArgument);
    }
    SUBCASE("refused: itself, an unknown device, a taken or invalid name") {
        CHECK(pc.client->revokeDevice(pc_id, s.relay.now_ms).code == ErrorCode::InvalidArgument);
        DeviceId unknown{};
        unknown.fill(0x5a);
        CHECK(pc.client->revokeDevice(unknown, s.relay.now_ms).code == ErrorCode::NotFound);
        CHECK(pc.client->renameDevice(unknown, "X", s.relay.now_ms).code == ErrorCode::NotFound);
        CHECK(pc.client->renameDevice(mac_id, s.relay.peer("pc").info.device_name, s.relay.now_ms).code == ErrorCode::InvalidArgument);
        CHECK(pc.client->renameDevice(mac_id, "", s.relay.now_ms).code == ErrorCode::InvalidArgument);
        CHECK(pc.last<DeviceListChanged>() == nullptr);
        CHECK(pc.count<HelloCompleted>() == hellos);
    }
    SUBCASE("refused: a device without an account") {
        Connection& fresh = s.relay.open("phone", "phone");
        CHECK(fresh.client->revokeDevice(mac_id, s.relay.now_ms).code == ErrorCode::InvalidArgument);
        CHECK(fresh.client->renameDevice(mac_id, "X", s.relay.now_ms).code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("ap_control client: ends of the connection") {
    Scenario s;
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_1"));
    Connection& pc = s.registered("pc", "signed_list_1", "wrapped_for_pc");
    SUBCASE("bye revoked") {
        pc.server->close(ByeReason::Revoked);
        relay.pump();
        REQUIRE(pc.last<ConnectionClosed>() != nullptr);
        CHECK(pc.last<ConnectionClosed>()->reason == CloseReason::ByeRevoked);
        CHECK(pc.client->state() == ControlClient::State::Closed);
        CHECK(pc.client->nextWakeMs() == 0);
        CHECK_FALSE(pc.client->connect(relay.peer("mac").device_id, "apssh", relay.now_ms).ok());
        CHECK(s.audited("\"reason\":\"bye_revoked\""));
    }
    SUBCASE("a second connection of the same device replaces the first") {
        Connection& second = s.registered("pc-2", "signed_list_1", "wrapped_for_pc");
        REQUIRE(pc.last<ConnectionClosed>() != nullptr);
        CHECK(pc.last<ConnectionClosed>()->reason == CloseReason::ByeReplaced);
        CHECK(second.client->state() == ControlClient::State::Ready);
    }
    SUBCASE("ping every 25 s keeps both sides alive") {
        for (int step = 1; step <= 8; ++step) {
            relay.now_ms += 25000;
            pc.client->tick(relay.now_ms);
            pc.server->tick(relay.now_ms);
            relay.pump();
        }
        CHECK(pc.client->state() == ControlClient::State::Ready);
        CHECK_FALSE(pc.server->isClosed());
        CHECK(relay.presence_refreshes >= 8);
        CHECK(pc.client->nextWakeMs() == relay.now_ms + 25000);
    }
    SUBCASE("60 s of silence") {
        pc.client->tick(relay.now_ms + 59999);
        (void)pc.client->takeOutput();   // ping, ktery nikam nedojde
        CHECK(pc.client->state() == ControlClient::State::Ready);
        pc.client->tick(relay.now_ms + 60000);
        CHECK(pc.client->state() == ControlClient::State::Closed);
        CHECK(pc.client->closeReason() == CloseReason::KeepaliveTimeout);
    }
}

TEST_CASE("ap_control client: hostile relay") {
    SUBCASE("handshake limit") {
        RawRelay relay(false);
        relay.client->tick(relay.now + 30001);
        CHECK(relay.closed() == CloseReason::HandshakeFailed);
        CHECK(relay.logged("\"event\":\"relay_handshake_failed\""));
    }
    SUBCASE("transport closed during the handshake") {
        RawRelay relay(false);
        relay.client->transportClosed(CloseReason::Network);
        CHECK(relay.closed() == CloseReason::HandshakeFailed);
    }
    SUBCASE("a reply nobody asked for") {
        RawRelay relay;
        relay.answerHello();
        relay.send(encodeResult(99, EmptyResult{}));
        CHECK(relay.closed() == CloseReason::ProtocolViolation);
        CHECK(relay.logged("{\"event\":\"control_message_rejected\",\"reason\":\"unexpected_reply\"}"));
        const std::vector<DecodedMessage> messages = relay.received();
        REQUIRE(messages.size() == 1);
        CHECK(std::get<Bye>(messages[0].notification).reason == ByeReason::Invalid);
    }
    SUBCASE("a result of another shape than the request") {
        RawRelay relay;
        const std::vector<DecodedMessage> messages = relay.received();
        REQUIRE(messages.size() == 1);
        relay.send(encodeResult(messages[0].request.request_id, RegisterConfirmResult{"u_0123456789abcdef0123456789abcdef"}));
        CHECK(relay.closed() == CloseReason::ProtocolViolation);
        CHECK(relay.logged("\"reason\":\"invalid\""));
    }
    SUBCASE("bytes that are not a message") {
        RawRelay relay;
        relay.answerHello();
        REQUIRE(relay.channel->sendMessage(std::vector<uint8_t>{0xff}).ok());
        relay.flush();
        CHECK(relay.closed() == CloseReason::ProtocolViolation);
    }
    SUBCASE("a request other than ping is not allowed; ping is answered") {
        RawRelay relay;
        relay.answerHello();
        Request ping;
        ping.request_id = 1;
        ping.body = Ping{};
        relay.send(encodeRequest(ping));
        std::vector<DecodedMessage> messages = relay.received();
        REQUIRE(messages.size() == 1);
        CHECK(messages[0].response.reply_to == 1);
        CHECK_FALSE(messages[0].response.is_error);
        Request connect;
        connect.request_id = 2;
        connect.body = Connect{DeviceId{}, "apssh"};
        relay.send(encodeRequest(connect));
        messages = relay.received();
        REQUIRE(messages.size() == 1);
        CHECK(messages[0].response.error.code == ProtocolError::NotAllowed);
        CHECK(relay.client->state() == ControlClient::State::Ready);
    }
    SUBCASE("notifications that do not belong to the state are ignored") {
        RawRelay relay;
        relay.answerHello();
        relay.send(encodeNotification(RegisterExpired{}));
        DeviceAddResult result;
        result.outcome = DeviceAddOutcome::Rejected;
        relay.send(encodeNotification(result));
        relay.send(encodeNotification(DeviceAddResolved{Id16{}, DeviceAddOutcome::Expired, std::nullopt}));
        CHECK(relay.client->state() == ControlClient::State::Ready);
        CHECK(relay.client->deviceList() == nullptr);
    }
    SUBCASE("a pending result with a list of another account is discarded") {
        RawRelay relay;
        const std::vector<DecodedMessage> messages = relay.received();
        REQUIRE(messages.size() == 1);
        HelloResult hello;
        Pending pending;
        pending.kind = PendingKind::DeviceAdd;
        pending.state = PendingState::Approved;
        pending.expires_at = relay.now / 1000 + 100;
        // Klic uctu je jiny nez ten, ktery seznam podepsal.
        pending.user_public_key = relay.keys->signingPublicKey();
        pending.device_list = hexBytes(relay.world.at("signed_list_1"));
        pending.wrapped_user_key = hexBytes(relay.world.at("wrapped_for_pc"));
        hello.pending = pending;
        relay.send(encodeResult(messages[0].request.request_id, hello));
        REQUIRE(relay.client->confirmPairingCode(relay.now).ok());
        CHECK(relay.logged("{\"event\":\"device_add_discarded\",\"pairing_id\":\"00000000000000000000000000000000\",\"reason\":\"list_rejected\"}"));
        CHECK_FALSE(relay.client->isRegistered());
        CHECK(relay.client->deviceList() == nullptr);
    }
    SUBCASE("a wrapped key that is not the account key is discarded") {
        RawRelay relay;
        const std::vector<DecodedMessage> messages = relay.received();
        REQUIRE(messages.size() == 1);
        HelloResult hello;
        Pending pending;
        pending.kind = PendingKind::DeviceAdd;
        pending.state = PendingState::Approved;
        pending.expires_at = relay.now / 1000 + 100;
        pending.user_public_key = hexArray<65>(relay.world.at("user_public_key"));
        pending.device_list = hexBytes(relay.world.at("signed_list_1"));
        pending.wrapped_user_key = hexBytes(relay.world.at("wrapped_for_mac"));   // obal pro jine zarizeni
        hello.pending = pending;
        relay.send(encodeResult(messages[0].request.request_id, hello));
        REQUIRE(relay.client->confirmPairingCode(relay.now).ok());
        CHECK(relay.logged("\"reason\":\"unwrap_failed\""));
        CHECK(relay.client->deviceList() == nullptr);
    }
    SUBCASE("a key wrapped for this device that is not the user key of the account is discarded") {
        // Obal jde otevrit (je pro toto zarizeni), ale uvnitr je jiny klic nez ten, ze ktereho se
        // pocital potvrzeny parovaci kod: user_key_mismatch.
        RawRelay relay;
        const std::vector<DecodedMessage> messages = relay.received();
        REQUIRE(messages.size() == 1);
        const crypto::P256KeyPair other = crypto::p256GenerateKeyPair().take();
        const Result<std::vector<uint8_t>> wrapped = secure::wrapUserKey(
            other.private_key.view(), relay.world.at("user_id").get<std::string>(), relay.keys->signingPublicKey(),
            relay.keys->keyAgreementPublicKey(), secure::signKeyAgreementKey(*relay.keys).value());
        REQUIRE(wrapped.ok());
        HelloResult hello;
        Pending pending;
        pending.kind = PendingKind::DeviceAdd;
        pending.state = PendingState::Approved;
        pending.expires_at = relay.now / 1000 + 100;
        pending.user_public_key = hexArray<65>(relay.world.at("user_public_key"));
        pending.device_list = hexBytes(relay.world.at("signed_list_1"));
        pending.wrapped_user_key = wrapped.value();
        hello.pending = pending;
        relay.send(encodeResult(messages[0].request.request_id, hello));
        (void)relay.client->takeEvents();
        REQUIRE(relay.client->confirmPairingCode(relay.now).ok());
        CHECK(relay.logged("{\"event\":\"device_add_discarded\",\"pairing_id\":\"00000000000000000000000000000000\",\"reason\":\"user_key_mismatch\"}"));
        bool ended = false;
        for (const ClientEvent& event : relay.client->takeEvents()) {
            if (const auto* end = std::get_if<DeviceAddEnded>(&event)) {
                ended = true;
                CHECK(end->end == DeviceAddEnd::Discarded);
                CHECK(end->discard_reason == "user_key_mismatch");
            }
        }
        CHECK(ended);
        CHECK_FALSE(relay.client->isRegistered());
        CHECK(relay.client->deviceList() == nullptr);
    }
    SUBCASE("handshake limit from timing; transport closed for a protocol violation") {
        RawRelay relay;
        relay.answerHello();
        relay.client->transportClosed(CloseReason::ProtocolViolation);
        CHECK(relay.closed() == CloseReason::ProtocolViolation);
        CHECK(std::string(closeReasonName(relay.client->closeReason())) == "protocol_error");
        CHECK(relay.client->discardDeviceAdd(relay.now).code == ErrorCode::InvalidArgument);   // pretizeni s casem
    }
}

TEST_CASE("ap_control client: contact invitation - both automata and the logs") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_2"));
    Connection& pc = s.registered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.registered("mac", "signed_list_2", "wrapped_for_mac");
    const InviteHandle handle{1, 2, 3, 4, 5, 6, 7, 8};
    const std::vector<uint8_t> box_a(40, 0xa1);
    const std::vector<uint8_t> box_b(50, 0xb2);
    const uint64_t now = s.relay.now_ms;

    SUBCASE("approved: request, result and the edge list") {
        REQUIRE(pc.client->inviteCreate(handle, box_a, now).ok());
        s.relay.pump();
        REQUIRE(pc.last<InviteCreated>() != nullptr);
        CHECK(pc.last<InviteCreated>()->handle == handle);
        CHECK(pc.last<InviteCreated>()->expires_in == 300);

        REQUIRE(mac.client->inviteFetch(handle, now).ok());
        s.relay.pump();
        REQUIRE(mac.last<InviteFetched>() != nullptr);
        CHECK(mac.last<InviteFetched>()->box == box_a);

        REQUIRE(mac.client->inviteAccept(handle, box_b, now).ok());
        s.relay.pump();
        REQUIRE(mac.last<InviteAccepted>() != nullptr);
        REQUIRE(pc.last<InviteRequested>() != nullptr);
        CHECK(pc.last<InviteRequested>()->handle == handle);
        CHECK(pc.last<InviteRequested>()->box == box_b);
        CHECK(pc.last<InviteRequested>()->expires_in == 300);

        REQUIRE(mac.client->inviteStatus(handle, now).ok());
        s.relay.pump();
        REQUIRE(mac.last<InviteStatusReceived>() != nullptr);
        CHECK(mac.last<InviteStatusReceived>()->state == InviteState::Waiting);
        CHECK(mac.last<InviteStatusReceived>()->expires_in == 120);

        REQUIRE(pc.client->inviteDone(handle, now).ok());
        s.relay.pump();
        CHECK(pc.last<InviteApproved>() != nullptr);
        REQUIRE(mac.last<InviteResultReceived>() != nullptr);
        CHECK(mac.last<InviteResultReceived>()->outcome == InviteOutcome::Done);

        REQUIRE(pc.client->contactList(now).ok());
        s.relay.pump();
        REQUIRE(pc.last<ContactListReceived>() != nullptr);
        CHECK(pc.last<ContactListReceived>()->contacts.size() == 1);
        // (Both devices share one account here, so the edge points at the own account; remove another one.)
        const std::string contact = "u_00112233445566778899aabbccddeeff";
        REQUIRE(pc.client->contactRemove(contact, now).ok());
        s.relay.pump();
        REQUIRE(pc.last<ContactRemoved>() != nullptr);
        CHECK(pc.last<ContactRemoved>()->user_id == contact);

        // Logs name the operation, never the handle or the boxes.
        CHECK(s.logged("pc", "\"event\":\"contact_request_sent\",\"operation\":\"invite_create\""));
        CHECK(s.logged("pc", "\"event\":\"contact_notification_received\",\"notification\":\"invite_request\""));
        CHECK(s.logged("mac", "\"notification\":\"invite_result\""));
        for (const std::string& device : {"pc", "mac"}) {
            CHECK_FALSE(s.logged(device, "0102030405060708"));
            CHECK_FALSE(s.logged(device, "a1a1a1a1"));
            CHECK_FALSE(s.logged(device, "b2b2b2b2"));
        }
        CHECK(s.audited("\"event\":\"invite\",") );
        CHECK(s.audited("\"event\":\"contact\","));
    }
    SUBCASE("rejected") {
        REQUIRE(pc.client->inviteCreate(handle, box_a, now).ok());
        REQUIRE(mac.client->inviteAccept(handle, box_b, now).ok());
        s.relay.pump();
        REQUIRE(pc.client->inviteReject(handle, now).ok());
        s.relay.pump();
        CHECK(pc.last<InviteRejectDone>() != nullptr);
        REQUIRE(mac.last<InviteResultReceived>() != nullptr);
        CHECK(mac.last<InviteResultReceived>()->outcome == InviteOutcome::Rejected);
    }
    SUBCASE("failures arrive as OperationFailed with the handle, and are logged") {
        REQUIRE(mac.client->inviteFetch(handle, now).ok());
        s.relay.pump();
        REQUIRE(mac.last<OperationFailed>() != nullptr);
        const OperationFailed& failed = *mac.last<OperationFailed>();
        CHECK(failed.operation == MessageType::InviteFetch);
        CHECK(failed.error.code == ProtocolError::InviteInvalid);
        CHECK(failed.id == std::vector<uint8_t>(handle.begin(), handle.end()));
        CHECK(s.logged("mac", "\"event\":\"contact_request_failed\""));
        CHECK(s.logged("mac", "invite_invalid"));
    }
    SUBCASE("cancel") {
        REQUIRE(pc.client->inviteCreate(handle, box_a, now).ok());
        REQUIRE(pc.client->inviteCancel(handle, now).ok());
        s.relay.pump();
        CHECK(pc.last<InviteCancelDone>() != nullptr);
        REQUIRE(mac.client->inviteFetch(handle, now).ok());
        s.relay.pump();
        CHECK(mac.last<InviteFetched>() == nullptr);
    }
    SUBCASE("refused before anything is sent") {
        Connection& fresh = s.relay.open("phone", "phone");
        CHECK(fresh.client->inviteCreate(handle, box_a, now).code == ErrorCode::InvalidArgument);
        CHECK(fresh.client->contactList(now).code == ErrorCode::InvalidArgument);
        CHECK(pc.client->contactRemove("", now).code == ErrorCode::InvalidArgument);
        CHECK(pc.client->inviteCreate(handle, std::vector<uint8_t>(3, 0), now).code == ErrorCode::InvalidArgument);
    }
}
