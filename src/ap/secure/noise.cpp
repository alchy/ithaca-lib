// @component ap_secure
// @purpose   Implementace Noise NN a NK (25519, ChaChaPoly, SHA256) nad komponentou crypto.
// @depends   crypto
// @thread    any
#include <ithaca/ap/secure/noise.h>

#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/hash.h>

#include <array>
#include <cstring>
#include <limits>
#include <string_view>
#include <utility>

namespace ithaca::ap::secure {

namespace {

constexpr size_t kKeySize = 32;
constexpr size_t kDhSize = crypto::kX25519KeySize;
constexpr uint64_t kMaximumNonce = (std::numeric_limits<uint64_t>::max)();   // vyhrazeno pro REKEY

// Jmena sad maji presne 32 bajtu, takze pocatecni h = jmeno (bez hashovani).
constexpr std::string_view kNameNN = "Noise_NN_25519_ChaChaPoly_SHA256";
constexpr std::string_view kNameNK = "Noise_NK_25519_ChaChaPoly_SHA256";
static_assert(kNameNN.size() == crypto::kSha256Size && kNameNK.size() == crypto::kSha256Size);

// Nonce ChaCha20-Poly1305: 4 nulove bajty || citac 64 bitu little-endian.
std::array<uint8_t, crypto::kAeadNonceSize> nonceBytes(uint64_t counter) noexcept {
    std::array<uint8_t, crypto::kAeadNonceSize> nonce{};
    for (size_t i = 0; i < 8; ++i) nonce[4 + i] = static_cast<uint8_t>(counter >> (8 * i));
    return nonce;
}

// HKDF ze specifikace Noise se dvema vystupy:
//   temp = HMAC(chaining_key, ikm); out1 = HMAC(temp, 0x01); out2 = HMAC(temp, out1 || 0x02)
struct HkdfPair {
    crypto::Sha256Digest first{};
    crypto::Sha256Digest second{};
    ~HkdfPair() {
        crypto::secureZero(first.data(), first.size());
        crypto::secureZero(second.data(), second.size());
    }
};

Status noiseHkdf(ByteView chaining_key, ByteView input_key_material, HkdfPair& out) {
    Result<crypto::Sha256Digest> temp = crypto::hmacSha256(chaining_key, input_key_material);
    if (!temp.ok()) return temp.error();
    const uint8_t one = 0x01;
    Result<crypto::Sha256Digest> first = crypto::hmacSha256(temp.value(), ByteView(&one, 1));
    Status status = okStatus();
    if (first.ok()) {
        std::array<uint8_t, crypto::kSha256Size + 1> block{};
        std::memcpy(block.data(), first.value().data(), crypto::kSha256Size);
        block[crypto::kSha256Size] = 0x02;
        Result<crypto::Sha256Digest> second = crypto::hmacSha256(temp.value(), block);
        crypto::secureZero(block.data(), block.size());
        if (second.ok()) {
            out.first = first.value();
            out.second = second.value();
            crypto::secureZero(second.value().data(), crypto::kSha256Size);
        } else {
            status = second.error();
        }
        crypto::secureZero(first.value().data(), crypto::kSha256Size);
    } else {
        status = first.error();
    }
    crypto::secureZero(temp.value().data(), crypto::kSha256Size);
    return status;
}

}  // namespace

// ---- NoiseCipher --------------------------------------------------------------------------------

NoiseCipher::NoiseCipher(crypto::SecretBytes key) noexcept {
    if (key.size() == kKeySize) key_ = std::move(key);
}

Result<std::vector<uint8_t>> NoiseCipher::encrypt(ByteView associated_data, ByteView plaintext) {
    if (!hasKey()) return std::vector<uint8_t>(plaintext.begin(), plaintext.end());
    if (nonce_ == kMaximumNonce) return makeError(ErrorCode::Internal, "Noise nonce is exhausted");
    Result<std::vector<uint8_t>> sealed = crypto::aeadSeal(crypto::AeadAlgorithm::ChaCha20Poly1305, key_.view(),
                                                           nonceBytes(nonce_), associated_data, plaintext);
    if (sealed.ok()) ++nonce_;
    return sealed;
}

Result<std::vector<uint8_t>> NoiseCipher::decrypt(ByteView associated_data, ByteView ciphertext) {
    if (!hasKey()) return std::vector<uint8_t>(ciphertext.begin(), ciphertext.end());
    if (nonce_ == kMaximumNonce) return makeError(ErrorCode::Internal, "Noise nonce is exhausted");
    Result<crypto::SecretBytes> opened = crypto::aeadOpen(crypto::AeadAlgorithm::ChaCha20Poly1305, key_.view(),
                                                          nonceBytes(nonce_), associated_data, ciphertext);
    if (!opened.ok()) return opened.error();
    ++nonce_;
    const ByteView plain = opened.value().view();
    return std::vector<uint8_t>(plain.begin(), plain.end());
}

Status NoiseCipher::rekey() {
    if (!hasKey()) return makeError(ErrorCode::InvalidArgument, "Noise cipher has no key to rekey");
    const std::array<uint8_t, kKeySize> zeros{};
    Result<std::vector<uint8_t>> sealed = crypto::aeadSeal(crypto::AeadAlgorithm::ChaCha20Poly1305, key_.view(),
                                                           nonceBytes(kMaximumNonce), ByteView(), zeros);
    if (!sealed.ok()) return sealed.error();
    if (sealed.value().size() < kKeySize) return makeError(ErrorCode::Internal, "Noise rekey output is too short");
    key_ = crypto::SecretBytes(ByteView(sealed.value().data(), kKeySize));
    crypto::secureZero(sealed.value().data(), sealed.value().size());
    return okStatus();
}

// ---- NoiseHandshake -----------------------------------------------------------------------------

Result<NoiseHandshake> NoiseHandshake::create(const Config& config) {
    NoiseHandshake handshake;
    handshake.pattern_ = config.pattern;
    handshake.initiator_ = config.initiator;

    const std::string_view name = config.pattern == NoisePattern::NN ? kNameNN : kNameNK;
    std::memcpy(handshake.hash_.data(), name.data(), name.size());
    handshake.chaining_key_ = crypto::SecretBytes(ByteView(handshake.hash_));

    Result<crypto::X25519KeyPair> ephemeral = crypto::x25519KeyPairFromPrivateKey(config.ephemeral_private_key);
    if (!ephemeral.ok()) return ephemeral.error();
    handshake.ephemeral_ = ephemeral.take();

    Status status = handshake.mixHash(config.prologue);
    if (!status.ok()) return status;

    if (config.pattern == NoisePattern::NK) {
        // Predzprava "<- s": obe strany primichaji staticky verejny klic odpovidajiciho.
        if (config.initiator) {
            if (config.responder_static_key.size() != kDhSize) {
                return makeError(ErrorCode::InvalidArgument, "Noise NK initiator needs the responder static key (32 bytes)");
            }
            std::memcpy(handshake.remote_static_.data(), config.responder_static_key.data(), kDhSize);
        } else {
            Result<crypto::X25519KeyPair> static_pair = crypto::x25519KeyPairFromPrivateKey(config.static_private_key);
            if (!static_pair.ok()) return static_pair.error();
            handshake.static_private_key_ = std::move(static_pair.value().private_key);
            handshake.remote_static_ = static_pair.value().public_key;   // u odpovidajiciho je to jeho vlastni klic
        }
        status = handshake.mixHash(handshake.remote_static_);
        if (!status.ok()) return status;
    }
    return handshake;
}

bool NoiseHandshake::isMyTurn() const noexcept {
    if (step_ >= 2) return false;
    return (step_ == 0) == initiator_;
}

Status NoiseHandshake::mixHash(ByteView data) {
    std::vector<uint8_t> input(hash_.begin(), hash_.end());
    input.insert(input.end(), data.begin(), data.end());
    const Result<crypto::Sha256Digest> digest = crypto::sha256(input);
    if (!digest.ok()) return digest.error();
    hash_ = digest.value();
    return okStatus();
}

Status NoiseHandshake::mixKey(ByteView input_key_material) {
    HkdfPair pair;
    const Status status = noiseHkdf(chaining_key_.view(), input_key_material, pair);
    if (!status.ok()) return status;
    chaining_key_ = crypto::SecretBytes(ByteView(pair.first));
    cipher_ = NoiseCipher(crypto::SecretBytes(ByteView(pair.second)));
    return okStatus();
}

Result<std::vector<uint8_t>> NoiseHandshake::encryptAndHash(ByteView plaintext) {
    Result<std::vector<uint8_t>> ciphertext = cipher_.encrypt(hash_, plaintext);
    if (!ciphertext.ok()) return ciphertext;
    const Status status = mixHash(ciphertext.value());
    if (!status.ok()) return status;
    return ciphertext;
}

Result<std::vector<uint8_t>> NoiseHandshake::decryptAndHash(ByteView ciphertext) {
    Result<std::vector<uint8_t>> plaintext = cipher_.decrypt(hash_, ciphertext);
    if (!plaintext.ok()) return plaintext;
    const Status status = mixHash(ciphertext);
    if (!status.ok()) return status;
    return plaintext;
}

// Token "ee" nebo "es" (static_exchange): vypocita DH a primicha ho do klice.
Status NoiseHandshake::mixDh(bool static_exchange) {
    Result<crypto::SecretBytes> shared = makeError(ErrorCode::Internal, "unset");
    if (!static_exchange) {
        shared = crypto::x25519SharedSecret(ephemeral_.private_key.view(), remote_ephemeral_);
    } else if (initiator_) {
        // "es": jednorazovy klic iniciatora a staticky klic odpovidajiciho.
        shared = crypto::x25519SharedSecret(ephemeral_.private_key.view(), remote_static_);
    } else {
        shared = crypto::x25519SharedSecret(static_private_key_.view(), remote_ephemeral_);
    }
    if (!shared.ok()) {
        // Klic maleho radu (vysledek same nuly) je podvrzena zprava: stejne zachazeni jako s neplatnou znackou.
        if (shared.error().code == ErrorCode::InvalidArgument) {
            return makeError(ErrorCode::VerificationFailed, "Noise handshake: peer key is not usable");
        }
        return shared.error();
    }
    return mixKey(shared.value().view());
}

Result<std::vector<uint8_t>> NoiseHandshake::writeMessage(ByteView payload) {
    if (failed_) return makeError(ErrorCode::InvalidArgument, "Noise handshake already failed; discard the object");
    if (!isMyTurn()) return makeError(ErrorCode::InvalidArgument, "Noise handshake: not this side's turn to write");
    std::vector<uint8_t> message(ephemeral_.public_key.begin(), ephemeral_.public_key.end());
    Status status = mixHash(ephemeral_.public_key);   // token "e"
    if (status.ok() && step_ == 0 && pattern_ == NoisePattern::NK) status = mixDh(true);    // "es"
    if (status.ok() && step_ == 1) status = mixDh(false);                                   // "ee"
    if (!status.ok()) {
        failed_ = true;   // hash a klice uz jsou zmenene
        return status;
    }
    Result<std::vector<uint8_t>> sealed = encryptAndHash(payload);
    if (!sealed.ok()) {
        failed_ = true;
        return sealed;
    }
    message.insert(message.end(), sealed.value().begin(), sealed.value().end());
    ++step_;
    return message;
}

Result<std::vector<uint8_t>> NoiseHandshake::readMessage(ByteView message) {
    if (failed_) return makeError(ErrorCode::InvalidArgument, "Noise handshake already failed; discard the object");
    if (finished() || isMyTurn()) return makeError(ErrorCode::InvalidArgument, "Noise handshake: not this side's turn to read");
    if (message.size() < kDhSize) return makeError(ErrorCode::Format, "Noise handshake message is too short");
    std::memcpy(remote_ephemeral_.data(), message.data(), kDhSize);
    Status status = mixHash(remote_ephemeral_);   // token "e"
    if (status.ok() && step_ == 0 && pattern_ == NoisePattern::NK) status = mixDh(true);    // "es"
    if (status.ok() && step_ == 1) status = mixDh(false);                                   // "ee"
    if (!status.ok()) {
        failed_ = true;   // hash a klice uz jsou zmenene: opakovane cteni by michalo do poruseneho prepisu
        return status;
    }
    Result<std::vector<uint8_t>> payload = decryptAndHash(message.subspan(kDhSize));
    if (!payload.ok()) {
        failed_ = true;
        return payload;
    }
    ++step_;
    return payload;
}

Result<NoiseTransport> NoiseHandshake::split() {
    if (!finished()) return makeError(ErrorCode::InvalidArgument, "Noise handshake is not finished");
    HkdfPair pair;
    const Status status = noiseHkdf(chaining_key_.view(), ByteView(), pair);
    if (!status.ok()) return status;
    NoiseTransport transport;
    transport.initiator_to_responder = NoiseCipher(crypto::SecretBytes(ByteView(pair.first)));
    transport.responder_to_initiator = NoiseCipher(crypto::SecretBytes(ByteView(pair.second)));
    return transport;
}

}  // namespace ithaca::ap::secure
