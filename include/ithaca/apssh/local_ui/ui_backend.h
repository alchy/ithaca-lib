// @component apssh_local_web
// @purpose   Rozhrani sluzby za webovym rozhranim (LocalUi): snimek stavu jako JSON, akce a odber zmen - plni ho LocalService (apssh gui) i jine aplikace nad knihovnou.
// @depends   -
// @thread    any
//
// LocalUi drzi ochranu HTTP (127.0.0.1, Host, Origin, token, heslo, CSP) a proud udalosti; co stranka
// vidi a co smi udelat, rozhoduje sluzba za timto rozhranim. Metody se volaji z vlaken serveru HTTP
// soubezne; `on_change` nesmi blokovat. NENI RT-SAFE.
#pragma once

#include <functional>
#include <string>
#include <string_view>

namespace ithaca::apssh::local_ui {

class UiBackend {
public:
    struct Reply {
        int         status = 200;   // stav HTTP
        std::string body;           // JSON: snimek, data akce nebo chyba {"error", "text"[, "params"]}
    };

    virtual ~UiBackend() = default;
    // Snimek stavu pro stranku (text JSON v UTF-8).
    virtual std::string snapshot() = 0;
    // Akce: `name` je cast cesty za /api/ ([a-z/-]+), `body` text JSON. Neznama akce = 404.
    virtual Reply action(std::string_view name, std::string_view body) = 0;
    // Odberatel zmen stavu (nullptr = zadny); LocalUi ho nastavi ve start() a zrusi ve stop().
    virtual void setOnChange(std::function<void()> on_change) = 0;
};

// Telo chybove odpovedi {"error": kod, "text": anglicky text}.
std::string errorBody(std::string_view code, std::string_view text);

}  // namespace ithaca::apssh::local_ui
