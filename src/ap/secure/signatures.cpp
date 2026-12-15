// @component apssh_secure
// @purpose   Implementace podpisu s kontextem: vstup podpisu handshaku a podpis dohodoveho klice.
// @depends   -
// @thread    any
#include <ithaca/apssh/secure/signatures.h>

#include <ithaca/apssh/secure/fingerprint.h>

#include <string_view>

namespace ithaca::apssh::secure {

namespace {

void appendText(std::vector<uint8_t>& out, std::string_view text) { out.insert(out.end(), text.begin(), text.end()); }

}  // namespace

std::vector<uint8_t> handshakeSignatureInput(Envelope envelope, HandshakeRole role, const HandshakeHash& handshake_hash) {
    std::vector<uint8_t> input;
    appendText(input, envelope == Envelope::Relay ? "apssh/1 relay" : "apssh/1 e2e");
    input.push_back(0x00);
    appendText(input, handshakeRoleName(role));
    input.push_back(0x00);
    input.insert(input.end(), handshake_hash.begin(), handshake_hash.end());
    return input;
}

std::vector<uint8_t> keyAgreementSignatureInput(const DeviceId& device_id, const crypto::P256PublicKey& key_agreement_key) {
    std::vector<uint8_t> input;
    appendText(input, "apssh-ka/1");
    input.insert(input.end(), device_id.begin(), device_id.end());
    input.insert(input.end(), key_agreement_key.begin(), key_agreement_key.end());
    return input;
}

Result<crypto::P256Signature> signKeyAgreementKey(crypto::DeviceKeys& device_keys) {
    const Result<DeviceId> device_id = deviceIdOf(device_keys.signingPublicKey());
    if (!device_id.ok()) return device_id.error();
    return device_keys.sign(keyAgreementSignatureInput(device_id.value(), device_keys.keyAgreementPublicKey()));
}

Status verifyKeyAgreementSignature(const crypto::P256PublicKey& signing_key,
                                   const crypto::P256PublicKey& key_agreement_key,
                                   const crypto::P256Signature& key_agreement_signature) {
    const Result<DeviceId> device_id = deviceIdOf(signing_key);
    if (!device_id.ok()) return device_id.error();
    // Dohodovy klic musi byt platny bod (jinak by se na nej pozdeji obalovalo tajemstvi).
    const Result<crypto::P256PublicKey> parsed = crypto::p256ParsePublicKey(key_agreement_key);
    if (!parsed.ok()) return parsed.error();
    return crypto::p256Verify(signing_key, keyAgreementSignatureInput(device_id.value(), key_agreement_key),
                              key_agreement_signature);
}

}  // namespace ithaca::apssh::secure
