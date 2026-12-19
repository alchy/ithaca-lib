// @component ap_secure
// @purpose   Vnitrni pomocnici obalu: prolog ap obalu, sestaveni podepsaneho overovaciho ramce, jednorazovy klic z portu nahody.
// @depends   core, crypto
// @thread    any
#pragma once

#include <ithaca/ap/secure/auth_frame.h>
#include <ithaca/ap/secure/random_source.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/crypto/x25519.h>

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace ithaca::ap::secure::detail {

// Prolog obalu relay.
inline constexpr std::string_view kRelayPrologue = "ap/1 relay";

// Delky zprav handshaku na drate (bez delkoveho prefixu).
inline constexpr size_t kHandshakeKeyOnlySize = crypto::kX25519KeySize;                    // "e"
inline constexpr size_t kHandshakeKeyAndTagSize = crypto::kX25519KeySize + kFrameTagSize;  // "e, ee" / "e, es"

inline ByteView bytesOf(std::string_view text) noexcept {
    return ByteView(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}

// Prolog ap obalu: "ap/1 e2e" (nebo "ap/1 e2e-contact" pro same_account = false)
//                  || 0x00 || device_id volajiciho || device_id cile
//                  || 0x00 || u16_be(delka application) || application.
inline std::vector<uint8_t> endToEndPrologue(const DeviceId& initiator, const DeviceId& responder,
                                             std::string_view application = {}, bool same_account = true) {
    static constexpr std::string_view kContext = "ap/1 e2e";
    static constexpr std::string_view kContactContext = "ap/1 e2e-contact";
    const std::string_view context = same_account ? kContext : kContactContext;
    std::vector<uint8_t> prologue(context.begin(), context.end());
    prologue.push_back(0x00);
    prologue.insert(prologue.end(), initiator.begin(), initiator.end());
    prologue.insert(prologue.end(), responder.begin(), responder.end());
    prologue.push_back(0x00);
    const uint16_t app_len = static_cast<uint16_t>(application.size());
    prologue.push_back(static_cast<uint8_t>(app_len >> 8));
    prologue.push_back(static_cast<uint8_t>(app_len & 0xFF));
    prologue.insert(prologue.end(), application.begin(), application.end());
    return prologue;
}

// Jednorazovy soukromy klic X25519 (32 B) z portu nahody.
inline Result<crypto::SecretBytes> ephemeralPrivateKey(RandomSource& random) {
    crypto::SecretBytes key(crypto::kX25519KeySize);
    const Status status = random.fill(key.mutableView());
    if (!status.ok()) return status;
    return key;
}

// Otevreny text overovaciho ramce: podpis handshaku klicem cipu a seznam verzi.
inline Result<std::vector<uint8_t>> signedAuthFrame(crypto::DeviceKeys& device_keys, Envelope envelope, HandshakeRole role,
                                                    const HandshakeHash& handshake_hash,
                                                    std::span<const uint16_t> protocol_versions) {
    Result<crypto::P256Signature> signature = device_keys.sign(handshakeSignatureInput(envelope, role, handshake_hash));
    if (!signature.ok()) return signature.error();
    AuthFrame frame;
    frame.signing_key = device_keys.signingPublicKey();
    frame.signature = signature.value();
    frame.protocol_versions.assign(protocol_versions.begin(), protocol_versions.end());
    return encodeAuthFrame(frame);
}

inline void appendBytes(std::vector<uint8_t>& out, ByteView bytes) { out.insert(out.end(), bytes.begin(), bytes.end()); }

}  // namespace ithaca::ap::secure::detail
