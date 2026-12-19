// @component ap_local_web
// @purpose   Mistni webove rozhrani aplikace: server HTTP na 127.0.0.1 nad UiBackend - stranka vlozena do programu, JSON API, proud udalosti a ochrana (token sezeni, Host, Origin, Sec-Fetch-Site, hlavicky bezpecnosti).
// @depends   core
// @thread    any
//
// Komponenta nezavisi na protokolu ani na SSH: sluzbu za rozhranim (UiBackend) a stranku (Options::assets)
// dava aplikace (sluzba = trida aplikace odvozena od UiBackend, stranka = pole Asset):
//   MyBackend service(...);
//   LocalUi::Options options;
//   options.assets = page.data(); options.asset_count = page.size();   // cmake/ApLocalUiAssets.cmake
//   auto ui = LocalUi::start(service, options);           // nastavi service.setOnChange
//   std::printf("%s\n", ui.value()->url().c_str());        // http://127.0.0.1:<port>/#token=...
//   ...
//   ui.value()->stop();                                    // pred koncem sluzby
//
// Cesty: GET / /app.css /app.js (stranka, bez dat, bez tokenu), GET /api/state (snimek), GET
// /api/events (text/event-stream: snimek hned a po kazde zmene, nejvys 10x za sekundu, jinak kazdych
// 10 s), POST /api/<akce> (UiBackend::action). Jine metody na znamych cestach = 405, jine cesty 404.
//
// Ochrana (rozhrani ovlada zarizeni, proto kazda vrstva zvlast):
//   * naslouchani VZDY jen na 127.0.0.1 (HttpServer);
//   * hlavicka Host musi byt 127.0.0.1:<port>, localhost:<port> nebo [::1]:<port> - jinak 421
//     (ochrana proti DNS rebinding);
//   * Origin, kdyz prisel, musi byt "http://" + jedna z tech hodnot - jinak 403; Sec-Fetch-Site jine
//     nez same-origin / none = 403 (CSRF); zadne hlavicky CORS, metoda OPTIONS neni;
//   * kazdy pozadavek /api/ nese token sezeni v hlavicce "Authorization: Bearer <token>" (porovnani
//     v konstantnim case) - jinak 401; token v adrese neplati; do stranky ho prinese fragment
//     odkazu #token=..., ktery prohlizec serveru neposle;
//   * s Options::password_check navic prihlaseni heslem (jinak 403 login_required), aby samotny
//     token (odkaz z terminalu ci z prikazove radky prohlizece) jinemu programu nestacil;
//   * akce jen POST s Content-Type application/json, telo nejvys 64 KiB (413);
//   * kazda odpoved: CSP bez inline skriptu a stylu a bez vnejsich zdroju, nosniff, zakaz ramu,
//     no-referrer, no-store, COOP / CORP same-origin.
// Pozadavky se nelogují; tela (kody z autentikatoru, heslo uctu cile) server po obsluze prepise.
// Chybove odpovedi: {"error": kod, "text": anglicky text} (kody v docs/api/ap_local_ui.md).
// Vlakna: start(), stop() a dotazy smi volat libovolne vlakno. Rozhrani ma vlakno rozesilani
// snimku a vlakna serveru HTTP. NENI RT-SAFE.
#pragma once

#include <ithaca/ap/local_ui/http_server.h>
#include <ithaca/ap/local_ui/ui_backend.h>
#include <ithaca/core/result.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace ithaca::ap::local_ui {

// Vlozeny soubor stranky (index.html, app.css, app.js); data jsou v programu od prekladu.
struct Asset {
    const char*          path;           // "/", "/app.css", "/app.js"
    const char*          content_type;
    const unsigned char* data;
    size_t               size;
};

// Porovna hodnotu hlavicky Authorization ("Bearer <token>") s tokenem v case nezavislem na obsahu.
// Vlakno: libovolne.
bool bearerMatches(std::string_view authorization, std::string_view token) noexcept;

// Spoustec prohlizece: soubor HTML `path`, ktery prohlizec hned presmeruje na `url` (odkaz s tokenem
// z LocalUi::url()). Program pak otevre prohlizec na CESTU K SOUBORU, ne na odkaz: token tak neni
// v argumentech procesu (xdg-open / open / prohlizec), ktere na Linuxu a macOS vidi i ostatni
// uzivatele pocitace. Soubor se pokazde zalozi znovu jen pro vlastnika (POSIX 0600, O_EXCL, bez
// nasledovani odkazu; na Windows ho chrani prava slozky profilu); program ho smaze pri konci.
// Vlakno: libovolne (I/O). Chyba: InvalidArgument (url neni odkaz na 127.0.0.1 s tokenem), Io.
Status writeLauncher(const std::string& path, std::string_view url);

class LocalUi {
public:
    struct Options {
        uint16_t port = 0;             // 0 = vybere system
        std::string token;             // prazdne = nahodny (32 B z crypto::randomBytes, base64url)
        int    refresh_ms = 10000;     // snimek do proudu i bez zmeny (odpocet, stav od relay)
        size_t max_streams = 8;        // soubezne otevrena okna; dalsi dostane 503
        // Heslo stranky: kdyz je zadane, API krome tokenu chce prihlaseni (POST /api/login {"password"}
        // vrati {"session"}, ktere pak kazdy pozadavek nese v hlavicce "X-Ap-Session"). Po 5 spatnych
        // pokusech se prihlaseni na 60 s odmita. Prazdne = jen token.
        std::function<bool(std::string_view)> password_check;
        // Stranka: pole souboru (cesta "/", "/app.css", "/app.js" ...), ktere musi rozhrani prezit;
        // povinne (nullptr = InvalidArgument). Aplikace si stranku vlozi cmake/ApLocalUiAssets.cmake
        // (parametr NAMESPACE).
        const Asset* assets = nullptr;
        size_t       asset_count = 0;
        // Vola se jednou pri prvnim nacteni "/" (napr. okamzite smazani spousteciho souboru HTML).
        std::function<void()> on_first_visit;
    };

    // Zacne naslouchat na 127.0.0.1 a nastavi `service.setOnChange`. `service` musi rozhrani prezit.
    // Chyba: Io (port obsazeny), InvalidArgument (token kratsi nez 16 znaku nebo s jinymi znaky nez
    // A-Z a-z 0-9 - _, chybi stranka Options::assets), Internal (nahoda).
    static Result<std::unique_ptr<LocalUi>> start(UiBackend& service, Options options);
    // stop().
    ~LocalUi();
    LocalUi(const LocalUi&) = delete;
    LocalUi& operator=(const LocalUi&) = delete;

    uint16_t           port() const noexcept;
    const std::string& token() const noexcept;
    // Odkaz pro prohlizec: "http://127.0.0.1:<port>/#token=<token>". Nesdilet - nese token.
    std::string url() const;
    // Ukonci proudy a server a zrusi odber zmen sluzby. Opakovane volani je dovolene.
    void stop();

    // Obsluha jednoho pozadavku bez soketu (pouziva server; testy). Proud udalosti v odpovedi je
    // zaregistrovany a dostava snimky.
    HttpResponse handle(const HttpRequest& request);

private:
    struct Impl;
    explicit LocalUi(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

}  // namespace ithaca::ap::local_ui
