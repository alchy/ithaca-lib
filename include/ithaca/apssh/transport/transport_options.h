// @component apssh_transport
// @purpose   Volby spojeni k relay spolecne pro WebSocket i HTTP: duvera TLS, casove meze, meze velikosti, keepalive.
// @depends   crypto
// @thread    any
#pragma once

#include <ithaca/crypto/tls.h>

#include <cstddef>
#include <functional>
#include <string>

namespace ithaca::apssh::transport {

struct TransportOptions {
    // Komu klient TLS veri. Vychozi = uloziste systemu; testy: crypto::TlsTrust::testRoot().
    crypto::TlsTrust trust;
    // Mez spojeni TCP pro vsechny adresy jmena dohromady.
    int connect_timeout_ms = 10000;
    // Mez celeho otevreni: TCP + TLS + odpoved HTTP (preklad jmena se nepocita - nejde prerusit).
    int open_timeout_ms = 20000;
    // Nejvetsi prijata zprava WebSocketu (vetsi = zavreni kodem 1009) a nejvetsi telo odpovedi HTTP.
    size_t max_message_size = 1u << 20;
    size_t max_http_body_size = 64u << 10;
    // Keepalive WebSocketu: po teto dobe ticha v prijmu posle linka ping; 0 = neposilat (ridici
    // spojeni ma vlastni `ping` protokolu). Bez jakekoli prijate zpravy po dvojnasobek doby +
    // 15 s linka konci jako Network.
    int ping_interval_ms = 0;
    // Jak dlouho se po close() ceka na zaviraci ramec protejsku.
    int close_timeout_ms = 3000;
    // Hlavicka User-Agent; prazdna = "apssh/<verze knihovny>".
    std::string user_agent;
    // HTTP proxy (docs/apssh/proxy.md): "auto" (system), "none", nebo "http://[uzivatel@]host:port".
    std::string proxy = "auto";
    // Heslo k proxy (jen Basic, jen s uzivatelem v `proxy`); nikdy se neuklada ani neloguje.
    std::string proxy_password;
    // Po navazani spojeni: "host:port" pouzite proxy, nebo prazdne (napremo). Z vlakna spojeni.
    std::function<void(const std::string&)> on_proxy;
};

}  // namespace ithaca::apssh::transport
