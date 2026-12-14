// @component apssh_secure
// @purpose   Implementace overovaciho ramce, jeho kontrol 1-5 a ramce stavu seznamu.
// @depends   apssh_codec
// @thread    any
#include <ithaca/apssh/secure/auth_frame.h>

#include <ithaca/apssh/codec/cbor.h>
#include <ithaca/apssh/secure/fingerprint.h>
#include <ithaca/apssh/secure/signatures.h>

#include <algorithm>
#include <cstring>

namespace ithaca::apssh::secure {

namespace {

constexpr size_t kProtocolVersionsMax = 8;

}  // namespace

bool validProtocolVersions(std::span<const uint16_t> versions) noexcept {
    if (versions.empty() || versions.size() > kProtocolVersionsMax) return false;
    for (size_t i = 0; i < versions.size(); ++i) {
        if (versions[i] == 0) return false;
        if (i > 0 && versions[i - 1] >= versions[i]) return false;
    }
    return true;
}

Result<std::vector<uint8_t>> encodeAuthFrame(const AuthFrame& frame) {
    if (!validProtocolVersions(frame.protocol_versions)) {
        return makeError(ErrorCode::InvalidArgument, "protocol_versions must be 1 to 8 ascending numbers 1..65535");
    }
    codec::CborValue versions = codec::CborValue::array();
    for (const uint16_t version : frame.protocol_versions) versions.append(codec::CborValue::unsignedInteger(version));
    codec::CborValue map = codec::CborValue::map();
    map.set("signing_key", codec::CborValue::bytes(frame.signing_key));
    map.set("signature", codec::CborValue::bytes(frame.signature));
    map.set("protocol_versions", std::move(versions));
    return codec::encodeCbor(map);
}

Result<AuthFrame> decodeAuthFrame(ByteView plaintext) {
    const Result<codec::CborValue> decoded = codec::decodeCbor(plaintext);
    if (!decoded.ok()) return decoded.error();
    const codec::CborValue& map = decoded.value();
    if (!map.hasExactKeys({"signing_key", "signature", "protocol_versions"})) {
        return makeError(ErrorCode::Format, "auth_frame: not a map with exactly the schema keys");
    }
    const codec::CborValue& signing_key = *map.find("signing_key");
    const codec::CborValue& signature = *map.find("signature");
    const codec::CborValue& versions = *map.find("protocol_versions");
    if (!signing_key.isBytesOfSize(crypto::kP256PublicKeySize) || !signature.isBytesOfSize(crypto::kP256SignatureSize)) {
        return makeError(ErrorCode::Format, "auth_frame: signing_key or signature has a wrong type or size");
    }
    AuthFrame frame;
    const Result<crypto::P256PublicKey> key = crypto::p256ParsePublicKey(signing_key.asBytes());
    if (!key.ok()) return makeError(ErrorCode::Format, "auth_frame: signing_key is not a valid P-256 point");
    frame.signing_key = key.value();
    std::memcpy(frame.signature.data(), signature.asBytes().data(), frame.signature.size());

    if (!versions.isArray() || versions.size() == 0 || versions.size() > kProtocolVersionsMax) {
        return makeError(ErrorCode::Format, "auth_frame: protocol_versions is not an array of 1 to 8 items");
    }
    for (size_t i = 0; i < versions.size(); ++i) {
        const codec::CborValue& item = versions.at(i);
        if (!item.isUnsigned() || item.asUnsigned() < 1 || item.asUnsigned() > 65535) {
            return makeError(ErrorCode::Format, "auth_frame: protocol version is not a number 1..65535");
        }
        frame.protocol_versions.push_back(static_cast<uint16_t>(item.asUnsigned()));
    }
    if (!validProtocolVersions(frame.protocol_versions)) {
        return makeError(ErrorCode::Format, "auth_frame: protocol_versions are not ascending");
    }
    return frame;
}

Result<AuthFrameVerdict> checkAuthFrame(ByteView plaintext, const AuthFrameExpectation& expectation) {
    AuthFrameVerdict verdict;

    // 1: platne deterministicke CBOR podle schematu, signing_key je platny bod.
    Result<AuthFrame> frame = decodeAuthFrame(plaintext);
    if (!frame.ok()) {
        if (frame.error().code != ErrorCode::Format) return frame.error();
        verdict.failure = HandshakeFailure::AuthFrameInvalid;
        return verdict;
    }

    // 2: protejsek neposlal muj vlastni podpisovy klic (odraz vlastniho ramce).
    if (expectation.own_signing_key != nullptr && frame.value().signing_key == *expectation.own_signing_key) {
        verdict.failure = HandshakeFailure::PeerIsSelf;
        return verdict;
    }

    // 3: otisk klice je device_id protejsku z prologu.
    const Result<DeviceId> peer_device_id = deviceIdOf(frame.value().signing_key);
    if (!peer_device_id.ok()) return peer_device_id.error();
    if (expectation.expected_peer_device_id != nullptr && peer_device_id.value() != *expectation.expected_peer_device_id) {
        verdict.failure = HandshakeFailure::PeerMismatch;
        return verdict;
    }

    // 4: podpis plati pro kontext obalu, roli protejsku a vlastni h.
    const Status signature = crypto::p256Verify(
        frame.value().signing_key,
        handshakeSignatureInput(expectation.envelope, expectation.peer_role, expectation.handshake_hash),
        frame.value().signature);
    if (!signature.ok()) {
        // Podpis s r nebo s mimo rozsah hlasi crypto jako InvalidArgument - i to je neplatny podpis.
        if (signature.code == ErrorCode::Internal) return signature;
        verdict.failure = HandshakeFailure::SignatureInvalid;
        return verdict;
    }

    // 5: verze z prologu (1) je nejvyssi spolecna verze obou stran.
    uint16_t highest_common = 0;
    for (const uint16_t version : frame.value().protocol_versions) {
        const auto& own = expectation.own_protocol_versions;
        if (std::find(own.begin(), own.end(), version) != own.end()) highest_common = (std::max)(highest_common, version);
    }
    if (highest_common != kProtocolVersion) {
        verdict.failure = HandshakeFailure::VersionMismatch;
        return verdict;
    }

    verdict.peer_device_id = peer_device_id.value();
    verdict.frame = frame.take();
    return verdict;
}

Result<std::vector<uint8_t>> encodeListStateFrame(const ListState& state) {
    if (state.version == 0) return makeError(ErrorCode::InvalidArgument, "device_list_version must be at least 1");
    codec::CborValue map = codec::CborValue::map();
    map.set("device_list_version", codec::CborValue::unsignedInteger(state.version));
    map.set("device_list_hash", codec::CborValue::bytes(state.hash));
    return codec::encodeCbor(map);
}

Result<ListState> decodeListStateFrame(ByteView plaintext) {
    const Result<codec::CborValue> decoded = codec::decodeCbor(plaintext);
    if (!decoded.ok()) return decoded.error();
    const codec::CborValue& map = decoded.value();
    if (!map.hasExactKeys({"device_list_version", "device_list_hash"})) {
        return makeError(ErrorCode::Format, "list_state_frame: not a map with exactly the schema keys");
    }
    const codec::CborValue& version = *map.find("device_list_version");
    const codec::CborValue& hash = *map.find("device_list_hash");
    if (!version.isUnsigned() || version.asUnsigned() < 1 || version.asUnsigned() > 0xFFFFFFFFull ||
        !hash.isBytesOfSize(crypto::kSha256Size)) {
        return makeError(ErrorCode::Format, "list_state_frame: version or hash has a wrong type, size or range");
    }
    ListState state;
    state.version = static_cast<uint32_t>(version.asUnsigned());
    std::memcpy(state.hash.data(), hash.asBytes().data(), state.hash.size());
    return state;
}

}  // namespace ithaca::apssh::secure
