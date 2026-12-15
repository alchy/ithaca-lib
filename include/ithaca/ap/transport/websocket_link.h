// @component apssh_transport
// @purpose   Adapter portu Link: klient WebSocketu (RFC 6455) pres TLS k relay - vlastni zasobnik nad sokety, bez proxy.
// @depends   -
// @thread    any
//
// Cesta 2 transportu (docs/apssh/design.md, A3): skutecne HTTPS / WebSocket na portu relay.
// Otevreni = preklad jmena, TCP (adresy po rade, Nagle vypnuty), TLS 1.3 / 1.2 s overenim
// certifikatu ulozistem systemu, zadost HTTP/1.1 o prechod a kontrola odpovedi. Linka pak nese
// binarni zpravy; ping serveru vraci pongem, zaviraci ramec vraci a hlasi jeho kod.
//
// Proxy (cesta 3, M1b) tento adapter neumi a nehleda. Misto pro ni: bud dalsi adapter portu Link
// nad zasobnikem systemu (WinHTTP, NSURLSession - rozhodne spike S7), nebo krok CONNECT vlozeny
// do SecureSocket::open mezi TCP a TLS. Vyber adapteru patri funkci typu LinkOpener.
#pragma once

#include <ithaca/apssh/transport/link.h>
#include <ithaca/apssh/transport/relay_address.h>
#include <ithaca/apssh/transport/transport_options.h>

#include <string>
#include <string_view>

namespace ithaca::net {
class Waker;
}

namespace ithaca::apssh::transport {

// Otevre WebSocket wss://<relay><path>. Blokuje nejdele options.open_timeout_ms (+ preklad
// jmena); `cancel` (smi byt nullptr) pokus ukonci. Vysledek rika duvod selhani podle katalogu
// (dns, tcp, tls, certificate, websocket, timeout). NENI RT-SAFE.
LinkOpenResult openWebSocketLink(const RelayAddress& relay, std::string_view path, const TransportOptions& options,
                                 net::Waker* cancel = nullptr);

// LinkOpener pro danou adresu, cestu a volby (hodnoty se zkopiruji).
LinkOpener webSocketOpener(RelayAddress relay, std::string path, TransportOptions options);

}  // namespace ithaca::apssh::transport
