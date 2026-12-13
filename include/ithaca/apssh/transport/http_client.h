// @component apssh_transport
// @purpose   Maly klient HTTP/1.1 pres TLS: jedno GET na relay s casovou mezi a mezi velikosti tela (verejne API relay, napr. compat).
// @depends   core
// @thread    any
//
// Jen to, co zarizeni potrebuje pro verejne API relay: GET, odpoved s Content-Length, po castech
// (chunked) nebo do konce spojeni, zadna presmerovani, zadne cookies, spojeni se po odpovedi
// zavre. Stejne TLS a stejne overeni certifikatu jako WebSocket (transport_options.h).
// Blokuje nejdele TransportOptions::open_timeout_ms (+ preklad jmena). NENI RT-SAFE.
#pragma once

#include <ithaca/apssh/transport/link.h>
#include <ithaca/apssh/transport/relay_address.h>
#include <ithaca/apssh/transport/transport_options.h>
#include <ithaca/apssh/transport/websocket_codec.h>
#include <ithaca/core/result.h>

#include <string>
#include <string_view>

namespace ithaca::apssh::transport {

struct HttpResponse {
    HttpHead    head;   // stav a hlavicky
    std::string body;
};

// GET https://<relay><path_and_query>. `failure` (smi byt nullptr) dostane duvod selhani spojeni
// podle katalogu (dns, tcp, tls, certificate, timeout; websocket = vadna odpoved HTTP).
// Chyba: NotFound (jmeno), Io, Timeout, VerificationFailed (certifikat), Format (odpoved neni
// HTTP nebo je telo vetsi nez mez), InvalidArgument (cesta). Stav jiny nez 200 chyba NENI.
Result<HttpResponse> httpGet(const RelayAddress& relay, std::string_view path_and_query, const TransportOptions& options,
                             ConnectFailure* failure = nullptr);

}  // namespace ithaca::apssh::transport
