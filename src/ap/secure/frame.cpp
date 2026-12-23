// @component ap_secure
// @purpose   Implementace ramcu obalu: skladani z proudu, meze delky a vymena klice smeru.
// @depends   -
// @thread    any
#include <ithaca/ap/secure/frame.h>

#include <utility>

namespace ithaca::ap::secure {

Result<std::vector<uint8_t>> encodeFrame(ByteView noise_message) {
    if (noise_message.size() > kFrameMessageMax) {
        return makeError(ErrorCode::InvalidArgument, "frame message is longer than 65535 bytes");
    }
    std::vector<uint8_t> frame;
    frame.reserve(kFrameLengthSize + noise_message.size());
    frame.push_back(static_cast<uint8_t>(noise_message.size() >> 8));
    frame.push_back(static_cast<uint8_t>(noise_message.size() & 0xFF));
    frame.insert(frame.end(), noise_message.begin(), noise_message.end());
    return frame;
}

void FrameAssembler::append(ByteView bytes) {
    // Zpracovany zacatek se zahodi, az kdyz je co pridat (zadne posouvani po kazdem ramci).
    if (position_ > 0) {
        buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(position_));
        position_ = 0;
    }
    buffer_.insert(buffer_.end(), bytes.begin(), bytes.end());
}

Status FrameAssembler::appendChecked(ByteView bytes) {
    // pendingSize() muze kPendingMax prekrocit, kdyz volajici predtim pouzil append bez meze.
    if (pendingSize() > kPendingMax || bytes.size() > kPendingMax - pendingSize()) {
        return makeError(ErrorCode::Format, "frame assembler would hold more than two frames");
    }
    append(bytes);
    return okStatus();
}

std::optional<std::vector<uint8_t>> FrameAssembler::next() {
    const size_t available = buffer_.size() - position_;
    if (available < kFrameLengthSize) return std::nullopt;
    const size_t length = (static_cast<size_t>(buffer_[position_]) << 8) | buffer_[position_ + 1];
    if (available < kFrameLengthSize + length) return std::nullopt;
    const auto begin = buffer_.begin() + static_cast<std::ptrdiff_t>(position_ + kFrameLengthSize);
    std::vector<uint8_t> message(begin, begin + static_cast<std::ptrdiff_t>(length));
    position_ += kFrameLengthSize + length;
    return message;
}

void FrameAssembler::clear() noexcept {
    buffer_.clear();
    position_ = 0;
}

FrameCipher::FrameCipher(NoiseCipher cipher) noexcept : cipher_(std::move(cipher)) {}

// Po zpracovani ramce s citacem n, pro ktery (n + 1) mod 65536 = 0, se vymeni klic smeru.
// Citac sifry uz ukazuje na n + 1.
Status FrameCipher::afterFrame() {
    if (cipher_.nonce() % kRekeyInterval == 0) return cipher_.rekey();
    return okStatus();
}

Result<std::vector<uint8_t>> FrameCipher::seal(ByteView plaintext) {
    if (!cipher_.hasKey()) return makeError(ErrorCode::InvalidArgument, "frame cipher has no key");
    if (plaintext.empty() || plaintext.size() > kFramePlaintextMax) {
        return makeError(ErrorCode::InvalidArgument, "frame plaintext must have 1 to 65519 bytes");
    }
    Result<std::vector<uint8_t>> sealed = cipher_.encrypt(ByteView(), plaintext);
    if (!sealed.ok()) return sealed;
    const Status status = afterFrame();
    if (!status.ok()) return status;
    return encodeFrame(sealed.value());
}

Result<std::vector<uint8_t>> FrameCipher::open(ByteView noise_message) {
    if (!cipher_.hasKey()) return makeError(ErrorCode::InvalidArgument, "frame cipher has no key");
    if (noise_message.size() < kFrameMessageMin || noise_message.size() > kFrameMessageMax) {
        return makeError(ErrorCode::Format, "encrypted frame must have 17 to 65535 bytes");
    }
    Result<std::vector<uint8_t>> plaintext = cipher_.decrypt(ByteView(), noise_message);
    if (!plaintext.ok()) return plaintext;
    const Status status = afterFrame();
    if (!status.ok()) return status;
    return plaintext;
}

Result<std::vector<uint8_t>> FrameCipher::sealClosing() {
    if (!cipher_.hasKey()) return makeError(ErrorCode::InvalidArgument, "frame cipher has no key");
    Result<std::vector<uint8_t>> sealed = cipher_.encrypt(ByteView(), ByteView());
    if (!sealed.ok()) return sealed;
    const Status status = afterFrame();
    if (!status.ok()) return status;
    return encodeFrame(sealed.value());
}

Status FrameCipher::openClosing(ByteView noise_message) {
    if (!cipher_.hasKey()) return makeError(ErrorCode::InvalidArgument, "frame cipher has no key");
    if (noise_message.size() != kClosingMessageSize) return makeError(ErrorCode::Format, "closing frame must have 16 bytes");
    const Result<std::vector<uint8_t>> plaintext = cipher_.decrypt(ByteView(), noise_message);
    if (!plaintext.ok()) return plaintext.error();
    return afterFrame();
}

}  // namespace ithaca::ap::secure
