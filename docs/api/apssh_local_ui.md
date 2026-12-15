# `ithaca::apssh_local_ui` – webové rozhraní `apssh gui` (komponenty `apssh_local_web` a `apssh_local_ui`)

Dvě komponenty: **`apssh_local_web`** (cíl `ithaca::apssh_local_web`) = `HttpServer`, `UiBackend`,
`LocalUi` – server jen na 127.0.0.1 a všechna ochrana, **bez protokolu, bez fasády a bez SSH**
(závisí jen na `core`, `crypto`, `net`); používá ji `apssh gui` i apchat. **`apssh_local_ui`** = služba
`LocalService` nad fasádou a stránka `apssh gui` (`apssh_page.h`: `apsshPage()`, `findAsset()`).

Cíl CMake `ithaca::apssh_local_ui` (statická knihovna, veřejně připojuje `apssh_local_web`). Staví se s `ITHACA_LIB_WITH_APSSH=ON`;
s `ITHACA_LIB_WITH_APSSH_SSH=ON` umí navíc příkazy na jiném zařízení. Vrstva L6 nad fasádou
[`apssh_device`](apssh_device.md) (a volitelně [`apssh_access`](apssh_access.md)).

## Účel

Okno aplikace apssh bez Pythonu a bez souborů vedle programu: příkaz `apssh gui` spustí místní
službu nad profilem, malý server HTTP **jen na 127.0.0.1** a otevře stránku v prohlížeči. Stránka
(`index.html`, `app.css`, `app.js`) je **vložená do programu při překladu**.

Tři části, každá samostatně použitelná a zkoušená:

- `HttpServer` + `HttpRequestParser` – server HTTP/1.1 jen pro smyčku: přísný rozbor s mezemi,
  keep-alive, proud událostí (`text/event-stream`), vlákno na spojení;
- `LocalService` – služba nad `device::Device`: snímek stavu (JSON), akce rozhraní, čerpadlo
  událostí, zkouška spojení s ozvěnou, příchozí relace s mezí 30 s, příkaz na jiném zařízení;
- `LocalUi` – ochrana a směrování: token sezení, `Host`, `Origin`, `Sec-Fetch-Site`, hlavičky
  bezpečnosti, rozesílání snímků do otevřených oken.

Zdroj pravdy stránky je `src/apssh/local_ui/static/`. Tvar API a chování odpovídá předloze
v Pythonu (`app/apssh_app` nadřazeného repozitáře); rozdíly jsou v kapitole Texty a jazyk.

## Závislosti

- Komponenty `apssh_device`, `net` (soket, naslouchání), `crypto` (náhoda tokenu, mazání tajemství),
  `apssh_codec` / `apssh_identity` / `apssh_control` / `apssh_secure` (převody do JSON); s SSH
  `apssh_access`, `apssh_ssh`, `osauth`. JSON: vložená `nlohmann/json` (jen uvnitř zdrojů).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::apssh_local_ui)`.
- Vložení stránky: `cmake/ApsshLocalUiAssets.cmake` (spouští se při překladu přes `cmake -P`,
  žádný jiný nástroj); generovaný zdroj `build*/src/apssh/local_ui_assets.cpp`.

## Vlákna a real-time

- `HttpServer`: vlákno přijímání a **jedno vlákno na spojení** (nejvýš 32, další dostane 503).
  Pomalý nebo mlčící klient drží jen své vlákno a nejdéle 10 s (408).
- `LocalService`: vlákno čerpadla událostí, vlákno na zkoušku spojení a na přijatou relaci
  s ozvěnou. Akce `exec` blokuje vlákno svého spojení do konce příkazu (nejvýš 2 minuty).
- `LocalUi`: vlákno rozesílání snímků (po změně nejvýš 10× za sekundu, jinak každých 10 s).
- Metody smí volat libovolné vlákno. Pořadí ukončení: `LocalUi::stop()`, pak `LocalService::close()`,
  pak zavřít `Device`. **Nic není `RT-SAFE`.**

## Hlavičky

| Hlavička | Obsah |
|---|---|
| `ithaca/apssh/local_ui/http_server.h` | `HttpRequest`, `HttpLimits`, `HttpRequestParser`, `EventStream`, `HttpResponse`, `HttpServer` |
| `ithaca/apssh/local_ui/local_service.h` | `LocalService` (snímek, akce, `errorBody`), `kTestApplication`, `kAccessApplication`, `kIncomingLimitMs` |
| `ithaca/apssh/local_ui/ui_backend.h` | `UiBackend` (snímek, akce, odběr změn – co stránka vidí a smí), `errorBody()` |
| `ithaca/apssh/local_ui/local_ui.h` | `LocalUi`, `Asset`, `findAsset()`, `bearerMatches()` |

## Příklad

```cpp
#include <ithaca/apssh/local_ui/local_service.h>
#include <ithaca/apssh/local_ui/local_ui.h>

auto service = ithaca::apssh::local_ui::LocalService::open(*device, {});    // device: device::Device
auto ui = ithaca::apssh::local_ui::LocalUi::start(*service.value(), {});    // port 0, náhodný token
service.value()->start(/*connect=*/true);
std::printf("%s\n", ui.value()->url().c_str());   // http://127.0.0.1:<port>/#token=...
// ... do Ctrl+C ...
ui.value()->stop();
service.value()->close();
```

Celé použití je příkaz `gui` v `examples/apssh/main.cpp`.

**Jiná aplikace nad stejnou ochranou** (např. apchat): `LocalUi::start` bere libovolný `UiBackend`
(`LocalService` je jen jeden z nich) a `Options::assets` / `asset_count` dají stránku (povinně;
`apssh gui` dává `apsshPage()`). Aplikace připojí jen `ithaca::apssh_local_web`. Stránku
vloží stejný `cmake/ApsshLocalUiAssets.cmake` s `-DNAMESPACE=<jmenný prostor>` (pole
`<NAMESPACE>::kAssets`, `kAssetCount`). Token, `Host`, `Origin`, `Sec-Fetch-Site`, CSP, heslo stránky
i proud událostí zůstávají v `LocalUi` beze změny.

## Bezpečnost

Rozhraní ovládá zařízení (účet, schvalování, příkazy), proto se každá vrstva hlídá zvlášť:

| Ochrana | Odpověď |
|---|---|
| naslouchání **jen 127.0.0.1** (jiná adresa nejde nastavit) | – |
| `Host` musí být `127.0.0.1:<port>`, `localhost:<port>` nebo `[::1]:<port>` (DNS rebinding) | 421 `host_not_allowed` |
| `Origin`, když přišel, musí být `http://` + jedna z těchto hodnot | 403 `origin_not_allowed` |
| `Sec-Fetch-Site` jiné než `same-origin` / `none` (výjimka: přechod na stránku – `GET /` s `Sec-Fetch-Mode: navigate` a `Sec-Fetch-Dest: document`, např. ze spouštěče `file://`) | 403 `cross_site` |
| program otevře prohlížeč na **spouštěč** (`writeLauncher`: soubor HTML jen pro vlastníka v profilu, přesměruje na odkaz s tokenem), ne na odkaz – token tak není v argumentech procesů `xdg-open` / `open` / prohlížeče | – |
| každé `/api/…` nese `Authorization: Bearer <token>`; porovnání v konstantním čase; token v adrese neplatí | 401 `token_mismatch` |
| akce jen `POST` s `Content-Type: application/json`; jiné metody 405, žádné CORS ani `OPTIONS` | 415 `json_required`, 405 |
| tělo nejvýš 64 KiB, hlavičky 16 KiB / 64 hlaviček, cíl 2 KiB, `Transfer-Encoding` ne | 413, 431, 414, 501 |

Každá odpověď: `Content-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self';
connect-src 'self'; img-src 'self' data:; base-uri 'none'; form-action 'none'; frame-ancestors
'none'`, `X-Content-Type-Options: nosniff`, `X-Frame-Options: DENY`, `Referrer-Policy: no-referrer`,
`Cache-Control: no-store`, `Cross-Origin-Opener-Policy` a `Cross-Origin-Resource-Policy: same-origin`.

Token sezení je 32 náhodných bajtů (base64url) a jde do prohlížeče jen ve **fragmentu** odkazu
(`#token=`), který prohlížeč serveru neposílá. **Tajemství:** kódy z autentikátoru a heslo účtu cíle
jdou jen parametrem do fasády; nejsou v logu profilu, ve stavu, v událostech ani v textu chyby.
Server požadavky neloguje a těla po obsluze přepíše nulami; akce `exec` heslo navíc vyjme z
rozebraného JSON a přepíše. Spouštění příkazů z mých zařízení je po startu **vypnuté** (jen
v paměti).

## API

| Cesta | Metoda | Co |
|---|---|---|
| `/`, `/app.css`, `/app.js` | GET | stránka (bez tokenu, bez dat) |
| `/api/state` | GET | snímek stavu |
| `/api/events` | GET | proud `text/event-stream`: snímek hned a po každé změně; nejvýš 8 oken (503 `too_many_streams`) |
| `/api/login` | POST | jen se zadaným heslem stránky: `{"password"}` → `{"session"}`; ostatní požadavky ho pak nesou v `X-Apssh-Session`, jinak 403 `login_required`; po 5 špatných pokusech 429 na 60 s |
| `/api/<akce>` | POST | akce; odpověď 200 = nový snímek (u `exec` výsledek příkazu), jinak chyba |

Akce a jejich tělo (JSON objekt):

| Akce | Tělo |
|---|---|
| `connect`, `disconnect` | `{}` |
| `settings` | `{"values": {...}}` s klíči `relay`, `realm`, `role`, `name`, `log.level`, `language` (`en`\|`cs`) – `log.level` a `language` platí hned, ostatní odpojí, uloží a znovu připojí |
| `register`, `device-add` | `{"email"}` |
| `register/code`, `device-add/code` | `{"code"}` (číslice) |
| `register/cancel`, `device-add/confirm-pairing`, `device-add/discard`, `outcome/dismiss` | `{}` |
| `requests/approve`, `requests/reject` | `{"pairing_id"}` |
| `incoming/accept`, `incoming/reject`, `sessions/close` | `{"session_id"}` |
| `devices/rename` | `{"device_id", "name"}` |
| `devices/revoke`, `devices/end-access`, `access/revoke` | `{"device_id"}` |
| `devices/test` | `{"device_id", "size"}` (0 až 64 MiB; ozvěna + doba odezvy + propustnost) |
| `access/allow` | `{"allow": true\|false}` – zapnout jde jen s nastaveným přístupovým heslem (409 `no_access_password`) |
| `access/password` | `{"password"}` – vlastní přístupové heslo (aspoň 6 znaků, jen v paměti); nastaví ho, odvolá dosavadní povolení a zapne příkazy; chyby `invalid_access_password`, `test_verifier` |
| `exec` | `{"device_id", "command", "password"?}` – jeden pokus o heslo na volání; stdout i stderr se drží každý zvlášť nejvýš 256 KiB (zbytek se zahodí už při příjmu, `stdout_truncated` / `stderr_truncated`), takže zaplavený stdout nevytlačí stderr |
| `account/reset`, `service-key/forget` | `{}` |

Snímek: `status` (jako `Device::status`, navíc `settings.language`), `devices`, `pending_requests`,
`pending_incoming` (s `remaining_s`), `sessions`, `registration_code`, `failure`, `outcome`,
`tests`, `traffic` (po zařízeních: `received`, `sent`, `recent` = dvojice bajtů za posledních 60 s), `access` (dostupnost, účet, ověřovač, `password_set`, `password_min`, otisk klíče hostitele, povolení), `remote`, `log`
(technické řádky), `app_version`, `access_application`, `routes` (po zařízeních: `measured_at`, `reached`,
`hops` = `ttl`, `ip`, `name`, `ms`; mlčící skok má `ip` prázdné). Relace aplikace `route` se v
`pending_incoming` ani v `sessions` neukazují.

## Texty a jazyk

Služba **neposílá texty v češtině**. Každá chyba, výsledek a důvod nese **kód**, parametry a záložní
anglický text; stránku do angličtiny (výchozí) a češtiny překládá `app.js` podle kódu:

```json
{"error": "invalid_hex", "text": "Invalid device_id.", "params": {"field": "device_id"}}
```

- chybová odpověď (4xx/5xx): `error`, `text`, `params` – kódy výše a `invalid_field`, `invalid_code`,
  `invalid_hex`, `invalid_command`, `invalid_password`, `unknown_setting`, `setting_not_text`,
  `invalid_role`, `invalid_log_level`, `invalid_language`, `empty_name`, `invalid_test_size`,
  `invalid_allow`, `library_error`, `service_key_mismatch`, `server_role`, `test_running`,
  `exec_running`, `incoming_gone`, `application_unsupported`, `session_not_open`, `no_ssh`,
  `access_failed`, `no_grant`, `end_access_failed`, `unknown_action`, `not_found`, `not_json`,
  `not_object`;
- `failure`: `operation`, `error` (od relay `bad_code`, `expired`, `peer_offline`, `rate_limited`, …;
  místní `library_error`, `service_key_mismatch`), `text`, `params`, `at`;
- `outcome.code`: `registration_completed`, `registration_ended`, `device_add_completed`,
  `device_add_ended`, `account_lost`;
- `tests[…].error` ve fázi `failed`: `not_accepted`, `no_answer`, `echo_mismatch`, `returned_short`,
  `library_error`;
- `exec` s `ok: false`: `reason` = `password_required`, `bad_password`, `policy_denied`,
  `verifier_unavailable`, `host_key_mismatch`, `account_locked`, `password_expired`, `account_restricted`, `blocked` (`params.minutes`), `offline`, `timeout`,
  `library_error`.

Jazyk stránky: volba v Nastavení (uloží se v prohlížeči a pošle `settings` s `language` do profilu),
jinak `status.settings.language` z profilu, jinak angličtina. Program `apssh` má stejné pravidlo
pro své hlášky ([apssh_device.md](apssh_device.md#jazyk)).

## Bez SSH

S `ITHACA_LIB_WITH_APSSH_SSH=OFF` se komponenta přeloží také: snímek hlásí `access.available =
false`, akce `exec`, `access/allow`, `access/revoke` a `devices/end-access` vrací 409 `no_ssh` a
stránka ovládání příkazů ukáže jako nedostupné. Zbytek (účet, zařízení, zkouška spojení) funguje.

## Testy

| Test | Co ověřuje |
|---|---|
| `test_apssh_local_ui_http_server` | rozbor po bajtech, hlavičky, tělo, dva požadavky v jednom bloku; špatné požadavky a meze (400, 413, 414, 431, 501, 505, jen LF); keep-alive a společné hlavičky; **pomalý klient nezdrží ostatní** a skončí 408; mez spojení 503; proud událostí, přetečení fronty, konec s `close()` i se zastavením serveru |
| `test_apssh_local_ui_local_ui` | bearer token; vložená stránka a typy obsahu; Host / Origin / Sec-Fetch-Site / token / metody / typ obsahu / JSON; snímek a kontrola vstupu akcí bez relay (jazyk, nastavení, kódy, hex, `exec`, `access/allow`) |
| `test_apssh_python` → `test_gui.py` | dva programy `apssh gui` proti malému relay na `127.0.0.1` (viz [apssh_device.md](apssh_device.md#testy)) |
