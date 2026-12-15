// @component ap_identity
// @purpose   Implementace osobni pozvanky: kod Crockford base32, HKDF a AES-256-GCM boxy, balik CBOR, kod bezpecnosti dvojice.
// @depends   core, crypto, ap_codec, ap_secure
// @thread    any
#include <ithaca/ap/identity/contact_invite.h>

#include <ithaca/ap/codec/cbor.h>
#include <ithaca/ap/codec/text.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/hash.h>

#include <algorithm>
#include <cstring>

namespace ithaca::ap::identity {

namespace {

using codec::CborValue;

constexpr std::string_view kAlphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
constexpr size_t kChecksumBits = 10;
constexpr size_t kCodeBits = (kInviteHandleBytes + kInviteSecretBytes) * 8 + kChecksumBits;   // 202
constexpr size_t kPaddedBits = kInviteCodeChars * 5;                                           // 205
constexpr size_t kNonceBytes = crypto::kAeadNonceSize;
constexpr size_t kBundleVersion = 1;

Error formatError(const char* what) { return makeError(ErrorCode::Format, std::string("invite: ") + what); }

secure::RandomSource& pick(secure::RandomSource* random) { return random != nullptr ? *random : secure::systemRandomSource(); }

// Kontrolni soucet kodu: prvnich 10 bitu SHA-256("invite-code/1" || 0x00 || h || k).
Result<uint16_t> checksum(const InviteCode& code) {
    std::vector<uint8_t> input;
    constexpr std::string_view kLabel = "invite-code/1";
    input.insert(input.end(), kLabel.begin(), kLabel.end());
    input.push_back(0);
    input.insert(input.end(), code.handle.begin(), code.handle.end());
    input.insert(input.end(), code.secret.begin(), code.secret.end());
    const Result<crypto::Sha256Digest> digest = crypto::sha256(input);
    if (!digest.ok()) return digest.error();
    return static_cast<uint16_t>((digest.value()[0] << 2) | (digest.value()[1] >> 6));
}

bool validLabel(std::string_view label) noexcept {
    if (label.empty() || label.size() > 32) return false;
    return std::all_of(label.begin(), label.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); });
}

bool validName(std::string_view name) noexcept {
    if (name.empty() || name.size() > kInviteNameMaxBytes || !codec::isValidUtf8(name)) return false;
    return std::all_of(name.begin(), name.end(), [](char c) {
        const unsigned char byte = static_cast<unsigned char>(c);
        return byte >= 0x20 && byte != 0x7F;
    });
}

// Klic smeru: HKDF-SHA256(salt = 32 x 0, ikm = k, info, 32).
Result<crypto::SecretBytes> directionKey(std::string_view label, std::string_view direction, const InviteCode& code,
                                         const std::vector<uint8_t>* box_a) {
    if (!validLabel(label)) return makeError(ErrorCode::InvalidArgument, "invite: label must match [a-z0-9]{1,32}");
    std::vector<uint8_t> info(label.begin(), label.end());
    const std::string suffix = std::string("-invite-") + std::string(direction) + "/1";
    info.insert(info.end(), suffix.begin(), suffix.end());
    info.insert(info.end(), code.handle.begin(), code.handle.end());
    if (box_a != nullptr) {
        const Result<crypto::Sha256Digest> hash = crypto::sha256(*box_a);
        if (!hash.ok()) return hash.error();
        info.insert(info.end(), hash.value().begin(), hash.value().end());
    }
    const std::array<uint8_t, 32> salt{};
    return crypto::hkdfSha256(salt, code.secret, info, crypto::kAeadKeySize);
}

Result<std::vector<uint8_t>> sealBox(const crypto::SecretBytes& key, const InviteBundle& bundle, secure::RandomSource* random) {
    const Result<std::vector<uint8_t>> encoded = encodeInviteBundle(bundle);
    if (!encoded.ok()) return encoded.error();
    std::array<uint8_t, kNonceBytes> nonce{};
    const Status filled = pick(random).fill(nonce);
    if (!filled.ok()) return filled;
    const Result<std::vector<uint8_t>> sealed =
        crypto::aeadSeal(crypto::AeadAlgorithm::Aes256Gcm, key.view(), nonce, {}, encoded.value());
    if (!sealed.ok()) return sealed.error();
    std::vector<uint8_t> box(nonce.begin(), nonce.end());
    box.insert(box.end(), sealed.value().begin(), sealed.value().end());
    if (box.size() > kInviteBoxMaxBytes) return makeError(ErrorCode::InvalidArgument, "invite: box is larger than 4096 bytes");
    return box;
}

Result<InviteBundle> openBox(const crypto::SecretBytes& key, const std::vector<uint8_t>& box) {
    if (box.size() < kNonceBytes + crypto::kAeadTagSize + 1 || box.size() > kInviteBoxMaxBytes) return formatError("box has a wrong size");
    const std::span<const uint8_t> nonce(box.data(), kNonceBytes);
    const std::span<const uint8_t> rest(box.data() + kNonceBytes, box.size() - kNonceBytes);
    const Result<crypto::SecretBytes> plain = crypto::aeadOpen(crypto::AeadAlgorithm::Aes256Gcm, key.view(), nonce, {}, rest);
    if (!plain.ok()) return plain.error();
    return decodeInviteBundle(std::vector<uint8_t>(plain.value().view().begin(), plain.value().view().end()));
}

int digitOf(char c) noexcept {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    if (c == 'O') c = '0';
    if (c == 'I' || c == 'L') c = '1';
    const size_t at = kAlphabet.find(c);
    return at == std::string_view::npos ? -1 : static_cast<int>(at);
}

}  // namespace

Result<InviteCode> createInviteCode(secure::RandomSource* random) {
    InviteCode code;
    const Status handle = pick(random).fill(code.handle);
    if (!handle.ok()) return handle;
    const Status secret = pick(random).fill(code.secret);
    if (!secret.ok()) return secret;
    return code;
}

std::string formatInviteCode(const InviteCode& code) {
    const Result<uint16_t> sum = checksum(code);
    std::vector<uint8_t> bits;   // jeden bit na prvek, MSB prvni
    const auto push = [&bits](uint64_t value, size_t count) {
        for (size_t index = 0; index < count; ++index) bits.push_back(static_cast<uint8_t>((value >> (count - 1 - index)) & 1));
    };
    for (const uint8_t byte : code.handle) push(byte, 8);
    for (const uint8_t byte : code.secret) push(byte, 8);
    push(sum.ok() ? sum.value() : 0, kChecksumBits);
    push(0, kPaddedBits - kCodeBits);
    std::string out;
    for (size_t index = 0; index < kInviteCodeChars; ++index) {
        unsigned digit = 0;
        for (size_t bit = 0; bit < 5; ++bit) digit = (digit << 1) | bits[index * 5 + bit];
        if (index != 0 && index % 4 == 0) out.push_back('-');
        out.push_back(kAlphabet[digit]);
    }
    return out;
}

Result<InviteCode> parseInviteCode(std::string_view text) {
    std::vector<int> digits;
    for (const char c : text) {
        if (c == '-' || c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        const int digit = digitOf(c);
        if (digit < 0) return formatError("character outside the alphabet");
        digits.push_back(digit);
    }
    if (digits.size() != kInviteCodeChars) return formatError("wrong length");
    std::vector<uint8_t> bits;
    for (const int digit : digits) {
        for (int bit = 4; bit >= 0; --bit) bits.push_back(static_cast<uint8_t>((digit >> bit) & 1));
    }
    for (size_t index = kCodeBits; index < kPaddedBits; ++index) {
        if (bits[index] != 0) return formatError("padding bits are not zero");
    }
    InviteCode code;
    size_t position = 0;
    const auto take = [&](size_t count) {
        uint64_t value = 0;
        for (size_t index = 0; index < count; ++index) value = (value << 1) | bits[position++];
        return value;
    };
    for (uint8_t& byte : code.handle) byte = static_cast<uint8_t>(take(8));
    for (uint8_t& byte : code.secret) byte = static_cast<uint8_t>(take(8));
    const uint16_t given = static_cast<uint16_t>(take(kChecksumBits));
    const Result<uint16_t> expected = checksum(code);
    if (!expected.ok()) return expected.error();
    if (expected.value() != given) return formatError("checksum does not match (typo)");
    return code;
}

Result<std::vector<uint8_t>> encodeInviteBundle(const InviteBundle& bundle) {
    if (!crypto::p256ParsePublicKey(bundle.user_public_key).ok()) {
        return makeError(ErrorCode::InvalidArgument, "invite: user_public_key is not a P-256 point");
    }
    if (bundle.signed_device_list.empty() || bundle.signed_device_list.size() > kInviteBoxMaxBytes - 128) {
        return makeError(ErrorCode::InvalidArgument, "invite: signed_device_list is empty or too large");
    }
    if (!validName(bundle.name)) return makeError(ErrorCode::InvalidArgument, "invite: name is outside the schema");
    CborValue map = CborValue::map();
    map.set("v", CborValue::unsignedInteger(kBundleVersion));
    map.set("user_public_key", CborValue::bytes(bundle.user_public_key));
    map.set("signed_device_list", CborValue::bytes(bundle.signed_device_list));
    map.set("name", CborValue::text(bundle.name));
    return codec::encodeCbor(map);
}

Result<InviteBundle> decodeInviteBundle(const std::vector<uint8_t>& encoded) {
    const Result<CborValue> decoded = codec::decodeCbor(encoded);
    if (!decoded.ok()) return formatError("bundle is not strict CBOR");
    const CborValue& map = decoded.value();
    if (!map.isMap() || !map.hasExactKeys({"v", "user_public_key", "signed_device_list", "name"})) return formatError("bundle keys");
    const CborValue* version = map.find("v");
    const CborValue* key = map.find("user_public_key");
    const CborValue* list = map.find("signed_device_list");
    const CborValue* name = map.find("name");
    if (!version->isUnsigned() || version->asUnsigned() != kBundleVersion) return formatError("bundle version");
    if (!key->isBytesOfSize(crypto::kP256PublicKeySize) || !list->isBytes() || list->asBytes().empty() ||
        list->asBytes().size() > kInviteBoxMaxBytes - 128 || !name->isText() || !validName(name->asText())) {
        return formatError("bundle values");
    }
    InviteBundle bundle;
    std::memcpy(bundle.user_public_key.data(), key->asBytes().data(), bundle.user_public_key.size());
    if (!crypto::p256ParsePublicKey(bundle.user_public_key).ok()) return formatError("user_public_key is not a P-256 point");
    bundle.signed_device_list = list->asBytes();
    bundle.name = std::string(name->asText());
    // Deterministicky tvar: nic navic za zakodovanym balikem (decodeCbor to uz overil).
    return bundle;
}

Result<std::vector<uint8_t>> sealInviteBoxA(std::string_view label, const InviteCode& code, const InviteBundle& bundle,
                                            secure::RandomSource* random) {
    const Result<crypto::SecretBytes> key = directionKey(label, "a", code, nullptr);
    if (!key.ok()) return key.error();
    return sealBox(key.value(), bundle, random);
}

Result<InviteBundle> openInviteBoxA(std::string_view label, const InviteCode& code, const std::vector<uint8_t>& box_a) {
    const Result<crypto::SecretBytes> key = directionKey(label, "a", code, nullptr);
    if (!key.ok()) return key.error();
    return openBox(key.value(), box_a);
}

Result<std::vector<uint8_t>> sealInviteBoxB(std::string_view label, const InviteCode& code,
                                            const std::vector<uint8_t>& box_a, const InviteBundle& bundle,
                                            secure::RandomSource* random) {
    const Result<crypto::SecretBytes> key = directionKey(label, "b", code, &box_a);
    if (!key.ok()) return key.error();
    return sealBox(key.value(), bundle, random);
}

Result<InviteBundle> openInviteBoxB(std::string_view label, const InviteCode& code, const std::vector<uint8_t>& box_a,
                                    const std::vector<uint8_t>& box_b) {
    const Result<crypto::SecretBytes> key = directionKey(label, "b", code, &box_a);
    if (!key.ok()) return key.error();
    return openBox(key.value(), box_b);
}

secure::Fingerprint inviteSecurityCode(const secure::Fingerprint& first, const secure::Fingerprint& second) noexcept {
    const bool ordered = std::lexicographical_compare(first.begin(), first.end(), second.begin(), second.end()) ||
                         first == second;
    const secure::Fingerprint& low = ordered ? first : second;
    const secure::Fingerprint& high = ordered ? second : first;
    secure::Fingerprint out{};
    std::copy_n(low.begin(), 16, out.begin());
    std::copy_n(high.begin(), 16, out.begin() + 16);
    return out;
}

std::string inviteSecurityCodeDisplay(const secure::Fingerprint& code) { return secure::fingerprintDisplay(code); }

}  // namespace ithaca::ap::identity
