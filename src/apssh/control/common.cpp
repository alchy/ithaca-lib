// @component apssh_control
// @purpose   Jmena duvodu konce ridiciho spojeni podle katalogu logu.
// @depends   -
// @thread    any
#include <ithaca/apssh/control/common.h>

namespace ithaca::apssh::control {

const char* closeReasonName(CloseReason reason) noexcept {
    switch (reason) {
        case CloseReason::None:              return "";
        case CloseReason::Local:             return "local";
        case CloseReason::Peer:              return "peer";
        case CloseReason::Network:           return "network";
        case CloseReason::KeepaliveTimeout:  return "keepalive_timeout";
        case CloseReason::ByeShutdown:       return "bye_shutdown";
        case CloseReason::ByeReplaced:       return "bye_replaced";
        case CloseReason::ByeRevoked:        return "bye_revoked";
        case CloseReason::ByeInvalid:        return "bye_invalid";
        case CloseReason::ByeExpired:        return "bye_expired";
        case CloseReason::DecryptFailed:     return "decrypt_failed";
        case CloseReason::ProtocolViolation: return "protocol_error";
        case CloseReason::HandshakeFailed:   return "";
        case CloseReason::TokenInvalid:      return "token_invalid";
        case CloseReason::PairTimeout:       return "pair_timeout";
    }
    return "";
}

}  // namespace ithaca::apssh::control
