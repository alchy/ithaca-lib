// @component apssh_secure
// @purpose   Implementace otisku klicu, parovaciho kodu a jejich zobrazeni.
// @depends   apssh_codec
// @thread    any
#include <ithaca/apssh/secure/fingerprint.h>

#include <ithaca/apssh/codec/text.h>

#include <string_view>
#include <vector>

namespace ithaca::apssh::secure {

namespace {

// SHA-256(role || 0x00 || klic).
Result<Fingerprint> fingerprintOf(std::string_view role, ByteView key) {
    std::vector<uint8_t> input(role.begin(), role.end());
    input.push_back(0x00);
    input.insert(input.end(), key.begin(), key.end());
    return crypto::sha256(input);
}

}  // namespace

Result<DeviceId> deviceIdOf(const crypto::P256PublicKey& signing_key) { return fingerprintOf("apssh-device/1", signing_key); }

Result<Fingerprint> userKeyFingerprint(const crypto::P256PublicKey& user_public_key) {
    return fingerprintOf("apssh-user/1", user_public_key);
}

Result<Fingerprint> serviceKeyFingerprint(const crypto::X25519PublicKey& service_key) {
    return fingerprintOf("apssh-service/1", service_key);
}

Result<Fingerprint> pairingCode(const crypto::P256PublicKey& signing_key, const crypto::P256PublicKey& user_public_key) {
    std::vector<uint8_t> keys(signing_key.begin(), signing_key.end());
    keys.insert(keys.end(), user_public_key.begin(), user_public_key.end());
    return fingerprintOf("apssh-pair/1", keys);
}

std::string fingerprintHex(const Fingerprint& fingerprint) { return codec::toHexUpper(fingerprint); }

std::string fingerprintDisplay(const Fingerprint& fingerprint) {
    const std::string hex = fingerprintHex(fingerprint);
    std::string display;
    display.reserve(hex.size() + 16);
    for (size_t group = 0; group < 16; ++group) {
        if (group > 0) display.push_back(group % 4 == 0 ? '\n' : ' ');
        display.append(hex, group * 4, 4);
    }
    return display;
}

std::string fingerprintShort(const Fingerprint& fingerprint) {
    const std::string hex = fingerprintHex(fingerprint);
    return hex.substr(0, 4) + "\xE2\x80\xA6" + hex.substr(hex.size() - 4);   // U+2026 v UTF-8
}

}  // namespace ithaca::apssh::secure
