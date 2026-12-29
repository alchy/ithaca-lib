# `ithaca::ap_control` – řídicí spojení, vrstva L5 (komponenta `ap_control`)

Cíl CMake `ithaca::ap_control` (statická knihovna). Staví se jen s volbou
`ITHACA_LIB_WITH_AP=ON` (výchozí `OFF`). Je to vrstva L5 protokolu ap
([ap/design.md](../ap/design.md), kap. A7). Závazný formát:
[protocols/ap-messages.cddl](../protocols/ap-messages.cddl) a
[protocols/ap-messages.md](../protocols/ap-messages.md).

## Účel

**Řídicí spojení** je rozhovor zařízení s `ap-relay`: `hello`, registrace, přidání zařízení,
žádost o spojení a oznámení. Komponenta je bez I/O (žádné sokety, vlákna ani hodiny – čas se
předává, náhoda jde portem `RandomSource`) a dává:

- **typované zprávy** celého katalogu s **přísným kodekem** (`messages.h`): neznámý nebo
  opakovaný klíč, nekanonické CBOR nebo hodnota mimo schéma je chyba,
- **`ControlClient`** – automat zařízení nad `secure::RelayChannelClient`: operace aplikace
  dovnitř, typované události ven,
- **`ControlServer`** – automat jednoho spojení na straně relay nad `secure::RelayChannelServer`:
  vydává **typované příkazy** a přijímá **typované výsledky**,
- **`DeviceSession`** – relace mezi dvěma zařízeními nad datovou nohou po `connect` /
  `incoming_session`: token nohy, ap obal (`secure::DeviceChannel`), proud šifrovaných dat
  a řádné zavření. Relay z ní vidí jen šifru.

### Dělení práce knihovna × relay

| Drží knihovna (vše, co je vidět na jednom spojení) | Drží relay (jen stav sdílený mezi spojeními) |
|---|---|
| obal relay, rámce, kodek zpráv | účty, uživatelské klíče, seznamy zařízení |
| stav zařízení (před `hello` · `unregistered` · `registered`) a která zpráva je kdy dovolená | rozpracované registrace a žádosti o přidání, jejich platnost |
| kontroly zpráv: shoda s `hello`, podpis dohodového klíče pro účet (ap-ka/2, `device_add_signed`), pravidla přijetí seznamu, seznam verze 1 u `account_init`, cíl `connect` v seznamu | TOTP, e-maily, meze a blokace |
| párování odpovědí, fronta požadavků, `ping`, časové meze, důvody `bye` | přítomnost, doručení oznámení jiným spojením, tokeny datové nohy |
| tvary výsledků, kódy chyb, auditní záznamy spojení | události mimo spojení (stránka z e-mailu, vypršení, správa) |

**Žádná operace neskončí bez výsledku kroku brány.** Požadavek, který potřebuje rozhodnutí relay,
se změní v příkaz s `awaits_result = true`; dokud relay nezavolá `complete(id, výsledek)`,
zařízení odpověď nedostane a další požadavky čekají ve frontě (jen `ping` se vyřizuje hned).
`account_init` neprojde bez potvrzeného kódu z telefonu na tomto spojení (nebo bez `pending`
ve stavu `waiting_account_init` od relay). Výsledek, který k příkazu nepatří, `complete` odmítne.

## Závislosti

- Komponenty `core`, [`crypto`](crypto.md), `log`, [`ap_codec`](ap_codec.md),
  [`ap_events`](ap_events.md), [`ap_secure`](ap_secure.md),
  [`ap_identity`](ap_identity.md) – jen směrem dolů.
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::ap_control)`,
  vkládání `#include <ithaca/ap/control/control_client.h>`.
- Z jiných jazyků: ploché C API [`ap_c`](ap_c.md) a balíček Pythonu
  [`ap`](ap_python.md).

## Vlákna a real-time

- Jedna instance automatu patří **jednomu vláknu**; různé instance smějí běžet na různých vláknech.
- **Nic není `RT-SAFE`** kromě funkcí `…Name()`. Podpis čipem a ověření seznamu smějí trvat –
  nevolat z GUI vlákna.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/ap/control/common.h` | `CloseReason` (včetně `ProtocolViolation`, `TokenInvalid`, `PairTimeout`), `closeReasonName`, `ControlTiming` (ping 25 s, mrtvé spojení 60 s, neregistrované nejvýš 35 min, handshake 30 s – `handshake_timeout_ms`), `WireMessage` |
| `ithaca/ap/control/messages.h` | typy všech zpráv (`Hello`, `Register`, `DeviceAddPending`, `Connect`, …), `DeviceInfo`, `Pending`, `ProtocolError`, kodéry a dekodéry požadavků, výsledků, chyb a oznámení, jména výčtů |
| `ithaca/ap/control/control_client.h` | `ControlClient`, `ClientAccount`, `ContactPeer`, události `ClientEvent` |
| `ithaca/ap/control/control_server.h` | `ControlServer`, příkazy `ServerCommand`, `CommandStatus`, `CommandResult`, `ServerAccount` |
| `ithaca/ap/control/device_session.h` | `DeviceSession`, `SessionRole`, události `SessionEvent` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

### `ControlClient` (zařízení)

| Volání | Význam |
|---|---|
| `create(config, now_ms)` | klíč služby, klíče zařízení, realm, `device_info`, případně účet z disku (`ClientAccount`), volitelně `allow_phone_user_key` (politika realmu pro `DeviceClass::Phone`) a `require_pairing_commitment` (žádost o přidání bez závazku se odmítne i na spojení verze 1; na verzi 2 vždy). Verzi z `hello` mimo `protocol_versions` klient nepřijme (`OperationFailed` `hello` / `version_incompatible`, konec spojení) |
| `receive` / `takeOutput` | bajty ze sítě a do sítě |
| `void tick(uint64_t now_ms)`, `uint64_t nextWakeMs()` | `tick` nic nevrací – vypršené meze hlásí událostmi (`OperationFailed`, `ConnectionClosed`). `ping` každých 25 s (další až po odpovědi na předchozí), 60 s bez zprávy = konec; mez handshaku 30 s (`timing.handshake_timeout_ms`); mez verdiktu relay o nové verzi seznamu 30 s (`timing.list_confirm_timeout_ms`, 0 = bez meze) |
| `transportClosed(reason)`, `close()` | konec transportu (`Peer`, `Network`, nebo `ProtocolViolation` = transport porušil protokol, např. textová zpráva WebSocketu; v logu `protocol_error`); `close()` pošle `bye` |
| `startRegistration`, `confirmRegistration`, `cancelRegistration` | registrace (R1); po správném kódu automat sám vyrobí uživatelský klíč, první seznam a obalí klíč pro toto zařízení |
| `startDeviceAdd`, `confirmDeviceAdd`, `confirmPairingCode`, `discardDeviceAdd` | nové zařízení (R2); výsledek přijme až po potvrzení párovacího kódu. Od `AP_API_VERSION` 10800 jen na spojení verze 4, jinak `startDeviceAdd` vrátí `Unsupported` ([Verze 4](#verze-4-přidání-zařízení-vázané-na-účet)). `discardDeviceAdd(now_ms)` je přetížení s časem volání (pro časové meze a log); varianta bez času zůstává |
| `approveDeviceAdd`, `rejectDeviceAdd` | počítač účtu rozhoduje o žádosti; podpis nové verze seznamu a obalení klíče dělá automat. Ve verzi 4 `approveDeviceAdd` nejdřív pošle novému zařízení účet a schválení dokončí sám, až přijde jeho podpis ([Verze 4](#verze-4-přidání-zařízení-vázané-na-účet)) |
| `connect(target, application)` | žádost o spojení; cíl musí být v drženém seznamu (nebo v `contact_peers` pro aplikaci z `contact_applications`) a nesmí to být toto zařízení |
| `setContactPeers(peers)` | aktualizace seznamu ověřených zařízení cizích kontaktů (`ContactPeer`) pro meziúčtové relace. `ContactPeer{device_id, signing_public_key, user_fp, key_agreement_public_key?, key_agreement_signature?, realm, user_id}`: `realm` a `user_id` (od 10800) = účet kontaktu z připnutého záznamu kontaktu, nikdy z pole zprávy. Zapečetit kontaktu (`Device::sealToDevice`) jde jen s `key_agreement_signature` platným pro tento účet (ap-ka/2); bez podpisu, `realm` nebo `user_id` `NotFound` |
| `sessionConfig(event)`, `openSession(event, now_ms)` | z `ConnectAccepted` nebo `IncomingSessionReceived` dá konfiguraci relace, resp. rovnou `DeviceSession` (role, token, protějšek, účet a držený seznam; u cizího kontaktu nastaví atomicky `same_account = false`, `peer_signing_key` a `peer_account_fp`) |
| `acceptPeerDeviceList(list, now_ms)` | novější seznam, který relace dostala od protějšku (`SessionDeviceListChanged`); projde pravidly přijetí jako každý jiný a ohlásí se `DeviceListChanged` |
| `sendHello` | nové `hello` na stejném spojení (po dokončeném přidání) |
| `Status setOwnDeviceName(std::string_view name, uint64_t now_ms)` (od 10500) | jméno tohoto zařízení před registrací / přidáním do účtu (jen bez účtu; s účtem `renameDevice`). Zapíše `device_info.device_name` (`deviceInfo()`); ponese ho příští `register` / `device_add_request` i `hello`. Relay vyžaduje stejné jméno v žádosti a v `hello`, proto v otevřeném spojení pošle nové `hello` (→ `HelloCompleted`); v handshaku ho ponese první `hello`. Chyba odpovědi na nové `hello` → `OperationFailed{Hello}`; jméno zůstává, ale `startRegistration` / `startDeviceAdd` ho do potvrzení relay odmítnou (`InvalidArgument`) – zavolat `setOwnDeviceName` znovu (i se stejným jménem pošle nové `hello`). Stejné jméno = nic, kromě případu, kdy poslední `hello` s ním skončilo chybou – pak se pošle znovu. Zavřený automat jméno jen zapíše pro další spojení (`ControlConnection` ho převezme). `InvalidArgument`: zařízení drží účet, registrace nebo přidání už běží (jen co zná automat – registraci, kterou drží relay, převezme až z `hello`), `hello` je na cestě, jméno mimo schéma (1–64 B UTF-8 bez řídicích znaků, jako `validDeviceInfo`) |
| `Status revokeDevice(const DeviceId& device_id, uint64_t now_ms)`, `Status renameDevice(const DeviceId& device_id, std::string_view name, uint64_t now_ms)` | vrácený `Status` (= `ithaca::Status`, struktura `{ErrorCode code; std::string message; uint32_t subcode}`, `ok()`; kód `status.code`, např. `ErrorCode::InvalidArgument`) = jen odeslání (chyba hned: stav automatu, druhá změna před verdiktem, bez uživatelského klíče, u `revokeDevice` cíl je toto zařízení (přejmenovat sebe `renameDevice(deviceId(), …)` smí), u `renameDevice` neplatné nebo obsazené jméno → `InvalidArgument` – příčiny rozliší aplikace sama předem: vlastní `const DeviceId& deviceId()`, uživatelský klíč (drží ho zařízení, jehož účet má neprázdné `ClientAccount::wrapped_user_key` / `RegistrationCompleted` / `DeviceAddCompleted.wrapped_user_key`; telefon ho nemá) a vlastní stav „čeká na verdikt“; neznámé zařízení → `NotFound`); výsledek přijde událostí z `takeEvents()`. Nová verze seznamu (jen počítač s uživatelským klíčem) v novém `hello`. **Platí až po potvrzení relay:** držená (a `DeviceListChanged`) se stane, až první `device_list_update` po výsledku toho `hello` nese právě ji. Relay drží jiný seznam (mezitím změna z jiného počítače, `stale_list` / `not_allowed`) → `OperationFailed{hello, stale_list}` a držený zůstane seznam od relay; chyba `hello` → `OperationFailed{hello, <kód relay>}`; konec spojení nebo žádný verdikt do `timing.list_confirm_timeout_ms` (30 s) → `OperationFailed{hello, unavailable}` (výsledek nejistý, rozhodne příští `device_list_update`); zařízení po `hello` neregistrované → `not_allowed`. Do verdiktu se další změna odmítne (`InvalidArgument`). Jméno tohoto zařízení se při neúspěchu přejmenování sebe (`renameDevice`) vrátí (`const DeviceInfo& deviceInfo()`, pole `device_name` = jméno, které ponese příští `hello`) – i po `Unavailable`, kdy relay změnu přijmout mohla; o jménu v účtu pak platí jen seznam (`deviceList()`, pole `DeviceEntry::name`), `deviceInfo()` výsledek neukazuje (vrstva `Device` jméno profilu podle seznamu srovná sama). Potvrzení poznáš tak, že `DeviceListChanged{signed_device_list, version}` přijde a v `deviceList()->list().devices` (`deviceList()` vrací `const identity::DeviceListKeeper*`, položky `identity::DeviceEntry` s poli `device_id` a `name`; bez účtu `nullptr`) odvolané zařízení už není (u přejmenování nese nové jméno). Pořadí: `HelloCompleted` přijde vždy před verdiktem. `DeviceListChanged` se seznamem, ve kterém změna není (např. změna z jiného počítače před verdiktem), verdikt není – čekání trvá do verdiktu nebo do `Unavailable`. Při odmítnutí přijde `OperationFailed` před `DeviceListChanged` se seznamem od relay (ten jen když se držený seznam změnil). `OperationFailed` (struktura `{MessageType operation; ErrorInfo error{ProtocolError code; uint32_t retry_after}; std::vector<uint8_t> id; bool remove}`, pole `operation` = `MessageType::Hello`, `error.code` = hodnota výčtu `ProtocolError`: `StaleList`, `NotAllowed`, `Unavailable` nebo kód chyby `hello` – `VersionIncompatible`, `RealmUnknown`, `Unavailable`; `error.retry_after` = 0, `id` prázdné). Každé `OperationFailed` čekání ukončí, další `revokeDevice` / `renameDevice` je pak povolené: po `StaleList` hned (nad seznamem od relay – přišel-li jiný, je i v `DeviceListChanged`), po `Unavailable` nic nečeká (stav „bez verdiktu“ už není čekání automatu): při konci spojení přijde `OperationFailed{hello, unavailable}` vždy před `ConnectionClosed` a zavřený automat nové volání odmítne (`InvalidArgument`, stav) – opakovat na novém spojení – zavřený `ControlClient` už neožije, nové spojení = nová instance (`ControlConnection` ji založí sama) – po jeho `HelloCompleted` (relay hned za jeho výsledkem pošle svůj seznam; změnil-li se, přijde `DeviceListChanged`); po časové mezi spojení dál běží a opakovat lze hned. Opakování po `Unavailable` je bezpečné vždy; před ním se podívej do `deviceList()`: odvolané zařízení tam už není, resp. nese nové jméno = změna prošla, nic neopakovat (opakované `revokeDevice` by vrátilo `NotFound`); dorazí-li seznam relay až po opakování, skončí opakování `StaleList` a platí `deviceList()`. Žádné další pravidlo automat nevynucuje. **Bez pravidelného `tick()` (podle `nextWakeMs()`) čekání bez verdiktu nikdy neskončí** – `Unavailable` z časové meze vydá až `tick()`. **Relace:** automat relace nevlastní a s odvolaným zařízením je nezavírá – to dělá vrstva nad ním (`Device::revoke` je zavře hned); kdo používá `ControlClient` přímo, zavře své `DeviceSession` k odvolanému zařízení sám – hned po úspěšném odeslání (`ok()`), ne až po verdiktu. Log: jen `hello_failed` s kódem, bez seznamu a jmen |
| `createInvite`, `cancelInvite`, `fetchInvite`, `acceptInvite`, `completeInvite`, `rejectInvite`, `queryInviteStatus`, `removeContact`, `syncGroupEdges` | pozvánky kontaktů (`invite_*`, strop boxu `kInviteBoxMaxBytes = 16384` B; verze 3: `completeInvite(handle, box, now_ms)` s boxem výsledku 1..`kInviteResultBoxMaxBytes` = 256 B, bez vyjednané verze 3 `Unsupported`; `InviteResultReceived::box` a `InviteStatusReceived::box`; událost `ContactAccountResetReceived{user_id}` – viz [`../ap/invite-notices.md`](../ap/invite-notices.md)), odebrání hrany kontaktu (`contact_remove`) a synchronizace členských hran skupin (`group_edges_sync`: `group_id` 1..64 tisknutelných ASCII znaků bez mezer, 1..32 `member_user_ids` nebo 0..32 při `remove = true`) pro registrované zařízení |
| `takeEvents()` | co se stalo a co má vrstva nad automatem uložit |

Události: `HelloCompleted`, `OperationFailed` (chyba protokolu s kódem a `retry_after`),
`RegistrationCreated`, `RegistrationEmailConfirmed`, `RegistrationExpired`,
`RegistrationCancelled`, `RegistrationCompleted`, `DeviceAddCreated`, `DeviceAddCodeReady`,
`DeviceAddCompleted`, `DeviceAddEnded`, `DeviceAddRequested`, `DeviceAddDecided`,
`DeviceAddResolvedElsewhere`, `DeviceListChanged`, `DevicesStatusReceived`, `ConnectAccepted`,
`IncomingSessionReceived`, `ConnectionClosed`.

Relay je nedůvěryhodný (zákon 2), proto automat zařízení sám: ověřuje podpis dohodového klíče
nového zařízení pro vlastní účet (ap-ka/2 nad `realm` a `user_id` tohoto zařízení), počítá párovací kód, seznam přijímá jen podle pravidel přijetí se známým
uživatelským klíčem a uživatelský klíč přijme jen tehdy, když jeho veřejná část sedí s klíčem,
ze kterého počítal potvrzený párovací kód. Automat nic neukládá – co zapsat na disk, nese událost.

Odpovědi relay `not_allowed` na `connect` (cíl je volající sám, chybí držený seznam, cíl mimo účet bez povolení v `cross_account_applications`, cíl
s rolí `client`) vyrábí `ControlServer`, ne kód relay; kryje je `test_ap_control_server`
a tok `connect`. Relay je testovat
znovu nemusí – stačí mu test, že příkaz `OpenSession` vyřizuje správně.

### `ControlServer` (relay)

| Volání | Význam |
|---|---|
| `create(config, now_ms)` | soukromý klíč služby (čte se jen tady; kopii drží jen handshake a po něm ji smaže – volající smí svůj buffer hned vynulovat), `node`, `client_address` (do logu), výchozí politika realmu (`allow_phone_user_key = false`, `max_devices = 64`, `cross_account_applications = {}`) a volitelný `lookup_account_by_user_id` pro atomickou migraci zařízení A → B v `completeLookup` |
| `receive` / `takeOutput` | bajty ze sítě a do sítě |
| `takeCommands()` | příkazy pro relay |
| `complete(id, result, now_ms)` | výsledek příkazu s `awaits_result` |
| `notify(notification)` | oznámení zařízení (od jiného spojení nebo ze stránky); jen po `hello` a jen to, co stavu zařízení patří – jinak chyba |
| `offerNotification(notification)` | totéž, ale vrací `Result<bool>`: `false` = spojení oznámení teď nepřijímá (před `hello`, po konci, jiný stav zařízení) a **nic se neposlalo ani nezapsalo**; chybou zůstává jen oznámení vadné samo o sobě. Pro rozesílání více spojením bez zachytávání chyb |
| `close(reason)` | `bye` s důvodem `shutdown` · `replaced` · `revoked` a konec |
| `tick`, `nextWakeMs`, `transportClosed` | časové meze (handshake 30 s – `timing.handshake_timeout_ms`, 60 s bez zprávy, neregistrované 35 min, `timing.max_unanswered_pings` = 4 nezodpovězené `ping` → konec `keepalive_timeout`, i když klient posílá jiný provoz; 0 = bez meze); `transportClosed(ProtocolViolation)` zapíše `disconnect` s důvodem `protocol_error` |
| `deviceState()`, `deviceId()`, `userId()`, `realm()`, `deviceInfo()`, … | co automat o spojení ví |

### `DeviceSession` (relace mezi zařízeními)

Jedna relace = jedna datová noha jednoho zařízení ([ap-protocol.md](../protocols/ap-protocol.md),
kap. 5–7). Bez I/O: vrstva nad ní otevře WebSocket nohy a přelévá bajty.

| Volání | Význam |
|---|---|
| `create(config, now_ms)` | role (`Caller` / `Target`), `session_id`, `session_token`, `peer_device_id`, `application` (svázané do prologu ap obalu), `leg_node`, klíče zařízení, účet a podepsaný seznam (relace si z něj založí **vlastního** držitele seznamu), nebo ukazatel na cizího `DeviceListKeeper`; pro meziúčtovou relaci `same_account = false` + `peer_signing_key` + `peer_account_fp`; `handshake_timeout_ms` (výchozí 30 s). Obvykle přes `ControlClient::openSession` (která předá `application` z `ConnectAccepted` / `IncomingSessionReceived`) |
| `takeOutput()` | **první volání vrátí přesně 32 B tokenu** (první binární zpráva WebSocketu nohy), další už proud (hranice nenesou význam) |
| `takeOutput(max_bytes)` | totéž po kusech nejvýš `max_bytes` (0 = bez meze); token jde vždy celý a sám. **Kdo vede nohu sám, volá s `kMaxLegMessageSize` (65 536)** – viz níže |
| `receive(bytes, now_ms)` | bajty z nohy; po konci relace se zahazují bez chyby |
| `tick(now_ms)`, `nextWakeMs()` | mez na ověření protějšku, běží od `create` (zahrnuje čekání na druhou nohu) |
| `transportClosed(reason)` | konec WebSocketu: `Peer`, `Network`, `ProtocolViolation`, `TokenInvalid` (kód 4001), `PairTimeout` (kód 4002); kód 1009 (víc než 4 KiB před spárováním, zpráva nad 64 KiB) je `Peer` |
| `send(bytes)` / `takeReceived()` | data aplikace; `send` až ve stavu `Open`, dělení do rámců po 65 519 B a výměnu klíče po 65 536 rámcích dělá relace |
| `close()` | řádný konec: zavírací rámec (kap. 5.5), pak už jen `takeOutput()` a zavřít transport |
| `takeEvents()` | `SessionOpened{peer_device_id}` – protějšek je ověřený člen seznamu; `SessionFailed{failure, transport_reason}` – obal se neotevřel (`handshake_failure` z katalogu); `SessionClosed{reason, clean}` – konec otevřené relace, `clean = false` je utnutí nebo chyba; `SessionDeviceListChanged{signed_device_list, version}` – protějšek doručil novější seznam |
| `state()`, `role()`, `peerDeviceId()`, `hasDeviceList()`, `deviceListPtr()`, `deviceList()`, `bytesSent()`, `bytesReceived()`, … | co relace ví (`deviceList()` vyžaduje `hasDeviceList() == true`; u meziúčtové relace bez vlastního seznamu může být `deviceListPtr() == nullptr`) |

**Zprávy nohy nejvýš 64 KiB.** Relay zavře nohu, která pošle zprávu WebSocketu delší než
64 KiB, kódem 1009 ([ap-protocol.md](../protocols/ap-protocol.md), kap. 7). Výstup relace
po velkém `send()` je delší (1 MiB dat = přes 1 MiB výstupu najednou). `SessionConnection`
dělí sama; **kdo vede `DeviceSession` vlastním WebSocketem** (relay v testech, jiný jazyk), musí
dělit také – nejsnáz `takeOutput(kMaxLegMessageSize)` v cyklu, dokud nevrátí prázdno (C API
`ap_session_take_output_limited`, Python `take_output(core.MAX_LEG_MESSAGE_SIZE)`). Stejně tak
do spárování noh smí odejít nejvýš 4 KiB: token a první zpráva handshaku se vejdou, data aplikace
jdou až po `SessionOpened`.

**Zařízení mimo seznam: `peer_unknown`, nebo `decrypt_failed`?** Záleží, co nesedí:

| Situace | Kdo co vidí |
|---|---|
| protějšek je ten, koho relay ohlásil, ale **není v seznamu zařízení** (ani po výměně seznamů v obalu) | strana, která ho ověřuje: `SessionFailed{peer_unknown}` a zavře bez odpovědi; odmítnuté zařízení vidí jen konec nohy (`closed`) |
| na noze odpovídá **jiné zařízení, než jaké relay ohlásil** (`target_device_id` / `from_device_id`), nebo nesedí `application` | `SessionFailed{decrypt_failed}` už u handshaku: obě `device_id` i `application` jsou v prologu ap obalu, takže se strany neshodnou na klíči dřív, než dojde na seznam |
| seznam protějšku neprojde pravidly přijetí (cizí účet, rozdvojení) | `list_rejected` / `list_fork` |

`decrypt_failed` u zařízení mimo seznam tedy neznamená chybu knihovny, ale že relay (nebo
útočník) spojil jiné dvojice, než ohlásil. Příchozí relaci od zařízení, které držený seznam
nezná, odmítne už `ControlClient` (`incoming_session` se proti seznamu kontroluje) – k noze
vůbec nedojde. Zařízení s rolí `client` přijímá jen relace aplikací, které mu dovolí aplikace
(`ControlClient::Config::client_role_applications`, ve fasádě `Device::Options`; výchozí žádné –
klient ve výchozím stavu nepřijímá nic, aplikace sama může povolit např. `chat` a fasáda k tomu přidá pomocníka přímé cesty
`direct`); ostatní odmítne samo (`incoming_session_refused` s důvodem `role_client`) bez ohledu na to,
co relay pustí.

Relace ověřuje vše sama (zákon 2): podpisy handshaku, verze protokolu, stav seznamu a členství
protějšku v seznamu, který drží **po** výměně. Token se po vyzvednutí i v destruktoru bezpečně nuluje (`crypto::secureZero`) a do logu se
nepíše. Seznam přijatý v relaci patří uložit a předat automatu řídicího spojení
(`acceptPeerDeviceList`).

### Příkazy a výsledky

`ServerCommand{id, awaits_result, body}`; `CommandResult{status, …pole}`. Stav `Unavailable`
(a tím chyba `unavailable` s `retry_after`) je dovolený u každého příkazu s výsledkem.

| Příkaz | Kdy | Relay udělá | Dovolené výsledky (pole) |
|---|---|---|---|
| `LookupDevice` | `hello` | najde účet, politiku realmu a rozpracovanou operaci zařízení | `Ok` (`account?`, `realm_policy?`, `pending?`) · `RealmUnknown` |
| `StoreDeviceList` | `hello` s novějším platným seznamem (který nepřidává žádné třetí neověřené `device_id` mimo držený seznam a toto spojení, a nepřekračuje `max_devices`) | uloží, drží-li stále seznam s `held_list_hash` | `Ok` · `StaleList` · `NotAllowed` |
| `SessionReady` | `hello` prošlo | zapíše spojení (předchozí téhož zařízení zavře `replaced`), přítomnost; při `list_changed` rozešle `device_list_update` | `Ok` |
| `StartRegistration` | `register` | meze, slot, e-mail | `Ok` (`id`, `registration_code`, `expires_at`) · `Throttled` (`retry_after`, `limit`) · `RealmFull` · `RealmLocked` · `RealmUnknown` · `EmailFailed` (`retry_after`) |
| `VerifyRegistrationCode` | `register_confirm` | ověří TOTP, obsadí slot | `Ok` (`user_id`, `email`, `expires_at`) · `BadCode` · `Expired` · `NotAllowed` · `Throttled` · `RealmFull` · `RealmLocked` |
| `CreateAccount` | `account_init` prošlo kontrolou seznamu | založí účet nebo ho resetuje | `Ok` (`account_reset`, `email`) · `Expired` · `NotAllowed` |
| `CancelRegistration` | `register_cancel` | smaže registraci | `Ok` |
| `StartDeviceAdd` | `device_add_request` na spojení verze 4 (se závazkem, bez podpisu dohodového klíče; `StartDeviceAdd::key_agreement_signature` je `std::optional` a chybí) | založí žádost | `Ok` (`id`, `expires_at`) · `Throttled` |
| `VerifyDeviceAddCode` | `device_add_confirm` | ověří TOTP účtu, rozešle `device_add_pending` počítačům | `Ok` (`user_id`, `user_public_key`, `email`) · `BadCode` · `Expired` · `NotAllowed` · `Throttled` · `PeerOffline` |
| `ApproveDeviceAdd` | `device_add_approve` prošlo kontrolami (ve verzi 4 až po doručení `device_add_signature` tomuto spojení) | atomicky rozhodne a uloží seznam, rozešle výsledek | `Ok` (`email`) · `Expired` · `AlreadyResolved` · `StaleList` · `NotAllowed` · `Invalid` |
| `RejectDeviceAdd` | `device_add_reject` | rozhodne, rozešle výsledek | `Ok` (`email`) · `Expired` · `AlreadyResolved` · `NotAllowed` |
| `DeviceAddAccountCmd{realm, user_id, pairing_id, sealed}` (verze 4) | `device_add_account` od zařízení, které žádost otevřelo a dostalo reveal; po výsledku `Ok` už ne (po jiném výsledku smí A účet poslat znovu) | ověří, že párování je svázané s tímto zařízením, a pošle novému zařízení `device_add_account_delivered{pairing_id, sealed}` (obsah `sealed` je pro relay neprůhledný) | `Ok` · `Expired` · `NotAllowed` · `PeerOffline` (nové zařízení nemá spojení) |
| `DeviceAddSignedCmd{realm, user_id, pairing_id, key_agreement_signature}` (verze 4) | `device_add_signed` od nového zařízení po doručení účtu; automat už ověřil ap-ka/2 pro `realm` spojení a `user_id` z `device_add_confirm` | uloží podpis k žádosti a pošle svázanému schvalujícímu zařízení `device_add_signature{pairing_id, key_agreement_signature}` | `Ok` · `Expired` · `NotAllowed` · `PeerOffline` (schvalující zařízení nemá spojení) |
| `OpenSession` | `connect` (cíl není volající sám a je buď v drženém seznamu účtu, nebo je `application` v `cross_account_applications`) | ověří roli, hranu kontaktu a přítomnost cíle, vydá tokeny, cíli pošle `incoming_session` | `Ok` (`id`, `session_token`, `leg_node`) · `NotAllowed` · `PeerOffline` |
| `InviteCreateCmd`, `InviteCancelCmd`, `InviteFetchCmd`, `InviteAcceptCmd`, `InviteDoneCmd`, `InviteRejectCmd`, `InviteStatusCmd`, `ContactRemoveCmd` | `invite_*`, `contact_remove` | správa pozvánek a kontaktových hran na relay; verze 3: `InviteDoneCmd::box` (box výsledku), `CommandResult::invite_box` u `invite_status` (jen `Done`; spojení nižší verze ho nedostane) | `Ok` · `InviteInvalid` · `InviteExpired` · `ContactLimit` · `NotAllowed` · `Throttled` |
| `GroupEdgesSyncCmd` | `group_edges_sync` | synchronizuje členské hrany skupiny (`group_id`, `member_user_ids`, `remove`) | `Ok` · `NotAllowed` · `Invalid` · `Throttled` |
| `RefreshPresence` | `ping` nebo odpověď na `ping` | obnoví přítomnost | bez výsledku |
| `CloseTransport` | automat spojení ukončil | zavře transport, uklidí | bez výsledku |

`email` ve výsledku slouží jen auditu (`email_hint`). `EmailFailed` dá zařízení `unavailable`
s `retry_after` (výchozí 60 s) a auditní událost `email_failed`; `Throttled` bez `limit` se
v auditu hlásí jako `totp` u kódů, jinak jako mez podle adresy.

### Log

`ControlClient` píše události kanálů `ap.secure`, `ap.identity` a `ap.service`.
`ControlServer` píše provozní události (`relay_handshake_rejected`, `hello_rejected`) a auditní
stopu spojení (`connect`, `disconnect`, `register`, `device_add`, `device_added`,
`device_list_stored`, `device_list_refused`, `account_created`, `account_reset`, `session_open`,
`email_failed`). Události, které nevznikají na spojení, píše relay sám kodérem
[`ap_events`](ap_events.md). `DeviceSession` píše `e2e_handshake_started`,
`e2e_handshake_completed` / `e2e_handshake_failed`, `device_list_state_exchanged`,
`device_list_accepted` / `device_list_rejected` a `e2e_closed`. Tajemství, kódy ani tokeny v logu
nejsou.

Čas záznamu určuje logger, který automat dostal (`config.logger`). C API a Python dávají
záznamům čas předaný voláním (`now_ms`), viz [ap_c.md](ap_c.md).

### Verze 2: párování se závazkem, schránka, push

Součást výchozí verze 4 (`Config::protocol_versions = {4}` u `ControlClient` i `ControlServer`;
`require_pairing_commitment = true`); vyjednanou verzi vrací `ControlClient::protocolVersion()`. Při
explicitním snížení pod verzi 2 vrací metody níže `Unsupported` a `ControlServer` odpoví na zprávu
verze 2 po spojení verze 1 `unknown_type`.
Podrobně: [`../ap/pairing.md`](../ap/pairing.md), [`../ap/mailbox.md`](../ap/mailbox.md).

| `ControlClient` | Výsledek (událost) | Chyby hned |
|---|---|---|
| `startDeviceAdd` (beze změny) – u verze 2 vylosuje `nonce_b` a pošle `commit`; od 10800 jen na spojení verze 4 | `DeviceAddCodeReady{pairing_code, pairing_qr}` | jako dřív; bez vyjednané verze 4 (spojení verze 1–3) `Unsupported` |
| `claimDeviceAdd(pairing_id, now_ms)` | `PairingSasReady{approver=true}` · `PairingCommitMismatch` · `OperationFailed` | `InvalidArgument` (stav, neznámá žádost, bez závazku, už otevřená, zamítnutá knihovnou), `Unsupported`, `Internal` (náhoda). `nonce_a` se pro `pairing_id` losuje jen jednou; opakování po chybě relay pošle totéž |
| `verifyPairingQr(pairing_id, qr, now_ms)` | – (výsledek je návratová hodnota; shoda žádost označí jako ověřenou, neshoda natrvalo zablokuje schválení) | `InvalidArgument`, `Format`, `Unsupported`, `VerificationFailed` |
| `confirmPairingSas(pairing_id, now_ms)` | – (log `pairing_sas_confirmed`) | `InvalidArgument` (neznámá žádost, bez závazku, před `PairingSasReady`, po neshodě QR, už rozhodnutá) |
| `confirmPairingCode` / `approveDeviceAdd` (beze změny) | – | navíc `InvalidArgument`, dokud není SAS (u žádosti se závazkem); `approveDeviceAdd` u žádosti se závazkem i bez ověřeného QR a bez `confirmPairingSas` |
| `registerPush(platform, token, now_ms)` / `unregisterPush(now_ms)` | `PushRegistered` / `PushUnregistered` | `InvalidArgument`, `Unsupported` |
| `putMailbox(target, box, expires_in, now_ms)` | `MailboxStored{item_id, target_device_id, expires_at}` | `InvalidArgument`, `Unsupported` |
| `fetchMailbox(max_items, now_ms)` | `MailboxFetched{items, more}` | `InvalidArgument`, `Unsupported` |
| `ackMailbox(item_ids, now_ms)` | `MailboxAcked{item_ids}` | `InvalidArgument`, `Unsupported` |

Další události: `PairingSasReady{pairing_id, pairing_sas, approver}` (B: `approver=false`),
`DeviceAddClaimedElsewhere{pairing_id, claimed_by_device_id}`, `MailboxAvailableReceived{pending_items}`;
`DeviceAddRequested` nese `commitment` a `pairing_sas`. Odmítnutí relay = `OperationFailed`
(operace `device_add_challenge`, `device_add_reveal`, `push_register`, `mailbox_put`, …).

`ControlServer` – nové příkazy (přidané na konec `CommandBody`): `DeviceAddChallengeCmd`,
`DeviceAddRevealCmd`, `PushRegisterCmd` (`token` je tajemství), `PushUnregisterCmd`,
`MailboxPutCmd` (`own_device`), `MailboxFetchCmd`, `MailboxAckCmd`; `StartDeviceAdd::commit`.
Nové stavy `CommandStatus::MailboxFull`, `GroupLimit`, `GroupMemberLimit`; pole výsledku
`mailbox_item_id`, `mailbox_items`, `mailbox_more`. Automat sám: ověří `nonce_b` proti závazku
žádosti z tohoto spojení, dovolí schválit žádost se závazkem jen po vlastním challenge a reveal,
pošle `device_add_challenged` jen jednou, nepošle spojení verze 1 nic z verze 2 (`notify` vrátí
chybu) a ořízne `mailbox_items` na velikost jedné zprávy.

<!-- doc-check
#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/control/control_server.h>
using namespace ithaca::ap::control;
ControlClient* client; ControlServer* server; Id16 pairing_id; uint64_t now_ms, now_s; ServerCommand command;
void show(const std::string& sas);
MailboxItemId store(const MailboxPutCmd& put);
-->
```cpp
// Zařízení (automat bez I/O): schvalující strana
client->claimDeviceAdd(pairing_id, now_ms);              // pak předat takeOutput() relay
for (const ClientEvent& event : client->takeEvents()) {
    if (const auto* sas = std::get_if<PairingSasReady>(&event)) show(sas->pairing_sas);
}
// Relay: vyřízení příkazu schránky
if (const auto* put = std::get_if<MailboxPutCmd>(&command.body)) {
    CommandResult result;
    result.mailbox_item_id = store(*put);
    result.expires_at = now_s + put->expires_in;
    server->complete(command.id, result, now_ms);
}
```

### Verze 4: přidání zařízení vázané na účet

Od `AP_API_VERSION` 10800 jde zařízení přidat **jen na spojení verze 4**
(`kControlProtocolVersionAccountBinding`). Verze 4 obsahuje vše z verzí 2 a 3 (závazek, QR, SAS,
pozvánky). Nové zařízení podepíše svůj dohodový klíč až **pro účet** (ap-ka/2), do kterého ho
schvalující zařízení přidává, a to až po ověření podpisu účtu uživatelským klíčem. Záznam zařízení
tak nejde přenést do seznamu cizího účtu. Průběh, kryptografie a pravidla:
[`../ap/pairing.md`, kap. 3a](../ap/pairing.md); zprávy: [`../protocols/ap-messages.md`, kap. 11](../protocols/ap-messages.md).

**Zapnutí:** výchozí `Config::protocol_versions` u `ControlClient` i `ControlServer` je `{4}`
(`kControlProtocolVersionAccountBinding`), takže verze 4 funguje bez další konfigurace;
`ControlClient::protocolVersion()` vrátí 4. Nižší verze lze vyjednat explicitně pro testy. Na
spojení nižší verze:

- `ControlClient::startDeviceAdd` vrátí `Unsupported` a nic nepošle;
- `ControlServer` odpoví na `device_add_request` chybou `version_incompatible` (audit `device_add`,
  krok `request`) a na zprávy verze 4 `unknown_type`;
- oznámení verze 4 a `device_add_pending` bez podpisu dohodového klíče spojení nižší verze nedostane
  (`offerNotification` vrátí `false`, `notify` chybu).

Aplikace volá **stejné metody jako ve verzi 2**; knihovna přidá kroky sama:

| `ControlClient` | Ve verzi 4 | Chyby hned |
|---|---|---|
| `startDeviceAdd(email, now_ms)` (nové zařízení B) | pošle `device_add_request` se závazkem, **bez** `key_agreement_signature` | `Unsupported` bez vyjednané verze 4 (spojení verze 1–3); ostatní jako dřív |
| `approveDeviceAdd(pairing_id, now_ms)` (schvalující A) | **první volání** podepíše účet uživatelským klíčem (ap-add-account/1), zapečetí ho pro dohodový klíč B a pošle `device_add_account`. Schválení (`device_add_approve` s novou verzí seznamu a obaleným klíčem) odešle automat **sám**, až přijde `device_add_signature` a podpis B platí pro účet tohoto zařízení. První volání tedy jen odešle účet; `DeviceAddDecided{approved = true}` přijde až po potvrzení schválení relayem, `DeviceAddDecided{approved = false}` po zamítnutí. Aplikace po podpisu nic dalšího nevolá | jako ve verzi 2; **druhé volání před příchodem podpisu** `InvalidArgument`; žádost bez závazku `InvalidArgument` |
| `confirmPairingCode()` (B) | beze změny; B přijme výsledek jen pro účet, pro který podepsalo | jako ve verzi 2 |

- Odmítne-li relay `device_add_account` (`OperationFailed`, operace `device_add_account`), jde
  `approveDeviceAdd` zavolat znovu (stejná `nonce_a`, nové zapečetění).
- Neplatný podpis B pro účet A: A žádost **samo zamítne** (`device_add_reject`, log
  `device_add_rejected` s důvodem `key_agreement_signature_invalid` a ERROR
  `device_add_signature_forged` – relay podpis měl ověřit, jde o podezření na podvrh), aplikace dostane
  `DeviceAddDecided{approved = false}` a od 11300 i `PairingSignatureInvalid{pairing_id}` (k bezpečnostnímu
  upozornění); do seznamu se nic nezapíše.
- Stav čekání na podpis drží automat jen v paměti spojení, stejně jako ve verzi 2. Podpis relay
  předá jen spojení, které účet poslalo; po ztrátě spojení A podpis nedostane, žádost na relay
  vyprší (B dostane `DeviceAddEnded` s `expired`) a přidání se začíná znovu.
- Nepodaří-li se po příchodu podpisu podepsat nebo odeslat schválení: `OperationFailed` (operace
  `device_add_approve`, kód `invalid`); `approveDeviceAdd` jde zavolat znovu.

**Nové zařízení B** podepíše dohodový klíč jen z obsahu `device_add_account_delivered`, který se
otevře jeho klíči, nese `realm` konfigurace B a `nonce_a` této žádosti a jehož `user_sig` ověří
uživatelský klíč, ze kterého B počítalo SAS/QR. Jinak, nebo když výsledek přidání nepatří účtu,
pro který B podepsalo, skončí přidání událostí `DeviceAddEnded{end = Discarded, discard_reason}`
(a logem `device_add_discarded`):

| `discard_reason` | Kdy |
|---|---|
| `account_invalid` | obsah od A nejde otevřít, nemá správný tvar, `realm` není realm B, `nonce_a` nesedí, nebo `user_sig` neplatí |
| `account_mismatch` | výsledek přidání (`device_add_result` nebo schválený výsledek v `hello`) přišel pro párování, ve kterém B nepodepsalo, nebo se seznamem jiného účtu (`user_id`, `realm`) |
| `signed_failed` | podpis nešel vytvořit nebo odeslat, nebo relay `device_add_signed` odpověděl chybou (jakoukoli – podpis jde poslat jen jednou; `ControlServer` ani klient ho neopakují) |

Ostatní hodnoty `discard_reason` (verze 2: `not_confirmed`, `list_rejected`, `user_key_mismatch`,
`unwrap_failed`, `commitment_lost`, `reveal_failed`, `sas_failed`) platí beze změny. Po zahození se přidání nedá dokončit; začíná se novou žádostí
(`startDeviceAdd`, nový kód).

**`ControlServer`** (relay) – nové zprávy a příkazy (přidané na konec `CommandBody`):

| Zpráva od zařízení | Automat ověří | Příkaz pro relay | Relay pak pošle |
|---|---|---|---|
| `device_add_account{pairing_id, sealed}` (A) | zařízení je registrované, žádost otevřelo (`device_add_challenge`), dostalo reveal a účet ještě neposlalo; jinak `not_allowed` | `DeviceAddAccountCmd{realm, user_id, pairing_id, sealed}` | B: `device_add_account_delivered{pairing_id, sealed}` |
| `device_add_signed{pairing_id, key_agreement_signature}` (B) | žádost tohoto spojení (jinak `expired`), čeká na schválení, reveal a účet doručeny, podpis od tohoto spojení ještě není rozpracovaný (jinak `not_allowed`); podpis je ap-ka/2 pro `realm` spojení a `user_id` z `device_add_confirm` (jinak `invalid`, další pokus `not_allowed`) | `DeviceAddSignedCmd{realm, user_id, pairing_id, key_agreement_signature}` | svázanému A: `device_add_signature{pairing_id, key_agreement_signature}` |

Výsledky obou příkazů: `Ok` · `Expired` · `NotAllowed` · `PeerOffline` · `Unavailable`. Relay nic
neukládá ani neověřuje, jen předá obsah druhému zařízení a vrátí výsledek; ověření dělá automat
(`ControlServer` před příkazem, `ControlClient` u příjemce). Co výsledek znamená pro opakování:

| Výsledek | `DeviceAddAccountCmd` | `DeviceAddSignedCmd` |
|---|---|---|
| `Ok` | účet předán; další `device_add_account` téže žádosti `not_allowed` | podpis předán |
| `Expired` | žádost zanikla | žádost zanikla |
| `NotAllowed`, `PeerOffline`, `Unavailable` | A smí účet poslat znovu (`approveDeviceAdd`) | podpis se znovu nepřijme (jeden pokus, další `device_add_signed` = `not_allowed`), stejně jako knihovna klienta, která po každé chybě přidání zahodí (`signed_failed`) |

Relay musí oba příkazy obsloužit; bez nich se přidání zařízení nedokončí. Automat dál hlídá: `device_add_approve`
přijme až po doručení `device_add_signature` tomuto spojení (jinak `not_allowed`),
`device_add_account_delivered` předá B jen jednou a po reveal, `device_add_signature` předá jen
spojení, které účet poslalo (jinak `notify` vrátí chybu). Audit `device_add` má nové kroky
`account` a `signed`. Relay, který zná jen verze 1–3, zařízení nepřidá a musí se aktualizovat
spolu s knihovnou.

<!-- doc-check
#include <ithaca/ap/control/control_server.h>
using namespace ithaca::ap::control;
ControlServer* server; ServerCommand command; uint64_t now_ms;
bool forwardToNewDevice(const DeviceAddAccountCmd& account);
bool forwardToApprover(const DeviceAddSignedCmd& signed_key);
-->
```cpp
// Relay: příkazy verze 4. Oznámení jde druhému zařízení přes jeho ControlServer
// (offerNotification s DeviceAddAccountDelivered / DeviceAddSignature).
CommandResult result;                                     // status Ok
if (const auto* account = std::get_if<DeviceAddAccountCmd>(&command.body)) {
    // jen předat; Expired / NotAllowed vrací relay podle vlastního stavu žádosti
    if (!forwardToNewDevice(*account)) result.status = CommandStatus::PeerOffline;
    server->complete(command.id, result, now_ms);
} else if (const auto* signed_key = std::get_if<DeviceAddSignedCmd>(&command.body)) {
    if (!forwardToApprover(*signed_key)) result.status = CommandStatus::PeerOffline;
    server->complete(command.id, result, now_ms);
}
```

## Příklad

Překládá a spouští se jako test `test_ap_control_example`
(`tests/ap/control/example_ap_control.cpp`).

<!-- doc-check
#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/control/control_server.h>
using namespace ithaca;
using namespace ithaca::ap::control;
ControlServer* connection; ControlClient* device; uint64_t now_ms;
-->
```cpp
// Relay: jen stav sdílený mezi spojeními.
CommandResult answer(const CommandBody& command, uint64_t now_seconds) {
    CommandResult result;                          // status Ok
    if (std::holds_alternative<StartRegistration>(command)) {
        result.id = Id16{0x11, 0x22};              // registration_id losuje relay
        result.registration_code = "7319";
        result.expires_at = now_seconds + 1800;
    }
    return result;
}

// Jedno kolo: bajty oběma směry a odpovědi na příkazy.
connection->receive(device->takeOutput(), now_ms);
for (const ServerCommand& command : connection->takeCommands()) {
    if (command.awaits_result) connection->complete(command.id, answer(command.body, now_ms / 1000), now_ms);
}
device->receive(connection->takeOutput(), now_ms);

// Po `hello`:
device->startRegistration("tomas@firma.cz", now_ms);
// … další kola; pak device->takeEvents() obsahuje RegistrationCreated s kódem "7319".
```

## Testy

| Test | Co ověřuje |
|---|---|
| `test_ap_control_messages` | kodek proti `messages.json` bajt po bajtu oběma směry (12 požadavků, 11 výsledků, 12 oznámení, 3 chyby); přísnost: klíč navíc, chybějící pole, meze, nekanonický tvar |
| `test_ap_control_flows` | `ControlClient` proti `ControlServer` v paměti s malým úložištěm; **11 toků** z `control-flows.json`: bajty každé zprávy a posloupnost logu zařízení i relay (registrace, reset, vypršení, zrušení, mez, přidání schválené / odmítnuté / vypršelé, dva počítače a `stale_list`, spojení, `pending` po výpadku) |
| `test_ap_control_server` | automat relay proti „surovému“ zařízení: tabulka oprávnění, `account_init` bez kódu, `connect` na sebe a mimo seznam, výsledek, který k příkazu nepatří, fronta požadavků, časové meze (i nastavená mez handshaku), `bye`, `offerNotification`, konec transportu `protocol_error` |
| `test_ap_control_client` | automat zařízení proti nepoctivému relay: podvržený dohodový klíč, cizí seznam, obalený klíč, který není klíčem účtu (`unwrap_failed`, `user_key_mismatch`), odpověď bez požadavku, neznámé oznámení, keepalive |
| `test_ap_control_device_session` | dvě relace proti sobě přes „hloupou rouru“: token jako první zpráva, 1 MiB oběma směry, roura vidí jen šifru, výměna klíče, řádné zavření × utnutí; zařízení mimo seznam, cizí účet, odvolané zařízení (nedostane nový seznam), novější seznam v obalu, rozdvojení, změněný a přehraný bajt, špatný token, kódy 4001 / 4002, časová mez; založení z `ControlClient` |
| `test_ap_control_example` | příklad z této stránky |

Vektory toků generuje nezávislá implementace v Pythonu (`tools/ap/ap_flows.py`, součást
`tools/ap/generate.py`); každou zprávu toku generátor ověří proti CDDL.

## Hooky

Žádné. Automaty nemají zpětná volání; výstupy se vyzvedávají (`takeOutput`, `takeEvents`,
`takeCommands`).

## Co zatím chybí

- **Časová mez jednotlivého požadavku** na straně zařízení: nedorazí-li odpověď, spojení ukončí
  až keepalive (60 s).
- **Ztracená odpověď na `account_init`** při výpadku spojení: zařízení po novém `hello` dostane
  stav `registered` se seznamem, ale obalený uživatelský klíč si musí vrstva nad automatem
  podržet sama od okamžiku odeslání (ukládání patří L6).
- Pole `device_list` drží zprávy jako bajty obalu; kodek ověřuje tvar obalu, obsah seznamu
  ověřují pravidla přijetí v automatu.
- Přítomnost podle aplikací (schránka a push jsou ve verzi 2, viz výše).
- Skutečná síť (WebSocket přes TLS) a obnova spojení – vrstva L1. `DeviceSession` dává bajty
  datové nohy, soket neotvírá.
- SSH nad relací (L3): relace přenáší neprůhledný proud bajtů.
- Polouzavření relace: zavírací rámec končí oba směry najednou, data jdoucí naproti se zahodí.
