// @component ap_control-tests
// @purpose   Test toku ridiciho spojeni: ControlClient proti ControlServer v pameti; bajty zprav a posloupnost logu se porovnavaji s control-flows.json.
// @depends   ap_secure
#include <doctest.h>

#include "control_test_relay.h"

#include <ithaca/ap/secure/secret_wrap.h>

#include <string>
#include <vector>

using namespace control_test;

namespace {

struct Scenario {
    io::Json  fixture = ap_test::loadFixture("control-flows.json");
    TestRelay relay{fixture};

    std::string email() const { return relay.text("email"); }
    Id16        pairing() const { return relay.id16("pairing_id"); }

    // PC-pracovna se zaregistruje od nuly (R1).
    Connection& startRegistration() {
        Connection& pc = relay.open("pc", "pc");
        REQUIRE(pc.last<HelloCompleted>() != nullptr);
        CHECK(pc.last<HelloCompleted>()->device_state == DeviceState::Unregistered);
        REQUIRE(pc.client->startRegistration(email(), relay.now_ms).ok());
        relay.pump();
        return pc;
    }

    // Registrovane zarizeni s uctem z disku.
    Connection& openRegistered(const std::string& name, const char* list, const char* wrapped) {
        Connection& connection = relay.open(name, name, relay.clientAccount(relay.bytes(list), relay.bytes(wrapped)));
        REQUIRE(connection.last<HelloCompleted>() != nullptr);
        CHECK(connection.last<HelloCompleted>()->device_state == DeviceState::Registered);
        CHECK(connection.client->isRegistered());
        return connection;
    }

    // Verze 4 (pridani zarizeni vazane na ucet): vsechna spojeni nabidnou i relay umi verze 1-4.
    void version4() {
        relay.client_versions = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox,
                                 kControlProtocolVersionInviteNotices, kControlProtocolVersionAccountBinding};
        relay.server_versions = relay.client_versions;
    }

    // Nove zarizeni pozada o pridani (zavazek k nonce_b ze sveta) a zada kod z telefonu.
    Connection& startDeviceAdd(const std::string& name, const char* nonce_b = "nonce_b") {
        Connection& device = relay.open(name, name);
        device.random.push(relay.bytes(nonce_b));
        REQUIRE(device.client->startDeviceAdd(email(), relay.now_ms).ok());
        relay.pump();
        REQUIRE(device.last<DeviceAddCreated>() != nullptr);
        REQUIRE(device.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        relay.pump();
        REQUIRE(device.last<DeviceAddCodeReady>() != nullptr);
        return device;
    }

    // Schvalujici pocitac zadost otevre (nonce_a ze sveta); obe strany pak ukazuji stejny kratky kod.
    void claim(Connection& approver, Connection& device, const Id16& pairing_id, const char* nonce_a = "nonce_a") {
        approver.random.push(relay.bytes(nonce_a));
        REQUIRE(approver.client->claimDeviceAdd(pairing_id, relay.now_ms).ok());
        relay.pump();
        REQUIRE(approver.last<PairingSasReady>() != nullptr);
        REQUIRE(device.last<PairingSasReady>() != nullptr);
        CHECK(approver.last<PairingSasReady>()->pairing_sas == device.last<PairingSasReady>()->pairing_sas);
    }

    void registration(bool reset) {
        relay.account_reset = reset;
        Connection& pc = startRegistration();
        const RegistrationCreated* created = pc.last<RegistrationCreated>();
        REQUIRE(created != nullptr);
        CHECK(created->registration_code == relay.text("registration_code"));
        relay.confirmEmail(pc);
        REQUIRE(pc.last<RegistrationEmailConfirmed>() != nullptr);
        if (!reset) {
            REQUIRE(pc.client->confirmRegistration(relay.text("wrong_totp"), relay.now_ms).ok());
            relay.pump();
            const OperationFailed* failed = pc.last<OperationFailed>();
            REQUIRE(failed != nullptr);
            CHECK(failed->operation == MessageType::RegisterConfirm);
            CHECK(failed->error.code == ProtocolError::BadCode);
        }
        // Nahoda automatu: uzivatelsky klic a jednorazovy klic obaleni pro vlastni zarizeni.
        pc.random.push(relay.bytes("user_private_scalar"));
        pc.random.push(relay.bytes("self_wrap_ephemeral_scalar"));
        REQUIRE(pc.client->confirmRegistration(relay.text("registration_totp"), relay.now_ms).ok());
        relay.pump();
        const RegistrationCompleted* completed = pc.last<RegistrationCompleted>();
        REQUIRE(completed != nullptr);
        CHECK(completed->user_id == relay.text("user_id"));
        CHECK(ap_test::toHex(completed->signed_device_list) == relay.text("signed_list_1"));
        CHECK(ap_test::toHex(completed->wrapped_user_key) == relay.text("wrapped_for_pc"));
        CHECK(ap_test::toHex(completed->user_public_key) == relay.text("user_public_key"));
        CHECK(pc.client->isRegistered());
        CHECK(pc.server->deviceState() == DeviceState::Registered);
        CHECK(pc.random.remaining() == 0);
        REQUIRE(relay.account() != nullptr);
        CHECK(ap_test::toHex(relay.account()->signed_list) == relay.text("signed_list_1"));
        checkFlow(fixture, reset ? "registration_reset" : "registration", relay.snapshot());
    }
};

}  // namespace

TEST_CASE("ap_control flow: registration (R1) with a wrong and a right code") {
    Scenario scenario;
    scenario.registration(false);
}

TEST_CASE("ap_control flow: registration that resets the account") {
    Scenario scenario;
    scenario.registration(true);
}

TEST_CASE("ap_control flow: registration expires") {
    Scenario s;
    Connection& pc = s.startRegistration();
    s.relay.expireRegistration(pc);
    REQUIRE(pc.last<RegistrationExpired>() != nullptr);
    CHECK_FALSE(pc.client->confirmRegistration(s.relay.text("registration_totp"), s.relay.now_ms).ok());
    checkFlow(s.fixture, "registration_expired", s.relay.snapshot());
}

TEST_CASE("ap_control flow: registration cancelled") {
    Scenario s;
    Connection& pc = s.startRegistration();
    REQUIRE(pc.client->cancelRegistration(s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(pc.last<RegistrationCancelled>() != nullptr);
    CHECK_FALSE(s.relay.hasRegistration(pc.peer->device_id));
    checkFlow(s.fixture, "registration_cancelled", s.relay.snapshot());
}

TEST_CASE("ap_control flow: registration throttled") {
    Scenario s;
    CommandResult throttled;
    throttled.status = CommandStatus::Throttled;
    throttled.retry_after = 900;
    throttled.limit = "registration_email";
    s.relay.override_next["start_registration"] = throttled;
    Connection& pc = s.startRegistration();
    const OperationFailed* failed = pc.last<OperationFailed>();
    REQUIRE(failed != nullptr);
    CHECK(failed->operation == MessageType::Register);
    CHECK(failed->error == ErrorInfo{ProtocolError::Throttled, 900});
    checkFlow(s.fixture, "registration_throttled", s.relay.snapshot());
}

TEST_CASE("ap_control flow: device add approved (R2)") {
    Scenario s;
    s.version4();
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    s.relay.at(500);
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    s.relay.at(540);
    Connection& mac = s.startDeviceAdd("mac");
    const DeviceAddRequested* requested = pc.last<DeviceAddRequested>();
    REQUIRE(requested != nullptr);
    CHECK(requested->device_name == "MacBook");
    CHECK(requested->new_device_id == mac.peer->device_id);
    // Obe zarizeni ukazuji stejny parovaci kod.
    CHECK(requested->pairing_code == mac.last<DeviceAddCodeReady>()->pairing_code);
    CHECK(requested->commitment);

    s.relay.at(550);
    s.claim(pc, mac, s.pairing());
    s.relay.at(560);
    REQUIRE(mac.client->confirmPairingCode(s.relay.now_ms).ok());
    REQUIRE(pc.client->confirmPairingSas(s.pairing(), s.relay.now_ms).ok());
    s.relay.at(600);
    // Verze 4: nejdriv zapeceteny ucet pro MacBook, po jeho podpisu (ap-ka/2) obaleni klice a schvaleni.
    pc.random.push(s.relay.bytes("account_seal_ephemeral_scalar"));
    pc.random.push(s.relay.bytes("wrap_ephemeral_scalar"));
    REQUIRE(pc.client->approveDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    CHECK(pc.random.remaining() == 0);
    CHECK(mac.random.remaining() == 0);

    const DeviceAddDecided* decided = pc.last<DeviceAddDecided>();
    REQUIRE(decided != nullptr);
    CHECK(decided->approved);
    REQUIRE(pc.last<DeviceListChanged>() != nullptr);
    CHECK(pc.last<DeviceListChanged>()->version == 2);
    const DeviceAddCompleted* completed = mac.last<DeviceAddCompleted>();
    REQUIRE(completed != nullptr);
    CHECK(ap_test::toHex(completed->signed_device_list) == s.relay.text("signed_list_2"));
    CHECK(ap_test::toHex(completed->wrapped_user_key) == s.relay.text("wrapped_for_mac"));
    CHECK(mac.client->isRegistered());
    CHECK(mac.server->deviceState() == DeviceState::Registered);
    CHECK_FALSE(s.relay.hasPairing(s.pairing()));
    checkFlow(s.fixture, "device_add_approved", s.relay.snapshot());
}

TEST_CASE("ap_control flow: device add rejected") {
    Scenario s;
    s.version4();
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    s.relay.at(500);
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    s.relay.at(540);
    Connection& mac = s.startDeviceAdd("mac");
    s.relay.at(600);
    REQUIRE(pc.client->rejectDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(pc.last<DeviceAddDecided>() != nullptr);
    CHECK_FALSE(pc.last<DeviceAddDecided>()->approved);
    const DeviceAddEnded* ended = mac.last<DeviceAddEnded>();
    REQUIRE(ended != nullptr);
    CHECK(ended->end == DeviceAddEnd::Rejected);
    CHECK_FALSE(mac.client->isRegistered());
    checkFlow(s.fixture, "device_add_rejected", s.relay.snapshot());
}

TEST_CASE("ap_control flow: device add expires") {
    Scenario s;
    s.version4();
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    s.relay.at(500);
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    s.relay.at(540);
    Connection& mac = s.startDeviceAdd("mac");
    s.relay.at(841);
    s.relay.expirePairing(s.pairing());
    REQUIRE(mac.last<DeviceAddEnded>() != nullptr);
    CHECK(mac.last<DeviceAddEnded>()->end == DeviceAddEnd::Expired);
    const DeviceAddResolvedElsewhere* resolved = pc.last<DeviceAddResolvedElsewhere>();
    REQUIRE(resolved != nullptr);
    CHECK(resolved->outcome == DeviceAddOutcome::Expired);
    CHECK_FALSE(resolved->resolved_by_device_id.has_value());
    // Zadost uz automat nezna.
    CHECK_FALSE(pc.client->approveDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    checkFlow(s.fixture, "device_add_expired", s.relay.snapshot());
}

TEST_CASE("ap_control flow: two computers, stale_list and signing again") {
    Scenario s;
    s.version4();
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_2"));
    relay.at(86000);
    Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
    relay.at(86340);
    Connection& notebook = s.startDeviceAdd("notebook");
    relay.at(86350);
    Connection& phone = s.startDeviceAdd("phone", "nonce_b_2");
    CHECK(pc.count<DeviceAddRequested>() == 2);
    CHECK(mac.count<DeviceAddRequested>() == 2);

    // PC otevre zadost Notebooku, MacBook zadost telefonu; druhy pocitac dostane device_add_claimed.
    relay.at(86360);
    s.claim(pc, notebook, relay.id16("pairing_id"));
    REQUIRE(mac.last<DeviceAddClaimedElsewhere>() != nullptr);
    relay.at(86370);
    s.claim(mac, phone, relay.id16("pairing_id_2"), "nonce_a_2");
    REQUIRE(pc.last<DeviceAddClaimedElsewhere>() != nullptr);
    relay.at(86380);
    REQUIRE(pc.client->confirmPairingSas(relay.id16("pairing_id"), relay.now_ms).ok());
    REQUIRE(mac.client->confirmPairingSas(relay.id16("pairing_id_2"), relay.now_ms).ok());

    relay.hold = true;
    relay.at(86400);
    pc.random.push(relay.bytes("account_seal_ephemeral_scalar"));
    pc.random.push(relay.bytes("notebook_wrap_ephemeral_scalar"));
    REQUIRE(pc.client->approveDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
    relay.pump();
    REQUIRE(pc.last<DeviceAddDecided>() != nullptr);
    relay.at(86410);
    mac.random.push(relay.bytes("account_seal_ephemeral_scalar_2"));
    REQUIRE(mac.client->approveDeviceAdd(relay.id16("pairing_id_2"), relay.now_ms).ok());
    relay.pump();
    // stale_list automat vyridi sam: ceka na device_list_update, uzivatele se znovu nepta.
    CHECK(mac.last<DeviceAddDecided>() == nullptr);
    CHECK(mac.last<OperationFailed>() == nullptr);

    relay.at(86420);
    relay.release();
    const DeviceAddDecided* decided = mac.last<DeviceAddDecided>();
    REQUIRE(decided != nullptr);
    CHECK(decided->pairing_id == relay.id16("pairing_id_2"));
    CHECK(mac.client->deviceList()->list().version == 4);
    CHECK(pc.client->deviceList()->list().version == 4);
    REQUIRE(mac.last<DeviceAddResolvedElsewhere>() != nullptr);
    CHECK(mac.last<DeviceAddResolvedElsewhere>()->resolved_by_device_id == pc.peer->device_id);

    relay.at(86500);
    REQUIRE(notebook.client->confirmPairingCode(relay.now_ms).ok());
    relay.pump();
    relay.at(86510);
    REQUIRE(phone.client->confirmPairingCode(relay.now_ms).ok());
    relay.pump();
    REQUIRE(notebook.last<DeviceAddCompleted>() != nullptr);
    CHECK(notebook.last<DeviceAddCompleted>()->wrapped_user_key.size() == secure::kWrappedUserKeySize);
    CHECK(notebook.client->deviceList()->list().version == 4);
    REQUIRE(phone.last<DeviceAddCompleted>() != nullptr);
    CHECK(phone.last<DeviceAddCompleted>()->wrapped_user_key.empty());
    CHECK(phone.client->isRegistered());
    CHECK(relay.account()->list.version == 4);
    CHECK(relay.account()->list.devices.size() == 4);
    CHECK(pc.random.remaining() == 0);
    CHECK(mac.random.remaining() == 0);
    checkFlow(s.fixture, "device_add_two_computers_stale_list", relay.snapshot());
}

TEST_CASE("ap_control flow: stale_list and signing again fails -> OperationFailed, not silence") {
    Scenario s;
    s.version4();
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_2"));
    relay.at(86000);
    Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
    relay.at(86340);
    Connection& notebook = s.startDeviceAdd("notebook");
    relay.at(86350);
    Connection& phone = s.startDeviceAdd("phone", "nonce_b_2");
    s.claim(pc, phone, relay.id16("pairing_id_2"), "nonce_a_2");
    s.claim(mac, notebook, relay.id16("pairing_id"));
    REQUIRE(pc.client->confirmPairingSas(relay.id16("pairing_id_2"), relay.now_ms).ok());
    REQUIRE(mac.client->confirmPairingSas(relay.id16("pairing_id"), relay.now_ms).ok());

    relay.hold = true;
    relay.at(86400);
    pc.random.push(relay.bytes("account_seal_ephemeral_scalar_2"));
    REQUIRE(pc.client->approveDeviceAdd(relay.id16("pairing_id_2"), relay.now_ms).ok());   // telefon: bez obaleni
    relay.pump();
    relay.at(86410);
    // Mac schvaluje pocitac: obaleni klice spotrebuje jediny pripraveny skalar. Znovupodepsani po
    // stale_list uz zadny nema - podpis selze.
    mac.random.push(relay.bytes("account_seal_ephemeral_scalar"));
    mac.random.push(relay.bytes("notebook_wrap_ephemeral_scalar"));
    REQUIRE(mac.client->approveDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
    relay.pump();
    CHECK(mac.last<OperationFailed>() == nullptr);   // stale_list: zatim ceka na device_list_update

    relay.at(86420);
    relay.release();
    const OperationFailed* failed = mac.last<OperationFailed>();
    REQUIRE(failed != nullptr);
    CHECK(failed->operation == MessageType::DeviceAddApprove);
    CHECK(failed->error.code == ProtocolError::StaleList);
    const auto pairing_id = relay.id16("pairing_id");
    CHECK(failed->id == std::vector<uint8_t>(pairing_id.begin(), pairing_id.end()));
    // Zadost je ukoncena: dalsi schvaleni teze zadosti automat odmitne.
    CHECK_FALSE(mac.client->approveDeviceAdd(relay.id16("pairing_id"), relay.now_ms).ok());
}

TEST_CASE("ap_control flow: connect and incoming_session, then peer_offline") {
    Scenario s;
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_2"));
    relay.at(700);
    Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
    REQUIRE(pc.client->connect(mac.peer->device_id, "shell", relay.now_ms).ok());
    relay.pump();
    const ConnectAccepted* accepted = pc.last<ConnectAccepted>();
    REQUIRE(accepted != nullptr);
    CHECK(accepted->session_id == relay.id16("session_id"));
    CHECK(ap_test::toHex(accepted->session_token) == relay.text("caller_token"));
    CHECK(accepted->target_device_id == mac.peer->device_id);
    const IncomingSessionReceived* incoming = mac.last<IncomingSessionReceived>();
    REQUIRE(incoming != nullptr);
    CHECK(incoming->from_device_id == pc.peer->device_id);
    CHECK(ap_test::toHex(incoming->session_token) == relay.text("target_token"));

    // Cil mimo seznam a vlastni zarizeni automat odmitne bez zpravy.
    CHECK(pc.client->connect(relay.peer("notebook").device_id, "shell", relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(pc.client->connect(pc.peer->device_id, "shell", relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK_FALSE(pc.client->connect(mac.peer->device_id, "Ap", relay.now_ms).ok());

    mac.client->close();
    relay.pump();
    CHECK(mac.client->closeReason() == CloseReason::Local);
    CHECK(mac.server->closeReason() == CloseReason::ByeShutdown);
    REQUIRE(pc.client->connect(mac.peer->device_id, "shell", relay.now_ms).ok());
    relay.pump();
    const OperationFailed* failed = pc.last<OperationFailed>();
    REQUIRE(failed != nullptr);
    CHECK(failed->operation == MessageType::Connect);
    CHECK(failed->error.code == ProtocolError::PeerOffline);
    checkFlow(s.fixture, "connect", relay.snapshot());
}

TEST_CASE("ap_control flow: pending after an outage") {
    Scenario s;
    s.version4();
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_1"));
    relay.at(500);
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    relay.at(540);
    Connection& mac = s.startDeviceAdd("mac");
    relay.at(550);
    s.claim(pc, mac, s.pairing());
    relay.at(560);
    REQUIRE(mac.client->confirmPairingCode(relay.now_ms).ok());
    REQUIRE(pc.client->confirmPairingSas(s.pairing(), relay.now_ms).ok());
    // MacBook podepise dohodovy klic pro ucet, PC schvali; vysledek MacBooku relay doruci az po vypadku.
    relay.hold = true;
    relay.at(600);
    pc.random.push(relay.bytes("account_seal_ephemeral_scalar"));
    pc.random.push(relay.bytes("wrap_ephemeral_scalar"));
    REQUIRE(pc.client->approveDeviceAdd(s.pairing(), relay.now_ms).ok());
    relay.pump();
    REQUIRE(pc.last<DeviceAddDecided>() != nullptr);
    CHECK(pc.last<DeviceAddDecided>()->approved);
    relay.drop(mac);
    CHECK(mac.client->closeReason() == CloseReason::Network);
    relay.release();
    CHECK(mac.last<DeviceAddCompleted>() == nullptr);

    // Nove spojeni nezna nonce_b ani podpis tohoto parovani: schvalenou zadost z pending zahodi.
    relay.at(660);
    Connection& again = relay.open("mac-2", "mac");
    const HelloCompleted* hello = again.last<HelloCompleted>();
    REQUIRE(hello != nullptr);
    CHECK(hello->device_state == DeviceState::Unregistered);
    REQUIRE(hello->pending.has_value());
    CHECK(hello->pending->state == PendingState::Approved);
    const DeviceAddEnded* ended = again.last<DeviceAddEnded>();
    REQUIRE(ended != nullptr);
    CHECK(ended->end == DeviceAddEnd::Discarded);
    CHECK(ended->discard_reason == "commitment_lost");
    CHECK(again.last<DeviceAddCompleted>() == nullptr);
    CHECK_FALSE(again.client->isRegistered());
    CHECK(again.server->deviceState() == DeviceState::Unregistered);
    checkFlow(s.fixture, "pending_after_outage", relay.snapshot());
}
