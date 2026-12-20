# Offline schránka a push (verze 2 řídicích zpráv)

Stav: **hotové v knihovně** (ap_control, ap_connection, ap_device, C API 1.1.0, Python).
Relay (`ap-relay`) musí doplnit úložiště front, push a meze – kap. 7. Zprávy:
[`../protocols/ap-messages.md`](../protocols/ap-messages.md), kap. 9.2.

## 1. Co to řeší

Relace mezi zařízeními (`connectTo`) potřebuje, aby byl cíl **online** (má řídicí spojení).
Když není, relay vrátí `peer_offline`. Schránka dovolí nechat cíli krátkou **zapečetěnou zprávu**
(„box“), kterou si cíl vyzvedne, až se připojí. Push (FCM / APNs) cíl, který spí (telefon),
probudí, aby se připojil.

```
 odesílatel A                     relay                          cíl B (offline)
 connectTo(B) ── peer_offline ◄──
 box = zapečetit pro B
 putMailbox(B, box, 3600) ───────► uloží do fronty B ──► push (FCM/APNs) ──► B se probudí
 ◄── MailboxStored{item_id}                                                 B se připojí
                                   mailbox_available{pending_items} ──────► MailboxAvailable
                                   ◄────────────────────────────── fetchMailbox(64)
                                   ──── MailboxFetched{items, more} ─────►  zpracuje boxy
                                   ◄────────────────────────────── ackMailbox(item_ids)
                                   smaže potvrzené ──── MailboxAcked ───►
```

Zásady:

- **Box je pro relay neprůhledný.** Knihovna ho nijak nečte ani nešifruje – odesílatel ho
  zapečetí pro cílové zařízení předem (např. `sealToDevice` z `ithaca::crypto`, až bude
  v knihovně; do té doby vlastní AEAD nad dohodovým klíčem cíle). Relay vidí jen velikost a čas.
- `from_device_id` v přijaté položce je **tvrzení relay**. Původ ověřuje až obsah boxu (podpis
  nebo AEAD s klíčem odesílatele).
- **Doručení aspoň jednou:** položka zůstává ve frontě, dokud ji cíl nepotvrdí (`ackMailbox`)
  nebo nevyprší. Po pádu před `ack` přijde znovu – zpracování musí snést opakování (podle
  `item_id`).
- **Meze (S11):** na cílové zařízení nejvýš **512 položek** a **4 MiB** (součet boxů), od jednoho
  odesílajícího zařízení nejvýš **128 položek**; box 1 … 32 768 B; `expires_in` 1 … 604 800 s
  (7 dní); jeden `mailbox_fetch` nejvýš 64 položek a jedna zpráva (65 519 B) – relay vrátí méně a
  `more = true`; jeden `mailbox_ack` nejvýš 64 id. Plná schránka = chyba `mailbox_full`.
- Schránka je jen mezi zařízeními, která spolu smí mluvit (vlastní zařízení účtu a kontakty);
  jinak `not_allowed`. Hlídá relay.
- **Push token je tajemství** – knihovna ho nikdy nezapisuje do logu, posílá ho jen relay.

## 2. Zapnutí

Stejně jako párování se závazkem: `protocol_versions = {1, 2}` na zařízení i relay
([`pairing.md`](pairing.md), kap. 2). Bez vyjednané verze 2 vrací metody chybu `Unsupported`.
Zařízení musí být **registrované** (jinak `InvalidArgument`).

## 3. API fasády `Device`

| Metoda (C++ / Python) | Parametry | Výsledek (událost) | Chyby hned při volání |
|---|---|---|---|
| `registerPush(platform, token)` / `register_push(platform, token)` | `PushPlatform::Fcm` · `Apns` / `"fcm"` · `"apns"`; token 1 … 4096 tisknutelných ASCII znaků bez mezer | `push_registered {platform}` | `Io`, `InvalidArgument`, `Unsupported` |
| `unregisterPush()` / `unregister_push()` | – | `push_unregistered {}` | jako výše |
| `putMailbox(target, box, expires_in)` / `mailbox_put(target_device_id, box, expires_in=604800)` | cíl 32 B (ne toto zařízení), box 1 … 32 768 B, `expires_in` 1 … 604 800 s | `mailbox_stored {item_id, target_device_id, expires_at}` | jako výše |
| `fetchMailbox(max_items)` / `mailbox_fetch(max_items=64)` | 1 … 64 | `mailbox_fetched {items, more}` | jako výše |
| `ackMailbox(item_ids)` / `mailbox_ack(item_ids)` | 1 … 64 různých 16B id | `mailbox_acked {item_ids}` | jako výše |
| – | – | `mailbox_available {pending_items}` – relay hlásí čekající položky (po připojení i za běhu) | – |

Položka `items[i]`: `item_id` (16 B), `from_device_id` (32 B, neověřené), `box` (bajty),
`stored_at`, `expires_at` (sekundy od epochy). Položky jdou od nejstarší.

Odmítnutí relay přijde jako `operation_failed` s `operation` = `"mailbox_put"` · `"mailbox_fetch"` ·
`"mailbox_ack"` · `"push_register"` · `"push_unregister"` a `error` = `mailbox_full` ·
`not_allowed` · `throttled` (+ `retry_after`) · `unavailable` (+ `retry_after`) · `invalid` · `expired`.

### Typovaný `peer_offline` z `connectTo`

- C++: `connectTo(device_id, application, timeout_ms, ConnectFailure& failure)` – `failure`
  je vždy vyplněné: `None` (úspěch), `NotConnected`, `Invalid`, `InProgress`, **`PeerOffline`**,
  `NotAllowed`, `Throttled`, `Unavailable`, `Timeout`, `Other`; `connectFailureName()` → `"peer_offline"`.
  Původní `connectTo` bez `failure` se nemění (cíl offline = `ErrorCode::NotFound`).
- Python: `dev.connect_to(...)` při offline cíli vyhodí **`ap.PeerOfflineError`** (podtřída
  `ap.NotFoundError`); každá chyba `connect_to` nese `err.failure` (`"peer_offline"`, `"timeout"`, …).
- C API: `ap_device_connect_to_failure(..., int32_t* out_failure)`, `ap_connect_failure_name(code)`.

### Příklad C++

```cpp
#include <ithaca/ap/device/device.h>
using namespace ithaca::ap;

// Odesílatel: cíl je offline -> nechat zapečetěnou zprávu ve schránce.
device::ConnectFailure failure = device::ConnectFailure::None;
auto session = me.connectTo(peer_device_id, "notes", 30000, failure);
if (!session.ok() && failure == device::ConnectFailure::PeerOffline) {
    std::vector<uint8_t> box = seal_for_peer(peer_device_id, message);   // šifruje aplikace
    if (Status put = me.putMailbox(peer_device_id, box, 3600); !put.ok()) {
        // Io = bez spojení s relay, InvalidArgument = box mimo meze, Unsupported = relay bez verze 2
    }
}

// Cíl: registrace push (token z FCM/APNs SDK) a vyzvedávání.
me.registerPush(control::PushPlatform::Fcm, fcm_token);
for (const device::Event& event : me.waitEvents(1000)) {
    if (std::holds_alternative<device::MailboxAvailable>(event)) {
        me.fetchMailbox(64);
    } else if (const auto* fetched = std::get_if<device::MailboxFetched>(&event)) {
        std::vector<control::MailboxItemId> done;
        for (const control::MailboxItem& item : fetched->items) {
            if (open_and_handle(item.from_device_id, item.box)) done.push_back(item.item_id);   // ověřit původ!
        }
        if (!done.empty()) me.ackMailbox(done);
        if (fetched->more) me.fetchMailbox(64);          // relay má další položky
    } else if (const auto* failed = std::get_if<device::OperationFailed>(&event)) {
        if (failed->operation == "mailbox_put" && failed->error == "mailbox_full") { /* zkusit později */ }
    }
}
```

### Příklad Python

```python
from ithaca import ap

with ap.Device("/cesta/k/profilu", protocol_versions=[1, 2]) as dev:
    dev.set_setting("relay", "relay.example.org")
    dev.connect()
    dev.wait_connected(20000)

    # Odesílatel
    try:
        session = dev.connect_to(peer_device_id, "notes", 30000)
    except ap.PeerOfflineError:
        dev.mailbox_put(peer_device_id, seal_for_peer(peer_device_id, message), expires_in=3600)

    # Cíl
    dev.register_push("fcm", fcm_token)          # token je tajemství - nelogovat
    while True:
        for event in dev.wait_events(timeout_ms=1000):
            if event.event == "mailbox_available":
                dev.mailbox_fetch(64)
            elif event.event == "mailbox_fetched":
                done = []
                for item in event["items"]:      # POZOR: event.items je metoda dict, pole čtěte event["items"]
                    if open_and_handle(item.from_device_id, item.box):
                        done.append(item.item_id)
                if done:
                    dev.mailbox_ack(done)
                if event.more:
                    dev.mailbox_fetch(64)
            elif event.event == "mailbox_stored":
                print("uloženo, vyprší", event.expires_at)
            elif event.event == "operation_failed" and event.operation.startswith(("mailbox_", "push_")):
                print("relay odmítl:", event.operation, event.error)
```

## 4. Nižší vrstvy

- **`ControlClient`:** `registerPush(platform, token, now_ms)`, `unregisterPush(now_ms)`,
  `putMailbox(target, box, expires_in, now_ms)`, `fetchMailbox(max_items, now_ms)`,
  `ackMailbox(item_ids, now_ms)`; události `PushRegistered`, `PushUnregistered`, `MailboxStored`,
  `MailboxFetched`, `MailboxAcked`, `MailboxAvailableReceived`. `Connection` totéž bez `now_ms`.
- **`ControlServer` (relay):** příkazy `PushRegisterCmd{realm, user_id, device_id, platform, token}`,
  `PushUnregisterCmd`, `MailboxPutCmd{realm, user_id, from_device_id, target_device_id, own_device,
  box, expires_in}` (`own_device` = cíl je v seznamu účtu; jinak musí relay ověřit kontakt),
  `MailboxFetchCmd{…, max_items}`, `MailboxAckCmd{…, item_ids}`. Výsledek: `CommandStatus::Ok`
  s `mailbox_item_id` + `expires_at` (put) nebo `mailbox_items` + `mailbox_more` (fetch);
  odmítnutí `MailboxFull`, `NotAllowed`, `Throttled`, … Automat sám ořízne `mailbox_items` tak,
  aby se vešly do jedné zprávy (a nastaví `more`). Oznámení `MailboxAvailable` posílá relay přes `notify`.
- **C API:** `ap_{client,connection,device}_{register_push,unregister_push,mailbox_put,mailbox_fetch,mailbox_ack}`
  (`item_ids` = zřetězená 16B id); výsledky příkazů relay v JSON `{"item_id", "expires_at"}` /
  `{"items": [...], "more"}`.
- **Python `ithaca.ap.server`:** příkazy `push_register` … `mailbox_ack`, stavy `mailbox_full`,
  `group_limit`, `group_member_limit`, pole výsledku `item_id`, `items`, `more`:

```python
import ithaca.ap.server as server
for command in conn.take_commands():
    if command.command == "mailbox_put":
        item_id = store(command.target_device_id, command.from_device_id, command.box, command.expires_in)
        conn.complete(command.id, server.result("ok", item_id=item_id, expires_at=now + command.expires_in), now_ms)
    elif command.command == "mailbox_fetch":
        items = queue_of(command.device_id)[:command.max_items]
        conn.complete(command.id, server.result("ok", items=items, more=len(items) < queue_len(command.device_id)), now_ms)
```

## 5. Vlákna

`ControlClient` / `ControlServer`: jedno vlákno zároveň. `Device` a `Connection`: libovolné
vlákno; výsledky se čtou z `waitEvents`. Nic neblokuje.

## 6. Log a audit

- zařízení: `push_registered`, `push_unregistered`, `mailbox_put_accepted` (`item_id`, `size`),
  `mailbox_fetched` (`count`, `more`), `mailbox_acked` (`count`), `mailbox_available_received`
  (`pending_items`), `mailbox_failed` (`operation`, `error_code`, `retry_after`) – varování;
- relay (audit): `push_register` (`platform`), `push_unregister`, `push_wake` (`reason`),
  `mailbox_put`, `mailbox_fetch`, `mailbox_ack`, `mailbox_expired`.

**Nikdy se neloguje:** obsah boxu, push token.

## 7. Co musí udělat relay

- Fronta na cílové zařízení (např. Redis list + hash velikostí) s mezemi 512 / 4 MiB / 128 na
  odesílatele, TTL podle `expires_in`; vypršení → audit `mailbox_expired`.
- Po `mailbox_put`: je-li cíl online → `notify(MailboxAvailable{pending_items})`; jinak push
  přes FCM/APNs s tokenem cíle → audit `push_wake` (`reason = mailbox`). Push nenese obsah.
- Po připojení cíle (`session_ready`) s neprázdnou frontou poslat `mailbox_available`.
- Úložiště push tokenů (šifrované v klidu); při odvolání zařízení (`revoke`) smazat jeho frontu
  i token.
- Ověřit, že odesílatel smí cíli psát (`own_device`, jinak hrana kontaktu/skupiny); jinak `not_allowed`.
- Meze skupin `group_limit` (128 skupin účtu) a `group_member_limit` (32 členů) u `group_edges_sync`.
- `protocol_versions` nabízet `[1, 2]`.

## 8. Testy

- `tests/ap/control/test_messages_v2.cpp` – kodek, meze, příklady z `messages.json`.
- `tests/ap/control/test_flows_v2.cpp` – put/push_wake/available/fetch/ack, `mailbox_full`,
  ořez `mailbox_fetch` na velikost zprávy, parametry mimo schéma, protějšek verze 1.
- `python/tests/ap_api/test_pairing_mailbox.py` – totéž přes Python (`ControlClient` × `ControlServer`).
