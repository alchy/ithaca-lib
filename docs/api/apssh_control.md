# `ithaca::apssh_control` – řídicí spojení, vrstva L5 (komponenta `apssh_control`)

Cíl CMake `ithaca::apssh_control` (statická knihovna). Staví se jen s volbou
`ITHACA_LIB_WITH_APSSH=ON` (výchozí `OFF`). Je to vrstva L5 protokolu apssh
([apssh/design.md](../apssh/design.md), kap. A7). Závazný formát:
[protocols/apssh-messages.cddl](../protocols/apssh-messages.cddl) a
[protocols/apssh-messages.md](../protocols/apssh-messages.md).

## Účel

**Řídicí spojení** je rozhovor zařízení s `apssh-relay`: `hello`, registrace, přidání zařízení,
žádost o spojení a oznámení. Komponenta je bez I/O (žádné sokety, vlákna ani hodiny – čas se
předává, náhoda jde portem `RandomSource`) a dává:

- **typované zprávy** celého katalogu s **přísným kodekem** (`messages.h`): neznámý nebo
  opakovaný klíč, nekanonické CBOR nebo hodnota mimo schéma je chyba,
- **`ControlClient`** – automat zařízení nad `secure::RelayChannelClient`: operace aplikace
  dovnitř, typované události ven,
- **`ControlServer`** – automat jednoho spojení na straně relay nad `secure::RelayChannelServer`:
  vydává **typované příkazy** a přijímá **typované výsledky**.

### Dělení práce knihovna × relay

| Drží knihovna (vše, co je vidět na jednom spojení) | Drží relay (jen stav sdílený mezi spojeními) |
|---|---|
| obal relay, rámce, kodek zpráv | účty, uživatelské klíče, seznamy zařízení |
| stav zařízení (před `hello` · `unregistered` · `registered`) a která zpráva je kdy dovolená | rozpracované registrace a žádosti o přidání, jejich platnost |
| kontroly zpráv: shoda s `hello`, podpis dohodového klíče, pravidla přijetí seznamu, seznam verze 1 u `account_init`, cíl `connect` v seznamu | TOTP, e-maily, meze a blokace |
| párování odpovědí, fronta požadavků, `ping`, časové meze, důvody `bye` | přítomnost, doručení oznámení jiným spojením, tokeny datové nohy |
| tvary výsledků, kódy chyb, auditní záznamy spojení | události mimo spojení (stránka z e-mailu, vypršení, správa) |

**Žádná operace neskončí bez výsledku kroku brány.** Požadavek, který potřebuje rozhodnutí relay,
se změní v příkaz s `awaits_result = true`; dokud relay nezavolá `complete(id, výsledek)`,
zařízení odpověď nedostane a další požadavky čekají ve frontě (jen `ping` se vyřizuje hned).
`account_init` neprojde bez potvrzeného kódu z telefonu na tomto spojení (nebo bez `pending`
ve stavu `waiting_account_init` od relay). Výsledek, který k příkazu nepatří, `complete` odmítne.

## Závislosti

- Komponenty `core`, [`crypto`](crypto.md), `log`, [`apssh_codec`](apssh_codec.md),
  [`apssh_events`](apssh_events.md), [`apssh_secure`](apssh_secure.md),
  [`apssh_identity`](apssh_identity.md) – jen směrem dolů.
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::apssh_control)`,
  vkládání `#include <ithaca/apssh/control/control_client.h>`.
- Z jiných jazyků: ploché C API [`apssh_c`](apssh_c.md) a balíček Pythonu
  [`apssh`](apssh_python.md).

## Vlákna a real-time

- Jedna instance automatu patří **jednomu vláknu**; různé instance smějí běžet na různých vláknech.
- **Nic není `RT-SAFE`** kromě funkcí `…Name()`. Podpis čipem a ověření seznamu smějí trvat –
  nevolat z GUI vlákna.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/apssh/control/common.h` | `CloseReason`, `closeReasonName`, `ControlTiming` (ping 25 s, mrtvé spojení 60 s, neregistrované nejvýš 35 min), `WireMessage` |
| `ithaca/apssh/control/messages.h` | typy všech zpráv (`Hello`, `Register`, `DeviceAddPending`, `Connect`, …), `DeviceInfo`, `Pending`, `ProtocolError`, kodéry a dekodéry požadavků, výsledků, chyb a oznámení, jména výčtů |
| `ithaca/apssh/control/control_client.h` | `ControlClient`, `ClientAccount`, události `ClientEvent` |
| `ithaca/apssh/control/control_server.h` | `ControlServer`, příkazy `ServerCommand`, `CommandStatus`, `CommandResult`, `ServerAccount` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

### `ControlClient` (zařízení)

| Volání | Význam |
|---|---|
| `create(config, now_ms)` | klíč služby, klíče zařízení, realm, `device_info`, případně účet z disku (`ClientAccount`) |
| `receive` / `takeOutput` | bajty ze sítě a do sítě |
| `tick(now_ms)`, `nextWakeMs()` | `ping` každých 25 s, 60 s bez zprávy = konec; mez handshaku 30 s |
| `transportClosed(reason)`, `close()` | konec transportu; `close()` pošle `bye` |
| `startRegistration`, `confirmRegistration`, `cancelRegistration` | registrace (R1); po správném kódu automat sám vyrobí uživatelský klíč, první seznam a obalí klíč pro toto zařízení |
| `startDeviceAdd`, `confirmDeviceAdd`, `confirmPairingCode`, `discardDeviceAdd` | nové zařízení (R2); výsledek přijme až po potvrzení párovacího kódu |
| `approveDeviceAdd`, `rejectDeviceAdd` | počítač účtu rozhoduje o žádosti; podpis nové verze seznamu a obalení klíče dělá automat |
| `connect(target, application)` | žádost o spojení; cíl musí být v drženém seznamu a nesmí to být toto zařízení |
| `sendHello` | nové `hello` na stejném spojení (po dokončeném přidání) |
| `takeEvents()` | co se stalo a co má vrstva nad automatem uložit |

Události: `HelloCompleted`, `OperationFailed` (chyba protokolu s kódem a `retry_after`),
`RegistrationCreated`, `RegistrationEmailConfirmed`, `RegistrationExpired`,
`RegistrationCancelled`, `RegistrationCompleted`, `DeviceAddCreated`, `DeviceAddCodeReady`,
`DeviceAddCompleted`, `DeviceAddEnded`, `DeviceAddRequested`, `DeviceAddDecided`,
`DeviceAddResolvedElsewhere`, `DeviceListChanged`, `DevicesStatusReceived`, `ConnectAccepted`,
`IncomingSessionReceived`, `ConnectionClosed`.

Relay je nedůvěryhodný (zákon 2), proto automat zařízení sám: ověřuje podpis dohodového klíče
nového zařízení, počítá párovací kód, seznam přijímá jen podle pravidel přijetí se známým
uživatelským klíčem a uživatelský klíč přijme jen tehdy, když jeho veřejná část sedí s klíčem,
ze kterého počítal potvrzený párovací kód. Automat nic neukládá – co zapsat na disk, nese událost.

### `ControlServer` (relay)

| Volání | Význam |
|---|---|
| `create(config, now_ms)` | soukromý klíč služby, `node`, `client_address` (do logu) |
| `receive` / `takeOutput` | bajty ze sítě a do sítě |
| `takeCommands()` | příkazy pro relay |
| `complete(id, result, now_ms)` | výsledek příkazu s `awaits_result` |
| `notify(notification)` | oznámení zařízení (od jiného spojení nebo ze stránky); jen po `hello` a jen to, co stavu zařízení patří |
| `close(reason)` | `bye` s důvodem `shutdown` · `replaced` · `revoked` a konec |
| `tick`, `nextWakeMs`, `transportClosed` | časové meze (handshake 30 s, 60 s bez zprávy, neregistrované 35 min) |
| `deviceState()`, `deviceId()`, `userId()`, `realm()`, `deviceInfo()`, … | co automat o spojení ví |

### Příkazy a výsledky

`ServerCommand{id, awaits_result, body}`; `CommandResult{status, …pole}`. Stav `Unavailable`
(a tím chyba `unavailable` s `retry_after`) je dovolený u každého příkazu s výsledkem.

| Příkaz | Kdy | Relay udělá | Dovolené výsledky (pole) |
|---|---|---|---|
| `LookupDevice` | `hello` | najde účet a rozpracovanou operaci zařízení | `Ok` (`account?`, `pending?`) · `RealmUnknown` |
| `StoreDeviceList` | `hello` s novějším platným seznamem | uloží, drží-li stále seznam s `held_list_hash` | `Ok` · `StaleList` |
| `SessionReady` | `hello` prošlo | zapíše spojení (předchozí téhož zařízení zavře `replaced`), přítomnost; při `list_changed` rozešle `device_list_update` | `Ok` |
| `StartRegistration` | `register` | meze, slot, e-mail | `Ok` (`id`, `registration_code`, `expires_at`) · `Throttled` (`retry_after`, `limit`) · `RealmFull` · `RealmLocked` · `RealmUnknown` · `EmailFailed` (`retry_after`) |
| `VerifyRegistrationCode` | `register_confirm` | ověří TOTP, obsadí slot | `Ok` (`user_id`, `email`, `expires_at`) · `BadCode` · `Expired` · `NotAllowed` · `Throttled` · `RealmFull` · `RealmLocked` |
| `CreateAccount` | `account_init` prošlo kontrolou seznamu | založí účet nebo ho resetuje | `Ok` (`account_reset`, `email`) · `Expired` · `NotAllowed` |
| `CancelRegistration` | `register_cancel` | smaže registraci | `Ok` |
| `StartDeviceAdd` | `device_add_request` (podpis ověřen) | založí žádost | `Ok` (`id`, `expires_at`) · `Throttled` |
| `VerifyDeviceAddCode` | `device_add_confirm` | ověří TOTP účtu, rozešle `device_add_pending` počítačům | `Ok` (`user_id`, `user_public_key`, `email`) · `BadCode` · `Expired` · `NotAllowed` · `Throttled` · `PeerOffline` |
| `ApproveDeviceAdd` | `device_add_approve` prošlo kontrolami | atomicky rozhodne a uloží seznam, rozešle výsledek | `Ok` (`email`) · `Expired` · `AlreadyResolved` · `StaleList` · `NotAllowed` · `Invalid` |
| `RejectDeviceAdd` | `device_add_reject` | rozhodne, rozešle výsledek | `Ok` (`email`) · `Expired` · `AlreadyResolved` · `NotAllowed` |
| `OpenSession` | `connect` (cíl je v seznamu a není to volající) | ověří roli a přítomnost cíle, vydá tokeny, cíli pošle `incoming_session` | `Ok` (`id`, `session_token`, `leg_node`) · `NotAllowed` · `PeerOffline` |
| `RefreshPresence` | `ping` nebo odpověď na `ping` | obnoví přítomnost | bez výsledku |
| `CloseTransport` | automat spojení ukončil | zavře transport, uklidí | bez výsledku |

`email` ve výsledku slouží jen auditu (`email_hint`). `EmailFailed` dá zařízení `unavailable`
s `retry_after` (výchozí 60 s) a auditní událost `email_failed`; `Throttled` bez `limit` se
v auditu hlásí jako `totp` u kódů, jinak jako mez podle adresy.

### Log

`ControlClient` píše události kanálů `apssh.secure`, `apssh.identity` a `apssh.service`.
`ControlServer` píše provozní události (`relay_handshake_rejected`, `hello_rejected`) a auditní
stopu spojení (`connect`, `disconnect`, `register`, `device_add`, `device_added`,
`device_list_stored`, `device_list_refused`, `account_created`, `account_reset`, `session_open`,
`email_failed`). Události, které nevznikají na spojení, píše relay sám kodérem
[`apssh_events`](apssh_events.md). Tajemství, kódy ani tokeny v logu nejsou.

## Příklad

Překládá a spouští se jako test `test_apssh_control_example`
(`tests/apssh/control/example_apssh_control.cpp`).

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
| `test_apssh_control_messages` | kodek proti `messages.json` bajt po bajtu oběma směry (12 požadavků, 11 výsledků, 12 oznámení, 3 chyby); přísnost: klíč navíc, chybějící pole, meze, nekanonický tvar |
| `test_apssh_control_flows` | `ControlClient` proti `ControlServer` v paměti s malým úložištěm; **11 toků** z `control-flows.json`: bajty každé zprávy a posloupnost logu zařízení i relay (registrace, reset, vypršení, zrušení, mez, přidání schválené / odmítnuté / vypršelé, dva počítače a `stale_list`, spojení, `pending` po výpadku) |
| `test_apssh_control_server` | automat relay proti „surovému“ zařízení: tabulka oprávnění, `account_init` bez kódu, `connect` na sebe a mimo seznam, výsledek, který k příkazu nepatří, fronta požadavků, časové meze, `bye` |
| `test_apssh_control_client` | automat zařízení proti nepoctivému relay: podvržený dohodový klíč, cizí seznam, odpověď bez požadavku, neznámé oznámení, keepalive |
| `test_apssh_control_example` | příklad z této stránky |

Vektory toků generuje nezávislá implementace v Pythonu (`tools/apssh/apssh_flows.py`, součást
`tools/apssh/generate.py`); každou zprávu toku generátor ověří proti CDDL.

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
- Schránka zpráv, přítomnost podle aplikací, pozvánky a kontakty (řezy R5–R8).
- Skutečná síť (WebSocket přes TLS) a obnova spojení – vrstva L1; datová noha a apssh obal mezi
  zařízeními po `connect` – `apssh_secure::DeviceChannel`, zatím bez napojení na L5.
