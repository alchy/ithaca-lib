// @component apssh_device
// @purpose   Jedna zprava v relaci mezi zarizenimi: delka (2 B, big-endian) a obsah.
// @depends   core
// @thread    any
#pragma once

#include <ithaca/apssh/device/device.h>
#include <ithaca/core/result.h>

#include <chrono>
#include <functional>
#include <span>
#include <vector>

namespace ithaca::apssh::device {

inline Status sendFrame(Session& session, std::span<const uint8_t> body) {
    std::vector<uint8_t> frame = {static_cast<uint8_t>(body.size() >> 8), static_cast<uint8_t>(body.size() & 0xff)};
    frame.insert(frame.end(), body.begin(), body.end());
    return session.send(frame);
}

// Chyby: Format (delka 0 nebo nad `max`, data navic, zavrena relace), Timeout.
inline Result<std::vector<uint8_t>> readFrame(Session& session, size_t max, int timeout_ms, const std::function<bool()>& cancelled = {}) {
    std::vector<uint8_t> data;
    const auto           deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline && !(cancelled && cancelled())) {
        if (data.size() >= 2) {
            const size_t length = (static_cast<size_t>(data[0]) << 8) | data[1];
            if (length == 0 || length > max || data.size() > length + 2) return makeError(ErrorCode::Format, "invalid message");
            if (data.size() == length + 2) return std::vector<uint8_t>(data.begin() + 2, data.end());
        }
        const Session::Received received = session.receive(200);
        data.insert(data.end(), received.data.begin(), received.data.end());
        if (received.closed && received.data.empty()) return makeError(ErrorCode::Format, "the session was closed");
    }
    return makeError(ErrorCode::Timeout, "no message");
}

}  // namespace ithaca::apssh::device
