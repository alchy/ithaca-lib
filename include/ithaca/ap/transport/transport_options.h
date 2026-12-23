// @component ap_transport
// @purpose   Volby spojeni k relay spolecne pro WebSocket i HTTP: duvera TLS, casove meze, meze velikosti, keepalive.
// @depends   crypto
// @thread    any
#pragma once

#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/crypto/tls.h>

#include <cstddef>
#include <functional>
#include <string>
#include <utility>

namespace ithaca::ap::transport {

// Pamet `proxy_password` se nuluje (secureZero celeho bufferu): pri zaniku kazde kopie a pri prirazeni
// (stare heslo cile), takze heslo nezustane v uvolnene pameti haldy (NEON-27). Deklarovane je jen
// kopirovaci prirazeni a destruktor, zadny konstruktor: struktura zustava agregatem
// (TransportOptions{.connect_timeout_ms = 5} funguje). Presun je proto kopie (zdroj si heslo nechava
// a vynuluje ho svym destruktorem) a neni noexcept.
struct TransportOptions {
    TransportOptions& operator=(const TransportOptions& other) {
        if (this != &other) {
            wipeProxyPassword();
            copyFields(other);
        }
        return *this;
    }
    ~TransportOptions() { wipeProxyPassword(); }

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
    // Hlavicka User-Agent; prazdna = "ap/<verze knihovny>".
    std::string user_agent;
    // HTTP proxy (docs/ap/proxy.md): "auto" (system), "none", nebo "http://[uzivatel@]host:port".
    std::string proxy = "auto";
    // Heslo k proxy (jen Basic, jen s uzivatelem v `proxy`); nikdy se neuklada ani neloguje.
    std::string proxy_password;
    // Po navazani spojeni: "host:port" pouzite proxy, nebo prazdne (napremo). Z vlakna spojeni.
    std::function<void(const std::string&)> on_proxy;

    // Vynuluje cely buffer hesla (i kapacitu za koncem) a heslo vyprazdni. Vlakno: vlastnik objektu.
    void wipeProxyPassword() noexcept {
        proxy_password.resize(proxy_password.capacity());   // bez realokace: kapacita se nemeni
        crypto::secureZero(proxy_password.data(), proxy_password.size());
        proxy_password.clear();
    }

private:
    // Prirazeni po polich (heslo cile uz je vynulovane); nove pole sem pridat taky.
    void copyFields(const TransportOptions& o) {
        trust = o.trust; connect_timeout_ms = o.connect_timeout_ms; open_timeout_ms = o.open_timeout_ms;
        max_message_size = o.max_message_size; max_http_body_size = o.max_http_body_size;
        ping_interval_ms = o.ping_interval_ms; close_timeout_ms = o.close_timeout_ms; user_agent = o.user_agent;
        proxy = o.proxy; proxy_password = o.proxy_password; on_proxy = o.on_proxy;
    }
};

}  // namespace ithaca::ap::transport
