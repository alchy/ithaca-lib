// @component ap_transport
// @purpose   Maly klient HTTP/1.1 pres TLS: jedno GET na relay s casovou mezi a mezi velikosti tela (verejne API relay, napr. compat).
// @depends   core
// @thread    any
//
// Jen to, co zarizeni potrebuje pro verejne API relay: GET, odpoved s Content-Length, po castech
// (chunked) nebo do konce spojeni, zadna presmerovani, zadne cookies, spojeni se po odpovedi
// zavre. Stejne TLS a stejne overeni certifikatu jako WebSocket (transport_options.h).
// Blokuje nejdele TransportOptions::open_timeout_ms (+ preklad jmena). NENI RT-SAFE.
#pragma once

#include <ithaca/ap/transport/link.h>
#include <ithaca/ap/transport/relay_address.h>
#include <ithaca/ap/transport/transport_options.h>
#include <ithaca/ap/transport/websocket_codec.h>
#include <ithaca/core/result.h>

#include <string>
#include <string_view>

namespace ithaca::ap::transport {

struct HttpResponse {
    HttpHead    head;   // stav a hlavicky
    std::string body;
};

// GET https://<relay><path_and_query>. `failure` (smi byt nullptr) dostane duvod selhani spojeni
// podle katalogu (dns, tcp, tls, certificate, timeout; websocket = vadna odpoved HTTP).
// `accept` urcuje hodnotu hlavicky Accept (musi byt neprazdny tisknutelny ASCII bez \r a \n).
// Chyba: NotFound (jmeno), Io, Timeout, VerificationFailed (certifikat), Format (odpoved neni
// HTTP nebo je telo vetsi nez mez), InvalidArgument (cesta, User-Agent nebo Accept). Stav jiny nez 200 chyba NENI.
Result<HttpResponse> httpGet(const RelayAddress& relay, std::string_view path_and_query, const TransportOptions& options,
                             ConnectFailure* failure = nullptr, std::string_view accept = "application/json");

}  // namespace ithaca::ap::transport
