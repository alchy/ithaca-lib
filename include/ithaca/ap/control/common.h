// @component ap_control
// @purpose   Spolecne typy automatu ridiciho spojeni: duvod konce spojeni, casove meze a zaznam zpravy pro testy.
// @depends   -
// @thread    any
//
// Casy jsou milisekundy od epochy (UTC) - jedny hodiny pro meze spojeni i pro casy ve zpravach
// (`issued_at` = now_ms / 1000). Automat hodiny nema: cas mu predava volajici.
#pragma once

#include <cstdint>
#include <vector>

namespace ithaca::ap::control {

// Proc ridici spojeni skoncilo (vycet close_reason katalogu logu).
enum class CloseReason : uint8_t {
    None = 0,           // spojeni bezi
    Local,              // zavrela ho tato strana (zadost aplikace)
    Peer,               // protejsek zavrel transport
    Network,            // chyba site
    KeepaliveTimeout,   // 60 s ticho
    ByeShutdown,        // prislo nebo odeslo `bye` s danym duvodem
    ByeReplaced,
    ByeRevoked,
    ByeInvalid,
    ByeExpired,
    DecryptFailed,      // ramec obalu nesel otevrit
    ProtocolViolation,  // chybna zprava ("protocol_error")
    HandshakeFailed,    // obal relay selhal driv, nez byl protejsek overen (v logu duvod handshake_failure)
    TokenInvalid,       // datova noha: relay odmitl session_token (zavreni WebSocketu kodem 4001)
    PairTimeout,        // datova noha: druha noha neprisla do 30 s (kod 4002)
};
// "local", "peer", ..., "protocol_error", "token_invalid", "pair_timeout"; pro None a HandshakeFailed prazdny text.
// Vlakno: libovolne, RT-SAFE.
const char* closeReasonName(CloseReason reason) noexcept;

// Casove meze ridiciho spojeni (ap-messages.md, uvod). Testy je smi zkratit.
struct ControlTiming {
    uint64_t ping_interval_ms = 25000;                    // `ping` kazdych 25 s
    uint64_t keepalive_timeout_ms = 60000;                // 60 s bez prijate zpravy = spojeni je mrtve
    uint64_t unregistered_limit_ms = 35ull * 60 * 1000;   // neregistrovane spojeni nejvys 35 minut (jen relay)
    uint64_t handshake_timeout_ms = 30000;                // od otevreni spojeni do overeni protejsku obalem relay
    // Jen relay: tolik nezodpovezenych `ping` a dalsi uz se neposle - spojeni skonci KeepaliveTimeout (klient,
    // ktery posila jiny provoz, ale na ping neodpovida); 0 = bez meze. Klient posila dalsi `ping` az po odpovedi na predchozi.
    uint32_t max_unanswered_pings = 4;
    // Jen klient: tak dlouho od revokeDevice / renameDevice ceka nova verze seznamu na verdikt relay
    // (prvni device_list_update po vysledku `hello`); pak OperationFailed{hello, unavailable}. 0 = bez meze.
    uint64_t list_confirm_timeout_ms = 30000;
};

// Zaznam jedne ridici zpravy v otevrenem tvaru (jen kdyz je zapnuty Config::record_messages).
// POZOR: obsahuje tokeny a kody - jen pro testy a ladeni, nikdy do logu.
struct WireMessage {
    bool                 outgoing = false;   // true = odeslala tato strana
    std::vector<uint8_t> plaintext;          // deterministicke CBOR zpravy
};

}  // namespace ithaca::ap::control
