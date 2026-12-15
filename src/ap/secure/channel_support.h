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

// Prolog ap obalu: "ap/1 e2e" || 0x00 || device_id volajiciho || device_id cile (76 B). Kdyz je zadana aplikace
// (relace z fasady a automatu), prolog ji nese tez: "ap/1 e2e app" || 0x00 || id volajiciho || id cile || aplikace.
// Relay tak nemuze relaci jedne aplikace vydat za relaci jine (handshake se pak neotevre).
inline std::vector<uint8_t> endToEndPrologue(const DeviceId& initiator, const DeviceId& responder,
                                             std::string_view application = {}) {
    static constexpr std::string_view kContext = "ap/1 e2e";
    static constexpr std::string_view kContextWithApplication = "ap/1 e2e app";
    const std::string_view context = application.empty() ? kContext : kContextWithApplication;
    std::vector<uint8_t> prologue(context.begin(), context.end());
    prologue.push_back(0x00);
    prologue.insert(prologue.end(), initiator.begin(), initiator.end());
    prologue.insert(prologue.end(), responder.begin(), responder.end());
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
