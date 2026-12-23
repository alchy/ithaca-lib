# `ithaca::ap_transport` – transport k relay (komponenta `ap_transport`)

Cíl CMake `ithaca::ap_transport` (statická knihovna), jmenný prostor `ithaca::ap::transport`.
Staví se jen s volbou `ITHACA_LIB_WITH_AP=ON`. Je to vrstva **L1** protokolu ap
([ap/design.md](../ap/design.md), kap. A3).

## Účel

Spolehlivá trubka binárních zpráv k relay a vlákno, které ji obsluhuje. Zařízení se díky ní
připojí na `wss://<relay>/ap/v1/…` **samo, bez cizí knihovny**:

- port **`Link`** (pošli zprávu, počkej na událost, zavři s kódem) a jeho adaptéry:
  - **WebSocket přes TLS** – vlastní malý přísný klient RFC 6455 nad sokety [`net`](net.md)
    a klientem TLS z [`crypto`](crypto.md) (certifikát ověřuje úložiště systému),
  - **trubka v paměti** pro testy celého spojení v jednom procesu,
- malý klient **HTTP GET** přes TLS pro veřejné API relay (`/ap/v1/compat`),
- **`LinkRunner`** – vlákno spojení: otevření linky, čekání na síť a na příkazy aplikace,
  časovač automatu, zpětný tlak, opakování pokusů s rostoucí prodlevou,
- adresa relay a cesty služby (`RelayAddress`, `legPath`).

Vrstva nic neví o identitě ani o obsahu zpráv; automaty protokolu (L2–L5) zůstávají bez I/O
a s transportem je spojuje komponenta [`ap_connection`](ap_connection.md).

## Závislosti

- Komponenty `core`, `net` (sokety), `crypto` (TLS, náhoda pro klíč a masku rámců). SHA-1 pro
  `Sec-WebSocket-Accept` je malá vlastní funkce v kodeku – není to kryptografie, jen kontrola,
  že odpovídá server WebSocketu.
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::ap_transport)`,
  `#include <ithaca/ap/transport/websocket_link.h>`.

## Vlákna a real-time

- **`Link` patří jednomu vláknu**, které na něm čeká v `poll()`. Nemá vlastní vlákno ani zpětná
  volání. Jediná metoda pro cizí vlákna je `wake()` (přeruší `poll()`).
- `LinkRunner` zakládá **jedno vlákno na spojení** (`std::thread`; nepoužívá `tasks::Service` –
  transport nemá záviset na vrstvě úloh). Z vlákna spojení se do aplikace nic nevolá; vrstva nad
  ním předává události frontou.
- Otevření linky blokuje vlákno spojení nejdéle `open_timeout_ms` (plus překlad jména) a jde
  přerušit budíkem – zavření spojení nečeká na vypršení mezí.
- **Nic není `RT-SAFE`.**

## Hlavičky

| Hlavička | Obsah |
|---|---|
| `transport/link.h` | port `Link`, `LinkEvent`, `LinkClosed`, `LinkCloseCause`, `ConnectFailure`, kódy zavření, `LinkOpener` |
| `transport/websocket_link.h` | `openWebSocketLink`, `webSocketOpener` – adaptér WebSocket přes TLS |
| `transport/memory_link.h` | `createMemoryLinkPair` – dva konce trubky v paměti |
| `transport/http_client.h` | `httpGet` – jedno GET přes TLS s mezí času a velikosti těla |
| `transport/transport_options.h` | `TransportOptions` – důvěra TLS, meze, keepalive, proxy; heslo `proxy_password` (`std::string`) se nuluje při zániku každé kopie; přesun je kopie (zdroj se vynuluje svým zánikem); `wipeProxyPassword()` vynuluje na požádání – volat před přiřazením nového hesla do objektu, který už heslo drží. Vlastní kopii hesla (řetězec, ze kterého ho volající přiřadil) nuluje volající sám |
| `transport/relay_address.h` | `RelayAddress::parse`, `hostHeader`, `display`, cesty `kControlPath`, `kCompatPath`, `legPath` |
| `transport/link_runner.h` | `LinkRunner`, `LinkHandler`, `ReconnectPolicy`, `RelayRole`, `RelayEndpoint`, `RelayFailoverPolicy`, `RelayFailover`, `systemNowMs` |
| `transport/websocket_codec.h` | čisté funkce bez I/O: žádost o přechod (odmítá řídicí znaky v `user_agent`), kontrola odpovědi, hlavička HTTP, kodér a parser rámců (limit `WebSocketParser::kMaxFragments = 256` fragmentů na zprávu) |
| `transport/udp_link.h` | `UdpLink`, `UdpLinkOptions` – přímá linka UDP/KCP s 8 B sekvenčním číslem zahrnutým do HMAC (`[HMAC 16 B][seq 8 B][typ 1 B][data]`), 64paketovým anti-replay oknem, kontrolou `from == peer_` po nominaci, filtrací nebezpečných kandidátů (`allow_loopback = false`) a nulováním klíčů přes `crypto::secureZero` |
| `transport/noise_datagram_link.h` | `DatagramCipher`, `NoiseDatagramLink`, `NoiseDatagramLinkOptions`, `DatagramKeys`, `DatagramStats`, `deriveDatagramKeys` – nespolehlivé šifrované UDP datagramy bez KCP pro nízkolatenční média (AEAD ChaCha20-Poly1305 / AES-256-GCM, 0-RTT HKDF `"ap/1 call-dgram"`, 64paketové anti-replay okno, limit `kMaxDatagramPayload = 1180` B, kontrola `from == peer_` / autentizovaná migrace) |

## Port `Link`

<!-- doc-check: skip: výpis rozhraní -->
```cpp
class Link {
    virtual Status    send(ByteView message) = 0;       // zařadí binární zprávu, odešle, co jde hned
    virtual LinkEvent poll(int timeout_ms) = 0;         // None | Woken | Message | Closed
    virtual void      close(uint16_t code = 1000) = 0;  // řádné zavření; konec ohlásí poll()
    virtual void      wake() noexcept = 0;              // jediná metoda pro jiná vlákna
    virtual void      setReceiving(bool receiving) = 0; // pozastavení příjmu = zpětný tlak (TCP)
    virtual size_t    pendingBytes() const noexcept = 0;
    virtual std::string description() const = 0;        // "203.0.113.7:443, TLSv1.3"
};
```

Konec linky nese **kdo** (`LinkCloseCause`: `Local`, `Peer`, `Network`, `ProtocolViolation`),
**kód zavření** (1000, 1002, 1003, 1009; `4001` = relay odmítl token nohy, `4002` = druhá noha
nepřišla; `1005` / `1006` jen v události) a anglický text pro log.

Proč se linka neotevřela, říká `ConnectFailure` – hodnoty odpovídají výčtu `connect_failure`
katalogu logu: `dns`, `tcp`, `tls`, `certificate`, `websocket`, `timeout`.

## WebSocket přes TLS

`openWebSocketLink(relay, path, options, cancel)` udělá po řadě:

1. překlad jména a TCP (adresy v pořadí resolveru, Nagle vypnutý),
2. TLS 1.3 (nebo 1.2) se SNI a **ověřením certifikatu** – jméno, platnost, řetěz; viz
   [crypto](crypto.md#tls-klient),
3. žádost HTTP/1.1 o přechod a přísnou kontrolu odpovědi (`101`, `Upgrade`, `Connection`,
   `Sec-WebSocket-Accept`; rozšíření ani podprotokol, o které klient nežádal, jsou chyba).

Linka pak:

- posílá **binární** zprávy, vždy maskované čerstvou náhodou (RFC 6455, 5.3);
- přijímá binární zprávy i ve fragmentech (nejvýš `WebSocketParser::kMaxFragments = 256` fragmentů
  na zprávu, překročení je 1009); **textová zpráva je porušení protokolu** (zavření
  kódem 1003), stejně jako maskovaný rámec od serveru, rezervované bity, neznámý kód rámce
  (1002) a zpráva nad `max_message_size` (1009);
- na `ping` serveru odpoví `pong` se stejným obsahem; zavírací rámec vrátí a ohlásí jeho kód;
- volitelně hlídá ticho: po `ping_interval_ms` bez příjmu pošle `ping`, po dvojnásobku + 15 s
  bez jakékoli zprávy skončí jako `Network`. Řídicí spojení to nepoužívá (má `ping` protokolu),
  datová noha ano (30 s);
- po `close()` čeká na zavírací rámec protějšku nejdéle `close_timeout_ms`.

**Ověření certifikátu nejde vypnout.** `TransportOptions::trust` je buď úložiště systému
(výchozí), nebo `crypto::TlsTrust::testRoot(certifikát)` – jen pro testy: důvěřovat právě jednomu
zadanému kořeni a ničemu jinému. Jméno a platnost se ověřují i s ním.

### Proxy (cesta 3) – historie návrhu

Dnešní stav: `openWebSocketLink` i `httpGet` jdou přes HTTP proxy krokem `CONNECT` mezi TCP a TLS
(oddíl [HTTP proxy](#http-proxy) níže). Tabulka níže je původní rozhodnutí z M1a (bez proxy,
[design.md](../ap/design.md), A3), kde měl volbu vybrat spike **S7**; vybrán byl vlastní `CONNECT`:

| Varianta | Kam patří | Kdy |
|---|---|---|
| WebSocket přes zásobník systému (WinHTTP, na macOS `NSURLSession`) | **další adaptér portu `Link`** vedle `WebSocketLink`; proxy, PAC a přihlášení řeší systém | projde-li S7 (zpoždění malých rámců, propustnost, výpadek) |
| vlastní `CONNECT` | krok vložený do `SecureSocket::open` (`src/ap/transport/secure_socket.cpp`) **mezi TCP a TLS**; přihlášení přes SSPI / GSS | neprojde-li S7 |

Vrstvy nad transportem se nezmění: adaptér vybírá funkce typu `LinkOpener`, kterou spojení
dostává v konfiguraci (`ControlConnection::Config::opener`).

## HTTP GET

`httpGet(relay, path, options, failure)` pošle jedno `GET` přes TLS a vrátí hlavičku a tělo.
Odmítá řídicí znaky (`< 0x20` nebo `0x7F`) v cestě i v `User-Agent` (`InvalidArgument`).
Umí odpověď s `Content-Length`, po částech (`chunked`, s ochranou proti přetečení délky) i do
konce spojení; tělo nad `max_http_body_size` (64 KiB) je chyba `Format`. Žádná přesměrování,
cookies ani opakované použití spojení – jen to, co zařízení potřebuje pro `compat`. Dočasné
řetězce proxy autentizace (`Authorization`, přihlašovací pár, `CONNECT` požadavek) se v
`proxy_tunnel.cpp` bezpečně nulují přes `crypto::secureZero`.

Podpisy (`failure` je nepovinný, výchozí `nullptr`):

<!-- doc-check: skip - deklarace z hlavicky, ne samostatny priklad -->
```cpp
Result<HttpResponse> httpGet(const RelayAddress& relay, std::string_view path_and_query,
                             const TransportOptions& options, ConnectFailure* failure = nullptr);
Result<HttpResponse> httpGet(const RelayAddress& relay, std::string_view path_and_query, std::string_view accept,
                             const TransportOptions& options, ConnectFailure* failure = nullptr);
```

`HttpResponse` = `head` (`HttpHead`: `status` jako `int` a `header("jmeno")`) a `body` (`std::string`).
**Stav jiný než 200 chyba není**: `httpGet` vrátí `ok()` a stav je v `head.status`; jak ho naložit,
rozhoduje volající (ukázka níže z něj dělá `Io`). `ConnectFailure` (je-li předán) dostane důvod selhání
spojení: výčet `ConnectFailure` (`transport/link.h`) má hodnoty `None` (výchozí, bez selhání spojení,
např. neplatný argument), `Dns`, `Tcp`, `Tls`, `Certificate`, `WebSocket`, `Timeout`, `Proxy`; text dá
`connectFailureName`. Jméno nebo jiné hodnoty v `path_and_query` kóduje volající (`httpGet` cestu nemění,
jen odmítne řídicí znaky); jméno DNS z písmen, číslic, `-` a `.` kódování nepotřebuje. `RelayAddress{"host", 443}` je přímé složení,
`RelayAddress::parse("host")` přijme i text s portem a bez portu dá 443 (`kDefaultRelayPort`);
`RelayAddress` má pole `host` (`std::string`) a `port` (`uint16_t`). Meze času jsou v `TransportOptions`:
`connect_timeout_ms` (TCP, výchozí 10 s) a `open_timeout_ms` (celý požadavek, výchozí 20 s); mez těla
`max_http_body_size` (64 KiB). Chyby spojení: `NotFound` (jméno), `Timeout`, `VerificationFailed`
(certifikát), `Io` (TCP, TLS), `Format` (odpověď není HTTP nebo je tělo nad mez).

Hlavička `Accept` je ve výchozí verzi `application/json`. Přetížení s parametrem `accept` pošle
vlastní hodnotu (DoH JSON u Cloudflare vyžaduje `application/dns-json`, jinak vrací stav 400);
prázdná hodnota nebo řídicí znaky = `InvalidArgument`. Python tuto funkci nenabízí (DoH v Pythonu je
`ithaca.ap.platform.lookup_dns_pin`).

```cpp
#include <ithaca/ap/transport/http_client.h>

ithaca::Result<std::string> fetchDohJson(const ithaca::ap::transport::TransportOptions& options) {
    using namespace ithaca::ap::transport;
    const ithaca::Result<HttpResponse> response =
        httpGet(RelayAddress{"cloudflare-dns.com", 443}, "/dns-query?name=example.org&type=TXT", "application/dns-json", options);
    if (!response.ok()) return response.error();
    if (response.value().head.status != 200) {
        return ithaca::makeError(ithaca::ErrorCode::Io, "HTTP status " + std::to_string(response.value().head.status));
    }
    return response.value().body;
}
```

## `LinkRunner` a `LinkHandler`

`LinkRunner` je smyčka vlákna spojení nad libovolným automatem bez I/O. Automat se připojuje
rozhraním `LinkHandler` (všechny metody běží na vlákně spojení):

| Metoda | Kdy |
|---|---|
| `linkConnecting`, `linkConnectFailed`, `linkOpened` | průběh pokusu o otevření linky |
| `linkMessage` | přišla zpráva |
| `takeOutput` | po každém kroku: co poslat |
| `nextWakeMs`, `tick` | časovač automatu (čas = systémové hodiny, ms od epochy UTC) |
| `finished`, `stopRequested`, `linkClosed`, `runnerStopped` | konec |
| `wasEstablished`, `wantsReconnect`, `retryScheduled` | opakování pokusů |
| `acceptsInput`, `outputBacklog` | zpětný tlak oběma směry |
| `relayRoleChanged` | změna aktivního relay uzlu (`RelayRole::Primary` / `Secondary`) při failoveru |

Z jiných vláken: `post(úloha)` (úloha se provede na vlákně spojení), `wake()`, `requestStop()`,
`reconnectNow()`, `join()`, `activeRelayRole()`.

**Opakování** (`ReconnectPolicy`): prodleva 1, 2, 4 … nejvýš 30 s s náhodnou odchylkou ±20 %;
po navázaném spojení (`wasEstablished`) začíná řada znovu od 1 s. `reconnectNow()` čekání
přeskočí (změna sítě). Výchozí je bez opakování; zapíná ho řídicí spojení.

**Active-Passive failover** (`RelayEndpoint`, `RelayFailoverPolicy`, `RelayFailover`, dvouotvírákový
konstruktor `LinkRunner(primary_opener, secondary_opener, handler, policy, failover)`): volitelný
sekundární relay s vlastním připnutým klíčem služby (`service_key` se nikdy nesdílí mezi servery).
Primární relay má vždy prioritu; za úspěšné spojení se považuje až stav `wasEstablished() == true`
(selhání Noise/`hello` se počítá jako výpadek). Po `failover_after_failures` (výchozí 3) po sobě
jdoucích selháních primáru přepne `LinkRunner` na sekundární uzel (`LinkHandler::relayRoleChanged`)
a každých `primary_probe_ms` (výchozí 300 000 ms) provede návratovou sondu na primární uzel, aby
nevznikl split-brain.

## Chyby

| Kód | Kdy |
|---|---|
| `InvalidArgument` | adresa relay, uzel nohy, prázdná nebo příliš velká zpráva |
| `NotFound` | jméno nejde přeložit (`ConnectFailure::Dns`) |
| `Io` | spojení nejde navázat nebo spadlo; linka je zavřená |
| `Timeout`, `Cancelled` | vypršela mez otevření; otevírání přerušil budík |
| `VerificationFailed` | certifikát serveru neprošel (`ConnectFailure::Certificate`) |
| `Format` | odpověď HTTP není platná, tělo je větší než mez |

## Příklad

<!-- doc-check
std::vector<uint8_t> bytes;
-->
```cpp
#include <ithaca/ap/transport/websocket_link.h>

using namespace ithaca::ap;

auto relay = transport::RelayAddress::parse("relay.example.org");
transport::LinkOpenResult opened =
    transport::openWebSocketLink(relay.value(), transport::kControlPath, transport::TransportOptions{});
if (!opened.link) {
    // opened.failure: dns | tcp | tls | certificate | websocket | timeout | proxy;
    // opened.error: ithaca::Error, text pro log v opened.error.message
    return;
}
opened.link->send(bytes);
transport::LinkEvent event = opened.link->poll(5000);
if (event.kind == transport::LinkEvent::Kind::Message) { /* event.message */ }
opened.link->close();
```

Běžná aplikace `Link` přímo nepoužívá – bere [`ControlConnection`](ap_connection.md).

## `DatagramCipher` a `NoiseDatagramLink`

Nízkolatenční přímý datagramový kanál nad `net::UdpProbe` pro hlas a video **bez KCP** (žádné
retransmise ani head-of-line blocking – ztracený paket se zahodí):

- **0-RTT klíče** (`deriveDatagramKeys`): deterministické odvození směrových 32 B klíčů
  `send_key` / `recv_key` přes HKDF-SHA256 ze sdíleného tajemství (např. exportu E2E relace)
  se solí `session_id` (16 B) a doménovým separátorem `"ap/1 call-dgram"` (iniciátor a respondér
  dostanou zrcadlové klíče), případně přímé předání `DatagramKeys`. Nulové tajemství, nulové
  klíče i shodné směrové klíče (`send_key == recv_key`) se v konstantním čase odmítají.
- **Formát na drátě** (max `kMaxDatagramPayload = 1180` B payload, celkem max `1208` B ≤ `1232` B
  bez IP fragmentace):
  `[verze 1 B = 0x01][příznaky 1 B = 0x00][stream_tag 2 B BE][seq 8 B BE][ciphertext][AEAD tag 16 B]`.
- **AEAD a anti-replay** (`DatagramCipher`, čistě bez I/O): ChaCha20-Poly1305 (výchozí) nebo
  AES-256-GCM, 12 B nonce `[0,0,0,0] || le64(seq)`, explicitní AAD
  `"ap/1 call-dgram" || session_id || hlavička (12 B)`. Sekvenční číslo `seq` začíná na 1,
  striktně roste (ochrana proti `UINT64_MAX`) a příjemce drží 64paketové klouzavé anti-replay
  okno, jehož stav se mění až po úspěšném ověření AEAD.
- **Kontrola zdroje, přenos a telemetrie** (`NoiseDatagramLink`): `send()` je best-effort
  (zahození v jádře či síti se nehlásí jako chyba); `createNoiseDatagramLink` vyžaduje otevřený
  `UdpProbe` (`localPort() != 0`) a povolenou cílovou adresu (`allow_loopback = false` odmítá
  `127.0.0.0/8` mimo lokální testy). Výchozí přísná kontrola `from == peer_` zahodí pakety
  z cizí adresy bez ovlivnění stavu okna; volitelné `allow_peer_migration = true` (výchozí
  `false`) povolí migraci `peer_` po úspěšném AEAD ověření paketu se striktně vyšším `seq`
  z povolené adresy – pozor, při zapnutí může on-path útočník přeposláním pravého paketu
  z jiné zdrojové adresy přesměrovat odchozí provoz (bez porušení důvěrnosti a autenticity).
  Statistiky (`DatagramStats`: `packets_sent`, `packets_received`, `packets_dropped_replay`,
  `packets_dropped_auth`, `bytes_sent`, `bytes_received`) a bezpečné nulování klíčového
  materiálu v `close()` i destruktoru přes `crypto::secureZero`.
- **Vláknový model**: jedna instance `DatagramCipher` i `NoiseDatagramLink` patří **jednomu
  vlastnickému vláknu** (včetně `close()`). Jediná metoda bezpečná z jiného vlákna je `wake()`
  (přeruší blokující `receive()`, načež vlastnické vlákno zavolá `close()`). Nic není `RT-SAFE`.

## Testy

| Test | Co ověřuje |
|---|---|
| `test_ap_transport_noise_datagram_link` | `deriveDatagramKeys`, obousměrný `DatagramCipher` (ChaCha20-Poly1305 i AES-256-GCM), limit MTU (`kMaxDatagramPayload`), 64paketové anti-replay okno (duplicity, staré pakety, out-of-order), zfalšovaný tag/ciphertext/hlavička/cizí `session_id`, přenos přes loopback `UdpProbe`, přísná kontrola `from == peer_` i autentizovaná migrace |
| `test_ap_transport_websocket_codec` | klíč a `Accept` podle RFC 6455, žádost a kontrola odpovědi, hlavička HTTP, maskování a délky rámců, fragmenty, řídicí rámce, porušení protokolu |
| `test_ap_transport_relay_address` | tvary adresy relay, uzel nohy jen `a-z0-9`, jména výčtů proti katalogu logu |
| `test_ap_transport_link_runner` | trubka v paměti; smyčka vlákna: zprávy, úlohy z jiného vlákna, časovač, zastavení, opakování s rostoucí prodlevou a nový začátek, `reconnectNow`, Active-Passive failover primár → sekundár s vlastním klíčem → návrat na primár |
| `test_ap_network_websocket_link` | **skutečné TLS a WebSocket na `127.0.0.1`**: echo přes TLS 1.3 i 1.2, 1 MiB, fragmenty s pingem, ping/pong, keepalive, kódy zavření, porušení protokolu serverem, utnuté spojení, **certifikát** (jiné jméno, prošlý, cizí autorita, úložiště systému testovací autoritu nezná, vadný kořen), odmítnutý port, mlčící server (mez), přerušení otevírání, jiná odpověď než `101`, HTTP GET (délka, chunked, do konce, meze), `compat` |

Protistrana síťových testů je `tests/ap/transport/tls_test_server.py` (jen standardní
knihovna Pythonu: TLS, WebSocket a HTTP nad `asyncio`). CTest ji pouští obalem
`run_with_test_server.py`, který testu předá porty v proměnných prostředí. Testovací
certifikáty jsou v `tests/fixtures/ap/tls/` (**jen pro testy**, viz tamní `README.md`).
Síťové testy potřebují `python3`; bez něj **selžou** (nepřeskakují se).

## Přenositelnost

Ověřeno na Windows 11 (MSVC). Kód nad `net` a `crypto` je bez větví podle systému; na Linuxu
a macOS je třeba pustit `test_ap_network_*` (viz [net](net.md) a [crypto](crypto.md#tls-klient)).

## Hooky

Žádné.

## Co zatím chybí

- Přímá cesta přes TCP (`Dialer`, `Listener`; přímá cesta přes UDP už existuje v `UdpLink` a `NoiseDatagramLink`).
- Reakce na změnu sítě: `reconnectNow()` existuje, ale změnu sítě zatím nikdo nezjišťuje.
- Komprese WebSocketu (`permessage-deflate`) se záměrně nenabízí – nese už šifrovaná data.

## HTTP proxy

`TransportOptions::proxy` (`auto` · `none` · `http://[uživatel@]host:port`), `proxy_password`,
`on_proxy`. Spojení jde krokem `CONNECT`, ověření `Basic` (jen s uživatelem v nastavení) nebo
`Negotiate` / `NTLM` účtem Windows. Selhání `ConnectFailure::Proxy`. Viz
[`../ap/proxy.md`](../ap/proxy.md).
