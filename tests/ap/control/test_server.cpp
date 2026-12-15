// @component ap_control-tests
// @purpose   Test ControlServer proti rucnimu zarizeni: ktera zprava je kdy dovolena, kroky brany, kontrola vysledku prikazu, casovace, fronta a vadne zpravy.
// @depends   ap_control, ap_secure
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/control/control_server.h>
#include <ithaca/ap/secure/relay_channel.h>
#include <ithaca/ap/secure/signatures.h>

#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap;
using namespace ithaca::ap::control;
using ap_test::hexArray;
using ap_test::hexBytes;

namespace {

// Rucni zarizeni: obal relay z knihovny, ridici zpravy posila test sam (i ty, ktere by
// ControlClient nikdy neposlal).
struct RawDevice {
    io::Json                                    fixture = ap_test::loadFixture("control-flows.json");
    const io::Json&                             world = fixture.at("world");
    ap_test::EventLog                        log;
    std::unique_ptr<crypto::SoftwareDeviceKeys> keys;
    secure::QueuedRandomSource                  random;
    std::vector<uint8_t>                        service_private_key = hexBytes(world.at("service_private_key"));
    std::unique_ptr<secure::RelayChannelClient> channel;
    std::unique_ptr<ControlServer>              server;
    uint64_t                                    now = 0;
    uint32_t                                    next_request_id = 1;
    DeviceInfo                                  info;

    explicit RawDevice(const char* device = "pc", ControlTiming timing = {}, bool handshake = true) {
        now = world.at("time").get<uint64_t>() * 1000;
        const io::Json& described = world.at("devices").at(device);
        keys = ap_test::deviceKeys(described);
        info.device_name = described.at("device_info").at("device_name").get<std::string>();
        info.os_account = described.at("device_info").at("os_account").get<std::string>();
        info.os_version = described.at("device_info").at("os_version").get<std::string>();
        info.ap_version = "1.0.0";
        random.push(hexBytes(described.at("noise_ephemeral_private_key")));

        secure::RelayChannelClient::Config client;
        client.service_key = hexArray<32>(world.at("service_key"));
        client.device_keys = keys.get();
        client.random = &random;
        channel = secure::RelayChannelClient::create(client, now).take();

        ControlServer::Config config;
        config.service_private_key = service_private_key;
        config.logger = &log.logger;
        config.node = "1";
        config.client_address = described.at("client_address").get<std::string>();
        config.timing = timing;
        auto created = ControlServer::create(config, now);
        REQUIRE_MESSAGE(created.ok(), errorText(created.error()));
        server = created.take();
        if (handshake) {
            flush();
            flush();
            REQUIRE(server->isAuthenticated());
            REQUIRE(channel->state() == secure::ChannelState::Open);
        }
    }

    void flush() {
        const std::vector<uint8_t> to_relay = channel->takeOutput();
        if (!to_relay.empty()) (void)server->receive(to_relay, now);
        const std::vector<uint8_t> to_device = server->takeOutput();
        if (!to_device.empty()) (void)channel->receive(to_device, now);
    }

    void sendRaw(const std::vector<uint8_t>& plaintext) {
        REQUIRE(channel->sendMessage(plaintext).ok());
        flush();
    }
    uint32_t send(RequestBody body) {
        Request request;
        request.request_id = next_request_id++;
        request.body = std::move(body);
        const auto encoded = encodeRequest(request);
        REQUIRE_MESSAGE(encoded.ok(), errorText(encoded.error()));
        sendRaw(encoded.value());
        return request.request_id;
    }

    // Zpravy, ktere relay poslal od minula.
    std::vector<DecodedMessage> received() {
        flush();
        std::vector<DecodedMessage> messages;
        for (const std::vector<uint8_t>& plaintext : channel->takeMessages()) {
            messages.push_back(decodeMessage(plaintext));
            REQUIRE(messages.back().failure == DecodeFailure::None);
        }
        return messages;
    }
    // Jedina zprava od minula musi byt chyba s danym kodem na dany pozadavek.
    void expectError(uint32_t request_id, ProtocolError code, uint32_t retry_after = 0) {
        const std::vector<DecodedMessage> messages = received();
        REQUIRE(messages.size() == 1);
        REQUIRE(messages[0].kind == MessageKind::Response);
        CHECK(messages[0].response.reply_to == request_id);
        REQUIRE(messages[0].response.is_error);
        CHECK(std::string(protocolErrorName(messages[0].response.error.code)) == protocolErrorName(code));
        CHECK(messages[0].response.error.retry_after == retry_after);
    }
    // Jedina zprava od minula musi byt uspesny vysledek na dany pozadavek.
    ResultBody expectResult(uint32_t request_id, MessageType type) {
        const std::vector<DecodedMessage> messages = received();
        REQUIRE(messages.size() >= 1);
        REQUIRE(messages[0].kind == MessageKind::Response);
        CHECK(messages[0].response.reply_to == request_id);
        REQUIRE_FALSE(messages[0].response.is_error);
        auto result = decodeResult(type, messages[0].response.result);
        REQUIRE(result.ok());
        return result.take();
    }
    // Prave jeden novy prikaz, ktery ceka na vysledek.
    ServerCommand command() {
        const std::vector<ServerCommand> commands = server->takeCommands();
        REQUIRE(commands.size() == 1);
        REQUIRE(commands[0].awaits_result);
        return commands[0];
    }
    void noCommand() { CHECK(server->takeCommands().empty()); }
    void complete(const ServerCommand& command, const CommandResult& result = {}) {
        const Status status = server->complete(command.id, result, now);
        REQUIRE_MESSAGE(status.ok(), commandName(command.body) << ": " << errorText(status));
        flush();
    }

    Hello helloMessage(std::string realm = "ap") const {
        Hello hello;
        hello.realm = std::move(realm);
        hello.device_info = info;
        return hello;
    }
    // hello neregistrovaneho zarizeni az po odpoved.
    void helloUnregistered() {
        const uint32_t id = send(helloMessage());
        complete(command());
        complete(command());
        const HelloResult result = std::get<HelloResult>(expectResult(id, MessageType::Hello));
        CHECK(result.device_state == DeviceState::Unregistered);
    }
    // hello zarizeni, ktere relay zna jako clena uctu se seznamem `list` (klic sveta).
    void helloRegistered(const char* list) {
        Hello hello = helloMessage();
        hello.device_list = hexBytes(world.at(list));
        const uint32_t id = send(hello);
        CommandResult found;
        found.account = ServerAccount{world.at("user_id").get<std::string>(), hexArray<65>(world.at("user_public_key")),
                                      hexBytes(world.at(list))};
        complete(command(), found);
        complete(command());
        const std::vector<DecodedMessage> messages = received();
        REQUIRE(messages.size() == 2);
        CHECK(messages[0].response.reply_to == id);
        // Po hello dostane registrovane zarizeni seznam, ktery relay drzi.
        REQUIRE(messages[1].kind == MessageKind::Notification);
        CHECK(std::get<DeviceListUpdate>(messages[1].notification).device_list == hexBytes(world.at(list)));
        CHECK(server->deviceState() == DeviceState::Registered);
    }

    Id16 id16(const char* key) const { return hexArray<16>(world.at(key)); }
    bool logged(const std::string& part) const {
        for (const ap_test::LoggedEvent& event : log.events) {
            if (event.message.find(part) != std::string::npos) return true;
        }
        return false;
    }
    DeviceAddPending pendingFor(const char* device, const Id16& pairing_id) const {
        const io::Json& described = world.at("devices").at(device);
        auto other = ap_test::deviceKeys(described);
        DeviceAddPending pending;
        pending.pairing_id = pairing_id;
        pending.device_name = described.at("device_info").at("device_name").get<std::string>();
        pending.device_class = described.at("device_info").at("device_class").get<std::string>() == "phone" ? DeviceClass::Phone
                                                                                                             : DeviceClass::Computer;
        pending.signing_key = other->signingPublicKey();
        pending.key_agreement_key = other->keyAgreementPublicKey();
        pending.key_agreement_signature = secure::signKeyAgreementKey(*other).value();
        pending.requested_at = now / 1000;
        pending.expires_at = now / 1000 + 300;
        pending.client_address = described.at("client_address").get<std::string>();
        return pending;
    }
};

Register registerMessage(const RawDevice& device) {
    return Register{"tomas@firma.cz", device.info.device_name, DeviceClass::Computer, "ap"};
}

}  // namespace

TEST_CASE("ap_control server: nothing but hello is allowed before hello") {
    RawDevice device;
    device.expectError(device.send(registerMessage(device)), ProtocolError::NotAllowed);
    device.expectError(device.send(Connect{DeviceId{}, "apssh"}), ProtocolError::NotAllowed);
    device.noCommand();
    CHECK_FALSE(device.server->helloDone());
    // Oznameni pred hello relay poslat nesmi.
    CHECK_FALSE(device.server->notify(RegisterExpired{}).ok());
}

TEST_CASE("ap_control server: hello - unknown realm, version, repeated hello") {
    RawDevice device;
    SUBCASE("unknown realm") {
        const uint32_t id = device.send(device.helloMessage("jinde"));
        const ServerCommand lookup = device.command();
        CHECK(std::get<LookupDevice>(lookup.body).realm == "jinde");
        CommandResult unknown;
        unknown.status = CommandStatus::RealmUnknown;
        device.complete(lookup, unknown);
        device.expectError(id, ProtocolError::RealmUnknown);
        CHECK(device.logged("\"event\":\"hello_rejected\""));
        CHECK_FALSE(device.server->helloDone());
        // Zarizeni smi poslat hello znovu.
        device.helloUnregistered();
        CHECK(device.server->helloDone());
    }
    SUBCASE("no common version of control messages") {
        Hello hello = device.helloMessage();
        hello.protocol_versions = {7, 9};
        const uint32_t id = device.send(hello);
        device.complete(device.command());
        device.expectError(id, ProtocolError::VersionIncompatible);
        device.noCommand();
        CHECK(device.logged("\"outcome\":\"version_incompatible\""));
    }
    SUBCASE("hello may come again, but not with another realm") {
        device.helloUnregistered();
        device.helloUnregistered();
        device.expectError(device.send(device.helloMessage("jinde")), ProtocolError::Invalid);
        device.noCommand();
    }
    SUBCASE("storage failure") {
        const uint32_t id = device.send(device.helloMessage());
        CommandResult unavailable;
        unavailable.status = CommandStatus::Unavailable;
        device.complete(device.command(), unavailable);
        device.expectError(id, ProtocolError::Unavailable, 5);
    }
}

TEST_CASE("ap_control server: which request is allowed in which state") {
    SUBCASE("unregistered device") {
        RawDevice device;
        device.helloUnregistered();
        device.expectError(device.send(Connect{DeviceId{}, "apssh"}), ProtocolError::NotAllowed);
        device.expectError(device.send(DeviceAddReject{Id16{}}), ProtocolError::NotAllowed);
        DeviceAddApprove approve;
        approve.device_list = hexBytes(device.world.at("signed_list_2"));
        device.expectError(device.send(approve), ProtocolError::NotAllowed);
        device.noCommand();
        // Oznameni pro registrovana zarizeni sem relay poslat nesmi.
        CHECK_FALSE(device.server->notify(device.pendingFor("mac", device.id16("pairing_id"))).ok());
        CHECK_FALSE(device.server->notify(DeviceListUpdate{hexBytes(device.world.at("signed_list_1"))}).ok());
        CHECK(device.server->notify(RegisterExpired{device.id16("registration_id")}).ok());
    }
    SUBCASE("registered device") {
        RawDevice device;
        device.helloRegistered("signed_list_1");
        device.expectError(device.send(registerMessage(device)), ProtocolError::NotAllowed);
        device.expectError(device.send(RegisterConfirm{Id16{}, "492817"}), ProtocolError::NotAllowed);
        device.expectError(device.send(RegisterCancel{Id16{}}), ProtocolError::NotAllowed);
        DeviceAddRequest add;
        add.email = "tomas@firma.cz";
        add.device_name = device.info.device_name;
        add.key_agreement_key = device.keys->keyAgreementPublicKey();
        add.key_agreement_signature = secure::signKeyAgreementKey(*device.keys).value();
        device.expectError(device.send(add), ProtocolError::NotAllowed);
        device.expectError(device.send(DeviceAddConfirm{Id16{}, "305561"}), ProtocolError::NotAllowed);
        device.noCommand();
        CHECK_FALSE(device.server->notify(RegisterExpired{}).ok());
        CHECK_FALSE(device.server->notify(Bye{ByeReason::Revoked}).ok());
        // hello smi prijit znovu.
        device.helloRegistered("signed_list_1");
    }
}

TEST_CASE("ap_control server: an account cannot be created without the confirmed code") {
    RawDevice device;
    device.helloUnregistered();
    AccountInit init;
    init.user_public_key = hexArray<65>(device.world.at("user_public_key"));
    init.device_list = hexBytes(device.world.at("signed_list_1"));
    const Id16 registration_id = device.id16("registration_id");

    // Bez registrace.
    device.expectError(device.send(init), ProtocolError::Expired);
    device.noCommand();

    uint32_t id = device.send(registerMessage(device));
    ServerCommand start = device.command();
    CHECK(std::get<StartRegistration>(start.body).email == "tomas@firma.cz");
    CommandResult created;
    created.id = registration_id;
    created.registration_code = "7319";
    created.expires_at = device.now / 1000 + 1800;
    device.complete(start, created);
    CHECK(std::get<RegisterResult>(device.expectResult(id, MessageType::Register)).registration_code == "7319");

    // E-mail jeste neni potvrzeny: kod relay vubec neoveruje a ucet nejde zalozit.
    device.expectError(device.send(RegisterConfirm{registration_id, "492817"}), ProtocolError::NotAllowed);
    device.expectError(device.send(init), ProtocolError::Expired);
    device.noCommand();

    REQUIRE(device.server->notify(RegisterEmailConfirmed{registration_id, device.now / 1000 + 300}).ok());
    (void)device.received();
    // Cizi registration_id.
    device.expectError(device.send(RegisterConfirm{device.id16("pairing_id"), "492817"}), ProtocolError::Expired);

    id = device.send(RegisterConfirm{registration_id, "000000"});
    ServerCommand verify = device.command();
    CHECK(std::get<VerifyRegistrationCode>(verify.body).totp_code == "000000");
    CommandResult bad;
    bad.status = CommandStatus::BadCode;
    device.complete(verify, bad);
    device.expectError(id, ProtocolError::BadCode);
    // Spatny kod = krok brany neprosel.
    device.expectError(device.send(init), ProtocolError::Expired);
    device.noCommand();

    id = device.send(RegisterConfirm{registration_id, "492817"});
    verify = device.command();
    SUBCASE("the result must carry a valid user_id") {
        CHECK(device.server->complete(verify.id, CommandResult{}, device.now).code == ErrorCode::InvalidArgument);
        // Prikaz dal ceka na platny vysledek.
        CommandResult confirmed;
        confirmed.user_id = device.world.at("user_id").get<std::string>();
        device.complete(verify, confirmed);
        CHECK(std::get<RegisterConfirmResult>(device.expectResult(id, MessageType::RegisterConfirm)).user_id == confirmed.user_id);
    }
    SUBCASE("account_init: the list must be the first list of this device") {
        CommandResult confirmed;
        confirmed.user_id = device.world.at("user_id").get<std::string>();
        device.complete(verify, confirmed);
        (void)device.received();

        AccountInit foreign = init;
        foreign.device_list = hexBytes(device.world.at("signed_list_2"));   // verze 2, dve zarizeni
        device.expectError(device.send(foreign), ProtocolError::Invalid);
        AccountInit other_key = init;
        other_key.user_public_key = device.keys->signingPublicKey();        // seznam je podepsany jinym klicem
        device.expectError(device.send(other_key), ProtocolError::Invalid);
        device.noCommand();

        id = device.send(init);
        const ServerCommand create = device.command();
        const CreateAccount& account = std::get<CreateAccount>(create.body);
        CHECK(account.version == 1);
        CHECK(account.user_id == confirmed.user_id);
        CHECK(account.signed_device_list == init.device_list);
        device.complete(create);
        (void)device.expectResult(id, MessageType::AccountInit);
        CHECK(device.server->deviceState() == DeviceState::Registered);
        CHECK(device.server->userId() == confirmed.user_id);
        CHECK(device.logged("\"event\":\"account_created\""));
        // Registrovane zarizeni uz `register` poslat nesmi.
        device.expectError(device.send(registerMessage(device)), ProtocolError::NotAllowed);
    }
    SUBCASE("register must describe this device") {
        Register other = registerMessage(device);
        other.device_name = "Jiny-pocitac";
        // (odpoved na register_confirm jeste ceka; pozadavky se vyrizuji po jednom)
        const uint32_t late = device.send(other);
        device.noCommand();
        CommandResult expired;
        expired.status = CommandStatus::Expired;
        device.complete(verify, expired);
        const std::vector<DecodedMessage> messages = device.received();
        REQUIRE(messages.size() == 2);
        CHECK(messages[0].response.error.code == ProtocolError::Expired);
        CHECK(messages[1].response.reply_to == late);
        CHECK(messages[1].response.error.code == ProtocolError::Invalid);
    }
}

TEST_CASE("ap_control server: results of commands are checked") {
    RawDevice device;
    device.helloUnregistered();
    const uint32_t id = device.send(registerMessage(device));
    const ServerCommand start = device.command();
    CHECK(device.server->complete(start.id + 5, CommandResult{}, device.now).code == ErrorCode::InvalidArgument);
    CommandResult wrong;
    wrong.status = CommandStatus::PeerOffline;   // start_registration takovy stav nezna
    CHECK(device.server->complete(start.id, wrong, device.now).code == ErrorCode::InvalidArgument);
    wrong.status = CommandStatus::Throttled;
    wrong.limit = "nejaky";
    CHECK(device.server->complete(start.id, wrong, device.now).code == ErrorCode::InvalidArgument);
    CommandResult no_code;                       // Ok bez registration_code
    CHECK(device.server->complete(start.id, no_code, device.now).code == ErrorCode::InvalidArgument);
    CHECK(device.received().empty());

    SUBCASE("throttled defaults") {
        CommandResult throttled;
        throttled.status = CommandStatus::Throttled;
        throttled.retry_after = 120;
        device.complete(start, throttled);
        device.expectError(id, ProtocolError::Throttled, 120);
        CHECK(device.logged("\"step\":\"register\",\"email_hint\":\"t***@firma.cz\",\"limit\":\"registration_address\""));
    }
    SUBCASE("realm full") {
        CommandResult full;
        full.status = CommandStatus::RealmFull;
        device.complete(start, full);
        device.expectError(id, ProtocolError::RealmFull);
        CHECK(device.logged("\"outcome\":\"realm_full\""));
    }
    SUBCASE("e-mail could not be sent") {
        CommandResult failed;
        failed.status = CommandStatus::EmailFailed;
        failed.id = device.id16("registration_id");
        device.complete(start, failed);
        device.expectError(id, ProtocolError::Unavailable, 60);
        CHECK(device.logged("\"event\":\"email_failed\""));
        CHECK(device.logged("\"outcome\":\"email_failed\""));
        // Registrace nevznikla.
        device.expectError(device.send(RegisterConfirm{device.id16("registration_id"), "492817"}), ProtocolError::Expired);
    }
    SUBCASE("a command is completed once") {
        CommandResult full;
        full.status = CommandStatus::RealmLocked;
        device.complete(start, full);
        CHECK(device.server->complete(start.id, full, device.now).code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("ap_control server: device add request must be signed by the device") {
    RawDevice device("mac");
    device.helloUnregistered();
    DeviceAddRequest add;
    add.email = "tomas@firma.cz";
    add.device_name = device.info.device_name;
    add.key_agreement_key = device.keys->keyAgreementPublicKey();
    add.key_agreement_signature = secure::signKeyAgreementKey(*device.keys).value();

    DeviceAddRequest forged = add;
    forged.key_agreement_key = device.keys->signingPublicKey();   // jiny klic, podpis na nej nesedi
    device.expectError(device.send(forged), ProtocolError::Invalid);
    device.noCommand();

    uint32_t id = device.send(add);
    const ServerCommand start = device.command();
    CHECK(std::get<StartDeviceAdd>(start.body).signing_key == device.keys->signingPublicKey());
    CommandResult created;
    created.id = device.id16("pairing_id");
    created.expires_at = device.now / 1000 + 300;
    device.complete(start, created);
    (void)device.expectResult(id, MessageType::DeviceAddRequest);

    id = device.send(DeviceAddConfirm{created.id, "305561"});
    const ServerCommand verify = device.command();
    SUBCASE("no computer of the account is online") {
        CommandResult offline;
        offline.status = CommandStatus::PeerOffline;
        device.complete(verify, offline);
        device.expectError(id, ProtocolError::PeerOffline);
    }
    SUBCASE("too many wrong codes") {
        CommandResult throttled;
        throttled.status = CommandStatus::Throttled;
        throttled.retry_after = 900;
        device.complete(verify, throttled);
        device.expectError(id, ProtocolError::Throttled, 900);
        CHECK(device.logged("\"step\":\"confirm\",\"email_hint\":\"t***@firma.cz\",\"limit\":\"totp\""));
    }
    SUBCASE("code accepted; the code cannot be sent twice") {
        CommandResult accepted;
        accepted.user_id = device.world.at("user_id").get<std::string>();
        accepted.user_public_key = hexArray<65>(device.world.at("user_public_key"));
        device.complete(verify, accepted);
        (void)device.expectResult(id, MessageType::DeviceAddConfirm);
        device.expectError(device.send(DeviceAddConfirm{created.id, "305561"}), ProtocolError::NotAllowed);
        // Vysledek pridani: zarizeni zustava neregistrovane, dokud neposle hello se seznamem.
        DeviceAddResult result;
        result.pairing_id = created.id;
        result.outcome = DeviceAddOutcome::Approved;
        result.device_list = hexBytes(device.world.at("signed_list_2"));
        result.wrapped_user_key = hexBytes(device.world.at("wrapped_for_mac"));
        REQUIRE(device.server->notify(result).ok());
        (void)device.received();
        CHECK(device.server->deviceState() == DeviceState::Unregistered);
        device.expectError(device.send(Connect{DeviceId{}, "apssh"}), ProtocolError::NotAllowed);
    }
}

TEST_CASE("ap_control server: approval is checked on the connection") {
    RawDevice device;
    device.helloRegistered("signed_list_1");
    const Id16 pairing_id = device.id16("pairing_id");
    DeviceAddApprove approve;
    approve.pairing_id = pairing_id;
    approve.device_list = hexBytes(device.world.at("signed_list_2"));
    approve.wrapped_user_key = hexBytes(device.world.at("wrapped_for_mac"));

    // Zadost, kterou tento pocitac nedostal.
    device.expectError(device.send(approve), ProtocolError::Expired);
    device.expectError(device.send(DeviceAddReject{pairing_id}), ProtocolError::Expired);
    device.noCommand();

    REQUIRE(device.server->notify(device.pendingFor("mac", pairing_id)).ok());
    (void)device.received();

    SUBCASE("a computer gets the wrapped key, a phone does not") {
        DeviceAddApprove without = approve;
        without.wrapped_user_key.clear();
        device.expectError(device.send(without), ProtocolError::Invalid);
        device.noCommand();
    }
    SUBCASE("the list must be a newer version that contains the new device") {
        DeviceAddApprove same = approve;
        same.device_list = hexBytes(device.world.at("signed_list_1"));
        device.expectError(device.send(same), ProtocolError::StaleList);
        device.noCommand();
    }
    SUBCASE("approved: the command carries what the relay stores") {
        const uint32_t id = device.send(approve);
        const ServerCommand command = device.command();
        const ApproveDeviceAdd& stored = std::get<ApproveDeviceAdd>(command.body);
        CHECK(stored.version == 2);
        CHECK(stored.new_device_id == hexArray<32>(device.world.at("devices").at("mac").at("device_id")));
        CHECK(stored.removed_device_ids.empty());
        CHECK(stored.wrapped_user_key == approve.wrapped_user_key);
        CHECK(stored.list_hash != stored.held_list_hash);
        device.complete(command);
        (void)device.expectResult(id, MessageType::DeviceAddApprove);
        CHECK(device.logged("\"event\":\"device_added\""));
        // Podruhe uz zadost neexistuje.
        device.expectError(device.send(DeviceAddReject{pairing_id}), ProtocolError::Expired);
    }
    SUBCASE("resolved by another computer") {
        REQUIRE(device.server->notify(DeviceAddResolved{pairing_id, DeviceAddOutcome::Rejected, DeviceId{}}).ok());
        (void)device.received();
        device.expectError(device.send(approve), ProtocolError::AlreadyResolved);
        device.expectError(device.send(DeviceAddReject{pairing_id}), ProtocolError::AlreadyResolved);
        device.noCommand();
    }
    SUBCASE("expired by time") {
        device.now += 301 * 1000;
        device.expectError(device.send(approve), ProtocolError::Expired);
        device.noCommand();
    }
    SUBCASE("rejected") {
        const uint32_t id = device.send(DeviceAddReject{pairing_id});
        const ServerCommand command = device.command();
        CHECK(std::get<RejectDeviceAdd>(command.body).pairing_id == pairing_id);
        device.complete(command);
        (void)device.expectResult(id, MessageType::DeviceAddReject);
    }
}

TEST_CASE("ap_control server: connect to self is invalid, outside the account not allowed") {
    RawDevice device;
    device.helloRegistered("signed_list_2");
    device.expectError(device.send(Connect{device.server->deviceId(), "apssh"}), ProtocolError::Invalid);
    // Cil mimo seznam uctu: knihovna sama neodmita, relay rozhodne podle hran mezi ucty (kontakty).
    const uint32_t foreign_id = device.send(Connect{hexArray<32>(device.world.at("devices").at("notebook").at("device_id")), "apssh"});
    const ServerCommand foreign = device.command();
    CHECK_FALSE(std::get<OpenSession>(foreign.body).in_account);
    CommandResult no_edge;
    no_edge.status = CommandStatus::NotAllowed;
    device.complete(foreign, no_edge);
    device.expectError(foreign_id, ProtocolError::NotAllowed);
    device.noCommand();
    const uint32_t id = device.send(Connect{hexArray<32>(device.world.at("devices").at("mac").at("device_id")), "apssh"});
    const ServerCommand open = device.command();
    CHECK(std::get<OpenSession>(open.body).application == "apssh");
    SUBCASE("target has the role client") {
        CommandResult refused;
        refused.status = CommandStatus::NotAllowed;
        device.complete(open, refused);
        device.expectError(id, ProtocolError::NotAllowed);
    }
    SUBCASE("accepted") {
        CommandResult accepted;
        accepted.id = device.id16("session_id");
        accepted.session_token = hexArray<32>(device.world.at("caller_token"));
        accepted.leg_node = "1";
        device.complete(open, accepted);
        CHECK(std::get<ConnectResult>(device.expectResult(id, MessageType::Connect)).leg_node == "1");
    }
    SUBCASE("leg_node outside the schema is refused before it reaches the wire") {
        CommandResult accepted;
        accepted.leg_node = "Uzel 1";
        CHECK(device.server->complete(open.id, accepted, device.now).code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("ap_control server: hello with a newer list stores it") {
    RawDevice device;
    Hello hello = device.helloMessage();
    hello.device_list = hexBytes(device.world.at("signed_list_2"));
    const uint32_t id = device.send(hello);
    CommandResult found;
    found.account = ServerAccount{device.world.at("user_id").get<std::string>(), hexArray<65>(device.world.at("user_public_key")),
                                  hexBytes(device.world.at("signed_list_1"))};
    device.complete(device.command(), found);
    const ServerCommand store = device.command();
    CHECK(std::get<StoreDeviceList>(store.body).version == 2);
    SUBCASE("stored") {
        device.complete(store);
        const ServerCommand ready = device.command();
        CHECK(std::get<SessionReady>(ready.body).list_changed);
        device.complete(ready);
        const std::vector<DecodedMessage> messages = device.received();
        REQUIRE(messages.size() == 2);
        CHECK(messages[0].response.reply_to == id);
        CHECK(std::get<DeviceListUpdate>(messages[1].notification).device_list == hello.device_list);
        CHECK(device.logged("\"event\":\"device_list_stored\""));
    }
    SUBCASE("the relay meanwhile holds another list") {
        CommandResult stale;
        stale.status = CommandStatus::StaleList;
        device.complete(store, stale);
        const ServerCommand ready = device.command();
        CHECK_FALSE(std::get<SessionReady>(ready.body).list_changed);
        device.complete(ready);
        const std::vector<DecodedMessage> messages = device.received();
        REQUIRE(messages.size() == 2);
        CHECK(std::get<DeviceListUpdate>(messages[1].notification).device_list == hexBytes(device.world.at("signed_list_1")));
    }
}

TEST_CASE("ap_control server: a device the account no longer lists is unregistered") {
    RawDevice device("notebook");
    Hello hello = device.helloMessage();
    hello.device_list = hexBytes(device.world.at("signed_list_2"));
    const uint32_t id = device.send(hello);
    // Relay zarizeni v zadnem uctu nenasel.
    device.complete(device.command());
    const ServerCommand ready = device.command();
    CHECK(std::get<SessionReady>(ready.body).user_id.empty());
    device.complete(ready);
    const std::vector<DecodedMessage> messages = device.received();
    REQUIRE(messages.size() == 1);
    CHECK(std::get<HelloResult>(decodeResult(MessageType::Hello, messages[0].response.result).value()).device_state ==
          DeviceState::Unregistered);
    CHECK(messages[0].response.reply_to == id);
}

TEST_CASE("ap_control server: timers") {
    SUBCASE("handshake limit of 30 s") {
        RawDevice device("pc", {}, false);
        device.server->tick(device.now + 29000);
        CHECK_FALSE(device.server->isClosed());
        device.server->tick(device.now + 30001);
        CHECK(device.server->isClosed());
        CHECK(device.server->closeReason() == CloseReason::HandshakeFailed);
        CHECK(device.logged("\"event\":\"relay_handshake_rejected\""));
        CHECK(device.logged("\"reason\":\"timeout\""));
        const std::vector<ServerCommand> commands = device.server->takeCommands();
        REQUIRE(commands.size() == 1);
        CHECK(std::holds_alternative<CloseTransport>(commands[0].body));
        CHECK(device.server->nextWakeMs() == 0);
    }
    SUBCASE("ping after 25 s, presence refreshed by the reply") {
        RawDevice device;
        device.helloRegistered("signed_list_1");
        CHECK(device.server->nextWakeMs() == device.now + 25000);
        device.now += 25000;
        device.server->tick(device.now);
        const std::vector<DecodedMessage> messages = device.received();
        REQUIRE(messages.size() == 1);
        REQUIRE(messages[0].kind == MessageKind::Request);
        CHECK(std::holds_alternative<Ping>(messages[0].request.body));
        device.sendRaw(encodeResult(messages[0].request.request_id, EmptyResult{}).value());
        std::vector<ServerCommand> commands = device.server->takeCommands();
        REQUIRE(commands.size() == 1);
        CHECK(std::holds_alternative<RefreshPresence>(commands[0].body));
        CHECK_FALSE(commands[0].awaits_result);
        // Ping od zarizeni: odpoved hned a obnova pritomnosti.
        const uint32_t id = device.send(Ping{});
        (void)device.expectResult(id, MessageType::Ping);
        commands = device.server->takeCommands();
        REQUIRE(commands.size() == 1);
        CHECK(std::holds_alternative<RefreshPresence>(commands[0].body));
    }
    SUBCASE("60 s of silence closes the connection") {
        RawDevice device;
        device.helloRegistered("signed_list_1");
        device.server->tick(device.now + 59000);
        CHECK_FALSE(device.server->isClosed());
        device.server->tick(device.now + 60000);
        CHECK(device.server->isClosed());
        CHECK(device.server->closeReason() == CloseReason::KeepaliveTimeout);
        CHECK(device.logged("\"event\":\"disconnect\""));
        CHECK(device.logged("\"reason\":\"keepalive_timeout\""));
    }
    SUBCASE("an unregistered connection ends after 35 minutes") {
        ControlTiming timing;
        timing.keepalive_timeout_ms = 3 * 3600 * 1000;
        timing.ping_interval_ms = 3 * 3600 * 1000;
        RawDevice device("pc", timing);
        device.helloUnregistered();
        device.now += 35 * 60 * 1000 - 1;
        device.server->tick(device.now);
        CHECK_FALSE(device.server->isClosed());
        device.now += 1;
        device.server->tick(device.now);
        CHECK(device.server->isClosed());
        CHECK(device.server->closeReason() == CloseReason::ByeExpired);
        const std::vector<DecodedMessage> messages = device.received();
        REQUIRE(messages.size() == 1);
        CHECK(std::get<Bye>(messages[0].notification).reason == ByeReason::Expired);
    }
    SUBCASE("a registered connection has no such limit") {
        ControlTiming timing;
        timing.keepalive_timeout_ms = 3 * 3600 * 1000;
        timing.ping_interval_ms = 3 * 3600 * 1000;
        RawDevice device("pc", timing);
        device.helloRegistered("signed_list_1");
        device.server->tick(device.now + 36 * 60 * 1000);
        CHECK_FALSE(device.server->isClosed());
    }
}

TEST_CASE("ap_control server: requests are handled one at a time") {
    RawDevice device;
    device.helloUnregistered();
    const uint32_t first = device.send(registerMessage(device));
    const ServerCommand start = device.command();
    // Dalsi pozadavek ceka; ping se vyridi hned.
    const uint32_t second = device.send(RegisterCancel{device.id16("registration_id")});
    const uint32_t ping = device.send(Ping{});
    (void)device.expectResult(ping, MessageType::Ping);
    std::vector<ServerCommand> commands = device.server->takeCommands();
    REQUIRE(commands.size() == 1);
    CHECK(std::holds_alternative<RefreshPresence>(commands[0].body));

    CommandResult created;
    created.id = device.id16("registration_id");
    created.registration_code = "7319";
    created.expires_at = device.now / 1000 + 1800;
    device.complete(start, created);
    (void)device.expectResult(first, MessageType::Register);
    const ServerCommand cancel = device.command();
    CHECK(std::holds_alternative<CancelRegistration>(cancel.body));
    device.complete(cancel);
    (void)device.expectResult(second, MessageType::RegisterCancel);
}

TEST_CASE("ap_control server: too many waiting requests end the connection") {
    RawDevice device;
    device.helloUnregistered();
    (void)device.send(registerMessage(device));
    for (int index = 0; index < 32; ++index) (void)device.send(RegisterCancel{Id16{}});
    CHECK_FALSE(device.server->isClosed());
    (void)device.send(RegisterCancel{Id16{}});
    CHECK(device.server->isClosed());
    CHECK(device.server->closeReason() == CloseReason::ProtocolViolation);
}

TEST_CASE("ap_control server: messages outside the schema") {
    RawDevice device;
    device.helloUnregistered();
    const io::Json messages = ap_test::loadFixture("messages.json");
    const auto invalid = [&](const char* description) {
        for (const io::Json& example : messages.at("invalid")) {
            if (example.at("description").get<std::string>() == description) return hexBytes(example.at("cbor"));
        }
        FAIL("invalid example not found");
        return std::vector<uint8_t>();
    };
    SUBCASE("unknown type of a request gets an error, the connection stays") {
        device.sendRaw(invalid("neznamy type"));
        device.expectError(1, ProtocolError::UnknownType);
        CHECK_FALSE(device.server->isClosed());
    }
    SUBCASE("request outside the schema gets invalid") {
        device.sendRaw(invalid("totp_code s peti cislicemi"));
        device.expectError(3, ProtocolError::Invalid);
        CHECK_FALSE(device.server->isClosed());
    }
    SUBCASE("bytes that are not a message end the connection with bye invalid") {
        device.sendRaw({0xff, 0x00});
        CHECK(device.server->isClosed());
        CHECK(device.server->closeReason() == CloseReason::ProtocolViolation);
        const std::vector<DecodedMessage> received = device.received();
        REQUIRE(received.size() == 1);
        CHECK(std::get<Bye>(received[0].notification).reason == ByeReason::Invalid);
        CHECK(device.logged("\"reason\":\"protocol_error\""));
    }
    SUBCASE("a reply to nothing") {
        device.sendRaw(encodeResult(77, EmptyResult{}).value());
        CHECK(device.server->closeReason() == CloseReason::ProtocolViolation);
    }
    SUBCASE("a notification the device must not send") {
        device.sendRaw(encodeNotification(RegisterExpired{}).value());
        CHECK(device.server->closeReason() == CloseReason::ProtocolViolation);
    }
    SUBCASE("bye from the device") {
        device.sendRaw(encodeNotification(Bye{ByeReason::Shutdown}).value());
        CHECK(device.server->closeReason() == CloseReason::ByeShutdown);
        CHECK(device.received().empty());
    }
}

TEST_CASE("ap_control server: close sends bye") {
    RawDevice device;
    device.helloRegistered("signed_list_1");
    device.server->close(ByeReason::Revoked);
    const std::vector<DecodedMessage> received = device.received();
    REQUIRE(received.size() == 1);
    CHECK(std::get<Bye>(received[0].notification).reason == ByeReason::Revoked);
    CHECK(device.server->closeReason() == CloseReason::ByeRevoked);
    CHECK(device.logged("\"reason\":\"bye_revoked\""));
    CHECK_FALSE(device.server->notify(DeviceListUpdate{hexBytes(device.world.at("signed_list_1"))}).ok());
    CHECK(std::string(commandStatusName(CommandStatus::StaleList)) == "stale_list");
    CHECK(commandStatusFromName("email_failed") == CommandStatus::EmailFailed);
    CHECK_FALSE(commandStatusFromName("nic").has_value());
}

TEST_CASE("ap_control server: configuration is checked") {
    ControlServer::Config config;
    const std::vector<uint8_t> key(32, 0x11);
    config.service_private_key = key;
    config.node = "1";
    config.client_address = "203.0.113.7";
    CHECK(ControlServer::create(config, 0).ok());
    config.node = "Uzel";
    CHECK(ControlServer::create(config, 0).error().code == ErrorCode::InvalidArgument);
    config.node = "1";
    config.client_address = "relay.example.org";
    CHECK(ControlServer::create(config, 0).error().code == ErrorCode::InvalidArgument);
    config.client_address = "203.0.113.7";
    config.protocol_versions.clear();
    CHECK_FALSE(ControlServer::create(config, 0).ok());
    config.protocol_versions = {1};
    config.service_private_key = ByteView(key).first(31);
    CHECK_FALSE(ControlServer::create(config, 0).ok());
}

TEST_CASE("ap_control server: handshake limit comes from timing") {
    ControlTiming timing;
    timing.handshake_timeout_ms = 5000;
    RawDevice device("pc", timing, false);
    CHECK(device.server->nextWakeMs() == device.now + 5001);
    device.server->tick(device.now + 5000);
    CHECK_FALSE(device.server->isClosed());
    device.server->tick(device.now + 5001);
    CHECK(device.server->isClosed());
    CHECK(device.server->closeReason() == CloseReason::HandshakeFailed);
    CHECK(device.logged("\"reason\":\"timeout\""));
    // Vychozi hodnota je 30 s jako dosud.
    CHECK(ControlTiming{}.handshake_timeout_ms == 30000);
}

TEST_CASE("ap_control server: transport closed for a protocol violation is audited as protocol_error") {
    RawDevice device;
    device.helloRegistered("signed_list_1");
    device.server->transportClosed(CloseReason::ProtocolViolation);
    CHECK(device.server->isClosed());
    CHECK(device.server->closeReason() == CloseReason::ProtocolViolation);
    CHECK(device.logged("\"event\":\"disconnect\""));
    CHECK(device.logged("\"reason\":\"protocol_error\""));
}

TEST_CASE("ap_control server: offerNotification tells whether the notification fits the connection") {
    DeviceListUpdate update;
    SUBCASE("before hello and after the end: not sent, no error") {
        RawDevice device;
        update.device_list = hexBytes(device.world.at("signed_list_1"));
        Result<bool> offered = device.server->offerNotification(RegisterExpired{});
        REQUIRE(offered.ok());
        CHECK_FALSE(offered.value());
        device.helloRegistered("signed_list_1");
        device.server->transportClosed(CloseReason::Peer);
        offered = device.server->offerNotification(update);
        REQUIRE(offered.ok());
        CHECK_FALSE(offered.value());
        CHECK_FALSE(device.server->notify(update).ok());   // dosavadni volani hlasi chybu dal
    }
    SUBCASE("a notification for the other device state: not sent, no error") {
        RawDevice device;
        device.helloRegistered("signed_list_1");
        (void)device.received();
        Result<bool> offered = device.server->offerNotification(RegisterExpired{});
        REQUIRE(offered.ok());
        CHECK_FALSE(offered.value());
        CHECK(device.received().empty());
        // Oznameni, ktere stavu patri, odejde.
        update.device_list = hexBytes(device.world.at("signed_list_2"));
        offered = device.server->offerNotification(update);
        REQUIRE(offered.ok());
        CHECK(offered.value());
        const std::vector<DecodedMessage> messages = device.received();
        REQUIRE(messages.size() == 1);
        CHECK(std::holds_alternative<DeviceListUpdate>(messages[0].notification));
    }
    SUBCASE("a notification that is wrong by itself stays an error") {
        RawDevice device;
        device.helloRegistered("signed_list_1");
        CHECK(device.server->offerNotification(Bye{ByeReason::Shutdown}).error().code == ErrorCode::InvalidArgument);
        update.device_list = {0x01, 0x02};
        CHECK_FALSE(device.server->offerNotification(update).ok());
        device.server->transportClosed(CloseReason::Peer);
        CHECK(device.server->offerNotification(Bye{ByeReason::Shutdown}).error().code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("ap_control server: contact commands, results and audit") {
    RawDevice device;
    device.helloRegistered("signed_list_2");
    const InviteHandle handle{1, 2, 3, 4, 5, 6, 7, 8};
    const std::vector<uint8_t> box(40, 0xa1);

    SUBCASE("invite_create") {
        const uint32_t id = device.send(InviteCreate{handle, box});
        const ServerCommand command = device.command();
        const StartInvite& start = std::get<StartInvite>(command.body);
        CHECK(start.handle == handle);
        CHECK(start.box == box);
        CHECK_FALSE(start.user_id.empty());
        CHECK_FALSE(start.realm.empty());
        SUBCASE("ok") {
            CommandResult result;
            result.expires_in = 300;
            device.complete(command, result);
            CHECK(std::get<InviteCreateResult>(device.expectResult(id, MessageType::InviteCreate)).expires_in == 300);
        }
        SUBCASE("throttled carries retry_after and the limit") {
            CommandResult result;
            result.status = CommandStatus::Throttled;
            result.retry_after = 90;
            result.limit = "invite_create_account";
            device.complete(command, result);
            device.expectError(id, ProtocolError::Throttled, 90);
        }
        SUBCASE("the handle exists already") {
            CommandResult result;
            result.status = CommandStatus::InviteInvalid;
            device.complete(command, result);
            device.expectError(id, ProtocolError::InviteInvalid);
        }
        SUBCASE("a status that does not belong to the command, or expires_in outside 1..300, is a relay fault") {
            CommandResult wrong;
            wrong.status = CommandStatus::BadCode;
            CHECK(device.server->complete(command.id, wrong, device.now).code == ErrorCode::InvalidArgument);
            CommandResult zero;
            zero.expires_in = 0;
            CHECK(device.server->complete(command.id, zero, device.now).code == ErrorCode::InvalidArgument);
        }
    }
    SUBCASE("every request becomes its command and its result type") {
        struct Row { RequestBody body; MessageType type; };
        const std::vector<Row> rows = {
            {InviteCancel{handle}, MessageType::InviteCancel},   {InviteFetch{handle}, MessageType::InviteFetch},
            {InviteReject{handle}, MessageType::InviteReject},   {InviteDone{handle}, MessageType::InviteDone},
            {InviteStatus{handle}, MessageType::InviteStatus},   {ContactList{}, MessageType::ContactList},
        };
        for (const Row& row : rows) {
            const uint32_t id = device.send(row.body);
            const ServerCommand command = device.command();
            CommandResult result;
            if (row.type == MessageType::InviteFetch) result.box = box;
            if (row.type == MessageType::InviteStatus) result.invite_state = "done";
            device.complete(command, result);
            (void)device.expectResult(id, row.type);
        }
    }
    SUBCASE("invite_accept: offline owner, contact limit") {
        const uint32_t id = device.send(InviteAccept{handle, box});
        const ServerCommand command = device.command();
        CHECK(std::get<AcceptInvite>(command.body).box == box);
        CommandResult offline;
        offline.status = CommandStatus::PeerOffline;
        device.complete(command, offline);
        device.expectError(id, ProtocolError::PeerOffline);
    }
    SUBCASE("invite_done: expired and the contact limit have their own codes") {
        for (const auto& [status, code] : {std::pair{CommandStatus::InviteExpired, ProtocolError::InviteExpired},
                                           std::pair{CommandStatus::ContactLimit, ProtocolError::ContactLimit}}) {
            const uint32_t id = device.send(InviteDone{handle});
            CommandResult result;
            result.status = status;
            device.complete(device.command(), result);
            device.expectError(id, code);
        }
    }
    SUBCASE("contact_remove of the own account is invalid and sends no command") {
        const std::string own = device.server->userId();
        device.expectError(device.send(ContactRemove{own}), ProtocolError::Invalid);
        device.noCommand();
    }
    SUBCASE("contact_list with the edges") {
        const uint32_t id = device.send(ContactList{});
        CommandResult result;
        result.contacts = {ContactEntry{"u_00112233445566778899aabbccddeeff", 1797120000}};
        device.complete(device.command(), result);
        const ResultBody body = device.expectResult(id, MessageType::ContactList);
        REQUIRE(std::get<ContactListResult>(body).contacts.size() == 1);
        CHECK(std::get<ContactListResult>(body).contacts[0].since == 1797120000);
    }
}
