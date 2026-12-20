# S7 – spojení k relay přes HTTP proxy (návrh)

Stav: **postaveno** (návrh nezávisle posouzen). Zkoušeno proti zkušební proxy, ne proti skutečné firemní. Kryje zákon 7 (použitelnost v sítích s proxy) a cestu 3 z A3.

## Rozhodnutí

Krok `CONNECT` ve vlastním zásobníku, mezi TCP a TLS – **ne** druhý adaptér přes WinHTTP.
Jeden kód na všech systémech, naše TLS a WebSocket beze změny, testovatelné proti zkušební proxy.
Od zadání (A3: nejdřív změřit WinHTTP) se tím odchylujeme: bez skutečné firemní proxy by měření
nic neřeklo.

Všechna spojení k relay (řídicí, datové nohy, `compat`, HTTP GET) jdou jedním místem
(`SecureSocket::open`), takže proxy se řeší jednou. Uvnitř tunelu běží TLS k relay s ověřením
certifikátu jako dnes. Obyčejná proxy vidí jen jméno a port relay a objem dat. Proxy
s rozbalováním TLS (firemní kořen je v úložišti systému) vidí i obsah obalu relay včetně tokenů
relací; šifrování mezi zařízeními tím dotčeno není (relay se stejně nevěří).

## Volba proxy

Nastavení `proxy`: `auto` (výchozí) · `none` · `http://[uživatel@]host:port`. Heslo v nastavení
být nesmí (odmítne se). Při `auto` jdou spojení na smyčku (`127.0.0.0/8`, `::1`, `localhost`) vždy napřímo; proxy zadaná
výslovně se použije i pro ně.

`auto`, v tomto pořadí; každá nalezená proxy nese svůj **zdroj**:
1. proměnné `HTTPS_PROXY` / `https_proxy` s výjimkami `NO_PROXY` (přípony domén, `host:port`,
   `*`); jméno a heslo v adrese se **nepoužijí**;
2. Windows: nastavení uživatele (`WinHttpGetIEProxyConfigForCurrentUser`): ruční proxy
   (`host:port` i tvar `https=b:8080`, výjimky včetně `<local>` a `*.doména`); zvlášť skript PAC se
   zadanou adresou a zvlášť automatické zjištění WPAD (`WinHttpGetProxyForUrl`), vždy
   s `fAutoLogonIfChallenged = FALSE`;
3. jinak napřímo.

Zjištění běží ve vlastním vlákně, spojení na ně čeká nejdéle svou mez a jde přerušit; výsledek se
pamatuje pro `host:port` (i „žádná proxy“) a zahodí se po selhání spojení.
Na další položku seznamu se jde **jen** po selhání jména nebo TCP; `DIRECT` se použije, jen když
ho seznam obsahuje. Seznam jen z nepodporovaných položek (SOCKS, `https://`) = selhání „proxy“.
Jména a porty proxy procházejí stejnou kontrolou jako adresa relay.
Pod účtem služby nebo naplánované úlohy bývá nastavení uživatele prázdné: tam `proxy=` výslovně.

## `CONNECT`

`CONNECT host:port HTTP/1.1`, `Host`, `User-Agent`, `Proxy-Connection: keep-alive`, případně
`Proxy-Authorization`; žádná část nesmí obsahovat řídicí znaky. Hlavičky odpovědi nejvýš 16 KiB.
Kterékoli `2xx` (i od HTTP/1.0) → handshake TLS, a nic za hlavičkami se nečte. `407` → tělo se
dočte (`Content-Length` / `chunked`, nejvýš 64 KiB), více hlaviček `Proxy-Authenticate` se čte
zvlášť, `Connection`/`Proxy-Connection: close` znamená nové spojení (ne mezi výzvou a odpovědí
NTLM). Jiný kód → selhání „proxy“ s číslem. Vše v mezi `open_timeout_ms`, `cancel` přeruší.

## Ověření u proxy

| Schéma | Kde | Odkud údaje |
|---|---|---|
| `Negotiate`, `NTLM` | Windows (SSPI) | přihlášený uživatel Windows, SPN `HTTP/<proxy>`, bez delegování |
| `Basic` | všude | **jen s výslovným `proxy=http://uživatel@host:port`**; heslo z `AP_PROXY_PASSWORD` (po přečtení se z prostředí smaže) nebo dotazem v terminálu |
| `Digest` | – | není v rozsahu |

- Účet Windows dostane jen proxy z výslovného nastavení, z ruční proxy systému nebo ze skriptu
  PAC se zadanou adresou. Proxy z proměnných prostředí a proxy nalezená přes WPAD **nikdy**;
  uživatel ji v tom případě zadá přes `proxy=`.
- `Basic` jde po `http://` čitelně po síti, proto jen s výslovným jménem v nastavení.
- Heslo se nikdy neukládá, neloguje a nedostane ho podřízený proces (příkazy z jiných zařízení
  dědí prostředí).
- Nejvýš 3 kola.

## Co uživatel vidí

Stav zařízení (`Device::status`, místní webové rozhraní) a log událostí ukazují cestu („napřímo“ / „přes proxy host:port“).
Selhání má vlastní důvod: proxy nedostupná, chce heslo, odmítla (kód), neumí schéma, a zvlášť
„proxy nepustila WebSocket“ (odmítnuté povýšení za tunelem).
Přímá cesta UDP (M1c) za proxy nevzniká; zůstává relay.

## Jak je to postaveno

1. `net`: `system_proxy.h` – výběr proxy pro `host:port` (proměnné, WinHTTP).
2. `ap_transport`: `CONNECT`, ověření (SSPI ve zvláštním souboru jen pro Windows), volby
   v `TransportOptions`, `ConnectFailure::Proxy`.
3. Nastavení v profilu a v programu (`--proxy`, stránka Nastavení).
4. Testy: zkušební proxy v C++ (bez ověření, Basic, špatné heslo, `407` s tělem a zavřením, víc výzev,
   nesmyslná odpověď, mez hlaviček, mrtvá první proxy v seznamu, zrušení při mlčící proxy, první
   kolo NTLM, žádné heslo v logu ani v prostředí potomka) a celý průběh v Pythonu: dva programy přes proxy proti místnímu relay.

## Co ověřit nejde

Skutečnou firemní proxy (doménové účty, Kerberos, proxy s rozbalováním TLS) nemáme; ověří se
až v síti uživatele. macOS není ověřen vůbec; Linux bez `Negotiate`.
