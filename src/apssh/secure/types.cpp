// @component apssh_secure
// @purpose   Jmena roli a duvodu selhani obalu podle katalogu logu.
// @depends   -
// @thread    any
#include <ithaca/apssh/secure/types.h>

namespace ithaca::apssh::secure {

const char* handshakeRoleName(HandshakeRole role) noexcept {
    return role == HandshakeRole::Initiator ? "init" : "resp";
}

const char* handshakeFailureName(HandshakeFailure failure) noexcept {
    switch (failure) {
        case HandshakeFailure::None:             return "";
        case HandshakeFailure::MessageLength:    return "message_length";
        case HandshakeFailure::DecryptFailed:    return "decrypt_failed";
        case HandshakeFailure::AuthFrameInvalid: return "auth_frame_invalid";
        case HandshakeFailure::PeerIsSelf:       return "peer_is_self";
        case HandshakeFailure::PeerMismatch:     return "peer_mismatch";
        case HandshakeFailure::SignatureInvalid: return "signature_invalid";
        case HandshakeFailure::VersionMismatch:  return "version_mismatch";
        case HandshakeFailure::PeerUnknown:      return "peer_unknown";
        case HandshakeFailure::ListFork:         return "list_fork";
        case HandshakeFailure::ListRejected:     return "list_rejected";
        case HandshakeFailure::Closed:           return "closed";
        case HandshakeFailure::Timeout:          return "timeout";
        case HandshakeFailure::ListStateInvalid: return "list_state_invalid";
    }
    return "";
}

}  // namespace ithaca::apssh::secure
