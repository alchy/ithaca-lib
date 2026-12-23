// @component ap_connection
// @purpose   Implementace ridiciho spojeni: handler vlakna spojeni nad automatem ControlClient, fronta udalosti, sledovani uctu mezi spojenimi, log transportu.
// @depends   ap_transport
// @thread    any
#include <ithaca/ap/connection/control_connection.h>

#include <ithaca/ap/transport/websocket_link.h>

#include <chrono>
#include <future>
#include <utility>

namespace ithaca::ap::connection {

namespace {

using events::EventId;
using events::Field;

constexpr size_t kMessageChunk = 65536;   // proud obalu se deli do zprav WebSocketu po nejvys 64 KiB

control::CloseReason reasonOf(transport::LinkCloseCause cause) noexcept {
    switch (cause) {
        case transport::LinkCloseCause::Local:             return control::CloseReason::Local;
        case transport::LinkCloseCause::Peer:              return control::CloseReason::Peer;
        case transport::LinkCloseCause::Network:           return control::CloseReason::Network;
        case transport::LinkCloseCause::ProtocolViolation: return control::CloseReason::ProtocolViolation;
    }
    return control::CloseReason::Network;
}

template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};
template <class... Ts>
Overloaded(Ts...) -> Overloaded<Ts...>;

}  // namespace

const char* controlConnectionEventName(const ControlConnectionEvent& event) noexcept {
    return std::visit(Overloaded{[](const LinkConnecting&) { return "link_connecting"; },
                                 [](const LinkOpened&) { return "link_opened"; },
                                 [](const LinkConnectFailed&) { return "link_connect_failed"; },
                                 [](const LinkDisconnected&) { return "link_closed"; },
                                 [](const RetryScheduled&) { return "retry_scheduled"; },
                                 [](const ConnectionStopped&) { return "connection_stopped"; },
                                 [](const control::ClientEvent& inner) { return control::clientEventName(inner); }},
                      event);
}

ControlConnection::ControlConnection(Config config) : config_(std::move(config)) {
    account_ = config_.client.account;
    contact_peers_ = config_.client.contact_peers;
}

Result<std::unique_ptr<ControlConnection>> ControlConnection::open(Config config) {
    // Konfiguraci automatu overi zkusebni zalozeni - chyba se ma vratit hned, ne az z vlakna.
    std::optional<control::DeviceId> probed_device_id;
    if (config.has_primary_service_key) {
        const Result<std::unique_ptr<control::ControlClient>> probe = [&] {
            control::ControlClient::Config quiet = config.client;
            quiet.logger = nullptr;
            return control::ControlClient::create(quiet, transport::systemNowMs());
        }();
        if (!probe.ok()) return probe.error();
        probed_device_id = probe.value()->deviceId();
    }
    if (!config.opener) {
        if (config.relay.host.empty()) return makeError(ErrorCode::InvalidArgument, "relay address is empty");
        config.opener = transport::webSocketOpener(config.relay, std::string(transport::kControlPath), config.transport);
    }
    if (config.secondary_relay.has_value() || config.secondary_opener) {
        if (config.secondary_relay.has_value() && !config.relay.host.empty() && !config.secondary_relay->host.empty() &&
            config.relay.sameEndpoint(*config.secondary_relay)) {
            return makeError(ErrorCode::InvalidArgument, "secondary relay must not have the same address as primary relay");
        }
        if (!config.secondary_service_key.has_value()) {
            return makeError(ErrorCode::InvalidArgument, "secondary relay requires its own pinned service key");
        }
        if (*config.secondary_service_key == crypto::X25519PublicKey{}) {
            return makeError(ErrorCode::InvalidArgument, "secondary relay service key must not be all zeros");
        }
        if (config.has_primary_service_key &&
            crypto::constantTimeEqual(*config.secondary_service_key, config.client.service_key)) {
            return makeError(ErrorCode::VerificationFailed, "secondary relay must not share the primary service key");
        }
        // Zkusebni zalozeni automatu i se sekundarnim klicem.
        const Result<std::unique_ptr<control::ControlClient>> secondary_probe = [&] {
            control::ControlClient::Config quiet = config.client;
            quiet.service_key = *config.secondary_service_key;
            quiet.logger = nullptr;
            return control::ControlClient::create(quiet, transport::systemNowMs());
        }();
        if (!secondary_probe.ok()) return secondary_probe.error();
        if (!probed_device_id.has_value()) probed_device_id = secondary_probe.value()->deviceId();
        if (!config.secondary_opener) {
            if (!config.secondary_relay.has_value() || config.secondary_relay->host.empty()) {
                return makeError(ErrorCode::InvalidArgument, "secondary relay address is empty");
            }
            config.secondary_opener =
                transport::webSocketOpener(*config.secondary_relay, std::string(transport::kControlPath), config.transport);
        }
    }
    if (!probed_device_id.has_value()) {
        return makeError(ErrorCode::InvalidArgument, "primary service key is missing");
    }
    std::unique_ptr<ControlConnection> connection(new ControlConnection(std::move(config)));
    if (connection->account_.has_value()) {
        connection->state_.user_id = connection->account_->user_id;
        connection->state_.signed_device_list = connection->account_->signed_device_list;
    }
    connection->state_.device_id = *probed_device_id;
    if (connection->config_.initial_secondary && connection->config_.secondary_opener) {
        connection->active_role_ = transport::RelayRole::Secondary;
        connection->state_.active_relay = transport::RelayRole::Secondary;
    }
    transport::LinkHandler& handler = *connection;   // soukroma dedicnost: prevod jen uvnitr tridy
    if (connection->config_.secondary_opener) {
        connection->runner_ = std::make_unique<transport::LinkRunner>(
            connection->config_.opener, connection->config_.secondary_opener, handler, connection->config_.reconnect,
            connection->config_.failover, connection->config_.initial_secondary);
    } else {
        connection->runner_ = std::make_unique<transport::LinkRunner>(connection->config_.opener, handler, connection->config_.reconnect);
    }
    const Status started = connection->runner_->start();
    if (!started.ok()) return started;
    return connection;
}

ControlConnection::~ControlConnection() {
    close();
    runner_.reset();
}

void ControlConnection::close() {
    if (closed_.exchange(true)) return;
    runner_->requestStop();
    runner_->join();
}

void ControlConnection::reconnectNow() noexcept {
    if (runner_ != nullptr) runner_->reconnectNow();
}

std::vector<ControlConnectionEvent> ControlConnection::waitEvents(int timeout_ms) {
    std::unique_lock<std::mutex> lock(mutex_);
    const auto ready = [&] { return !events_.empty() || state_.link == LinkPhase::Stopped; };
    if (timeout_ms < 0) {
        changed_.wait(lock, ready);
    } else if (timeout_ms > 0) {
        changed_.wait_for(lock, std::chrono::milliseconds(timeout_ms), ready);
    }
    std::vector<ControlConnectionEvent> taken;
    taken.swap(events_);
    return taken;
}

ControlConnection::State ControlConnection::state() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

// ---- Fronta udalosti a stav (vlakno spojeni) ---------------------------------------------------------

void ControlConnection::push(ControlConnectionEvent event) {
    std::lock_guard<std::mutex> lock(mutex_);
    events_.push_back(std::move(event));
    changed_.notify_all();
}

void ControlConnection::publish(LinkPhase phase) {
    std::lock_guard<std::mutex> lock(mutex_);
    state_.link = phase;
    refreshStateLocked();
    changed_.notify_all();
}

// Stav z automatu do kopie pro aplikaci; vola se se zamcenym mutex_.
void ControlConnection::refreshStateLocked() {
    state_.attempt = attempt_;
    state_.close_reason = last_close_reason_;
    state_.active_relay = active_role_;
    state_.pin_mismatch = pin_mismatch_;
    if (client_ != nullptr) {
        state_.client = client_->state();
        state_.registered = client_->isRegistered();
        state_.device_id = client_->deviceId();
        if (client_->isRegistered()) state_.user_id = client_->userId();
        const identity::DeviceListKeeper* keeper = client_->deviceList();
        if (keeper != nullptr && keeper->hasList()) {
            state_.device_list_version = keeper->list().version;
            state_.signed_device_list = keeper->signedList();
        }
    } else {
        state_.client = control::ControlClient::State::Closed;
    }
}

void ControlConnection::logEvent(EventId id, std::initializer_list<Field> fields) {
    if (config_.client.logger != nullptr) (void)events::writeEvent(*config_.client.logger, id, fields);
}

// Vybere udalosti automatu, zapamatuje si z nich ucet pro dalsi spojeni a preda je aplikaci.
// Stav se obnovi pod stejnym zamkem, pod kterym se udalosti zaradi do fronty: aplikace, ktera po
// udalosti (napr. hello_completed) hned cte state(), uz vidi stav odpovidajici te udalosti.
void ControlConnection::collect() {
    if (client_ == nullptr) return;
    std::vector<control::ClientEvent> taken = client_->takeEvents();
    // Jmeno pro dalsi `hello` po vypadku: automat ho po renameDevice tohoto zarizeni drzi, a kdyz relay
    // zmenu nepotvrdi (i pri konci spojeni), vrati puvodni - kopie spojeni ho jen prebira.
    config_.client.device_info.device_name = client_->deviceInfo().device_name;
    if (taken.empty()) return;
    for (const control::ClientEvent& event : taken) {
        std::visit(Overloaded{[&](const control::HelloCompleted& hello) {
                                  established_ = true;
                                  if (hello.registration_lost) account_.reset();
                              },
                              [&](const control::RegistrationCompleted& done) {
                                  account_ = control::ClientAccount{done.user_id, done.user_public_key, done.signed_device_list,
                                                                    done.wrapped_user_key};
                              },
                              [&](const control::DeviceAddCompleted& done) {
                                  account_ = control::ClientAccount{done.user_id, done.user_public_key, done.signed_device_list,
                                                                    done.wrapped_user_key};
                              },
                              [&](const control::DeviceListChanged& changed) {
                                  if (account_.has_value()) account_->signed_device_list = changed.signed_device_list;
                              },
                              [](const auto&) {}},
                   event);
    }
    std::lock_guard<std::mutex> lock(mutex_);
    refreshStateLocked();
    for (control::ClientEvent& event : taken) events_.push_back(ControlConnectionEvent(std::move(event)));
    changed_.notify_all();
}

// ---- transport::LinkHandler (vlakno spojeni) ---------------------------------------------------------

const transport::RelayAddress& ControlConnection::activeRelay() const noexcept {
    if (active_role_ == transport::RelayRole::Secondary && config_.secondary_relay.has_value()) {
        return *config_.secondary_relay;
    }
    return config_.relay;
}

void ControlConnection::relayRoleChanged(transport::RelayRole role) {
    active_role_ = role;
    std::lock_guard<std::mutex> lock(mutex_);
    state_.active_relay = role;
}

void ControlConnection::linkConnecting(int attempt) {
    if (!thread_announced_) {
        thread_announced_ = true;
        if (config_.thread_hook) config_.thread_hook(true);
    }
    attempt_ = attempt;
    established_ = false;
    logEvent(EventId::ControlConnecting, {Field::text(activeRelay().display()), Field::integer(static_cast<uint64_t>(attempt))});
    publish(LinkPhase::Connecting);
    push(LinkConnecting{attempt});
}

void ControlConnection::linkConnectFailed(int attempt, transport::ConnectFailure failure, const Error& error) {
    logEvent(EventId::ControlConnectFailed, {Field::text(activeRelay().display()), Field::integer(static_cast<uint64_t>(attempt)),
                                             Field::text(transport::connectFailureName(failure))});
    push(LinkConnectFailed{attempt, failure, errorText(error)});
}

Status ControlConnection::linkOpened(int attempt, const std::string& description, uint64_t now_ms) {
    // Popis linky nese pouzitou proxy ("via proxy host:port, TLSv1.3").
    std::string proxy = "none";
    if (description.rfind("via proxy ", 0) == 0) proxy = description.substr(10, description.find(',') == std::string::npos ? std::string::npos : description.find(',') - 10);
    logEvent(EventId::ControlConnected, {Field::text(activeRelay().display()), Field::integer(static_cast<uint64_t>(attempt)), Field::text(proxy)});
    control::ControlClient::Config client = config_.client;
    if (active_role_ == transport::RelayRole::Secondary) {
        if (!config_.secondary_service_key.has_value()) {
            last_close_reason_ = control::CloseReason::Local;
            push(LinkOpened{attempt, description});
            return makeError(ErrorCode::VerificationFailed, "secondary relay has no pinned service key");
        }
        client.service_key = *config_.secondary_service_key;
    } else if (!config_.has_primary_service_key) {
        if (!config_.resolve_primary_service_key) {
            last_close_reason_ = control::CloseReason::Local;
            push(LinkOpened{attempt, description});
            return makeError(ErrorCode::InvalidArgument, "primary relay has no service key");
        }
        Result<crypto::X25519PublicKey> resolved = config_.resolve_primary_service_key();
        if (!resolved.ok()) {
            if (resolved.error().code == ErrorCode::VerificationFailed) {
                pin_mismatch_ = true;
                last_close_reason_ = control::CloseReason::HandshakeFailed;
            }
            push(LinkOpened{attempt, description});
            return resolved.error();
        }
        config_.client.service_key = resolved.value();
        config_.has_primary_service_key = true;
        client.service_key = resolved.value();
    }
    client.account = account_;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        client.contact_peers = contact_peers_;
    }
    Result<std::unique_ptr<control::ControlClient>> created = control::ControlClient::create(client, now_ms);
    if (!created.ok()) {
        // Ucet z minuleho spojeni automat neprijal - bez neho by zarizeni vypadalo neregistrovane;
        // spojeni se zavre a dal se nezkousi (duvod Local).
        last_close_reason_ = control::CloseReason::Local;
        push(LinkOpened{attempt, description});
        return created.error();
    }
    client_ = created.take();
    last_close_reason_ = control::CloseReason::None;
    open_.store(true);
    publish(LinkPhase::Open);
    push(LinkOpened{attempt, description});
    return okStatus();
}

void ControlConnection::linkMessage(transport::ByteView message, uint64_t now_ms) {
    if (client_ == nullptr) return;
    const bool   was_handshake = client_->state() == control::ControlClient::State::Handshake;
    const Status status = client_->receive(message, now_ms);   // selhani obalu = automat Closed (udalost ConnectionClosed)
    if (was_handshake && !status.ok() && status.code == ErrorCode::VerificationFailed &&
        client_->handshakeFailure() == secure::HandshakeFailure::DecryptFailed) {
        pin_mismatch_ = true;
    }
    collect();
    publish(LinkPhase::Open);
}

void ControlConnection::takeOutput(std::vector<std::vector<uint8_t>>& messages) {
    if (client_ == nullptr) return;
    collect();   // i udalosti z operaci aplikace
    const std::vector<uint8_t> bytes = client_->takeOutput();
    for (size_t offset = 0; offset < bytes.size(); offset += kMessageChunk) {
        const size_t size = std::min(kMessageChunk, bytes.size() - offset);
        messages.emplace_back(bytes.begin() + static_cast<std::ptrdiff_t>(offset),
                              bytes.begin() + static_cast<std::ptrdiff_t>(offset + size));
    }
}

uint64_t ControlConnection::nextWakeMs() { return client_ != nullptr ? client_->nextWakeMs() : 0; }

void ControlConnection::tick(uint64_t now_ms) {
    if (client_ == nullptr) return;
    client_->tick(now_ms);
    collect();
    publish(LinkPhase::Open);
}

bool ControlConnection::finished() { return client_ == nullptr || client_->state() == control::ControlClient::State::Closed; }

void ControlConnection::stopRequested(uint64_t) {
    if (client_ == nullptr) return;
    client_->close();   // `bye` s duvodem shutdown
    collect();
}

void ControlConnection::linkClosed(const transport::LinkClosed& closed, uint64_t) {
    open_.store(false);
    control::CloseReason reason = last_close_reason_;
    if (client_ != nullptr) {
        if (client_->state() != control::ControlClient::State::Closed) client_->transportClosed(reasonOf(closed.cause));
        collect();
        reason = client_->closeReason();
        client_.reset();
    }
    if (reason == control::CloseReason::None) reason = reasonOf(closed.cause);
    last_close_reason_ = reason;
    wants_reconnect_ = !pin_mismatch_ && reason != control::CloseReason::Local &&
                       reason != control::CloseReason::ByeReplaced && reason != control::CloseReason::ByeRevoked;
    // HandshakeFailed nema v katalogu hodnotu close_reason - do logu jde duvod konce linky.
    const char* name = control::closeReasonName(reason);
    if (name[0] == '\0') name = control::closeReasonName(reasonOf(closed.cause));
    logEvent(EventId::ControlDisconnected, {Field::text(activeRelay().display()), Field::text(name)});
    publish(LinkPhase::Waiting);
    push(LinkDisconnected{closed.cause, closed.code, reason, closed.detail});
}

bool ControlConnection::wasEstablished() { return established_; }

bool ControlConnection::wantsReconnect() { return wants_reconnect_; }

void ControlConnection::retryScheduled(int attempt, int base_delay_ms, int delay_ms) {
    logEvent(EventId::ControlRetryScheduled,
             {Field::integer(static_cast<uint64_t>(attempt)), Field::integer(static_cast<uint64_t>(base_delay_ms / 1000))});
    publish(LinkPhase::Waiting);
    push(RetryScheduled{attempt, delay_ms});
}

void ControlConnection::runnerStopped() {
    open_.store(false);
    client_.reset();
    // Nejdriv stav, pak udalost: kdo po udalosti cte state(), vidi uz Stopped.
    publish(LinkPhase::Stopped);
    push(ConnectionStopped{});
    if (thread_announced_ && config_.thread_hook) config_.thread_hook(false);
}

// ---- Operace (libovolne vlakno) ---------------------------------------------------------------------

Status ControlConnection::call(const std::function<Status(control::ControlClient&, uint64_t)>& operation) {
    const auto notOpen = [] { return makeError(ErrorCode::Io, "control connection is not open"); };
    if (!open_.load() || runner_ == nullptr) return notOpen();
    if (runner_->isRunnerThread()) return makeError(ErrorCode::Busy, "operation called from the connection thread");
    std::promise<Status> promise;
    std::future<Status>  result = promise.get_future();
    const bool posted = runner_->post([&] {
        if (client_ == nullptr) {
            promise.set_value(notOpen());
            return;
        }
        Status status = operation(*client_, transport::systemNowMs());
        collect();
        publish(LinkPhase::Open);
        promise.set_value(std::move(status));
    });
    if (!posted) return notOpen();
    return result.get();
}

Status ControlConnection::setOwnDeviceName(std::string_view name) {
    const std::string value(name);
    // Na vlakne spojeni: s automatem pres nej (collect jmeno prevezme), bez nej jen do konfigurace
    // pro pristi automat.
    const auto apply = [this, &value](uint64_t now) -> Status {
        if (client_ != nullptr) {
            Status status = client_->setOwnDeviceName(value, now);
            collect();
            return status;
        }
        if (account_.has_value()) return makeError(ErrorCode::InvalidArgument, "device has an account: use renameDevice");
        control::DeviceInfo info = config_.client.device_info;
        info.device_name = value;
        if (!control::validDeviceInfo(info)) return makeError(ErrorCode::InvalidArgument, "device name is outside the schema");
        config_.client.device_info.device_name = value;
        return okStatus();
    };
    if (closed_.load() || runner_ == nullptr) return makeError(ErrorCode::Io, "control connection is stopped");
    if (runner_->isRunnerThread()) return makeError(ErrorCode::Busy, "operation called from the connection thread");
    std::promise<Status> promise;
    std::future<Status>  result = promise.get_future();
    if (!runner_->post([&] { promise.set_value(apply(transport::systemNowMs())); })) {
        return makeError(ErrorCode::Io, "control connection is stopped");
    }
    return result.get();
}

Status ControlConnection::startRegistration(std::string_view email) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.startRegistration(email, now); });
}
Status ControlConnection::confirmRegistration(std::string_view totp_code) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.confirmRegistration(totp_code, now); });
}
Status ControlConnection::cancelRegistration() {
    return call([&](control::ControlClient& client, uint64_t now) { return client.cancelRegistration(now); });
}
Status ControlConnection::startDeviceAdd(std::string_view email) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.startDeviceAdd(email, now); });
}
Status ControlConnection::confirmDeviceAdd(std::string_view totp_code) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.confirmDeviceAdd(totp_code, now); });
}
Status ControlConnection::confirmPairingCode() {
    return call([&](control::ControlClient& client, uint64_t now) { return client.confirmPairingCode(now); });
}
Status ControlConnection::discardDeviceAdd() {
    return call([&](control::ControlClient& client, uint64_t now) { return client.discardDeviceAdd(now); });
}
Status ControlConnection::approveDeviceAdd(const control::Id16& pairing_id) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.approveDeviceAdd(pairing_id, now); });
}
Status ControlConnection::rejectDeviceAdd(const control::Id16& pairing_id) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.rejectDeviceAdd(pairing_id, now); });
}
Status ControlConnection::connect(const control::DeviceId& target_device_id, std::string_view application) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.connect(target_device_id, application, now); });
}
void ControlConnection::setContactPeers(std::vector<control::ContactPeer> peers) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        contact_peers_ = std::move(peers);
    }
    if (runner_ != nullptr) {
        // Na vlaknu runneru cteme vzdy aktualni stav pod mutexem (ochrana proti soubeznemu prohozeni poradi).
        (void)runner_->post([this] {
            if (client_ == nullptr) return;
            std::vector<control::ContactPeer> snapshot;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                snapshot = contact_peers_;
            }
            client_->setContactPeers(std::move(snapshot));
        });
    }
}
Status ControlConnection::sendHello() {
    return call([&](control::ControlClient& client, uint64_t now) { return client.sendHello(now); });
}
Status ControlConnection::acceptPeerDeviceList(control::ByteView signed_device_list) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.acceptPeerDeviceList(signed_device_list, now); });
}

Status ControlConnection::revokeDevice(const control::DeviceId& device_id) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.revokeDevice(device_id, now); });
}
Status ControlConnection::renameDevice(const control::DeviceId& device_id, std::string_view name) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.renameDevice(device_id, name, now); });
}
Status ControlConnection::createInvite(const control::InviteHandle& handle, control::ByteView box) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.createInvite(handle, box, now); });
}
Status ControlConnection::cancelInvite(const control::InviteHandle& handle) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.cancelInvite(handle, now); });
}
Status ControlConnection::fetchInvite(const control::InviteHandle& handle) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.fetchInvite(handle, now); });
}
Status ControlConnection::acceptInvite(const control::InviteHandle& handle, control::ByteView box) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.acceptInvite(handle, box, now); });
}
Status ControlConnection::completeInvite(const control::InviteHandle& handle) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.completeInvite(handle, now); });
}

Status ControlConnection::completeInvite(const control::InviteHandle& handle, control::ByteView result_box) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.completeInvite(handle, result_box, now); });
}
Status ControlConnection::rejectInvite(const control::InviteHandle& handle) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.rejectInvite(handle, now); });
}
Status ControlConnection::queryInviteStatus(const control::InviteHandle& handle) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.queryInviteStatus(handle, now); });
}

// ---- Verze 2: parovani se zavazkem, push, offline schranka ------------------------------------------

Status ControlConnection::claimDeviceAdd(const control::Id16& pairing_id) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.claimDeviceAdd(pairing_id, now); });
}
Status ControlConnection::verifyPairingQr(const control::Id16& pairing_id, std::string_view qr_text) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.verifyPairingQr(pairing_id, qr_text, now); });
}
Status ControlConnection::confirmPairingSas(const control::Id16& pairing_id) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.confirmPairingSas(pairing_id, now); });
}
Status ControlConnection::registerPush(control::PushPlatform platform, std::string_view token) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.registerPush(platform, token, now); });
}
Status ControlConnection::unregisterPush() {
    return call([&](control::ControlClient& client, uint64_t now) { return client.unregisterPush(now); });
}
Status ControlConnection::putMailbox(const control::DeviceId& target_device_id, control::ByteView box, uint32_t expires_in) {
    return call([&](control::ControlClient& client, uint64_t now) {
        return client.putMailbox(target_device_id, box, expires_in, now);
    });
}
Status ControlConnection::fetchMailbox(uint32_t max_items) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.fetchMailbox(max_items, now); });
}
Status ControlConnection::ackMailbox(const std::vector<control::MailboxItemId>& item_ids) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.ackMailbox(item_ids, now); });
}
Status ControlConnection::removeContact(std::string_view peer_user_id) {
    return call([&](control::ControlClient& client, uint64_t now) { return client.removeContact(peer_user_id, now); });
}
Status ControlConnection::syncGroupEdges(std::string_view group_id, const std::vector<std::string>& member_user_ids,
                                         bool remove) {
    return call([&](control::ControlClient& client, uint64_t now) {
        return client.syncGroupEdges(group_id, member_user_ids, remove, now);
    });
}

template <typename Event>
Result<SessionConnection::Config> ControlConnection::sessionConfigFrom(const Event& event) {
    SessionConnection::Config session;
    const Status prepared = call([&](control::ControlClient& client, uint64_t) -> Status {
        Result<control::DeviceSession::Config> made = client.sessionConfig(event);
        if (!made.ok()) return made.error();
        session.session = made.take();
        // Aktivni relay cte atomicky vlakno spojeni spolu s konfiguraci relace (zadny data race na active_role_).
        session.relay = activeRelay();
        return okStatus();
    });
    if (!prepared.ok()) return prepared;
    // Uzel nohy prisel od relay: overit driv, nez se z nej slozi adresa.
    const Result<std::string> path = transport::legPath(session.session.leg_node);
    if (!path.ok()) return path.error();
    session.transport = config_.transport;
    session.transport.ping_interval_ms = 0;   // noha si nastavi vlastni keepalive
    session.thread_hook = config_.thread_hook;
    if (config_.leg_opener) session.opener = config_.leg_opener(session.session.leg_node);
    return session;
}

Result<SessionConnection::Config> ControlConnection::sessionConfig(const control::ConnectAccepted& accepted) {
    return sessionConfigFrom(accepted);
}

Result<SessionConnection::Config> ControlConnection::sessionConfig(const control::IncomingSessionReceived& incoming) {
    return sessionConfigFrom(incoming);
}

Result<std::unique_ptr<SessionConnection>> ControlConnection::openSession(const control::ConnectAccepted& accepted,
                                                                             const std::function<transport::LinkOpener(transport::LinkOpener)>& wrap) {
    Result<SessionConnection::Config> session = sessionConfigFrom(accepted);
    if (!session.ok()) return session.error();
    SessionConnection::Config config = session.take();
    config.wrap_opener = wrap;
    return SessionConnection::open(std::move(config));
}

Result<std::unique_ptr<SessionConnection>> ControlConnection::openSession(const control::IncomingSessionReceived& incoming,
                                                                             const std::function<transport::LinkOpener(transport::LinkOpener)>& wrap) {
    Result<SessionConnection::Config> session = sessionConfigFrom(incoming);
    if (!session.ok()) return session.error();
    SessionConnection::Config config = session.take();
    config.wrap_opener = wrap;
    return SessionConnection::open(std::move(config));
}

}  // namespace ithaca::ap::connection
