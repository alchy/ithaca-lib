// @component ap_control
// @purpose   Implementace DeviceSession: token nohy, ap obal nad DeviceChannel, udalosti relace, radne zavreni a log e2e_closed.
// @depends   ap_events, ap_secure
// @thread    any
#include <ithaca/ap/control/device_session.h>

#include <ithaca/ap/events/event.h>
#include <ithaca/ap/secure/fingerprint.h>

#include <algorithm>
#include <utility>

namespace ithaca::ap::control {

using events::EventId;
using events::Field;

const char* sessionRoleName(SessionRole role) noexcept { return role == SessionRole::Caller ? "caller" : "target"; }

const char* sessionEventName(const SessionEvent& event) noexcept {
    constexpr const char* kNames[] = {"session_opened", "session_failed", "session_closed", "device_list_changed"};
    return kNames[event.index()];
}

DeviceSession::~DeviceSession() { session_token_.fill(0); }

Result<std::unique_ptr<DeviceSession>> DeviceSession::create(const Config& config, uint64_t now_ms) {
    if (config.device_keys == nullptr) return makeError(ErrorCode::InvalidArgument, "session: device_keys are required");

    std::unique_ptr<DeviceSession> session(new DeviceSession());
    session->role_ = config.role;
    session->session_id_ = config.session_id;
    session->session_token_ = config.session_token;
    session->leg_node_ = config.leg_node;
    session->logger_ = config.logger;

    if (config.device_list != nullptr) {
        session->keeper_ = config.device_list;
    } else {
        // Seznam z konfigurace je driv prijaty seznam tohoto zarizeni: znovu projde pravidly, bez logu.
        session->own_keeper_ = std::make_unique<identity::DeviceListKeeper>(config.account, nullptr);
        const Result<identity::ListVerdict> verdict =
            session->own_keeper_->accept(config.signed_device_list, identity::ListSource::Local);
        if (!verdict.ok()) return verdict.error();
        if (verdict.value() != identity::ListVerdict::Accepted) {
            return makeError(ErrorCode::InvalidArgument, "session: held device list of the account is not valid");
        }
        session->own_keeper_->setLogger(config.logger);
        session->keeper_ = session->own_keeper_.get();
    }
    session->keeper_changes_ = session->keeper_->changeCount();

    const bool contact = !config.contact_user_id.empty();
    if (contact) {
        if (config.contacts == nullptr || config.application.empty()) {
            return makeError(ErrorCode::InvalidArgument, "session: a contact session needs the contact registry and the application");
        }
        const std::optional<identity::ContactRecord> record = config.contacts->find(config.contact_user_id);
        if (!record.has_value()) return makeError(ErrorCode::NotFound, "session: no such contact");
        const Result<secure::Fingerprint> fingerprint = secure::userKeyFingerprint(record->user_public_key);
        if (!fingerprint.ok()) return fingerprint.error();
        session->peer_account_ = PeerAccount{false, record->user_id, fingerprint.value()};
        session->contact_port_ = std::make_unique<identity::ContactPeerPort>(*config.contacts, config.contact_user_id);
    } else {
        const identity::Account& own = session->keeper_->account();
        const Result<secure::Fingerprint> fingerprint = secure::userKeyFingerprint(own.user_public_key);
        if (!fingerprint.ok()) return fingerprint.error();
        session->peer_account_ = PeerAccount{true, own.user_id, fingerprint.value()};
    }

    secure::DeviceChannel::Config channel;
    channel.application = config.application;
    channel.contact = session->contact_port_.get();
    channel.role = config.role == SessionRole::Caller ? secure::HandshakeRole::Initiator : secure::HandshakeRole::Responder;
    channel.peer_device_id = config.peer_device_id;
    channel.session_id = config.session_id;
    channel.device_keys = config.device_keys;
    channel.device_list = session->keeper_;
    channel.random = config.random;
    channel.logger = config.logger;
    channel.protocol_versions = config.protocol_versions;
    channel.handshake_timeout_ms = config.handshake_timeout_ms;
    Result<std::unique_ptr<secure::DeviceChannel>> created = secure::DeviceChannel::create(channel, now_ms);
    if (!created.ok()) return created.error();
    session->channel_ = created.take();
    session->collect();
    return session;
}

const DeviceId& DeviceSession::deviceId() const noexcept { return channel_->ownDeviceId(); }
const DeviceId& DeviceSession::peerDeviceId() const noexcept { return channel_->peerDeviceId(); }

void DeviceSession::emit(SessionEvent event) { events_.push_back(std::move(event)); }

void DeviceSession::collect() {
    const std::vector<uint8_t> bytes = channel_->takeOutput();
    output_.insert(output_.end(), bytes.begin(), bytes.end());
    const std::vector<uint8_t> data = channel_->takeReceived();
    received_.insert(received_.end(), data.begin(), data.end());
    bytes_received_ += data.size();
}

// Konec overene relace: stav, udalost a zaznam e2e_closed.
void DeviceSession::finishOpen(CloseReason reason, bool clean) {
    state_ = State::Closed;
    if (logger_ != nullptr) {
        (void)events::writeEvent(*logger_, EventId::E2eClosed,
                                 {Field::bytes(session_id_),
                                  Field::text(role_ == SessionRole::Caller ? "init" : "resp"),
                                  Field::bytes(channel_->peerDeviceId()), Field::text(closeReasonName(reason)),
                                  Field::boolean(clean)});
    }
    emit(SessionClosed{reason, clean});
}

// Po kazdem kroku obalu: vystup, prijaty seznam, prechody stavu (v poradi, v jakem nastaly).
void DeviceSession::afterChannel() {
    collect();
    if (keeper_->changeCount() != keeper_changes_) {
        // Protejsek dorucil novejsi seznam; plati, i kdyz relace hned potom selze (napr. peer_unknown).
        keeper_changes_ = keeper_->changeCount();
        emit(SessionDeviceListChanged{keeper_->signedList(), keeper_->list().version, {}});
    }
    if (contact_port_ != nullptr && contact_port_->changeCount() != contact_changes_) {
        contact_changes_ = contact_port_->changeCount();
        emit(SessionDeviceListChanged{contact_port_->signedList(), contact_port_->version(), contact_port_->userId()});
    }
    if (state_ == State::Handshake && channel_->wasOpen()) {
        state_ = State::Open;
        emit(SessionOpened{channel_->peerDeviceId(), peer_account_.own ? std::string() : peer_account_.user_id});
    }
    if (state_ == State::Closed || channel_->state() != secure::ChannelState::Closed) return;
    if (state_ == State::Handshake) {
        state_ = State::Closed;
        emit(SessionFailed{channel_->failure(), CloseReason::None});
        return;
    }
    if (channel_->closedByPeer()) return finishOpen(CloseReason::Peer, true);
    finishOpen(channel_->failure() == secure::HandshakeFailure::DecryptFailed ? CloseReason::DecryptFailed
                                                                              : CloseReason::ProtocolViolation,
               false);
}

Status DeviceSession::receive(ByteView bytes, uint64_t now_ms) {
    if (state_ == State::Closed) return okStatus();   // bajty po konci relace se zahazuji
    const Status status = channel_->receive(bytes, now_ms);
    afterChannel();
    return status;
}

std::vector<uint8_t> DeviceSession::takeOutput() {
    if (!token_taken_) {
        // Token jde sam: prvni binarni zprava WebSocketu nohy ma presne 32 B.
        token_taken_ = true;
        std::vector<uint8_t> token(session_token_.begin(), session_token_.end());
        session_token_.fill(0);
        return token;
    }
    return std::exchange(output_, {});
}

std::vector<uint8_t> DeviceSession::takeOutput(size_t max_bytes) {
    if (!token_taken_ || max_bytes == 0 || output_.size() <= max_bytes) return takeOutput();
    const auto split = output_.begin() + static_cast<std::ptrdiff_t>(max_bytes);
    std::vector<uint8_t> part(output_.begin(), split);
    output_.erase(output_.begin(), split);
    return part;
}

void DeviceSession::tick(uint64_t now_ms) {
    if (state_ != State::Handshake) return;
    (void)channel_->checkTimeout(now_ms);
    afterChannel();
}

uint64_t DeviceSession::nextWakeMs() const noexcept {
    return state_ == State::Handshake ? channel_->deadlineMs() + 1 : 0;
}

void DeviceSession::transportClosed(CloseReason reason) {
    if (state_ == State::Closed) return;
    const bool handshake = state_ == State::Handshake;
    channel_->transportClosed();   // v handshaku zapise e2e_handshake_failed (closed)
    collect();
    output_.clear();
    if (handshake) {
        state_ = State::Closed;
        emit(SessionFailed{secure::HandshakeFailure::Closed, reason});
        return;
    }
    finishOpen(reason, false);
}

Status DeviceSession::send(ByteView data) {
    if (state_ != State::Open) return makeError(ErrorCode::InvalidArgument, "session is not open");
    const Status status = channel_->send(data);
    if (status.ok()) bytes_sent_ += data.size();
    afterChannel();
    return status;
}

std::vector<uint8_t> DeviceSession::takeReceived() { return std::exchange(received_, {}); }

void DeviceSession::transportClosed(CloseReason reason, uint64_t now_ms) {
    (void)now_ms;
    transportClosed(reason);
}

void DeviceSession::close(uint64_t now_ms) {
    (void)now_ms;
    close();
}

void DeviceSession::close() {
    if (state_ == State::Closed) return;
    if (state_ == State::Handshake) {
        channel_->transportClosed();
        output_.clear();
        state_ = State::Closed;
        emit(SessionFailed{secure::HandshakeFailure::Closed, CloseReason::Local});
        return;
    }
    const Status status = channel_->close();
    collect();
    finishOpen(CloseReason::Local, status.ok());
}

std::vector<SessionEvent> DeviceSession::takeEvents() { return std::exchange(events_, {}); }

}  // namespace ithaca::ap::control
