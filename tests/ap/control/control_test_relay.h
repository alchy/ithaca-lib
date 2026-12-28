// @component ap_control-tests
// @purpose   Testovaci relay v pameti: male uloziste uctu, registraci a parovani, ktere vyrizuje prikazy ControlServer a propojuje je s ControlClient bez site.
// @depends   ap_control, ap_identity, ap_secure
//
// Uloziste dela jen to, co v provozu patri relay (stav sdileny mezi spojenimi): ucty, kody,
// pritomnost a rozeslani oznameni ostatnim spojenim. Vse ostatni dela knihovna. Hodnoty, ktere
// relay vydava (identifikatory, kody, tokeny), jsou pevne ze sveta vektoru control-flows.json.
#pragma once

#include "../support/ap_test_util.h"

#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/control/control_server.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/fingerprint.h>

#include <algorithm>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace control_test {

using namespace ithaca;
using namespace ithaca::ap;
using namespace ithaca::ap::control;
using ap_test::hexArray;
using ap_test::hexBytes;

inline DeviceRole roleOf(const std::string& name) {
    return name == "client" ? DeviceRole::Client : (name == "server" ? DeviceRole::Server : DeviceRole::Both);
}

// Zarizeni ze sveta vektoru: klice, device_info, adresa a log (prezije vice spojeni).
struct Peer {
    std::string                                 name;
    std::unique_ptr<crypto::SoftwareDeviceKeys> keys;
    DeviceInfo                                  info;
    std::vector<std::string>                    client_role_applications;   // ControlClient::Config
    std::string                                 address;
    std::vector<uint8_t>                        noise_ephemeral;
    DeviceId                                    device_id{};
    ap_test::EventLog                        log;
};

struct Connection {
    std::string                    name;
    Peer*                          peer = nullptr;
    secure::QueuedRandomSource     random;
    std::unique_ptr<ControlClient> client;
    std::unique_ptr<ControlServer> server;
    std::vector<ClientEvent>       events;      // vsechny udalosti klienta v poradi
    std::vector<WireMessage>       wire;        // otevrene zpravy, jak je videl klient
    bool                           online = false;
    // Test zadrzi bajty relay -> zarizeni (pump je nedoruci) a doruci je sam, napr. po bajtech.
    bool                           hold_to_device = false;
    std::vector<uint8_t>           held_to_device;

    // Posledni udalost daneho typu, nebo nullptr.
    template <typename Event>
    const Event* last() const {
        for (auto it = events.rbegin(); it != events.rend(); ++it) {
            if (const Event* event = std::get_if<Event>(&*it)) return event;
        }
        return nullptr;
    }
    template <typename Event>
    size_t count() const {
        size_t total = 0;
        for (const ClientEvent& event : events) total += std::holds_alternative<Event>(event) ? 1 : 0;
        return total;
    }
};

struct StoredAccount {
    std::string           user_id;
    std::string           email;
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  signed_list;
    crypto::Sha256Digest  hash{};
    identity::DeviceList  list;
};

struct StoredRegistration {
    Id16         id{};
    DeviceId     device_id{};
    std::string  email;
    PendingState state = PendingState::WaitingEmail;
    std::string  user_id;
    uint64_t     expires_at = 0;
};

struct StoredPairing {
    Id16                  id{};
    DeviceId              device_id{};
    crypto::P256PublicKey signing_key{};
    crypto::P256PublicKey key_agreement_key{};
    std::optional<crypto::P256Signature> key_agreement_signature;   // verze 4: az z device_add_signed
    std::string           device_name;
    DeviceClass           device_class = DeviceClass::Computer;
    std::string           email;
    std::string           user_id;
    std::string           address;
    PendingState          state = PendingState::WaitingCode;
    uint64_t              requested_at = 0;
    uint64_t              expires_at = 0;
    std::vector<uint8_t>  signed_list;
    std::vector<uint8_t>  wrapped_user_key;
    std::optional<secure::PairingCommit> commit;     // verze 2
    std::optional<DeviceId>              bound_to;   // verze 2: schvalujici zarizeni, ktere zadost otevrelo
};

// Verze 2: polozka offline schranky (uloziste relay).
struct StoredMailboxItem {
    MailboxItem item;
};

class TestRelay {
public:
    io::Json             world;
    uint64_t             now_ms = 0;
    ap_test::EventLog log;                       // log relay (auditni stopa vsech spojeni)
    bool                 account_reset = false;     // create_account hlasi reset uctu
    bool                 hold = false;              // zdrzet oznameni ostatnim spojenim (release())
    std::map<std::string, CommandResult> override_next;   // vysledek pristiho prikazu daneho jmena
    std::vector<std::string>             commands;        // jmena vsech prikazu v poradi

    explicit TestRelay(const io::Json& fixture) : world(fixture.at("world")) {
        now_ms = seconds(0);
        service_private_key_ = hexBytes(world.at("service_private_key"));
        for (const auto& [name, device] : world.at("devices").items()) {
            auto peer = std::make_unique<Peer>();
            peer->name = name;
            peer->keys = ap_test::deviceKeys(device);
            const io::Json& info = device.at("device_info");
            peer->info.device_name = info.at("device_name").get<std::string>();
            peer->info.device_class = info.at("device_class").get<std::string>() == "phone" ? DeviceClass::Phone : DeviceClass::Computer;
            peer->info.role = roleOf(info.at("role").get<std::string>());
            peer->info.os_account = info.at("os_account").get<std::string>();
            peer->info.os_version = info.at("os_version").get<std::string>();
            peer->info.ap_version = info.at("ap_version").get<std::string>();
            peer->address = device.at("client_address").get<std::string>();
            peer->noise_ephemeral = hexBytes(device.at("noise_ephemeral_private_key"));
            peer->device_id = hexArray<32>(device.at("device_id"));
            peers_[name] = std::move(peer);
        }
    }

    // Cas sveta + posun v sekundach, v milisekundach.
    uint64_t seconds(uint64_t offset) const { return (world.at("time").get<uint64_t>() + offset) * 1000; }
    void     at(uint64_t offset) { now_ms = seconds(offset); }
    Id16     id16(const char* key) const { return hexArray<16>(world.at(key)); }
    std::string text(const char* key) const { return world.at(key).get<std::string>(); }
    std::vector<uint8_t> bytes(const char* key) const { return hexBytes(world.at(key)); }
    Peer& peer(const std::string& name) { return *peers_.at(name); }
    Connection& connection(const std::string& name) { return *connections_.at(name); }

    // Ucet, ktery relay drzi od zacatku scenare.
    void addAccount(const std::vector<uint8_t>& signed_list) {
        StoredAccount account;
        account.user_id = text("user_id");
        account.email = text("email");
        account.user_public_key = hexArray<65>(world.at("user_public_key"));
        setList(account, signed_list);
        accounts_[account.user_id] = std::move(account);
    }
    const StoredAccount* account() const { return accounts_.empty() ? nullptr : &accounts_.begin()->second; }

    // Ucet, jak ho zarizeni drzi na disku.
    ClientAccount clientAccount(const std::vector<uint8_t>& signed_list, const std::vector<uint8_t>& wrapped_user_key) const {
        ClientAccount account;
        account.user_id = text("user_id");
        account.user_public_key = hexArray<65>(world.at("user_public_key"));
        account.signed_device_list = signed_list;
        account.wrapped_user_key = wrapped_user_key;
        return account;
    }

    // Nove spojeni zarizeni: zalozi oba automaty a dokonci handshake a hello.
    Connection& open(const std::string& name, const std::string& peer_name, std::optional<ClientAccount> account = std::nullopt,
                     bool pump_now = true) {
        auto connection = std::make_unique<Connection>();
        connection->name = name;
        connection->peer = &peer(peer_name);
        connection->random.push(connection->peer->noise_ephemeral);

        ControlClient::Config client;
        client.service_key = hexArray<32>(world.at("service_key"));
        client.device_keys = connection->peer->keys.get();
        client.random = &connection->random;
        client.logger = &connection->peer->log.logger;
        client.realm = client_realm.empty() ? text("realm") : client_realm;
        client.device_info = connection->peer->info;
        client.account = std::move(account);
        client.record_messages = true;
        client.protocol_versions = client_versions;
        client.client_role_applications = connection->peer->client_role_applications;
        client.require_pairing_commitment = require_pairing_commitment;
        client.timing = client_timing;
        auto created_client = ControlClient::create(client, now_ms);
        REQUIRE_MESSAGE(created_client.ok(), errorText(created_client.error()));
        connection->client = created_client.take();

        ControlServer::Config server;
        server.service_private_key = service_private_key_;
        server.logger = &log.logger;
        server.node = text("node");
        server.client_address = connection->peer->address;
        server.protocol_versions = server_versions;
        auto created_server = ControlServer::create(server, now_ms);
        REQUIRE_MESSAGE(created_server.ok(), errorText(created_server.error()));
        connection->server = created_server.take();

        Connection& reference = *connection;
        order_.push_back(connection.get());
        connections_[name] = std::move(connection);
        if (pump_now) pump();
        return reference;
    }
    std::string           client_realm;                       // jiny realm pro pristi open()
    std::vector<uint16_t> client_versions = {kControlProtocolVersion};
    std::vector<uint16_t> server_versions = {kControlProtocolVersion};   // verze 2: {1, 2}
    bool                  require_pairing_commitment = false;   // ControlClient::Config pro pristi open()
    ControlTiming         client_timing;                        // ControlClient::Config pro pristi open()

    // Prenasi bajty mezi automaty a vyrizuje prikazy, dokud se neco deje.
    void pump() {
        bool progress = true;
        while (progress) {
            progress = false;
            for (Connection* connection : order_) {
                ControlClient& client = *connection->client;
                ControlServer& server = *connection->server;
                const std::vector<uint8_t> to_relay = client.takeOutput();
                if (!to_relay.empty() && !server.isClosed()) {
                    (void)server.receive(to_relay, now_ms);
                    progress = true;
                }
                for (ServerCommand& command : server.takeCommands()) {
                    handle(*connection, command);
                    progress = true;
                }
                const std::vector<uint8_t> to_device = server.takeOutput();
                if (!to_device.empty() && connection->hold_to_device) {
                    connection->held_to_device.insert(connection->held_to_device.end(), to_device.begin(), to_device.end());
                } else if (!to_device.empty() && client.state() != ControlClient::State::Closed) {
                    (void)client.receive(to_device, now_ms);
                    progress = true;
                }
                collect(*connection);
                if (client.state() == ControlClient::State::Closed && !server.isClosed()) {
                    server.transportClosed(CloseReason::Peer);
                    offline(*connection);
                    progress = true;
                }
                if (server.isClosed() && client.state() != ControlClient::State::Closed) {
                    client.transportClosed(CloseReason::Peer);
                    collect(*connection);
                    progress = true;
                }
            }
        }
    }

    // Sitovy vypadek spojeni (obe strany se dozvi o konci transportu).
    void drop(Connection& connection) {
        connection.client->transportClosed(CloseReason::Network);
        connection.server->transportClosed(CloseReason::Network);
        collect(connection);
        offline(connection);
    }

    // Uzivatel otevrel odkaz z e-mailu (stranka relay).
    void confirmEmail(Connection& connection) {
        StoredRegistration& registration = registrations_.at(connection.peer->device_id);
        registration.state = PendingState::WaitingCode;
        registration.expires_at = now_ms / 1000 + 300;
        if (connection.online) REQUIRE(connection.server->notify(RegisterEmailConfirmed{registration.id, registration.expires_at}).ok());
        pump();
    }
    // Stav registrace zarizeni v ulozisti (napr. kod uz prosel, ale odpoved se ztratila).
    void setRegistrationState(const DeviceId& device_id, PendingState state) {
        StoredRegistration& registration = registrations_.at(device_id);
        registration.state = state;
        if (state == PendingState::WaitingAccountInit) registration.user_id = text("user_id");
    }
    // Stav zadosti o pridani zarizeni v ulozisti (napr. A uz schvalil, B vysledek nedostalo).
    void setPairingState(const DeviceId& device_id, PendingState state, const std::vector<uint8_t>& signed_list = {},
                         const std::vector<uint8_t>& wrapped_user_key = {}) {
        StoredPairing* pairing = pairingOfDevice(device_id);
        REQUIRE(pairing != nullptr);
        pairing->state = state;
        if (!signed_list.empty()) pairing->signed_list = signed_list;
        if (!wrapped_user_key.empty()) pairing->wrapped_user_key = wrapped_user_key;
    }
    void expireRegistration(Connection& connection) {
        const Id16 id = registrations_.at(connection.peer->device_id).id;
        registrations_.erase(connection.peer->device_id);
        if (connection.online) REQUIRE(connection.server->notify(RegisterExpired{id}).ok());
        pump();
    }
    // Zadost o pridani vyprsela: vysledek novemu zarizeni a rozhodnuti pocitacum.
    void expirePairing(const Id16& pairing_id) {
        const StoredPairing pairing = pairings_.at(pairing_id);
        pairings_.erase(pairing_id);
        for (Connection* connection : order_) {
            if (!connection->online) continue;
            if (connection->peer->device_id == pairing.device_id) {
                REQUIRE(connection->server->notify(DeviceAddResult{pairing_id, DeviceAddOutcome::Expired, {}, {}}).ok());
            } else if (connection->server->userId() == pairing.user_id && pairing.state == PendingState::WaitingApproval &&
                       connection->peer->info.device_class == DeviceClass::Computer) {
                REQUIRE(connection->server->notify(DeviceAddResolved{pairing_id, DeviceAddOutcome::Expired, std::nullopt}).ok());
            }
        }
        pump();
    }
    // Rozesle zdrzena oznameni.
    void release() {
        hold = false;
        std::deque<std::function<void()>> held = std::move(held_);
        held_.clear();
        for (const std::function<void()>& action : held) action();
        pump();
    }
    // Oznameni vsem registrovanym spojenim uctu (krome `except`).
    void notifyAccount(const std::string& user_id, const Notification& notification, const Connection* except = nullptr) {
        for (Connection* connection : order_) {
            if (connection == except || !connection->online || connection->server->userId() != user_id) continue;
            const Status sent = connection->server->notify(notification);
            REQUIRE_MESSAGE(sent.ok(), errorText(sent));
        }
    }
    bool hasPairing(const Id16& pairing_id) const { return pairings_.count(pairing_id) != 0; }
    bool hasRegistration(const DeviceId& device_id) const { return registrations_.count(device_id) != 0; }

    // Zaznam toku ve tvaru control-flows.json (bez pole value).
    io::Json snapshot() {
        io::Json flow = io::Json::object();
        flow["connections"] = io::Json::object();
        flow["log"] = io::Json::object();
        for (Connection* connection : order_) {
            collect(*connection);
            io::Json messages = io::Json::array();
            for (const WireMessage& message : connection->wire) {
                messages.push_back({{"from", message.outgoing ? "device" : "relay"}, {"cbor", ap_test::toHex(message.plaintext)}});
            }
            flow["connections"][connection->name] = std::move(messages);
            flow["log"][connection->peer->name] = logJson(connection->peer->log);
        }
        flow["log"]["relay"] = logJson(log);
        return flow;
    }

private:
    static io::Json logJson(const ap_test::EventLog& log) {
        io::Json entries = io::Json::array();
        for (const ap_test::LoggedEvent& event : log.events) {
            entries.push_back({{"channel", event.channel}, {"level", event.level}, {"message", event.message}});
        }
        return entries;
    }

    void collect(Connection& connection) {
        for (ClientEvent& event : connection.client->takeEvents()) connection.events.push_back(std::move(event));
        for (WireMessage& message : connection.client->takeWireMessages()) connection.wire.push_back(std::move(message));
    }

    void offline(Connection& connection) { connection.online = false; }

    static void setList(StoredAccount& account, const std::vector<uint8_t>& signed_list) {
        const auto envelope = identity::decodeSignedDeviceList(signed_list);
        REQUIRE(envelope.ok());
        auto list = identity::parseDeviceList(envelope.value().list_bytes);
        REQUIRE(list.ok());
        account.signed_list = signed_list;
        account.hash = identity::deviceListHash(envelope.value().list_bytes).value();
        account.list = list.take();
    }

    StoredAccount* accountOfDevice(const DeviceId& device_id) {
        for (auto& [user_id, account] : accounts_) {
            for (const identity::DeviceEntry& entry : account.list.devices) {
                if (entry.device_id == device_id) return &account;
            }
        }
        return nullptr;
    }

    StoredPairing* pairingOfDevice(const DeviceId& device_id) {
        for (auto& [id, pairing] : pairings_) {
            if (pairing.device_id == device_id) return &pairing;
        }
        return nullptr;
    }

    void later(std::function<void()> action) {
        if (hold) {
            held_.push_back(std::move(action));
        } else {
            action();
        }
    }

    void complete(Connection& connection, const ServerCommand& command, const CommandResult& result) {
        const Status status = connection.server->complete(command.id, result, now_ms);
        REQUIRE_MESSAGE(status.ok(), commandName(command.body) << ": " << errorText(status));
    }

    void handle(Connection& connection, const ServerCommand& command) {
        const std::string name = commandName(command.body);
        commands.push_back(name);
        ControlServer& server = *connection.server;
        const DeviceId device_id = server.isAuthenticated() ? server.deviceId() : DeviceId{};
        if (const auto forced = override_next.find(name); forced != override_next.end()) {
            const CommandResult result = forced->second;
            override_next.erase(forced);
            return complete(connection, command, result);
        }
        CommandResult result;
        const uint64_t now = now_ms / 1000;

        if (const auto* lookup = std::get_if<LookupDevice>(&command.body)) {
            if (lookup->realm != text("realm")) {
                result.status = CommandStatus::RealmUnknown;
                return complete(connection, command, result);
            }
            if (const StoredAccount* account = accountOfDevice(device_id)) {
                result.account = ServerAccount{account->user_id, account->user_public_key, account->signed_list};
            }
            if (const auto found = registrations_.find(device_id); found != registrations_.end()) {
                Pending pending;
                pending.kind = PendingKind::Registration;
                pending.id = found->second.id;
                pending.state = found->second.state;
                pending.expires_at = found->second.expires_at;
                if (pending.state == PendingState::WaitingAccountInit) pending.user_id = found->second.user_id;
                result.pending = pending;
            } else if (const StoredPairing* pairing = pairingOfDevice(device_id)) {
                Pending pending;
                pending.kind = PendingKind::DeviceAdd;
                pending.id = pairing->id;
                pending.state = pairing->state;
                pending.expires_at = pairing->expires_at;
                if (pairing->state == PendingState::WaitingApproval || pairing->state == PendingState::Approved) {
                    pending.user_public_key = accounts_.at(pairing->user_id).user_public_key;
                }
                if (pairing->state == PendingState::Approved) {
                    pending.device_list = pairing->signed_list;
                    pending.wrapped_user_key = pairing->wrapped_user_key;
                }
                result.pending = pending;
            }
            if (pending_override.has_value() && connection.peer->device_id == pending_override_device) {
                result.pending = pending_override;
            }
            return complete(connection, command, result);
        }
        if (const auto* store = std::get_if<StoreDeviceList>(&command.body)) {
            StoredAccount& account = accounts_.at(store->user_id);
            if (account.hash != store->held_list_hash) {
                result.status = CommandStatus::StaleList;
            } else {
                setList(account, store->signed_device_list);
            }
            return complete(connection, command, result);
        }
        if (const auto* ready = std::get_if<SessionReady>(&command.body)) {
            // Predchozi spojeni tehoz zarizeni konci s duvodem replaced.
            for (Connection* other : order_) {
                if (other != &connection && other->online && other->peer == connection.peer) {
                    other->server->close(ByeReason::Replaced);
                    other->online = false;
                }
            }
            connection.online = true;
            if (ready->finished_device_add.has_value()) pairings_.erase(*ready->finished_device_add);
            complete(connection, command, result);
            if (ready->list_changed) {
                const StoredAccount& account = accounts_.at(ready->user_id);
                notifyAccount(account.user_id, DeviceListUpdate{account.signed_list}, &connection);
            }
            return;
        }
        if (const auto* start = std::get_if<StartRegistration>(&command.body)) {
            StoredRegistration registration;
            registration.id = id16("registration_id");
            registration.device_id = device_id;
            registration.email = start->email;
            registration.expires_at = now + 1800;
            registrations_[device_id] = registration;
            if (StoredPairing* pairing = pairingOfDevice(device_id)) pairings_.erase(pairing->id);
            result.id = registration.id;
            result.registration_code = text("registration_code");
            result.expires_at = registration.expires_at;
            return complete(connection, command, result);
        }
        if (const auto* verify = std::get_if<VerifyRegistrationCode>(&command.body)) {
            const auto found = registrations_.find(device_id);
            if (found == registrations_.end() || found->second.id != verify->registration_id) {
                result.status = CommandStatus::Expired;
            } else if (verify->totp_code != text("registration_totp")) {
                result.status = CommandStatus::BadCode;
                result.email = found->second.email;
            } else {
                found->second.state = PendingState::WaitingAccountInit;
                found->second.user_id = text("user_id");
                result.user_id = found->second.user_id;
                result.email = found->second.email;
            }
            return complete(connection, command, result);
        }
        if (const auto* create = std::get_if<CreateAccount>(&command.body)) {
            const auto found = registrations_.find(device_id);
            if (found == registrations_.end()) {
                result.status = CommandStatus::Expired;
                return complete(connection, command, result);
            }
            StoredAccount account;
            account.user_id = create->user_id;
            account.email = found->second.email;
            account.user_public_key = create->user_public_key;
            setList(account, create->signed_device_list);
            result.email = account.email;
            result.account_reset = account_reset;
            accounts_[account.user_id] = std::move(account);
            registrations_.erase(found);
            return complete(connection, command, result);
        }
        if (std::holds_alternative<CancelRegistration>(command.body)) {
            registrations_.erase(device_id);
            return complete(connection, command, result);
        }
        if (const auto* start = std::get_if<StartDeviceAdd>(&command.body)) {
            StoredPairing pairing;
            pairing.id = pairings_.count(id16("pairing_id")) != 0 ? id16("pairing_id_2") : id16("pairing_id");
            pairing.device_id = device_id;
            pairing.signing_key = start->signing_key;
            pairing.key_agreement_key = start->key_agreement_key;
            pairing.key_agreement_signature = start->key_agreement_signature;
            pairing.device_name = start->device_name;
            pairing.device_class = start->device_class;
            pairing.email = start->email;
            pairing.address = connection.peer->address;
            pairing.requested_at = now;
            pairing.expires_at = now + 300;
            pairing.commit = start->commit;
            registrations_.erase(device_id);
            result.id = pairing.id;
            result.expires_at = pairing.expires_at;
            pairings_[pairing.id] = std::move(pairing);
            return complete(connection, command, result);
        }
        if (const auto* verify = std::get_if<VerifyDeviceAddCode>(&command.body)) {
            const auto found = pairings_.find(verify->pairing_id);
            const StoredAccount* account = this->account();
            if (found == pairings_.end()) {
                result.status = CommandStatus::Expired;
                return complete(connection, command, result);
            }
            StoredPairing& pairing = found->second;
            result.email = pairing.email;
            if (account == nullptr || account->email != pairing.email || verify->totp_code != text("device_add_totp")) {
                result.status = CommandStatus::BadCode;
                return complete(connection, command, result);
            }
            // Zadost ma kdo schvalit jen tehdy, kdyz je aspon jeden pocitac uctu pripojeny.
            std::vector<Connection*> approvers;
            for (Connection* other : order_) {
                if (other->online && other->server->userId() == account->user_id &&
                    other->peer->info.device_class == DeviceClass::Computer) {
                    approvers.push_back(other);
                }
            }
            result.user_id = account->user_id;
            if (approvers.empty()) {
                result.status = CommandStatus::PeerOffline;
                return complete(connection, command, result);
            }
            pairing.user_id = account->user_id;
            pairing.state = PendingState::WaitingApproval;
            result.user_public_key = account->user_public_key;
            complete(connection, command, result);
            DeviceAddPending pending;
            pending.pairing_id = pairing.id;
            pending.device_name = pairing.device_name;
            pending.device_class = pairing.device_class;
            pending.signing_key = pairing.signing_key;
            pending.key_agreement_key = pending_key_agreement_key.value_or(pairing.key_agreement_key);
            pending.key_agreement_signature = pairing.key_agreement_signature;
            pending.requested_at = pairing.requested_at;
            pending.expires_at = pairing.expires_at;
            pending.client_address = pairing.address;
            pending.commit = pairing.commit;
            for (Connection* approver : approvers) {
                // Zadost se zavazkem dostane jen spojeni verze 2 (offerNotification vrati false u verze 1).
                const Result<bool> sent = approver->server->offerNotification(pending);
                REQUIRE_MESSAGE(sent.ok(), errorText(sent.error()));
                if (sent.value()) ++pending_delivered;
            }
            return;
        }
        if (const auto* approve = std::get_if<ApproveDeviceAdd>(&command.body)) {
            const auto found = pairings_.find(approve->pairing_id);
            StoredAccount& account = accounts_.at(approve->user_id);
            result.email = account.email;
            if (found == pairings_.end()) {
                result.status = CommandStatus::Expired;
            } else if (found->second.state != PendingState::WaitingApproval) {
                result.status = CommandStatus::AlreadyResolved;
            } else if (account.hash != approve->held_list_hash) {
                result.status = CommandStatus::StaleList;
            }
            if (result.status != CommandStatus::Ok) return complete(connection, command, result);
            StoredPairing& pairing = found->second;
            setList(account, approve->signed_device_list);
            pairing.state = PendingState::Approved;
            pairing.signed_list = approve->signed_device_list;
            pairing.wrapped_user_key = approve->wrapped_user_key;
            complete(connection, command, result);
            const StoredPairing  resolved = pairing;
            const std::string    user_id = account.user_id;
            const DeviceId       approver = device_id;
            const Connection*    origin = &connection;
            later([this, resolved, user_id, approver, origin] {
                for (Connection* other : order_) {
                    if (!other->online) continue;
                    if (other->peer->device_id == resolved.device_id) {
                        REQUIRE(other->server->notify(DeviceAddResult{resolved.id, DeviceAddOutcome::Approved, resolved.signed_list,
                                                                     resolved.wrapped_user_key}).ok());
                    } else if (other != origin && other->server->userId() == user_id) {
                        if (other->peer->info.device_class == DeviceClass::Computer) {
                            REQUIRE(other->server->notify(DeviceAddResolved{resolved.id, DeviceAddOutcome::Approved, approver}).ok());
                        }
                        REQUIRE(other->server->notify(DeviceListUpdate{resolved.signed_list}).ok());
                    }
                }
            });
            return;
        }
        if (const auto* reject = std::get_if<RejectDeviceAdd>(&command.body)) {
            const auto found = pairings_.find(reject->pairing_id);
            result.email = accounts_.at(reject->user_id).email;
            if (found == pairings_.end()) {
                result.status = CommandStatus::Expired;
            } else if (found->second.state != PendingState::WaitingApproval) {
                result.status = CommandStatus::AlreadyResolved;
            }
            if (result.status != CommandStatus::Ok) return complete(connection, command, result);
            found->second.state = PendingState::Rejected;
            complete(connection, command, result);
            const StoredPairing resolved = found->second;
            const std::string   user_id = reject->user_id;
            const DeviceId      approver = device_id;
            const Connection*   origin = &connection;
            later([this, resolved, user_id, approver, origin] {
                for (Connection* other : order_) {
                    if (!other->online) continue;
                    if (other->peer->device_id == resolved.device_id) {
                        REQUIRE(other->server->notify(DeviceAddResult{resolved.id, DeviceAddOutcome::Rejected, {}, {}}).ok());
                    } else if (other != origin && other->server->userId() == user_id &&
                               other->peer->info.device_class == DeviceClass::Computer) {
                        REQUIRE(other->server->notify(DeviceAddResolved{resolved.id, DeviceAddOutcome::Rejected, approver}).ok());
                    }
                }
            });
            return;
        }
        if (const auto* open = std::get_if<OpenSession>(&command.body)) {
            Connection* target = nullptr;
            for (Connection* other : order_) {
                if (other->online && other->peer->device_id == open->target_device_id && other->server->userId() == open->user_id) {
                    target = other;
                }
            }
            if (target == nullptr) {
                result.status = CommandStatus::PeerOffline;
            } else if (target->peer->info.role == DeviceRole::Client && open->application != "chat" && open->application != "direct") {
                result.status = CommandStatus::NotAllowed;
            }
            if (result.status != CommandStatus::Ok) return complete(connection, command, result);
            result.id = id16("session_id");
            result.session_token = hexArray<32>(world.at("caller_token"));
            result.leg_node = text("leg_node");
            complete(connection, command, result);
            IncomingSession incoming;
            incoming.session_id = result.id;
            incoming.from_device_id = device_id;
            incoming.application = open->application;
            incoming.session_token = hexArray<32>(world.at("target_token"));
            incoming.leg_node = result.leg_node;
            REQUIRE(target->server->notify(incoming).ok());
            return;
        }
        if (handleVersion2(connection, command, device_id)) return;
        if (handleVersion4(connection, command, device_id)) return;
        if (std::holds_alternative<GroupEdgesSyncCmd>(command.body)) {
            CommandResult edges_result;   // ne `result`: zakryla by vysledek prikazu vyse (MSVC C4456)
            edges_result.status = group_edges_status;
            REQUIRE(connection.server->complete(command.id, edges_result, now_ms).ok());
            return;
        }
        // invite_fetch: pevny box a ucet tvurce (verze 4 ho jadro relay vyzaduje).
        if (std::holds_alternative<InviteFetchCmd>(command.body)) {
            CommandResult fetch_result;   // ne `result` (MSVC C4456)
            fetch_result.invite_box = invite_fetch_box;
            fetch_result.expires_in = 300;
            fetch_result.invite_peer_user_id = invite_peer_user_id;
            const Status completed = connection.server->complete(command.id, fetch_result, now_ms);
            if (!completed.ok()) invite_fetch_refusals.push_back(completed.message);
            return;
        }
        // Pozvanky (jen invite_done a invite_status; verze 3 = box vysledku): relay si box zapamatuje.
        if (const auto* invite_done = std::get_if<InviteDoneCmd>(&command.body)) {
            invite_done_boxes.push_back(invite_done->box);
            REQUIRE(connection.server->complete(command.id, CommandResult{}, now_ms).ok());
            return;
        }
        if (std::holds_alternative<InviteStatusCmd>(command.body)) {
            CommandResult status_result;   // ne `result` (MSVC C4456)
            status_result.invite_outcome = InviteOutcome::Done;
            if (!invite_done_boxes.empty() && invite_done_boxes.back()) status_result.invite_box = *invite_done_boxes.back();
            REQUIRE(connection.server->complete(command.id, status_result, now_ms).ok());
            return;
        }
        if (std::holds_alternative<RefreshPresence>(command.body)) {
            ++presence_refreshes;
            return;
        }
        if (std::holds_alternative<CloseTransport>(command.body)) {
            offline(connection);
            return;
        }
        FAIL("unexpected command " << name);
    }

    // Verze 4: pridani zarizeni vazane na ucet (relay jen predava; overuje automat a zarizeni).
    bool handleVersion4(Connection& connection, const ServerCommand& command, const DeviceId& device_id) {
        CommandResult result;
        const auto online = [&](const DeviceId& wanted) -> Connection* {
            for (Connection* other : order_) {
                if (other->online && other->peer->device_id == wanted) return other;
            }
            return nullptr;
        };
        if (const auto* account = std::get_if<DeviceAddAccountCmd>(&command.body)) {
            const auto found = pairings_.find(account->pairing_id);
            Connection* target = found != pairings_.end() ? online(found->second.device_id) : nullptr;
            if (found == pairings_.end()) result.status = CommandStatus::Expired;
            else if (found->second.bound_to != device_id) result.status = CommandStatus::NotAllowed;
            else if (target == nullptr) result.status = CommandStatus::PeerOffline;
            complete(connection, command, result);
            if (result.status != CommandStatus::Ok) return true;
            last_sealed_account = account->sealed;
            REQUIRE(target->server->notify(DeviceAddAccountDelivered{account->pairing_id,
                                                                     account_override.value_or(account->sealed)}).ok());
            return true;
        }
        if (const auto* signed_key = std::get_if<DeviceAddSignedCmd>(&command.body)) {
            const auto found = pairings_.find(signed_key->pairing_id);
            Connection* approver = found != pairings_.end() && found->second.bound_to.has_value()
                                       ? online(*found->second.bound_to)
                                       : nullptr;
            if (found == pairings_.end()) result.status = CommandStatus::Expired;
            else if (approver == nullptr) result.status = CommandStatus::PeerOffline;
            complete(connection, command, result);
            if (result.status != CommandStatus::Ok) return true;
            found->second.key_agreement_signature = signed_key->key_agreement_signature;
            REQUIRE(approver->server->notify(DeviceAddSignature{
                signed_key->pairing_id, signature_override.value_or(signed_key->key_agreement_signature)}).ok());
            return true;
        }
        return false;
    }

    // Verze 2: parovani se zavazkem, push a offline schranka (jako v provozu: stav sdileny mezi spojenimi).
    bool handleVersion2(Connection& connection, const ServerCommand& command, const DeviceId& device_id) {
        CommandResult result;
        if (const auto* challenge = std::get_if<DeviceAddChallengeCmd>(&command.body)) {
            const auto found = pairings_.find(challenge->pairing_id);
            if (found == pairings_.end()) {
                result.status = CommandStatus::Expired;
            } else if (found->second.state != PendingState::WaitingApproval ||
                       (found->second.bound_to.has_value() && *found->second.bound_to != device_id)) {
                result.status = CommandStatus::AlreadyResolved;
            }
            Connection* target = nullptr;
            if (result.status == CommandStatus::Ok) {
                for (Connection* other : order_) {
                    if (other->online && other->peer->device_id == found->second.device_id) target = other;
                }
                if (target == nullptr) result.status = CommandStatus::PeerOffline;
            }
            if (result.status != CommandStatus::Ok) {
                complete(connection, command, result);
                return true;
            }
            found->second.bound_to = device_id;   // v provozu atomicky (SET NX)
            complete(connection, command, result);
            REQUIRE(target->server->notify(DeviceAddChallenged{challenge->pairing_id, challenge->nonce_a}).ok());
            for (Connection* other : order_) {
                if (other == &connection || !other->online || other->server->userId() != challenge->user_id) continue;
                const Result<bool> sent = other->server->offerNotification(DeviceAddClaimed{challenge->pairing_id, device_id});
                REQUIRE(sent.ok());
            }
            return true;
        }
        if (const auto* reveal = std::get_if<DeviceAddRevealCmd>(&command.body)) {
            const auto found = pairings_.find(reveal->pairing_id);
            Connection* approver = nullptr;
            if (found != pairings_.end() && found->second.bound_to.has_value()) {
                for (Connection* other : order_) {
                    if (other->online && other->peer->device_id == *found->second.bound_to) approver = other;
                }
            }
            if (found == pairings_.end()) result.status = CommandStatus::Expired;
            else if (approver == nullptr) result.status = CommandStatus::PeerOffline;
            complete(connection, command, result);
            if (result.status != CommandStatus::Ok) return true;
            // Test: relay podstrci jine nonce_b (schvalujici zarizeni pak zavazek odmitne).
            REQUIRE(approver->server->notify(DeviceAddRevealed{reveal->pairing_id, reveal_override.value_or(reveal->nonce_b)}).ok());
            return true;
        }
        if (const auto* push = std::get_if<PushRegisterCmd>(&command.body)) {
            push_tokens[push->device_id] = push->token;
            complete(connection, command, result);
            return true;
        }
        if (const auto* unpush = std::get_if<PushUnregisterCmd>(&command.body)) {
            push_tokens.erase(unpush->device_id);
            complete(connection, command, result);
            return true;
        }
        if (const auto* put = std::get_if<MailboxPutCmd>(&command.body)) {
            std::deque<MailboxItem>& box = mailboxes[put->target_device_id];
            size_t bytes = put->box.size();
            size_t from_sender = 1;
            for (const MailboxItem& item : box) {
                bytes += item.box.size();
                from_sender += item.from_device_id == put->from_device_id ? 1 : 0;
            }
            if (box.size() + 1 > mailbox_max_items || bytes > kMailboxMaxBytesPerDevice ||
                from_sender > kMailboxMaxItemsPerSender) {
                result.status = CommandStatus::MailboxFull;
                complete(connection, command, result);
                return true;
            }
            MailboxItem item;
            item.item_id[0] = static_cast<uint8_t>(++mailbox_counter);
            item.from_device_id = put->from_device_id;
            item.box = put->box;
            item.stored_at = now_ms / 1000;
            item.expires_at = item.stored_at + put->expires_in;
            box.push_back(item);
            result.mailbox_item_id = item.item_id;
            result.expires_at = item.expires_at;
            complete(connection, command, result);
            bool delivered = false;
            for (Connection* other : order_) {
                if (!other->online || other->peer->device_id != put->target_device_id) continue;
                const Result<bool> sent = other->server->offerNotification(MailboxAvailable{static_cast<uint32_t>(box.size())});
                REQUIRE(sent.ok());
                delivered = delivered || sent.value();
            }
            if (!delivered && push_tokens.count(put->target_device_id) != 0) ++push_wakes;   // relay: audit push_wake
            return true;
        }
        if (const auto* fetch = std::get_if<MailboxFetchCmd>(&command.body)) {
            const std::deque<MailboxItem>& box = mailboxes[fetch->device_id];
            for (size_t index = 0; index < box.size() && index < fetch->max_items; ++index) result.mailbox_items.push_back(box[index]);
            result.mailbox_more = box.size() > result.mailbox_items.size();
            complete(connection, command, result);
            return true;
        }
        if (const auto* ack = std::get_if<MailboxAckCmd>(&command.body)) {
            std::deque<MailboxItem>& box = mailboxes[ack->device_id];
            for (const MailboxItemId& id : ack->item_ids) {
                box.erase(std::remove_if(box.begin(), box.end(), [&](const MailboxItem& item) { return item.item_id == id; }),
                          box.end());
            }
            complete(connection, command, result);
            return true;
        }
        return false;
    }

public:
    // Verze 2 (stav relay pro testy).
    std::vector<std::optional<std::vector<uint8_t>>> invite_done_boxes;   // box kazdeho invite_done v poradi
    std::vector<uint8_t> invite_fetch_box = std::vector<uint8_t>(48, 0x5A);            // box_a pro invite_fetch
    std::string          invite_peer_user_id = "u_00112233445566778899aabbccddeeff";   // ucet tvurce pro invite_fetch
    std::vector<std::string> invite_fetch_refusals;   // chyby ControlServer::complete u invite_fetch
    CommandStatus                            group_edges_status = CommandStatus::Ok;   // odpoved na group_edges_sync
    size_t                                   pending_delivered = 0;   // device_add_pending dorucene schvalovatelum
    std::optional<secure::PairingNonce>      reveal_override;
    // Verze 4, zlovolny relay: podstrci novemu zarizeni jiny zapeceteny ucet / schvalujicimu jiny podpis.
    std::optional<std::vector<uint8_t>>      account_override;
    std::optional<crypto::P256Signature>     signature_override;
    // Verze 4: zapeceteny ucet z posledniho device_add_account (testy zlovolneho relay ho prehravaji).
    std::vector<uint8_t>                     last_sealed_account;
    std::map<DeviceId, std::string>          push_tokens;
    std::map<DeviceId, std::deque<MailboxItem>> mailboxes;
    size_t                                   mailbox_max_items = kMailboxMaxItemsPerDevice;
    size_t                                   mailbox_counter = 0;
    size_t                                   push_wakes = 0;
    size_t presence_refreshes = 0;
    // Test: relay v hello zarizeni `pending_override_device` vrati tento pending (napr. jine parovani).
    std::optional<Pending>               pending_override;
    DeviceId                             pending_override_device{};
    // Test: relay podstrci v device_add_pending jiny dohodovy klic (podpis pak neplati).
    std::optional<crypto::P256PublicKey> pending_key_agreement_key;

private:
    std::vector<uint8_t>                             service_private_key_;
    std::map<std::string, std::unique_ptr<Peer>>     peers_;
    std::map<std::string, std::unique_ptr<Connection>> connections_;
    std::vector<Connection*>                         order_;
    std::map<std::string, StoredAccount>             accounts_;
    std::map<DeviceId, StoredRegistration>           registrations_;
    std::map<Id16, StoredPairing>                    pairings_;
    std::deque<std::function<void()>>                held_;
};

// Porovna zaznam toku s vektorem control-flows.json.
inline void checkFlow(const io::Json& fixture, const std::string& name, const io::Json& actual) {
    const io::Json* expected = nullptr;
    for (const io::Json& flow : fixture.at("flows")) {
        if (flow.at("name").get<std::string>() == name) expected = &flow;
    }
    REQUIRE_MESSAGE(expected != nullptr, "flow not in control-flows.json: " << name);
    CAPTURE(name);
    for (const auto& [connection, messages] : expected->at("connections").items()) {
        CAPTURE(connection);
        REQUIRE(actual.at("connections").contains(connection));
        const io::Json& got = actual.at("connections").at(connection);
        for (size_t index = 0; index < std::min(messages.size(), got.size()); ++index) {
            CAPTURE(index);
            CHECK(got.at(index).at("from").get<std::string>() == messages.at(index).at("from").get<std::string>());
            CHECK(got.at(index).at("cbor").get<std::string>() == messages.at(index).at("cbor").get<std::string>());
        }
        CHECK(got.size() == messages.size());
    }
    CHECK(actual.at("connections").size() == expected->at("connections").size());
    for (const auto& [writer, entries] : expected->at("log").items()) {
        CAPTURE(writer);
        REQUIRE(actual.at("log").contains(writer));
        const io::Json& got = actual.at("log").at(writer);
        for (size_t index = 0; index < std::min(entries.size(), got.size()); ++index) {
            CAPTURE(index);
            CHECK(got.at(index).at("message").get<std::string>() == entries.at(index).at("message").get<std::string>());
            CHECK(got.at(index).at("channel").get<std::string>() == entries.at(index).at("channel").get<std::string>());
            CHECK(got.at(index).at("level").get<std::string>() == entries.at(index).at("level").get<std::string>());
        }
        CHECK(got.size() == entries.size());
        if (got.size() > entries.size()) {
            for (size_t index = entries.size(); index < got.size(); ++index) MESSAGE("extra: " << got.at(index).at("message").get<std::string>());
        }
    }
    CHECK(actual.at("log").size() == expected->at("log").size());
}

}  // namespace control_test
