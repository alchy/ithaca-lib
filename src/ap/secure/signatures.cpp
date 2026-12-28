// @component ap_secure
// @purpose   Implementace podpisu s kontextem: vstup podpisu handshaku, podpis dohodoveho klice (ap-ka/1, ap-ka/2) a podpis uctu pri pridani zarizeni.
// @depends   -
// @thread    any
#include <ithaca/ap/secure/signatures.h>

#include <ithaca/ap/secure/fingerprint.h>

#include <string_view>

namespace ithaca::ap::secure {

namespace {

void appendText(std::vector<uint8_t>& out, std::string_view text) { out.insert(out.end(), text.begin(), text.end()); }

template <size_t N>
void appendBytes(std::vector<uint8_t>& out, const std::array<uint8_t, N>& bytes) {
    out.insert(out.end(), bytes.begin(), bytes.end());
}

// L(x): delka 2 B big-endian a bajty. Formaty nize omezuji delku na 34 B, takze se vejde.
void appendPrefixed(std::vector<uint8_t>& out, std::string_view text) {
    out.push_back(static_cast<uint8_t>(text.size() >> 8));
    out.push_back(static_cast<uint8_t>(text.size() & 0xff));
    appendText(out, text);
}

// Stejna pravidla jako seznam zarizeni (identity/device_list.h); ap_secure ho nesmi pouzit (vrstvy).
bool isLowerHex(char c) noexcept { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }

bool validAccountRealm(std::string_view realm) noexcept {
    if (realm.empty() || realm.size() > 32 || realm[0] < 'a' || realm[0] > 'z') return false;
    for (const char c : realm) {
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    }
    return true;
}

bool validAccountUserId(std::string_view user_id) noexcept {
    if (user_id.size() != 34 || user_id.substr(0, 2) != "u_") return false;
    for (const char c : user_id.substr(2)) {
        if (!isLowerHex(c)) return false;
    }
    return true;
}

Status checkAccount(std::string_view realm, std::string_view user_id) {
    if (!validAccountRealm(realm)) return makeError(ErrorCode::InvalidArgument, "realm is not valid");
    if (!validAccountUserId(user_id)) return makeError(ErrorCode::InvalidArgument, "user_id is not valid");
    return okStatus();
}

}  // namespace

std::vector<uint8_t> handshakeSignatureInput(Envelope envelope, HandshakeRole role, const HandshakeHash& handshake_hash) {
    std::vector<uint8_t> input;
    appendText(input, envelope == Envelope::Relay ? "ap/1 relay" : "ap/1 e2e");
    input.push_back(0x00);
    appendText(input, handshakeRoleName(role));
    input.push_back(0x00);
    input.insert(input.end(), handshake_hash.begin(), handshake_hash.end());
    return input;
}

std::vector<uint8_t> keyAgreementSignatureInput(const DeviceId& device_id, const crypto::P256PublicKey& key_agreement_key) {
    std::vector<uint8_t> input;
    appendText(input, "ap-ka/1");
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

Result<std::vector<uint8_t>> keyAgreementSignatureInputForAccount(const DeviceId& device_id,
                                                                  const crypto::P256PublicKey& key_agreement_key,
                                                                  std::string_view realm, std::string_view user_id) {
    if (Status account = checkAccount(realm, user_id); !account.ok()) return account;
    std::vector<uint8_t> input;
    appendText(input, "ap-ka/2");
    appendBytes(input, device_id);
    appendBytes(input, key_agreement_key);
    appendPrefixed(input, realm);
    appendPrefixed(input, user_id);
    return input;
}

Result<crypto::P256Signature> signKeyAgreementKeyForAccount(crypto::DeviceKeys& device_keys, std::string_view realm,
                                                            std::string_view user_id) {
    const Result<DeviceId> device_id = deviceIdOf(device_keys.signingPublicKey());
    if (!device_id.ok()) return device_id.error();
    Result<std::vector<uint8_t>> input =
        keyAgreementSignatureInputForAccount(device_id.value(), device_keys.keyAgreementPublicKey(), realm, user_id);
    if (!input.ok()) return input.error();
    return device_keys.sign(input.value());
}

Status verifyKeyAgreementSignatureForAccount(const crypto::P256PublicKey& signing_key,
                                             const crypto::P256PublicKey& key_agreement_key, std::string_view realm,
                                             std::string_view user_id,
                                             const crypto::P256Signature& key_agreement_signature) {
    const Result<DeviceId> device_id = deviceIdOf(signing_key);
    if (!device_id.ok()) return device_id.error();
    // Dohodovy klic musi byt platny bod (jinak by se na nej pozdeji obalovalo tajemstvi).
    const Result<crypto::P256PublicKey> parsed = crypto::p256ParsePublicKey(key_agreement_key);
    if (!parsed.ok()) return parsed.error();
    Result<std::vector<uint8_t>> input =
        keyAgreementSignatureInputForAccount(device_id.value(), key_agreement_key, realm, user_id);
    if (!input.ok()) return input.error();
    return crypto::p256Verify(signing_key, input.value(), key_agreement_signature);
}

Result<std::vector<uint8_t>> addAccountSignatureInput(const AddAccountBinding& binding, std::string_view realm,
                                                      std::string_view user_id) {
    if (Status account = checkAccount(realm, user_id); !account.ok()) return account;
    std::vector<uint8_t> input;
    appendText(input, "ap-add-account/1");
    appendBytes(input, binding.pairing_id);
    appendBytes(input, binding.nonce_a);
    appendBytes(input, binding.nonce_b);
    appendBytes(input, binding.signing_key);
    appendBytes(input, binding.key_agreement_key);
    appendPrefixed(input, realm);
    appendPrefixed(input, user_id);
    return input;
}

Result<crypto::P256Signature> signAddAccount(ByteView user_private_key, const AddAccountBinding& binding,
                                             std::string_view realm, std::string_view user_id) {
    Result<std::vector<uint8_t>> input = addAccountSignatureInput(binding, realm, user_id);
    if (!input.ok()) return input.error();
    return crypto::p256Sign(user_private_key, input.value());
}

Status verifyAddAccount(const crypto::P256PublicKey& user_public_key, const AddAccountBinding& binding,
                        std::string_view realm, std::string_view user_id, const crypto::P256Signature& signature) {
    // Klic uzivatele musi byt platny bod (dokumentovane InvalidArgument, ne VerificationFailed).
    const Result<crypto::P256PublicKey> parsed = crypto::p256ParsePublicKey(user_public_key);
    if (!parsed.ok()) return parsed.error();
    Result<std::vector<uint8_t>> input = addAccountSignatureInput(binding, realm, user_id);
    if (!input.ok()) return input.error();
    return crypto::p256Verify(user_public_key, input.value(), signature);
}

}  // namespace ithaca::ap::secure
