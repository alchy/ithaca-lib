// @component ap_secure-tests
// @purpose   Test ap obalu (Noise NN): bajty na drate podle vektoru vcetne vymeny seznamu, posloupnost logu a zaporne pripady kontrol 1-6.
// @depends   ap_secure, ap_identity
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/identity/device_list_keeper.h>
#include <ithaca/ap/secure/auth_frame.h>
#include <ithaca/ap/secure/device_channel.h>
#include <ithaca/ap/secure/frame.h>
#include <ithaca/ap/secure/noise.h>
#include <ithaca/ap/secure/signatures.h>

#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap::secure;
using ap::identity::DeviceListKeeper;
using ap::identity::ListSource;
using ap::identity::ListVerdict;
using ap_test::hexArray;
using ap_test::hexBytes;
using ap_test::toHex;

namespace {

// Identita, ktera podepisuje vadne (pozmeneny podpis) - protejsek ma hlasit signature_invalid.
class BrokenSigner final : public crypto::DeviceKeys {
public:
    explicit BrokenSigner(crypto::DeviceKeys& inner) : inner_(inner) {}
    Result<crypto::P256Signature> sign(ByteView message) override {
        Result<crypto::P256Signature> signature = inner_.sign(message);
        if (signature.ok()) signature.value()[40] ^= 0x01;
        return signature;
    }
    crypto::P256PublicKey       signingPublicKey() const override { return inner_.signingPublicKey(); }
    Result<crypto::SecretBytes> agree(ByteView peer_public_key) override { return inner_.agree(peer_public_key); }
    crypto::P256PublicKey       keyAgreementPublicKey() const override { return inner_.keyAgreementPublicKey(); }

private:
    crypto::DeviceKeys& inner_;
};

// Vrstva identity, ktera rika, co ji test naridi (pro pripady, ktere poctiva strana nevyrobi).
class FakeDeviceList final : public DeviceListPort {
public:
    ListState            state;
    std::vector<uint8_t> signed_list;
    bool                 member = true;

    ListState            listState() const override { return state; }
    std::vector<uint8_t> signedDeviceList() const override { return signed_list; }
    bool                 acceptPeerList(ByteView) override { return false; }
    bool                 isMember(const DeviceId&, const crypto::P256PublicKey&) const override { return member; }
};

// Scenar z noise-nn.json: PC-pracovna (volajici) -> MacBook (cil), ucet a seznamy z device-list.json.
struct Scenario {
    io::Json nn = ap_test::loadFixture("noise-nn.json");
    io::Json lists = ap_test::loadFixture("device-list.json");
    io::Json catalog = ap_test::loadFixture("log-events.json");
    std::unique_ptr<crypto::SoftwareDeviceKeys> initiator_keys = ap_test::deviceKeys(nn.at("initiator"));
    std::unique_ptr<crypto::SoftwareDeviceKeys> responder_keys = ap_test::deviceKeys(nn.at("responder"));
    DeviceId             initiator_id = hexArray<32>(nn.at("initiator").at("device_id"));
    DeviceId             responder_id = hexArray<32>(nn.at("responder").at("device_id"));
    SessionId            session_id = hexArray<16>(io::Json("dcb1df6fcae8f54c7daaefb37f6ee895"));
    ap_test::EventLog initiator_log;
    ap_test::EventLog responder_log;
    DeviceListKeeper     initiator_list{account(), nullptr};
    DeviceListKeeper     responder_list{account(), &responder_log.logger};
    QueuedRandomSource   initiator_random;
    QueuedRandomSource   responder_random;
    std::unique_ptr<DeviceChannel> initiator;
    std::unique_ptr<DeviceChannel> responder;

    ap::identity::Account account() const {
        ap::identity::Account result;
        result.user_public_key = hexArray<65>(lists.at("user_public_key"));
        result.user_id = lists.at("user_id").get<std::string>();
        result.realm = lists.at("realm").get<std::string>();
        return result;
    }

    std::vector<uint8_t> signedList(size_t version) const { return hexBytes(lists.at("chain").at(version - 1).at("signed_device_list")); }

    // Seznam z pripadu device-list.json podle popisu (napr. rozdvojena verze 1).
    std::vector<uint8_t> caseList(const std::string& description) const {
        for (const io::Json& item : lists.at("cases")) {
            if (item.at("description").get<std::string>() == description) return hexBytes(item.at("signed_device_list"));
        }
        FAIL("case not found: " << description);
        return {};
    }

    DeviceChannel::Config initiatorConfig() {
        DeviceChannel::Config config;
        config.role = HandshakeRole::Initiator;
        config.peer_device_id = responder_id;
        config.session_id = session_id;
        config.device_keys = initiator_keys.get();
        config.device_list = &initiator_list;
        config.random = &initiator_random;
        config.logger = &initiator_log.logger;
        return config;
    }
    DeviceChannel::Config responderConfig() {
        DeviceChannel::Config config;
        config.role = HandshakeRole::Responder;
        config.peer_device_id = initiator_id;
        config.session_id = session_id;
        config.device_keys = responder_keys.get();
        config.device_list = &responder_list;
        config.random = &responder_random;
        config.logger = &responder_log.logger;
        return config;
    }

    // Volajici drzi `initiator_version`, cil `responder_version`; jednorazove klice z vektoru.
    void hold(size_t initiator_version, size_t responder_version) {
        REQUIRE(initiator_list.accept(signedList(initiator_version), ListSource::Local).value() == ListVerdict::Accepted);
        REQUIRE(responder_list.accept(signedList(responder_version), ListSource::Local).value() == ListVerdict::Accepted);
        responder_log.events.clear();
        initiator_random.push(hexBytes(nn.at("initiator_ephemeral_private_key")));
        responder_random.push(hexBytes(nn.at("responder_ephemeral_private_key")));
    }
    void create(const DeviceChannel::Config& initiator_config, const DeviceChannel::Config& responder_config) {
        auto created_initiator = DeviceChannel::create(initiator_config, 1000);
        REQUIRE_MESSAGE(created_initiator.ok(), errorText(created_initiator.error()));
        initiator = created_initiator.take();
        auto created_responder = DeviceChannel::create(responder_config, 1000);
        REQUIRE_MESSAGE(created_responder.ok(), errorText(created_responder.error()));
        responder = created_responder.take();
    }
    void create() { create(initiatorConfig(), responderConfig()); }

    // Prenasi bajty mezi stranami, dokud je co; chyby stran nevadi (test se pta na stav).
    void pump() {
        for (int round = 0; round < 16; ++round) {
            const std::vector<uint8_t> to_responder = initiator->takeOutput();
            const std::vector<uint8_t> to_initiator = responder->takeOutput();
            if (to_responder.empty() && to_initiator.empty()) return;
            if (!to_responder.empty() && responder->state() != ChannelState::Closed) (void)responder->receive(to_responder, 2000);
            if (!to_initiator.empty() && initiator->state() != ChannelState::Closed) (void)initiator->receive(to_initiator, 2000);
        }
    }

    std::string wire(const char* group, size_t index) const { return nn.at(group).at(index).at("wire").get<std::string>(); }
    std::string eventNames(const ap_test::EventLog& log) const {
        std::string names;
        for (const ap_test::LoggedEvent& event : log.events) {
            const size_t end = event.message.find('"', 10);
            names += event.message.substr(10, end - 10) + " ";
        }
        return names;
    }
};

}  // namespace

TEST_CASE("vektor noise-nn.json: handshake, overovaci ramce, vymena seznamu a data presne podle bajtu na drate") {
    Scenario scenario;
    scenario.hold(3, 2);
    scenario.create();
    DeviceChannel& initiator = *scenario.initiator;
    DeviceChannel& responder = *scenario.responder;
    CHECK(initiator.ownDeviceId() == scenario.initiator_id);
    CHECK(responder.ownDeviceId() == scenario.responder_id);
    CHECK(responder.takeOutput().empty());   // cil ceka na zpravu 1

    // Zprava 1 -> ; <- zprava 2 a hned overovaci ramec cile (citac 0).
    const std::vector<uint8_t> first = initiator.takeOutput();
    CHECK(toHex(first) == scenario.wire("handshake_messages", 0));
    REQUIRE(responder.receive(first, 1001).ok());
    const std::vector<uint8_t> second = responder.takeOutput();
    CHECK(toHex(second) == scenario.wire("handshake_messages", 1) + scenario.wire("frames", 1));
    CHECK(toHex(responder.handshakeHash()) == scenario.nn.at("handshake_hash").get<std::string>());

    // Volajici: vlastni overovaci ramec (citac 0) a po kontrolach 1-5 ramce cile stav seznamu (citac 1).
    REQUIRE(initiator.receive(second, 1002).ok());
    const std::vector<uint8_t> third = initiator.takeOutput();
    CHECK(toHex(third) == scenario.wire("frames", 0) + scenario.wire("frames", 2));
    CHECK(toHex(initiator.handshakeHash()) == scenario.nn.at("handshake_hash").get<std::string>());
    CHECK(initiator.state() == ChannelState::Handshake);

    // Cil: stav seznamu (citac 1); volajici ma vyssi verzi, cil ceka na jeho seznam.
    REQUIRE(responder.receive(third, 1003).ok());
    const std::vector<uint8_t> fourth = responder.takeOutput();
    CHECK(toHex(fourth) == scenario.wire("frames", 3));
    CHECK(responder.state() == ChannelState::Handshake);

    // Volajici posila seznam verze 3 (citac 2) a je overeny (kontrola 6 proti vlastnimu seznamu).
    REQUIRE(initiator.receive(fourth, 1004).ok());
    const std::vector<uint8_t> fifth = initiator.takeOutput();
    CHECK(toHex(fifth) == scenario.wire("frames", 4));
    CHECK(initiator.state() == ChannelState::Open);

    // Cil seznam prijme pravidly prijeti, overi shodu s ohlasenym stavem a kontrolu 6.
    REQUIRE(responder.receive(fifth, 1005).ok());
    CHECK(responder.state() == ChannelState::Open);
    CHECK(responder.failure() == HandshakeFailure::None);
    CHECK(scenario.responder_list.list().version == 3);
    CHECK(toHex(scenario.responder_list.listHash()) == scenario.lists.at("chain").at(2).at("list_hash").get<std::string>());
    CHECK(scenario.responder_list.signedList() == scenario.signedList(3));
    CHECK(scenario.nn.at("list_sync_verdict").get<std::string>() == "accepted");

    // Data aplikace v poradi vektoru.
    const io::Json& frames = scenario.nn.at("frames");
    for (size_t index = 5; index < frames.size(); ++index) {
        const io::Json& frame = frames.at(index);
        const std::vector<uint8_t> plaintext = hexBytes(frame.at("plaintext"));
        const bool from_initiator = frame.at("direction").get<std::string>() == "initiator_to_responder";
        DeviceChannel& sender = from_initiator ? initiator : responder;
        DeviceChannel& receiver = from_initiator ? responder : initiator;
        REQUIRE(sender.send(plaintext).ok());
        const std::vector<uint8_t> wire = sender.takeOutput();
        CHECK(toHex(wire) == frame.at("wire").get<std::string>());
        REQUIRE(receiver.receive(wire, 5000).ok());
        CHECK(receiver.takeReceived() == plaintext);
    }
    CHECK(frames.size() == 8);

    // Log volajiciho = zlate zpravy katalogu (stejny scenar).
    REQUIRE(scenario.initiator_log.events.size() == 3);
    CHECK(scenario.initiator_log.events[0] == ap_test::goldenEvent(scenario.catalog, "e2e_handshake_started"));
    CHECK(scenario.initiator_log.events[1] == ap_test::goldenEvent(scenario.catalog, "device_list_state_exchanged"));
    CHECK(scenario.initiator_log.events[2] == ap_test::goldenEvent(scenario.catalog, "e2e_handshake_completed"));
    // Log cile: prijeti seznamu od protejsku pise vrstva identity mezi vymenou stavu a dokoncenim.
    CHECK(scenario.eventNames(scenario.responder_log) ==
          "e2e_handshake_started device_list_state_exchanged device_list_accepted e2e_handshake_completed ");
    CHECK(scenario.responder_log.events[1].message.find("\"own_version\":2,\"peer_version\":3,\"action\":\"receive\"") !=
          std::string::npos);
    CHECK(scenario.responder_log.events[2].message.find("\"source\":\"peer\",\"version\":3") != std::string::npos);
    CHECK(scenario.responder_log.events[2].channel == "ap.identity");
}

TEST_CASE("uplny handshake v pameti: nahodne jednorazove klice, shodne seznamy, velka data po kouscich") {
    Scenario scenario;
    scenario.hold(3, 3);
    DeviceChannel::Config initiator_config = scenario.initiatorConfig();
    DeviceChannel::Config responder_config = scenario.responderConfig();
    initiator_config.random = nullptr;   // systemova nahoda
    responder_config.random = nullptr;
    scenario.create(initiator_config, responder_config);
    CHECK(scenario.initiator->send(std::vector<uint8_t>{1}).code == ErrorCode::InvalidArgument);   // pred overenim data nejdou
    scenario.pump();
    REQUIRE(scenario.initiator->state() == ChannelState::Open);
    REQUIRE(scenario.responder->state() == ChannelState::Open);
    CHECK(scenario.initiator->handshakeHash() == scenario.responder->handshakeHash());
    CHECK(scenario.eventNames(scenario.initiator_log) == "e2e_handshake_started device_list_state_exchanged e2e_handshake_completed ");
    CHECK(scenario.initiator_log.events[1].message.find("\"own_version\":3,\"peer_version\":3,\"action\":\"none\"") != std::string::npos);

    // 200 000 B se rozdeli do ramcu po nejvys 65 519 B; sit je doruci po kouscich 1 000 B.
    std::vector<uint8_t> data(200000);
    for (size_t i = 0; i < data.size(); ++i) data[i] = static_cast<uint8_t>(i * 31 + (i >> 8));
    REQUIRE(scenario.responder->send(data).ok());
    const std::vector<uint8_t> wire = scenario.responder->takeOutput();
    CHECK(wire.size() == data.size() + 4 * (2 + 16));
    std::vector<uint8_t> received;
    for (size_t position = 0; position < wire.size(); position += 1000) {
        const size_t size = (std::min)(size_t{1000}, wire.size() - position);
        REQUIRE(scenario.initiator->receive(ByteView(wire.data() + position, size), 999999).ok());
        const std::vector<uint8_t> part = scenario.initiator->takeReceived();
        received.insert(received.end(), part.begin(), part.end());
    }
    CHECK(received == data);

    // Cely vstup (vic nez FrameAssembler::kPendingMax) v jednom volani: automat ho zpracuje po kusech (NEON-32).
    std::vector<uint8_t> big(10 * FrameAssembler::kPendingMax);
    for (size_t i = 0; i < big.size(); ++i) big[i] = static_cast<uint8_t>(i * 7 + (i >> 10));
    REQUIRE(scenario.responder->send(big).ok());
    const std::vector<uint8_t> big_wire = scenario.responder->takeOutput();
    REQUIRE(big_wire.size() > FrameAssembler::kPendingMax);
    REQUIRE(scenario.initiator->receive(big_wire, 999999).ok());
    CHECK(scenario.initiator->takeReceived() == big);
    CHECK(scenario.initiator->send({}).ok());   // prazdna data = zadny ramec
    CHECK(scenario.initiator->takeOutput().empty());
}

TEST_CASE("vymena seznamu v obracenem smeru: cil ma vyssi verzi") {
    Scenario scenario;
    scenario.hold(1, 3);
    // Ve verzi 1 MacBook jeste neni: volajici ho smi overit az podle seznamu, ktery prijme.
    scenario.create();
    scenario.pump();
    CHECK(scenario.initiator->state() == ChannelState::Open);
    CHECK(scenario.responder->state() == ChannelState::Open);
    CHECK(scenario.initiator_list.list().version == 3);
    CHECK(scenario.initiator_log.events[1].message.find("\"own_version\":1,\"peer_version\":3,\"action\":\"receive\"") !=
          std::string::npos);
}

TEST_CASE("kontrola 6: protejsek, ktery neni v seznamu, je peer_unknown") {
    Scenario scenario;
    scenario.hold(1, 1);   // verze 1 zna jen PC-pracovna
    scenario.create();
    scenario.pump();
    // Volajici (PC) MacBook v seznamu nema; cil volajiciho zna.
    CHECK(scenario.initiator->state() == ChannelState::Closed);
    CHECK(scenario.initiator->failure() == HandshakeFailure::PeerUnknown);
    CHECK(scenario.initiator->takeOutput().empty());
    CHECK(scenario.initiator->send(std::vector<uint8_t>{1}).code == ErrorCode::InvalidArgument);
    CHECK(scenario.eventNames(scenario.initiator_log) == "e2e_handshake_started device_list_state_exchanged e2e_handshake_failed ");
    CHECK(scenario.initiator_log.events[2].message.find("\"reason\":\"peer_unknown\"") != std::string::npos);
    CHECK(scenario.initiator_log.events[2].level == "WARNING");
}

TEST_CASE("rozdvojeny seznam: stejna verze s jinym hashem je list_fork") {
    Scenario scenario;
    scenario.hold(1, 1);
    DeviceListKeeper forked(scenario.account(), nullptr);
    REQUIRE(forked.accept(scenario.caseList("stejna verze s jinymi bajty (jine issued_at)"), ListSource::Local).value() ==
            ListVerdict::Accepted);
    DeviceChannel::Config responder_config = scenario.responderConfig();
    responder_config.device_list = &forked;
    scenario.create(scenario.initiatorConfig(), responder_config);
    scenario.pump();
    // Cil porovna stavy jako prvni a zavre bez odpovedi (ani uz pripraveny ramec neodejde);
    // volajici se o rozdvojeni nedozvi z dat, jen ze zavreni transportu.
    CHECK(scenario.responder->state() == ChannelState::Closed);
    CHECK(scenario.responder->failure() == HandshakeFailure::ListFork);
    CHECK(scenario.responder->takeOutput().empty());
    CHECK(scenario.responder_log.events.back().message.find("\"reason\":\"list_fork\"") != std::string::npos);
    CHECK(scenario.initiator->state() == ChannelState::Handshake);
    scenario.initiator->transportClosed();
    CHECK(scenario.initiator->failure() == HandshakeFailure::Closed);
    CHECK(scenario.initiator_list.list().version == 1);   // seznam se nezmenil
}

TEST_CASE("rozdvojeny seznam zjisti i volajici (stav cile dorazi samostatne)") {
    Scenario scenario;
    scenario.hold(1, 1);
    FakeDeviceList fake;   // cil ohlasi verzi 1 s jinym hashem a sam nic neporovnava driv nez volajici
    fake.state.version = 1;
    fake.state.hash.fill(0x11);
    DeviceChannel::Config responder_config = scenario.responderConfig();
    responder_config.device_list = &fake;
    scenario.create(scenario.initiatorConfig(), responder_config);
    REQUIRE(scenario.responder->receive(scenario.initiator->takeOutput(), 1000).ok());
    REQUIRE(scenario.initiator->receive(scenario.responder->takeOutput(), 1000).ok());
    // Cil dostane jen overovaci ramec volajiciho (prvni ramec), odpovi stavem seznamu.
    const std::vector<uint8_t> output = scenario.initiator->takeOutput();
    const size_t auth_size = 2 + ((static_cast<size_t>(output[0]) << 8) | output[1]);
    REQUIRE(scenario.responder->receive(ByteView(output).first(auth_size), 1000).ok());
    CHECK(scenario.initiator->receive(scenario.responder->takeOutput(), 1000).code == ErrorCode::VerificationFailed);
    CHECK(scenario.initiator->state() == ChannelState::Closed);
    CHECK(scenario.initiator->failure() == HandshakeFailure::ListFork);
    CHECK(scenario.initiator_log.events.back().message.find("\"reason\":\"list_fork\"") != std::string::npos);
    CHECK(scenario.initiator_list.list().version == 1);
}

TEST_CASE("seznam protejsku: neprijaty seznam nebo jiny nez ohlaseny stav je list_rejected") {
    SUBCASE("ohlasena verze 3, ale poslany seznam ma pozmeneny podpis") {
        Scenario scenario;
        scenario.hold(3, 2);
        FakeDeviceList fake;
        fake.state.version = 3;
        fake.state.hash = hexArray<32>(scenario.lists.at("chain").at(2).at("list_hash"));
        fake.signed_list = scenario.signedList(3);
        fake.signed_list.back() ^= 0x01;
        DeviceChannel::Config initiator_config = scenario.initiatorConfig();
        initiator_config.device_list = &fake;
        scenario.create(initiator_config, scenario.responderConfig());
        scenario.pump();
        CHECK(scenario.responder->state() == ChannelState::Closed);
        CHECK(scenario.responder->failure() == HandshakeFailure::ListRejected);
        CHECK(scenario.responder_list.list().version == 2);
        CHECK(scenario.eventNames(scenario.responder_log) ==
              "e2e_handshake_started device_list_state_exchanged device_list_rejected e2e_handshake_failed ");
        CHECK(scenario.responder_log.events[2].message.find("\"reason\":\"bad_signature\"") != std::string::npos);
        CHECK(scenario.responder_log.events[3].message.find("\"reason\":\"list_rejected\"") != std::string::npos);
    }
    SUBCASE("ohlasen jiny hash, nez ma poslany (jinak platny) seznam") {
        Scenario scenario;
        scenario.hold(3, 2);
        FakeDeviceList fake;
        fake.state.version = 3;
        fake.state.hash.fill(0x77);
        fake.signed_list = scenario.signedList(3);
        DeviceChannel::Config initiator_config = scenario.initiatorConfig();
        initiator_config.device_list = &fake;
        scenario.create(initiator_config, scenario.responderConfig());
        scenario.pump();
        CHECK(scenario.responder->failure() == HandshakeFailure::ListRejected);
        CHECK(scenario.responder->state() == ChannelState::Closed);
    }
    SUBCASE("ohlasena verze 3, poslana platna verze 2 (stejna, jakou cil drzi)") {
        Scenario scenario;
        scenario.hold(3, 2);
        FakeDeviceList fake;
        fake.state.version = 3;
        fake.state.hash = hexArray<32>(scenario.lists.at("chain").at(2).at("list_hash"));
        fake.signed_list = scenario.signedList(2);
        DeviceChannel::Config initiator_config = scenario.initiatorConfig();
        initiator_config.device_list = &fake;
        scenario.create(initiator_config, scenario.responderConfig());
        scenario.pump();
        CHECK(scenario.responder->failure() == HandshakeFailure::ListRejected);
    }
}

TEST_CASE("podpis handshaku: vadny podpis protejsku je signature_invalid (zlata udalost e2e_handshake_failed)") {
    Scenario scenario;
    scenario.hold(3, 2);
    BrokenSigner broken(*scenario.responder_keys);
    DeviceChannel::Config responder_config = scenario.responderConfig();
    responder_config.device_keys = &broken;
    scenario.create(scenario.initiatorConfig(), responder_config);
    scenario.pump();
    CHECK(scenario.initiator->state() == ChannelState::Closed);
    CHECK(scenario.initiator->failure() == HandshakeFailure::SignatureInvalid);
    REQUIRE(scenario.initiator_log.events.size() == 2);
    CHECK(scenario.initiator_log.events[1] == ap_test::goldenEvent(scenario.catalog, "e2e_handshake_failed"));
    // Cil se od volajiciho uz nic nedozvi (zavrit bez odpovedi): zustava v handshaku do casove meze.
    CHECK(scenario.responder->state() == ChannelState::Handshake);
    CHECK(scenario.responder->checkTimeout(1000 + kHandshakeTimeoutMs + 1).code == ErrorCode::Timeout);
    CHECK(scenario.responder->failure() == HandshakeFailure::Timeout);
}

TEST_CASE("identita protejsku: jine zarizeni, nez se cekalo, a spojeni se sebou") {
    SUBCASE("cil je jine zarizeni nez v prologu volajiciho: zprava 2 neprojde (decrypt_failed)") {
        Scenario scenario;
        scenario.hold(3, 3);
        DeviceChannel::Config initiator_config = scenario.initiatorConfig();
        initiator_config.peer_device_id[0] ^= 0x01;
        scenario.create(initiator_config, scenario.responderConfig());
        scenario.pump();
        CHECK(scenario.initiator->failure() == HandshakeFailure::DecryptFailed);
        CHECK(scenario.responder->state() != ChannelState::Open);
    }
    SUBCASE("jine zarizeni se vydava za ocekavany cil (spravny prolog, vlastni klic): peer_mismatch") {
        // Rucni cil: handshake se spravnym prologem, overovaci ramec podepsany jinym klicem.
        Scenario scenario;
        scenario.hold(3, 3);
        auto created = DeviceChannel::create(scenario.initiatorConfig(), 1000);
        REQUIRE(created.ok());
        scenario.initiator = created.take();
        const std::vector<uint8_t> prologue = hexBytes(scenario.nn.at("prologue"));
        const std::vector<uint8_t> ephemeral = hexBytes(scenario.nn.at("responder_ephemeral_private_key"));
        NoiseHandshake::Config config;
        config.pattern = NoisePattern::NN;
        config.initiator = false;
        config.prologue = prologue;
        config.ephemeral_private_key = ephemeral;
        NoiseHandshake handshake = NoiseHandshake::create(config).take();
        const std::vector<uint8_t> first = scenario.initiator->takeOutput();
        REQUIRE(handshake.readMessage(ByteView(first).subspan(2)).ok());
        std::vector<uint8_t> reply = encodeFrame(handshake.writeMessage({}).value()).value();
        const HandshakeHash hash = handshake.handshakeHash();
        FrameCipher outgoing(std::move(handshake.split().value().responder_to_initiator));

        const std::vector<uint8_t> seed = ap_test::bytesOf("another device");
        auto other_keys = crypto::SoftwareDeviceKeys::fromSeed(seed).take();
        AuthFrame frame;
        frame.signing_key = other_keys->signingPublicKey();
        frame.signature = other_keys->sign(handshakeSignatureInput(Envelope::EndToEnd, HandshakeRole::Responder, hash)).value();
        frame.protocol_versions = {1};
        const std::vector<uint8_t> auth = outgoing.seal(encodeAuthFrame(frame).value()).value();
        reply.insert(reply.end(), auth.begin(), auth.end());
        CHECK(scenario.initiator->receive(reply, 1000).code == ErrorCode::VerificationFailed);
        CHECK(scenario.initiator->failure() == HandshakeFailure::PeerMismatch);
        CHECK(scenario.initiator->takeOutput().empty());
    }
    SUBCASE("odraz overovaciho ramce: protejsek posle muj podpisovy klic: peer_is_self") {
        Scenario scenario;
        scenario.hold(3, 3);
        auto created = DeviceChannel::create(scenario.initiatorConfig(), 1000);
        REQUIRE(created.ok());
        scenario.initiator = created.take();
        const std::vector<uint8_t> prologue = hexBytes(scenario.nn.at("prologue"));
        const std::vector<uint8_t> ephemeral = hexBytes(scenario.nn.at("responder_ephemeral_private_key"));
        NoiseHandshake::Config config;
        config.pattern = NoisePattern::NN;
        config.initiator = false;
        config.prologue = prologue;
        config.ephemeral_private_key = ephemeral;
        NoiseHandshake handshake = NoiseHandshake::create(config).take();
        const std::vector<uint8_t> first = scenario.initiator->takeOutput();
        REQUIRE(handshake.readMessage(ByteView(first).subspan(2)).ok());
        std::vector<uint8_t> reply = encodeFrame(handshake.writeMessage({}).value()).value();
        FrameCipher outgoing(std::move(handshake.split().value().responder_to_initiator));
        // Otevreny text ramce volajiciho z vektoru (stejne klice, stejny hash).
        const std::vector<uint8_t> auth = outgoing.seal(hexBytes(scenario.nn.at("initiator_auth_frame").at("plaintext"))).value();
        reply.insert(reply.end(), auth.begin(), auth.end());
        CHECK(scenario.initiator->receive(reply, 1000).code == ErrorCode::VerificationFailed);
        CHECK(scenario.initiator->failure() == HandshakeFailure::PeerIsSelf);
    }
    SUBCASE("protejsek = toto zarizeni: spojeni se vubec neotevre") {
        Scenario scenario;
        scenario.hold(3, 3);
        DeviceChannel::Config config = scenario.initiatorConfig();
        config.peer_device_id = scenario.initiator_id;
        CHECK(DeviceChannel::create(config, 0).error().code == ErrorCode::VerificationFailed);
        CHECK(scenario.initiator_log.events.empty());
    }
    SUBCASE("odraz: volajicimu se vrati jeho vlastni bajty") {
        Scenario scenario;
        scenario.hold(3, 3);
        scenario.create();
        const std::vector<uint8_t> own = scenario.initiator->takeOutput();
        CHECK_FALSE(scenario.initiator->receive(own, 1000).ok());
        CHECK(scenario.initiator->state() == ChannelState::Closed);
        CHECK(scenario.initiator->failure() == HandshakeFailure::MessageLength);   // 32 B misto 48 B
    }
}

TEST_CASE("pozmenene a prehrane bajty, delky a casova mez") {
    SUBCASE("pozmeneny bajt overovaciho ramce: decrypt_failed") {
        Scenario scenario;
        scenario.hold(3, 2);
        scenario.create();
        REQUIRE(scenario.responder->receive(scenario.initiator->takeOutput(), 1000).ok());
        std::vector<uint8_t> second = scenario.responder->takeOutput();
        second[60] ^= 0x01;   // uvnitr overovaciho ramce za zpravou 2
        CHECK(scenario.initiator->receive(second, 1000).code == ErrorCode::VerificationFailed);
        CHECK(scenario.initiator->failure() == HandshakeFailure::DecryptFailed);
        CHECK(scenario.initiator->takeOutput().empty());
        CHECK(scenario.initiator_log.events.back().message.find("\"reason\":\"decrypt_failed\"") != std::string::npos);
    }
    SUBCASE("zprava 1 spatne delky na cili: message_length") {
        Scenario scenario;
        scenario.hold(3, 2);
        scenario.create();
        const std::vector<uint8_t> wrong = {0x00, 0x03, 1, 2, 3};
        CHECK(scenario.responder->receive(wrong, 1000).code == ErrorCode::Format);
        CHECK(scenario.responder->failure() == HandshakeFailure::MessageLength);
        CHECK(scenario.responder->takeOutput().empty());
    }
    SUBCASE("po otevreni: prehrany ramec a ramec delky 0 obal zavrou, bez udalosti selhani handshaku") {
        Scenario scenario;
        scenario.hold(3, 3);
        scenario.create();
        scenario.pump();
        REQUIRE(scenario.initiator->state() == ChannelState::Open);
        REQUIRE(scenario.initiator->send(std::vector<uint8_t>{1, 2, 3}).ok());
        const std::vector<uint8_t> frame = scenario.initiator->takeOutput();
        REQUIRE(scenario.responder->receive(frame, 5000).ok());
        CHECK(scenario.responder->takeReceived() == std::vector<uint8_t>{1, 2, 3});
        const size_t events_before = scenario.responder_log.events.size();
        CHECK(scenario.responder->receive(frame, 5000).code == ErrorCode::VerificationFailed);
        CHECK(scenario.responder->state() == ChannelState::Closed);
        CHECK(scenario.responder->failure() == HandshakeFailure::DecryptFailed);
        CHECK(scenario.responder->takeReceived().empty());
        CHECK(scenario.responder_log.events.size() == events_before);

        const std::vector<uint8_t> zero = {0x00, 0x00};
        CHECK(scenario.initiator->receive(zero, 5000).code == ErrorCode::Format);
        CHECK(scenario.initiator->failure() == HandshakeFailure::MessageLength);
    }
    SUBCASE("vyprseni 30 s je duvod timeout, zavreni transportu pred overenim closed") {
        Scenario scenario;
        scenario.hold(3, 2);
        scenario.create();
        CHECK(scenario.initiator->checkTimeout(1000 + kHandshakeTimeoutMs).ok());
        CHECK(scenario.initiator->checkTimeout(1000 + kHandshakeTimeoutMs + 1).code == ErrorCode::Timeout);
        CHECK(scenario.initiator->failure() == HandshakeFailure::Timeout);
        CHECK(scenario.initiator_log.events.back().message.find("\"reason\":\"timeout\"") != std::string::npos);
        scenario.responder->transportClosed();
        CHECK(scenario.responder->state() == ChannelState::Closed);
        CHECK(scenario.responder->failure() == HandshakeFailure::Closed);
    }
    SUBCASE("konfigurace: chybi identita nebo seznam, strana nedrzi zadny seznam") {
        Scenario scenario;
        DeviceChannel::Config config = scenario.initiatorConfig();
        CHECK(DeviceChannel::create(config, 0).error().code == ErrorCode::InvalidArgument);   // zadny seznam
        scenario.hold(3, 2);
        config.device_keys = nullptr;
        CHECK(DeviceChannel::create(config, 0).error().code == ErrorCode::InvalidArgument);
        config = scenario.initiatorConfig();
        config.device_list = nullptr;
        CHECK(DeviceChannel::create(config, 0).error().code == ErrorCode::InvalidArgument);
        config = scenario.initiatorConfig();
        config.protocol_versions = {2, 1};
        CHECK(DeviceChannel::create(config, 0).error().code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("ramec stavu seznamu, ktery neni platne CBOR podle schematu, je list_state_invalid") {
    // Protejsek, ktery misto stavu seznamu posle jine bajty: test hraje cil rucne nad Noise.
    Scenario scenario;
    scenario.hold(3, 3);
    auto created = DeviceChannel::create(scenario.initiatorConfig(), 1000);
    REQUIRE(created.ok());
    DeviceChannel& initiator = *created.value();

    NoiseHandshake::Config noise;
    noise.pattern = NoisePattern::NN;
    noise.initiator = false;
    const std::vector<uint8_t> prologue = hexBytes(scenario.nn.at("prologue"));
    noise.prologue = prologue;
    const std::vector<uint8_t> ephemeral = hexBytes(scenario.nn.at("responder_ephemeral_private_key"));
    noise.ephemeral_private_key = ephemeral;
    NoiseHandshake handshake = NoiseHandshake::create(noise).take();
    FrameAssembler assembler;
    assembler.append(initiator.takeOutput());
    REQUIRE(handshake.readMessage(*assembler.next()).ok());
    const std::vector<uint8_t> message_2 = encodeFrame(handshake.writeMessage(ByteView()).value()).value();
    NoiseTransport transport = handshake.split().take();
    FrameCipher to_initiator(std::move(transport.responder_to_initiator));

    std::vector<uint8_t> wire = message_2;
    const std::vector<uint8_t> auth = to_initiator.seal(hexBytes(scenario.nn.at("responder_auth_frame").at("plaintext"))).value();
    wire.insert(wire.end(), auth.begin(), auth.end());
    REQUIRE(initiator.receive(wire, 1001).ok());
    CHECK(initiator.state() == ChannelState::Handshake);

    std::vector<uint8_t> bad_state;
    SUBCASE("neznamy klic v mape") {
        // Mapa {"comment": "x"} schematu neodpovida.
        bad_state = {0xA1, 0x67, 'c', 'o', 'm', 'm', 'e', 'n', 't', 0x61, 'x'};
    }
    SUBCASE("bajty, ktere nejsou CBOR") { bad_state = {0xFF, 0x00, 0x01}; }
    SUBCASE("misto stavu seznamu prisel rovnou seznam") { bad_state = scenario.signedList(3); }
    const std::vector<uint8_t> frame = to_initiator.seal(bad_state).value();
    CHECK(initiator.receive(frame, 1002).code == ErrorCode::VerificationFailed);
    CHECK(initiator.state() == ChannelState::Closed);
    CHECK(initiator.failure() == HandshakeFailure::ListStateInvalid);
    CHECK_FALSE(initiator.wasOpen());
    CHECK(initiator.takeOutput().empty());   // zavrit bez odpovedi
    REQUIRE_FALSE(scenario.initiator_log.events.empty());
    CHECK(scenario.initiator_log.events.back().message.find("\"event\":\"e2e_handshake_failed\"") != std::string::npos);
    CHECK(scenario.initiator_log.events.back().message.find("\"reason\":\"list_state_invalid\"") != std::string::npos);
}

TEST_CASE("vektor noise-nn.json: zaviraci ramec (radne zavreni) a jeho rozliseni od utnuti") {
    Scenario scenario;
    scenario.hold(3, 2);
    scenario.create();
    scenario.pump();
    DeviceChannel& initiator = *scenario.initiator;
    DeviceChannel& responder = *scenario.responder;
    REQUIRE(initiator.state() == ChannelState::Open);
    REQUIRE(responder.state() == ChannelState::Open);
    CHECK(initiator.wasOpen());
    CHECK_FALSE(responder.closedByPeer());

    // Vektor: cil zavira po datovych ramcich z `frames`.
    Scenario vector;
    vector.hold(3, 2);
    vector.create();
    vector.pump();
    const io::Json& frames = vector.nn.at("frames");
    for (size_t index = 5; index < frames.size(); ++index) {
        const bool from_initiator = frames.at(index).at("direction").get<std::string>() == "initiator_to_responder";
        DeviceChannel& sender = from_initiator ? *vector.initiator : *vector.responder;
        DeviceChannel& receiver = from_initiator ? *vector.responder : *vector.initiator;
        REQUIRE(sender.send(hexBytes(frames.at(index).at("plaintext"))).ok());
        REQUIRE(receiver.receive(sender.takeOutput(), 5000).ok());
        (void)receiver.takeReceived();
    }
    REQUIRE(vector.responder->close().ok());
    const std::vector<uint8_t> closing = vector.responder->takeOutput();
    CHECK(toHex(closing) == vector.nn.at("closing_frame").at("wire").get<std::string>());
    CHECK(closing.size() == 18);
    CHECK(vector.responder->state() == ChannelState::Closed);
    CHECK(vector.responder->closedLocally());
    CHECK(vector.responder->failure() == HandshakeFailure::None);
    CHECK_FALSE(vector.responder->send(std::vector<uint8_t>{1}).ok());
    CHECK_FALSE(vector.responder->close().ok());

    REQUIRE(vector.initiator->receive(closing, 5001).ok());
    CHECK(vector.initiator->state() == ChannelState::Closed);
    CHECK(vector.initiator->closedByPeer());
    CHECK(vector.initiator->failure() == HandshakeFailure::None);

    // Utnuti: transport skonci bez zaviraciho ramce - zadny z priznaku radneho zavreni.
    Scenario cut;
    cut.hold(3, 3);
    cut.create();
    cut.pump();
    cut.responder->transportClosed();
    CHECK(cut.responder->state() == ChannelState::Closed);
    CHECK_FALSE(cut.responder->closedByPeer());
    CHECK_FALSE(cut.responder->closedLocally());
    // Zaviraci ramec pred overenim protejsku je chyba delky.
    Scenario early;
    early.hold(3, 3);
    early.create();
    std::vector<uint8_t> forged = {0x00, 0x10};
    forged.resize(18, 0xAA);
    CHECK(early.responder->receive(forged, 1001).code == ErrorCode::Format);
    CHECK(early.responder->failure() == HandshakeFailure::MessageLength);
}

TEST_CASE("drzeny seznam se zmeni behem handshaku: obal se zavre a spojeni se otevre znovu") {
    Scenario scenario;
    scenario.hold(2, 2);
    scenario.create();
    REQUIRE(scenario.responder->receive(scenario.initiator->takeOutput(), 1000).ok());
    REQUIRE(scenario.initiator->receive(scenario.responder->takeOutput(), 1000).ok());   // volajici ohlasil verzi 2
    // Mezitim prijde volajicimu od relay verze 3.
    REQUIRE(scenario.initiator_list.accept(scenario.signedList(3), ListSource::Relay).value() == ListVerdict::Accepted);
    REQUIRE(scenario.responder->receive(scenario.initiator->takeOutput(), 1000).ok());
    CHECK(scenario.initiator->receive(scenario.responder->takeOutput(), 1000).code == ErrorCode::Busy);
    CHECK(scenario.initiator->state() == ChannelState::Closed);
    CHECK(scenario.initiator->failure() == HandshakeFailure::Closed);
}

TEST_CASE("svazani application v prologu: shodne aplikace projdou, rozdilne selzou v handshaku") {
    SUBCASE("shodne jmeno aplikace na obou stranach se otevre") {
        Scenario scenario;
        scenario.hold(3, 3);
        DeviceChannel::Config init_cfg = scenario.initiatorConfig();
        DeviceChannel::Config resp_cfg = scenario.responderConfig();
        init_cfg.application = "ssh";
        resp_cfg.application = "ssh";
        scenario.create(init_cfg, resp_cfg);
        scenario.pump();
        CHECK(scenario.initiator->state() == ChannelState::Open);
        CHECK(scenario.responder->state() == ChannelState::Open);
        CHECK(scenario.initiator->handshakeHash() == scenario.responder->handshakeHash());
    }
    SUBCASE("rozdilne jmeno aplikace na obou stranach selze (decrypt_failed)") {
        Scenario scenario;
        scenario.hold(3, 3);
        DeviceChannel::Config init_cfg = scenario.initiatorConfig();
        DeviceChannel::Config resp_cfg = scenario.responderConfig();
        init_cfg.application = "ssh";
        resp_cfg.application = "chat";
        scenario.create(init_cfg, resp_cfg);
        scenario.pump();
        CHECK(scenario.initiator->state() == ChannelState::Closed);
        CHECK(scenario.initiator->failure() == HandshakeFailure::DecryptFailed);
        CHECK(scenario.responder->state() != ChannelState::Open);
    }
    SUBCASE("jedna strana ma aplikaci a druha prazdnou: handshake selze") {
        Scenario scenario;
        scenario.hold(3, 3);
        DeviceChannel::Config init_cfg = scenario.initiatorConfig();
        DeviceChannel::Config resp_cfg = scenario.responderConfig();
        init_cfg.application = "ssh";
        resp_cfg.application = "";
        scenario.create(init_cfg, resp_cfg);
        scenario.pump();
        CHECK(scenario.initiator->state() == ChannelState::Closed);
        CHECK(scenario.initiator->failure() == HandshakeFailure::DecryptFailed);
        CHECK(scenario.responder->state() != ChannelState::Open);
    }
}

TEST_CASE("same_account = false: meziuctova relace neposila ListState ani PeerList a vymeni data") {
    class ContactOnlyPort final : public DeviceListPort {
    public:
        DeviceId              expected_id{};
        crypto::P256PublicKey expected_key{};
        bool                  allow = true;
        mutable int           list_state_calls = 0;
        mutable int           signed_list_calls = 0;
        int                   accept_peer_list_calls = 0;
        mutable int           is_member_calls = 0;

        ListState listState() const override {
            ++list_state_calls;
            return ListState{};   // verze 0 - vlastni seznam se u ciziho kontaktu nepouziva
        }
        std::vector<uint8_t> signedDeviceList() const override {
            ++signed_list_calls;
            return {};
        }
        bool acceptPeerList(ByteView) override {
            ++accept_peer_list_calls;
            return false;
        }
        bool isMember(const DeviceId& id, const crypto::P256PublicKey& key) const override {
            ++is_member_calls;
            return allow && id == expected_id && key == expected_key;
        }
    };

    SUBCASE("uspesny handshake bez vymeny device_list a obousmerny prenos dat") {
        Scenario scenario;
        scenario.initiator_random.push(hexBytes(scenario.nn.at("initiator_ephemeral_private_key")));
        scenario.responder_random.push(hexBytes(scenario.nn.at("responder_ephemeral_private_key")));

        ContactOnlyPort init_port;
        init_port.expected_id = scenario.responder_id;
        init_port.expected_key = scenario.responder_keys->signingPublicKey();

        ContactOnlyPort resp_port;
        resp_port.expected_id = scenario.initiator_id;
        resp_port.expected_key = scenario.initiator_keys->signingPublicKey();

        DeviceChannel::Config init_cfg = scenario.initiatorConfig();
        DeviceChannel::Config resp_cfg = scenario.responderConfig();
        init_cfg.application = "chat";
        resp_cfg.application = "chat";
        init_cfg.same_account = false;
        resp_cfg.same_account = false;
        init_cfg.device_list = &init_port;
        resp_cfg.device_list = &resp_port;

        scenario.create(init_cfg, resp_cfg);
        DeviceChannel& initiator = *scenario.initiator;
        DeviceChannel& responder = *scenario.responder;

        // Zprava 1 (Noise e) -> cil vrati zpravu 2 (e, ee) + auth_frame.
        const std::vector<uint8_t> m1 = initiator.takeOutput();
        REQUIRE(responder.receive(m1, 1001).ok());
        const std::vector<uint8_t> m2_and_auth = responder.takeOutput();
        CHECK(responder.state() == ChannelState::Handshake);

        // Volajici overi auth_frame cile a bez ListState rovnou prejde do Open; odesle jen svuj auth_frame.
        REQUIRE(initiator.receive(m2_and_auth, 1002).ok());
        CHECK(initiator.state() == ChannelState::Open);
        const std::vector<uint8_t> init_auth = initiator.takeOutput();
        REQUIRE_FALSE(init_auth.empty());

        // Cil overi auth_frame volajiciho a bez ListState rovnou prejde do Open; nic dalsiho neposila.
        REQUIRE(responder.receive(init_auth, 1003).ok());
        CHECK(responder.state() == ChannelState::Open);
        CHECK(responder.takeOutput().empty());

        // Zadny ListState ani PeerList nebyl cten, poslan ani prijat.
        CHECK(init_port.list_state_calls == 0);
        CHECK(init_port.signed_list_calls == 0);
        CHECK(init_port.accept_peer_list_calls == 0);
        CHECK(init_port.is_member_calls == 1);
        CHECK(resp_port.list_state_calls == 0);
        CHECK(resp_port.signed_list_calls == 0);
        CHECK(resp_port.accept_peer_list_calls == 0);
        CHECK(resp_port.is_member_calls == 1);

        // Log neobsahuje device_list_state_exchanged.
        CHECK(scenario.eventNames(scenario.initiator_log) == "e2e_handshake_started e2e_handshake_completed ");
        CHECK(scenario.eventNames(scenario.responder_log) == "e2e_handshake_started e2e_handshake_completed ");

        // Obousmerna vymena aplikacnich dat.
        const std::vector<uint8_t> ping = {'h', 'e', 'l', 'l', 'o'};
        const std::vector<uint8_t> pong = {'w', 'o', 'r', 'l', 'd'};
        REQUIRE(initiator.send(ping).ok());
        REQUIRE(responder.receive(initiator.takeOutput(), 2000).ok());
        CHECK(responder.takeReceived() == ping);

        REQUIRE(responder.send(pong).ok());
        REQUIRE(initiator.receive(responder.takeOutput(), 2001).ok());
        CHECK(initiator.takeReceived() == pong);
    }

    SUBCASE("neznamy kontakt (isMember = false) selze jako PeerUnknown") {
        Scenario scenario;
        scenario.initiator_random.push(hexBytes(scenario.nn.at("initiator_ephemeral_private_key")));
        scenario.responder_random.push(hexBytes(scenario.nn.at("responder_ephemeral_private_key")));

        ContactOnlyPort init_port;
        init_port.expected_id = scenario.responder_id;
        init_port.expected_key = scenario.responder_keys->signingPublicKey();

        ContactOnlyPort resp_port;
        resp_port.allow = false;

        DeviceChannel::Config init_cfg = scenario.initiatorConfig();
        DeviceChannel::Config resp_cfg = scenario.responderConfig();
        init_cfg.application = "chat";
        resp_cfg.application = "chat";
        init_cfg.same_account = false;
        resp_cfg.same_account = false;
        init_cfg.device_list = &init_port;
        resp_cfg.device_list = &resp_port;

        scenario.create(init_cfg, resp_cfg);
        scenario.pump();
        CHECK(scenario.responder->state() == ChannelState::Closed);
        CHECK(scenario.responder->failure() == HandshakeFailure::PeerUnknown);
        CHECK(resp_port.list_state_calls == 0);
        CHECK(resp_port.signed_list_calls == 0);
    }

    SUBCASE("neshoda rezimu same_account (true vs false) selze v handshaku a nedoruci ListState jako data") {
        Scenario scenario;
        scenario.hold(3, 3);

        ContactOnlyPort resp_port;
        resp_port.expected_id = scenario.initiator_id;
        resp_port.expected_key = scenario.initiator_keys->signingPublicKey();

        DeviceChannel::Config init_cfg = scenario.initiatorConfig();
        DeviceChannel::Config resp_cfg = scenario.responderConfig();
        init_cfg.application = "chat";
        resp_cfg.application = "chat";
        init_cfg.same_account = true;
        resp_cfg.same_account = false;
        resp_cfg.device_list = &resp_port;

        scenario.create(init_cfg, resp_cfg);
        scenario.pump();
        CHECK(scenario.initiator->state() == ChannelState::Closed);
        CHECK(scenario.initiator->failure() == HandshakeFailure::DecryptFailed);
        CHECK(scenario.responder->state() != ChannelState::Open);
        CHECK(scenario.initiator->takeReceived().empty());
        CHECK(scenario.responder->takeReceived().empty());
    }
}
