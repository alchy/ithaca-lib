# `ithaca::ap_local_web` – místní webové rozhraní aplikace (komponenta `ap_local_web`)

Cíl CMake `ithaca::ap_local_web` (statická knihovna; staví se s `ITHACA_LIB_WITH_AP=ON`):
`HttpServer`, `UiBackend`, `LocalUi` – server jen na 127.0.0.1 a všechna ochrana, **bez protokolu,
bez fasády a bez SSH** (závisí jen na `core`, `crypto`, `net`). Službu za rozhraním (`UiBackend`)
a stránku dává aplikace nad knihovnou.

Služba a stránka programu `apssh` (`apssh gui`, komponenta `apssh_local_ui`: `LocalService`,
`apsshPage()`) jsou v aplikaci apssh nadřazeného repozitáře (`apssh/docs/apssh_local_ui.md`).

## Účel

Okno aplikace bez souborů vedle programu: aplikace spustí malý server HTTP **jen na 127.0.0.1**
a otevře stránku v prohlížeči. Stránka (`index.html`, `app.css`, `app.js`) je **vložená do programu
při překladu** (`cmake/ApLocalUiAssets.cmake`).

Dvě části, každá samostatně použitelná a zkoušená:

- `HttpServer` + `HttpRequestParser` – server HTTP/1.1 jen pro smyčku: přísný rozbor s mezemi,
  keep-alive, proud událostí (`text/event-stream`), vlákno na spojení;
- `LocalUi` – ochrana a směrování nad `UiBackend`: token sezení, `Host`, `Origin`, `Sec-Fetch-Site`,
  hlavičky bezpečnosti, heslo stránky, rozesílání snímků do otevřených oken.

## Závislosti

- Komponenty `core`, `net` (soket, naslouchání), `crypto` (náhoda tokenu, mazání tajemství), `io`
  (`writePrivateFile` pro spouštěč prohlížeče). JSON: vložená `nlohmann/json` (jen uvnitř zdrojů).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::ap_local_web)`.
- Vložení stránky: `cmake/ApLocalUiAssets.cmake` (spouští se při překladu přes `cmake -P`,
  žádný jiný nástroj) s `-DNAMESPACE=<jmenný prostor>` (pole `<NAMESPACE>::kAssets`, `kAssetCount`).

## Vlákna a real-time

- `HttpServer`: vlákno přijímání a **jedno vlákno na spojení** (nejvýš 32, další dostane 503).
  Pomalý nebo mlčící klient drží jen své vlákno a nejdéle 10 s (408).
- `LocalUi`: vlákno rozesílání snímků (po změně nejvýš 10× za sekundu, jinak každých 10 s).
- Metody smí volat libovolné vlákno; `LocalUi::stop()` před koncem služby. **Nic není `RT-SAFE`.**

## Hlavičky

| Hlavička | Obsah |
|---|---|
| `ithaca/ap/local_ui/http_server.h` | `HttpRequest`, `HttpLimits`, `HttpRequestParser`, `EventStream`, `HttpResponse`, `HttpServer` |
| `ithaca/ap/local_ui/ui_backend.h` | `UiBackend` (snímek, akce, odběr změn – co stránka vidí a smí), `errorBody()` |
| `ithaca/ap/local_ui/local_ui.h` | `LocalUi`, `Asset`, `findAsset()`, `bearerMatches()`, `writeLauncher()` |

## Příklad

```cpp
#include <ithaca/ap/local_ui/local_ui.h>

MyBackend service(...);                                  // aplikace: class MyBackend : UiBackend
ithaca::ap::local_ui::LocalUi::Options options;
options.assets = page.data();                            // stránka z ApLocalUiAssets.cmake (povinná)
options.asset_count = page.size();
auto ui = ithaca::ap::local_ui::LocalUi::start(service, options);   // port 0, náhodný token
std::printf("%s\n", ui.value()->url().c_str());         // http://127.0.0.1:<port>/#token=...
// ... do Ctrl+C ...
ui.value()->stop();
```

`LocalUi::start` bere libovolný `UiBackend`; `Options::assets` / `asset_count` jsou povinné. Token,
`Host`, `Origin`, `Sec-Fetch-Site`, CSP, heslo stránky i proud událostí zůstávají v `LocalUi` beze změny.

## Bezpečnost

Rozhraní ovládá zařízení aplikace, proto se každá vrstva hlídá zvlášť:

| Ochrana | Odpověď |
|---|---|
| naslouchání **jen 127.0.0.1** (jiná adresa nejde nastavit) | – |
| `Host` musí být `127.0.0.1:<port>`, `localhost:<port>` nebo `[::1]:<port>` (DNS rebinding) | 421 `host_not_allowed` |
| `Origin`, když přišel, musí být `http://` + jedna z těchto hodnot | 403 `origin_not_allowed` |
| `Sec-Fetch-Site` jiné než `same-origin` / `none` (výjimka: přechod na stránku – `GET /` s `Sec-Fetch-Mode: navigate` a `Sec-Fetch-Dest: document`, např. ze spouštěče `file://`) | 403 `cross_site` |
| program otevře prohlížeč na **spouštěč** (`writeLauncher`: soubor HTML zapsaný přes `io::writePrivateFile` jen pro vlastníka v profilu, přesměruje na odkaz s tokenem; po prvním načtení `/` ho `on_first_visit` ihned smaže), ne na odkaz – token tak není v argumentech procesů `xdg-open` / `open` / prohlížeče ani nezůstává na disku | – |
| každé `/api/…` nese `Authorization: Bearer <token>`; porovnání v konstantním čase; token v adrese neplatí | 401 `token_mismatch` |
| akce jen `POST` s `Content-Type: application/json`; jiné metody 405, žádné CORS ani `OPTIONS` | 415 `json_required`, 405 |
| tělo nejvýš 64 KiB, hlavičky 16 KiB / 64 hlaviček, cíl 2 KiB, `Transfer-Encoding` ne | 413, 431, 414, 501 |

Každá odpověď: `Content-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self';
connect-src 'self'; img-src 'self' data:; base-uri 'none'; form-action 'none'; frame-ancestors
'none'`, `X-Content-Type-Options: nosniff`, `X-Frame-Options: DENY`, `Referrer-Policy: no-referrer`,
`Cache-Control: no-store`, `Cross-Origin-Opener-Policy` a `Cross-Origin-Resource-Policy: same-origin`.

Token sezení je 32 náhodných bajtů (base64url) a jde do prohlížeče jen ve **fragmentu** odkazu
(`#token=`), který prohlížeč serveru neposílá. Server požadavky neloguje a těla po obsluze přepíše
nulami.

## API

| Cesta | Metoda | Co |
|---|---|---|
| `/`, `/app.css`, `/app.js` | GET | stránka (bez tokenu, bez dat) |
| `/api/state` | GET | snímek stavu (`UiBackend::snapshot`) |
| `/api/events` | GET | proud `text/event-stream`: snímek hned a po každé změně; nejvýš 8 oken (503 `too_many_streams`) |
| `/api/login` | POST | jen se zadaným heslem stránky: `{"password"}` → `{"session"}`; ostatní požadavky ho pak nesou v `X-Ap-Session`, jinak 403 `login_required`; po 5 špatných pokusech 429 na 60 s |
| `/api/<akce>` | POST | akce (`UiBackend::action`); odpověď a kódy chyb dává služba aplikace |

Chybové odpovědi rozhraní: `{"error": kód, "text": anglický text}` s kódy z tabulky Bezpečnost
a `not_json`, `not_object`, `unknown_action`, `internal` (výjimka služby = 500).

## Testy

| Test | Co ověřuje |
|---|---|
| `test_ap_local_ui_http_server` | rozbor po bajtech, hlavičky, tělo, dva požadavky v jednom bloku; špatné požadavky a meze (400, 413, 414, 431, 501, 505, jen LF); keep-alive a společné hlavičky; **pomalý klient nezdrží ostatní** a skončí 408; mez spojení 503; proud událostí, přetečení fronty, konec s `close()` i se zastavením serveru |
| `test_ap_local_ui_local_ui` | bearer token; vlastní služba a stránka aplikace s ochranou požadavků (token, Origin); výjimka služby = 500; spouštěč prohlížeče jen pro vlastníka a jen s odkazem na 127.0.0.1 |
