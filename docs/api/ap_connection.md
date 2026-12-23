# `ithaca::ap_connection` – spojení nad skutečnou sítí (komponenta `ap_connection`)

Cíl CMake `ithaca::ap_connection` (statická knihovna), jmenný prostor
`ithaca::ap::connection`. Staví se jen s volbou `ITHACA_LIB_WITH_AP=ON`.

## Účel

Skládá transport L1 ([`ap_transport`](ap_transport.md)) s automaty bez I/O
([`ap_control`](ap_control.md)). Aplikace dostane spojení, které se **samo** připojí na
relay, vede handshake a `hello`, drží se naživu a po výpadku se připojí znovu:

| Co | K čemu |
|---|---|
| `fetchCompat` | první krok po zadání adresy relay: `GET /ap/v1/compat` – kompatibilita verzí a veřejný klíč služby |
| `ControlConnection` | řídicí spojení zařízení (`wss://<relay>/ap/v1/control`): automat `ControlClient` na vlastním vlákně, události frontou, opakování pokusů; i `revokeDevice` / `renameDevice` (nová verze seznamu a nové `hello`; platí až po potvrzení relay, jinak `OperationFailed{hello}`) |
| `SessionConnection` | relace mezi dvěma zařízeními nad datovou nohou (`wss://<relay>/ap/v1/leg/<uzel>`): automat `DeviceSession` na vlastním vlákně, data a události frontou, zpětný tlak |

Automaty `ControlClient` a `DeviceSession` se nemění a dál jdou používat samostatně (testy,
relay); tato komponenta jim jen nosí bajty a čas.

## Závislosti

- Komponenty `core`, `log`, `crypto`, `ap_events`, `ap_control` (a pod ním `ap_secure`,
  `ap_identity`, `ap_codec`), `ap_transport`, `net`.
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::ap_connection)`,
  `#include <ithaca/ap/connection/control_connection.h>`.

## Vlákna a real-time

- **Každé spojení má jedno vlastní vlákno** (řídicí spojení jedno, každá relace jedno).
- Metody smí volat libovolné vlákno, i souběžně. Operace automatu se provedou na vlákně spojení
  a volající počká na jejich návratový stav (krátce – jen výpočet, ne síť).
- **Z vlákna spojení se do aplikace nic nevolá.** Události se čtou frontou s čekáním
  (`waitEvents(timeout_ms)`, `wait(timeout_ms)`) – okno je čte ze svého vlákna nebo z úlohy na
  pozadí, GUI nikdy nečeká na síť.
- Jediná výjimka je `Config::thread_hook` (start a konec vlákna spojení) – pro vrstvu, která si
  na vlákno potřebuje něco navěsit (C API jím směruje log).
- **Nic není `RT-SAFE`.**
- Zánik objektu spojení zavře a počká na vlákno (nejdéle pár sekund na zavírací rámec).

### Záruka: stav dřív než událost

Vlákno spojení **nejdřív změní stav, pak zařadí událost**. Kdo přečte událost (`waitEvents`,
`wait`), najde ve `state()` už změnu, kterou událost hlásí – a to u `ControlConnection`
i `SessionConnection`:

| Po události | platí ve `state()` |
|---|---|
| `LinkOpened` | `link == Open`, `attempt` je číslo tohoto pokusu |
| `HelloCompleted` | `client == Ready`, `registered` a `device_id` podle `hello` |
| `LinkDisconnected` | `link != Open`, `client == Closed`, `close_reason` = důvod z události |
| `ConnectionStopped` | `link == Stopped`; další operace vrací `Io` |
| `SessionOpened` | `session == Open`, `peer_device_id` je ověřený protějšek |
| `SessionClosed` / `SessionFailed` | `session == Closed` |
| `stopped` v dávce relace | `stopped == true`, `session == Closed` |

Opačně to neplatí: stav se může změnit dřív, než si aplikace událost přečte (stav je vždy
aktuální, fronta je historie). Čtěte proto **stav až po události, která ho mění** – ne po čase
a ne „hned po volání“; test, který čeká na stav, má čekat na událost s vlastní mezí.

## Hlavičky

| Hlavička | Obsah |
|---|---|
| `connection/compat.h` | `fetchCompat`, `Compat` |
| `connection/dns_pin.h` | pin klíče relay z DNS TXT: `parseDnsTxtPinRecord`, `isPublicDnsHostname`, `parseDohPinResponse`, `lookupDnsServiceKeyPin`, `DnsPinLookup`, `DnsPinResolver` |
| `connection/control_connection.h` | `ControlConnection`, `ControlConnectionEvent`, `controlConnectionEventName` |
| `connection/session_connection.h` | `SessionConnection`, `SessionConnectionEvent`, `sessionConnectionEventName`, `kLegPingIntervalMs` |
| `connection/link_events.h` | události linky: `LinkConnecting`, `LinkOpened`, `LinkConnectFailed`, `LinkDisconnected`, `RetryScheduled`, `ConnectionStopped` |

## `fetchCompat`

<!-- doc-check: skip: výpis podpisu -->
```cpp
Result<Compat> fetchCompat(const transport::RelayAddress& relay, std::string_view client_version,
                           const transport::TransportOptions& options = {},
                           transport::ConnectFailure* failure = nullptr);
```

Vrací `compatible`, `relay_version`, `minimum_client_version` a `service_key` (X25519). O
kompatibilitě rozhoduje relay. Blokuje nejdéle `open_timeout_ms`. Stav `429` je chyba `Busy`,
`400` `InvalidArgument`.

Klíč služby z `compat` jde k zařízení přes TLS, které může být po cestě prohlížené. Proto se
uživateli ukazuje **otisk klíče služby** (`secure::serviceKeyFingerprint`) k porovnání s hodnotou
z instalace; relay je nedůvěryhodný a důvěra stojí na identitách v L2, ne na TLS.

## `ControlConnection`

<!-- doc-check: skip: kostra s vynechanými hodnotami (...) -->
```cpp
connection::ControlConnection::Config config;
config.relay = transport::RelayAddress::parse("relay.example.org").value();
config.client.service_key = compat.service_key;      // jako u ControlClient
config.client.device_keys = keys.get();
config.client.realm = "firma";
config.client.device_info = ...;
config.client.account = ...;                          // účet z disku, je-li

auto connection = connection::ControlConnection::open(std::move(config));   // hned se vrátí
for (;;) {
    for (const auto& event : connection.value()->waitEvents(1000)) {
        // události linky a události automatu (control::ClientEvent)
    }
}
```

- **Konfigurace:** `relay`, `client` (stejná jako `ControlClient::Config`; čas dodává
  spojení), `transport` (důvěra TLS, meze), `reconnect`, volitelně `opener` / `leg_opener`
  (jiné otevření linky – testy s trubkou v paměti, později proxy), `thread_hook` a volitelný
  Active-Passive sekundární relay (`secondary_relay`, povinně vlastní nenulový `secondary_service_key`
  odlišný od primárního klíče, volitelný `secondary_opener` a `failover`).
- **Události** (`ControlConnectionEvent`) v pořadí vzniku: `LinkConnecting{attempt}` →
  `LinkOpened{attempt, description}` → události automatu (`HelloCompleted` …) →
  `LinkDisconnected{cause, code, reason, detail}` → `RetryScheduled{attempt, delay_ms}` → …;
  neúspěšný pokus dá `LinkConnectFailed{attempt, failure, detail}`. Poslední je vždy
  `ConnectionStopped`.
- **Operace** jsou stejné jako u `ControlClient`, jen bez času: `startRegistration`,
  `confirmRegistration`, `cancelRegistration`, `startDeviceAdd`, `confirmDeviceAdd`,
  `confirmPairingCode`, `discardDeviceAdd`, `approveDeviceAdd`, `rejectDeviceAdd`, `connect`,
  `setContactPeers`, `sendHello`, `acceptPeerDeviceList`, `setOwnDeviceName` (od 10500; když automat zrovna neexistuje – čeká se na nové spojení –, jméno se jen zapamatuje pro příští spojení, ověří se formát a že spojení nemá účet); verze 2 (`client.protocol_versions = {1, 2}`):
  `claimDeviceAdd`, `verifyPairingQr`, `confirmPairingSas`, `registerPush`, `unregisterPush`, `putMailbox`, `fetchMailbox`,
  `ackMailbox` ([`../ap/pairing.md`](../ap/pairing.md), [`../ap/mailbox.md`](../ap/mailbox.md);
  v Pythonu `Connection.claim_device_add` … `mailbox_ack`). Když linka právě není otevřená, selžou hned chybou `Io`
  – **neukládají se do fronty na později** (uživatel by se dočkal akce, na kterou už zapomněl;
  výjimkou je `setContactPeers`, které uloží stav i pro další spojení).
- **`state()`** – snímek: fáze linky (`Connecting`, `Open`, `Waiting`, `Stopped`), číslo pokusu,
  stav automatu, důvod posledního konce, zda je zařízení registrované, `device_id`, `user_id`,
  verze a bajty seznamu zařízení, a aktivní uzel `active_relay` (`Primary` / `Secondary`).
- **`openSession(událost)`** – z `ConnectAccepted` (volající) nebo `IncomingSessionReceived`
  (cíl) založí `SessionConnection`; `sessionConfig(událost)` vrátí jen její konfiguraci (pro
  úpravu mezí před otevřením). Uzel nohy od relay se ověřuje (`a-z0-9`, nejvýš 16 znaků) dřív,
  než se použije v adrese – relay je nedůvěryhodný.
- **`reconnectNow()`** přeskočí čekání na další pokus; **`close()`** pošle `bye`, zavře linku
  a ukončí vlákno. Události a stav jdou číst i potom.

### Opakování po výpadku

Každé nové spojení začíná **novým handshakem** obalu relay (nový `ControlClient`). Prodleva mezi
pokusy je 1, 2, 4 … nejvýš 30 s s náhodnou odchylkou ±20 %; po vyřízeném `hello` začíná řada
znovu od 1 s. **Znovu se nezkouší** po zavření aplikací a po `bye` s důvodem `replaced` (jiné
spojení téhož zařízení má přednost) nebo `revoked` (zařízení bylo odebráno).

Účet, který zařízení za života spojení získalo nebo změnilo (registrace, přidání, nový seznam
zařízení), si spojení **pamatuje** a další `hello` ho už nese. Uložení na disk zůstává na vrstvě
nad tím – události nesou, co uložit.

## `SessionConnection`

<!-- doc-check: skip: kostra s vynechaným kódem (...) -->
```cpp
auto session = connection->openSession(accepted);       // nebo SessionConnection::open(config)
for (;;) {
    auto batch = session.value()->wait(1000);           // batch.events, batch.data, batch.stopped
    ...
}
session.value()->send(data);                            // po události SessionOpened
session.value()->close();
```

- První zpráva nohy je přesně 32 B tokenu, dál proud ap obalu; to dělá `DeviceSession`.
- **Zpětný tlak:** `send()` čeká, dokud v lince čeká na odeslání víc než `send_limit` (4 MiB);
  příjem ze sítě se pozastaví, když aplikace nevybrala víc než `receive_limit` (4 MiB) – pomalý
  příjemce tak zpomalí odesílatele přes TCP a paměť neroste.
- **Keepalive:** `ping` WebSocketu po 30 s ticha (`kLegPingIntervalMs`).
- **Neopakuje se.** Spadlá noha = konec relace (jako u `ssh`); aplikace si otevře novou.
- Kódy zavření od relay: `4001` (token odmítnut) a `4002` (druhá noha nepřišla) dojdou jako
  `LinkDisconnected.code` a jako `transport_reason` události `SessionFailed`.
- `state()` nese stav relace, roli, `session_id`, uzel nohy, obě `device_id` a počty bajtů.
- **Probuzení:** `wake()` (`noexcept`, libovolné vlákno) přeruší čekající `wait()` – vrátí se
  s `Batch::woken = true` (a s daty, která už přišla). Když nikdo nečeká, probuzení se zapamatuje
  pro příští `wait()` (i `wait(0)`); více volání = jedno probuzení. Kdo `wake()` nevolá, nic
  nepozná. Na tom stojí [`device::Session::wake`](ap_device.md#probuzení-relace-wake); v C API
  `ap_session_connection_wake` (událost `{"event":"woken"}`), v Pythonu
  `ap.core.SessionConnection.wake()`.

<!-- doc-check
#include <ithaca/ap/connection/session_connection.h>
ithaca::ap::connection::SessionConnection* session;
void flushOutgoing(ithaca::ap::connection::SessionConnection& session);
-->
```cpp
// vlakno relace                                   // jine vlakno
auto batch = session->wait(-1);                    // queue.push(bytes); session->wake();
if (batch.woken) flushOutgoing(*session);
```

## Pin klíče relay z DNS TXT (`dns_pin.h`)

Doplněk S19 bod 20 (audit H-01: bez pinu se při prvním spojení připnul klíč z odpovědi relay = TOFU).
Provozovatel relay zveřejní veřejný klíč služby (`service_key` z `compat`) v záznamu TXT:

```
_ap.relay.example.org. TXT "v=ap1; key=<64 hex service_key>; fp=<64 hex otisk>"
```

`fp` je volitelný; když je, musí být roven `secure::serviceKeyFingerprint(key)`. Jiné záznamy TXT
na jménu se ignorují, stejně jako neznámé položky uvnitř `v=ap1` (např. `foo=bar`): novější relay může
pole přidat a starší klient pin přečte dál; `key` a `fp` se kontrolují vždy. Bez pinu by zařízení při prvním spojení přijalo klíč, který relay pošle (TOFU);
záznam v DNS dovolí klíč ověřit už napoprvé (Zero-TOFU).

Pojmy: **DoH** = DNS přes HTTPS (dotaz na veřejný resolver po šifrovaném spojení, `cloudflare-dns.com`
nebo `dns.google`); **DNSSEC** = podpisy záznamů DNS – pole `AD` odpovědi DoH říká, že je resolver
ověřil; **NXDOMAIN** / **SERVFAIL** = odpověď „jméno neexistuje“ / „resolver selhal“; **testovací kořen
TLS** = `TransportOptions::trust` nastavený na `TlsTrust::testRoot` (jen testy).

<!-- doc-check: skip - vypis podpisu -->
```cpp
namespace ithaca::ap::connection {
struct DnsTxtPinRecord { crypto::X25519PublicKey service_key; std::optional<secure::Fingerprint> fingerprint; };
Result<std::optional<DnsTxtPinRecord>> parseDnsTxtPinRecord(std::string_view txt_data);
bool         isPublicDnsHostname(std::string_view host) noexcept;
enum class   DnsPinStatus : uint8_t { Found, NotFound, SkippedLocal, Unavailable, InvalidRecord };
const char*  dnsPinStatusName(DnsPinStatus status) noexcept;   // "found", "not_found", "skipped_local", "unavailable", "invalid_record"
struct DnsPinLookup {
    DnsPinStatus status; std::string fqdn;          // "_ap." + jméno malými písmeny
    crypto::X25519PublicKey service_key; secure::Fingerprint fingerprint;   // jen u Found
    bool dnssec_authenticated; std::string source;  // "cloudflare-dns.com", "dns.google" nebo "local"
    std::string detail;                             // anglický důvod pro log, bez tajemství
};
using DnsPinResolver = std::function<DnsPinLookup(std::string_view host)>;
DnsPinLookup parseDohPinResponse(std::string_view json_body, std::string_view fqdn, std::string_view source);
DnsPinLookup lookupDnsServiceKeyPin(std::string_view host, const transport::TransportOptions& options = {});
}
```

Funkce:

| Funkce | Co dělá |
|---|---|
| `parseDnsTxtPinRecord(text)` | rozbor jednoho záznamu (holý text, v uvozovkách i více segmentů). `Ok(nullopt)` = cizí záznam; porušený `v=ap1` = `Format`; `fp` nesedí = `VerificationFailed` |
| `isPublicDnsHostname(jméno)` | `false` pro IP literály, jména bez tečky, `localhost` a `.localhost`, `.local`, `.test`, `.invalid`, `.example`, jméno s portem nebo chybným tvarem |
| `parseDohPinResponse(json, fqdn, zdroj)` | rozbor odpovědi DoH (`Status`, `TC`, `AD`, `Answer`) → `DnsPinLookup`; `zdroj` se jen zkopíruje do `source`. Uříznutá odpověď (`TC`) a záznam bez `name` nebo číselného `type` = `Unavailable` (lookup zkusí další resolver). TXT se bere jen od jména `fqdn` nebo cíle řetězu CNAME od `fqdn` (bez ohledu na velikost písmen a koncovou tečku); TXT cizího jména se ignoruje. |
| `lookupDnsServiceKeyPin(jméno, volby)` | dotaz přes DoH (Cloudflare, při nedostupnosti Google); z `volby` (`TransportOptions`) bere proxy, User-Agent a meze času, důvěra TLS je vždy systémová. Blokuje nejvýš 2 × 5 s (`open_timeout_ms` se ořízne na 5 s na resolver) plus překlad jmen resolverů – volat z pracovního vlákna, nikdy z GUI. Chybu nehází: vše je ve `status` a `detail` (důvod nedostupného resolveru je v `detail` i tehdy, když záložní odpověděl; u selhání spojení s druhem v hranatých závorkách, např. `cloudflare-dns.com [tls]: …`, hodnoty jako `connectFailureName`) |

`DnsPinLookup::status`: `Found` (klíč a otisk vyplněné; `dnssec_authenticated` = DoH vrátil `AD`),
`NotFound` (jméno nebo záznam není), `SkippedLocal` (jméno není veřejné nebo volby nesou testovací
kořen TLS – dotaz se neposlal), `Unavailable` (DoH neodpověděl), `InvalidRecord` (porušený záznam
nebo dva záznamy s různým klíčem – vždy odmítnout). Na DoH odchází jen jméno `_ap.<host>`.

Doporučené chování aplikace (tak to dělá `Device` s `verify_dns_pin`): `Found` → klíč z DNS je pin;
`InvalidRecord` → odmítnout spojení; `NotFound`, `SkippedLocal`, `Unavailable` → použít dříve uložený
pin, a když žádný není, spojení odmítnout (nikdy nepřijmout klíč naslepo).
`Found` platí i bez DNSSEC (`dnssec_authenticated == false`): důvěra stojí na TLS spojení k veřejnému
resolveru; DNSSEC se jen hlásí (`Device` ho ukáže v `pin_source` jako `dns_txt_dnssec`).
`fingerprint` u `Found` je vždy spočtený z klíče (`secure::serviceKeyFingerprint`), i když záznam `fp`
nemá. Klíč z `compat` porovnává se `service_key` `Device` sám (shoda všech 32 bajtů); kdo volá jen
`lookupDnsServiceKeyPin`, porovná pole bajtů stejně. Komponenta sama neloguje;
stav a `detail` loguje volající.

Python (`from ithaca.ap import platform`): `parse_dns_txt_pin(text)` → `None` (cizí záznam) nebo záznam
s `service_key` a `fingerprint` (`bytes` nebo `None`); porušený záznam = `ap.FormatError`, `fp` nesedí =
`ap.VerificationFailedError`. `is_public_dns_hostname(jméno) -> bool`. `parse_doh_pin_response(body: bytes,
fqdn, source)` a `lookup_dns_pin(host, transport=None)` (`transport` = slovník voleb jako u `ap.Device`,
např. `{"proxy": "none"}`) vracejí objekt s atributy `status` (`"found"`,
`"not_found"`, `"skipped_local"`, `"unavailable"`, `"invalid_record"`), `fqdn`, `service_key`, `fingerprint`
(`bytes` nebo `None`), `dnssec_authenticated`, `source`, `detail`; výjimku nevyhazují.

Použití ve fasádě: `Device::Options::verify_dns_pin` ([ap_device](ap_device.md)).

```cpp
#include <ithaca/ap/connection/dns_pin.h>

using namespace ithaca::ap;
const connection::DnsPinLookup pin = connection::lookupDnsServiceKeyPin("relay.example.org");
if (pin.status == connection::DnsPinStatus::Found) {
    // pin.service_key porovnat s klíčem z compat (Device to dělá samo)
}
```

```python
from ithaca.ap import platform
record = platform.parse_dns_txt_pin("v=ap1; key=" + "11" * 32)   # Record(service_key, fingerprint=None)
print(platform.lookup_dns_pin("relay.example.test").status)       # "skipped_local" (bez sítě)
```

## Log

Je-li v konfiguraci automatu logger, píší spojení na kanál `ap.transport` události katalogu
([protocols/ap-log-events.md](../protocols/ap-log-events.md)): `control_connecting`,
`control_connected`, `control_connect_failed`, `control_retry_scheduled`, `control_disconnected`,
`leg_connecting`, `leg_connected`, `leg_connect_failed`, `leg_closed` – a dál vše, co píší
automaty. Token nohy ani klíče se nelogují.

## Chyby

| Kód | Kdy |
|---|---|
| `InvalidArgument` | konfigurace automatu, uzel nohy, operace ve stavu, kdy nejde |
| `Io` | linka právě není otevřená; relace skončila; nejde založit vlákno |
| `VerificationFailed` | certifikát relay; protějšek relace je toto zařízení |
| `Busy`, `Format`, `Timeout`, `NotFound` | `fetchCompat`: omezení dotazů, vadná odpověď, mez, jméno relay |

## Příklad

Celý průběh proti živému relay je ukázka `examples/ap-probe` (níže). Zkráceně:

<!-- doc-check
std::unique_ptr<ithaca::crypto::DeviceKeys> keys;
ithaca::ap::control::DeviceInfo info;
-->
```cpp
#include <ithaca/ap/connection/compat.h>
#include <ithaca/ap/connection/control_connection.h>

using namespace ithaca;
using namespace ithaca::ap;

auto relay = transport::RelayAddress::parse("relay.example.org");
auto compat = connection::fetchCompat(relay.value(), "0.1.0");
if (!compat.ok()) return compat.error();

connection::ControlConnection::Config config;
config.relay = relay.value();
config.client.service_key = compat.value().service_key;
config.client.device_keys = keys.get();
config.client.realm = "test";
config.client.device_info = info;
auto opened = connection::ControlConnection::open(std::move(config));

bool done = false;
while (!done) {
    for (const auto& event : opened.value()->waitEvents(500)) {
        if (const auto* client = std::get_if<control::ClientEvent>(&event)) {
            done = done || std::holds_alternative<control::HelloCompleted>(*client);
        }
    }
}
opened.value()->close();
```

### Zkouška živého relay: `ap-probe`

```
ap-probe <relay> [realm] [--client-version x.y.z] [--timeout sekundy]
```

Program (`examples/ap-probe`, vzniká v `<build>/examples/ap-probe/`) udělá `compat`,
vygeneruje jednorázové klíče, otevře řídicí spojení **nového (neregistrovaného) zařízení**
a počká na vyřízené `hello`; vypisuje události a log. Nic neukládá. Návratový kód 0 = `hello`
vyřízeno. Adresa relay se zadává na řádce a do repozitáře nepatří. Je to zároveň nejkratší
ověření celého zásobníku na novém systému (sokety, TLS s úložištěm systému, WebSocket).

## Testy

| Test | Co ověřuje |
|---|---|
| `test_ap_network_connections` | řídicí spojení přes skutečný WebSocket a TLS proti automatu `ControlServer` za testovacím serverem: handshake, `hello`, registrace, řádné zavření; **výpadek sítě → nové spojení s prodlevou a novým handshakem**, `bye replaced` bez dalšího pokusu; nedostupný relay (pokusy se opakují, zavření je okamžité); špatná konfigurace; **relace dvou zařízení přes datovou nohu** – 1 MiB oběma směry a řádné zavření; kódy `4001` a `4002`, vadný uzel nohy, relace sama se sebou |
| `test_ap_connection_state_order` | **záruka „stav dřív než událost“** bez sítě a bez čekání na čas: `ControlConnection` proti automatu `ControlServer` a dvě `SessionConnection` proti sobě nad trubkou v paměti (`createMemoryLinkPair`, `Config::opener`); protistranu vede krok po kroku vlákno testu a po každé události se čte stav (otevření linky, `hello`, konec linky, zastavení; otevření a zavření relace, konec vlákna) |
| `test_ap_network_websocket_link` | `fetchCompat` (odpověď, nekompatibilní verze, `429`, špatná verze) – viz [ap_transport](ap_transport.md#testy) |
| `test_ap_c_api`, `test_ap_python` | totéž přes C API a balíček Pythonu |

Vše běží na `127.0.0.1` proti `tests/ap/transport/tls_test_server.py`.

## Hooky

Žádné.

## Co zatím chybí

- Uložení účtu a klíčů na disk a připnutí klíče služby dělá fasáda L6
  ([`ap_device`](ap_device.md)), ne tato komponenta.
- Zjištění změny sítě (volat `reconnectNow()`), cesta přes proxy a přímá cesta (viz
  [ap_transport](ap_transport.md#co-zatím-chybí)).
- SSH nad relací (L3).
