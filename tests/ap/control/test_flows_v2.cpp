// @component ap_control-tests
// @purpose   Test toku verze 2: parovani se zavazkem (QR, kratky kod, neshoda zavazku, jedine otevreni), offline schranka a push, a vyjednani verze s protejskem verze 1.
// @depends   ap_secure
#include <doctest.h>

#include "control_test_relay.h"

#include <ithaca/ap/secure/pairing.h>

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

struct Scenario {
    io::Json  fixture = ap_test::loadFixture("control-flows.json");
    TestRelay relay{fixture};

    explicit Scenario(bool version2_client = true, bool version2_server = true) {
        if (version2_client) relay.client_versions = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox};
        if (version2_server) relay.server_versions = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox};
    }

    Id16 pairing() const { return relay.id16("pairing_id"); }

    Connection& openRegistered(const std::string& name, const char* list, const char* wrapped) {
        Connection& connection = relay.open(name, name, relay.clientAccount(relay.bytes(list), relay.bytes(wrapped)));
        REQUIRE(connection.client->isRegistered());
        return connection;
    }

    // Nove zarizeni: zadost (se zavazkem, kdyz je vyjednana verze 2) a kod z telefonu.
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
    CHECK(pc.client->protocolVersion() == kControlProtocolVersionPairingMailbox);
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
    SUBCASE("relay umi jen verzi 1") {
        Scenario s(true, false);
        s.relay.addAccount(s.relay.bytes("signed_list_1"));
        Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
        CHECK(pc.client->protocolVersion() == kControlProtocolVersion);
        CHECK(pc.client->registerPush(PushPlatform::Fcm, "token-1", s.relay.now_ms).code == ErrorCode::Unsupported);
        CHECK(pc.client->fetchMailbox(10, s.relay.now_ms).code == ErrorCode::Unsupported);
        Connection& mac = s.startDeviceAdd("mac");
        CHECK(mac.last<DeviceAddCodeReady>()->pairing_qr.empty());
        REQUIRE(pc.last<DeviceAddRequested>() != nullptr);
        CHECK_FALSE(pc.last<DeviceAddRequested>()->commitment);
        // Verze 1 jde postaru: potvrzeni kodu bez kratkeho kodu.
        REQUIRE(mac.client->confirmPairingCode(s.relay.now_ms).ok());
        CHECK(mac.random.remaining() == secure::kPairingNonceSize);   // nonce_b se nelosovalo
    }
    SUBCASE("schvalujici pocitac verze 1 zadost se zavazkem nedostane") {
        Scenario s(true, true);
        s.relay.addAccount(s.relay.bytes("signed_list_1"));
        s.relay.client_versions = {kControlProtocolVersion};
        Connection& pc = s.openRegistered("pc", "signed_list_1", "wrapped_for_pc");
        s.relay.client_versions = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox};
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
