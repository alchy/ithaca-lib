// @component ap_control-tests
// @purpose   Test ControlClient: stavy operaci, navazani na pending po vypadku, odmitnuti vadnych zadosti a zprav, keepalive a konce spojeni.
// @depends   crypto, ap_secure
#include <doctest.h>

#include "control_test_relay.h"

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

    explicit RawRelay(bool handshake = true,
                      std::vector<uint16_t> protocol_versions = {kControlProtocolVersionAccountBinding},
                      bool require_pairing_commitment = true) {
        random.push(hexBytes(world.at("devices").at("pc").at("noise_ephemeral_private_key")));
        ControlClient::Config config;
        config.service_key = hexArray<32>(world.at("service_key"));
        config.device_keys = keys.get();
        config.random = &random;
        config.logger = &log.logger;
        config.realm = "ap";
        config.protocol_versions = std::move(protocol_versions);
        config.require_pairing_commitment = require_pairing_commitment;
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
        CHECK_FALSE(pc.client->connect(s.relay.peer("mac").device_id, "shell", s.relay.now_ms).ok());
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
        s.relay.addAccount(s.relay.bytes("signed_list_2"));
        const auto parsed2 = identity::acceptDeviceList(
            s.relay.bytes("signed_list_2"),
            {hexArray<65>(s.relay.world.at("user_public_key")), s.relay.text("user_id"), "ap"}, {});
        REQUIRE(parsed2.ok());
        REQUIRE(parsed2.value().verdict == identity::ListVerdict::Accepted);
        const auto renamed = identity::renameDeviceInList(parsed2.value().list_bytes, s.relay.peer("pc").device_id,
                                                          "PC-novy", s.relay.now_ms / 1000 + 1,
                                                          s.relay.bytes("user_private_scalar"));
        REQUIRE(renamed.ok());
        Connection& pc = s.relay.open("pc", "pc",
                                      s.relay.clientAccount(renamed.value().signed_device_list, s.relay.bytes("wrapped_for_pc")));
        CHECK(pc.last<HelloCompleted>()->device_state == DeviceState::Registered);
        CHECK(s.relay.account()->list.version == 3);
        CHECK(s.audited("\"event\":\"device_list_stored\""));
        CHECK(pc.client->deviceList()->list().version == 3);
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
    // Pridani zarizeni jen ve verzi 4 (zavazek, ucet az po SAS).
    relay.client_versions = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox,
                             kControlProtocolVersionInviteNotices, kControlProtocolVersionAccountBinding};
    relay.server_versions = relay.client_versions;
    relay.addAccount(relay.bytes("signed_list_1"));
    relay.at(500);
    Connection& pc = s.registered("pc", "signed_list_1", "wrapped_for_pc");
    relay.at(540);
    Connection& mac = relay.open("mac", "mac");
    mac.random.push(relay.bytes("nonce_b"));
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
        // PC zadost otevre a kod potvrdi; MacBook kod nepotvrdi.
        pc.random.push(relay.bytes("nonce_a"));
        REQUIRE(pc.client->claimDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
        relay.pump();
        REQUIRE(pc.client->confirmPairingSas(relay.id16("pairing_id"), relay.now_ms).ok());
        pc.random.push(relay.bytes("account_seal_ephemeral_scalar"));
        pc.random.push(relay.bytes("wrap_ephemeral_scalar"));
        REQUIRE(pc.client->approveDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
        relay.pump();
        REQUIRE(pc.last<DeviceAddDecided>() != nullptr);
        CHECK(pc.last<DeviceAddDecided>()->approved);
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
    SUBCASE("a request with a key agreement key the device did not commit to is rejected by itself") {
        // Verze 4: zadost podpis nenese; vymenu klice odhali zavazek pri reveal.
        relay.pending_key_agreement_key = relay.peer("notebook").keys->keyAgreementPublicKey();
        REQUIRE(mac.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        relay.pump();
        REQUIRE(pc.last<DeviceAddRequested>() != nullptr);
        pc.random.push(relay.bytes("nonce_a"));
        REQUIRE(pc.client->claimDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
        relay.pump();
        CHECK(pc.last<PairingCommitMismatch>() != nullptr);
        CHECK(pc.last<PairingSasReady>() == nullptr);
        CHECK(s.logged("pc", "\"event\":\"pairing_commit_mismatch\""));
        CHECK(std::find(relay.commands.begin(), relay.commands.end(), commandName(CommandBody{DeviceAddAccountCmd{}})) ==
              relay.commands.end());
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
    SUBCASE("a confirm reply that arrives after discard is ignored") {
        REQUIRE(mac.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        REQUIRE(mac.client->discardDeviceAdd().ok());   // before the relay reply arrives
        relay.pump();
        CHECK(mac.last<DeviceAddCodeReady>() == nullptr);   // the late reply does not restart the pairing
        CHECK_FALSE(mac.client->confirmPairingCode(relay.now_ms).ok());
        CHECK_FALSE(mac.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        CHECK(s.logged("mac", "\"event\":\"device_add_reply_ignored\""));
    }
    SUBCASE("a confirm error that arrives after discard is not reported and does not reopen the code step") {
        REQUIRE(mac.client->confirmDeviceAdd("000000", relay.now_ms).ok());
        REQUIRE(mac.client->discardDeviceAdd().ok());
        relay.pump();
        CHECK(mac.last<OperationFailed>() == nullptr);
        CHECK_FALSE(mac.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
    }
    SUBCASE("a decision is sent once") {
        REQUIRE(mac.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        relay.pump();
        REQUIRE(pc.client->rejectDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
        CHECK_FALSE(pc.client->rejectDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
        CHECK_FALSE(pc.client->approveDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
    }
}

TEST_CASE("ap_control client: incoming_session is checked against the held list") {
    Scenario s;
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_2"));
    IncomingSession incoming;
    incoming.session_id = relay.id16("session_id");
    incoming.application = "shell";
    incoming.leg_node = "1";
    SUBCASE("from a device outside the list, and from itself") {
        Connection& mac = s.registered("mac", "signed_list_2", "wrapped_for_mac");
        incoming.from_device_id = relay.peer("notebook").device_id;
        REQUIRE(mac.server->notify(incoming).ok());
        relay.pump();
        CHECK(mac.last<IncomingSessionReceived>() == nullptr);
        CHECK(s.logged("mac", "\"reason\":\"unknown_device\""));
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
        REQUIRE(pc.client->connect(mac.peer->device_id, "shell", relay.now_ms).ok());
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
        incoming.application = "shell";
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

TEST_CASE("ap_control client: a device list change is held only after the relay confirms it") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_2"));
    Connection& pc = s.registered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.registered("mac", "signed_list_2", "wrapped_for_mac");
    const DeviceId pc_id = s.relay.peer("pc").device_id;
    const DeviceId mac_id = s.relay.peer("mac").device_id;
    const uint32_t version = pc.client->deviceList()->list().version;
    const std::vector<uint8_t> held = pc.client->deviceList()->signedList();
    const std::string pc_name = s.relay.peer("pc").info.device_name;
    const std::string mac_name = s.relay.peer("mac").info.device_name;

    SUBCASE("two computers change the list at once: the relay takes the first, the second gets stale_list") {
        REQUIRE(pc.client->renameDevice(mac_id, "Mac-od-pc", s.relay.now_ms).ok());
        REQUIRE(mac.client->renameDevice(mac_id, "Mac-sam", s.relay.now_ms).ok());
        s.relay.pump();
        // pc: confirmed.
        CHECK(pc.last<OperationFailed>() == nullptr);
        REQUIRE(pc.last<DeviceListChanged>() != nullptr);
        CHECK(pc.last<DeviceListChanged>()->version == version + 1);
        // mac: refused; it holds the relay list, its own name is back, the hello is still fine.
        REQUIRE(mac.last<OperationFailed>() != nullptr);
        CHECK(mac.last<OperationFailed>()->operation == MessageType::Hello);
        CHECK(mac.last<OperationFailed>()->error.code == ProtocolError::StaleList);
        CHECK(mac.client->isRegistered());
        CHECK(mac.client->deviceList()->signedList() == s.relay.account()->signed_list);
        CHECK(mac.client->deviceList()->list().version == version + 1);
        CHECK(s.logged("mac", "{\"event\":\"hello_failed\",\"realm\":\"ap\",\"error_code\":\"stale_list\"}"));
        // The change of pc reached mac before the verdict (and is held); the verdict update is the same list.
        REQUIRE(mac.last<DeviceListChanged>() != nullptr);
        CHECK(mac.last<DeviceListChanged>()->version == version + 1);
        // The next hello carries the old name again.
        REQUIRE(mac.client->sendHello(s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(mac.server->deviceInfo().device_name == mac_name);
        // Retry over the held list: accepted.
        REQUIRE(mac.client->renameDevice(mac_id, "Mac-sam", s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(mac.client->deviceList()->list().version == version + 2);
        CHECK(mac.client->deviceList()->signedList() == s.relay.account()->signed_list);
    }
    SUBCASE("a revoke refused by the relay is not held and the revoked device stays") {
        REQUIRE(pc.client->revokeDevice(mac_id, s.relay.now_ms).ok());
        const std::vector<uint8_t> hello = pc.client->takeOutput();   // held back: mac changes the list first
        REQUIRE(mac.client->renameDevice(pc_id, "PC-od-mac", s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(pc.last<OperationFailed>() == nullptr);   // an update before the hello result is no verdict
        REQUIRE(pc.server->receive(hello, s.relay.now_ms).ok());
        s.relay.pump();
        REQUIRE(pc.last<OperationFailed>() != nullptr);
        CHECK(pc.last<OperationFailed>()->error.code == ProtocolError::StaleList);
        CHECK(pc.client->deviceList()->signedList() == s.relay.account()->signed_list);
        CHECK(pc.client->deviceList()->list().version == version + 1);
        CHECK(pc.client->deviceList()->list().devices.size() == 2);
        CHECK(mac.client->isRegistered());
        CHECK(mac.client->state() != ControlClient::State::Closed);
        // Retry over the held list: the revoke goes through.
        REQUIRE(pc.client->revokeDevice(mac_id, s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(pc.client->deviceList()->list().devices.size() == 1);
        CHECK(s.relay.account()->list.version == version + 2);
    }
    SUBCASE("a second change while the first waits for the verdict is refused") {
        REQUIRE(pc.client->revokeDevice(mac_id, s.relay.now_ms).ok());
        s.relay.pump();
        REQUIRE(pc.client->renameDevice(pc_id, "PC-novy", s.relay.now_ms).ok());
        CHECK(pc.client->revokeDevice(mac_id, s.relay.now_ms).code == ErrorCode::InvalidArgument);   // mac is gone anyway
        CHECK(pc.client->renameDevice(pc_id, "PC-jine", s.relay.now_ms).code == ErrorCode::InvalidArgument);
        s.relay.pump();
        CHECK(pc.client->deviceList()->list().version == version + 2);
        CHECK(pc.last<OperationFailed>() == nullptr);
    }
    SUBCASE("between the hello result and the verdict another change is refused") {
        REQUIRE(pc.client->renameDevice(mac_id, "Mac-od-pc", s.relay.now_ms).ok());
        pc.hold_to_device = true;
        s.relay.pump();
        pc.hold_to_device = false;
        const size_t hellos = pc.count<HelloCompleted>();
        bool checked = false;
        // Frames of the relay one byte at a time: the hello result and the update are two frames.
        for (const uint8_t byte : pc.held_to_device) {
            REQUIRE(pc.client->receive(ByteView(&byte, 1), s.relay.now_ms).ok());
            for (ClientEvent& event : pc.client->takeEvents()) pc.events.push_back(std::move(event));
            if (!checked && pc.count<HelloCompleted>() == hellos + 1 && pc.last<DeviceListChanged>() == nullptr) {
                checked = true;
                CHECK(pc.client->revokeDevice(mac_id, s.relay.now_ms).code == ErrorCode::InvalidArgument);
                CHECK(pc.client->renameDevice(pc_id, "PC-novy", s.relay.now_ms).code == ErrorCode::InvalidArgument);
            }
        }
        CHECK(checked);
        REQUIRE(pc.last<DeviceListChanged>() != nullptr);
        CHECK(pc.client->deviceList()->list().version == version + 1);
        CHECK(pc.last<OperationFailed>() == nullptr);
    }
    SUBCASE("a hello error ends the change once (no second failure at the deadline) and a retry works") {
        CommandResult unavailable;
        unavailable.status = CommandStatus::Unavailable;
        unavailable.retry_after = 5;
        s.relay.override_next[commandName(CommandBody{StoreDeviceList{}})] = unavailable;
        REQUIRE(pc.client->revokeDevice(mac_id, s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(pc.count<OperationFailed>() == 1);
        REQUIRE(pc.last<OperationFailed>() != nullptr);
        CHECK(pc.last<OperationFailed>()->operation == MessageType::Hello);
        CHECK(pc.last<OperationFailed>()->error.code == ProtocolError::Unavailable);
        pc.client->tick(s.relay.now_ms + ControlTiming{}.list_confirm_timeout_ms);
        for (ClientEvent& event : pc.client->takeEvents()) pc.events.push_back(std::move(event));
        CHECK(pc.count<OperationFailed>() == 1);
        CHECK(pc.client->deviceList()->list().version == version);
        REQUIRE(pc.client->revokeDevice(mac_id, s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(pc.client->deviceList()->list().version == version + 1);
    }
    SUBCASE("the relay confirms, but the held list changed meanwhile (peer list): stale_list, no silent end") {
        REQUIRE(pc.client->renameDevice(mac_id, "Mac-od-pc", s.relay.now_ms).ok());
        pc.hold_to_device = true;
        s.relay.pump();   // the relay stored the version of pc; its answer waits
        pc.hold_to_device = false;
        // A fork of the same version arrives from a peer before the verdict.
        const auto fork = identity::renameDeviceInList(pc.client->deviceList()->listBytes(), mac_id, "Mac-fork",
                                                       s.relay.now_ms / 1000 + 1, s.relay.bytes("user_private_scalar"));
        REQUIRE(fork.ok());
        REQUIRE(pc.client->acceptPeerDeviceList(fork.value().signed_device_list, s.relay.now_ms).ok());
        REQUIRE(pc.client->receive(pc.held_to_device, s.relay.now_ms).ok());
        for (ClientEvent& event : pc.client->takeEvents()) pc.events.push_back(std::move(event));
        REQUIRE(pc.last<OperationFailed>() != nullptr);
        CHECK(pc.last<OperationFailed>()->error.code == ProtocolError::StaleList);
        CHECK(pc.client->renameDevice(mac_id, "Mac-znovu", s.relay.now_ms).code != ErrorCode::InvalidArgument);
    }
    SUBCASE("the confirmed version came first from a peer: still a confirmation, no failure") {
        REQUIRE(pc.client->renameDevice(mac_id, "Mac-od-pc", s.relay.now_ms).ok());
        pc.hold_to_device = true;
        s.relay.pump();
        pc.hold_to_device = false;
        REQUIRE(s.relay.account()->list.version == version + 1);
        REQUIRE(pc.client->acceptPeerDeviceList(s.relay.account()->signed_list, s.relay.now_ms).ok());
        REQUIRE(pc.client->receive(pc.held_to_device, s.relay.now_ms).ok());
        for (ClientEvent& event : pc.client->takeEvents()) pc.events.push_back(std::move(event));
        CHECK(pc.last<OperationFailed>() == nullptr);
        CHECK(pc.client->deviceList()->signedList() == s.relay.account()->signed_list);
        CHECK(pc.client->renameDevice(mac_id, "Mac-znovu", s.relay.now_ms).ok());   // nothing pending any more
    }
    SUBCASE("a refused rename of this device: the next hello carries the old name") {
        REQUIRE(pc.client->renameDevice(pc_id, "PC-novy", s.relay.now_ms).ok());
        CHECK(pc.client->deviceInfo().device_name == "PC-novy");
        const std::vector<uint8_t> hello = pc.client->takeOutput();   // mac changes the list first
        REQUIRE(mac.client->renameDevice(mac_id, "Mac-sam", s.relay.now_ms).ok());
        s.relay.pump();
        REQUIRE(pc.server->receive(hello, s.relay.now_ms).ok());
        s.relay.pump();
        REQUIRE(pc.last<OperationFailed>() != nullptr);
        CHECK(pc.last<OperationFailed>()->error.code == ProtocolError::StaleList);
        CHECK(pc.client->deviceInfo().device_name == pc_name);
    }
    SUBCASE("the connection ends before the verdict: unavailable, the held list stays, the name is back") {
        REQUIRE(pc.client->renameDevice(pc_id, "PC-novy", s.relay.now_ms).ok());
        s.relay.drop(pc);
        REQUIRE(pc.last<OperationFailed>() != nullptr);
        CHECK(pc.last<OperationFailed>()->operation == MessageType::Hello);
        CHECK(pc.last<OperationFailed>()->error.code == ProtocolError::Unavailable);
        CHECK(std::holds_alternative<ConnectionClosed>(pc.events.back()));
        CHECK(pc.client->deviceList()->signedList() == held);
        CHECK(pc.last<DeviceListChanged>() == nullptr);
        CHECK(pc.client->renameDevice(pc_id, "PC-novy", s.relay.now_ms).code == ErrorCode::InvalidArgument);   // closed
        // A new connection with the held list: the relay was never asked, nothing changed.
        Connection& again = s.registered("pc-2", "signed_list_2", "wrapped_for_pc");
        CHECK(again.client->deviceList()->list().version == version);
        CHECK(again.server->deviceInfo().device_name == pc_name);
    }
    SUBCASE("no verdict in time: unavailable; a late confirmation is still taken by the usual rules") {
        REQUIRE(pc.client->revokeDevice(mac_id, s.relay.now_ms).ok());
        const uint64_t deadline = s.relay.now_ms + ControlTiming{}.list_confirm_timeout_ms;
        CHECK(pc.client->nextWakeMs() <= deadline);
        pc.client->tick(deadline - 1);
        CHECK(pc.last<OperationFailed>() == nullptr);
        pc.client->tick(deadline);
        for (ClientEvent& event : pc.client->takeEvents()) pc.events.push_back(std::move(event));
        REQUIRE(pc.last<OperationFailed>() != nullptr);
        CHECK(pc.last<OperationFailed>()->error.code == ProtocolError::Unavailable);
        CHECK(pc.client->deviceList()->list().version == version);
        // The hello was sent and the relay stored the list: its device_list_update is accepted as usual.
        s.relay.pump();
        REQUIRE(pc.last<DeviceListChanged>() != nullptr);
        CHECK(pc.client->deviceList()->list().version == version + 1);
        CHECK(pc.client->deviceList()->signedList() == s.relay.account()->signed_list);
    }
}

TEST_CASE("ap_control client: the deadline of a device list change wakes the client") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_2"));
    s.relay.client_timing.list_confirm_timeout_ms = 1000;   // shorter than the ping interval
    Connection& pc = s.registered("pc", "signed_list_2", "wrapped_for_pc");
    s.registered("mac", "signed_list_2", "wrapped_for_mac");
    REQUIRE(pc.client->revokeDevice(s.relay.peer("mac").device_id, s.relay.now_ms).ok());
    CHECK(pc.client->nextWakeMs() == s.relay.now_ms + 1000);
    s.relay.pump();
    CHECK(pc.client->nextWakeMs() > s.relay.now_ms + 1000);   // verdict came: no deadline any more
}

TEST_CASE("ap_control client: list_confirm_timeout_ms 0 means no limit") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_2"));
    s.relay.client_timing.list_confirm_timeout_ms = 0;
    s.relay.client_timing.keepalive_timeout_ms = UINT64_MAX / 2;   // the connection itself must not end
    s.relay.client_timing.ping_interval_ms = UINT64_MAX / 2;
    Connection& pc = s.registered("pc", "signed_list_2", "wrapped_for_pc");
    s.registered("mac", "signed_list_2", "wrapped_for_mac");
    const uint64_t wake = pc.client->nextWakeMs();
    REQUIRE(pc.client->revokeDevice(s.relay.peer("mac").device_id, s.relay.now_ms).ok());
    CHECK(pc.client->nextWakeMs() == wake);
    pc.client->tick(s.relay.now_ms + 1000ull * 3600 * 24 * 365);
    CHECK(pc.client->takeEvents().empty());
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
        // The new version is held only after the relay confirms it; one change at a time.
        CHECK(pc.client->deviceList()->list().version == version);
        CHECK(pc.last<DeviceListChanged>() == nullptr);
        CHECK(pc.client->renameDevice(mac_id, "Mac-jeste", s.relay.now_ms).code == ErrorCode::InvalidArgument);
        s.relay.pump();
        CHECK(pc.last<OperationFailed>() == nullptr);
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
        CHECK_FALSE(pc.client->connect(relay.peer("mac").device_id, "shell", relay.now_ms).ok());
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
    SUBCASE("no second ping while the first one is unanswered") {
        pc.client->tick(relay.now_ms + 25000);
        CHECK_FALSE(pc.client->takeOutput().empty());   // ping, ktery relay nedostane
        pc.client->tick(relay.now_ms + 50000);
        CHECK(pc.client->takeOutput().empty());          // predchozi ping je bez odpovedi
        CHECK(pc.client->state() == ControlClient::State::Ready);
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
        connect.body = Connect{DeviceId{}, "shell"};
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
    // Na vychozim spojeni verze 4 je schvaleny vysledek v `pending` po hello bez zavazku okamzite
    // zahozen jako commitment_lost (jeste pred potvrzenim kodu). Na explicitnim spojeni verze 1
    // patri k parovani bez podpisu pro ucet a zahodi se jako account_mismatch.
    SUBCASE("v4 default: pending approved result without commitment is discarded immediately") {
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
        pending.wrapped_user_key = hexBytes(relay.world.at("wrapped_for_pc"));
        hello.pending = pending;
        relay.send(encodeResult(messages[0].request.request_id, hello));
        CHECK(relay.logged("\"reason\":\"commitment_lost\""));
        CHECK_FALSE(relay.client->confirmPairingCode(relay.now).ok());
        CHECK_FALSE(relay.client->isRegistered());
        CHECK(relay.client->deviceList() == nullptr);
    }
    SUBCASE("a pending result with a list of another account is discarded") {
        RawRelay relay(true, {kControlProtocolVersion}, false);
        const std::vector<DecodedMessage> messages = relay.received();
        REQUIRE(messages.size() == 1);
        HelloResult hello;
        hello.protocol_version = kControlProtocolVersion;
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
        CHECK(relay.logged("{\"event\":\"device_add_discarded\",\"pairing_id\":\"00000000000000000000000000000000\",\"reason\":\"account_mismatch\"}"));
        CHECK_FALSE(relay.client->isRegistered());
        CHECK(relay.client->deviceList() == nullptr);
    }
    SUBCASE("a wrapped key that is not the account key is discarded") {
        RawRelay relay(true, {kControlProtocolVersion}, false);
        const std::vector<DecodedMessage> messages = relay.received();
        REQUIRE(messages.size() == 1);
        HelloResult hello;
        hello.protocol_version = kControlProtocolVersion;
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
        CHECK(relay.logged("\"reason\":\"account_mismatch\""));
        CHECK(relay.client->deviceList() == nullptr);
    }
    SUBCASE("a key wrapped for this device that is not the user key of the account is discarded") {
        // Obal jde otevrit (je pro toto zarizeni), ale uvnitr je jiny klic nez ten, ze ktereho se
        // pocital potvrzeny parovaci kod: user_key_mismatch.
        RawRelay relay(true, {kControlProtocolVersion}, false);
        const std::vector<DecodedMessage> messages = relay.received();
        REQUIRE(messages.size() == 1);
        const crypto::P256KeyPair other = crypto::p256GenerateKeyPair().take();
        const Result<std::vector<uint8_t>> wrapped = secure::wrapUserKey(
            other.private_key.view(), "ap", relay.world.at("user_id").get<std::string>(), relay.keys->signingPublicKey(),
            relay.keys->keyAgreementPublicKey(),
            secure::signKeyAgreementKeyForAccount(*relay.keys, "ap", relay.world.at("user_id").get<std::string>()).value());
        REQUIRE(wrapped.ok());
        HelloResult hello;
        hello.protocol_version = kControlProtocolVersion;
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
        CHECK(relay.logged("{\"event\":\"device_add_discarded\",\"pairing_id\":\"00000000000000000000000000000000\",\"reason\":\"account_mismatch\"}"));
        bool ended = false;
        for (const ClientEvent& event : relay.client->takeEvents()) {
            if (const auto* end = std::get_if<DeviceAddEnded>(&event)) {
                ended = true;
                CHECK(end->end == DeviceAddEnd::Discarded);
                CHECK(end->discard_reason == "account_mismatch");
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

TEST_CASE("ap_control client: syncGroupEdges emits GroupEdgesSynced and validates state and arguments") {
    const std::string u1 = "u_0123456789abcdef0123456789abcdef";
    Scenario s;

    // Neregistrovane zarizeni group_edges_sync poslat nesmi.
    Connection& unreg = s.relay.open("mac", "mac");
    CHECK(unreg.client->syncGroupEdges("grp-1", {u1}, false, s.relay.now_ms).code == ErrorCode::InvalidArgument);

    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.registered("pc", "signed_list_1", "wrapped_for_pc");

    // Neplatne vstupy.
    CHECK(pc.client->syncGroupEdges("", {u1}, false, s.relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(pc.client->syncGroupEdges("grp-1", {}, false, s.relay.now_ms).code == ErrorCode::InvalidArgument);

    // Platny group_edges_sync (add i remove).
    REQUIRE(pc.client->syncGroupEdges("grp-1", {u1}, false, s.relay.now_ms).ok());
    s.relay.pump();
    const GroupEdgesSynced* synced = pc.last<GroupEdgesSynced>();
    REQUIRE(synced != nullptr);
    CHECK(synced->group_id == "grp-1");
    CHECK_FALSE(synced->remove);

    REQUIRE(pc.client->syncGroupEdges("grp-1", {}, true, s.relay.now_ms).ok());
    s.relay.pump();
    const GroupEdgesSynced* synced_rm = pc.last<GroupEdgesSynced>();
    REQUIRE(synced_rm != nullptr);
    CHECK(synced_rm->group_id == "grp-1");
    CHECK(synced_rm->remove);

    // Odmitnuti nese id (group_id) i priznak remove odmitnuteho pozadavku.
    s.relay.group_edges_status = CommandStatus::NotAllowed;
    REQUIRE(pc.client->syncGroupEdges("grp-2", {u1}, false, s.relay.now_ms).ok());
    s.relay.pump();
    const OperationFailed* failed_add = pc.last<OperationFailed>();
    REQUIRE(failed_add != nullptr);
    CHECK(failed_add->operation == MessageType::GroupEdgesSync);
    CHECK(failed_add->id == std::vector<uint8_t>{'g', 'r', 'p', '-', '2'});
    CHECK_FALSE(failed_add->remove);
    REQUIRE(pc.client->syncGroupEdges("grp-2", {}, true, s.relay.now_ms).ok());
    s.relay.pump();
    const OperationFailed* failed_rm = pc.last<OperationFailed>();
    REQUIRE(failed_rm != nullptr);
    CHECK(failed_rm->remove);
}

TEST_CASE("ap_control client GD1-3: relay smi vyjednat jen verzi z nabidky klienta") {
    RawRelay relay;   // klient nabizi jen verzi 1
    const std::vector<DecodedMessage> messages = relay.received();
    REQUIRE(messages.size() == 1);
    REQUIRE(std::holds_alternative<Hello>(messages[0].request.body));
    HelloResult forced;
    forced.protocol_version = kControlProtocolVersionPairingMailbox;   // verze, kterou klient nenabidl
    relay.send(encodeResult(messages[0].request.request_id, forced));
    CHECK(relay.client->state() == ControlClient::State::Closed);
    CHECK(relay.client->protocolVersion() == 0);
    bool incompatible = false;
    for (const ClientEvent& event : relay.client->takeEvents()) {
        if (const auto* failed = std::get_if<OperationFailed>(&event)) {
            incompatible = failed->operation == MessageType::Hello && failed->error.code == ProtocolError::VersionIncompatible;
        }
    }
    CHECK(incompatible);
    CHECK(relay.logged("\"event\":\"hello_failed\",\"realm\":\"ap\",\"error_code\":\"version_incompatible\""));
}

TEST_CASE("ap_control client: own device name before registration") {
    Scenario s;
    // Pridani zarizeni jen ve verzi 4.
    s.relay.client_versions = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox,
                               kControlProtocolVersionInviteNotices, kControlProtocolVersionAccountBinding};
    s.relay.server_versions = s.relay.client_versions;
    Connection& pc = s.relay.open("pc", "pc");
    REQUIRE(pc.count<HelloCompleted>() == 1);
    const std::string original = pc.client->deviceInfo().device_name;

    SUBCASE("invalid name is refused and nothing changes") {
        CHECK(pc.client->setOwnDeviceName("", s.relay.now_ms).code == ErrorCode::InvalidArgument);
        CHECK(pc.client->setOwnDeviceName(std::string(65, 'x'), s.relay.now_ms).code == ErrorCode::InvalidArgument);
        CHECK(pc.client->setOwnDeviceName("bad\nname", s.relay.now_ms).code == ErrorCode::InvalidArgument);
        CHECK(pc.client->deviceInfo().device_name == original);
    }
    SUBCASE("the same name sends nothing") {
        CHECK(pc.client->setOwnDeviceName(original, s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(pc.count<HelloCompleted>() == 1);
    }
    SUBCASE("a new name goes in a new hello and the registration carries it") {
        REQUIRE(pc.client->setOwnDeviceName("Pracovna 2", s.relay.now_ms).ok());
        CHECK(pc.client->deviceInfo().device_name == "Pracovna 2");
        // Dalsi zmena, nez relay odpovi na hello, se odmitne.
        CHECK(pc.client->setOwnDeviceName("Pracovna 3", s.relay.now_ms).code == ErrorCode::InvalidArgument);
        s.relay.pump();
        CHECK(pc.count<HelloCompleted>() == 2);
        REQUIRE(pc.client->startRegistration(s.relay.text("email"), s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(pc.count<OperationFailed>() == 0);
        // Registrace bezi: jmeno uz nejde zmenit.
        CHECK(pc.client->setOwnDeviceName("Pracovna 3", s.relay.now_ms).code == ErrorCode::InvalidArgument);
        s.relay.confirmEmail(pc);
        REQUIRE(pc.last<RegistrationCreated>() != nullptr);
        CHECK(pc.client->deviceInfo().device_name == "Pracovna 2");
    }
    SUBCASE("after an error answer to the new hello registration waits until the name is sent again") {
        CommandResult unavailable;
        unavailable.status = CommandStatus::Unavailable;
        unavailable.retry_after = 5;
        s.relay.override_next[commandName(CommandBody{LookupDevice{}})] = unavailable;
        REQUIRE(pc.client->setOwnDeviceName("Pracovna 2", s.relay.now_ms).ok());
        s.relay.pump();
        REQUIRE(pc.last<OperationFailed>() != nullptr);
        CHECK(pc.last<OperationFailed>()->operation == MessageType::Hello);
        CHECK(pc.client->deviceInfo().device_name == "Pracovna 2");   // jmeno zustava (profil ho drzi)
        CHECK(pc.client->startRegistration(s.relay.text("email"), s.relay.now_ms).code == ErrorCode::InvalidArgument);
        CHECK(pc.client->startDeviceAdd(s.relay.text("email"), s.relay.now_ms).code == ErrorCode::InvalidArgument);
        // Opakovani stejneho jmena neni "stejne jmeno = nic": posle nove hello a projde.
        REQUIRE(pc.client->setOwnDeviceName("Pracovna 2", s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(pc.count<HelloCompleted>() == 2);
        REQUIRE(pc.client->startRegistration(s.relay.text("email"), s.relay.now_ms).ok());
        s.relay.pump();
        CHECK(pc.count<OperationFailed>() == 1);
    }
    SUBCASE("device add in progress") {
        pc.random.push(s.relay.bytes("nonce_b"));
        REQUIRE(pc.client->startDeviceAdd(s.relay.text("email"), s.relay.now_ms).ok());
        CHECK(pc.client->setOwnDeviceName("Pracovna 2", s.relay.now_ms).code == ErrorCode::InvalidArgument);
        CHECK(pc.client->deviceInfo().device_name == original);
    }
    SUBCASE("closed connection") {
        s.relay.drop(pc);
        // Jen zapis pro dalsi spojeni (ControlConnection ho prevezme), zadne hello.
        CHECK(pc.client->setOwnDeviceName("Pracovna 2", s.relay.now_ms).ok());
        CHECK(pc.client->deviceInfo().device_name == "Pracovna 2");
        CHECK(pc.client->setOwnDeviceName("", s.relay.now_ms).code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("ap_control client: own device name during the handshake goes in the first hello") {
    Scenario s;
    Connection& pc = s.relay.open("pc", "pc", std::nullopt, false);
    REQUIRE(pc.client->setOwnDeviceName("Pracovna 2", s.relay.now_ms).ok());
    s.relay.pump();
    CHECK(pc.count<HelloCompleted>() == 1);
    CHECK(pc.client->deviceInfo().device_name == "Pracovna 2");
    REQUIRE(pc.client->startRegistration(s.relay.text("email"), s.relay.now_ms).ok());
    s.relay.pump();
    CHECK(pc.count<OperationFailed>() == 0);
}

TEST_CASE("ap_control client: own device name is refused with an account") {
    Scenario s;
    Connection& pc = s.registered("pc", "signed_list_1", "wrapped_for_pc");
    CHECK(pc.client->setOwnDeviceName("Pracovna 2", s.relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(pc.client->deviceInfo().device_name != "Pracovna 2");
}
