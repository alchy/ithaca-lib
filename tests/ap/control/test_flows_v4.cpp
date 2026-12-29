// @component ap_control-tests
// @purpose   Test toku verze 4: pridani zarizeni vazane na ucet. Zlovolny relay (podvrzeny nebo prehrany zapeceteny ucet, cizi realm, neplatny podpis dohodoveho klice, cizi seznam a obal), pravidla automatu relay pro device_add_account a device_add_signed a jedna chyba pro stary i neplatny podpis.
// @depends   ap_codec, ap_identity, ap_secure
#include <doctest.h>

#include "control_client_test_access.h"
#include "control_test_relay.h"

#include <ithaca/ap/codec/cbor.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/pairing.h>
#include <ithaca/ap/secure/seal.h>
#include <ithaca/ap/secure/secret_wrap.h>
#include <ithaca/ap/secure/signatures.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

using namespace control_test;

namespace {

constexpr std::string_view kOtherUserId = "u_00112233445566778899aabbccddeeff";

bool logged(const ap_test::EventLog& log, std::string_view needle) {
    for (const ap_test::LoggedEvent& event : log.events) {
        if (event.message.find(needle) != std::string::npos) return true;
    }
    return false;
}

// Pocet pozadavku daneho typu, ktere zarizeni poslalo na drat.
template <typename Body>
size_t sent(const Connection& connection) {
    size_t total = 0;
    for (const WireMessage& wire : connection.wire) {
        if (!wire.outgoing) continue;
        const DecodedMessage message = decodeMessage(wire.plaintext);
        if (message.failure != DecodeFailure::None || message.kind != MessageKind::Request) continue;
        total += std::holds_alternative<Body>(message.request.body) ? 1 : 0;
    }
    return total;
}

bool commandIssued(const TestRelay& relay, const CommandBody& body) {
    return std::find(relay.commands.begin(), relay.commands.end(), commandName(body)) != relay.commands.end();
}

// Chyby relay na pozadavek daneho typu (OperationFailed), v poradi.
std::vector<ProtocolError> failures(const Connection& connection, MessageType type) {
    std::vector<ProtocolError> codes;
    for (const ClientEvent& event : connection.events) {
        if (const auto* failed = std::get_if<OperationFailed>(&event); failed != nullptr && failed->operation == type) {
            codes.push_back(failed->error.code);
        }
    }
    return codes;
}

// Obsah zapeceteneho uctu (docs/ap/pairing.md, verze 4) a co podepisuje user_sig. Vychozi hodnoty =
// poctivy schvalujici pocitac; test meni jednotlive pole.
struct AccountBox {
    std::string               realm;
    std::string               user_id;
    secure::PairingNonce      payload_nonce_a{};
    secure::AddAccountBinding binding;
    std::string               signed_realm;
    std::string               signed_user_id;
    std::vector<uint8_t>      user_private_key;
    Id16                      associated_pairing{};
};

struct Scenario {
    io::Json    fixture = ap_test::loadFixture("control-flows.json");
    TestRelay   relay{fixture};
    Connection* pc = nullptr;
    Connection* mac = nullptr;

    Scenario() {
        relay.client_versions = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox,
                                 kControlProtocolVersionInviteNotices, kControlProtocolVersionAccountBinding};
        relay.server_versions = relay.client_versions;
    }

    Id16                 pairing() const { return relay.id16("pairing_id"); }
    secure::PairingNonce nonce(const char* key) const { return hexArray<32>(relay.world.at(key)); }

    // PC-pracovna (registrovane) a MacBook (nove) az po potvrzeni kratkeho kodu na obou stranach.
    void pairUntilSas() {
        relay.addAccount(relay.bytes("signed_list_1"));
        relay.at(500);
        pc = &relay.open("pc", "pc", relay.clientAccount(relay.bytes("signed_list_1"), relay.bytes("wrapped_for_pc")));
        REQUIRE(pc->client->isRegistered());
        relay.at(540);
        mac = &relay.open("mac", "mac");
        mac->random.push(relay.bytes("nonce_b"));
        REQUIRE(mac->client->startDeviceAdd(relay.text("email"), relay.now_ms).ok());
        relay.pump();
        REQUIRE(mac->client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        relay.pump();
        REQUIRE(mac->last<DeviceAddCodeReady>() != nullptr);
        pc->random.push(relay.bytes("nonce_a"));
        REQUIRE(pc->client->claimDeviceAdd(pairing(), relay.now_ms).ok());
        relay.pump();
        REQUIRE(pc->last<PairingSasReady>() != nullptr);
        REQUIRE(mac->last<PairingSasReady>() != nullptr);
        relay.at(560);
        REQUIRE(mac->client->confirmPairingCode(relay.now_ms).ok());
        REQUIRE(pc->client->confirmPairingSas(pairing(), relay.now_ms).ok());
    }

    // Schvaleni na PC (zapeceteni uctu, pak obaleni klice); relay vse dorucuje hned.
    Status approve() {
        pc->random.push(relay.bytes("account_seal_ephemeral_scalar"));
        pc->random.push(relay.bytes("wrap_ephemeral_scalar"));
        const Status status = pc->client->approveDeviceAdd(pairing(), relay.now_ms);
        relay.pump();
        return status;
    }

    AccountBox honestBox() const {
        AccountBox box;
        box.realm = relay.text("realm");
        box.user_id = relay.text("user_id");
        box.payload_nonce_a = nonce("nonce_a");
        box.binding.pairing_id = pairing();
        box.binding.nonce_a = nonce("nonce_a");
        box.binding.nonce_b = nonce("nonce_b");
        box.binding.signing_key = mac->peer->keys->signingPublicKey();
        box.binding.key_agreement_key = mac->peer->keys->keyAgreementPublicKey();
        box.signed_realm = box.realm;
        box.signed_user_id = box.user_id;
        box.user_private_key = relay.bytes("user_private_scalar");
        box.associated_pairing = pairing();
        return box;
    }

    // Zapeceti obsah pro dohodovy klic MacBooku (jako sendAccount v ControlClient).
    std::vector<uint8_t> seal(const AccountBox& box) const {
        const Result<crypto::P256Signature> user_sig =
            secure::signAddAccount(box.user_private_key, box.binding, box.signed_realm, box.signed_user_id);
        REQUIRE(user_sig.ok());
        codec::CborValue map = codec::CborValue::map();
        map.set("realm", codec::CborValue::text(box.realm));
        map.set("user_id", codec::CborValue::text(box.user_id));
        map.set("nonce_a", codec::CborValue::bytes(box.payload_nonce_a));
        map.set("user_sig", codec::CborValue::bytes(user_sig.value()));
        const std::vector<uint8_t> plaintext = codec::encodeCbor(map);
        std::vector<uint8_t> associated_data{'a', 'p', '-', 'a', 'd', 'd', '-', 'a', 'c', 'c', 'o', 'u', 'n', 't', '/', '1'};
        associated_data.insert(associated_data.end(), box.associated_pairing.begin(), box.associated_pairing.end());
        secure::QueuedRandomSource random;
        random.push(relay.bytes("account_seal_ephemeral_scalar_2"));
        Result<std::vector<uint8_t>> sealed = secure::sealToDevice(plaintext, associated_data, mac->peer->device_id,
                                                                   mac->peer->keys->keyAgreementPublicKey(), &random);
        REQUIRE(sealed.ok());
        return sealed.take();
    }

    // Nove zarizeni ucet odmitlo: nic nepodepsalo, pridani zahodilo a schvaleni neprobehlo.
    void checkAccountRefused() const {
        CHECK(sent<DeviceAddSigned>(*mac) == 0);
        CHECK_FALSE(commandIssued(relay, CommandBody{DeviceAddSignedCmd{}}));
        const DeviceAddEnded* ended = mac->last<DeviceAddEnded>();
        REQUIRE(ended != nullptr);
        CHECK(ended->end == DeviceAddEnd::Discarded);
        CHECK(ended->discard_reason == "account_invalid");
        CHECK(logged(mac->peer->log, "\"reason\":\"account_invalid\""));
        CHECK(logged(mac->peer->log, "\"event\":\"device_add_discarded\""));
        CHECK_FALSE(logged(mac->peer->log, "\"event\":\"device_add_key_signed\""));
        CHECK(sent<DeviceAddApprove>(*pc) == 0);
        CHECK(relay.account()->list.version == 1);
        CHECK_FALSE(mac->client->isRegistered());
    }

    // Seznam uctu (realm, user_id) s MacBookem, podepsany pro tento ucet (ap-ka/2) i uzivatelskym klicem.
    std::vector<uint8_t> listFor(std::string_view realm, std::string_view user_id) const {
        const Result<crypto::P256Signature> signature =
            secure::signKeyAgreementKeyForAccount(*mac->peer->keys, realm, user_id);
        REQUIRE(signature.ok());
        identity::NewDevice device;
        device.name = mac->peer->info.device_name;
        device.device_class = DeviceClass::Computer;
        device.signing_key = mac->peer->keys->signingPublicKey();
        device.key_agreement_key = mac->peer->keys->keyAgreementPublicKey();
        device.key_agreement_signature = signature.value();
        const std::vector<uint8_t> user_key = relay.bytes("user_private_scalar");
        const Result<identity::SignedListResult> list =
            identity::createFirstDeviceList(user_id, realm, device, relay.now_ms / 1000, user_key);
        REQUIRE(list.ok());
        return list.value().signed_device_list;
    }

    // Relay doruci MacBooku schvaleny vysledek (zarizeni uz kod potvrdilo).
    void deliverResult(const std::vector<uint8_t>& list, const std::vector<uint8_t>& wrapped) {
        REQUIRE(mac->server->notify(DeviceAddResult{pairing(), DeviceAddOutcome::Approved, list, wrapped}).ok());
        relay.pump();
    }

    void checkDiscarded(const char* reason) const {
        const DeviceAddEnded* ended = mac->last<DeviceAddEnded>();
        REQUIRE(ended != nullptr);
        CHECK(ended->end == DeviceAddEnd::Discarded);
        CHECK(ended->discard_reason == reason);
        CHECK(mac->last<DeviceAddCompleted>() == nullptr);
        CHECK_FALSE(mac->client->isRegistered());
        CHECK(mac->client->deviceList() == nullptr);
    }
};

}  // namespace

// ---- (a) podvrzeny zapeceteny ucet ---------------------------------------------------------------

TEST_CASE("ap_control v4: relay podvrhne zapeceteny ucet - nove zarizeni nic nepodepise (account_invalid)") {
    Scenario s;
    s.pairUntilSas();
    SUBCASE("poskozene zapeceteni") {
        std::vector<uint8_t> sealed = s.seal(s.honestBox());
        sealed[sealed.size() / 2] ^= 0x01;
        s.relay.account_override = sealed;
    }
    SUBCASE("user_sig jinym klicem nez uzivatelskym klicem z kratkeho kodu") {
        AccountBox box = s.honestBox();
        box.user_private_key = s.relay.bytes("self_wrap_ephemeral_scalar");
        s.relay.account_override = s.seal(box);
    }
    SUBCASE("cizi user_id, user_sig plati pro puvodni ucet") {
        AccountBox box = s.honestBox();
        box.user_id = std::string(kOtherUserId);
        s.relay.account_override = s.seal(box);
    }
    SUBCASE("cizi user_id i s user_sig relay (zna nonce_a i dohodovy klic, nezna uzivatelsky klic)") {
        AccountBox box = s.honestBox();
        box.user_id = std::string(kOtherUserId);
        box.signed_user_id = std::string(kOtherUserId);
        box.user_private_key = s.relay.bytes("self_wrap_ephemeral_scalar");
        s.relay.account_override = s.seal(box);
    }
    REQUIRE(s.approve().ok());
    s.checkAccountRefused();
}

TEST_CASE("ap_control v4: kontrola - poctive zapeceteny ucet z testu zarizeni prijme a podepise") {
    // Protipol testu (a)-(c): stejna cesta zapeceteni bez zmeny projde (testy nepadaji z jineho duvodu).
    Scenario s;
    s.pairUntilSas();
    s.relay.account_override = s.seal(s.honestBox());
    REQUIRE(s.approve().ok());
    CHECK(sent<DeviceAddSigned>(*s.mac) == 1);
    REQUIRE(s.mac->last<DeviceAddCompleted>() != nullptr);
    CHECK(s.relay.account()->list.version == 2);
}

// ---- (b) prehrany user_sig ------------------------------------------------------------------------

TEST_CASE("ap_control v4: user_sig z jineho parovani nebo s jinymi nonce se odmitne") {
    Scenario s;
    s.pairUntilSas();
    AccountBox box = s.honestBox();
    SUBCASE("podpis pro jine pairing_id") { box.binding.pairing_id = s.relay.id16("pairing_id_2"); }
    SUBCASE("podpis s jinym nonce_b") { box.binding.nonce_b = s.nonce("nonce_b_2"); }
    SUBCASE("podpis s jinym nonce_a") {
        box.binding.nonce_a = s.nonce("nonce_a_2");
        box.payload_nonce_a = s.nonce("nonce_a_2");
    }
    SUBCASE("podpis pro jine zarizeni (klice Notebooku)") {
        box.binding.signing_key = s.relay.peer("notebook").keys->signingPublicKey();
        box.binding.key_agreement_key = s.relay.peer("notebook").keys->keyAgreementPublicKey();
    }
    s.relay.account_override = s.seal(box);
    REQUIRE(s.approve().ok());
    s.checkAccountRefused();
}

TEST_CASE("ap_control v4: nonce_a v obsahu jine nez z device_add_challenged se odmitne (podpis plati)") {
    Scenario s;
    s.pairUntilSas();
    AccountBox box = s.honestBox();
    box.payload_nonce_a = s.nonce("nonce_a_2");   // user_sig dal nad pravymi nonce
    s.relay.account_override = s.seal(box);
    REQUIRE(s.approve().ok());
    s.checkAccountRefused();
}

// ---- (c) cizi realm -------------------------------------------------------------------------------

TEST_CASE("ap_control v4: realm v zapecetenem uctu jiny nez konfigurace zarizeni se odmitne") {
    Scenario s;
    s.pairUntilSas();
    AccountBox box = s.honestBox();
    box.realm = "other";
    box.signed_realm = "other";   // user_sig pro cizi realm plati
    s.relay.account_override = s.seal(box);
    REQUIRE(s.approve().ok());
    s.checkAccountRefused();
}

// ---- (d) a (f) neplatny podpis dohodoveho klice u schvalujiciho pocitace -------------------------

TEST_CASE("ap_control v4: relay podstrci schvalujicimu neplatny ap-ka/2 - zadost zamitne a seznam nezmeni") {
    Scenario s;
    s.pairUntilSas();
    Result<crypto::P256Signature> forged = makeError(ErrorCode::Internal, "unset");
    SUBCASE("ap-ka/2 pro cizi ucet") {
        forged = secure::signKeyAgreementKeyForAccount(*s.mac->peer->keys, s.relay.text("realm"), kOtherUserId);
    }
    SUBCASE("ap-ka/2 pro cizi realm") {
        forged = secure::signKeyAgreementKeyForAccount(*s.mac->peer->keys, "other", s.relay.text("user_id"));
    }
    SUBCASE("stary podpis bez uctu (ap-ka/1)") { forged = secure::signKeyAgreementKey(*s.mac->peer->keys); }
    SUBCASE("ap-ka/2 jineho zarizeni") {
        forged = secure::signKeyAgreementKeyForAccount(*s.relay.peer("notebook").keys, s.relay.text("realm"),
                                                       s.relay.text("user_id"));
    }
    SUBCASE("nahodne bajty") {
        crypto::P256Signature random{};
        for (size_t index = 0; index < random.size(); ++index) random[index] = static_cast<uint8_t>(0x5A ^ index);
        forged = random;
    }
    REQUIRE(forged.ok());
    s.relay.signature_override = forged.value();
    REQUIRE(s.approve().ok());
    CHECK(sent<DeviceAddReject>(*s.pc) == 1);
    CHECK(sent<DeviceAddApprove>(*s.pc) == 0);
    CHECK(logged(s.pc->peer->log, "\"reason\":\"key_agreement_signature_invalid\""));
    CHECK(logged(s.pc->peer->log, "\"event\":\"device_add_signature_forged\""));
    CHECK_FALSE(logged(s.pc->peer->log, "\"event\":\"device_add_signature_received\""));
    // since 11300: the application gets one event to show a security alert
    REQUIRE(s.pc->last<PairingSignatureInvalid>() != nullptr);
    CHECK(s.pc->last<PairingSignatureInvalid>()->pairing_id == s.pc->last<DeviceAddDecided>()->pairing_id);
    CHECK(s.pc->client->deviceList()->list().version == 1);
    CHECK(s.relay.account()->list.version == 1);
    REQUIRE(s.pc->last<DeviceAddDecided>() != nullptr);
    CHECK_FALSE(s.pc->last<DeviceAddDecided>()->approved);
    REQUIRE(s.mac->last<DeviceAddEnded>() != nullptr);
    CHECK(s.mac->last<DeviceAddEnded>()->end == DeviceAddEnd::Rejected);
    // Dalsi schvaleni teze zadosti automat odmitne.
    CHECK_FALSE(s.pc->client->approveDeviceAdd(s.pairing(), s.relay.now_ms).ok());
}

TEST_CASE("ap_control v4: stary podpis ap-ka/1 i neplatny podpis maji tutez chybu (VerificationFailed)") {
    io::Json        fixture = ap_test::loadFixture("control-flows.json");
    const io::Json& device = fixture.at("world").at("devices").at("mac");
    auto            keys = ap_test::deviceKeys(device);
    const std::string realm = fixture.at("world").at("realm").get<std::string>();
    const std::string user_id = fixture.at("world").at("user_id").get<std::string>();
    const Result<crypto::P256Signature> v1 = secure::signKeyAgreementKey(*keys);
    const Result<crypto::P256Signature> v2 = secure::signKeyAgreementKeyForAccount(*keys, realm, user_id);
    REQUIRE(v1.ok());
    REQUIRE(v2.ok());
    crypto::P256Signature random{};
    for (size_t index = 0; index < random.size(); ++index) random[index] = static_cast<uint8_t>(0xA5 ^ index);
    crypto::P256Signature flipped = v2.value();
    flipped[10] ^= 0x01;
    const auto check = [&](const crypto::P256Signature& signature) {
        return secure::verifyKeyAgreementSignatureForAccount(keys->signingPublicKey(), keys->keyAgreementPublicKey(), realm,
                                                             user_id, signature);
    };
    CHECK(check(v2.value()).ok());
    const Status old_form = check(v1.value());
    const Status random_bytes = check(random);
    const Status bit_flip = check(flipped);
    CHECK(old_form.code == ErrorCode::VerificationFailed);
    CHECK(random_bytes.code == ErrorCode::VerificationFailed);
    CHECK(bit_flip.code == ErrorCode::VerificationFailed);
    CHECK(old_form.code == random_bytes.code);
    // Overeni bez uctu (ap-ka/1) uz neprojde nikdy, ani se starym podpisem.
    CHECK(secure::verifyKeyAgreementSignature(keys->signingPublicKey(), keys->keyAgreementPublicKey(), v1.value()).code ==
          ErrorCode::VerificationFailed);
}

// ---- (e) klient pod verzi 4 ------------------------------------------------------------------------
// Odpoved relay `version_incompatible` na device_add_request pod verzi 4 testuje test_server.cpp
// ("device add below version 4 is version_incompatible"); tady strana klienta.

TEST_CASE("ap_control v4: klient bez verze 4 - startDeviceAdd vrati Unsupported a nic neposle") {
    Scenario s;
    s.relay.client_versions = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox,
                               kControlProtocolVersionInviteNotices};
    Connection& mac = s.relay.open("mac", "mac");
    REQUIRE(mac.client->protocolVersion() == kControlProtocolVersionInviteNotices);
    mac.random.push(s.relay.bytes("nonce_b"));
    CHECK(mac.client->startDeviceAdd(s.relay.text("email"), s.relay.now_ms).code == ErrorCode::Unsupported);
    s.relay.pump();
    CHECK(sent<DeviceAddRequest>(mac) == 0);
    CHECK_FALSE(commandIssued(s.relay, CommandBody{StartDeviceAdd{}}));
    CHECK(mac.random.remaining() == secure::kPairingNonceSize);
}

// ---- (g) cizi seznam a vysledek bez podpisu --------------------------------------------------------

TEST_CASE("ap_control v4: nove zarizeni odmitne seznam jineho uctu (account_mismatch)") {
    Scenario s;
    s.pairUntilSas();
    s.relay.hold = true;   // pravy vysledek relay nedoruci
    REQUIRE(s.approve().ok());
    REQUIRE(sent<DeviceAddSigned>(*s.mac) == 1);
    REQUIRE(s.mac->last<DeviceAddEnded>() == nullptr);
    SUBCASE("jiny user_id") { s.deliverResult(s.listFor(s.relay.text("realm"), kOtherUserId), {}); }
    SUBCASE("jiny realm") { s.deliverResult(s.listFor("other", s.relay.text("user_id")), {}); }
    s.checkDiscarded("account_mismatch");
}

// Obrana do hloubky na B: vysledek pridani projde jen pro parovani, ve kterem B podepsalo pro ucet.
// Hlidaji to tri vrstvy se stejnym duvodem account_mismatch:
//   1. ControlClient::handleDeviceAddResult - !pairing_signed_ (device_add_result);
//   2. ControlClient::tryCompleteDeviceAdd - !pairing_signed_ (i vysledek z hello pending);
//   3. tryCompleteDeviceAdd - user_id a realm seznamu = ucet, pro ktery B podepsalo
//      (pred podpisem je pairing_account_user_id_ prazdne, takze tato vrstva zachyti totez).
// Vypnuti jedne nebo dvou vrstev se proto navenek neprojevi; testy zabiji jen vypnuti vsech tri
// (mutacni kontrola). Reset podpisu pri hello pending jineho parovani hlida samostatny test (k).
TEST_CASE("ap_control v4: schvaleny vysledek pred podpisem dohodoveho klice se zahodi (account_mismatch)") {
    Scenario s;
    s.pairUntilSas();
    // Zarizeni kod potvrdilo, ucet ale jeste nedostalo a nic nepodepsalo.
    s.deliverResult(s.relay.bytes("signed_list_2"), s.relay.bytes("wrapped_for_mac"));
    s.checkDiscarded("account_mismatch");
    CHECK(sent<DeviceAddSigned>(*s.mac) == 0);
}

// ---- (k) pending jineho parovani po podpisu -----------------------------------------------------------

TEST_CASE("ap_control v4: po podpisu parovani X relay v hello posle schvalene parovani Y - zahodi se") {
    Scenario s;
    s.pairUntilSas();
    s.relay.hold = true;
    REQUIRE(s.approve().ok());
    REQUIRE(sent<DeviceAddSigned>(*s.mac) == 1);
    Pending other;
    other.kind = PendingKind::DeviceAdd;
    other.id = s.relay.id16("pairing_id_2");
    other.state = PendingState::Approved;
    other.expires_at = s.relay.now_ms / 1000 + 300;
    other.user_public_key = hexArray<65>(s.relay.world.at("user_public_key"));
    other.device_list = s.relay.bytes("signed_list_2");   // seznam uctu s MacBookem (ap-ka/2 plati)
    other.wrapped_user_key = s.relay.bytes("wrapped_for_mac");
    s.relay.pending_override = other;
    s.relay.pending_override_device = s.mac->peer->device_id;
    REQUIRE(s.mac->client->sendHello(s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(s.mac->last<HelloCompleted>() != nullptr);
    REQUIRE(s.mac->last<HelloCompleted>()->pending.has_value());
    CHECK(s.mac->last<HelloCompleted>()->pending->id == s.relay.id16("pairing_id_2"));
    if (s.mac->last<DeviceAddEnded>() == nullptr) (void)s.mac->client->confirmPairingCode(s.relay.now_ms);
    s.relay.pump();
    s.checkDiscarded("account_mismatch");
}

// ---- (l) po podpisu vadny seznam nebo obal ------------------------------------------------------------

TEST_CASE("ap_control v4: po podpisu vadny seznam nebo obal klice se zahodi") {
    Scenario s;
    s.pairUntilSas();
    s.relay.hold = true;
    REQUIRE(s.approve().ok());
    REQUIRE(sent<DeviceAddSigned>(*s.mac) == 1);
    SUBCASE("seznam bez tohoto zarizeni (list_rejected)") {
        s.deliverResult(s.relay.bytes("signed_list_1"), s.relay.bytes("wrapped_for_mac"));
        s.checkDiscarded("list_rejected");
    }
    SUBCASE("obal pro jine zarizeni (unwrap_failed)") {
        s.deliverResult(s.relay.bytes("signed_list_2"), s.relay.bytes("wrapped_for_pc"));
        s.checkDiscarded("unwrap_failed");
    }
    SUBCASE("pocitac bez obalu (unwrap_failed)") {
        s.deliverResult(s.relay.bytes("signed_list_2"), {});
        s.checkDiscarded("unwrap_failed");
    }
    SUBCASE("obal jineho klice nez uzivatelsky klic z kratkeho kodu (user_key_mismatch)") {
        const Result<crypto::P256Signature> signature = secure::signKeyAgreementKeyForAccount(
            *s.mac->peer->keys, s.relay.text("realm"), s.relay.text("user_id"));
        REQUIRE(signature.ok());
        secure::QueuedRandomSource random;
        random.push(s.relay.bytes("notebook_wrap_ephemeral_scalar"));
        const std::vector<uint8_t> other_key = s.relay.bytes("self_wrap_ephemeral_scalar");
        const Result<std::vector<uint8_t>> wrapped = secure::wrapUserKey(
            other_key, s.relay.text("realm"), s.relay.text("user_id"), s.mac->peer->keys->signingPublicKey(),
            s.mac->peer->keys->keyAgreementPublicKey(), signature.value(), &random);
        REQUIRE(wrapped.ok());
        s.deliverResult(s.relay.bytes("signed_list_2"), wrapped.value());
        s.checkDiscarded("user_key_mismatch");
    }
}

// ---- (h), (i), (j) pravidla automatu relay ----------------------------------------------------------

TEST_CASE("ap_control v4 relay: device_add_signed pro jiny ucet nebo ap-ka/1 = invalid, dalsi pokus not_allowed") {
    Scenario s;
    s.pairUntilSas();
    // Ucet se doruci, ale zarizeni ho zahodi (nic nepodepise): automat relay pak ceka na device_add_signed.
    std::vector<uint8_t> broken = s.seal(s.honestBox());
    broken[broken.size() / 2] ^= 0x01;
    s.relay.account_override = broken;
    REQUIRE(s.approve().ok());
    REQUIRE(sent<DeviceAddSigned>(*s.mac) == 0);
    Result<crypto::P256Signature> wrong = makeError(ErrorCode::Internal, "unset");
    SUBCASE("ap-ka/2 pro jiny user_id") {
        wrong = secure::signKeyAgreementKeyForAccount(*s.mac->peer->keys, s.relay.text("realm"), kOtherUserId);
    }
    SUBCASE("ap-ka/1") { wrong = secure::signKeyAgreementKey(*s.mac->peer->keys); }
    REQUIRE(wrong.ok());
    const Id16 pairing = s.pairing();   // one copy: begin/end of the same value, not of two temporaries
    const std::vector<uint8_t> id(pairing.begin(), pairing.end());
    REQUIRE(ControlClientTestAccess::send(*s.mac->client, DeviceAddSigned{s.pairing(), wrong.value()}, id, s.relay.now_ms).ok());
    s.relay.pump();
    CHECK(failures(*s.mac, MessageType::DeviceAddSigned) == std::vector<ProtocolError>{ProtocolError::Invalid});
    CHECK(logged(s.relay.log, "\"outcome\":\"invalid\",\"pairing_id\""));
    CHECK(logged(s.relay.log, "\"step\":\"signed\""));
    CHECK_FALSE(commandIssued(s.relay, CommandBody{DeviceAddSignedCmd{}}));
    // Jeden pokus: ani platny podpis uz neprojde.
    const Result<crypto::P256Signature> right =
        secure::signKeyAgreementKeyForAccount(*s.mac->peer->keys, s.relay.text("realm"), s.relay.text("user_id"));
    REQUIRE(right.ok());
    REQUIRE(ControlClientTestAccess::send(*s.mac->client, DeviceAddSigned{s.pairing(), right.value()}, id, s.relay.now_ms).ok());
    s.relay.pump();
    CHECK(failures(*s.mac, MessageType::DeviceAddSigned) ==
          std::vector<ProtocolError>{ProtocolError::Invalid, ProtocolError::NotAllowed});
    CHECK_FALSE(commandIssued(s.relay, CommandBody{DeviceAddSignedCmd{}}));
    CHECK(sent<DeviceAddApprove>(*s.pc) == 0);
}

TEST_CASE("ap_control v4 relay: device_add_signed s vysledkem PeerOffline se znovu neprijme (jeden pokus)") {
    Scenario s;
    s.pairUntilSas();
    // Ucet se doruci, ale zarizeni ho zahodi (nic nepodepise): podpis posle test sam.
    std::vector<uint8_t> broken = s.seal(s.honestBox());
    broken[broken.size() / 2] ^= 0x01;
    s.relay.account_override = broken;
    REQUIRE(s.approve().ok());
    REQUIRE(sent<DeviceAddSigned>(*s.mac) == 0);
    s.relay.drop(*s.pc);   // schvalujici zarizeni je offline: relay vrati PeerOffline
    const Result<crypto::P256Signature> right =
        secure::signKeyAgreementKeyForAccount(*s.mac->peer->keys, s.relay.text("realm"), s.relay.text("user_id"));
    REQUIRE(right.ok());
    const Id16 pairing = s.pairing();   // one copy: begin/end of the same value, not of two temporaries
    const std::vector<uint8_t> id(pairing.begin(), pairing.end());
    REQUIRE(ControlClientTestAccess::send(*s.mac->client, DeviceAddSigned{s.pairing(), right.value()}, id, s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(failures(*s.mac, MessageType::DeviceAddSigned) == std::vector<ProtocolError>{ProtocolError::PeerOffline});
    // Server odpovida klientovi (signed_failed): druhy pokus uz neprojde.
    REQUIRE(ControlClientTestAccess::send(*s.mac->client, DeviceAddSigned{s.pairing(), right.value()}, id, s.relay.now_ms).ok());
    s.relay.pump();
    CHECK(failures(*s.mac, MessageType::DeviceAddSigned) ==
          std::vector<ProtocolError>{ProtocolError::PeerOffline, ProtocolError::NotAllowed});
}

TEST_CASE("ap_control v4 relay: device_add_signed pred dorucenim uctu = not_allowed") {
    Scenario s;
    s.pairUntilSas();
    const Result<crypto::P256Signature> right =
        secure::signKeyAgreementKeyForAccount(*s.mac->peer->keys, s.relay.text("realm"), s.relay.text("user_id"));
    REQUIRE(right.ok());
    const Id16 pairing = s.pairing();   // one copy: begin/end of the same value, not of two temporaries
    const std::vector<uint8_t> id(pairing.begin(), pairing.end());
    REQUIRE(ControlClientTestAccess::send(*s.mac->client, DeviceAddSigned{s.pairing(), right.value()}, id, s.relay.now_ms).ok());
    s.relay.pump();
    CHECK(failures(*s.mac, MessageType::DeviceAddSigned) == std::vector<ProtocolError>{ProtocolError::NotAllowed});
    CHECK_FALSE(commandIssued(s.relay, CommandBody{DeviceAddSignedCmd{}}));
    CHECK(logged(s.relay.log, "\"outcome\":\"not_allowed\""));
}

TEST_CASE("ap_control v4 relay: device_add_account jen od zarizeni, ktere zadost otevrelo a dostalo reveal, a jen jednou") {
    Scenario s;
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_2"));
    Connection& pc = relay.open("pc", "pc", relay.clientAccount(relay.bytes("signed_list_2"), relay.bytes("wrapped_for_pc")));
    Connection& mac = relay.open("mac", "mac", relay.clientAccount(relay.bytes("signed_list_2"), relay.bytes("wrapped_for_mac")));
    Connection& notebook = relay.open("notebook", "notebook");
    notebook.random.push(relay.bytes("nonce_b"));
    REQUIRE(notebook.client->startDeviceAdd(relay.text("email"), relay.now_ms).ok());
    relay.pump();
    REQUIRE(notebook.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
    relay.pump();
    REQUIRE(pc.last<DeviceAddRequested>() != nullptr);
    const Id16                 pairing_id = s.pairing();
    const std::vector<uint8_t> id(pairing_id.begin(), pairing_id.end());
    const std::vector<uint8_t> sealed(200, 0x42);   // obsah relay neoveruje; jde o pravidla automatu
    const auto account_failures = [&](Connection& connection) {
        return failures(connection, MessageType::DeviceAddAccount);
    };

    SUBCASE("pred otevrenim zadosti") {
        REQUIRE(ControlClientTestAccess::send(*pc.client, DeviceAddAccount{pairing_id, sealed}, id, relay.now_ms).ok());
        relay.pump();
        CHECK(account_failures(pc) == std::vector<ProtocolError>{ProtocolError::NotAllowed});
    }
    SUBCASE("otevreno, ale bez reveal") {
        notebook.hold_to_device = true;   // nonce_a se nedoruci, reveal neprijde
        pc.random.push(relay.bytes("nonce_a"));
        REQUIRE(pc.client->claimDeviceAdd(pairing_id, relay.now_ms).ok());
        relay.pump();
        REQUIRE(pc.last<PairingSasReady>() == nullptr);
        REQUIRE(ControlClientTestAccess::send(*pc.client, DeviceAddAccount{pairing_id, sealed}, id, relay.now_ms).ok());
        relay.pump();
        CHECK(account_failures(pc) == std::vector<ProtocolError>{ProtocolError::NotAllowed});
    }
    SUBCASE("jiny pocitac nez ten, ktery zadost otevrel") {
        pc.random.push(relay.bytes("nonce_a"));
        REQUIRE(pc.client->claimDeviceAdd(pairing_id, relay.now_ms).ok());
        relay.pump();
        REQUIRE(pc.last<PairingSasReady>() != nullptr);
        REQUIRE(ControlClientTestAccess::send(*mac.client, DeviceAddAccount{pairing_id, sealed}, id, relay.now_ms).ok());
        relay.pump();
        CHECK(account_failures(mac) == std::vector<ProtocolError>{ProtocolError::NotAllowed});
    }
    SUBCASE("druhy device_add_account") {
        pc.random.push(relay.bytes("nonce_a"));
        REQUIRE(pc.client->claimDeviceAdd(pairing_id, relay.now_ms).ok());
        relay.pump();
        REQUIRE(pc.client->confirmPairingSas(pairing_id, relay.now_ms).ok());
        notebook.hold_to_device = true;   // ucet se novemu zarizeni nedoruci, podpis neprijde
        pc.random.push(relay.bytes("account_seal_ephemeral_scalar"));
        REQUIRE(pc.client->approveDeviceAdd(pairing_id, relay.now_ms).ok());
        relay.pump();
        REQUIRE(sent<DeviceAddAccount>(pc) == 1);
        CHECK(account_failures(pc).empty());
        REQUIRE(ControlClientTestAccess::send(*pc.client, DeviceAddAccount{pairing_id, sealed}, id, relay.now_ms).ok());
        relay.pump();
        CHECK(account_failures(pc) == std::vector<ProtocolError>{ProtocolError::NotAllowed});
    }
    CHECK(logged(relay.log, "\"outcome\":\"not_allowed\""));
    CHECK(logged(relay.log, "\"step\":\"account\""));
}

// ---- #557: schvaleni nejde mistne podepsat ani odeslat -------------------------------------------

TEST_CASE("ap_control v4: mistni selhani schvaleni po podpisu B hlasi unavailable a schvaleni jde zopakovat") {
    Scenario s;
    s.pairUntilSas();
    // Testovaci zdroj nahody bez hodnoty pro obaleni uzivatelskeho klice: wrapUserKey selze.
    s.pc->random.push(s.relay.bytes("account_seal_ephemeral_scalar"));
    REQUIRE(s.pc->client->approveDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    const OperationFailed* failed = s.pc->last<OperationFailed>();
    REQUIRE(failed != nullptr);
    CHECK(failed->operation == MessageType::DeviceAddApprove);
    CHECK(failed->error.code == ProtocolError::Unavailable);
    CHECK(sent<DeviceAddApprove>(*s.pc) == 0);
    CHECK(s.pc->last<DeviceAddDecided>() == nullptr);
    // Schvaleni zustava: druhy pokus s nahodou projde.
    s.pc->random.push(s.relay.bytes("wrap_ephemeral_scalar"));
    REQUIRE(s.pc->client->approveDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    CHECK(sent<DeviceAddApprove>(*s.pc) == 1);
    REQUIRE(s.pc->last<DeviceAddDecided>() != nullptr);
    CHECK(s.pc->last<PairingSignatureInvalid>() == nullptr);   // valid signature: no alert event
    CHECK(s.pc->last<DeviceAddDecided>()->approved);
}
