# `ithaca::apssh_device` – fasáda: zařízení s profilem na disku (komponenta `apssh_device`)

Cíl CMake `ithaca::apssh_device` (statická knihovna), jmenný prostor `ithaca::apssh::device`.
Staví se jen s volbou `ITHACA_LIB_WITH_APSSH=ON`. V C API `apssh_device_*`, v Pythonu
`apssh.Device`; nad fasádou stojí řádkový program [`apssh`](#program-apssh).

## Účel

Vrstva L6: **jediná třída, kterou potřebuje aplikace** (příkazová řádka, okno, služba na pozadí).
`Device` skládá profil na disku ([`apssh_profile`](apssh_profile.md)), řídicí spojení a relace
([`apssh_connection`](apssh_connection.md)) a sama dělá to, co by jinak psala každá aplikace znovu:

- při `connect()` se zeptá relay na `compat`, **připne klíč služby** do profilu a spustí řídicí
  spojení (to se po výpadku navazuje samo); **změna připnutého klíče je chyba**
  `VerificationFailed` a spojení se neotevře;
- účet po registraci a po přidání zařízení, každý novější seznam zařízení (přes pravidla přijetí)
  a změnu jména tohoto zařízení v seznamu **zapíše do profilu dřív, než o nich vydá událost**;
- po restartu pokračuje ze stavu na disku (účet, seznam, připnutý klíč) a rozpracovanou
  registraci nebo přidání naváže podle toho, co drží relay;
- odvolání (`bye` s důvodem `revoked`) a ztrátu účtu u relay zapíše do profilu jako stav `lost`.

Relay je nedůvěryhodný: vše, co fasáda vydá jako ověřené (zařízení účtu, protějšek relace), stojí
na podpisech uživatelského klíče a klíčů zařízení. Co je jen tvrzení relay (`online`,
`device_info`, adresy), je tak označené.

## Závislosti

- Komponenty `core`, `log`, `apssh_secure`, `apssh_control`, `apssh_transport`,
  `apssh_connection`, `apssh_profile` (a pod nimi `io`, `util`, `crypto`, `net`).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::apssh_device)`,
  `#include <ithaca/apssh/device/device.h>`.

## Vlákna a real-time

- Metody `Device` a `Session` smí volat libovolné vlákno, i souběžně; `Session::waitOpen` a
  `receive` jen jedno vlákno zároveň.
- Fasáda má **jedno vlákno služby** (čte události řídicího spojení, ukládá do profilu, plní frontu
  událostí). Z něj se do aplikace **nic nevolá** – události se čtou frontou (`waitEvents`).
- Blokují jen `connect()` (dotaz `compat`, nejdéle mez otevření), `waitConnected()`, `connectTo()`
  a metody relace s časovou mezí. Okno je volá z úlohy na pozadí.
- **Stav dřív než událost:** po přečtení události už `status()`, `devices()` a profil na disku
  nesou změnu, kterou událost hlásí.
- **Nic není `RT-SAFE`.**

## Příklad

```cpp
#include <ithaca/apssh/device/device.h>
using namespace ithaca::apssh;

device::Device::Options options;
options.directory = "C:/profily/a";          // prázdné = ITHACA_CONFIG_DIR / výchozí složka
options.log_to_profile = true;               // log do <profil>/apssh.log
auto opened = device::Device::open(std::move(options));
device::Device& me = *opened.value();

me.setSetting("relay", "relay.example.org");
if (Status started = me.connect(); !started.ok()) { /* VerificationFailed = jiný klíč služby */ }
me.waitConnected(20000);

me.registerAccount("tomas@firma.cz");
for (;;) {
    for (const device::Event& event : me.waitEvents(1000)) {
        if (std::holds_alternative<device::RegistrationEmailConfirmed>(event)) {
            me.completeRegistration(code_from_keyboard);       // kód z telefonu, nikdy do logu
        } else if (std::holds_alternative<device::RegistrationCompleted>(event)) {
            // účet je v profilu; me.status().safety_code = otisk účtu
        }
    }
}

auto session = me.connectTo(peer_device_id, "apsshtest", 30000);
session.value()->waitOpen(30000);            // protějšek ověřen proti seznamu zařízení
session.value()->send(data);
device::Session::Received got = session.value()->receive(1000);
session.value()->close();
```

## `Device`

| Skupina | Metody |
|---|---|
| otevření | `Device::open(Options)` – profil se založí nebo načte a **zamkne**; k relay se nepřipojuje. `Options`: `directory`, `create`, `logger` / `log_to_profile`, `transport`, `reconnect`, `thread_hook` |
| stav | `status()` → `DeviceStatus`; `logger()` – logger událostí protokolu (`Options::logger` nebo vlastní logger profilu; `nullptr` = neloguje), aby vrstvy nad fasádou ([`apssh_access`](apssh_access.md)) psaly do stejného logu; `setSetting(key, value)` (`name`, `device_class`, `role`, `relay`, `realm`, `log.level`) |
| spojení | `connect()`, `waitConnected(timeout_ms)`, `disconnect()`, `reconnectNow()`, `waitEvents(timeout_ms)` |
| registrace | `registerAccount(email)`, `completeRegistration(totp_code)`, `cancelRegistration()` |
| přidání tohoto zařízení | `requestDeviceAdd(email)`, `confirmDeviceAdd(totp_code)`, `confirmPairingCode()`, `discardDeviceAdd()` |
| schválení jiného zařízení | `pendingRequests()`, `approveDeviceAdd(pairing_id)`, `rejectDeviceAdd(pairing_id)` |
| zařízení účtu | `devices()`, `rename(device_id, name)`, `revoke(device_id)`, `resetAccount()`, `forgetServiceKey()` |
| relace | `connectTo(device_id, application, timeout_ms)`, `acceptIncoming(session_id)`, `rejectIncoming(session_id)`, `pendingIncoming()`, `sessions()`, `traffic()` (bajty po zařízeních od otevření, i ze skončených relací) |

Chyby operací: `Io` = řídicí spojení není otevřené, `InvalidArgument` = stav nebo parametr,
`NotFound` = neznámé zařízení / žádost / cíl je offline, `Busy`, `Timeout`. Výsledek, který
přijde až od relay, je událost (`OperationFailed` nese jméno operace a chybový kód protokolu,
např. `bad_code` – uživatel smí kód zadat znovu).

`DeviceStatus` (snímek pro kartu Stav): `directory`, `version`, `device_id`, `key_store`,
`settings`, `registration` (`unregistered` · `registered` · `lost`), `user_id`, `safety_code`
(otisk účtu), `device_list_version`, `device_count`, `service_pin` (relay, klíč, otisk), `started`,
`link`, `connected`, `attempt`, `close_reason`, `pending` (rozpracovaná operace) a `pairing_code`.

`DeviceRecord` (`devices()`): `device_id`, `name`, `device_class`, `added_at`, `this_device` – z
podepsaného seznamu, **ověřeno**; `status_known`, `online`, `info`, `recent_addresses` – od relay,
**neověřeno**.

`application` je jméno aplikace nad relací podle schématu zpráv: `[a-z][a-z0-9]{0,31}`.

### Přejmenování a odvolání

`rename` a `revoke` smí jen počítač, který drží uživatelský klíč: podepíše novou verzi seznamu a
pošle ji relay v novém `hello` (`ControlClient::renameDevice` / `revokeDevice`). Relay seznam
uloží, rozešle ostatním a odvolanému zařízení zavře spojení důvodem `revoked`. Odvolané zařízení
dostane událost `AccountLost`, profil přejde do stavu `lost` a relace s ním už neprojdou ověřením
protějšku. **Odvolaný počítač dál zná uživatelský klíč** (design R3) – po odvolání kompromitovaného
počítače je na místě nový účet.

### Události (`waitEvents`)

| Událost (`eventName`) | Kdy | Pole |
|---|---|---|
| `connection_changed` | stav spojení s relay se změnil | `link`, `connected`, `close_reason`, `detail` |
| `connected` | `hello` vyřízeno | `registered` |
| `account_lost` | relay zařízení odvolal nebo účet nezná; profil je `lost` | – |
| `registration_started` | relay poslal e-mail | `registration_code` (k porovnání se stránkou), `expires_at` |
| `registration_email_confirmed` | uživatel potvrdil odkaz – zeptat se na kód z telefonu | `expires_at` |
| `registration_completed` | účet je v profilu | `user_id`, `safety_code` |
| `registration_ended` | bez účtu | `reason` (`expired`, `cancelled`) |
| `device_add_started` | žádost je u relay – zeptat se na kód z telefonu | `expires_at` |
| `pairing_code_ready` | ukázat párovací kód; po porovnání `confirmPairingCode()` | `pairing_code` |
| `device_add_completed` | zařízení je v účtu, účet je v profilu | `user_id`, `safety_code` |
| `device_add_ended` | bez výsledku | `reason` (`rejected`, `expired`, `discarded`, …) |
| `device_add_requested` | jiné zařízení žádá o přidání (jen počítač účtu) | `pairing_id`, `device_name`, `device_class`, `new_device_id`, `client_address`, `expires_at`, `pairing_code`, `replaces_device_id` |
| `device_add_resolved` | žádost je vyřízená | `pairing_id`, `outcome`, `by_this_device` |
| `devices_changed` | seznam nebo stav zařízení se změnil – přečíst `devices()` | `device_list_version` |
| `incoming_session` | jiné zařízení účtu se chce spojit; do 30 s `acceptIncoming` / `rejectIncoming` | `session_id`, `from_device_id`, `from_device_name`, `application` |
| `operation_failed` | relay operaci odmítl | `operation`, `error`, `retry_after`; u `connect` i `target_device_id` (komu bylo spojení určeno) a `application` (kdo vytáčel) |
| `storage_failed` | zápis do profilu selhal (disk) – stav v paměti platí dál | `what`, `detail` |

## `Session`

Šifrovaný proud bajtů mezi dvěma zařízeními účtu (apssh obal od konce ke konci; relay vidí jen
šifru). Vzniká z `connectTo` / `acceptIncoming`.

| Metoda | Co dělá |
|---|---|
| `waitOpen(timeout_ms)` | čeká na ověření protějšku. `VerificationFailed` = protějšek neprošel (text nese důvod, např. `peer_unknown`), `Io` = noha se neotevřela, `Timeout` |
| `send(data)` | data protějšku; při zahlcené lince čeká (zpětný tlak). Dělení na zprávy WebSocketu do 64 KiB dělá knihovna |
| `receive(timeout_ms)` | `Received{data, closed, clean, reason, failure}`; `closed` až po přečtení všech dat, `clean` = řádné zavření protějškem |
| `state()`, `close()` | stav a počitadla bajtů; řádné zavření |

## Cesty k relay (`route_share.h`)

`RouteShare` měří cestu k relay (`ithaca::net::traceRoute`) a vyměňuje ji s ostatními počítači účtu
aplikací `route` ([zpráva](../protocols/apssh-messages.md), kap. 7.1). `start()` spustí vlákno
(po 5 minutách), `serve(session_id)` obslouží příchozí relaci aplikace `route`, `routes()` vrátí
poslední známé cesty a `name(address)` jméno z DNS. Používá ji služba GUI i `apssh listen`.

## Zkouška přímé cesty (`punch.h`)

`punchDevice(device, peer)` vymění s protějškem adresy a zkusí UDP cestu (`ithaca::net::UdpProbe`,
`net/punch.h`); volaná strana (služba GUI, `apssh listen`) relaci obslouží funkcí `answerPunch`.
Příkaz `apssh punch <zařízení>`. Vnější adresu zjišťuje u STUN svého relay (UDP 3478).

## Log

S `Options::log_to_profile` píše fasáda události protokolu do `<profil>/apssh.log`
(`log::openAppLog`, rotace, úroveň z nastavení `log.level`). Bez něj použije `Options::logger`,
nebo neloguje. **Do logu nejdou** kódy z telefonu, tokeny, klíče ani celý e-mail.

## Služba na pozadí

Profil smí mít otevřený jediný proces. Až přibude služba (démon), bude `Device` držet ona a okno
i příkazová řádka se jí budou ptát přes místní IPC; rozhraní `Device` je už tvar takového IPC –
dotazy na snímek stavu (`status`, `devices`, `pendingRequests`, `pendingIncoming`, `sessions`),
příkazy a fronta událostí. IPC samo zatím není: `apssh listen` a okno nad stejným profilem
najednou běžet nemohou (druhý dostane chybu `Busy`).

## Program `apssh`

`examples/apssh` (cíl `apssh`, vzniká v `build*/examples/apssh/`): celý průběh proti skutečnému
relay z příkazové řádky. Texty **anglicky, česky volbou** (viz Jazyk níže); kódy z telefonu a
potvrzení **jen z klávesnice** (standardní vstup), nikdy z argumentů.

```text
apssh [--profile <složka>] [--relay <jméno[:port]>] [--realm <realm>] [--name <jméno>]
      [--lang en|cs] [--timeout <s>] [--wait <s>] <příkaz> [argumenty]

  status                          profil, účet, připnutý klíč služby a stav spojení
  register <e-mail>               založí účet (první zařízení)
  device-add <e-mail>             přidá toto zařízení k účtu
  approve                         počká na žádost jiného zařízení a schválí ji / odmítne
  devices                         zařízení účtu (ověřený seznam + stav od relay)
  rename <zařízení> <jméno>       nové jméno zařízení
  revoke <zařízení> [--yes]       odvolá zařízení z účtu
  connect <zařízení> --size N | --send <soubor> | --echo
  listen [--once] [--allow-exec]  přijímá relace a vrací data (echo); s --allow-exec i vzdálené příkazy
  exec <zařízení> [--end-access] -- <příkaz>   vykoná příkaz na zařízení účtu
  gui [--port N] [--no-browser] [--no-connect]   webové rozhraní na 127.0.0.1 (otevře prohlížeč)
  reset-account [--yes]           smaže účet z profilu
  forget-service-key              zapomene připnutý klíč služby
  chat [on | off]                 konverzace a nepřečtené / zapne nebo vypne chat (bez relay)
  chat <cíl>                      interaktivní chat: řádek = zpráva, příchozí se vypisují; konec Ctrl+D (Windows Ctrl+Z)
  chat <cíl> [--timeout S] -- <text>   pošle zprávu a čeká na doručení: 0 doručeno, 5 uloženo a zatím nedoručeno, 1 neuloženo
  chat-history <cíl> [--limit N]  posledních N zpráv (výchozí 20), bez relay
  chat-delete <cíl> [--yes]       smaže místní kopii konverzace (<cíl> smí být i id konverzace, 32 hex)
```

`<cíl>` chatu je `notes` (Poznámky – všechna má zařízení) nebo zařízení jako u ostatních příkazů.
Výpis cizího textu a jmen je bezpečný pro terminál: řídicí znaky (C0 kromě tabulátoru, DEL, C1), znaky směru textu a neplatné UTF-8 se nahradí `�` a nový řádek ve zprávě je odsazený, takže nepodvrhne řádek výpisu. `listen` vždy obsluhuje i relace chatu (komponenta [`apssh_chat`](apssh_chat.md)); vypnutý chat
odpoví `bye disabled`, takže volající nečeká. `apssh gui` ukazuje stav chatu a zapíná ho (akce
`chat/settings`); stránka chatu přijde v další etapě.

`<zařízení>` je jméno ze seznamu nebo začátek `device_id` (aspoň 6 hex). `--relay`, `--realm` a
`--name` se uloží do profilu, příště nejsou potřeba. `connect --size N` pošle N náhodných bajtů,
čeká je zpět (druhá strana běží `listen`), porovná a vypíše čas a propustnost; `--send` pošle
soubor, `--echo` řádky z klávesnice. Párovací kód a otisky se tisknou ve skupinách jako v okně.

### Jazyk

Jedno pravidlo pro program i rozhraní `gui`, platí první zadané:

1. volba `--lang en|cs` (uloží se do profilu jako nastavení `language`, příště platí sama),
2. proměnná prostředí `APSSH_LANGUAGE` (`en` / `cs`; přepisuje nastavení profilu jako každá
   proměnná `APSSH_*`),
3. nastavení profilu `language` (`Device::setSetting("language", ...)`, v rozhraní Nastavení),
4. jinak **angličtina**.

Mění se jen texty pro člověka. Návratové kódy, jména stavů (`registered`, `unregistered`) a JSON
rozhraní zůstávají stejné. Potvrzení přijímá `y`, `yes`, `a` i `ano` v obou jazycích. Webová
stránka má navíc vlastní volbu jazyka v prohlížeči (Nastavení → Jazyk), která má v tom prohlížeči
přednost před profilem.

### Webové rozhraní (`gui`)

```text
apssh [--profile <složka>] [--relay ...] [--name ...] [--lang en|cs] gui [--port N] [--no-browser] [--no-connect]
```

Spustí místní službu nad profilem (komponenta [`apssh_local_ui`](apssh_local_ui.md)), vypíše
odkaz `http://127.0.0.1:<port>/#token=<token>` a otevře výchozí prohlížeč (Windows `ShellExecute`,
Linux `xdg-open`, macOS `open`; s `--no-browser` ne). Stránka je **vložená v programu** – vedle
programu není žádný soubor. Naslouchá **vždy jen na 127.0.0.1** (jiná adresa nejde zadat);
`--port 0` (výchozí) vybere systém. `--no-connect` = po startu se k relay nepřipojí (připojí se
tlačítkem). Konec **Ctrl+C** (i Ctrl+Break / SIGTERM): služba zavře relace, službu příkazů a
profil, návratový kód 0. Druhý program nad stejným profilem skončí kódem 4.

- Odkaz nese **token sezení** (32 náhodných bajtů) ve fragmentu `#token=` – prohlížeč ho serveru
  neposílá; stránka ho dává do hlavičky `Authorization: Bearer`. Odkaz nesdílet.
- Spouštění příkazů z mých zařízení na tomto počítači je po startu **vypnuté**; zapíná se
  v rozhraní (jen v paměti, restart ho vypne). Hesla ověřuje operační systém.
- `APSSH_TEST_ACCESS_PASSWORD` je **jen pro testy**: hesla příkazů pak ověřuje testovací ověřovač
  knihovny (přijme přesně tuto hodnotu), ne systém. Program to vypíše jako varování a proměnnou
  z prostředí procesu smaže (příkazy ji nezdědí).

### Příkaz na jiném zařízení (`exec`)

Jen v sestavení s `ITHACA_LIB_WITH_APSSH_SSH=ON` (jinak program vypíše, že SSH nemá).

```text
cíl:       apssh listen --allow-exec
volající:  apssh exec PC-pracovna -- hostname
```

- **Cíl** musí běžet s `--allow-exec`; bez něj `listen` každý vzdálený příkaz odmítne (volající
  uvidí „vzdálené příkazy nepovoluje“). Při startu vypíše účet, pod kterým se příkazy vykonají,
  a otisk klíče hostitele SSH.
- Příkaz (vše za `--`, slova spojená mezerou) vykoná shell účtu, pod kterým `listen` běží: Windows
  PowerShell (`pwsh`, jinak `powershell.exe`), jinde shell účtu. Výstup příkazu jde na stdout a
  stderr programu beze změny, **návratový kód programu je kód příkazu**; `255` = příkaz se
  nevykonal (spojení, heslo, zákaz), `2` = špatné použití.
- **Heslo:** při prvním příkazu chce cíl heslo účtu, pod kterým `listen` běží. Program se zeptá
  na chybovém výstupu a čte z klávesnice **bez zobrazení** (není-li vstup klávesnice, vezme první
  řádek standardního vstupu). Heslo nejde zadat argumentem ani proměnnou prostředí a nikam se
  neukládá. Po správném hesle má toto zařízení na cíli povolení, dokud tam `listen` běží;
  `--end-access` ho po příkazu zruší. Tři špatná hesla = 15 minut blokace.
- Vlastní hlášky programu jdou u `exec` jen na chybový výstup.

| Návratový kód | Význam |
|---|---|
| 0 | hotovo |
| 1 | operace selhala (odmítnutí, špatný kód, nepotvrzeno) |
| 2 | špatné použití |
| 3 | spojení s relay se nepovedlo |
| 4 | profil nejde otevřít nebo zapsat (i `Busy` – profil drží jiný proces) |
| 5 | vypršel čas |

Proměnná `APSSH_TEST_ROOT_FILE` (cesta k certifikátu) je **jen pro testy**: certifikát relay se
ověřuje tímto kořenem místo úložiště systému a program to vypíše jako varování.

## Testy

| Test | Co ověřuje |
|---|---|
| `test_apssh_python` → `test_gui.py` | **dva programy `apssh gui`** proti stejnému relay, jen přes HTTP API: odkaz s tokenem, ochrana (401, 421, 403, 405, 413), proud událostí, zámek profilu (kód 4), registrace se špatným kódem, přidání se schválením, zkouška spojení přijatá i odmítnutá, příkaz s testovacím ověřovačem (zákaz → heslo chybí → špatné → správné → bez hesla → konec povolení), Ctrl+C = kód 0, tajemství nejsou v logu, výstupu ani odpovědích |
| `test_apssh_device_device` | fasáda bez sítě: otevření, snímek stavu, nastavení, zámek profilu, operace bez spojení, log do souboru |
| `test_apssh_python` → `test_device.py` | **celý průběh nad skutečným TLS a WebSocketem na `127.0.0.1`** proti malému relay (`device_relay.py`: automat `ControlServer` knihovny + úložiště v paměti): dva profily ve dvou složkách, registrace (i špatný kód), přidání se schválením a shodou párovacího kódu, **nový start objektů ze stavu na disku**, relace s 1 MiB oběma směry, přejmenování, odvolání a odmítnutí odvolaného, odmítnutá žádost, zámek profilu, změna klíče služby = chyba, tajemství nejsou v logu; **program `apssh` jako podproces** (kódy standardním vstupem): registrace, přidání + schválení, seznam, `listen` + `connect --size 1048576`, přejmenování, odvolání |

Celý řetěz je v Pythonu záměrně: zkouší fasádu přes C API (stejná cesta jako relay a okno) a
relay testu je tentýž automat, který běží v `apssh-relay`. Bez `cffi` se test viditelně přeskočí
(kód 77), nikdy tiše.
