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
// Chyba: NotFound (jmeno), Io, Timeout, VerificationFailed (certifikat), Format (odpoved neni
// HTTP nebo je telo vetsi nez mez), InvalidArgument (cesta). Stav jiny nez 200 chyba NENI.
Result<HttpResponse> httpGet(const RelayAddress& relay, std::string_view path_and_query, const TransportOptions& options,
                             ConnectFailure* failure = nullptr);

// Totez s vlastni hlavickou Accept (vychozi verze posila application/json). Napr. DoH JSON u Cloudflare
// zada "application/dns-json". `accept` = neprazdne tisknutelne ASCII, jinak InvalidArgument.
Result<HttpResponse> httpGet(const RelayAddress& relay, std::string_view path_and_query, std::string_view accept,
                             const TransportOptions& options, ConnectFailure* failure = nullptr);

// Totez s explicitnim cilem TCP `connect_host` (napr. "1.1.1.1" pro DoH bez UDP DNS).
// TLS SNI, overeni certifikatu, proxy tunel i hlavicka Host stale pouzivaji `relay.host`.
// Prazdne `connect_host` se chova stejne jako predesla verze.
Result<HttpResponse> httpGet(const RelayAddress& relay, std::string_view path_and_query, std::string_view accept,
                             std::string_view connect_host, const TransportOptions& options,
                             ConnectFailure* failure = nullptr);

}  // namespace ithaca::ap::transport
