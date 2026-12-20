# `ithaca::ap_device` – fasáda: zařízení s profilem na disku (komponenta `ap_device`)

Cíl CMake `ithaca::ap_device` (statická knihovna), jmenný prostor `ithaca::ap::device`.
Staví se jen s volbou `ITHACA_LIB_WITH_AP=ON`. V C API `ap_device_*`, v Pythonu
`ap.Device`.

## Účel

Vrstva L6: **jediná třída, kterou potřebuje aplikace** (příkazová řádka, okno, služba na pozadí).
`Device` skládá profil na disku ([`ap_profile`](ap_profile.md)), řídicí spojení a relace
([`ap_connection`](ap_connection.md)) a sama dělá to, co by jinak psala každá aplikace znovu:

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

- Komponenty `core`, `log`, `ap_secure`, `ap_control`, `ap_transport`,
  `ap_connection`, `ap_profile` (a pod nimi `io`, `util`, `crypto`, `net`).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::ap_device)`,
  `#include <ithaca/ap/device/device.h>`.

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
#include <ithaca/ap/device/device.h>
using namespace ithaca::ap;

device::Device::Options options;
options.directory = "C:/profily/a";          // prázdné = ITHACA_CONFIG_DIR / výchozí složka
options.log_to_profile = true;               // log do <profil>/ap.log
auto opened = device::Device::open(std::move(options));
device::Device& me = *opened.value();

me.setSetting("relay", "relay.example.org");
if (Status started = me.connect(); !started.ok()) { /* VerificationFailed = jiný klíč služby */ }
me.waitConnected(20000);

me.registerAccount("tomas@example.test");
for (;;) {
    for (const device::Event& event : me.waitEvents(1000)) {
        if (std::holds_alternative<device::RegistrationEmailConfirmed>(event)) {
            me.completeRegistration(code_from_keyboard);       // kód z telefonu, nikdy do logu
        } else if (std::holds_alternative<device::RegistrationCompleted>(event)) {
            // účet je v profilu; me.status().safety_code = otisk účtu
        }
    }
}

auto session = me.connectTo(peer_device_id, "aptest", 30000);
session.value()->waitOpen(30000);            // protějšek ověřen proti seznamu zařízení
session.value()->send(data);
device::Session::Received got = session.value()->receive(1000);
session.value()->close();
```

## `Device`

| Skupina | Metody |
|---|---|
| otevření | `Device::open(Options)` – profil se založí nebo načte a **zamkne**; k relay se nepřipojuje. `Options`: `directory`, `create`, `default_realm`, `device_keys` (volitelné injektované HW `crypto::DeviceKeys`, výchozí `nullptr` = softwarový `ap.device_keys`), `external_key_store_name` (volitelné jméno HW úložiště pro `DeviceStatus::key_store`), `logger` / `log_to_profile`, `transport`, `reconnect`, `thread_hook`, `client_role_applications`, `contact_applications` (výchozí prázdné → cizí účty se vždy odmítají), `primary_service_key_pin` (Zero-TOFU 32 B X25519 pin primárního relay), `require_service_key_pin` (**výchozí `true`** = Zero-TOFU: `connect()` odmítne neověřené TOFU a vyžaduje ověření klíče z ručního pinu, dříve uloženého pinu v profilu nebo z DNS TXT `_ap.<host>` `v=ap1`), `allow_unverified_tofu` (výchozí `false`; pouze pro lokální / loopback testy bez pinu a bez DNS TXT), `dns_pin_resolver` (volitelný resolver DNS TXT pro deterministické offline testy), `invisible` (potlačí automatické odesílání `route_share` měření už před `connect()`), `allow_phone_user_key` (politika realmu pro `DeviceClass::Phone`, výchozí `false`), `secondary_relay` + `failover` (volitelný Active-Passive sekundární relay s vlastním nenulovým `service_key` nebo s prázdným/nulovým `service_key` vynucujícím automatické ověření přes DNS TXT `_ap.<secondary_host>`, vždy odlišným od primárního klíče i kanonické adresy `host:port`; podporuje jak cold-start failover při síťovém výpadku primáru, tak failover na nezávisle ověřený sekundární relay při MITM / neshodě pinu primárního relay) |
| stav a politika | `status()` → `DeviceStatus` (včetně `active_relay`, sticky `primary_pin_mismatch`, 6stavového `gateway_state`, `invisible`, `pin_source` a 5krokového `onboarding_steps`); `logger()` – logger událostí protokolu; `setSetting(key, value)` (`name`, `device_class`, `role`, `relay`, `realm`, `log.level`, `language`, `proxy`, `direct`); `setInvisible(bool)` / `invisible()`; `setRevocationCallback(cb)` (vyvoláno po okamžitém uzavření relací odvolaných zařízení nebo odebraných kontaktů); `setContactPeers(peers)` / `contactPeers()` (thread-safe registr ověřených zařízení cizích kontaktů `ContactPeer` s volitelným `user_id`; odebrání kontaktu v `setContactPeers` i `removeContact` okamžitě uzavře jeho otevřené `Session`); `setPrimaryServiceKeyPin(pin)` / `primaryServiceKeyPin()`; `setSecondaryRelay(endpoint)` → `Status` / `secondaryRelay()`; `deleteHardwareKeys()` |
| spojení | `connect()`, `waitConnected(timeout_ms)`, `disconnect()`, `reconnectNow()`, `waitEvents(timeout_ms)` |
| registrace | `registerAccount(email)`, `completeRegistration(totp_code)`, `cancelRegistration()` |
| přidání tohoto zařízení | `requestDeviceAdd(email)`, `confirmDeviceAdd(totp_code)`, `confirmPairingCode()`, `discardDeviceAdd()` |
| schválení jiného zařízení | `pendingRequests()`, `approveDeviceAdd(pairing_id)`, `rejectDeviceAdd(pairing_id)` |
| zařízení účtu | `devices()`, `rename(device_id, name)`, `revoke(device_id)`, `resetAccount()`, `forgetServiceKey()` |
| pozvánky, kontakty a skupiny | `createInvite(handle, box)`, `cancelInvite(handle)`, `fetchInvite(handle)`, `acceptInvite(handle, box)`, `completeInvite(handle)`, `rejectInvite(handle)`, `queryInviteStatus(handle)`, `removeContact(peer_user_id)`, `syncGroupEdges(group_id, member_user_ids, remove)` (box max. 16 KiB) |
| relace | `connectTo(device_id, application, timeout_ms)`, `acceptIncoming(session_id)`, `rejectIncoming(session_id)`, `pendingIncoming()`, `sessions()`, `traffic()` (bajty po zařízeních od otevření, i ze skončených relací), `directPath(device_id)` / `directPaths()` (poslední známý stav přímé cesty P2P vs. relay k zařízením) |

Chyby operací: `Io` = řídicí spojení není otevřené, `InvalidArgument` = stav nebo parametr,
`NotFound` = neznámé zařízení / žádost / cíl je offline, `Busy`, `Timeout`. Výsledek, který
přijde až od relay, je událost (`OperationFailed` nese jméno operace a chybový kód protokolu,
např. `bad_code` – uživatel smí kód zadat znovu).

`DeviceStatus` (snímek pro kartu Stav): `directory`, `version`, `device_id`, `key_store`,
`settings`, `registration` (`unregistered` · `registered` · `lost`), `user_id`, `safety_code`
(otisk účtu), `device_list_version`, `device_count`, `service_pin` (relay, klíč, otisk), `started`,
`link`, `connected`, `gateway_state` (`unconfigured` · `connecting` · `connected_primary` · `connected_secondary` · `offline_retrying` · `pin_mismatch_mitm`), `invisible`, `attempt`, `close_reason`, `active_relay`, `primary_pin_mismatch` (sticky příznak neshody klíče primárního relay i po úspěšném failoveru na ověřený sekundární relay), `pending` (rozpracovaná operace), `pairing_code`, `pin_source` (`"none"` · `"manual"` · `"dns_txt"` · `"dns_txt_dnssec"` · `"stored"` · `"tofu"`) a 5krokový průběh připojení `onboarding_steps` (`OnboardingStep`: `id` = `"endpoint"` · `"https_compat"` · `"dns_txt"` · `"pin_key"` · `"control_hello"`, `state` = `"pending"` · `"running"` · `"ok"` · `"warning"` · `"failed"`, `detail`).

Při `connect()` ověří fasáda po dotazu `compat` veřejný klíč brány buď proti ručně zadanému `primary_service_key_pin` (`pin_source = "manual"`), proti dříve uloženému pinu v profilu (`pin_source = "stored"`), nebo automatickým šifrovaným DoH dotazem na DNS TXT záznam `_ap.<host>` (`v=ap1; key=<64hex>; fp=<64hex>` → `pin_source = "dns_txt_dnssec"` při `AD=true`, jinak `"dns_txt"`). Ve výchozím nastavení (`require_service_key_pin = true`, `allow_unverified_tofu = false`) je Zero-TOFU přísně vynuceno a bez pinu i bez DNS TXT spojení selže fail-closed s `VerificationFailed`. Je-li nakonfigurován `secondary_relay`, neshoda klíče primárního relay (v `/compat` nebo v WSS Noise NK handshaku) označí primární relay za nedůvěryhodný (`primary_pin_mismatch = true`) a přepne na nezávisle ověřený sekundární relay (`ConnectedSecondary` – ověřený vlastním pinem nebo přes DNS TXT `_ap.<secondary_host>`); pokud žádný ověřený sekundární relay neexistuje nebo selže i jeho ověření, přejde zařízení fail-closed do `GatewayState::PinMismatchMitm` a zastaví automatické pokusy o opětovné připojení až do explicitního zásahu volajícího (`setPrimaryServiceKeyPin`, `setSecondaryRelay`, `forgetServiceKey` nebo `disconnect`).

Při lokálním `revoke()` nebo příchozím podepsaném `SignedDeviceList` vyšší verze (`DevicesChanged`) fasáda okamžitě uzavře všechny aktivní `Session` (včetně přímých P2P UDP/KCP spojení) patřící odebraným zařízením; totéž provede při odebrání kontaktu přes `setContactPeers()` / `removeContact()`. Naproti tomu neautentizované textové tvrzení relay (`AccountLost` z `hello` `unregistered` nebo `bye` `"revoked"` bez podepsaného `SignedDeviceList`) uzavře pouze relace jdoucí přes relay, zatímco již navázané kryptograficky ověřené přímé P2P `Session` zůstávají v chodu. Fronty událostí (`4 096`), čekajících příchozích relací (`128`), žádostí o párování (`64`) i paralelních pracovních vláken `RouteShare` (`8`) a DNS cache (`1 024`) mají pevné horní meze proti zahlcení od relay.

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

Šifrovaný proud bajtů mezi dvěma zařízeními účtu (ap obal od konce ke konci; relay vidí jen
šifru). Vzniká z `connectTo` / `acceptIncoming`.

| Metoda | Co dělá |
|---|---|
| `waitOpen(timeout_ms)` | čeká na ověření protějšku. `VerificationFailed` = protějšek neprošel (text nese důvod, např. `peer_unknown`), `Io` = noha se neotevřela, `Timeout` |
| `send(data)` | data protějšku; při zahlcené lince čeká (zpětný tlak). Dělení na zprávy WebSocketu do 64 KiB dělá knihovna |
| `receive(timeout_ms)` | `Received{data, closed, clean, reason, failure}`; `closed` až po přečtení všech dat, `clean` = řádné zavření protějškem |
| `state()`, `sendBacklogBytes()`, `peerAccountFp()`, `close()` | stav a počitadla bajtů; `sendBacklogBytes()` vrací počet bajtů čekajících na odeslání v podkladové lince (pro anti-HoL watermark); `peerAccountFp()` vrací `std::nullopt` pro vlastní účet nebo ověřený `user_fp` cizího kontaktu z `ContactPeers`; řádné zavření |

## Cesty k relay i napřímo (`route_share.h`)

`RouteShare` měří cestu k relay (`ithaca::net::traceRoute`), vyměňuje ji s ostatními počítači účtu
aplikací `route` ([zpráva](../protocols/ap-messages.md), kap. 7.1) a spojuje ji se stavem přímé
cesty (P2P) z `Device::directPaths()`. Relace od cizích kontaktů (`Session::peerAccountFp().has_value()`)
`RouteShare`, `DirectPaths` i `answerPunch` vždy odmítají (`route` i pomocná `direct` patří jen vlastnímu účtu). `start()` spustí vlákno (po 5 minutách), `serve(session_id)`
obslouží příchozí relaci aplikace `route`, `routes()` vrátí pro každé známé zařízení `Known`: cestu
k relay (`report`: `measured_at`, `reached`, `hops`) i sjednocenou informaci o přímé cestě
(`direct`: `path` = `"direct"` / `"relay"` / `"none"`, `endpoint`, `reason`, `detail`, `active`,
`updated_at`, a při známé přímé adrese také `traceRoute` skoky `measured_at`, `reached`, `hops`).
`name(address)` vrací jméno z DNS. Při `Device::invisible() == true` je automatické měření a rozesílání `RouteShare` potlačeno.

## Zkouška přímé cesty (`punch.h`)

`punchDevice(device, peer)` vymění s protějškem adresy a zkusí UDP cestu (`ithaca::net::UdpProbe`,
`net/punch.h`); volaná strana relaci obslouží funkcí `answerPunch`.
Vnější adresu zjišťuje u STUN svého relay (UDP 3478).

## Log

S `Options::log_to_profile` píše fasáda události protokolu do `<profil>/ap.log`
(`log::openAppLog`, rotace, úroveň z nastavení `log.level`). Bez něj použije `Options::logger`,
nebo neloguje. **Do logu nejdou** kódy z telefonu, tokeny, klíče ani celý e-mail.

## Služba na pozadí

Profil smí mít otevřený jediný proces. Až přibude služba (démon), bude `Device` držet ona a okno
i příkazová řádka se jí budou ptát přes místní IPC; rozhraní `Device` je už tvar takového IPC –
dotazy na snímek stavu (`status`, `devices`, `pendingRequests`, `pendingIncoming`, `sessions`),
příkazy a fronta událostí. IPC samo zatím není: dva procesy nad stejným profilem
najednou běžet nemohou (druhý dostane chybu `Busy`).

## Testy

| Test | Co ověřuje |
|---|---|
| `test_ap_device_device` | fasáda bez sítě: otevření, snímek stavu, nastavení, zámek profilu, operace bez spojení, log do souboru |
| `test_ap_python` → `test_device.py` | **celý průběh nad skutečným TLS a WebSocketem na `127.0.0.1`** proti malému relay (`device_relay.py`: automat `ControlServer` knihovny + úložiště v paměti): dva profily ve dvou složkách, registrace (i špatný kód), přidání se schválením a shodou párovacího kódu, **nový start objektů ze stavu na disku**, relace s 1 MiB oběma směry, přejmenování, odvolání a odmítnutí odvolaného, odmítnutá žádost, zámek profilu, změna klíče služby = chyba, tajemství nejsou v logu |

Celý řetěz je v Pythonu záměrně: zkouší fasádu přes C API (stejná cesta jako relay a okno) a
relay testu je tentýž automat, který běží v `ap-relay`. Bez `cffi` se test viditelně přeskočí
(kód 77), nikdy tiše. Koncové aplikace nad fasádou mají vlastní aplikační testy ve svých repozitářích.
