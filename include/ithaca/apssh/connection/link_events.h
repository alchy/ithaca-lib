// @component apssh_connection
// @purpose   Udalosti o stavu linky spolecne ridicimu spojeni i relaci: pokus o spojeni, otevreni, selhani, konec, dalsi pokus, konec vlakna.
// @depends   apssh_transport, apssh_control
// @thread    any
#pragma once

#include <ithaca/apssh/control/common.h>
#include <ithaca/apssh/transport/link.h>

#include <cstdint>
#include <string>

namespace ithaca::apssh::connection {

// Zacina pokus o spojeni (cislo od 1; po navazanem spojeni znovu od 1).
struct LinkConnecting {
    int attempt = 0;
};
// Linka je otevrena (TCP, TLS s overenym certifikatem, WebSocket).
struct LinkOpened {
    int         attempt = 0;
    std::string description;   // "203.0.113.7:443, TLSv1.3"
};
// Pokus selhal; `detail` je anglicky text pro log.
struct LinkConnectFailed {
    int                       attempt = 0;
    transport::ConnectFailure failure = transport::ConnectFailure::None;
    std::string               detail;
};
// Otevrena linka skoncila. `reason` je duvod konce z pohledu protokolu (close_reason katalogu).
struct LinkDisconnected {
    transport::LinkCloseCause cause = transport::LinkCloseCause::Network;
    uint16_t                  code = 0;   // kod zavreni WebSocketu
    control::CloseReason      reason = control::CloseReason::None;
    std::string               detail;
};
// Dalsi pokus cislo `attempt` prijde za `delay_ms`.
struct RetryScheduled {
    int attempt = 0;
    int delay_ms = 0;
};
// Vlakno spojeni skoncilo; dalsi udalosti uz neprijdou.
struct ConnectionStopped {};

}  // namespace ithaca::apssh::connection
