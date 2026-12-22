// @component crypto_platform-tests
// @purpose   Fake Secret Service pro testy linuxoveho uloziste: polozky v pameti, prepinatelny stav (je / neni / zamceny) a pocitadla volani; skutecny trezor se v testech nikdy nepouzije.
// @depends   crypto_platform
#pragma once

#include "secret_service.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace platform_test {

class FakeSecretService final : public ithaca::crypto::platform::SecretService {
public:
    enum class State { Available, Missing, Locked };

    void  setState(State state) {
        const std::lock_guard<std::mutex> lock(mutex_);
        state_ = state;
    }
    // Pocet ulozenych polozek (pro kontrolu uklidu).
    size_t itemCount() const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }
    // Vsechny ulozene hodnoty (pro kontrolu "tajemstvi neni v souboru").
    std::vector<std::vector<uint8_t>> values() const {
        const std::lock_guard<std::mutex> lock(mutex_);
        std::vector<std::vector<uint8_t>> out;
        for (const auto& [key, value] : items_) out.push_back(value);
        return out;
    }
    // Probe projde, ale store / lookup vrati Unsupported (simulace restartu demona mezi volanimi).
    void failAfterProbe(bool on) {
        const std::lock_guard<std::mutex> lock(mutex_);
        fail_after_probe_ = on;
    }
    // Smaze polozky bez ohledu na stav (simulace "klic zmizel z trezoru").
    void wipeAll() {
        const std::lock_guard<std::mutex> lock(mutex_);
        items_.clear();
    }

    ithaca::Status probe() override {
        const std::lock_guard<std::mutex> lock(mutex_);
        return stateStatus();
    }
    ithaca::Status store(const ithaca::crypto::platform::SecretAttributes& attributes, std::string_view,
                         ithaca::crypto::ByteView secret) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (const ithaca::Status status = stateStatus(); !status.ok()) return status;
        if (fail_after_probe_) return ithaca::makeError(ithaca::ErrorCode::Unsupported, "fake: service vanished");
        items_[keyOf(attributes)] = std::vector<uint8_t>(secret.begin(), secret.end());
        return ithaca::okStatus();
    }
    ithaca::Result<ithaca::crypto::SecretBytes> lookup(const ithaca::crypto::platform::SecretAttributes& attributes) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (const ithaca::Status status = stateStatus(); !status.ok()) return status;
        if (fail_after_probe_) return ithaca::makeError(ithaca::ErrorCode::Unsupported, "fake: service vanished");
        const auto found = items_.find(keyOf(attributes));
        if (found == items_.end()) return ithaca::makeError(ithaca::ErrorCode::NotFound, "fake: no such item");
        return ithaca::crypto::SecretBytes(ithaca::crypto::ByteView(found->second.data(), found->second.size()));
    }
    ithaca::Status clear(const ithaca::crypto::platform::SecretAttributes& attributes) override {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (const ithaca::Status status = stateStatus(); !status.ok()) return status;
        // Smaze polozky, jejichz atributy obsahuji vsechny zadane (jako libsecret clear).
        for (auto it = items_.begin(); it != items_.end();) {
            if (matches(it->first, attributes)) it = items_.erase(it);
            else ++it;
        }
        return ithaca::okStatus();
    }

private:
    ithaca::Status stateStatus() const {
        switch (state_) {
            case State::Available: return ithaca::okStatus();
            case State::Missing:   return ithaca::makeError(ithaca::ErrorCode::Unsupported, "fake: Secret Service unavailable");
            case State::Locked:    return ithaca::makeError(ithaca::ErrorCode::Device, "fake: default collection is locked");
        }
        return ithaca::okStatus();
    }
    static std::string keyOf(const ithaca::crypto::platform::SecretAttributes& attributes) {
        std::vector<std::string> parts;
        for (const auto& attribute : attributes) parts.push_back(attribute.name + "=" + attribute.value);
        std::sort(parts.begin(), parts.end());
        std::string out;
        for (const std::string& part : parts) out += part + ";";
        return out;
    }
    static bool matches(const std::string& key, const ithaca::crypto::platform::SecretAttributes& attributes) {
        for (const auto& attribute : attributes) {
            if (key.find(attribute.name + "=" + attribute.value + ";") == std::string::npos) return false;
        }
        return true;
    }

    mutable std::mutex                          mutex_;
    State                                       state_ = State::Available;
    bool                                        fail_after_probe_ = false;
    std::map<std::string, std::vector<uint8_t>> items_;
};

}  // namespace platform_test
