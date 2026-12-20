// @component ap_secure
// @purpose   Implementace zavazku, kratkeho overovaciho kodu (SAS) a textu QR pro pridani zarizeni.
// @depends   ap_codec
// @thread    any
#include <ithaca/ap/secure/pairing.h>

#include <ithaca/ap/codec/text.h>

#include <algorithm>
#include <string_view>
#include <vector>

namespace ithaca::ap::secure {

namespace {

constexpr std::string_view kCommitDomain = "ap-pair-commit/1";
constexpr std::string_view kSasDomain = "ap-pair-sas/1";
constexpr std::string_view kQrDomain = "ap-pair-qr/1";
constexpr std::string_view kQrPrefix = "AP-PAIR:";

// Spoji domenu a casti pevne delky a vrati SHA-256.
class Transcript {
public:
    explicit Transcript(std::string_view domain) : bytes_(domain.begin(), domain.end()) {}
    Transcript& add(ByteView part) {
        bytes_.insert(bytes_.end(), part.begin(), part.end());
        return *this;
    }
    Result<crypto::Sha256Digest> digest() const { return crypto::sha256(bytes_); }

private:
    std::vector<uint8_t> bytes_;
};

bool isUpperHex(char c) noexcept { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'); }

template <size_t N>
bool upperHexBytes(std::string_view text, std::array<uint8_t, N>& out) {
    if (text.size() != 2 * N || !std::all_of(text.begin(), text.end(), isUpperHex)) return false;
    const Result<std::vector<uint8_t>> bytes = codec::fromHex(text);
    if (!bytes.ok() || bytes.value().size() != N) return false;
    std::copy(bytes.value().begin(), bytes.value().end(), out.begin());
    return true;
}

}  // namespace

Result<PairingCommit> pairingCommit(const crypto::P256PublicKey& signing_key, const crypto::P256PublicKey& key_agreement_key,
                                    const PairingNonce& nonce_b) {
    return Transcript(kCommitDomain).add(signing_key).add(key_agreement_key).add(nonce_b).digest();
}

Status verifyPairingCommit(const PairingCommit& commit, const crypto::P256PublicKey& signing_key,
                           const crypto::P256PublicKey& key_agreement_key, const PairingNonce& nonce_b) {
    const Result<PairingCommit> expected = pairingCommit(signing_key, key_agreement_key, nonce_b);
    if (!expected.ok()) return expected.error();
    if (!crypto::constantTimeEqual(expected.value(), commit)) {
        return makeError(ErrorCode::VerificationFailed, "pairing commitment does not match the revealed nonce");
    }
    return okStatus();
}

Result<crypto::Sha256Digest> pairingSasDigest(const PairingId& pairing_id, const crypto::P256PublicKey& signing_key,
                                              const crypto::P256PublicKey& key_agreement_key,
                                              const crypto::P256PublicKey& user_public_key, const PairingNonce& nonce_a,
                                              const PairingNonce& nonce_b) {
    return Transcript(kSasDomain)
        .add(pairing_id)
        .add(signing_key)
        .add(key_agreement_key)
        .add(user_public_key)
        .add(nonce_a)
        .add(nonce_b)
        .digest();
}

std::string pairingSasFromDigest(const crypto::Sha256Digest& digest) {
    uint64_t value = 0;
    for (size_t index = 0; index < 8; ++index) value = (value << 8) | digest[index];
    value %= 1000000u;
    std::string out(kPairingSasDigits, '0');
    for (size_t index = kPairingSasDigits; index > 0; --index) {
        out[index - 1] = static_cast<char>('0' + value % 10);
        value /= 10;
    }
    return out;
}

Result<std::string> pairingSas(const PairingId& pairing_id, const crypto::P256PublicKey& signing_key,
                               const crypto::P256PublicKey& key_agreement_key, const crypto::P256PublicKey& user_public_key,
                               const PairingNonce& nonce_a, const PairingNonce& nonce_b) {
    const Result<crypto::Sha256Digest> digest =
        pairingSasDigest(pairing_id, signing_key, key_agreement_key, user_public_key, nonce_a, nonce_b);
    if (!digest.ok()) return digest.error();
    return pairingSasFromDigest(digest.value());
}

bool validPairingSas(std::string_view sas) noexcept {
    return sas.size() == kPairingSasDigits && std::all_of(sas.begin(), sas.end(), [](char c) { return c >= '0' && c <= '9'; });
}

std::string pairingSasDisplay(std::string_view sas) {
    if (!validPairingSas(sas)) return std::string(sas);
    return std::string(sas.substr(0, 3)) + " " + std::string(sas.substr(3));
}

Result<crypto::Sha256Digest> pairingQrTag(const PairingId& pairing_id, const crypto::P256PublicKey& signing_key,
                                          const crypto::P256PublicKey& key_agreement_key,
                                          const crypto::P256PublicKey& user_public_key, const PairingCommit& commit) {
    return Transcript(kQrDomain).add(pairing_id).add(signing_key).add(key_agreement_key).add(user_public_key).add(commit).digest();
}

std::string pairingQrTextFromTag(const PairingId& pairing_id, const crypto::Sha256Digest& tag) {
    std::string text(kQrPrefix);
    text += std::to_string(kPairingQrVersion);
    text += ':';
    text += codec::toHexUpper(pairing_id);
    text += ':';
    text += codec::toHexUpper(tag);
    return text;
}

Result<std::string> pairingQrText(const PairingId& pairing_id, const crypto::P256PublicKey& signing_key,
                                  const crypto::P256PublicKey& key_agreement_key,
                                  const crypto::P256PublicKey& user_public_key, const PairingCommit& commit) {
    const Result<crypto::Sha256Digest> tag = pairingQrTag(pairing_id, signing_key, key_agreement_key, user_public_key, commit);
    if (!tag.ok()) return tag.error();
    return pairingQrTextFromTag(pairing_id, tag.value());
}

Result<PairingQr> parsePairingQr(std::string_view text) {
    const Error not_pairing = makeError(ErrorCode::Format, "text is not a device pairing QR code");
    if (text.substr(0, kQrPrefix.size()) != kQrPrefix) return not_pairing;
    const std::string_view rest = text.substr(kQrPrefix.size());
    const size_t colon = rest.find(':');
    if (colon == std::string_view::npos || colon == 0 || colon > 3) return not_pairing;
    const std::string_view version = rest.substr(0, colon);
    if (!std::all_of(version.begin(), version.end(), [](char c) { return c >= '0' && c <= '9'; }) ||
        (version.size() > 1 && version[0] == '0')) {
        return not_pairing;
    }
    if (version != "1") return makeError(ErrorCode::Unsupported, "device pairing QR code has an unsupported version");
    if (text.size() != kPairingQrTextSize) return not_pairing;
    const std::string_view body = rest.substr(colon + 1);
    PairingQr out;
    if (body.size() != 2 * kPairingIdSize + 1 + 2 * crypto::kSha256Size || body[2 * kPairingIdSize] != ':' ||
        !upperHexBytes(body.substr(0, 2 * kPairingIdSize), out.pairing_id) ||
        !upperHexBytes(body.substr(2 * kPairingIdSize + 1), out.tag)) {
        return not_pairing;
    }
    return out;
}

Status verifyPairingQr(std::string_view text, const PairingId& pairing_id, const crypto::P256PublicKey& signing_key,
                       const crypto::P256PublicKey& key_agreement_key, const crypto::P256PublicKey& user_public_key,
                       const PairingCommit& commit) {
    const Result<PairingQr> parsed = parsePairingQr(text);
    if (!parsed.ok()) return parsed.error();
    if (parsed.value().pairing_id != pairing_id) {
        return makeError(ErrorCode::InvalidArgument, "pairing QR code belongs to a different request");
    }
    const Result<crypto::Sha256Digest> expected = pairingQrTag(pairing_id, signing_key, key_agreement_key, user_public_key, commit);
    if (!expected.ok()) return expected.error();
    if (!crypto::constantTimeEqual(expected.value(), parsed.value().tag)) {
        return makeError(ErrorCode::VerificationFailed, "pairing QR code does not match the request (keys differ)");
    }
    return okStatus();
}

}  // namespace ithaca::ap::secure
