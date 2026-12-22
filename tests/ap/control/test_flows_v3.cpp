// @component ap_control-tests
// @purpose   Test toku verze 3 mezi ControlClient a ControlServer: box vysledku pozvanky (invite_done -> invite_status / invite_result) a oznameni contact_account_reset; spojeni verze 2 nedostane ani jedno.
// @depends   -
#include <doctest.h>

#include "control_client_test_access.h"
#include "control_test_relay.h"

#include <string>
#include <vector>

using namespace control_test;

namespace {

const InviteHandle kHandle = {9, 8, 7, 6, 5, 4, 3, 2};
const std::string  kResetUser = "u_0123456789abcdef0123456789abcdef";

struct Scenario {
    io::Json  fixture = ap_test::loadFixture("control-flows.json");
    TestRelay relay{fixture};

    Scenario(std::vector<uint16_t> client, std::vector<uint16_t> server) {
        relay.client_versions = std::move(client);
        relay.server_versions = std::move(server);
        relay.addAccount(relay.bytes("signed_list_1"));
    }
    Connection& pc() {
        Connection& connection = relay.open("pc", "pc", relay.clientAccount(relay.bytes("signed_list_1"), relay.bytes("wrapped_for_pc")));
        REQUIRE(connection.client->isRegistered());
        return connection;
    }
};

const std::vector<uint16_t> kV3 = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox, kControlProtocolVersionInviteNotices};
const std::vector<uint16_t> kV2 = {kControlProtocolVersion, kControlProtocolVersionPairingMailbox};

}  // namespace

TEST_CASE("ap_control v3: box vysledku projde invite_done, invite_status i invite_result") {
    Scenario s(kV3, kV3);
    Connection& pc = s.pc();
    CHECK(pc.client->protocolVersion() == kControlProtocolVersionInviteNotices);
    const std::vector<uint8_t> box(kInviteResultBoxMaxBytes, 0x7E);

    // Velikost boxu kontroluje klient, nic se neodesle.
    CHECK(pc.client->completeInvite(kHandle, ByteView(), s.relay.now_ms).code == ErrorCode::InvalidArgument);
    const std::vector<uint8_t> too_big(kInviteResultBoxMaxBytes + 1, 1);
    CHECK(pc.client->completeInvite(kHandle, ByteView(too_big), s.relay.now_ms).code == ErrorCode::InvalidArgument);
    s.relay.pump();
    CHECK(s.relay.invite_done_boxes.empty());

    REQUIRE(pc.client->completeInvite(kHandle, ByteView(box), s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(s.relay.invite_done_boxes.size() == 1);
    CHECK(s.relay.invite_done_boxes[0] == box);
    REQUIRE(pc.last<InviteCompleted>() != nullptr);

    REQUIRE(pc.client->queryInviteStatus(kHandle, s.relay.now_ms).ok());
    s.relay.pump();
    const InviteStatusReceived* status = pc.last<InviteStatusReceived>();
    REQUIRE(status != nullptr);
    CHECK(status->outcome == InviteOutcome::Done);
    CHECK(status->box == box);

    REQUIRE(pc.server->notify(InviteResult{kHandle, InviteOutcome::Done, box}).ok());
    s.relay.pump();
    const InviteResultReceived* result = pc.last<InviteResultReceived>();
    REQUIRE(result != nullptr);
    CHECK(result->box == box);

    // Bez boxu zustava invite_done ve tvaru verze 2.
    REQUIRE(pc.client->completeInvite(kHandle, s.relay.now_ms).ok());
    s.relay.pump();
    REQUIRE(s.relay.invite_done_boxes.size() == 2);
    CHECK_FALSE(s.relay.invite_done_boxes[1].has_value());
}

TEST_CASE("ap_control v3: contact_account_reset prijde jako udalost a zaloguje se") {
    Scenario s(kV3, kV3);
    Connection& pc = s.pc();
    const Result<bool> offered = pc.server->offerNotification(ContactAccountReset{kResetUser});
    REQUIRE(offered.ok());
    CHECK(offered.value());
    s.relay.pump();
    const ContactAccountResetReceived* reset = pc.last<ContactAccountResetReceived>();
    REQUIRE(reset != nullptr);
    CHECK(reset->user_id == kResetUser);
    CHECK(std::string(clientEventName(ClientEvent{*reset})) == "contact_account_reset_received");
    // Udalost se zaloguje, user_id kontaktu ale ne (log profilu nenese seznam kontaktu).
    bool logged = false;
    for (const ap_test::LoggedEvent& event : pc.peer->log.events) {
        logged = logged || event.message.find("contact_account_reset_received") != std::string::npos;
        CHECK(event.message.find(kResetUser) == std::string::npos);
    }
    CHECK(logged);
}

TEST_CASE("ap_control v3: protejsek verze 2 - box ani contact_account_reset se nepouziji") {
    SUBCASE("klient verze 2, relay verze 3") {
        Scenario s(kV2, kV3);
        Connection& pc = s.pc();
        CHECK(pc.client->protocolVersion() == kControlProtocolVersionPairingMailbox);
        const std::vector<uint8_t> box(32, 0x11);
        CHECK(pc.client->completeInvite(kHandle, ByteView(box), s.relay.now_ms).code == ErrorCode::Unsupported);
        s.relay.pump();
        CHECK(s.relay.invite_done_boxes.empty());

        // Relay box drzi (od jineho invite_done), spojeni verze 2 ho nedostane.
        s.relay.invite_done_boxes.push_back(box);
        REQUIRE(pc.client->queryInviteStatus(kHandle, s.relay.now_ms).ok());
        s.relay.pump();
        REQUIRE(pc.last<InviteStatusReceived>() != nullptr);
        CHECK_FALSE(pc.last<InviteStatusReceived>()->box.has_value());

        REQUIRE(pc.server->notify(InviteResult{kHandle, InviteOutcome::Done, box}).ok());
        s.relay.pump();
        REQUIRE(pc.last<InviteResultReceived>() != nullptr);
        CHECK_FALSE(pc.last<InviteResultReceived>()->box.has_value());

        const Result<bool> offered = pc.server->offerNotification(ContactAccountReset{kResetUser});
        REQUIRE(offered.ok());
        CHECK_FALSE(offered.value());
        s.relay.pump();
        CHECK(pc.last<ContactAccountResetReceived>() == nullptr);
    }
    SUBCASE("relay, ktery gating nedodrzi: klient verze 2 data verze 3 ignoruje") {
        Scenario s(kV2, kV3);
        Connection& pc = s.pc();
        REQUIRE(pc.client->protocolVersion() == kControlProtocolVersionPairingMailbox);
        const std::vector<uint8_t> box(16, 0x33);
        ControlClientTestAccess::notification(*pc.client, InviteResult{kHandle, InviteOutcome::Done, box}, s.relay.now_ms);
        ControlClientTestAccess::notification(*pc.client, ContactAccountReset{kResetUser}, s.relay.now_ms);
        s.relay.pump();
        REQUIRE(pc.last<InviteResultReceived>() != nullptr);
        CHECK_FALSE(pc.last<InviteResultReceived>()->box.has_value());
        CHECK(pc.last<ContactAccountResetReceived>() == nullptr);

        ControlClientTestAccess::statusResult(*pc.client, kHandle, InviteStatusResult{InviteOutcome::Done, 0, box},
                                              s.relay.now_ms);
        s.relay.pump();
        REQUIRE(pc.last<InviteStatusReceived>() != nullptr);
        CHECK_FALSE(pc.last<InviteStatusReceived>()->box.has_value());
    }
    SUBCASE("klient verze 3, relay verze 2") {
        Scenario s(kV3, kV2);
        Connection& pc = s.pc();
        CHECK(pc.client->protocolVersion() == kControlProtocolVersionPairingMailbox);
        const std::vector<uint8_t> box(32, 0x22);
        CHECK(pc.client->completeInvite(kHandle, ByteView(box), s.relay.now_ms).code == ErrorCode::Unsupported);
    }
}
