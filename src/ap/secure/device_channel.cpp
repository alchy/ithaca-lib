// @component ap_secure
// @purpose   Implementace ap obalu: Noise NN, overovaci ramce, vymena stavu seznamu, kontrola clenstvi a proud dat.
// @depends   ap_events
// @thread    any
#include <ithaca/ap/secure/device_channel.h>

#include "channel_support.h"

#include <ithaca/ap/events/event.h>
#include <ithaca/ap/secure/fingerprint.h>

#include <algorithm>
#include <utility>

namespace ithaca::ap::secure {

Result<std::unique_ptr<DeviceChannel>> DeviceChannel::create(const Config& config, uint64_t now_ms) {
    if (config.device_keys == nullptr || config.device_list == nullptr) {
        return makeError(ErrorCode::InvalidArgument, "ap envelope: device_keys or device_list is missing");
    }
    if (!validProtocolVersions(config.protocol_versions)) {
        return makeError(ErrorCode::InvalidArgument, "ap envelope: protocol_versions do not match the schema");
    }
    if (config.device_list->listState().version == 0) {
        return makeError(ErrorCode::InvalidArgument, "ap envelope: this device holds no device list");
    }
    if (config.contact != nullptr && config.application.empty()) {
        return makeError(ErrorCode::InvalidArgument, "ap envelope: a contact session needs the application name");
    }
    std::unique_ptr<DeviceChannel> channel(new DeviceChannel());
    channel->contact_ = config.contact;
    channel->role_ = config.role;
    channel->device_keys_ = config.device_keys;
    channel->device_list_ = config.device_list;
    channel->logger_ = config.logger;
    channel->protocol_versions_ = config.protocol_versions;
    channel->session_id_ = config.session_id;
    channel->peer_device_id_ = config.peer_device_id;
    channel->own_signing_key_ = config.device_keys->signingPublicKey();
    channel->deadline_ms_ = now_ms + config.handshake_timeout_ms;

    const Result<DeviceId> own_device_id = deviceIdOf(channel->own_signing_key_);
    if (!own_device_id.ok()) return own_device_id.error();
    channel->own_device_id_ = own_device_id.value();
    // Pred handshakem: protejsek nesmi byt toto zarizeni; jinak se spojeni neotevre.
    if (channel->own_device_id_ == channel->peer_device_id_) {
        return makeError(ErrorCode::VerificationFailed, "ap envelope: peer device id is this device");
    }

    RandomSource& random = config.random != nullptr ? *config.random : systemRandomSource();
    const Result<crypto::SecretBytes> ephemeral = detail::ephemeralPrivateKey(random);
    if (!ephemeral.ok()) return ephemeral.error();

    const bool initiator = config.role == HandshakeRole::Initiator;
    const std::vector<uint8_t> prologue = initiator
        ? detail::endToEndPrologue(channel->own_device_id_, channel->peer_device_id_, config.application)
        : detail::endToEndPrologue(channel->peer_device_id_, channel->own_device_id_, config.application);
    NoiseHandshake::Config noise;
    noise.pattern = NoisePattern::NN;
    noise.initiator = initiator;
    noise.prologue = prologue;
    noise.ephemeral_private_key = ephemeral.value().view();
    Result<NoiseHandshake> handshake = NoiseHandshake::create(noise);
    if (!handshake.ok()) return handshake.error();
    channel->handshake_.emplace(handshake.take());

    if (initiator) {
        // Volajici posila zpravu 1 hned, na nic neceka.
        const Result<std::vector<uint8_t>> message = channel->handshake_->writeMessage(ByteView());
        if (!message.ok()) return message.error();
        const Result<std::vector<uint8_t>> frame = encodeFrame(message.value());
        if (!frame.ok()) return frame.error();
        channel->output_ = frame.value();
    }

    if (channel->logger_ != nullptr) {
        (void)events::writeEvent(*channel->logger_, events::EventId::E2eHandshakeStarted,
                                 {events::Field::bytes(channel->session_id_),
                                  events::Field::text(handshakeRoleName(channel->role_)),
                                  events::Field::bytes(channel->peer_device_id_)});
    }
    return channel;
}

Status DeviceChannel::fail(HandshakeFailure failure, ErrorCode code, const char* message) {
    const bool during_handshake = state_ == ChannelState::Handshake;
    state_ = ChannelState::Closed;
    failure_ = failure;
    handshake_.reset();
    outgoing_ = FrameCipher();
    incoming_ = FrameCipher();
    assembler_.clear();
    output_.clear();   // zavrit bez odpovedi
    if (during_handshake && logger_ != nullptr) {
        (void)events::writeEvent(*logger_, events::EventId::E2eHandshakeFailed,
                                 {events::Field::bytes(session_id_), events::Field::text(handshakeRoleName(role_)),
                                  events::Field::bytes(peer_device_id_), events::Field::text(handshakeFailureName(failure))});
    }
    return makeError(code, std::string("ap envelope: ") + message);
}

Status DeviceChannel::queueFrame(ByteView plaintext) {
    const Result<std::vector<uint8_t>> frame = outgoing_.seal(plaintext);
    if (!frame.ok()) return fail(HandshakeFailure::Closed, frame.error().code, "frame could not be sealed");
    detail::appendBytes(output_, frame.value());
    return okStatus();
}

// Handshake Noise skoncil: sifry smeru a hned vlastni overovaci ramec (citac 0).
Status DeviceChannel::startTransport() {
    handshake_hash_ = handshake_->handshakeHash();
    Result<NoiseTransport> transport = handshake_->split();
    if (!transport.ok()) return fail(HandshakeFailure::Closed, transport.error().code, "handshake split failed");
    if (role_ == HandshakeRole::Initiator) {
        outgoing_ = FrameCipher(std::move(transport.value().initiator_to_responder));
        incoming_ = FrameCipher(std::move(transport.value().responder_to_initiator));
    } else {
        incoming_ = FrameCipher(std::move(transport.value().initiator_to_responder));
        outgoing_ = FrameCipher(std::move(transport.value().responder_to_initiator));
    }
    handshake_.reset();

    const Result<std::vector<uint8_t>> auth =
        detail::signedAuthFrame(*device_keys_, Envelope::EndToEnd, role_, handshake_hash_, protocol_versions_);
    if (!auth.ok()) return fail(HandshakeFailure::Closed, auth.error().code, "device key could not sign the handshake");
    phase_ = Phase::AuthFrame;
    return queueFrame(auth.value());
}

// Kontroly 1-5 overovaciho ramce protejsku; po nich odchazi vlastni stav seznamu (citac 1).
Status DeviceChannel::handleAuthFrame(ByteView plaintext) {
    AuthFrameExpectation expectation;
    expectation.envelope = Envelope::EndToEnd;
    expectation.peer_role = role_ == HandshakeRole::Initiator ? HandshakeRole::Responder : HandshakeRole::Initiator;
    expectation.handshake_hash = handshake_hash_;
    expectation.own_protocol_versions = protocol_versions_;
    expectation.own_signing_key = &own_signing_key_;
    expectation.expected_peer_device_id = &peer_device_id_;
    const Result<AuthFrameVerdict> verdict = checkAuthFrame(plaintext, expectation);
    if (!verdict.ok()) return fail(HandshakeFailure::Closed, verdict.error().code, "auth frame check failed inside the library");
    if (verdict.value().failure != HandshakeFailure::None) {
        return fail(verdict.value().failure, ErrorCode::VerificationFailed, handshakeFailureName(verdict.value().failure));
    }
    peer_signing_key_ = verdict.value().frame.signing_key;

    if (contact_ != nullptr) {
        // Mezi ucty: vlastni seznam jde protejsku vzdy, jeho seznam se ceka jako dalsi ramec.
        const std::vector<uint8_t> own_list = device_list_->signedDeviceList();
        if (own_list.empty() || own_list.size() > kFramePlaintextMax) {
            return fail(HandshakeFailure::Closed, ErrorCode::Internal, "own signed device list does not fit a frame");
        }
        phase_ = Phase::ContactList;
        return queueFrame(own_list);
    }

    own_list_state_ = device_list_->listState();
    const Result<std::vector<uint8_t>> state = encodeListStateFrame(own_list_state_);
    if (!state.ok()) return fail(HandshakeFailure::Closed, state.error().code, "own device list state is not usable");
    phase_ = Phase::ListState;
    return queueFrame(state.value());
}

// Stav seznamu protejsku: nic / rozdvojeni / cekat na jeho seznam / poslat svuj.
Status DeviceChannel::handleListState(ByteView plaintext) {
    const Result<ListState> peer = decodeListStateFrame(plaintext);
    if (!peer.ok()) return fail(HandshakeFailure::ListStateInvalid, ErrorCode::VerificationFailed, "list_state_frame is not valid");
    peer_list_state_ = peer.value();
    const ListState own = own_list_state_;
    if (!(device_list_->listState() == own)) {
        return fail(HandshakeFailure::Closed, ErrorCode::Busy, "own device list changed during the handshake");
    }

    const char* action = "none";
    if (peer_list_state_.version > own.version) action = "receive";
    if (peer_list_state_.version < own.version) action = "send";
    if (logger_ != nullptr) {
        (void)events::writeEvent(*logger_, events::EventId::DeviceListStateExchanged,
                                 {events::Field::bytes(session_id_), events::Field::integer(own.version),
                                  events::Field::integer(peer_list_state_.version), events::Field::text(action)});
    }

    if (peer_list_state_.version == own.version) {
        if (peer_list_state_.hash != own.hash) {
            return fail(HandshakeFailure::ListFork, ErrorCode::VerificationFailed, "same device list version with a different hash");
        }
        return completeHandshake();
    }
    if (peer_list_state_.version > own.version) {
        phase_ = Phase::PeerList;   // treti ramec protejsku je jeho seznam
        return okStatus();
    }
    // Vlastni verze je vyssi: treti ramec (citac 2) je vlastni seznam.
    const std::vector<uint8_t> signed_list = device_list_->signedDeviceList();
    if (signed_list.empty() || signed_list.size() > kFramePlaintextMax) {
        return fail(HandshakeFailure::Closed, ErrorCode::Internal, "own signed device list does not fit a frame");
    }
    const Status status = queueFrame(signed_list);
    if (!status.ok()) return status;
    return completeHandshake();
}

// Seznam protejsku s vyssi verzi: pravidla prijeti a shoda s ohlasenym stavem.
Status DeviceChannel::handlePeerList(ByteView plaintext) {
    if (!device_list_->acceptPeerList(plaintext)) {
        return fail(HandshakeFailure::ListRejected, ErrorCode::VerificationFailed, "peer device list was not accepted");
    }
    if (!(device_list_->listState() == peer_list_state_)) {
        return fail(HandshakeFailure::ListRejected, ErrorCode::VerificationFailed,
                    "peer device list does not match the announced version and hash");
    }
    return completeHandshake();
}

// Seznam kontaktu: pravidla prijeti proti pripnutemu klici, pak kontrola 6.
Status DeviceChannel::handleContactList(ByteView plaintext) {
    if (!contact_->acceptContactList(plaintext)) {
        return fail(HandshakeFailure::ListRejected, ErrorCode::VerificationFailed, "contact device list was not accepted");
    }
    return completeHandshake();
}

// Kontrola 6 proti seznamu, ktery strana drzi po vymene; pak jdou data aplikace.
Status DeviceChannel::completeHandshake() {
    const bool member = contact_ != nullptr ? contact_->isMember(peer_device_id_, peer_signing_key_)
                                            : device_list_->isMember(peer_device_id_, peer_signing_key_);
    if (!member) {
        return fail(HandshakeFailure::PeerUnknown, ErrorCode::VerificationFailed, "peer is not in the device list");
    }
    phase_ = Phase::Data;
    state_ = ChannelState::Open;
    was_open_ = true;
    if (logger_ != nullptr) {
        (void)events::writeEvent(*logger_, events::EventId::E2eHandshakeCompleted,
                                 {events::Field::bytes(session_id_), events::Field::text(handshakeRoleName(role_)),
                                  events::Field::bytes(peer_device_id_), events::Field::integer(kProtocolVersion)});
    }
    return okStatus();
}

Status DeviceChannel::handleMessage(ByteView message) {
    if (phase_ == Phase::Handshake) {
        const bool initiator = role_ == HandshakeRole::Initiator;
        const size_t expected = initiator ? detail::kHandshakeKeyAndTagSize : detail::kHandshakeKeyOnlySize;
        if (message.size() != expected) {
            return fail(HandshakeFailure::MessageLength, ErrorCode::Format, "handshake message has a wrong length");
        }
        const Result<std::vector<uint8_t>> payload = handshake_->readMessage(message);
        if (!payload.ok()) {
            if (payload.error().code == ErrorCode::VerificationFailed) {
                return fail(HandshakeFailure::DecryptFailed, ErrorCode::VerificationFailed, "handshake message does not verify");
            }
            return fail(HandshakeFailure::Closed, payload.error().code, "handshake failed inside the library");
        }
        if (!initiator) {
            const Result<std::vector<uint8_t>> reply = handshake_->writeMessage(ByteView());
            if (!reply.ok()) return fail(HandshakeFailure::Closed, reply.error().code, "handshake message 2 could not be written");
            const Result<std::vector<uint8_t>> frame = encodeFrame(reply.value());
            if (!frame.ok()) return fail(HandshakeFailure::Closed, frame.error().code, "handshake message 2 could not be framed");
            detail::appendBytes(output_, frame.value());
        }
        return startTransport();
    }

    // Zaviraci ramec (kap. 5.5): jen po overeni protejsku; data, ktera prisla pred nim, zustavaji
    // v takeReceived(), vsechno za nim se zahodi.
    if (phase_ == Phase::Data && message.size() == kClosingMessageSize) {
        const Status closing = incoming_.openClosing(message);
        if (!closing.ok()) {
            if (closing.code == ErrorCode::VerificationFailed) {
                return fail(HandshakeFailure::DecryptFailed, ErrorCode::VerificationFailed, "closing frame does not verify");
            }
            return fail(HandshakeFailure::Closed, closing.code, "closing frame could not be opened");
        }
        closed_by_peer_ = true;
        state_ = ChannelState::Closed;
        outgoing_ = FrameCipher();
        incoming_ = FrameCipher();
        assembler_.clear();
        output_.clear();
        return okStatus();
    }

    Result<std::vector<uint8_t>> plaintext = incoming_.open(message);
    if (!plaintext.ok()) {
        if (plaintext.error().code == ErrorCode::Format) {
            return fail(HandshakeFailure::MessageLength, ErrorCode::Format, "frame length is out of range");
        }
        return fail(HandshakeFailure::DecryptFailed, ErrorCode::VerificationFailed, "frame does not decrypt");
    }
    switch (phase_) {
        case Phase::AuthFrame: return handleAuthFrame(plaintext.value());
        case Phase::ListState: return handleListState(plaintext.value());
        case Phase::PeerList:  return handlePeerList(plaintext.value());
        case Phase::ContactList: return handleContactList(plaintext.value());
        default:
            detail::appendBytes(received_, plaintext.value());
            return okStatus();
    }
}

Status DeviceChannel::receive(ByteView bytes, uint64_t now_ms) {
    if (state_ == ChannelState::Closed) return makeError(ErrorCode::InvalidArgument, "ap envelope is closed");
    const Status timeout = checkTimeout(now_ms);
    if (!timeout.ok()) return timeout;
    assembler_.append(bytes);
    while (state_ != ChannelState::Closed) {
        const std::optional<std::vector<uint8_t>> message = assembler_.next();
        if (!message.has_value()) break;
        const Status status = handleMessage(*message);
        if (!status.ok()) return status;
    }
    return okStatus();
}

Status DeviceChannel::send(ByteView data) {
    if (state_ != ChannelState::Open) return makeError(ErrorCode::InvalidArgument, "ap envelope is not open");
    size_t position = 0;
    while (position < data.size()) {
        const size_t size = (std::min)(data.size() - position, kFramePlaintextMax);
        const Status status = queueFrame(data.subspan(position, size));
        if (!status.ok()) return status;
        position += size;
    }
    return okStatus();
}

Status DeviceChannel::close() {
    if (state_ != ChannelState::Open) return makeError(ErrorCode::InvalidArgument, "ap envelope is not open");
    const Result<std::vector<uint8_t>> frame = outgoing_.sealClosing();
    if (!frame.ok()) return fail(HandshakeFailure::Closed, frame.error().code, "closing frame could not be sealed");
    detail::appendBytes(output_, frame.value());   // zaviraci ramec jde za vsim, co ceka na odeslani
    closed_locally_ = true;
    state_ = ChannelState::Closed;
    outgoing_ = FrameCipher();
    incoming_ = FrameCipher();
    assembler_.clear();
    return okStatus();
}

std::vector<uint8_t> DeviceChannel::takeOutput() { return std::exchange(output_, {}); }

std::vector<uint8_t> DeviceChannel::takeReceived() { return std::exchange(received_, {}); }

Status DeviceChannel::checkTimeout(uint64_t now_ms) {
    if (state_ == ChannelState::Handshake && now_ms > deadline_ms_) {
        return fail(HandshakeFailure::Timeout, ErrorCode::Timeout, "peer was not verified within 30 seconds");
    }
    return okStatus();
}

void DeviceChannel::transportClosed() {
    if (state_ == ChannelState::Handshake) {
        (void)fail(HandshakeFailure::Closed, ErrorCode::Io, "transport closed during the handshake");
    } else if (state_ == ChannelState::Open) {
        state_ = ChannelState::Closed;
        outgoing_ = FrameCipher();
        incoming_ = FrameCipher();
        output_.clear();
    }
}

}  // namespace ithaca::ap::secure
