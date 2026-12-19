// @component ap_control
// @purpose   Implementace DeviceSession: token nohy, ap obal nad DeviceChannel, udalosti relace, radne zavreni a log e2e_closed.
// @depends   crypto, ap_events
// @thread    any
#include <ithaca/ap/control/device_session.h>

#include <ithaca/ap/events/event.h>
#include <ithaca/crypto/secret_bytes.h>

#include <algorithm>
#include <utility>

namespace ithaca::ap::control {

namespace {

// Minimalni port pro meziuctovou relaci (same_account = false): overi jen konkretni
// (device_id, signing_public_key) z registru kontaktu a nikdy neposila vlastni seznam.
class ContactPeerPort final : public secure::DeviceListPort {
public:
    ContactPeerPort(DeviceId peer_device_id, crypto::P256PublicKey peer_signing_key)
        : peer_device_id_(peer_device_id), peer_signing_key_(peer_signing_key) {}

    secure::ListState    listState() const override { return secure::ListState{}; }
    std::vector<uint8_t> signedDeviceList() const override { return {}; }
    bool                 acceptPeerList(ByteView) override { return false; }
    bool                 isMember(const DeviceId& device_id, const crypto::P256PublicKey& signing_key) const override {
        return device_id == peer_device_id_ && signing_key == peer_signing_key_;
    }

private:
    DeviceId              peer_device_id_{};
    crypto::P256PublicKey peer_signing_key_{};
};

}  // namespace

using events::EventId;
using events::Field;

const char* sessionRoleName(SessionRole role) noexcept { return role == SessionRole::Caller ? "caller" : "target"; }

const char* sessionEventName(const SessionEvent& event) noexcept {
    constexpr const char* kNames[] = {"session_opened", "session_failed", "session_closed", "device_list_changed"};
    return kNames[event.index()];
}

DeviceSession::~DeviceSession() { crypto::secureZero(session_token_.data(), session_token_.size()); }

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
    } else if (!config.signed_device_list.empty() || config.same_account) {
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
    if (session->keeper_ != nullptr) session->keeper_changes_ = session->keeper_->changeCount();

    secure::DeviceListPort* channel_port = session->keeper_;
    if (!config.same_account) {
        if (!config.peer_signing_key.has_value()) {
            return makeError(ErrorCode::InvalidArgument, "session: peer_signing_key is required when same_account is false");
        }
        session->peer_port_ = std::make_unique<ContactPeerPort>(config.peer_device_id, *config.peer_signing_key);
        channel_port = session->peer_port_.get();
    }

    secure::DeviceChannel::Config channel;
    channel.role = config.role == SessionRole::Caller ? secure::HandshakeRole::Initiator : secure::HandshakeRole::Responder;
    channel.peer_device_id = config.peer_device_id;
    channel.session_id = config.session_id;
    channel.application = config.application;
    channel.device_keys = config.device_keys;
    channel.device_list = channel_port;
    channel.random = config.random;
    channel.logger = config.logger;
    channel.protocol_versions = config.protocol_versions;
    channel.handshake_timeout_ms = config.handshake_timeout_ms;
    channel.same_account = config.same_account;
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
    if (keeper_ != nullptr && keeper_->changeCount() != keeper_changes_) {
        // Protejsek dorucil novejsi seznam; plati, i kdyz relace hned potom selze (napr. peer_unknown).
        keeper_changes_ = keeper_->changeCount();
        emit(SessionDeviceListChanged{keeper_->signedList(), keeper_->list().version});
    }
    if (state_ == State::Handshake && channel_->wasOpen()) {
        state_ = State::Open;
        emit(SessionOpened{channel_->peerDeviceId()});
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
        crypto::secureZero(session_token_.data(), session_token_.size());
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
