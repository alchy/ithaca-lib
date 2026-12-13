// @component apssh-tests
// @purpose   Pomocnici testu apssh: nacteni zlatych vektoru z tests/fixtures/apssh, hex, klice zarizeni z vektoru, sberac zaznamu logu.
// @depends   io, crypto, log, apssh_codec
//
// Vektory se jen ctou; testy do slozky s vektory nikdy nepisou.
#pragma once

#include <doctest.h>

#include <ithaca/apssh/codec/text.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/io/json_file.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/log/log.h>

#include <array>
#include <concepts>
#include <cstdint>
#include <cstring>
#include <memory>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace apssh_test {

using ithaca::crypto::ByteView;

// Nacte soubor zlatych vektoru (napr. "noise-nn.json"). Chybejici nebo vadny soubor test ukonci.
inline ithaca::io::Json loadFixture(const std::string& name) {
    ithaca::io::Vfs& vfs = ithaca::io::nativeVfs();
    ithaca::Result<ithaca::io::Json> json = ithaca::io::readJson(vfs, vfs.join(APSSH_TEST_FIXTURE_DIR, name));
    REQUIRE_MESSAGE(json.ok(), "fixture " << name << ": " << ithaca::errorText(json.error()));
    return json.take();
}

// Bajty z hex textu; neplatny text test ukonci. (Pretizeni jsou presna: io::Json se umi
// potichu prevest z textu i na text, obecny parametr by byl nejednoznacny.)
inline std::vector<uint8_t> hexBytes(const std::string& hex) {
    ithaca::Result<std::vector<uint8_t>> bytes = ithaca::apssh::codec::fromHex(hex);
    REQUIRE(bytes.ok());
    return bytes.take();
}

inline std::vector<uint8_t> hexBytes(const char* hex) { return hexBytes(std::string(hex)); }

template <std::same_as<ithaca::io::Json> JsonValue>
std::vector<uint8_t> hexBytes(const JsonValue& value) {
    REQUIRE(value.is_string());
    return hexBytes(value.template get<std::string>());
}

// Pole pevne delky z hex textu; jina delka test ukonci.
template <size_t N>
std::array<uint8_t, N> hexArray(const ithaca::io::Json& value) {
    const std::vector<uint8_t> bytes = hexBytes(value);
    REQUIRE(bytes.size() == N);
    std::array<uint8_t, N> out{};
    std::memcpy(out.data(), bytes.data(), N);
    return out;
}

inline std::string toHex(ByteView bytes) { return ithaca::apssh::codec::toHexLower(bytes); }

inline std::vector<uint8_t> bytesOf(std::string_view text) { return std::vector<uint8_t>(text.begin(), text.end()); }

// Identita zarizeni z popisu ve vektorech (signing_private_scalar, key_agreement_private_scalar).
// Softwarove klice podepisuji deterministicky (RFC 6979), takze daji presne podpisy z vektoru.
inline std::unique_ptr<ithaca::crypto::SoftwareDeviceKeys> deviceKeys(const ithaca::io::Json& device) {
    std::vector<uint8_t> serialized = hexBytes(device.at("signing_private_scalar"));
    const std::vector<uint8_t> agreement = hexBytes(device.at("key_agreement_private_scalar"));
    serialized.insert(serialized.end(), agreement.begin(), agreement.end());
    auto keys = ithaca::crypto::SoftwareDeviceKeys::fromSerialized(serialized);
    REQUIRE(keys.ok());
    return keys.take();
}

// Zaznam logu, jak ho vidi odberatel: kanal, uroven, zprava.
struct LoggedEvent {
    std::string channel;
    std::string level;
    std::string message;

    bool operator==(const LoggedEvent&) const = default;
};

inline std::ostream& operator<<(std::ostream& out, const LoggedEvent& event) {
    return out << event.channel << " " << event.level << " " << event.message;
}

// Logger bez konzole se sberacem zaznamu vsech urovni.
struct EventLog {
    ithaca::log::Logger      logger;
    std::vector<LoggedEvent> events;

    EventLog() {
        logger.setConsole(false);
        logger.setMinSeverity(ithaca::log::Severity::Debug);
        logger.addSubscriber([this](const ithaca::log::LogEntry& entry) {
            events.push_back({entry.topic, ithaca::log::severity_to_string(entry.sev), entry.message});
        });
    }
};

// Zlaty zaznam udalosti z log-events.json (pole examples) podle jmena udalosti.
inline LoggedEvent goldenEvent(const ithaca::io::Json& log_events, std::string_view event_name) {
    const std::string start = "{\"event\":\"" + std::string(event_name) + "\"";
    for (const ithaca::io::Json& example : log_events.at("examples")) {
        const std::string message = example.at("message").get<std::string>();
        if (message.compare(0, start.size(), start) == 0) {
            return {example.at("channel").get<std::string>(), example.at("level").get<std::string>(), message};
        }
    }
    FAIL("golden event not found: " << event_name);
    return {};
}

}  // namespace apssh_test
