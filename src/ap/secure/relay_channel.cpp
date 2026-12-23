// @component ap_secure
// @purpose   Implementace obalu relay: automat zarizeni (Noise NK, overovaci ramec) a automat relay (kontroly 1, 4 a 5).
// @depends   ap_events
// @thread    any
#include <ithaca/ap/secure/relay_channel.h>

#include "channel_support.h"

#include <ithaca/ap/events/event.h>
#include <ithaca/ap/secure/auth_frame.h>
#include <ithaca/ap/secure/fingerprint.h>

#include <algorithm>
#include <utility>

namespace ithaca::ap::secure {

namespace {

Error closedError() { return makeError(ErrorCode::InvalidArgument, "relay envelope is closed"); }

}  // namespace

// ---- RelayChannelClient -------------------------------------------------------------------------

Result<std::unique_ptr<RelayChannelClient>> RelayChannelClient::create(const Config& config, uint64_t now_ms) {
    if (config.device_keys == nullptr) return makeError(ErrorCode::InvalidArgument, "relay envelope: device_keys is missing");
    if (!validProtocolVersions(config.protocol_versions)) {
        return makeError(ErrorCode::InvalidArgument, "relay envelope: protocol_versions do not match the schema");
    }
    std::unique_ptr<RelayChannelClient> channel(new RelayChannelClient());
    channel->device_keys_ = config.device_keys;
    channel->logger_ = config.logger;
    channel->protocol_versions_ = config.protocol_versions;
    channel->deadline_ms_ = now_ms + config.handshake_timeout_ms;

    const Result<Fingerprint> service_fingerprint = serviceKeyFingerprint(config.service_key);
    if (!service_fingerprint.ok()) return service_fingerprint.error();
    channel->service_key_fingerprint_ = service_fingerprint.value();
    const Result<DeviceId> device_id = deviceIdOf(config.device_keys->signingPublicKey());
    if (!device_id.ok()) return device_id.error();
    channel->device_id_ = device_id.value();

    RandomSource& random = config.random != nullptr ? *config.random : systemRandomSource();
    const Result<crypto::SecretBytes> ephemeral = detail::ephemeralPrivateKey(random);
    if (!ephemeral.ok()) return ephemeral.error();

    NoiseHandshake::Config noise;
    noise.pattern = NoisePattern::NK;
    noise.initiator = true;
    noise.prologue = detail::bytesOf(detail::kRelayPrologue);
    noise.ephemeral_private_key = ephemeral.value().view();
    noise.responder_static_key = config.service_key;
    Result<NoiseHandshake> handshake = NoiseHandshake::create(noise);
    if (!handshake.ok()) return handshake.error();
    channel->handshake_.emplace(handshake.take());

    const Result<std::vector<uint8_t>> message = channel->handshake_->writeMessage(ByteView());
    if (!message.ok()) return message.error();
    const Result<std::vector<uint8_t>> frame = encodeFrame(message.value());
    if (!frame.ok()) return frame.error();
    channel->output_ = frame.value();

    if (channel->logger_ != nullptr) {
        (void)events::writeEvent(*channel->logger_, events::EventId::RelayHandshakeStarted,
                                 {events::Field::bytes(channel->service_key_fingerprint_)});
    }
    return channel;
}

Status RelayChannelClient::fail(HandshakeFailure failure, ErrorCode code, const char* message) {
    const bool during_handshake = state_ == ChannelState::Handshake;
    state_ = ChannelState::Closed;
    failure_ = failure;
    handshake_.reset();
    outgoing_ = FrameCipher();
    incoming_ = FrameCipher();
    assembler_.clear();
    output_.clear();   // zavrit bez odpovedi
    if (during_handshake && logger_ != nullptr) {
        (void)events::writeEvent(*logger_, events::EventId::RelayHandshakeFailed,
                                 {events::Field::bytes(service_key_fingerprint_),
                                  events::Field::text(handshakeFailureName(failure))});
    }
    return makeError(code, std::string("relay envelope: ") + message);
}

// Zprava 2 handshaku: po ni stoji sifry a odchazi overovaci ramec.
Status RelayChannelClient::finishHandshake(ByteView message) {
    if (message.size() != detail::kHandshakeKeyAndTagSize) {
        return fail(HandshakeFailure::MessageLength, ErrorCode::Format, "handshake message 2 has a wrong length");
    }
    const Result<std::vector<uint8_t>> payload = handshake_->readMessage(message);
    if (!payload.ok()) {
        if (payload.error().code == ErrorCode::VerificationFailed) {
            return fail(HandshakeFailure::DecryptFailed, ErrorCode::VerificationFailed, "handshake message 2 does not verify");
        }
        return fail(HandshakeFailure::Closed, payload.error().code, "handshake failed inside the library");
    }
    handshake_hash_ = handshake_->handshakeHash();
    Result<NoiseTransport> transport = handshake_->split();
    if (!transport.ok()) return fail(HandshakeFailure::Closed, transport.error().code, "handshake split failed");
    outgoing_ = FrameCipher(std::move(transport.value().initiator_to_responder));
    incoming_ = FrameCipher(std::move(transport.value().responder_to_initiator));
    handshake_.reset();

    // Prvni sifrovany ramec (citac 0): overovaci ramec s podpisem cipu.
    const Result<std::vector<uint8_t>> auth = detail::signedAuthFrame(*device_keys_, Envelope::Relay, HandshakeRole::Initiator,
                                                                      handshake_hash_, protocol_versions_);
    if (!auth.ok()) return fail(HandshakeFailure::Closed, auth.error().code, "device key could not sign the handshake");
    const Result<std::vector<uint8_t>> frame = outgoing_.seal(auth.value());
    if (!frame.ok()) return fail(HandshakeFailure::Closed, frame.error().code, "auth frame could not be sealed");
    detail::appendBytes(output_, frame.value());

    state_ = ChannelState::Open;
    if (logger_ != nullptr) {
        (void)events::writeEvent(*logger_, events::EventId::RelayHandshakeCompleted,
                                 {events::Field::bytes(service_key_fingerprint_), events::Field::bytes(device_id_)});
    }
    return okStatus();
}

Status RelayChannelClient::receive(ByteView bytes, uint64_t now_ms) {
    if (state_ == ChannelState::Closed) return closedError();
    const Status timeout = checkTimeout(now_ms);
    if (!timeout.ok()) return timeout;
    // Vstup po kusech nejvys jednoho ramce a po kazdem kusu vybrat ramce: v assembleru tak ceka nejvys
    // FrameAssembler::kPendingMax bez ohledu na velikost vstupu (NEON-32, obrana do hloubky).
    size_t offset = 0;
    do {
        const size_t take = std::min(bytes.size() - offset, FrameAssembler::kFrameChunkMax);
        if (!assembler_.appendChecked(bytes.subspan(offset, take)).ok()) {
            return fail(HandshakeFailure::MessageLength, ErrorCode::Format, "frame assembler limit exceeded");
        }
        offset += take;
        while (state_ != ChannelState::Closed) {
            const std::optional<std::vector<uint8_t>> message = assembler_.next();
            if (!message.has_value()) break;
            if (state_ == ChannelState::Handshake) {
                const Status status = finishHandshake(*message);
                if (!status.ok()) return status;
                continue;
            }
            Result<std::vector<uint8_t>> plaintext = incoming_.open(*message);
            if (!plaintext.ok()) {
                if (plaintext.error().code == ErrorCode::Format) {
                    return fail(HandshakeFailure::MessageLength, ErrorCode::Format, "frame length is out of range");
                }
                return fail(HandshakeFailure::DecryptFailed, ErrorCode::VerificationFailed, "frame does not decrypt");
            }
            messages_.push_back(plaintext.take());
        }
    } while (offset < bytes.size() && state_ != ChannelState::Closed);
    return okStatus();
}

Status RelayChannelClient::sendMessage(ByteView message) {
    if (state_ != ChannelState::Open) return makeError(ErrorCode::InvalidArgument, "relay envelope is not open");
    const Result<std::vector<uint8_t>> frame = outgoing_.seal(message);
    if (!frame.ok()) return frame.error();   // delka mimo meze: obal zustava otevreny
    detail::appendBytes(output_, frame.value());
    return okStatus();
}

std::vector<uint8_t> RelayChannelClient::takeOutput() { return std::exchange(output_, {}); }

std::vector<std::vector<uint8_t>> RelayChannelClient::takeMessages() { return std::exchange(messages_, {}); }

Status RelayChannelClient::checkTimeout(uint64_t now_ms) {
    if (state_ == ChannelState::Handshake && now_ms > deadline_ms_) {
        return fail(HandshakeFailure::Timeout, ErrorCode::Timeout, "peer was not verified within 30 seconds");
    }
    return okStatus();
}

void RelayChannelClient::transportClosed() {
    if (state_ == ChannelState::Handshake) {
        (void)fail(HandshakeFailure::Closed, ErrorCode::Io, "transport closed during the handshake");
    } else if (state_ == ChannelState::Open) {
        state_ = ChannelState::Closed;
        outgoing_ = FrameCipher();
        incoming_ = FrameCipher();
        output_.clear();
    }
}

// ---- RelayChannelServer -------------------------------------------------------------------------

Result<std::unique_ptr<RelayChannelServer>> RelayChannelServer::create(const Config& config, uint64_t now_ms) {
    if (!validProtocolVersions(config.protocol_versions)) {
        return makeError(ErrorCode::InvalidArgument, "relay envelope: protocol_versions do not match the schema");
    }
    std::unique_ptr<RelayChannelServer> channel(new RelayChannelServer());
    channel->protocol_versions_ = config.protocol_versions;
    channel->deadline_ms_ = now_ms + config.handshake_timeout_ms;

    RandomSource& random = config.random != nullptr ? *config.random : systemRandomSource();
    const Result<crypto::SecretBytes> ephemeral = detail::ephemeralPrivateKey(random);
    if (!ephemeral.ok()) return ephemeral.error();

    NoiseHandshake::Config noise;
    noise.pattern = NoisePattern::NK;
    noise.initiator = false;
    noise.prologue = detail::bytesOf(detail::kRelayPrologue);
    noise.ephemeral_private_key = ephemeral.value().view();
    noise.static_private_key = config.service_private_key;
    Result<NoiseHandshake> handshake = NoiseHandshake::create(noise);
    if (!handshake.ok()) return handshake.error();
    channel->handshake_.emplace(handshake.take());
    return channel;
}

Status RelayChannelServer::fail(HandshakeFailure failure, ErrorCode code, const char* message) {
    state_ = ChannelState::Closed;
    failure_ = failure;
    handshake_.reset();
    outgoing_ = FrameCipher();
    incoming_ = FrameCipher();
    assembler_.clear();
    output_.clear();   // zavrit bez odpovedi
    return makeError(code, std::string("relay envelope: ") + message);
}

// Zprava 1 handshaku: odpovi se zpravou 2 a stoji sifry.
Status RelayChannelServer::readFirstMessage(ByteView message) {
    if (message.size() != detail::kHandshakeKeyAndTagSize) {
        return fail(HandshakeFailure::MessageLength, ErrorCode::Format, "handshake message 1 has a wrong length");
    }
    const Result<std::vector<uint8_t>> payload = handshake_->readMessage(message);
    if (!payload.ok()) {
        if (payload.error().code == ErrorCode::VerificationFailed) {
            return fail(HandshakeFailure::DecryptFailed, ErrorCode::VerificationFailed, "handshake message 1 does not verify");
        }
        return fail(HandshakeFailure::Closed, payload.error().code, "handshake failed inside the library");
    }
    const Result<std::vector<uint8_t>> reply = handshake_->writeMessage(ByteView());
    if (!reply.ok()) return fail(HandshakeFailure::Closed, reply.error().code, "handshake message 2 could not be written");
    const Result<std::vector<uint8_t>> frame = encodeFrame(reply.value());
    if (!frame.ok()) return fail(HandshakeFailure::Closed, frame.error().code, "handshake message 2 could not be framed");

    handshake_hash_ = handshake_->handshakeHash();
    Result<NoiseTransport> transport = handshake_->split();
    if (!transport.ok()) return fail(HandshakeFailure::Closed, transport.error().code, "handshake split failed");
    incoming_ = FrameCipher(std::move(transport.value().initiator_to_responder));
    outgoing_ = FrameCipher(std::move(transport.value().responder_to_initiator));
    handshake_.reset();
    detail::appendBytes(output_, frame.value());
    return okStatus();
}

// Prvni sifrovany ramec zarizeni: overovaci ramec, kontroly 1, 4 a 5.
Status RelayChannelServer::readAuthFrame(ByteView message) {
    const Result<std::vector<uint8_t>> plaintext = incoming_.open(message);
    if (!plaintext.ok()) {
        if (plaintext.error().code == ErrorCode::Format) {
            return fail(HandshakeFailure::MessageLength, ErrorCode::Format, "frame length is out of range");
        }
        return fail(HandshakeFailure::DecryptFailed, ErrorCode::VerificationFailed, "auth frame does not decrypt");
    }
    AuthFrameExpectation expectation;
    expectation.envelope = Envelope::Relay;
    expectation.peer_role = HandshakeRole::Initiator;
    expectation.handshake_hash = handshake_hash_;
    expectation.own_protocol_versions = protocol_versions_;
    Result<AuthFrameVerdict> verdict = checkAuthFrame(plaintext.value(), expectation);
    if (!verdict.ok()) return fail(HandshakeFailure::Closed, verdict.error().code, "auth frame check failed inside the library");
    if (verdict.value().failure != HandshakeFailure::None) {
        return fail(verdict.value().failure, ErrorCode::VerificationFailed, handshakeFailureName(verdict.value().failure));
    }
    device_id_ = verdict.value().peer_device_id;
    device_signing_key_ = verdict.value().frame.signing_key;
    device_protocol_versions_ = std::move(verdict.value().frame.protocol_versions);
    state_ = ChannelState::Open;
    return okStatus();
}

Status RelayChannelServer::receive(ByteView bytes, uint64_t now_ms) {
    if (state_ == ChannelState::Closed) return closedError();
    const Status timeout = checkTimeout(now_ms);
    if (!timeout.ok()) return timeout;
    // Vstup po kusech nejvys jednoho ramce a po kazdem kusu vybrat ramce: v assembleru tak ceka nejvys
    // FrameAssembler::kPendingMax bez ohledu na velikost vstupu (NEON-32, obrana do hloubky).
    size_t offset = 0;
    do {
        const size_t take = std::min(bytes.size() - offset, FrameAssembler::kFrameChunkMax);
        if (!assembler_.appendChecked(bytes.subspan(offset, take)).ok()) {
            return fail(HandshakeFailure::MessageLength, ErrorCode::Format, "frame assembler limit exceeded");
        }
        offset += take;
        while (state_ != ChannelState::Closed) {
            const std::optional<std::vector<uint8_t>> message = assembler_.next();
            if (!message.has_value()) break;
            if (state_ == ChannelState::Handshake) {
                const Status status = handshake_.has_value() ? readFirstMessage(*message) : readAuthFrame(*message);
                if (!status.ok()) return status;
                continue;
            }
            Result<std::vector<uint8_t>> plaintext = incoming_.open(*message);
            if (!plaintext.ok()) {
                if (plaintext.error().code == ErrorCode::Format) {
                    return fail(HandshakeFailure::MessageLength, ErrorCode::Format, "frame length is out of range");
                }
                return fail(HandshakeFailure::DecryptFailed, ErrorCode::VerificationFailed, "frame does not decrypt");
            }
            messages_.push_back(plaintext.take());
        }
    } while (offset < bytes.size() && state_ != ChannelState::Closed);
    return okStatus();
}

Status RelayChannelServer::sendMessage(ByteView message) {
    if (state_ != ChannelState::Open) return makeError(ErrorCode::InvalidArgument, "relay envelope is not open");
    const Result<std::vector<uint8_t>> frame = outgoing_.seal(message);
    if (!frame.ok()) return frame.error();   // delka mimo meze: obal zustava otevreny
    detail::appendBytes(output_, frame.value());
    return okStatus();
}

std::vector<uint8_t> RelayChannelServer::takeOutput() { return std::exchange(output_, {}); }

std::vector<std::vector<uint8_t>> RelayChannelServer::takeMessages() { return std::exchange(messages_, {}); }

Status RelayChannelServer::checkTimeout(uint64_t now_ms) {
    if (state_ == ChannelState::Handshake && now_ms > deadline_ms_) {
        return fail(HandshakeFailure::Timeout, ErrorCode::Timeout, "device was not verified within 30 seconds");
    }
    return okStatus();
}

void RelayChannelServer::transportClosed() {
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
