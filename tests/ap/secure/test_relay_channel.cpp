// @component ap_secure-tests
// @purpose   Test obalu relay (Noise NK): bajty na drate podle vektoru, uplny handshake v pameti, posloupnost logu a zaporne pripady.
// @depends   ap_secure, crypto
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/secure/auth_frame.h>
#include <ithaca/ap/secure/frame.h>
#include <ithaca/ap/secure/noise.h>
#include <ithaca/ap/secure/relay_channel.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/x25519.h>

#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::secure;
using ap_test::hexArray;
using ap_test::hexBytes;
using ap_test::toHex;

namespace {

// Scenar z noise-nk.json: PC-pracovna -> relay, jednorazove klice z vektoru.
struct Scenario {
    io::Json                                    fixture = ap_test::loadFixture("noise-nk.json");
    std::unique_ptr<crypto::SoftwareDeviceKeys> device = ap_test::deviceKeys(fixture.at("auth_frame").at("device"));
    QueuedRandomSource                          client_random;
    QueuedRandomSource                          server_random;
    std::vector<uint8_t>                        service_private_key = hexBytes(fixture.at("service_private_key"));
    ap_test::EventLog                        log;
    std::unique_ptr<RelayChannelClient>         client;
    std::unique_ptr<RelayChannelServer>         server;

    Scenario() {
        client_random.push(hexBytes(fixture.at("initiator_ephemeral_private_key")));
        server_random.push(hexBytes(fixture.at("responder_ephemeral_private_key")));
        RelayChannelClient::Config client_config;
        client_config.service_key = hexArray<32>(fixture.at("service_key"));
        client_config.device_keys = device.get();
        client_config.random = &client_random;
        client_config.logger = &log.logger;
        auto created_client = RelayChannelClient::create(client_config, 1000);
        REQUIRE_MESSAGE(created_client.ok(), errorText(created_client.error()));
        client = created_client.take();
        RelayChannelServer::Config server_config;
        server_config.service_private_key = service_private_key;
        server_config.random = &server_random;
        auto created_server = RelayChannelServer::create(server_config, 1000);
        REQUIRE_MESSAGE(created_server.ok(), errorText(created_server.error()));
        server = created_server.take();
    }

    std::string wire(const char* group, size_t index) const { return fixture.at(group).at(index).at("wire").get<std::string>(); }

    // Dokonci handshake obou stran.
    void open() {
        REQUIRE(server->receive(client->takeOutput(), 1000).ok());
        REQUIRE(client->receive(server->takeOutput(), 1000).ok());
        REQUIRE(server->receive(client->takeOutput(), 1000).ok());
        REQUIRE(client->state() == ChannelState::Open);
        REQUIRE(server->state() == ChannelState::Open);
    }
};

// Rucni klient (iniciator NK) pro pripady, kdy zarizeni posle neco jineho nez platny overovaci ramec.
struct ManualClient {
    FrameCipher   outgoing;
    HandshakeHash hash{};

    ManualClient(Scenario& scenario) {
        const std::vector<uint8_t> prologue = ap_test::bytesOf("ap/1 relay");
        const std::vector<uint8_t> ephemeral = hexBytes(scenario.fixture.at("initiator_ephemeral_private_key"));
        const std::vector<uint8_t> service_key = hexBytes(scenario.fixture.at("service_key"));
        NoiseHandshake::Config config;
        config.pattern = NoisePattern::NK;
        config.initiator = true;
        config.prologue = prologue;
        config.ephemeral_private_key = ephemeral;
        config.responder_static_key = service_key;
        NoiseHandshake handshake = NoiseHandshake::create(config).take();
        REQUIRE(scenario.server->receive(encodeFrame(handshake.writeMessage({}).value()).value(), 1000).ok());
        const std::vector<uint8_t> reply = scenario.server->takeOutput();
        REQUIRE(reply.size() == 50);
        REQUIRE(handshake.readMessage(ByteView(reply).subspan(2)).ok());
        hash = handshake.handshakeHash();
        outgoing = FrameCipher(std::move(handshake.split().value().initiator_to_responder));
    }
};

}  // namespace

TEST_CASE("vektor noise-nk.json: automaty obou stran daji presne bajty na drate") {
    Scenario scenario;
    RelayChannelClient& client = *scenario.client;
    RelayChannelServer& server = *scenario.server;

    const std::vector<uint8_t> first = client.takeOutput();
    CHECK(toHex(first) == scenario.wire("handshake_messages", 0));
    CHECK(client.state() == ChannelState::Handshake);
    REQUIRE(server.receive(first, 1001).ok());
    const std::vector<uint8_t> second = server.takeOutput();
    CHECK(toHex(second) == scenario.wire("handshake_messages", 1));
    CHECK(server.state() == ChannelState::Handshake);   // zarizeni jeste neni overene

    REQUIRE(client.receive(second, 1002).ok());
    CHECK(client.state() == ChannelState::Open);
    CHECK(toHex(client.handshakeHash()) == scenario.fixture.at("handshake_hash").get<std::string>());
    const std::vector<uint8_t> auth = client.takeOutput();
    CHECK(toHex(auth) == scenario.wire("frames", 0));
    REQUIRE(server.receive(auth, 1003).ok());
    CHECK(server.state() == ChannelState::Open);
    CHECK(toHex(server.handshakeHash()) == scenario.fixture.at("handshake_hash").get<std::string>());
    CHECK(toHex(server.deviceId()) == scenario.fixture.at("auth_frame").at("device_id").get<std::string>());
    CHECK(server.deviceId() == client.deviceId());
    CHECK(server.deviceSigningKey() == scenario.device->signingPublicKey());
    CHECK(server.deviceProtocolVersions() == std::vector<uint16_t>{1});
    CHECK(server.takeMessages().empty());   // overovaci ramec neni ridici zprava

    // Ridici zpravy v poradi vektoru: kazdy ramec = prave jedna zprava.
    const io::Json& frames = scenario.fixture.at("frames");
    for (size_t index = 1; index < frames.size(); ++index) {
        const io::Json& frame = frames.at(index);
        CAPTURE(frame.at("content").get<std::string>());
        const std::vector<uint8_t> plaintext = hexBytes(frame.at("plaintext"));
        if (frame.at("direction").get<std::string>() == "device_to_relay") {
            REQUIRE(client.sendMessage(plaintext).ok());
            const std::vector<uint8_t> wire = client.takeOutput();
            CHECK(toHex(wire) == frame.at("wire").get<std::string>());
            REQUIRE(server.receive(wire, 2000).ok());
            const auto messages = server.takeMessages();
            REQUIRE(messages.size() == 1);
            CHECK(messages[0] == plaintext);
        } else {
            REQUIRE(server.sendMessage(plaintext).ok());
            const std::vector<uint8_t> wire = server.takeOutput();
            CHECK(toHex(wire) == frame.at("wire").get<std::string>());
            REQUIRE(client.receive(wire, 2000).ok());
            const auto messages = client.takeMessages();
            REQUIRE(messages.size() == 1);
            CHECK(messages[0] == plaintext);
        }
    }

    // Posloupnost logu zarizeni = zlate zpravy katalogu.
    const io::Json catalog = ap_test::loadFixture("log-events.json");
    REQUIRE(scenario.log.events.size() == 2);
    CHECK(scenario.log.events[0] == ap_test::goldenEvent(catalog, "relay_handshake_started"));
    CHECK(scenario.log.events[1] == ap_test::goldenEvent(catalog, "relay_handshake_completed"));
}

TEST_CASE("uplny handshake v pameti s nahodnymi klici a proud po bajtech") {
    const std::vector<uint8_t> seed = ap_test::bytesOf("test device seed");
    auto device = crypto::SoftwareDeviceKeys::fromSeed(seed).take();
    const auto service = crypto::x25519GenerateKeyPair();
    REQUIRE(service.ok());

    RelayChannelClient::Config client_config;
    client_config.service_key = service.value().public_key;
    client_config.device_keys = device.get();
    auto client = RelayChannelClient::create(client_config, 0).take();
    RelayChannelServer::Config server_config;
    server_config.service_private_key = service.value().private_key.view();
    auto server = RelayChannelServer::create(server_config, 0).take();

    // Sit doruci bajty po jednom: automat si ramce sklada sam.
    const auto deliver = [](const std::vector<uint8_t>& bytes, auto& receiver) {
        for (const uint8_t byte : bytes) REQUIRE(receiver.receive(ByteView(&byte, 1), 10).ok());
    };
    deliver(client->takeOutput(), *server);
    deliver(server->takeOutput(), *client);
    deliver(client->takeOutput(), *server);
    REQUIRE(client->state() == ChannelState::Open);
    REQUIRE(server->state() == ChannelState::Open);
    CHECK(client->handshakeHash() == server->handshakeHash());
    CHECK(server->deviceSigningKey() == device->signingPublicKey());

    // Vice zprav v jednom balu bajtu, nejmensi i nejvetsi zprava.
    const std::vector<uint8_t> small = {0xA0};
    const std::vector<uint8_t> large(kFramePlaintextMax, 0x5A);
    REQUIRE(client->sendMessage(small).ok());
    REQUIRE(client->sendMessage(large).ok());
    REQUIRE(client->sendMessage(small).ok());
    REQUIRE(server->receive(client->takeOutput(), 20).ok());
    const auto messages = server->takeMessages();
    REQUIRE(messages.size() == 3);
    CHECK(messages[0] == small);
    CHECK(messages[1] == large);
    CHECK(messages[2] == small);
    // Vstup mnohem vetsi nez mez skladani (FrameAssembler::kPendingMax) v jednom volani: automat ho
    // zpracuje po kusech, nic se neztrati (NEON-32).
    for (int index = 0; index < 40; ++index) REQUIRE(client->sendMessage(large).ok());
    const std::vector<uint8_t> big_input = client->takeOutput();
    REQUIRE(big_input.size() > 10 * FrameAssembler::kPendingMax);
    REQUIRE(server->receive(big_input, 20).ok());
    CHECK(server->takeMessages().size() == 40);
    for (int index = 0; index < 40; ++index) REQUIRE(server->sendMessage(large).ok());   // i smer ke klientovi
    const std::vector<uint8_t> big_reply = server->takeOutput();
    REQUIRE(big_reply.size() > 10 * FrameAssembler::kPendingMax);
    REQUIRE(client->receive(big_reply, 20).ok());
    CHECK(client->takeMessages().size() == 40);
    CHECK(client->sendMessage({}).code == ErrorCode::InvalidArgument);
    CHECK(client->sendMessage(std::vector<uint8_t>(kFramePlaintextMax + 1, 0)).code == ErrorCode::InvalidArgument);
    CHECK(client->state() == ChannelState::Open);   // odmitnuta zprava obal nezavre

    // Casova mez plati jen pro handshake.
    CHECK(client->checkTimeout(10000000).ok());
    CHECK(server->checkTimeout(10000000).ok());
}

TEST_CASE("zaporne pripady na strane zarizeni") {
    const io::Json catalog = ap_test::loadFixture("log-events.json");

    SUBCASE("pozmeneny bajt zpravy 2: decrypt_failed, zadna odpoved, udalost relay_handshake_failed") {
        Scenario scenario;
        REQUIRE(scenario.server->receive(scenario.client->takeOutput(), 1000).ok());
        std::vector<uint8_t> second = scenario.server->takeOutput();
        second.back() ^= 0x01;
        CHECK(scenario.client->receive(second, 1000).code == ErrorCode::VerificationFailed);
        CHECK(scenario.client->state() == ChannelState::Closed);
        CHECK(scenario.client->failure() == HandshakeFailure::DecryptFailed);
        CHECK(scenario.client->takeOutput().empty());
        REQUIRE(scenario.log.events.size() == 2);
        CHECK(scenario.log.events[1] == ap_test::goldenEvent(catalog, "relay_handshake_failed"));
        // Zavreny automat uz nic neprijme ani neposle.
        CHECK(scenario.client->receive(second, 1000).code == ErrorCode::InvalidArgument);
        CHECK(scenario.client->sendMessage(std::vector<uint8_t>{1}).code == ErrorCode::InvalidArgument);
        CHECK(scenario.log.events.size() == 2);
    }
    SUBCASE("jiny klic sluzby, nez ma relay (podvrzena sluzba): zprava 2 neprojde") {
        Scenario scenario;
        RelayChannelServer::Config config;
        const std::vector<uint8_t> other_key(32, 0x33);
        config.service_private_key = other_key;
        auto other_server = RelayChannelServer::create(config, 0).take();
        // Podvrzena sluzba neumi ani precist zpravu 1.
        CHECK(other_server->receive(scenario.client->takeOutput(), 0).code == ErrorCode::VerificationFailed);
        CHECK(other_server->failure() == HandshakeFailure::DecryptFailed);
        CHECK(other_server->takeOutput().empty());
    }
    SUBCASE("zprava 2 spatne delky: message_length") {
        Scenario scenario;
        const std::vector<uint8_t> wrong = encodeFrame(std::vector<uint8_t>(47, 1)).value();
        CHECK(scenario.client->receive(wrong, 1000).code == ErrorCode::Format);
        CHECK(scenario.client->failure() == HandshakeFailure::MessageLength);
    }
    SUBCASE("vyprseni 30 s pred overenim: Timeout, duvod timeout") {
        Scenario scenario;
        CHECK(scenario.client->checkTimeout(1000 + kHandshakeTimeoutMs).ok());
        CHECK(scenario.client->checkTimeout(1000 + kHandshakeTimeoutMs + 1).code == ErrorCode::Timeout);
        CHECK(scenario.client->state() == ChannelState::Closed);
        CHECK(scenario.client->failure() == HandshakeFailure::Timeout);
        REQUIRE(scenario.log.events.size() == 2);
        CHECK(scenario.log.events[1].message.find("\"reason\":\"timeout\"") != std::string::npos);
    }
    SUBCASE("bajty po casove mezi uz automat neprijme") {
        Scenario scenario;
        REQUIRE(scenario.server->receive(scenario.client->takeOutput(), 1000).ok());
        CHECK(scenario.client->receive(scenario.server->takeOutput(), 1000 + kHandshakeTimeoutMs + 1).code == ErrorCode::Timeout);
        CHECK(scenario.client->state() == ChannelState::Closed);
    }
    SUBCASE("zavreni transportu behem handshaku je selhani closed; po otevreni jen konec") {
        Scenario scenario;
        scenario.client->transportClosed();
        CHECK(scenario.client->state() == ChannelState::Closed);
        CHECK(scenario.client->failure() == HandshakeFailure::Closed);
        CHECK(scenario.log.events.size() == 2);

        Scenario opened;
        opened.open();
        opened.client->transportClosed();
        CHECK(opened.client->state() == ChannelState::Closed);
        CHECK(opened.client->failure() == HandshakeFailure::None);
        CHECK(opened.log.events.size() == 2);   // started + completed, zadne selhani
    }
    SUBCASE("po otevreni: pozmeneny, prehrany a prazdny ramec obal zavre") {
        Scenario scenario;
        scenario.open();
        REQUIRE(scenario.server->sendMessage(std::vector<uint8_t>{1, 2, 3}).ok());
        const std::vector<uint8_t> frame = scenario.server->takeOutput();
        REQUIRE(scenario.client->receive(frame, 5000).ok());
        CHECK(scenario.client->receive(frame, 5000).code == ErrorCode::VerificationFailed);   // prehrani
        CHECK(scenario.client->state() == ChannelState::Closed);
        CHECK(scenario.client->failure() == HandshakeFailure::DecryptFailed);

        Scenario tampered;
        tampered.open();
        REQUIRE(tampered.server->sendMessage(std::vector<uint8_t>{1, 2, 3}).ok());
        std::vector<uint8_t> changed = tampered.server->takeOutput();
        changed[4] ^= 0x10;
        CHECK(tampered.client->receive(changed, 5000).code == ErrorCode::VerificationFailed);
        CHECK(tampered.client->takeMessages().empty());

        Scenario empty;
        empty.open();
        const std::vector<uint8_t> zero = {0x00, 0x00};
        CHECK(empty.client->receive(zero, 5000).code == ErrorCode::Format);
        CHECK(empty.client->failure() == HandshakeFailure::MessageLength);
    }
    SUBCASE("zprava pred otevrenim a chybejici konfigurace") {
        Scenario scenario;
        CHECK(scenario.client->sendMessage(std::vector<uint8_t>{1}).code == ErrorCode::InvalidArgument);
        CHECK(scenario.server->sendMessage(std::vector<uint8_t>{1}).code == ErrorCode::InvalidArgument);
        RelayChannelClient::Config config;
        CHECK(RelayChannelClient::create(config, 0).error().code == ErrorCode::InvalidArgument);
        config.device_keys = scenario.device.get();
        config.protocol_versions = {};
        CHECK(RelayChannelClient::create(config, 0).error().code == ErrorCode::InvalidArgument);
        RelayChannelServer::Config server_config;
        const std::vector<uint8_t> short_key(31, 1);
        server_config.service_private_key = short_key;
        CHECK(RelayChannelServer::create(server_config, 0).error().code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("zaporne pripady na strane relay: prvni ramec musi byt platny overovaci ramec") {
    SUBCASE("pozmeneny bajt zpravy 1") {
        Scenario scenario;
        std::vector<uint8_t> first = scenario.client->takeOutput();
        first[20] ^= 0x01;
        CHECK(scenario.server->receive(first, 1000).code == ErrorCode::VerificationFailed);
        CHECK(scenario.server->failure() == HandshakeFailure::DecryptFailed);
        CHECK(scenario.server->takeOutput().empty());
    }
    SUBCASE("zprava 1 spatne delky") {
        Scenario scenario;
        CHECK(scenario.server->receive(encodeFrame(std::vector<uint8_t>(32, 1)).value(), 1000).code == ErrorCode::Format);
        CHECK(scenario.server->failure() == HandshakeFailure::MessageLength);
    }
    SUBCASE("ridici zprava misto overovaciho ramce: auth_frame_invalid") {
        Scenario scenario;
        ManualClient manual(scenario);
        const std::vector<uint8_t> hello = hexBytes(scenario.fixture.at("frames").at(1).at("plaintext"));
        CHECK(scenario.server->receive(manual.outgoing.seal(hello).value(), 1000).code == ErrorCode::VerificationFailed);
        CHECK(scenario.server->state() == ChannelState::Closed);
        CHECK(scenario.server->failure() == HandshakeFailure::AuthFrameInvalid);
        CHECK(scenario.server->takeMessages().empty());
        CHECK(scenario.server->takeOutput().empty());
    }
    SUBCASE("podpis s kontextem ap obalu nebo roli resp: signature_invalid") {
        for (const bool wrong_context : {true, false}) {
            Scenario scenario;
            ManualClient manual(scenario);
            AuthFrame frame;
            frame.signing_key = scenario.device->signingPublicKey();
            frame.signature = scenario.device
                                  ->sign(handshakeSignatureInput(wrong_context ? Envelope::EndToEnd : Envelope::Relay,
                                                                 wrong_context ? HandshakeRole::Initiator : HandshakeRole::Responder,
                                                                 manual.hash))
                                  .value();
            frame.protocol_versions = {1};
            CHECK(scenario.server->receive(manual.outgoing.seal(encodeAuthFrame(frame).value()).value(), 1000).code ==
                  ErrorCode::VerificationFailed);
            CHECK(scenario.server->failure() == HandshakeFailure::SignatureInvalid);
        }
    }
    SUBCASE("zarizeni neumi verzi 1: version_mismatch") {
        Scenario scenario;
        ManualClient manual(scenario);
        AuthFrame frame;
        frame.signing_key = scenario.device->signingPublicKey();
        frame.signature = scenario.device->sign(handshakeSignatureInput(Envelope::Relay, HandshakeRole::Initiator, manual.hash)).value();
        frame.protocol_versions = {2};
        CHECK(scenario.server->receive(manual.outgoing.seal(encodeAuthFrame(frame).value()).value(), 1000).code ==
              ErrorCode::VerificationFailed);
        CHECK(scenario.server->failure() == HandshakeFailure::VersionMismatch);
    }
    SUBCASE("overovaci ramec prehrany z jineho spojeni (jiny hash handshaku): decrypt_failed") {
        Scenario first;
        REQUIRE(first.server->receive(first.client->takeOutput(), 1000).ok());
        REQUIRE(first.client->receive(first.server->takeOutput(), 1000).ok());
        const std::vector<uint8_t> auth = first.client->takeOutput();

        Scenario second;
        // Relay v druhem spojeni pouzije jiny jednorazovy klic (systemova nahoda).
        RelayChannelServer::Config config;
        config.service_private_key = second.service_private_key;
        auto server = RelayChannelServer::create(config, 0).take();
        REQUIRE(server->receive(second.client->takeOutput(), 0).ok());
        CHECK(server->receive(auth, 0).code == ErrorCode::VerificationFailed);
        CHECK(server->failure() == HandshakeFailure::DecryptFailed);
    }
    SUBCASE("vyprseni 30 s: zarizeni se neoverilo") {
        Scenario scenario;
        REQUIRE(scenario.server->receive(scenario.client->takeOutput(), 1000).ok());
        CHECK(scenario.server->checkTimeout(1000 + kHandshakeTimeoutMs).ok());
        CHECK(scenario.server->checkTimeout(1000 + kHandshakeTimeoutMs + 1).code == ErrorCode::Timeout);
        CHECK(scenario.server->failure() == HandshakeFailure::Timeout);
        CHECK(scenario.server->state() == ChannelState::Closed);
    }
}
