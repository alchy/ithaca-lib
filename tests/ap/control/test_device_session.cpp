// @component ap_control-tests
// @purpose   Test relace mezi zarizenimi (DeviceSession): dve relace proti sobe v pameti pres hloupou rouru, prenos 1 MiB, radne zavreni a utnuti, zaporne pripady a zalozeni z ControlClient.
// @depends   crypto, ap_secure, ap_identity, ap_control
#include <doctest.h>

#include "control_test_relay.h"

#include <ithaca/ap/control/device_session.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/p256.h>

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace control_test;

namespace {

constexpr uint64_t kStart = 1797120000000;

// Hloupa roura misto relay (ap-protocol.md, kap. 7): prvni zprava kazde nohy musi byt presne
// 32 B tokenu; roura tokeny sparuje a dal jen preleva bajty. Do sparovani drzi nejvys 4 KiB.
// Neplatny token = zavreni kodem 4001, druha noha neprisla = 4002 (vola test), vic nez 4 KiB dat
// pred sparovanim = 1009 (zprava je prilis velka; stejne jako skutecny relay).
class LegPipe {
public:
    static constexpr int kTokenInvalid = 4001;
    static constexpr int kPairTimeout = 4002;
    static constexpr int kMessageTooBig = 1009;

    LegPipe(const SessionToken& caller_token, const SessionToken& target_token) : tokens_{caller_token, target_token} {}

    // Zprava od strany `side` (0 = volajici, 1 = cil). Vraci kod zavreni nohy, nebo 0.
    int message(int side, const std::vector<uint8_t>& bytes) {
        if (close_code_[side] != 0) return close_code_[side];
        if (!arrived_[side]) {
            if (bytes.size() != 32 || !std::equal(bytes.begin(), bytes.end(), tokens_[side].begin())) {
                return close(side, kTokenInvalid);
            }
            arrived_[side] = true;
            return 0;
        }
        std::vector<uint8_t>& queue = to_[1 - side];
        if (!(arrived_[0] && arrived_[1]) && queue.size() + bytes.size() > 4096) return close(side, kMessageTooBig);
        queue.insert(queue.end(), bytes.begin(), bytes.end());
        return 0;
    }
    // Bajty pro stranu `side` (az po sparovani).
    std::vector<uint8_t> deliver(int side) {
        if (!(arrived_[0] && arrived_[1])) return {};
        return std::exchange(to_[side], {});
    }
    int  close(int side, int code) { return close_code_[side] = code; }
    bool paired() const { return arrived_[0] && arrived_[1]; }
    // Bajty, ktere rourou prosly smerem k dane strane (to, co vidi relay).
    std::vector<uint8_t>& pending(int side) { return to_[side]; }

private:
    std::array<SessionToken, 2>         tokens_;
    std::array<bool, 2>                 arrived_{false, false};
    std::array<int, 2>                  close_code_{0, 0};
    std::array<std::vector<uint8_t>, 2> to_;
};

CloseReason legCloseReason(int code) {
    if (code == LegPipe::kTokenInvalid) return CloseReason::TokenInvalid;
    if (code == LegPipe::kPairTimeout) return CloseReason::PairTimeout;
    return CloseReason::Peer;
}

// Jedna strana relace: identita, log, udalosti.
struct Side {
    std::unique_ptr<crypto::SoftwareDeviceKeys> keys;
    DeviceId                                    device_id{};
    ap_test::EventLog                        log;
    std::unique_ptr<DeviceSession>              session;
    std::vector<SessionEvent>                   events;
    std::vector<uint8_t>                        received;

    template <typename Event>
    const Event* last() const {
        for (auto it = events.rbegin(); it != events.rend(); ++it) {
            if (const Event* event = std::get_if<Event>(&*it)) return event;
        }
        return nullptr;
    }
    std::string names() const {
        std::string text;
        for (const SessionEvent& event : events) text += std::string(sessionEventName(event)) + " ";
        return text;
    }
    bool logged(const std::string& part) const {
        for (const ap_test::LoggedEvent& event : log.events) {
            if (event.message.find(part) != std::string::npos) return true;
        }
        return false;
    }
    void collect() {
        for (SessionEvent& event : session->takeEvents()) events.push_back(std::move(event));
        const std::vector<uint8_t> data = session->takeReceived();
        received.insert(received.end(), data.begin(), data.end());
    }
};

// Svet testu: ucet a zarizeni z control-flows.json; seznamy verze 2 (PC, MacBook) a dalsi verze
// podepsane v testu uzivatelskym klicem ze sveta vektoru.
struct World {
    io::Json          fixture = ap_test::loadFixture("control-flows.json");
    const io::Json&   world = fixture.at("world");
    identity::Account account;
    std::vector<uint8_t> user_private_key = hexBytes(world.at("user_private_scalar"));
    std::vector<uint8_t> list_2 = hexBytes(world.at("signed_list_2"));
    SessionToken      caller_token = hexArray<32>(world.at("caller_token"));
    SessionToken      target_token = hexArray<32>(world.at("target_token"));
    Id16              session_id = hexArray<16>(world.at("session_id"));
    Side              caller;
    Side              target;
    std::unique_ptr<LegPipe> pipe;
    uint64_t          now = kStart;
    // Zasah do bajtu na ceste (strana prijemce, bajty); vychozi nic.
    std::function<void(int, std::vector<uint8_t>&)> tamper;

    World() {
        account.user_public_key = hexArray<65>(world.at("user_public_key"));
        account.user_id = world.at("user_id").get<std::string>();
        account.realm = world.at("realm").get<std::string>();
        setDevice(caller, "pc");
        setDevice(target, "mac");
        pipe = std::make_unique<LegPipe>(caller_token, target_token);
    }

    void setDevice(Side& side, const std::string& name) {
        side.keys = ap_test::deviceKeys(world.at("devices").at(name));
        side.device_id = hexArray<32>(world.at("devices").at(name).at("device_id"));
    }
    void setKeys(Side& side, std::unique_ptr<crypto::SoftwareDeviceKeys> keys) {
        side.keys = std::move(keys);
        side.device_id = secure::deviceIdOf(side.keys->signingPublicKey()).value();
    }

    // Zaznam zarizeni pro ucet (podpis dohodoveho klice ap-ka/2 pro realm a user_id uctu).
    static identity::NewDevice entry(crypto::DeviceKeys& keys, const std::string& name, const identity::Account& for_account) {
        identity::NewDevice device;
        device.name = name;
        device.signing_key = keys.signingPublicKey();
        device.key_agreement_key = keys.keyAgreementPublicKey();
        device.key_agreement_signature =
            secure::signKeyAgreementKeyForAccount(keys, for_account.realm, for_account.user_id).value();
        return device;
    }
    // Dalsi verze seznamu s pridanym zarizenim (stejne jmeno = nahrazeni puvodniho zaznamu).
    std::vector<uint8_t> nextList(const std::vector<uint8_t>& held_signed, crypto::DeviceKeys& keys, const std::string& name) {
        const auto envelope = identity::decodeSignedDeviceList(held_signed);
        REQUIRE(envelope.ok());
        const auto next = identity::addDeviceToList(envelope.value().list_bytes, entry(keys, name, account), now / 1000, user_private_key);
        REQUIRE_MESSAGE(next.ok(), errorText(next.error()));
        return next.value().signed_device_list;
    }

    DeviceSession::Config config(Side& side, SessionRole role, const DeviceId& peer, const std::vector<uint8_t>& signed_list) {
        DeviceSession::Config result;
        result.role = role;
        result.session_id = session_id;
        result.session_token = role == SessionRole::Caller ? caller_token : target_token;
        result.peer_device_id = peer;
        result.leg_node = "1";
        result.device_keys = side.keys.get();
        result.account = account;
        result.signed_device_list = signed_list;
        result.logger = &side.log.logger;
        return result;
    }
    void create(Side& side, const DeviceSession::Config& session_config) {
        auto created = DeviceSession::create(session_config, now);
        REQUIRE_MESSAGE(created.ok(), errorText(created.error()));
        side.session = created.take();
    }
    // Obe strany s danymi seznamy.
    void open(const std::vector<uint8_t>& caller_list, const std::vector<uint8_t>& target_list) {
        create(caller, config(caller, SessionRole::Caller, target.device_id, caller_list));
        create(target, config(target, SessionRole::Target, caller.device_id, target_list));
    }
    void open() { open(list_2, list_2); }

    Side& side(int index) { return index == 0 ? caller : target; }

    // Prenasi bajty obema smery, dokud je co. Kazdy vystup relace = jedna zprava roury.
    void pump() {
        for (int round = 0; round < 64; ++round) {
            bool moved = false;
            for (int index = 0; index < 2; ++index) {
                Side& from = side(index);
                if (from.session == nullptr) continue;
                for (;;) {
                    const std::vector<uint8_t> bytes = from.session->takeOutput();
                    if (bytes.empty()) break;
                    moved = true;
                    const int code = pipe->message(index, bytes);
                    if (code != 0) from.session->transportClosed(legCloseReason(code));
                }
                from.collect();
            }
            for (int index = 0; index < 2; ++index) {
                Side& to = side(index);
                if (to.session == nullptr) continue;
                std::vector<uint8_t> bytes = pipe->deliver(index);
                if (bytes.empty()) continue;
                moved = true;
                if (tamper) tamper(index, bytes);
                (void)to.session->receive(bytes, now);
                to.collect();
            }
            if (!moved) return;
        }
    }
};

std::vector<uint8_t> pattern(size_t size, uint8_t salt) {
    std::vector<uint8_t> data(size);
    for (size_t index = 0; index < size; ++index) data[index] = static_cast<uint8_t>((index * 31 + index / 251 + salt) & 0xFF);
    return data;
}

}  // namespace

TEST_CASE("ap session: token goes first, the peer is verified, 1 MiB flows both ways and the close is clean") {
    World w;
    w.open();
    CHECK(w.caller.session->state() == DeviceSession::State::Handshake);
    CHECK(w.caller.session->nextWakeMs() == kStart + 30001);
    CHECK(w.caller.session->legNode() == "1");
    CHECK_FALSE(w.caller.session->send(std::vector<uint8_t>{1}).ok());   // pred overenim zadna data

    // Prvni vystup obou stran je presne token nohy; handshake volajiciho jde az za nim.
    const std::vector<uint8_t> caller_first = w.caller.session->takeOutput();
    const std::vector<uint8_t> target_first = w.target.session->takeOutput();
    CHECK(caller_first == std::vector<uint8_t>(w.caller_token.begin(), w.caller_token.end()));
    CHECK(target_first == std::vector<uint8_t>(w.target_token.begin(), w.target_token.end()));
    REQUIRE(w.pipe->message(0, caller_first) == 0);
    const std::vector<uint8_t> message_1 = w.caller.session->takeOutput();
    CHECK(message_1.size() == 34);   // delka 2 B + e 32 B; volajici na nic neceka
    REQUIRE(w.pipe->message(0, message_1) == 0);
    CHECK(w.pipe->deliver(1).empty());   // roura drzi data do sparovani
    CHECK(w.target.session->takeOutput().empty());   // cil ceka na zpravu 1
    REQUIRE(w.pipe->message(1, target_first) == 0);

    w.pump();
    REQUIRE(w.caller.session->state() == DeviceSession::State::Open);
    REQUIRE(w.target.session->state() == DeviceSession::State::Open);
    CHECK(w.caller.names() == "session_opened ");
    CHECK(w.target.names() == "session_opened ");
    CHECK(w.caller.last<SessionOpened>()->peer_device_id == w.target.device_id);
    CHECK(w.target.last<SessionOpened>()->peer_device_id == w.caller.device_id);
    CHECK(w.caller.session->nextWakeMs() == 0);
    CHECK(w.caller.session->deviceId() == w.caller.device_id);

    // 1 MiB kazdym smerem, po nestejnych kusech.
    const std::vector<uint8_t> to_target = pattern(1024 * 1024, 7);
    const std::vector<uint8_t> to_caller = pattern(1024 * 1024, 91);
    size_t position = 0;
    for (size_t chunk = 1; position < to_target.size(); chunk = chunk * 3 + 1) {
        const size_t size = std::min(chunk, to_target.size() - position);
        REQUIRE(w.caller.session->send(ByteView(to_target).subspan(position, size)).ok());
        REQUIRE(w.target.session->send(ByteView(to_caller).subspan(position, size)).ok());
        position += size;
        w.pump();
    }
    CHECK(w.target.received == to_target);
    CHECK(w.caller.received == to_caller);
    CHECK(w.caller.session->bytesSent() == 1024 * 1024);
    CHECK(w.caller.session->bytesReceived() == 1024 * 1024);

    // Radne zavreni: zaviraci ramec (18 B na drate); protejsek ho rozezna od utnuti.
    w.caller.session->close();
    const std::vector<uint8_t> closing = w.caller.session->takeOutput();
    CHECK(closing.size() == 18);
    CHECK(closing[0] == 0x00);
    CHECK(closing[1] == 0x10);
    REQUIRE(w.pipe->message(0, closing) == 0);
    w.pump();
    REQUIRE(w.caller.last<SessionClosed>() != nullptr);
    CHECK(w.caller.last<SessionClosed>()->reason == CloseReason::Local);
    CHECK(w.caller.last<SessionClosed>()->clean);
    REQUIRE(w.target.last<SessionClosed>() != nullptr);
    CHECK(w.target.last<SessionClosed>()->reason == CloseReason::Peer);
    CHECK(w.target.last<SessionClosed>()->clean);
    CHECK(w.target.session->state() == DeviceSession::State::Closed);
    CHECK(w.target.logged("{\"event\":\"e2e_closed\",\"session_id\":\"DCB1DF6FCAE8F54C7DAAEFB37F6EE895\",\"role\":\"resp\""));
    CHECK(w.target.logged("\"reason\":\"peer\",\"clean\":true}"));
    CHECK(w.caller.logged("\"reason\":\"local\",\"clean\":true}"));
    // Po konci: bajty se zahazuji, konec transportu uz nic nemeni, data nejdou.
    CHECK(w.target.session->receive(std::vector<uint8_t>{0, 1, 2}, w.now).ok());
    w.target.session->transportClosed(CloseReason::Peer);
    CHECK(w.target.session->takeEvents().empty());
    CHECK_FALSE(w.target.session->send(std::vector<uint8_t>{1}).ok());
    // Token ani otevreny text se v logu neobjevi.
    CHECK_FALSE(w.caller.logged(ap_test::toHex(w.caller_token)));
}

TEST_CASE("ap session: output in pieces of at most 64 KiB for whoever drives the leg alone") {
    World w;
    w.open();
    CHECK(kMaxLegMessageSize == 65536);
    // The token is always alone and whole, whatever the limit.
    const std::vector<uint8_t> token = w.caller.session->takeOutput(16);
    CHECK(token == std::vector<uint8_t>(w.caller_token.begin(), w.caller_token.end()));
    CHECK(w.target.session->takeOutput(kMaxLegMessageSize).size() == 32);

    std::vector<size_t> sizes;
    const auto move = [&](Side& from, Side& to, size_t limit) {
        for (;;) {
            const std::vector<uint8_t> piece = from.session->takeOutput(limit);
            if (piece.empty()) return;
            sizes.push_back(piece.size());
            REQUIRE(to.session->receive(piece, w.now).ok());
        }
    };
    for (int round = 0; round < 4; ++round) {
        move(w.caller, w.target, kMaxLegMessageSize);
        move(w.target, w.caller, kMaxLegMessageSize);
    }
    REQUIRE(w.caller.session->state() == DeviceSession::State::Open);
    REQUIRE(w.target.session->state() == DeviceSession::State::Open);

    const std::vector<uint8_t> payload = pattern(300000, 7);
    REQUIRE(w.caller.session->send(payload).ok());
    sizes.clear();
    move(w.caller, w.target, kMaxLegMessageSize);
    CHECK(sizes.size() >= 5);
    for (const size_t size : sizes) CHECK(size <= kMaxLegMessageSize);
    CHECK(w.target.session->takeReceived() == payload);

    // Splitting only cuts the byte stream: any piece size keeps the content; 0 = everything at once.
    REQUIRE(w.target.session->send(std::vector<uint8_t>(payload.begin(), payload.begin() + 1000)).ok());
    sizes.clear();
    move(w.target, w.caller, 7);
    for (const size_t size : sizes) CHECK(size <= 7);
    CHECK(w.caller.session->takeReceived() == std::vector<uint8_t>(payload.begin(), payload.begin() + 1000));
    REQUIRE(w.caller.session->send(payload).ok());
    CHECK(w.caller.session->takeOutput(0).size() > payload.size());
    CHECK(w.caller.session->takeOutput(kMaxLegMessageSize).empty());
}

TEST_CASE("ap session: the relay sees only the token and ciphertext") {
    World w;
    w.open();
    std::vector<uint8_t> seen;
    w.tamper = [&](int, std::vector<uint8_t>& bytes) { seen.insert(seen.end(), bytes.begin(), bytes.end()); };
    w.pump();
    const std::vector<uint8_t> secret = ap_test::bytesOf("tajna zprava mezi zarizenimi, kterou relay nesmi videt");
    REQUIRE(w.caller.session->send(secret).ok());
    w.pump();
    CHECK(w.target.received == secret);
    CHECK(std::search(seen.begin(), seen.end(), secret.begin(), secret.end()) == seen.end());
}

TEST_CASE("ap session: rekey after 65 536 frames keeps both directions readable") {
    World w;
    w.open();
    w.pump();
    REQUIRE(w.caller.session->state() == DeviceSession::State::Open);
    // Kazdy smer uz poslal 2 ramce (overovaci ramec a stav seznamu); dalsich 65 600 prekroci vymenu klice.
    size_t total = 0;
    for (int batch = 0; batch < 82; ++batch) {
        for (int index = 0; index < 800; ++index) {
            const uint8_t value = static_cast<uint8_t>(total++ & 0xFF);
            REQUIRE(w.caller.session->send(ByteView(&value, 1)).ok());
            REQUIRE(w.target.session->send(ByteView(&value, 1)).ok());
        }
        w.pump();
    }
    REQUIRE(w.caller.session->state() == DeviceSession::State::Open);
    REQUIRE(w.target.session->state() == DeviceSession::State::Open);
    REQUIRE(w.target.received.size() == total);
    REQUIRE(w.caller.received.size() == total);
    for (size_t index = 0; index < total; ++index) {
        if (w.target.received[index] != static_cast<uint8_t>(index & 0xFF)) FAIL("byte " << index << " differs");
    }
    CHECK(w.caller.received == w.target.received);
}

TEST_CASE("ap session: a device outside the list") {
    SUBCASE("it holds the account list but is not in it: peer_unknown") {
        World w;
        w.setDevice(w.caller, "notebook");   // seznam verze 2 zna jen PC a MacBook
        w.open();
        w.pump();
        REQUIRE(w.target.last<SessionFailed>() != nullptr);
        CHECK(w.target.last<SessionFailed>()->failure == secure::HandshakeFailure::PeerUnknown);
        CHECK(w.target.session->state() == DeviceSession::State::Closed);
        CHECK(w.target.last<SessionOpened>() == nullptr);
        CHECK(w.target.received.empty());
        CHECK(w.target.logged("\"event\":\"e2e_handshake_failed\""));
        CHECK(w.target.logged("\"reason\":\"peer_unknown\""));
        // Cizi zarizeni data poslat muze, cil je uz necte.
        if (w.caller.session->state() == DeviceSession::State::Open) {
            REQUIRE(w.caller.session->send(std::vector<uint8_t>{1, 2, 3}).ok());
            w.pump();
        }
        CHECK(w.target.received.empty());
    }
    SUBCASE("a device of another account: its list does not pass the acceptance rules") {
        World w;
        // Cizi ucet: vlastni uzivatelsky klic a vlastni seznam (vyssi verze, aby ho poslal).
        w.setKeys(w.caller, crypto::SoftwareDeviceKeys::generate().take());
        const crypto::P256KeyPair other_user = crypto::p256GenerateKeyPair().take();
        identity::Account other = w.account;
        other.user_public_key = other_user.public_key;
        const auto first = identity::createFirstDeviceList(other.user_id, other.realm, World::entry(*w.caller.keys, "Cizi", other),
                                                           w.now / 1000, other_user.private_key.view());
        REQUIRE(first.ok());
        std::vector<uint8_t> list = first.value().signed_device_list;
        // Do sveho seznamu si zapise i cil (jeho zaznam je verejny - relay ho zna), aby mu seznam poslalo.
        const auto extra = crypto::SoftwareDeviceKeys::generate().take();
        const std::array<identity::NewDevice, 2> more = {World::entry(*w.target.keys, "MacBook", other),
                                                           World::entry(*extra, "Dalsi", other)};
        for (const identity::NewDevice& device : more) {
            const auto next = identity::addDeviceToList(identity::decodeSignedDeviceList(list).value().list_bytes, device,
                                                        w.now / 1000, other_user.private_key.view());
            REQUIRE(next.ok());
            list = next.value().signed_device_list;
        }
        DeviceSession::Config stranger = w.config(w.caller, SessionRole::Caller, w.target.device_id, list);
        stranger.account = other;
        w.create(w.caller, stranger);
        w.create(w.target, w.config(w.target, SessionRole::Target, w.caller.device_id, w.list_2));
        w.pump();
        REQUIRE(w.target.last<SessionFailed>() != nullptr);
        CHECK(w.target.last<SessionFailed>()->failure == secure::HandshakeFailure::ListRejected);
        CHECK(w.target.last<SessionDeviceListChanged>() == nullptr);
        CHECK(w.target.session->deviceList().list().version == 2);
    }
    SUBCASE("the relay names another device than the one that answers: handshake does not verify") {
        World w;
        w.create(w.caller, w.config(w.caller, SessionRole::Caller, w.target.device_id, w.list_2));
        // Cil ceka (podle podvrzeneho incoming_session) jine zarizeni, nez ktere vola.
        const DeviceId notebook = hexArray<32>(w.world.at("devices").at("notebook").at("device_id"));
        w.create(w.target, w.config(w.target, SessionRole::Target, notebook, w.list_2));
        w.pump();
        REQUIRE(w.caller.last<SessionFailed>() != nullptr);
        CHECK(w.caller.last<SessionFailed>()->failure == secure::HandshakeFailure::DecryptFailed);
        CHECK(w.target.last<SessionOpened>() == nullptr);
    }
    SUBCASE("a session with this device itself is never opened") {
        World w;
        const auto created = DeviceSession::create(w.config(w.caller, SessionRole::Caller, w.caller.device_id, w.list_2), w.now);
        CHECK(created.error().code == ErrorCode::VerificationFailed);
    }
}

TEST_CASE("ap session: a newer list travels inside the envelope") {
    World w;
    // Verze 3: novy MacBook (jine klice) nahradi puvodni zaznam - puvodni MacBook je tim odvolany.
    const auto new_mac = crypto::SoftwareDeviceKeys::generate().take();
    const std::vector<uint8_t> list_3 = w.nextList(w.list_2, *new_mac, "MacBook");

    SUBCASE("revoked device calls: the target holds the newer list and refuses it") {
        // Volajici = odvolany MacBook se starym seznamem; cil = PC s verzi 3.
        w.setDevice(w.caller, "mac");
        w.setDevice(w.target, "pc");
        w.open(w.list_2, list_3);
        w.pump();
        REQUIRE(w.target.last<SessionFailed>() != nullptr);
        CHECK(w.target.last<SessionFailed>()->failure == secure::HandshakeFailure::PeerUnknown);
        CHECK(w.target.last<SessionOpened>() == nullptr);
        CHECK(w.target.logged("\"own_version\":3,\"peer_version\":2,\"action\":\"send\""));
        // Zavrit bez odpovedi: odvolane zarizeni novy seznam nedostane a relaci neotevre.
        CHECK(w.caller.last<SessionDeviceListChanged>() == nullptr);
        CHECK(w.caller.last<SessionOpened>() == nullptr);
        CHECK(w.caller.session->deviceList().list().version == 2);
    }
    SUBCASE("revoked device is called: the caller with the newer list refuses it") {
        w.setDevice(w.caller, "pc");
        w.setDevice(w.target, "mac");
        w.open(list_3, w.list_2);
        w.pump();
        REQUIRE(w.caller.last<SessionFailed>() != nullptr);
        CHECK(w.caller.last<SessionFailed>()->failure == secure::HandshakeFailure::PeerUnknown);
    }
    SUBCASE("new device calls a device with the older list: the list arrives and the session opens") {
        // Volajici = novy MacBook (verze 3), cil = PC, ktery drzi jeste verzi 2 (relay novy seznam zadrzel).
        w.setKeys(w.caller, crypto::SoftwareDeviceKeys::fromSerialized(new_mac->serializeForTests().view()).take());
        w.setDevice(w.target, "pc");
        w.open(list_3, w.list_2);
        w.pump();
        REQUIRE(w.target.session->state() == DeviceSession::State::Open);
        REQUIRE(w.caller.session->state() == DeviceSession::State::Open);
        CHECK(w.target.names() == "device_list_changed session_opened ");
        CHECK(w.target.last<SessionDeviceListChanged>()->signed_device_list == list_3);
        CHECK(w.target.session->deviceList().list().version == 3);
        CHECK(w.target.logged("\"event\":\"device_list_accepted\",\"source\":\"peer\",\"version\":3"));
        REQUIRE(w.caller.session->send(std::vector<uint8_t>{4, 5, 6}).ok());
        w.pump();
        CHECK(w.target.received == std::vector<uint8_t>{4, 5, 6});
    }
    SUBCASE("forked list: same version, other bytes") {
        const auto other = crypto::SoftwareDeviceKeys::generate().take();
        const std::vector<uint8_t> fork_3 = w.nextList(w.list_2, *other, "Notebook");
        w.open(list_3, fork_3);
        w.pump();
        // Rozdvojeni pozna strana, ktera dostane stav protejsku drive (cil); zavre bez odpovedi,
        // volajici se o konci dozvi od transportu.
        REQUIRE(w.target.last<SessionFailed>() != nullptr);
        CHECK(w.target.last<SessionFailed>()->failure == secure::HandshakeFailure::ListFork);
        CHECK(w.target.logged("\"reason\":\"list_fork\""));
        CHECK(w.caller.names().empty());
        w.caller.session->transportClosed(CloseReason::Peer);
        w.caller.collect();
        REQUIRE(w.caller.last<SessionFailed>() != nullptr);
        CHECK(w.caller.last<SessionFailed>()->failure == secure::HandshakeFailure::Closed);
        CHECK(w.caller.last<SessionFailed>()->transport_reason == CloseReason::Peer);
    }
}

TEST_CASE("ap session: changed and replayed bytes") {
    SUBCASE("a changed byte during the handshake") {
        World w;
        w.open();
        int count = 0;
        w.tamper = [&](int side, std::vector<uint8_t>& bytes) {
            if (side == 0 && count++ == 0) bytes[bytes.size() - 1] ^= 0x01;   // zprava 2 + overovaci ramec cile
        };
        w.pump();
        REQUIRE(w.caller.last<SessionFailed>() != nullptr);
        CHECK(w.caller.last<SessionFailed>()->failure == secure::HandshakeFailure::DecryptFailed);
        CHECK(w.caller.last<SessionOpened>() == nullptr);
    }
    SUBCASE("a changed byte of a data frame") {
        World w;
        w.open();
        w.pump();
        w.tamper = [&](int side, std::vector<uint8_t>& bytes) {
            if (side == 1) bytes[bytes.size() / 2] ^= 0x80;
        };
        REQUIRE(w.caller.session->send(pattern(1000, 3)).ok());
        w.pump();
        REQUIRE(w.target.last<SessionClosed>() != nullptr);
        CHECK(w.target.last<SessionClosed>()->reason == CloseReason::DecryptFailed);
        CHECK_FALSE(w.target.last<SessionClosed>()->clean);
        CHECK(w.target.received.empty());
        CHECK(w.target.logged("\"reason\":\"decrypt_failed\",\"clean\":false}"));
    }
    SUBCASE("a replayed frame") {
        World w;
        w.open();
        w.pump();
        std::vector<uint8_t> frame;
        w.tamper = [&](int side, std::vector<uint8_t>& bytes) {
            if (side == 1 && frame.empty()) frame = bytes;
        };
        REQUIRE(w.caller.session->send(std::vector<uint8_t>{9, 9, 9}).ok());
        w.pump();
        CHECK(w.target.received == std::vector<uint8_t>{9, 9, 9});
        REQUIRE_FALSE(frame.empty());
        CHECK(w.target.session->receive(frame, w.now).code == ErrorCode::VerificationFailed);
        w.target.collect();
        REQUIRE(w.target.last<SessionClosed>() != nullptr);
        CHECK(w.target.last<SessionClosed>()->reason == CloseReason::DecryptFailed);
        CHECK(w.target.received == std::vector<uint8_t>{9, 9, 9});
    }
    SUBCASE("a replayed closing frame of another session does not close this one cleanly") {
        World first;
        first.open();
        first.pump();
        first.caller.session->close();
        (void)first.caller.session->takeOutput();
        const std::vector<uint8_t> forged = {0x00, 0x10, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
        CHECK(first.target.session->receive(forged, first.now).code == ErrorCode::VerificationFailed);
        first.target.collect();
        REQUIRE(first.target.last<SessionClosed>() != nullptr);
        CHECK(first.target.last<SessionClosed>()->reason == CloseReason::DecryptFailed);
        CHECK_FALSE(first.target.last<SessionClosed>()->clean);
    }
    SUBCASE("a frame of length zero and a closing frame before the peer is verified") {
        World w;
        w.open();
        w.pump();
        CHECK(w.target.session->receive(std::vector<uint8_t>{0x00, 0x00}, w.now).code == ErrorCode::Format);
        w.target.collect();
        CHECK(w.target.last<SessionClosed>()->reason == CloseReason::ProtocolViolation);

        World early;
        early.open();
        (void)early.target.session->takeOutput();
        std::vector<uint8_t> frame = {0x00, 0x10};
        frame.resize(18, 0x55);
        CHECK(early.target.session->receive(frame, early.now).code == ErrorCode::Format);
        early.target.collect();
        REQUIRE(early.target.last<SessionFailed>() != nullptr);
        CHECK(early.target.last<SessionFailed>()->failure == secure::HandshakeFailure::MessageLength);
    }
}

TEST_CASE("ap session: token, time limit and truncation") {
    SUBCASE("a wrong token: the pipe closes the leg with 4001") {
        World w;
        DeviceSession::Config wrong = w.config(w.caller, SessionRole::Caller, w.target.device_id, w.list_2);
        wrong.session_token[5] ^= 0x01;
        w.create(w.caller, wrong);
        w.create(w.target, w.config(w.target, SessionRole::Target, w.caller.device_id, w.list_2));
        w.pump();
        const SessionFailed* failed = w.caller.last<SessionFailed>();
        REQUIRE(failed != nullptr);
        CHECK(failed->failure == secure::HandshakeFailure::Closed);
        CHECK(failed->transport_reason == CloseReason::TokenInvalid);
        CHECK(w.caller.session->state() == DeviceSession::State::Closed);
        CHECK_FALSE(w.pipe->paired());
        CHECK(w.target.session->state() == DeviceSession::State::Handshake);   // cil ceka dal, az do meze
        CHECK(w.caller.logged("\"event\":\"e2e_handshake_failed\""));
    }
    SUBCASE("the other leg does not come: 30 s limit of the session, or 4002 from the relay") {
        World w;
        w.create(w.caller, w.config(w.caller, SessionRole::Caller, w.target.device_id, w.list_2));
        w.pump();
        w.caller.session->tick(kStart + 30000);
        CHECK(w.caller.session->state() == DeviceSession::State::Handshake);
        w.caller.session->tick(kStart + 30001);
        w.caller.collect();
        REQUIRE(w.caller.last<SessionFailed>() != nullptr);
        CHECK(w.caller.last<SessionFailed>()->failure == secure::HandshakeFailure::Timeout);
        CHECK(w.caller.session->nextWakeMs() == 0);
        CHECK(w.caller.logged("\"reason\":\"timeout\""));

        World relay_first;
        relay_first.create(relay_first.caller,
                           relay_first.config(relay_first.caller, SessionRole::Caller, relay_first.target.device_id,
                                              relay_first.list_2));
        relay_first.pump();
        relay_first.caller.session->transportClosed(legCloseReason(LegPipe::kPairTimeout));
        relay_first.caller.collect();
        REQUIRE(relay_first.caller.last<SessionFailed>() != nullptr);
        CHECK(relay_first.caller.last<SessionFailed>()->failure == secure::HandshakeFailure::Closed);
        CHECK(relay_first.caller.last<SessionFailed>()->transport_reason == CloseReason::PairTimeout);
    }
    SUBCASE("a shorter time limit from the configuration") {
        World w;
        DeviceSession::Config quick = w.config(w.caller, SessionRole::Caller, w.target.device_id, w.list_2);
        quick.handshake_timeout_ms = 500;
        w.create(w.caller, quick);
        CHECK(w.caller.session->nextWakeMs() == kStart + 501);
        w.caller.session->tick(kStart + 501);
        w.caller.collect();
        CHECK(w.caller.last<SessionFailed>()->failure == secure::HandshakeFailure::Timeout);
    }
    SUBCASE("truncation: the transport ends without the closing frame") {
        World w;
        w.open();
        w.pump();
        REQUIRE(w.caller.session->send(std::vector<uint8_t>{1, 2, 3}).ok());
        w.pump();
        w.target.session->transportClosed(CloseReason::Peer);
        w.target.collect();
        const SessionClosed* closed = w.target.last<SessionClosed>();
        REQUIRE(closed != nullptr);
        CHECK(closed->reason == CloseReason::Peer);
        CHECK_FALSE(closed->clean);
        CHECK(w.target.received == std::vector<uint8_t>{1, 2, 3});
        CHECK(w.target.logged("\"reason\":\"peer\",\"clean\":false}"));
    }
    SUBCASE("close before the peer is verified") {
        World w;
        w.open();
        w.caller.session->close();
        w.caller.collect();
        REQUIRE(w.caller.last<SessionFailed>() != nullptr);
        CHECK(w.caller.last<SessionFailed>()->failure == secure::HandshakeFailure::Closed);
        CHECK(w.caller.last<SessionFailed>()->transport_reason == CloseReason::Local);
    }
    SUBCASE("configuration is checked") {
        World w;
        DeviceSession::Config config = w.config(w.caller, SessionRole::Caller, w.target.device_id, w.list_2);
        config.device_keys = nullptr;
        CHECK(DeviceSession::create(config, w.now).error().code == ErrorCode::InvalidArgument);
        config = w.config(w.caller, SessionRole::Caller, w.target.device_id, {});
        CHECK(DeviceSession::create(config, w.now).error().code == ErrorCode::InvalidArgument);
        config = w.config(w.caller, SessionRole::Caller, w.target.device_id, w.list_2);
        config.account.user_id = "u_00000000000000000000000000000000";
        CHECK(DeviceSession::create(config, w.now).error().code == ErrorCode::InvalidArgument);
    }
    SUBCASE("a keeper of the caller can be shared instead of a copy of the list") {
        World w;
        identity::DeviceListKeeper keeper(w.account, nullptr);
        REQUIRE(keeper.accept(w.list_2, identity::ListSource::Local).value() == identity::ListVerdict::Accepted);
        DeviceSession::Config shared = w.config(w.caller, SessionRole::Caller, w.target.device_id, {});
        shared.device_list = &keeper;
        w.create(w.caller, shared);
        w.create(w.target, w.config(w.target, SessionRole::Target, w.caller.device_id, w.list_2));
        w.pump();
        CHECK(w.caller.session->state() == DeviceSession::State::Open);
        CHECK(&w.caller.session->deviceList() == &keeper);
    }
}

TEST_CASE("ap session: ControlClient opens both sessions from connect and incoming_session") {
    io::Json  fixture = ap_test::loadFixture("control-flows.json");
    TestRelay relay{fixture};
    relay.addAccount(relay.bytes("signed_list_2"));
    relay.at(700);
    Connection& pc = relay.open("pc", "pc", relay.clientAccount(relay.bytes("signed_list_2"), relay.bytes("wrapped_for_pc")));
    Connection& mac = relay.open("mac", "mac", relay.clientAccount(relay.bytes("signed_list_2"), relay.bytes("wrapped_for_mac")));
    REQUIRE(pc.client->connect(mac.peer->device_id, "shell", relay.now_ms).ok());
    relay.pump();
    REQUIRE(pc.last<ConnectAccepted>() != nullptr);
    REQUIRE(mac.last<IncomingSessionReceived>() != nullptr);
    // Kopie: dalsi pump() frontu udalosti spojeni prerovna.
    const ConnectAccepted         accepted_event = *pc.last<ConnectAccepted>();
    const IncomingSessionReceived incoming_event = *mac.last<IncomingSessionReceived>();
    const ConnectAccepted*         accepted = &accepted_event;
    const IncomingSessionReceived* incoming = &incoming_event;

    // Konfigurace relace nese vse z udalosti a z automatu; nahodu bere test ze systemu.
    Result<DeviceSession::Config> caller_config = pc.client->sessionConfig(*accepted);
    Result<DeviceSession::Config> target_config = mac.client->sessionConfig(*incoming);
    REQUIRE(caller_config.ok());
    REQUIRE(target_config.ok());
    CHECK(caller_config.value().role == SessionRole::Caller);
    CHECK(caller_config.value().peer_device_id == mac.peer->device_id);
    CHECK(caller_config.value().session_token == accepted->session_token);
    CHECK(target_config.value().role == SessionRole::Target);
    CHECK(target_config.value().peer_device_id == pc.peer->device_id);
    CHECK(target_config.value().leg_node == incoming->leg_node);
    caller_config.value().random = nullptr;
    target_config.value().random = nullptr;
    std::unique_ptr<DeviceSession> caller = DeviceSession::create(caller_config.value(), relay.now_ms).take();
    std::unique_ptr<DeviceSession> target = DeviceSession::create(target_config.value(), relay.now_ms).take();

    LegPipe pipe(accepted->session_token, incoming->session_token);
    std::array<DeviceSession*, 2> sessions = {caller.get(), target.get()};
    const auto pump = [&] {
        for (int round = 0; round < 32; ++round) {
            bool moved = false;
            for (int index = 0; index < 2; ++index) {
                for (std::vector<uint8_t> bytes = sessions[index]->takeOutput(); !bytes.empty(); bytes = sessions[index]->takeOutput()) {
                    REQUIRE(pipe.message(index, bytes) == 0);
                    moved = true;
                }
            }
            for (int index = 0; index < 2; ++index) {
                const std::vector<uint8_t> bytes = pipe.deliver(index);
                if (bytes.empty()) continue;
                REQUIRE(sessions[index]->receive(bytes, relay.now_ms).ok());
                moved = true;
            }
            if (!moved) return;
        }
    };
    pump();
    REQUIRE(caller->state() == DeviceSession::State::Open);
    REQUIRE(target->state() == DeviceSession::State::Open);
    REQUIRE(caller->send(ap_test::bytesOf("ahoj z PC")).ok());
    REQUIRE(target->send(ap_test::bytesOf("ahoj z MacBooku")).ok());
    pump();
    CHECK(target->takeReceived() == ap_test::bytesOf("ahoj z PC"));
    CHECK(caller->takeReceived() == ap_test::bytesOf("ahoj z MacBooku"));

    // Relace prezije automat ridiciho spojeni (vlastni drzitel seznamu).
    pc.client->close();
    relay.pump();
    REQUIRE(caller->send(ap_test::bytesOf("po konci ridiciho spojeni")).ok());
    pump();
    CHECK(target->takeReceived() == ap_test::bytesOf("po konci ridiciho spojeni"));

    // Jednim krokem; neregistrovane zarizeni relaci nezalozi.
    // (Relace bere nahodu ze zdroje automatu; v testu je to fronta.)
    mac.random.push(std::vector<uint8_t>(32, 0x42));
    const auto in_one_step = mac.client->openSession(*incoming, relay.now_ms);
    CHECK_MESSAGE(in_one_step.ok(), errorText(in_one_step.error()));
    Connection& fresh = relay.open("notebook", "notebook");
    CHECK(fresh.client->sessionConfig(*accepted).error().code == ErrorCode::InvalidArgument);
    CHECK(fresh.client->acceptPeerDeviceList(relay.bytes("signed_list_2"), relay.now_ms).code == ErrorCode::InvalidArgument);
}

TEST_CASE("ap session: a list received from the peer is handed to the control automaton") {
    io::Json  fixture = ap_test::loadFixture("control-flows.json");
    TestRelay relay{fixture};
    relay.addAccount(relay.bytes("signed_list_2"));
    relay.at(700);
    Connection& pc = relay.open("pc", "pc", relay.clientAccount(relay.bytes("signed_list_2"), relay.bytes("wrapped_for_pc")));
    World w;
    const auto notebook = ap_test::deviceKeys(w.world.at("devices").at("notebook"));
    const std::vector<uint8_t> list_3 = w.nextList(w.list_2, *notebook, "Notebook");
    pc.events.clear();
    REQUIRE(pc.client->acceptPeerDeviceList(list_3, relay.now_ms).ok());
    relay.pump();
    const DeviceListChanged* changed = pc.last<DeviceListChanged>();
    REQUIRE(changed != nullptr);
    CHECK(changed->version == 3);
    CHECK(pc.client->deviceList()->list().version == 3);
    // Starsi nebo cizi seznam nic nezmeni a neni to chyba volani.
    pc.events.clear();
    REQUIRE(pc.client->acceptPeerDeviceList(w.list_2, relay.now_ms).ok());
    relay.pump();
    CHECK(pc.last<DeviceListChanged>() == nullptr);
    CHECK(pc.client->deviceList()->list().version == 3);
}
