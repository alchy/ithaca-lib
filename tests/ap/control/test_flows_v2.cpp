// @component ap_control-tests
// @purpose   Test toku verze 2: parovani se zavazkem (QR, kratky kod, neshoda zavazku, jedine otevreni), offline schranka a push, a vyjednani verze s protejskem verze 1.
// @depends   ap_secure
#include <doctest.h>

#include "control_client_test_access.h"
#include "control_test_relay.h"

#include <ithaca/ap/secure/pairing.h>
#include <ithaca/ap/secure/signatures.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

using namespace control_test;

namespace {

// Je text v nekterem zaznamu logu (jmeno udalosti, hodnota pole)?
bool logged(const ap_test::EventLog& log, std::string_view needle) {
    for (const ap_test::LoggedEvent& event : log.events) {
        if (event.message.find(needle) != std::string::npos) return true;
    }
    return false;
}

secure::PairingNonce nonceOf(uint8_t seed) {
    secure::PairingNonce nonce{};
    for (size_t index = 0; index < nonce.size(); ++index) nonce[index] = static_cast<uint8_t>(seed + index);
    return nonce;
}


// Zadost, jak ji relay dorucil schvalovateli (klice noveho zarizeni a zavazek k nonce_b). Verze 4
// podpis dohodoveho klice nenese; `legacy_signature` = zadost starsiho relay s podpisem bez uctu (ap-ka/1).
DeviceAddPending pendingOf(const Connection& device, const Id16& pairing_id, uint64_t now_s,
                           std::optional<secure::PairingNonce> nonce_b, bool legacy_signature = false) {
    DeviceAddPending pending;
    pending.pairing_id = pairing_id;
    pending.device_name = device.peer->info.device_name;
    pending.device_class = device.peer->info.device_class;
    pending.signing_key = device.peer->keys->signingPublicKey();
    pending.key_agreement_key = device.peer->keys->keyAgreementPublicKey();
    if (legacy_signature) {
        const Result<crypto::P256Signature> signature = secure::signKeyAgreementKey(*device.peer->keys);
        REQUIRE(signature.ok());
        pending.key_agreement_signature = signature.value();
    }
    pending.requested_at = now_s;
    pending.expires_at = now_s + 300;
    pending.client_address = device.peer->address;
    if (nonce_b.has_value()) {
        const Result<secure::PairingCommit> commit =
            secure::pairingCommit(pending.signing_key, pending.key_agreement_key, *nonce_b);
        REQUIRE(commit.ok());
        pending.commit = commit.value();
    }
    return pending;
}

// nonce_a vsech `device_add_challenge`, ktere klient odeslal (v poradi).
std::vector<secure::PairingNonce> sentChallenges(const Connection& connection) {
    std::vector<secure::PairingNonce> nonces;
    for (const WireMessage& wire : connection.wire) {
        if (!wire.outgoing) continue;
        const DecodedMessage message = decodeMessage(wire.plaintext);
        if (message.failure != DecodeFailure::None || message.kind != MessageKind::Request) continue;
        if (const auto* challenge = std::get_if<DeviceAddChallenge>(&message.request.body)) nonces.push_back(challenge->nonce_a);
    }
    return nonces;
}

bool allZero(const secure::PairingNonce& nonce) {
    for (const uint8_t byte : nonce) {
        if (byte != 0) return false;
    }
    return true;
}

struct Scenario {
    io::Json  fixture = ap_test::loadFixture("control-flows.json");
    TestRelay relay{fixture};

    // Verze 4 = parovani se zavazkem a uctem az po SAS (pridani zarizeni jinak nejde); false = jen verze 1.
    explicit Scenario(bool version4_client = true, bool version4_server = true) {
        if (version4_client) relay.client_versions = allVersions();
        if (version4_server) relay.server_versions = allVersions();
    }
    static std::vector<uint16_t> allVersions() {
        return {kControlProtocolVersion, kControlProtocolVersionPairingMailbox, kControlProtocolVersionInviteNotices,
                kControlProtocolVersionAccountBinding};
    }

    Id16 pairing() const { return relay.id16("pairing_id"); }

    Connection& openRegistered(const std::string& name, const char* list, const char* wrapped) {
        Connection& connection = relay.open(name, name, relay.clientAccount(relay.bytes(list), relay.bytes(wrapped)));
        REQUIRE(connection.client->isRegistered());
        return connection;
    }

    // Nove zarizeni: zadost se zavazkem (verze 4) a kod z telefonu.
    Connection& startDeviceAdd(const std::string& name, uint8_t nonce_seed = 0xB0) {
        Connection& device = relay.open(name, name);
        device.random.push(ByteView(nonceOf(nonce_seed)));
        REQUIRE(device.client->startDeviceAdd(relay.text("email"), relay.now_ms).ok());
        relay.pump();
        REQUIRE(device.last<DeviceAddCreated>() != nullptr);
        REQUIRE(device.client->confirmDeviceAdd(relay.text("device_add_totp"), relay.now_ms).ok());
        relay.pump();
        REQUIRE(device.last<DeviceAddCodeReady>() != nullptr);
        return device;
    }
};

}  // namespace

TEST_CASE("ap_control v2: parovani se zavazkem - QR, kratky kod na obou stranach, schvaleni") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    s.relay.at(500);
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    CHECK(pc.client->protocolVersion() == kControlProtocolVersionAccountBinding);
    s.relay.at(540);
    Connection& mac = s.startDeviceAdd("mac");

    const DeviceAddCodeReady* ready = mac.last<DeviceAddCodeReady>();
    REQUIRE(ready->pairing_qr.size() == secure::kPairingQrTextSize);
    const DeviceAddRequested* requested = pc.last<DeviceAddRequested>();
    REQUIRE(requested != nullptr);
    CHECK(requested->commitment);
    CHECK(requested->pairing_sas.empty());

    // Pred otevrenim nejde ani schvalit, ani potvrdit kod na novem zarizeni.
    CHECK(pc.client->approveDeviceAdd(s.pairing(), s.relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(mac.client->confirmPairingCode(s.relay.now_ms).code == ErrorCode::InvalidArgument);

    // Hlavni cesta: schvalujici zarizeni naskenuje QR noveho zarizeni.
    CHECK(pc.client->verifyPairingQr(s.pairing(), ready->pairing_qr, s.relay.now_ms).ok());

    pc.random.push(ByteView(nonceOf(0xA0)));
    REQUIRE(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    CHECK(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).code == ErrorCode::InvalidArgument);   // jen jednou
    s.relay.pump();

    const PairingSasReady* sas_new = mac.last<PairingSasReady>();
    const PairingSasReady* sas_approver = pc.last<PairingSasReady>();
    REQUIRE(sas_new != nullptr);
    REQUIRE(sas_approver != nullptr);
    CHECK_FALSE(sas_new->approver);
    CHECK(sas_approver->approver);
    CHECK(sas_new->pairing_sas == sas_approver->pairing_sas);
    const Result<std::string> expected =
        secure::pairingSas(s.pairing(), mac.peer->keys->signingPublicKey(), mac.peer->keys->keyAgreementPublicKey(),
                           hexArray<65>(s.relay.world.at("user_public_key")), nonceOf(0xA0), nonceOf(0xB0));
    REQUIRE(expected.ok());
    CHECK(sas_new->pairing_sas == expected.value());

    s.relay.at(560);
    REQUIRE(mac.client->confirmPairingCode(s.relay.now_ms).ok());
    s.relay.at(600);
    pc.random.push(s.relay.bytes("account_seal_ephemeral_scalar"));   // verze 4: zapeceteni uctu
    pc.random.push(s.relay.bytes("wrap_ephemeral_scalar"));
    REQUIRE(pc.client->approveDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(mac.last<DeviceAddCompleted>() != nullptr);
    CHECK(mac.client->isRegistered());
    CHECK(mac.random.remaining() == 0);
    CHECK(pc.random.remaining() == 0);
}

TEST_CASE("ap_control v2: relay podstrci nonce - neshoda zavazku zadost zamitne") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    s.relay.at(500);
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    s.relay.reveal_override = nonceOf(0x55);
    pc.random.push(ByteView(nonceOf(0xA0)));
    REQUIRE(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    const PairingCommitMismatch* mismatch = pc.last<PairingCommitMismatch>();
    REQUIRE(mismatch != nullptr);
    CHECK(mismatch->new_device_id == mac.peer->device_id);
    CHECK(pc.last<PairingSasReady>() == nullptr);
    REQUIRE(pc.last<DeviceAddDecided>() != nullptr);
    CHECK_FALSE(pc.last<DeviceAddDecided>()->approved);
    REQUIRE(mac.last<DeviceAddEnded>() != nullptr);
    CHECK(mac.last<DeviceAddEnded>()->end == DeviceAddEnd::Rejected);
    CHECK(logged(pc.peer->log, "pairing_commit_mismatch"));
}

TEST_CASE("ap_control v2: QR jineho zarizeni neprojde a schvaleni se pak odmitne") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    // QR, ktery by ukazalo podvrzene zarizeni (jine klice, stejny pairing_id).
    const Result<std::string> forged =
        secure::pairingQrText(s.pairing(), pc.peer->keys->signingPublicKey(), pc.peer->keys->keyAgreementPublicKey(),
                              hexArray<65>(s.relay.world.at("user_public_key")), secure::PairingCommit{});
    REQUIRE(forged.ok());
    CHECK(pc.client->verifyPairingQr(s.pairing(), forged.value(), s.relay.now_ms).code == ErrorCode::VerificationFailed);
    CHECK(pc.client->verifyPairingQr(s.pairing(), "NOT-A-PAIRING-QR", s.relay.now_ms).code == ErrorCode::Format);
    CHECK(pc.client->verifyPairingQr(s.pairing(), "AP-PAIR:9:00", s.relay.now_ms).code == ErrorCode::Unsupported);
    pc.random.push(ByteView(nonceOf(0xA0)));
    REQUIRE(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(pc.last<PairingSasReady>() != nullptr);
    CHECK(pc.client->approveDeviceAdd(s.pairing(), s.relay.now_ms).code == ErrorCode::InvalidArgument);
    (void)mac;
}

TEST_CASE("ap_control v2: zadost otevre jen jedno zarizeni, druhe dostane device_add_claimed") {
    Scenario s;
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_2"));
    relay.at(86000);
    Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
    Connection& notebook = s.startDeviceAdd("notebook");
    REQUIRE(mac.last<DeviceAddRequested>() != nullptr);
    pc.random.push(ByteView(nonceOf(0xA0)));
    REQUIRE(pc.client->claimDeviceAdd(s.pairing(), relay.now_ms).ok());
    relay.pump();
    const DeviceAddClaimedElsewhere* claimed = mac.last<DeviceAddClaimedElsewhere>();
    REQUIRE(claimed != nullptr);
    CHECK(claimed->claimed_by_device_id == pc.peer->device_id);
    // mac uz zadost neotevre ani nerozhodne (lokalne i na strane relay).
    mac.random.push(ByteView(nonceOf(0xC0)));
    CHECK(mac.client->claimDeviceAdd(s.pairing(), relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(mac.client->approveDeviceAdd(s.pairing(), relay.now_ms).code == ErrorCode::InvalidArgument);
    // Nove zarizeni dostalo nonce_a jen jednou; druhe device_add_challenged relay neposle.
    CHECK_FALSE(notebook.server->notify(DeviceAddChallenged{s.pairing(), nonceOf(0x11)}).ok());
    CHECK(notebook.count<PairingSasReady>() == 1);
}

TEST_CASE("ap_control v2: protejsek verze 1 - bez zavazku, bez schranky, zadost se zavazkem se mu nedoruci") {
    SUBCASE("relay umi jen verzi 1: pridani zarizeni automat odmitne bez zpravy (Unsupported)") {
        Scenario s(true, false);
        s.relay.addAccount(s.relay.bytes("signed_list_1"));
        Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
        CHECK(pc.client->protocolVersion() == kControlProtocolVersion);
        CHECK(pc.client->registerPush(PushPlatform::Fcm, "token-1", s.relay.now_ms).code == ErrorCode::Unsupported);
        CHECK(pc.client->fetchMailbox(10, s.relay.now_ms).code == ErrorCode::Unsupported);
        Connection& mac = s.relay.open("mac", "mac");
        mac.random.push(ByteView(nonceOf(0xB0)));
        CHECK(mac.client->startDeviceAdd(s.relay.text("email"), s.relay.now_ms).code == ErrorCode::Unsupported);
        s.relay.pump();
        CHECK(mac.random.remaining() == secure::kPairingNonceSize);   // nonce_b se nelosovalo
        CHECK(std::find(s.relay.commands.begin(), s.relay.commands.end(), commandName(CommandBody{StartDeviceAdd{}})) ==
              s.relay.commands.end());
        CHECK(pc.last<DeviceAddRequested>() == nullptr);
    }
    SUBCASE("schvalujici pocitac verze 1 zadost verze 4 nedostane") {
        Scenario s(true, true);
        s.relay.addAccount(s.relay.bytes("signed_list_1"));
        s.relay.client_versions = {kControlProtocolVersion};
        Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
        s.relay.client_versions = Scenario::allVersions();
        (void)s.startDeviceAdd("mac");
        CHECK(pc.last<DeviceAddRequested>() == nullptr);
        CHECK(s.relay.pending_delivered == 0);
    }
}

TEST_CASE("ap_control v2: offline schranka - put, push_wake, mailbox_available, fetch, ack, mailbox_full") {
    Scenario s;
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_2"));
    Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
    REQUIRE(mac.client->registerPush(PushPlatform::Apns, "apns-token-0123", relay.now_ms).ok());
    relay.pump();
    REQUIRE(mac.last<PushRegistered>() != nullptr);
    CHECK(mac.last<PushRegistered>()->platform == PushPlatform::Apns);
    CHECK_FALSE(logged(mac.peer->log, "apns-token-0123"));
    CHECK_FALSE(logged(relay.log, "apns-token-0123"));

    // Cil je offline: relay ulozi a vzbudi ho pres push.
    relay.drop(mac);
    const std::vector<uint8_t> box(100, 0x42);
    REQUIRE(pc.client->putMailbox(mac.peer->device_id, box, 3600, relay.now_ms).ok());
    relay.pump();
    const MailboxStored* stored = pc.last<MailboxStored>();
    REQUIRE(stored != nullptr);
    CHECK(stored->target_device_id == mac.peer->device_id);
    CHECK(relay.push_wakes == 1);
    CHECK(logged(relay.log, "mailbox_put"));

    // Cil je online: dostane mailbox_available, stahne a potvrdi.
    Connection& mac2 = relay.open("mac2", "mac", relay.clientAccount(relay.bytes("signed_list_2"), relay.bytes("wrapped_for_mac")));
    REQUIRE(pc.client->putMailbox(mac.peer->device_id, box, 3600, relay.now_ms).ok());
    relay.pump();
    REQUIRE(mac2.last<MailboxAvailableReceived>() != nullptr);
    CHECK(mac2.last<MailboxAvailableReceived>()->pending_items == 2);
    REQUIRE(mac2.client->fetchMailbox(1, relay.now_ms).ok());
    relay.pump();
    const MailboxFetched* fetched = mac2.last<MailboxFetched>();
    REQUIRE(fetched != nullptr);
    REQUIRE(fetched->items.size() == 1);
    CHECK(fetched->more);
    CHECK(fetched->items[0].from_device_id == pc.peer->device_id);
    CHECK(fetched->items[0].box == box);
    REQUIRE(mac2.client->ackMailbox({fetched->items[0].item_id}, relay.now_ms).ok());
    relay.pump();
    REQUIRE(mac2.last<MailboxAcked>() != nullptr);
    CHECK(relay.mailboxes[mac.peer->device_id].size() == 1);

    // Plna schranka cile: OperationFailed s mailbox_full.
    relay.mailbox_max_items = 1;
    REQUIRE(pc.client->putMailbox(mac.peer->device_id, box, 3600, relay.now_ms).ok());
    relay.pump();
    const OperationFailed* failed = pc.last<OperationFailed>();
    REQUIRE(failed != nullptr);
    CHECK(failed->operation == MessageType::MailboxPut);
    CHECK(failed->error.code == ProtocolError::MailboxFull);
    CHECK(logged(pc.peer->log, "mailbox_failed"));

    // Parametry mimo schema odmitne automat sam.
    CHECK(pc.client->putMailbox(pc.peer->device_id, box, 3600, relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(pc.client->putMailbox(mac.peer->device_id, {}, 3600, relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(pc.client->putMailbox(mac.peer->device_id, box, 0, relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(pc.client->fetchMailbox(65, relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(pc.client->ackMailbox({}, relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(pc.client->registerPush(PushPlatform::Fcm, "", relay.now_ms).code == ErrorCode::InvalidArgument);

    REQUIRE(mac2.client->unregisterPush(relay.now_ms).ok());
    relay.pump();
    CHECK(mac2.last<PushUnregistered>() != nullptr);
    CHECK(relay.push_tokens.count(mac.peer->device_id) == 0);
}

TEST_CASE("ap_control v2: mailbox_fetch - polozky, ktere se nevejdou do zpravy, zustanou na pristi fetch") {
    Scenario s;
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_2"));
    Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
    const std::vector<uint8_t> big(kMailboxBoxMaxBytes, 0x17);
    for (int index = 0; index < 3; ++index) REQUIRE(pc.client->putMailbox(mac.peer->device_id, big, 60, relay.now_ms).ok());
    relay.pump();
    REQUIRE(pc.count<MailboxStored>() == 3);
    REQUIRE(mac.client->fetchMailbox(64, relay.now_ms).ok());
    relay.pump();
    const MailboxFetched* fetched = mac.last<MailboxFetched>();
    REQUIRE(fetched != nullptr);
    CHECK(fetched->items.size() == 1);   // dva plne boxy (2 x 32 KiB) se do 65 519 B nevejdou
    CHECK(fetched->more);
}

TEST_CASE("ap_control v2: po vypadku spojeni nove zarizeni zadost se zavazkem zahodi (commitment_lost)") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    s.relay.drop(mac);
    Connection& again = s.relay.open("mac_again", "mac");
    const DeviceAddEnded* ended = again.last<DeviceAddEnded>();
    REQUIRE(ended != nullptr);
    CHECK(ended->end == DeviceAddEnd::Discarded);
    CHECK(ended->discard_reason == "commitment_lost");
    CHECK(again.client->confirmPairingCode(s.relay.now_ms).code == ErrorCode::InvalidArgument);
    (void)pc;
}

// Index posledni udalosti daneho typu ve fronte spojeni (events.size() = zadna).
template <typename Event>
size_t lastIndex(const Connection& connection) {
    for (size_t index = connection.events.size(); index > 0; --index) {
        if (std::holds_alternative<Event>(connection.events[index - 1])) return index - 1;
    }
    return connection.events.size();
}

TEST_CASE("ap_control v2: konec spojeni ukonci rozpracovane pridani hned (link_closed) pred ConnectionClosed") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");   // ceka na porovnani kodu (WaitingApproval po kodu)
    const Id16 pairing_id = mac.last<DeviceAddCreated>()->pairing_id;
    s.relay.drop(mac);
    REQUIRE(mac.count<DeviceAddEnded>() == 1);
    const DeviceAddEnded* ended = mac.last<DeviceAddEnded>();
    CHECK(ended->end == DeviceAddEnd::Discarded);
    CHECK(ended->discard_reason == "link_closed");
    CHECK(ended->pairing_id == pairing_id);
    CHECK(lastIndex<DeviceAddEnded>(mac) < lastIndex<ConnectionClosed>(mac));
    CHECK(logged(mac.peer->log, "link_closed"));
    // Druhy konec transportu uz nic nevyda (automat je zavreny).
    mac.client->transportClosed(CloseReason::Network);
    CHECK(mac.count<DeviceAddEnded>() == 1);
    (void)pc;
}

TEST_CASE("ap_control v1: zadost obnovena z hello.pending pri konci spojeni nekonci (bez zavazku pokracuje)") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    const Id16 pairing_id = mac.last<DeviceAddCreated>()->pairing_id;
    s.relay.drop(mac);
    // Totez zarizeni se vrati s protokolem jen verze 1: relay zadost hlasi v `hello.pending`, automat
    // verze 1 ji prevezme (zavazek ve verzi 1 neni) a konec spojeni ji neukonci.
    s.relay.client_versions = {kControlProtocolVersion};
    Connection& again = s.relay.open("mac-2", "mac");
    const HelloCompleted* hello = again.last<HelloCompleted>();
    REQUIRE(hello != nullptr);
    REQUIRE(hello->pending.has_value());
    CHECK(hello->pending->id == pairing_id);
    CHECK(again.last<DeviceAddEnded>() == nullptr);
    s.relay.drop(again);
    CHECK(again.last<DeviceAddEnded>() == nullptr);   // udalosti spojeni `again` (log zarizeni sdili obe spojeni)
    (void)pc;
}

TEST_CASE("ap_control v2: schvaleny vysledek pred potvrzenim kodu = result_unexpected, ne zruseni uzivatelem") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& mac = s.relay.open("mac", "mac");
    mac.random.push(ByteView(nonceOf(0xB0)));
    REQUIRE(mac.client->startDeviceAdd(s.relay.text("email"), s.relay.now_ms).ok());
    s.relay.pump();
    const DeviceAddCreated* created = mac.last<DeviceAddCreated>();
    REQUIRE(created != nullptr);
    REQUIRE(mac.server->notify(DeviceAddResult{created->pairing_id, DeviceAddOutcome::Approved, s.relay.bytes("signed_list_1"), s.relay.bytes("wrapped_for_pc")}).ok());
    s.relay.pump();
    const DeviceAddEnded* ended = mac.last<DeviceAddEnded>();
    REQUIRE(ended != nullptr);
    CHECK(ended->end == DeviceAddEnd::Discarded);
    CHECK(ended->discard_reason == "result_unexpected");
}

TEST_CASE("ap_control v2: konec spojeni pred odpovedi relay na device_add_request ukonci zadost (pairing_id nuly)") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& mac = s.relay.open("mac", "mac");
    mac.random.push(ByteView(nonceOf(0xB0)));
    REQUIRE(mac.client->startDeviceAdd(s.relay.text("email"), s.relay.now_ms).ok());
    s.relay.drop(mac);   // zadost odesla, odpoved relay neprisla
    CHECK(mac.last<DeviceAddCreated>() == nullptr);
    const DeviceAddEnded* ended = mac.last<DeviceAddEnded>();
    REQUIRE(ended != nullptr);
    CHECK(ended->discard_reason == "link_closed");
    CHECK(ended->pairing_id == Id16{});
    CHECK(lastIndex<DeviceAddEnded>(mac) < lastIndex<ConnectionClosed>(mac));
}

TEST_CASE("ap_control v2: odpoved na zahozenou starsi device_add_request se ignoruje (stale_request)") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");   // schvalujici pocitac online
    (void)pc;
    Connection& mac = s.relay.open("mac", "mac");
    mac.random.push(ByteView(nonceOf(0xB0)));
    REQUIRE(mac.client->startDeviceAdd(s.relay.text("email"), s.relay.now_ms).ok());
    REQUIRE(mac.client->discardDeviceAdd(s.relay.now_ms).ok());   // pred odpovedi relay
    mac.random.push(ByteView(nonceOf(0xB1)));
    REQUIRE(mac.client->startDeviceAdd(s.relay.text("email"), s.relay.now_ms).ok());
    s.relay.pump();   // relay odpovi na obe zadosti v poradi odeslani
    REQUIRE(mac.count<DeviceAddCreated>() == 1);
    CHECK(mac.last<DeviceAddCreated>()->pairing_id == s.relay.id16("pairing_id_2"));
    CHECK(logged(mac.peer->log, "stale_request"));
    // Kod z telefonu jde k nove zadosti.
    REQUIRE(mac.client->confirmDeviceAdd(s.relay.text("device_add_totp"), s.relay.now_ms).ok());
    s.relay.pump();
    const DeviceAddCodeReady* ready = mac.last<DeviceAddCodeReady>();
    REQUIRE(ready != nullptr);
    CHECK(ready->pairing_id == s.relay.id16("pairing_id_2"));
}

TEST_CASE("ap_control v2: schvalena zadost se zavazkem se po vypadku B nedokonci (commitment_lost)") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    s.relay.drop(mac);
    // A schvalil, B vysledek nedostalo: relay hlasi v hello stav approved s klicem.
    s.relay.setPairingState(mac.peer->device_id, PendingState::Approved, s.relay.bytes("signed_list_2"),
                            s.relay.bytes("wrapped_for_mac"));
    Connection& again = s.relay.open("mac_again", "mac");
    const DeviceAddEnded* ended = again.last<DeviceAddEnded>();
    REQUIRE(ended != nullptr);
    CHECK(ended->discard_reason == "commitment_lost");
    CHECK(again.count<DeviceAddCompleted>() == 0);   // bez potvrzeneho SAS se vysledek neprijme
    (void)pc;
}

// ---- Revize bezpecnosti parovani v2 (gate 0: GD1, GD2) -------------------------------------------

TEST_CASE("ap_control v2 GD1-1: druhe device_add_pending se stejnym pairing_id nesmaze neshodu QR") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    const Result<std::string> forged =
        secure::pairingQrText(s.pairing(), pc.peer->keys->signingPublicKey(), pc.peer->keys->keyAgreementPublicKey(),
                              hexArray<65>(s.relay.world.at("user_public_key")), secure::PairingCommit{});
    REQUIRE(forged.ok());
    REQUIRE(pc.client->verifyPairingQr(s.pairing(), forged.value(), s.relay.now_ms).code == ErrorCode::VerificationFailed);

    // Relay posle tutez zadost znovu: zaznam (a neshoda QR) zustane, aplikace nic noveho nedostane.
    REQUIRE(pc.server->notify(pendingOf(mac, s.pairing(), s.relay.now_ms / 1000, nonceOf(0xB0))).ok());
    s.relay.pump();
    CHECK(pc.count<DeviceAddRequested>() == 1);
    CHECK(logged(pc.peer->log, "\"event\":\"device_add_pending_ignored\""));
    CHECK(logged(pc.peer->log, "\"reason\":\"duplicate\""));

    pc.random.push(ByteView(nonceOf(0xA0)));
    REQUIRE(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(pc.last<PairingSasReady>() != nullptr);
    CHECK(pc.client->confirmPairingSas(s.pairing(), s.relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(pc.client->approveDeviceAdd(s.pairing(), s.relay.now_ms).code == ErrorCode::InvalidArgument);
}

TEST_CASE("ap_control v2 GD1-1: zadost se stejnym pairing_id a jinymi klici se zamitne a vyda varovani") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_2"));
    Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
    Connection& notebook = s.startDeviceAdd("notebook");
    REQUIRE(pc.count<DeviceAddRequested>() == 1);
    // Podvrh: stejne pairing_id, klice jineho zarizeni (mac) a jeho zavazek.
    REQUIRE(pc.server->notify(pendingOf(mac, s.pairing(), s.relay.now_ms / 1000, nonceOf(0x66))).ok());
    s.relay.pump();
    const PairingCommitMismatch* alert = pc.last<PairingCommitMismatch>();
    REQUIRE(alert != nullptr);
    CHECK(alert->new_device_id == notebook.peer->device_id);   // puvodni klice zustaly
    CHECK(pc.count<DeviceAddRequested>() == 1);
    CHECK(logged(pc.peer->log, "\"reason\":\"pending_conflict\""));
    REQUIRE(pc.last<DeviceAddDecided>() != nullptr);
    CHECK_FALSE(pc.last<DeviceAddDecided>()->approved);
    CHECK(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).code == ErrorCode::InvalidArgument);
    CHECK(pc.client->approveDeviceAdd(s.pairing(), s.relay.now_ms).code == ErrorCode::InvalidArgument);
    REQUIRE(notebook.last<DeviceAddEnded>() != nullptr);
    CHECK(notebook.last<DeviceAddEnded>()->end == DeviceAddEnd::Rejected);
}

TEST_CASE("ap_control v2 GD1-1: po skonceni zadosti relay stejne pairing_id znovu neotevre") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    REQUIRE(pc.client->rejectDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(pc.last<DeviceAddDecided>() != nullptr);
    // Relay po rozhodnuti doruci tutez zadost znovu (novy pokus o kod): ignoruje se.
    REQUIRE(pc.server->notify(pendingOf(mac, s.pairing(), s.relay.now_ms / 1000, nonceOf(0xB0))).ok());
    s.relay.pump();
    CHECK(pc.count<DeviceAddRequested>() == 1);
    CHECK(logged(pc.peer->log, "\"reason\":\"finished\""));
    pc.random.push(ByteView(nonceOf(0xA0)));
    CHECK(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).code == ErrorCode::InvalidArgument);
}

TEST_CASE("ap_control v2 GD1-2: po chybe challenge jde claim znovu, ale se stejnym nonce_a") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    CommandResult refused;
    refused.status = CommandStatus::PeerOffline;
    s.relay.override_next[commandName(CommandBody{DeviceAddChallengeCmd{}})] = refused;
    pc.random.push(ByteView(nonceOf(0xA0)));
    pc.random.push(ByteView(nonceOf(0xA7)));   // druhe losovani by vzalo toto
    REQUIRE(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(pc.last<OperationFailed>() != nullptr);
    CHECK(pc.last<OperationFailed>()->operation == MessageType::DeviceAddChallenge);
    CHECK(logged(pc.peer->log, "\"event\":\"device_add_failed\""));       // GD2-5: krok challenge, ne approve
    CHECK(logged(pc.peer->log, "\"step\":\"challenge\""));
    REQUIRE(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    const std::vector<secure::PairingNonce> nonces = sentChallenges(pc);
    REQUIRE(nonces.size() == 2);
    CHECK(nonces[0] == nonceOf(0xA0));
    CHECK(nonces[1] == nonceOf(0xA0));
    CHECK(pc.random.remaining() == secure::kPairingNonceSize);
    REQUIRE(mac.last<PairingSasReady>() != nullptr);
    REQUIRE(pc.last<PairingSasReady>() != nullptr);
    CHECK(mac.last<PairingSasReady>()->pairing_sas == pc.last<PairingSasReady>()->pairing_sas);
}

TEST_CASE("ap_control v2 GD1-3: relay vnuti verzi bez zavazku - zadost bez commit se zamitne") {
    SUBCASE("spojeni verze 2, zadost bez commit") {
        Scenario s;
        s.relay.addAccount(s.relay.bytes("signed_list_2"));
        Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
        Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
        const Id16 forged_id = s.relay.id16("pairing_id");
        REQUIRE(pc.server->notify(pendingOf(mac, forged_id, s.relay.now_ms / 1000, std::nullopt)).ok());
        s.relay.pump();
        CHECK(pc.count<DeviceAddRequested>() == 0);
        bool incompatible = false;
        for (const ClientEvent& event : pc.events) {
            if (const auto* failed = std::get_if<OperationFailed>(&event)) {
                incompatible = incompatible || (failed->operation == MessageType::DeviceAddPending &&
                                                failed->error.code == ProtocolError::VersionIncompatible);
            }
        }
        CHECK(incompatible);
        CHECK(logged(pc.peer->log, "\"reason\":\"commitment_missing\""));
        CHECK(pc.client->approveDeviceAdd(forged_id, s.relay.now_ms).code == ErrorCode::InvalidArgument);
    }
    SUBCASE("GD2-1: require_pairing_commitment odmitne zadost bez zavazku i na spojeni verze 1") {
        Scenario s(false, false);
        s.relay.require_pairing_commitment = true;
        s.relay.addAccount(s.relay.bytes("signed_list_2"));
        Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
        Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
        REQUIRE(pc.client->protocolVersion() == kControlProtocolVersion);
        // Relay verze 1 doruci zadost postaru: bez zavazku, s podpisem bez uctu.
        REQUIRE(pc.server->notify(pendingOf(mac, s.pairing(), s.relay.now_ms / 1000, std::nullopt, true)).ok());
        s.relay.pump();
        CHECK(pc.count<DeviceAddRequested>() == 0);
        bool incompatible = false;
        for (const ClientEvent& event : pc.events) {
            if (const auto* failed = std::get_if<OperationFailed>(&event)) {
                incompatible = incompatible || (failed->operation == MessageType::DeviceAddPending &&
                                                failed->error.code == ProtocolError::VersionIncompatible);
            }
        }
        CHECK(incompatible);
        CHECK(logged(pc.peer->log, "\"reason\":\"commitment_missing\""));
    }
    SUBCASE("bez politiky: zadost verze 1 s podpisem bez uctu (ap-ka/1) se zamitne") {
        Scenario s(false, false);
        s.relay.addAccount(s.relay.bytes("signed_list_2"));
        Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
        Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
        REQUIRE(pc.server->notify(pendingOf(mac, s.pairing(), s.relay.now_ms / 1000, std::nullopt, true)).ok());
        s.relay.pump();
        CHECK(pc.count<DeviceAddRequested>() == 0);
        CHECK(logged(pc.peer->log, "\"reason\":\"key_agreement_signature_invalid\""));
        CHECK(pc.client->approveDeviceAdd(s.pairing(), s.relay.now_ms).code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("ap_control v2 GD1-4: cesta kratkym kodem - schvaleni az po confirmPairingSas") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    CHECK(pc.client->confirmPairingSas(s.pairing(), s.relay.now_ms).code == ErrorCode::InvalidArgument);   // kod jeste neni
    pc.random.push(ByteView(nonceOf(0xA0)));
    REQUIRE(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(pc.last<PairingSasReady>() != nullptr);
    // Bez QR a bez potvrzeni shody kodu knihovna schvaleni nepusti (appcore neni jedina pojistka).
    CHECK(pc.client->approveDeviceAdd(s.pairing(), s.relay.now_ms).code == ErrorCode::InvalidArgument);
    REQUIRE(pc.client->confirmPairingSas(s.pairing(), s.relay.now_ms).ok());
    CHECK(logged(pc.peer->log, "\"event\":\"pairing_sas_confirmed\""));
    REQUIRE(mac.client->confirmPairingCode(s.relay.now_ms).ok());
    pc.random.push(s.relay.bytes("account_seal_ephemeral_scalar"));   // verze 4: zapeceteni uctu
    pc.random.push(s.relay.bytes("wrap_ephemeral_scalar"));
    REQUIRE(pc.client->approveDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(mac.last<DeviceAddCompleted>() != nullptr);
    CHECK(allZero(ControlClientTestAccess::nonceB(*mac.client)));   // GD1-6: po dokonceni
}

TEST_CASE("ap_control v2 GD1-5: neodeslany reveal se zaloguje a pridani skonci (reveal_failed)") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    (void)mac.client->takeEvents();
    ControlClientTestAccess::closeChannelOnly(*mac.client);   // kanal odmitne odeslani, automat je Ready
    ControlClientTestAccess::challenged(*mac.client, DeviceAddChallenged{s.pairing(), nonceOf(0xA0)}, s.relay.now_ms);
    bool ended = false;
    for (const ClientEvent& event : mac.client->takeEvents()) {
        if (const auto* end = std::get_if<DeviceAddEnded>(&event)) {
            ended = end->end == DeviceAddEnd::Discarded && end->discard_reason == "reveal_failed";
        }
    }
    CHECK(ended);
    CHECK(logged(mac.peer->log, "\"reason\":\"reveal_failed\""));
    CHECK(allZero(ControlClientTestAccess::nonceB(*mac.client)));
    (void)pc;
}

TEST_CASE("ap_control v2 GD1-6: zamitnuti vynuluje neodhalene nonce_b") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    REQUIRE_FALSE(allZero(ControlClientTestAccess::nonceB(*mac.client)));
    REQUIRE(pc.client->rejectDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(mac.last<DeviceAddEnded>() != nullptr);
    CHECK(allZero(ControlClientTestAccess::nonceB(*mac.client)));
}

TEST_CASE("ap_control v2 GD2-5: chyba device_add_reveal se loguje jako krok reveal") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_1"));
    Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
    Connection& mac = s.startDeviceAdd("mac");
    CommandResult refused;
    refused.status = CommandStatus::Expired;
    s.relay.override_next[commandName(CommandBody{DeviceAddRevealCmd{}})] = refused;
    pc.random.push(ByteView(nonceOf(0xA0)));
    REQUIRE(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    CHECK(logged(mac.peer->log, "\"step\":\"reveal\""));
    CHECK_FALSE(logged(mac.peer->log, "\"step\":\"confirm\",\"error_code\":\"expired\""));
}

TEST_CASE("ap_control v2 GD2-7: device_add_claimed k vlastnimu otevreni zadost nezablokuje") {
    Scenario s;
    s.relay.addAccount(s.relay.bytes("signed_list_2"));
    Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
    Connection& notebook = s.startDeviceAdd("notebook");
    pc.random.push(ByteView(nonceOf(0xA0)));
    REQUIRE(pc.client->claimDeviceAdd(s.pairing(), s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(pc.last<PairingSasReady>() != nullptr);
    // Zly relay tvrdi, ze zadost otevrel mac.
    REQUIRE(pc.server->notify(DeviceAddClaimed{s.pairing(), mac.peer->device_id}).ok());
    s.relay.pump();
    CHECK(pc.count<DeviceAddClaimedElsewhere>() == 0);
    CHECK(logged(pc.peer->log, "\"event\":\"device_add_claimed_ignored\""));
    REQUIRE(pc.client->confirmPairingSas(s.pairing(), s.relay.now_ms).ok());
    REQUIRE(notebook.client->confirmPairingCode(s.relay.now_ms).ok());
    pc.random.push(s.relay.bytes("account_seal_ephemeral_scalar"));   // verze 4: zapeceteni uctu
    pc.random.push(s.relay.bytes("wrap_ephemeral_scalar"));
    CHECK(pc.client->approveDeviceAdd(s.pairing(), s.relay.now_ms).ok());
}

TEST_CASE("ap_control v2 GD2-3: mailbox_fetch vrati nejdelsi vejdouci se prefix a GD2-11 request_id v logu") {
    Scenario s;
    TestRelay& relay = s.relay;
    relay.addAccount(relay.bytes("signed_list_2"));
    Connection& pc = s.openRegistered("pc", "signed_list_2", "wrapped_for_pc");
    Connection& mac = s.openRegistered("mac", "signed_list_2", "wrapped_for_mac");
    const std::vector<uint8_t> box(3000, 0x2A);
    for (int index = 0; index < 64; ++index) {
        REQUIRE(pc.client->putMailbox(mac.peer->device_id, box, 60, relay.now_ms).ok());
        relay.pump();
    }
    REQUIRE(pc.count<MailboxStored>() == 64);
    REQUIRE(mac.client->fetchMailbox(64, relay.now_ms).ok());
    relay.pump();
    const MailboxFetched* fetched = mac.last<MailboxFetched>();
    REQUIRE(fetched != nullptr);
    REQUIRE(fetched->more);
    REQUIRE(!fetched->items.empty());
    REQUIRE(fetched->items.size() < 64);
    // Prefix je nejdelsi mozny: o polozku delsi uz se do zpravy nevejde.
    MailboxFetchResult longer{fetched->items, true};
    longer.items.push_back(fetched->items.back());
    CHECK_FALSE(encodeResult(1, longer).ok());
    CHECK(encodeResult(1, MailboxFetchResult{fetched->items, true}).ok());
    CHECK(logged(mac.peer->log, "\"event\":\"mailbox_fetched\""));
    CHECK(logged(mac.peer->log, "\"request_id\":"));
    CHECK(logged(pc.peer->log, "\"request_id\":"));
}
