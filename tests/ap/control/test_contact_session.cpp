// @component ap_control-tests
// @purpose   Test registru kontaktu (ContactDirectory) a relace mezi ucty (DeviceSession s kontaktem): pripnuti, aktualizace seznamu, vazba na aplikaci, zamitnuti cizince a zastaraleho seznamu.
// @depends   crypto, ap_secure, ap_identity, ap_control
#include <doctest.h>

#include "control_test_relay.h"

#include <ithaca/ap/control/device_session.h>
#include <ithaca/ap/identity/contact_directory.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/p256.h>

#include <memory>
#include <string>
#include <vector>

using namespace control_test;

namespace {

constexpr uint64_t kNow = 1797120000000;

// Jeden ucet o jednom zarizeni: uzivatelsky klic, klice zarizeni a podepsany seznam.
struct Person {
    crypto::P256KeyPair                         user = crypto::p256GenerateKeyPair().take();
    std::unique_ptr<crypto::SoftwareDeviceKeys> keys = crypto::SoftwareDeviceKeys::generate().take();
    DeviceId                                    device_id = secure::deviceIdOf(keys->signingPublicKey()).value();
    identity::Account                           account;
    std::vector<uint8_t>                        signed_list;

    static identity::NewDevice entry(crypto::DeviceKeys& keys, const std::string& name) {
        identity::NewDevice device;
        device.name = name;
        device.signing_key = keys.signingPublicKey();
        device.key_agreement_key = keys.keyAgreementPublicKey();
        device.key_agreement_signature = secure::signKeyAgreementKey(keys).value();
        return device;
    }
    explicit Person(const std::string& user_id) {
        account.user_id = user_id;
        account.realm = "apchat";
        account.user_public_key = user.public_key;
        const auto first = identity::createFirstDeviceList(user_id, "apchat", entry(*keys, "Zarizeni"), kNow / 1000, user.private_key.view());
        REQUIRE(first.ok());
        signed_list = first.value().signed_device_list;
    }
    // Dalsi verze seznamu s pridanym zarizenim.
    std::vector<uint8_t> addDevice(crypto::DeviceKeys& other, const std::string& name) {
        const auto envelope = identity::decodeSignedDeviceList(signed_list);
        REQUIRE(envelope.ok());
        const auto next = identity::addDeviceToList(envelope.value().list_bytes, entry(other, name), kNow / 1000 + 1, user.private_key.view());
        REQUIRE(next.ok());
        signed_list = next.value().signed_device_list;
        return signed_list;
    }
};

const std::string kAlice = "u_00000000000000000000000000000001";
const std::string kBob = "u_00000000000000000000000000000002";
const std::string kEve = "u_00000000000000000000000000000003";

struct Party {
    Person                                   who;
    identity::ContactDirectory               directory;
    ap_test::EventLog                     log;
    std::unique_ptr<DeviceSession>           session;
    std::vector<SessionEvent>                events;

    explicit Party(const std::string& user_id) : who(user_id) {}
    template <typename Event>
    const Event* last() const {
        for (auto it = events.rbegin(); it != events.rend(); ++it) {
            if (const Event* event = std::get_if<Event>(&*it)) return event;
        }
        return nullptr;
    }
    void collect() {
        for (SessionEvent& event : session->takeEvents()) events.push_back(std::move(event));
    }
};

DeviceSession::Config contactConfig(Party& self, const Party& other, SessionRole role, const std::string& application,
                                    const std::string& contact_user_id) {
    DeviceSession::Config config;
    config.role = role;
    config.peer_device_id = other.who.device_id;
    config.device_keys = self.who.keys.get();
    config.account = self.who.account;
    config.signed_device_list = self.who.signed_list;
    config.application = application;
    config.contacts = &self.directory;
    config.contact_user_id = contact_user_id;
    config.logger = &self.log.logger;
    return config;
}

void start(Party& self, const DeviceSession::Config& config) {
    auto created = DeviceSession::create(config, kNow);
    REQUIRE_MESSAGE(created.ok(), errorText(created.error()));
    self.session = created.take();
    (void)self.session->takeOutput();   // token nohy; roura mezi stranami tu neni
}

void pump(Party& a, Party& b) {
    for (int round = 0; round < 64; ++round) {
        bool moved = false;
        for (int direction = 0; direction < 2; ++direction) {
            Party& from = direction == 0 ? a : b;
            Party& to = direction == 0 ? b : a;
            if (from.session == nullptr || to.session == nullptr) continue;
            const std::vector<uint8_t> bytes = from.session->takeOutput();
            if (bytes.empty()) continue;
            moved = true;
            (void)to.session->receive(bytes, kNow);
            from.collect();
            to.collect();
        }
        if (!moved) return;
    }
}

}  // namespace

TEST_CASE("contact directory: pin takes user_id from the signed list and refuses a different key") {
    Party alice(kAlice);
    Party bob(kBob);
    const auto record = alice.directory.pin(bob.who.user.public_key, bob.who.signed_list);
    REQUIRE_MESSAGE(record.ok(), errorText(record.error()));
    CHECK(record.value().user_id == kBob);
    CHECK(record.value().realm == "apchat");
    CHECK(alice.directory.find(kBob).has_value());
    CHECK(alice.directory.findByDevice(bob.who.device_id)->user_id == kBob);
    CHECK_FALSE(alice.directory.findByDevice(alice.who.device_id).has_value());
    CHECK(alice.directory.list().size() == 1);

    SUBCASE("a list signed by another key does not pin") {
        const auto bad = alice.directory.pin(alice.who.user.public_key, bob.who.signed_list);
        CHECK_FALSE(bad.ok());
        CHECK(alice.directory.list().size() == 1);
    }
    SUBCASE("a pinned key of the same account cannot change") {
        Party other(kBob);   // stejny user_id, jiny klic
        const auto bad = alice.directory.pin(other.who.user.public_key, other.who.signed_list);
        REQUIRE_FALSE(bad.ok());
        CHECK(bad.error().code == ErrorCode::VerificationFailed);
        CHECK(alice.directory.find(kBob)->user_public_key == bob.who.user.public_key);
    }
    SUBCASE("a device cannot belong to two contacts") {
        // Eve podepisuje seznam, ve kterem je zarizeni Boba.
        Party eve(kEve);
        const auto envelope = identity::decodeSignedDeviceList(eve.who.signed_list);
        REQUIRE(envelope.ok());
        const auto next = identity::addDeviceToList(envelope.value().list_bytes, Person::entry(*bob.who.keys, "Bobovo"),
                                                    kNow / 1000 + 1, eve.who.user.private_key.view());
        REQUIRE(next.ok());
        const auto bad = alice.directory.pin(eve.who.user.public_key, next.value().signed_device_list);
        REQUIRE_FALSE(bad.ok());
        CHECK(bad.error().code == ErrorCode::InvalidArgument);
    }
    SUBCASE("update accepts the next version, ignores the same one and refuses an older one") {
        const std::vector<uint8_t> first = bob.who.signed_list;
        const auto second_keys = crypto::SoftwareDeviceKeys::generate().take();
        const std::vector<uint8_t> second = bob.who.addDevice(*second_keys, "Druhe");
        const auto accepted = alice.directory.update(kBob, second);
        REQUIRE(accepted.ok());
        CHECK(accepted.value() == identity::ListVerdict::Accepted);
        CHECK(alice.directory.find(kBob)->list.version == 2);
        CHECK(alice.directory.update(kBob, second).value() == identity::ListVerdict::Unchanged);
        CHECK(alice.directory.update(kBob, first).value() == identity::ListVerdict::Older);
        CHECK_FALSE(alice.directory.update("u_unknown", second).ok());
    }
    SUBCASE("remove forgets the contact") {
        CHECK(alice.directory.remove(kBob));
        CHECK_FALSE(alice.directory.remove(kBob));
        CHECK_FALSE(alice.directory.findByDevice(bob.who.device_id).has_value());
    }
}

TEST_CASE("contact session: devices of two accounts verify each other against the pinned lists") {
    Party alice(kAlice);
    Party bob(kBob);
    REQUIRE(alice.directory.pin(bob.who.user.public_key, bob.who.signed_list).ok());
    REQUIRE(bob.directory.pin(alice.who.user.public_key, alice.who.signed_list).ok());

    SUBCASE("both sides open and know the account of the peer") {
        start(alice, contactConfig(alice, bob, SessionRole::Caller, "chat", kBob));
        start(bob, contactConfig(bob, alice, SessionRole::Target, "chat", kAlice));
        pump(alice, bob);
        REQUIRE(alice.session->state() == DeviceSession::State::Open);
        REQUIRE(bob.session->state() == DeviceSession::State::Open);
        CHECK_FALSE(alice.session->peerAccount().own);
        CHECK(alice.session->peerAccount().user_id == kBob);
        CHECK(alice.session->peerAccount().user_fp == secure::userKeyFingerprint(bob.who.user.public_key).value());
        CHECK(bob.session->peerAccount().user_id == kAlice);
        REQUIRE(alice.session->send(std::vector<uint8_t>{1, 2, 3}).ok());
        pump(alice, bob);
        CHECK(bob.session->takeReceived() == std::vector<uint8_t>{1, 2, 3});
        CHECK(alice.last<SessionDeviceListChanged>() == nullptr);   // nic noveho
    }
    SUBCASE("another application name: the handshake does not open") {
        start(alice, contactConfig(alice, bob, SessionRole::Caller, "chat", kBob));
        start(bob, contactConfig(bob, alice, SessionRole::Target, "other", kAlice));
        pump(alice, bob);
        CHECK(alice.session->state() != DeviceSession::State::Open);
        CHECK(bob.session->state() != DeviceSession::State::Open);
    }
    SUBCASE("a contact session cannot be created without directory, application or a known contact") {
        DeviceSession::Config config = contactConfig(alice, bob, SessionRole::Caller, "chat", kBob);
        config.application.clear();
        CHECK_FALSE(DeviceSession::create(config, kNow).ok());
        config = contactConfig(alice, bob, SessionRole::Caller, "chat", kBob);
        config.contacts = nullptr;
        CHECK_FALSE(DeviceSession::create(config, kNow).ok());
        config = contactConfig(alice, bob, SessionRole::Caller, "chat", "u_unknown");
        CHECK_FALSE(DeviceSession::create(config, kNow).ok());
    }
    SUBCASE("a device not in the pinned list of the contact is refused") {
        Party eve(kEve);
        REQUIRE(alice.directory.pin(eve.who.user.public_key, eve.who.signed_list).ok());   // Eve je kontakt, ale vola se jako Bob
        REQUIRE(eve.directory.pin(alice.who.user.public_key, alice.who.signed_list).ok());
        DeviceSession::Config config = contactConfig(alice, bob, SessionRole::Caller, "chat", kBob);
        start(alice, config);
        start(eve, contactConfig(eve, alice, SessionRole::Target, "chat", kAlice));
        // Eve odpovida misto Boba: jeji zarizeni neni to, ktere Alice ocekava (peer_device_id).
        pump(alice, eve);
        CHECK(alice.session->state() != DeviceSession::State::Open);
    }
    SUBCASE("a newer list of the contact arrives in the session and lands in the directory") {
        const auto second_keys = crypto::SoftwareDeviceKeys::generate().take();
        bob.who.addDevice(*second_keys, "Druhe");   // Bob ma verzi 2, Alice drzi verzi 1
        start(alice, contactConfig(alice, bob, SessionRole::Caller, "chat", kBob));
        start(bob, contactConfig(bob, alice, SessionRole::Target, "chat", kAlice));
        pump(alice, bob);
        REQUIRE(alice.session->state() == DeviceSession::State::Open);
        REQUIRE(bob.session->state() == DeviceSession::State::Open);
        CHECK(alice.directory.find(kBob)->list.version == 2);
        const auto* changed = alice.last<SessionDeviceListChanged>();
        REQUIRE(changed != nullptr);
        CHECK(changed->contact_user_id == kBob);
        CHECK(changed->version == 2);
    }
}
