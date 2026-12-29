# Offline schránka a push (verze 2 řídicích zpráv)

Stav: **hotové v knihovně** (ap_control, ap_connection, ap_device, C API od `AP_API_VERSION` 10100, Python).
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

- **Box je pro relay neprůhledný.** `putMailbox` box nečte ani nešifruje – odesílatel ho
  zapečetí pro cílové zařízení předem a cíl ho po `fetch` otevře. Nejjednodušší je fasáda, která
  klíče už drží (kap. 3a):
  - odesílatel: `Device::sealToDevice(cíl, obsah, aad)` / `dev.seal_to_device(...)` /
    `ap_device_seal_to_device` – **dohodový klíč cíle** najde sama: u vlastního zařízení
    v podepsaném seznamu účtu (ověří jeho `key_agreement_signature` jako ap-ka/2 pro účet seznamu
    i `device_id`), u kontaktu v záznamu z `setContactPeers` (pole `key_agreement_public_key`,
    `key_agreement_signature` **a** od `AP_API_VERSION` 10800 `realm` a `user_id` kontaktu
    z připnutého záznamu: fasáda ověří podpis dohodového klíče podpisovým klíčem kontaktu pro jeho
    účet a `device_id == H(signing_key)` stejně jako u vlastních zařízení; bez podpisu, `realm` nebo
    `user_id` `NotFound`, s neplatným podpisem, podpisem pro jiný účet nebo jiným `device_id`
    `VerificationFailed`). Podpis kontakt nese ve své vizitce / seznamu zařízení
    (`secure::signKeyAgreementKeyForAccount`); aplikace ho předá beze změny;
  - cíl: `Device::openFromDevice(box, aad)` / `dev.open_from_device(...)` /
    `ap_device_open_from_device` – otevře klíči profilu (i v čipu).

  Pod tím je primitivum `secure::sealToDevice` / `secure::openFromDevice` (`<ithaca/ap/secure/seal.h>`,
  C `ap_seal_to_device` / `ap_open_from_device`, Python `ithaca.ap.primitives.seal_to_device` /
  `open_from_device`; tvar [ap-protocol.md, kap. 8.1](../protocols/ap-protocol.md#81-zapečetění-pro-zařízení),
  podrobnosti [ap_secure](../api/ap_secure.md#zapečetění-pro-zařízení-sealtodevice-openfromdevice)).
  **Obsah boxu ani `associated_data` knihovna nepředepisuje** – určuje je aplikace (cíl musí
  sestavit tatáž `associated_data`). Box = obsah + 82 B (`secure::kSealToDeviceOverheadBytes`),
  takže obsah má nejvýš **32 686 B** (32 768 − 82). **Kontakt bez `key_agreement_key`,
  bez `key_agreement_signature` nebo bez `realm` a `user_id` nejde zapečetit** (`NotFound`) – schránku pro něj nepoužívejte (jen přímé spojení `connect_to`; jinak
  ukázat „nelze doručit offline“). Relay vidí id odesílatele a cíle, velikost a čas – obsah boxu ne.
- `from_device_id` v přijaté položce je **tvrzení relay**. Samotné ECDH nad veřejným klíčem cíle
  původ **neověřuje** (zapečetit může kdokoli, kdo zná veřejný klíč cíle) a relay může uložený
  box vložit znovu s novým `item_id`. Obsah boxu proto **musí** (a) prokázat odesílatele podpisem
  jeho `signing_key` (ověřit proti podepsanému seznamu zařízení účtu / ověřenému kontaktu) a
  (b) odolat přehrání (vlastní id zprávy a čas, které cíl kontroluje). Obojí je věc formátu
  obsahu, který určuje aplikace (např. podepsaná obálka zprávy uvnitř boxu); zapečetění
  (`sealToDevice`) zajišťuje jen důvěrnost a celistvost pro cíl. Knihovna ap tyto vrstvy nenahrazuje. Nesedí-li podpis, odesílatel není známý nebo jde
  o přehrání → položku zahodit, zalogovat varování (bez obsahu) a potvrdit (`ack`). **Dočasná**
  chyba na straně cíle (nedostupné úložiště klíčů, plný disk, kontakt odesílatele se právě
  zakládá) není důvod k `ack` – položku nechat ve frontě a vyzvednout znovu později.
  U `openFromDevice`: `InvalidArgument`, `Format`, `VerificationFailed` = vadný nebo cizí box →
  zahodit a potvrdit; `Device` (čip) a `Internal` = dočasné → nepotvrdit, zkusit později.
- **Doručení aspoň jednou:** položka zůstává ve frontě, dokud ji cíl nepotvrdí (`ackMailbox`)
  nebo nevyprší. Po pádu před `ack` přijde znovu – zpracování musí snést opakování (podle
  `item_id`).
- **Meze (S11):** na cílové zařízení nejvýš **512 položek** a **4 MiB** (součet boxů), od jednoho
  odesílajícího zařízení nejvýš **128 položek**; box 1 … 32 768 B; `expires_in` 1 … 604 800 s
  (7 dní); jeden `mailbox_fetch` nejvýš 64 položek a jedna zpráva (65 519 B) – relay vrátí méně a
  `more = true`; jeden `mailbox_ack` nejvýš 64 id. Plná schránka = chyba `mailbox_full`.
- **Životní cyklus položky:** `mailbox_put` → (`mailbox_stored` u odesílatele) → `mailbox_available`
  u cíle → `mailbox_fetch` → zpracování → `mailbox_ack` → smazáno. Bez `ack` zůstane položka do
  `expires_at` a každý další `fetch` ji vrátí znovu (od nejstarší). `item_id` je náhodné (16 B,
  přiděluje relay) a pro položku se nemění. **Idempotence:** pamatujte si zpracovaná `item_id`
  aspoň do jejich `expires_at` (i přes restart aplikace – jinak se po pádu před `ack` položka
  zpracuje znovu) a položku, kterou už znáte, jen potvrďte. Druhá úroveň: pokud odesílatel po
  výpadku posílá znovu, vznikne nová položka s **jiným** `item_id` – proto dávejte do boxu vlastní
  id zprávy a duplicity odstraňujte i podle něj. **Položka, kterou nejde
  zpracovat** (box nejde otevřít – podvrh, poškození), se **také potvrdí** (a zapíše se do logu
  aplikace); jinak by ji `fetch` vracel stále dokola. Nepotvrzovat má smysl jen dočasnou chybu
  (plný disk) – pak `fetch` znovu až později, ne hned v cyklu.
- **Odesílatel a výpadek:** spadne-li spojení před `mailbox_stored`, knihovna nevydá
  `operation_failed` – nevyřízené požadavky spojení zanikají a přijde jen změna spojení
  (`connection_changed`, `connected == false`). Výsledek pak není jistý (relay mohl box uložit);
  po příštím `connected` smí aplikace poslat další put. Poslat znovu je bezpečné, jen když příjemce duplicity rozpozná podle obsahu
  (např. id zprávy uvnitř zapečetěného boxu) – `item_id` nového vložení bude jiné.
- **`mailbox_full`** platí pro všechny tři meze (512 položek, 4 MiB, 128 od odesílatele); odesílatel
  to pozná jen jako tuto chybu. Má smysl zkusit to znovu později (cíl si mezitím vyzvedne), ne hned.
- Schránka je jen mezi zařízeními, která spolu smí mluvit (vlastní zařízení účtu a kontakty);
  jinak `not_allowed`. Hlídá relay.
- **Push token je tajemství** – knihovna ho nikdy nezapisuje do logu, posílá ho jen relay.

## 2. Zapnutí

Od `AP_API_VERSION` 11500 je výchozí verzí **verze 4** (`protocol_versions = {4}`), takže push i
offline schránka fungují bez další konfigurace (při explicitním snížení pod verzi 2 vrací metody
chybu `Unsupported`; [`pairing.md`](pairing.md), kap. 2). Zařízení musí být **registrované** (jinak
`InvalidArgument`).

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

**Typy.** C++: `control::DeviceId` (32 B), `control::MailboxItemId` (16 B), `control::MailboxItem`
(`item_id`, `from_device_id`, `box` = `std::vector<uint8_t>`, `stored_at`, `expires_at`),
`control::PushPlatform` (`Fcm`, `Apns`) – vše z `<ithaca/ap/control/messages.h>`, které vkládá už
`device.h`. Události jsou typy `device::PushRegistered`, `device::PushUnregistered`,
`device::MailboxStored`, `device::MailboxFetched` (`items`, `more`), `device::MailboxAcked`
(`item_ids`), `device::MailboxAvailable` (`pending_items`), `device::OperationFailed` (`operation`,
`error` – texty, `retry_after` – sekundy) ve `std::variant` `device::Event`. Metody vrací `Status`
(`ok()`, `code` = `ErrorCode`, `message`). Python: bajty jsou `bytes`, čas celé sekundy od epochy,
události i položky jsou `Record` – slovník, jehož pole jdou číst i jako atributy
(`item.item_id` = `item["item_id"]`); **jen** `items` čtěte `event["items"]`, protože `event.items`
je metoda slovníku. Chyby: `ap.InvalidArgumentError` (kód 1), ostatní `ap.ApError` s `err.name`
(`"Io"`, `"Unsupported"`); C: návratový kód `AP_OK`, `AP_INVALID_ARGUMENT`, `AP_IO`, `AP_UNSUPPORTED`.

Signatury (C++ / Python / C):

<!-- doc-check: skip: výpis podpisů -->
```cpp
Status registerPush(control::PushPlatform platform, std::string_view token);
Status unregisterPush();
Status putMailbox(const control::DeviceId& target_device_id, control::ByteView box, uint32_t expires_in = 604800);
Status fetchMailbox(uint32_t max_items = 64);
Status ackMailbox(const std::vector<control::MailboxItemId>& item_ids);
Result<std::unique_ptr<Session>> connectTo(const control::DeviceId& device_id, std::string_view application,
                                           int timeout_ms, device::ConnectFailure& failure);
```

<!-- doc-check: skip: výpis podpisů -->
```python
dev.register_push(platform: str, token: str) -> None          # "fcm" | "apns"
dev.unregister_push() -> None
dev.mailbox_put(target_device_id: bytes, box: bytes, expires_in: int = 604800) -> None
dev.mailbox_fetch(max_items: int = 64) -> None
dev.mailbox_ack(item_ids: list[bytes]) -> None
dev.connect_to(device_id: bytes, application: str, timeout_ms: int = 30000, *, typed_failure: bool = True,
               with_retry_after: bool = True) -> ap.Session   # od 10900: err.retry_after; False = bez retry_after
```

<!-- doc-check: skip: výpis podpisů -->
```c
int32_t ap_device_register_push(ap_device* device, const char* platform, const char* token);
int32_t ap_device_unregister_push(ap_device* device);
int32_t ap_device_mailbox_put(ap_device* device, const uint8_t* target_device_id, size_t target_size,
                              const uint8_t* box, size_t box_size, uint32_t expires_in);   /* id jako 32 bajtů */
int32_t ap_device_mailbox_fetch(ap_device* device, uint32_t max_items);
int32_t ap_device_mailbox_ack(ap_device* device, const uint8_t* item_ids, size_t size);  /* n x 16 B za sebou, size v bajtech (16 * n) */
int32_t ap_device_connect_to_failure(ap_device* device, const uint8_t* device_id, size_t size, const char* application,
                                     int32_t timeout_ms, ap_device_session** out_session, int32_t* out_failure);
```

Odmítnutí relay přijde jako `operation_failed` s `operation` = `"mailbox_put"` · `"mailbox_fetch"` ·
`"mailbox_ack"` · `"push_register"` · `"push_unregister"` a `error` = `mailbox_full` ·
`not_allowed` · `throttled` (+ `retry_after`) · `unavailable` (+ `retry_after`) · `invalid` · `expired`.
`retry_after` je v **sekundách** (opakovat nejdřív po této době; knihovna sama neopakuje).
`invalid` = relay odmítl obsah (nemělo by nastat, knihovna parametry kontroluje předem);
`expired` = cíl už k účtu nepatří.

**Párování odmítnutí s voláním:** `operation_failed` nenese id požadavku ani cíl. Kdo potřebuje
vědět, který `mailbox_put` selhal, má mít **nejvýš jeden nevyřízený `mailbox_put` najednou**
(další až po `mailbox_stored` nebo `operation_failed`) – odpovědi relay přicházejí v pořadí.

| Volání | Hned (C++ `Status.code` / Python výjimka) | Později (událost) | Typická reakce |
|---|---|---|---|
| `putMailbox` / `mailbox_put` | `Io` / `ApError` (`name == "Io"`) – spojení s relay není otevřené | `mailbox_stored` · `operation_failed` | `Io`: box podržet a poslat po `connected`; `mailbox_full`: zkusit za minuty; `not_allowed`: nezkoušet |
| | `InvalidArgument` / `InvalidArgumentError` – box 0 nebo > 32 768 B, `expires_in` mimo 1 … 604 800, cíl = toto zařízení, neregistrované zařízení | | opravit volání |
| | `Unsupported` / `ApError` (`name == "Unsupported"`) – relay nevyjednal verzi 2 | | schránku nepoužívat |
| `fetchMailbox` / `mailbox_fetch` | `Io`, `InvalidArgument` (max_items mimo 1 … 64), `Unsupported` | `mailbox_fetched` · `operation_failed` | `unavailable`: počkat `retry_after` s |
| `ackMailbox` / `mailbox_ack` | `Io`, `InvalidArgument` (0 nebo > 64 id, opakované id), `Unsupported` | `mailbox_acked` · `operation_failed` | neznámé / už smazané id relay přeskočí (ack je idempotentní) |
| `registerPush` / `register_push` | `Io`, `InvalidArgument` (platforma, token prázdný / delší než 4096 / s mezerou či ne-ASCII, neregistrované zařízení), `Unsupported` | `push_registered` · `operation_failed` | `throttled`: počkat `retry_after` s |
| `unregisterPush` / `unregister_push` | `Io`, `InvalidArgument`, `Unsupported` | `push_unregistered` · `operation_failed` | `Io`: zopakovat po `connected` |

Reakce na `error` v `operation_failed` pro **všechny** operace schránky a push: `throttled` a
`unavailable` → zopakovat nejdřív po `retry_after` sekundách; `invalid` → chyba aplikace (nemá
nastat), zalogovat, neopakovat; `expired` → cíl už k účtu nepatří, neopakovat; `not_allowed` →
neopakovat; `mailbox_full` (jen put) → zkusit za minuty; jiná, neznámá hodnota → zalogovat a
neopakovat. Selhání operací schránky i push zapíše knihovna do logu jako `mailbox_failed`
(pole `operation` = `push_register` · `push_unregister` · `mailbox_put` · `mailbox_fetch` ·
`mailbox_ack`, `error_code`, `retry_after`; úroveň WARNING). Text chyb ani log nikdy neobsahují token.
`operation_failed` nenese id požadavku – u fetch a ack to nevadí (opakovat je bezpečné).

### Životní cyklus push

1. `connect()` a `waitConnected()` – vrátí `ok`, když je vyřízené `hello` (řídicí spojení je
   otevřené). Pak ověřit, že zařízení je v účtu: `status().registration == "registered"` (C++
   `DeviceStatus::registration`). Stejnou informaci nese událost `connected` (`registered == true`),
   která přijde po každém (i automatickém) novém připojení – na ni je vhodné registraci navázat.
   Zařízení, které se do účtu dostalo **teprve teď**, zavolá `registerPush` také hned po
   `registration_completed` nebo `device_add_completed` (vrátí-li `InvalidArgument`, zopakuje ho
   po příštím `connected`).
   Bez spojení vrací `registerPush` `Io`, bez účtu `InvalidArgument`.
2. `registerPush(platform, token)` s aktuálním tokenem z FCM / APNs SDK. **Nová registrace
   nahradí předchozí token** tohoto zařízení (jedno zařízení = jeden token); volat ji znovu je
   neškodné – doporučeno po každém `connected` a vždy, když SDK ohlásí nový token.
3. Relay drží token, dokud zařízení nezavolá `unregisterPush()` nebo dokud není odvoláno
   (`revoke`). `disconnect()` ani restart token **nemažou** – právě offline zařízení se budí.
   Knihovna token neukládá do profilu ani ho nevrací ve `status()`; drží ho aplikace (SDK).
4. Odhlášení uživatele / vypnutí upozornění, **pořadí**: (1) `unregisterPush()` – jen dokud má
   zařízení účet (stav `registered`; po `resetAccount()` relay odpoví `not_allowed`), (2) počkat na
   `push_unregistered`, (3) teprve pak `resetAccount()` / smazání profilu / `disconnect()`. **`resetAccount()`
   nevolejte, dokud nepřišlo `push_unregistered`** (ani offline) – po resetu by relay odpověděl
   `not_allowed` a token by zůstal do `revoke`.
   Vrátí-li `Io` (offline), uložte si příznak „čeká odhlášení push“ do **trvalého** úložiště
   aplikace (knihovna ho nedrží) a zavolejte `unregisterPush()` hned po příštím `connected` dřív
   než cokoli jiného; do té doby může na zařízení přijít push (bez obsahu – jen ho ignorujte).
   Nejde-li zařízení už nikdy připojit (profil smazán), token na relay smaže až odvolání zařízení
   (`revoke` z jiného zařízení účtu). `Io` u `registerPush` znamená „nic se neodeslalo“ – knihovna volání **neopakuje**;
   aplikace zavolá `registerPush` znovu po příštím `connected` (viz bod 1).
5. Push nenese obsah ani odesílatele – jen signál „připoj se“. Probuzená aplikace zavolá
   `connect()`, po `connected` rovnou `fetchMailbox()` (nečeká na `mailbox_available`) a
   položky zpracuje. Omezení běhu na pozadí (iOS / Android) řeší aplikace.
6. Neplatný token (FCM / APNs ho odmítne) relay smaže; zařízení se to nedozví – proto registrace
   po každém `connected` s aktuálním tokenem.
7. Více změn tokenu rychle za sebou: platí poslední `registerPush`; `operation_failed`
   (`push_register`) se vztahuje k poslední odeslané registraci, stačí ji zopakovat.

Stav: `DeviceStatus` push ani počet položek nenese; poslední stav znáte z událostí
`push_registered` / `push_unregistered` a `mailbox_available` / `mailbox_fetched`.

**Log × události:** událost pro aplikaci (`mailbox_stored`, `operation_failed`) a záznam logu
knihovny (`mailbox_put_accepted`, `mailbox_failed` s polem `error_code`) jsou dvě různé věci
se stejným obsahem; jména logu jsou pevná podle katalogu [`ap-log-events.md`](../protocols/ap-log-events.md).

### Typovaný `peer_offline` z `connectTo`

- C++: `connectTo(device_id, application, timeout_ms, ConnectFailure& failure)` – `failure`
  je vždy vyplněné: `None` (úspěch), `NotConnected`, `Invalid`, `InProgress`, **`PeerOffline`**,
  `NotAllowed`, `Throttled`, `Unavailable`, `Timeout`, `Other`; `connectFailureName()` → `"peer_offline"`.
  Původní `connectTo` bez `failure` se nemění (cíl offline = `ithaca::ErrorCode::NotFound`).
- Python: `dev.connect_to(...)` při offline cíli vyhodí **`ap.PeerOfflineError`** (podtřída
  `ap.NotFoundError`); každá chyba `connect_to` nese `err.failure` (`"peer_offline"`, `"timeout"`, …).
- C API: `ap_device_connect_to_failure(..., int32_t* out_failure)`, `ap_connect_failure_name(code)`.
- Od `AP_API_VERSION` 10900: `connectTo(device_id, application, timeout_ms, ConnectFailure& failure,
  uint32_t& retry_after)` / Python `err.retry_after` / C `ap_device_connect_to_retry_after(...,
  int32_t* out_failure, uint32_t* out_retry_after)` – sekundy, po které relay žádá další spojení
  nezkoušet (jen u `Throttled` a `Unavailable`, jinak 0). Limit relay na otevírání relací platí pro
  celé zařízení: aplikace počká se všemi cíli, ne jen s tímto. Relay ithaca hlásí překročený limit
  i výpadek jako `Unavailable` (u `open_session` jádro relay `throttled` nepřipouští).
  - Knihovna čekání nevynucuje: předčasný `connectTo` jde k relay a ten ho nejspíš znovu odmítne
    (`Unavailable` s novým `retry_after`). Čekání hlídá aplikace.
  - `retry_after` je v **sekundách**; převod na ms (× 1000) dělá volající.
  - C++: chyba je `session.error()` (`ithaca::Error`, pole `code` = `ithaca::ErrorCode::Busy` u `Throttled`
    a `Unavailable`, pole `message` = anglický text); typovaný důvod je jen `failure`.
  - C: kód je `AP_BUSY`, `*out_failure` 6 (`throttled`) nebo 7 (`unavailable`; celý výčet 0–9 a jména
    přes `const char* ap_connect_failure_name(int32_t)` viz `ap_c.md`), `*out_retry_after` v sekundách.
    Při chybě zůstane `*out_session` `NULL`; text chyby dá `ap_last_error(ap_buffer*)`.
  - Python: `err.failure` (text) a `err.retry_after` (celé sekundy, `int`) má každá chyba `connect_to`
    s `typed_failure=True` (výchozí); s `typed_failure=False` chyba ani jedno nenese.
  - Relaci po úspěchu zavírá volající jako u každého `connectTo`: C++ `session.value()->close()` (vrací
    `void`) / zánik `unique_ptr`, C `void ap_device_session_free(ap_device_session*)`, Python
    `session.close()` nebo `with`.
  - Python: chyby `connect_to` jsou `ap.ApError` (základní třída; `str(err)` = anglický text) nebo její
    podtřídy (`ap.PeerOfflineError` ⊂ `ap.NotFoundError`); argument, který nejde převést na `bytes`
    nebo `str`, vyhodí běžnou chybu Pythonu (`TypeError`) ještě před voláním knihovny.

<!-- doc-check
ithaca::ap::device::Device& me = *static_cast<ithaca::ap::device::Device*>(nullptr);
ithaca::ap::control::DeviceId peer_device_id{};
-->
```cpp
#include <ithaca/ap/device/device.h>
using namespace ithaca::ap;

device::ConnectFailure failure = device::ConnectFailure::None;
uint32_t retry_after = 0;   // sekundy
auto session = me.connectTo(peer_device_id, "notes", 30000, failure, retry_after);
if (!session.ok() && retry_after > 0) {
    // Throttled / Unavailable: dalsi connectTo (k jakemukoli cili) nejdriv za retry_after s
}
```

```python
import time
from ithaca import ap

def connect_or_wait(dev: ap.Device, peer_device_id: bytes) -> ap.Session | None:
    try:
        return dev.connect_to(peer_device_id, "notes", 30000)
    except ap.ApError as error:
        if getattr(error, "retry_after", 0) > 0:
            time.sleep(error.retry_after)   # limit relay plati pro cele zarizeni
        return None
```

### 3a. Zapečetění a otevření boxu fasádou

| Metoda (C++ / Python / C) | Výsledek | Chyby |
|---|---|---|
| `Result<std::vector<uint8_t>> sealToDevice(const control::DeviceId& target_device_id, control::ByteView plaintext, control::ByteView associated_data) const` / `dev.seal_to_device(target_device_id: bytes, plaintext: bytes, associated_data: bytes) -> bytes` / `ap_device_seal_to_device(device, target, 32, plaintext, n, aad, n, &out)` | box = obsah + 82 B | `NotFound` (cíl není v seznamu účtu ani mezi kontakty s dohodovým klíčem), `VerificationFailed` (podpis dohodového klíče v seznamu neplatí), `InvalidArgument` (obsah nad 16 MiB – obecná mez zapečetění; pro schránku platí přísnější 32 686 B, větší box odmítne až `putMailbox` s `InvalidArgument`), `Internal` |
| `Result<crypto::SecretBytes> openFromDevice(control::ByteView sealed, control::ByteView associated_data) const` / `dev.open_from_device(sealed: bytes, associated_data: bytes) -> bytes` / `ap_device_open_from_device(device, sealed, n, aad, n, &out)` | obsah (C++ `SecretBytes`, `.view()`) | `InvalidArgument`, `Format`, `VerificationFailed` (zahodit + `ack`), `Device`, `Internal` (dočasné, bez `ack`) |

- Spojení s relay nepotřebují; smí je volat libovolné vlákno (mimo RT). Výsledek C se uvolní
  `ap_buffer_free` (paměť se vynuluje). V Pythonu jsou chyby `ap.NotFoundError`,
  `ap.VerificationFailedError`, `ap.InvalidArgumentError`, `ap.FormatError`, `ap.InternalError`,
  `ap.ApError` s `name == "Device"`.
- Typy fasády použité v příkladu: `std::vector<device::Event> waitEvents(int timeout_ms)`, `device::Event` =
  `std::variant` (mj. `Connected{bool registered}`, `MailboxAvailable`, `MailboxFetched{items, more}`,
  `MailboxStored`, `OperationFailed{std::string operation, error; uint32_t retry_after}`; úplný seznam
  v [ap_device](../api/ap_device.md)), `std::vector<DeviceRecord> devices()` (kopie), `Status setSetting(…)`,
  `control::MailboxItemId` = `std::array<uint8_t, 16>`, `control::DeviceId` = `std::array<uint8_t, 32>`;
  texty chyb (`message`) jsou `std::string`. `Options::directory` v C++ odpovídá klíči `"profile"` v JSON
  voleb C API a parametru `profile` v Pythonu.
- Python: `ap.Device(profile, protocol_versions=[1, 2])` je kontextový manažer; `set_setting`, `connect`,
  `wait_connected`, `devices()` (záznamy s `device_id`, `this_device`, …) a ostatní metody mají
  stejný význam jako v C++ – úplné podpisy v [ap_python](../api/ap_python.md).
- `control::ByteView` i `crypto::ByteView` jsou týž typ `std::span<const uint8_t>` (předá se i `std::vector<uint8_t>`);
  chyba `Result` se čte `result.error().code` / `.message`, u `Status` přímo `status.code` / `status.message`.
- Do `sealToDevice` patří obsah **do 32 686 B**, jinak `putMailbox` box odmítne (`InvalidArgument`).
- Původ boxu (podpis odesílatele) a ochranu proti přehrání musí nést obsah – viz Zásady výše.

### Příklad C++

```cpp
#include <ithaca/ap/device/device.h>
using namespace ithaca;        // Result, Status, ErrorCode, crypto::SecretBytes
using namespace ithaca::ap;    // device::, control::

// Dodává aplikace (zde jen deklarace): trvalé úložiště zpracovaných id a zpracování obsahu.
enum class Handled { Ok, Rejected, Transient };
bool already_seen(const control::MailboxItemId& id);
void remember(const control::MailboxItemId& id, uint64_t expires_at);
Handled handle_content(const control::DeviceId& from, crypto::ByteView content);
void log_warning(const char* text);
extern std::string push_token;   // token z FCM/APNs SDK
extern std::vector<uint8_t> message, aad;   // obsah a přidružená data (tvar určuje aplikace)

device::Device::Options options;
options.directory = "/cesta/k/profilu";
options.protocol_versions = {1, 2};                      // std::vector<uint16_t>; bez 2 vrací schránka Unsupported
auto opened = device::Device::open(std::move(options));  // Result<std::unique_ptr<Device>>
if (!opened.ok()) return;
device::Device& me = *opened.value();
me.setSetting("relay", "relay.example.org");
if (!me.connect().ok() || !me.waitConnected(20000).ok()) return;
// Id cíle: vlastní zařízení z me.devices() (DeviceRecord::device_id), kontakt z me.contactPeers().
control::DeviceId peer_device_id{};                       // ukázka: první jiné zařízení účtu
for (const device::DeviceRecord& record : me.devices()) {
    if (!record.this_device) { peer_device_id = record.device_id; break; }
}

// Odesílatel: cíl je offline -> nechat zapečetěnou zprávu ve schránce.
device::ConnectFailure failure = device::ConnectFailure::None;
auto session = me.connectTo(peer_device_id, "notes", 30000, failure);
if (!session.ok() && failure == device::ConnectFailure::PeerOffline) {
    // message a aad (std::vector<uint8_t>) skládá aplikace; obsah nejvýš 32 686 B
    Result<std::vector<uint8_t>> box = me.sealToDevice(peer_device_id, message, aad);
    if (!box.ok()) {
        // NotFound = cíl bez známého dohodového klíče, VerificationFailed = podpis v seznamu neplatí
    } else if (Status put = me.putMailbox(peer_device_id, box.value(), 3600); !put.ok()) {
        // Io = bez spojení s relay: box podržet a poslat znovu po dalším Connected;
        // InvalidArgument = box mimo meze, Unsupported = relay bez verze 2 (box zahodit)
    }
}

// Cíl: registrace push (token z FCM/APNs SDK) a vyzvedávání.
for (const device::Event& event : me.waitEvents(1000)) {
    if (const auto* connected = std::get_if<device::Connected>(&event); connected && connected->registered) {
        me.registerPush(control::PushPlatform::Fcm, push_token);   // až po Connected s registered == true
    } else if (std::holds_alternative<device::MailboxAvailable>(event)) {
        me.fetchMailbox(64);
    } else if (const auto* fetched = std::get_if<device::MailboxFetched>(&event)) {
        std::vector<control::MailboxItemId> done;
        for (const control::MailboxItem& item : fetched->items) {
            if (!already_seen(item.item_id)) {                    // trvalé úložiště aplikace (přežije restart)
                Result<crypto::SecretBytes> opened = me.openFromDevice(item.box, aad);
                if (!opened.ok() && (opened.error().code == ErrorCode::Device ||
                                     opened.error().code == ErrorCode::Internal)) continue;   // dočasné: NEpotvrdit
                // Handled: Ok | Rejected (podvrh, neznámý odesílatel, přehrání) | Transient (disk)
                const Handled handled = opened.ok() ? handle_content(item.from_device_id, opened.value().view())
                                                    : Handled::Rejected;       // vadný / cizí box
                if (handled == Handled::Transient) continue;     // NEpotvrdit: zůstane ve frontě, zkusit později
                if (handled == Handled::Rejected) log_warning("mailbox item rejected");   // bez obsahu
                remember(item.item_id, item.expires_at);
            }
            done.push_back(item.item_id);                         // potvrdit zpracovanou i odmítnutou položku
        }
        if (!done.empty()) me.ackMailbox(done);
        if (fetched->more) me.fetchMailbox(64);          // relay má další položky
    } else if (const auto* failed = std::get_if<device::OperationFailed>(&event)) {
        if (failed->operation == "mailbox_put" && failed->error == "mailbox_full") { /* zkusit později */ }
    }
}
```

### Příklad C

<!-- doc-check
const char* token;
-->
```c
#include <ithaca/ap/ap_c.h>
#include <string.h>

const char* options = "{\"profile\":\"/cesta/k/profilu\",\"protocol_versions\":[1,2]}";
ap_device* dev = NULL;
if (ap_device_open((const uint8_t*)options, strlen(options), &dev) != AP_OK) { /* ap_last_error() */ }
ap_device_set_setting(dev, "relay", "relay.example.org");
ap_device_connect(dev);
if (ap_device_wait_connected(dev, 20000) == AP_OK) {        /* hello vyřízeno */
    int32_t rc = ap_device_register_push(dev, "fcm", token);  /* "fcm" | "apns"; AP_IO / AP_INVALID_ARGUMENT / AP_UNSUPPORTED */
}
ap_buffer events = {0};
if (ap_device_wait_events(dev, 1000, &events) == AP_OK) {
    /* JSON pole událostí: [{"event":"push_registered","platform":"fcm"},
       {"event":"operation_failed","operation":"push_register","error":"throttled","retry_after":30}, ...] */
    ap_buffer_free(&events);
}
ap_device_unregister_push(dev);                               /* odhlášení */
ap_device_free(dev);
```

Funkce verze 2 jsou v knihovně, jejíž `ap_api_version()` je aspoň `10100`.

### Příklad Python

V Pythonu má každá událost pole `event` (jméno z tabulky událostí, např. `"mailbox_fetched"`);
`wait_events(timeout_ms=1000)` a `connect_to(device_id, application, timeout_ms=30000)` mají
argumenty pojmenované `timeout_ms`.

```python
from ithaca import ap

with ap.Device("/cesta/k/profilu", protocol_versions=[1, 2]) as dev:
    dev.set_setting("relay", "relay.example.org")
    dev.connect()
    dev.wait_connected(20000)

    # Odesílatel
    try:
        session = dev.connect_to(peer_device_id, "notes", 30000)   # typed_failure=True je výchozí
    except ap.PeerOfflineError:                                    # err.failure == "peer_offline"
        try:
            box = dev.seal_to_device(peer_device_id, message, aad)   # message, aad: bytes od aplikace
            dev.mailbox_put(peer_device_id, box, expires_in=3600)
        except ap.NotFoundError:                                   # cíl bez známého dohodového klíče
            print("nelze doručit offline")
        except ap.ApError as err:                                  # "Io": uložit a zopakovat po connected;
            print("schránka:", err.name)                           # "Unsupported": relay bez verze 2
    except ap.ApError as err:                                      # InvalidArgumentError aj. jsou podtřídy ApError
        print("spojení selhalo:", err.name, err.failure)           # "timeout", "not_allowed", ...

    # Cíl
    # aad (bytes), handle_content, log a výjimku TransientError (vlastní třída aplikace, ne z ap)
    # dodává aplikace; tvar obsahu i aad určuje ona. ap.InternalError má name == "Internal".
    seen = {}   # jen ukázka: v aplikaci TRVALÉ úložiště (přežije restart), id drží do expires_at
    # register_push až po události "connected" s registered == True (níže); token je tajemství - nelogovat
    while True:
        for event in dev.wait_events(timeout_ms=1000):
            if event.event == "mailbox_available":
                dev.mailbox_fetch(64)
            elif event.event == "mailbox_fetched":
                done = []
                for item in event["items"]:      # POZOR: event.items je metoda dict, pole čtěte event["items"]
                    if item.item_id not in seen:                  # seen: id -> expires_at (idempotence)
                        try:
                            content = dev.open_from_device(item.box, aad)
                            handle_content(item.from_device_id, content)    # ověřit původ (podpis v obsahu)
                        except (ap.InternalError, TransientError):          # dočasné: NEpotvrdit, zkusit později
                            continue
                        except ap.ApError as err:
                            if err.name == "Device":                        # čip: dočasné
                                continue
                            log.warning("mailbox item rejected: %s", err.name)
                        except Exception as err:                  # poškozený / podvržený / přehraný box
                            log.warning("mailbox item rejected: %s", type(err).__name__)
                        seen[item.item_id] = item.expires_at
                    done.append(item.item_id)                     # potvrdit zpracovanou i odmítnutou položku
                if done:
                    dev.mailbox_ack(done)
                if event.more:
                    dev.mailbox_fetch(64)
            elif event.event == "connected" and event.registered:
                dev.register_push("fcm", fcm_token)   # po každém připojení (nahradí starý token)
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
  aby se vešly do jedné zprávy (a nastaví `more`). Oznámení `MailboxAvailable` posílá relay přes `offerNotification` / `offer_notification`.
- **C API:** `ap_{client,connection,device}_{register_push,unregister_push,mailbox_put,mailbox_fetch,mailbox_ack}`
  (`item_ids` = zřetězená 16B id); výsledky příkazů relay v JSON `{"item_id", "expires_at"}` /
  `{"items": [...], "more"}`.
- **Python `ithaca.ap.server`:** příkazy `push_register` … `mailbox_ack`, stavy `mailbox_full`,
  `group_limit`, `group_member_limit`, pole výsledku `item_id`, `items`, `more`:

Pole příkazů (Python `command.<pole>`, bajty jako `bytes`): `mailbox_put` – `realm`, `user_id`,
`from_device_id`, `target_device_id`, `own_device`, `box`, `expires_in`; `mailbox_fetch` – `realm`,
`user_id`, `device_id` (kdo vybírá), `max_items`; `mailbox_ack` – `realm`, `user_id`, `device_id`,
`item_ids`; `push_register` – `realm`, `user_id`, `device_id`, `platform`, `token`; `push_unregister`
– `realm`, `user_id`, `device_id`. Čas: `now_ms` = milisekundy (parametr automatu), `expires_at`,
`stored_at` = sekundy od epochy. Ořez odpovědi `mailbox_fetch` na jednu zprávu dělá automat
(i z Pythonu – je to tentýž kód): relay vrátí až `max_items` položek a `more` podle fronty; co se
nevejde, automat vynechá a `more` nastaví sám. Kdo je online, ví relay sám (spojení, pro která
přišel příkaz `session_ready` a ještě neskončila). Oznámení posílejte `offer_notification` (vrátí
`False`, když ho spojení nepřijímá, např. verze 1); `notify` by v tom případě skončil chybou.
Odeslání přes FCM / APNs (přihlašovací údaje, prostředí APNs, neplatné tokeny → smazat) je věc
relay mimo knihovnu; knihovna dává jen příkazy a audit `push_wake`.

```python
import os, time
import ithaca.ap.core as core
import ithaca.ap.server as server

def handle(conn, command, store, connections):     # store = vaše úložiště front, connections = online spojení
    now_ms = int(time.time() * 1000)
    now = now_ms // 1000
    done = lambda status="ok", **fields: conn.complete(command.id, server.result(status, **fields), now_ms)
    if command.command == "mailbox_put":
        if not command.own_device and not store.is_contact(command.from_device_id, command.target_device_id):
            return done("not_allowed")
        if store.would_exceed(command.target_device_id, command.from_device_id, len(command.box)):
            return done("mailbox_full")             # 512 položek / 4 MiB / 128 od odesílatele
        item_id = os.urandom(16)
        expires_at = now + command.expires_in
        store.append(command.target_device_id, {"item_id": item_id, "from_device_id": command.from_device_id,
                                                "box": command.box, "stored_at": now, "expires_at": expires_at})
        done(item_id=item_id, expires_at=expires_at)
        target = connections.get(command.target_device_id)      # sdílený registr: device_id -> ControlServer
        delivered = target is not None and target.offer_notification(
            {"type": "mailbox_available", "pending_items": store.count(command.target_device_id)}, now_ms)
        if not delivered:                           # offline, nebo spojení oznámení nepřijímá
            wake(store, command.target_device_id, "mailbox")
    elif command.command == "session_ready":       # spojení je přihlášené (vyřizujete i jiné příkazy)
        connections[conn.state().device_id] = conn  # odebrat při konci spojení
        done()
        pending = store.count(conn.state().device_id)
        if pending:
            conn.offer_notification({"type": "mailbox_available", "pending_items": pending}, now_ms)
    elif command.command == "mailbox_fetch":
        queue = store.items(command.device_id)      # od nejstarší, bez vypršených
        items = queue[:command.max_items]
        done(items=items, more=len(queue) > len(items))   # automat může ještě oříznout a more nastavit
    elif command.command == "mailbox_ack":
        store.delete(command.device_id, command.item_ids)   # neznámá id přeskočit
        done()
    elif command.command == "push_register":
        store.set_push_token(command.device_id, command.platform, command.token)   # nahradí starý; nelogovat
        done()
    elif command.command == "push_unregister":
        store.set_push_token(command.device_id, None, None)
        done()

def wake(store, device_id, reason):
    entry = store.push_token(device_id)             # (platform, token) nebo None
    if entry is None or not store.wake_allowed(device_id, reason):   # politika relay (kap. 7), atomicky
        return
    platform, token = entry
    try:
        send_push(platform, token)                  # FCM ("fcm") nebo APNs ("apns"), bez obsahu
        outcome = "ok"
    except InvalidPushToken:                        # FCM/APNs token odmítl -> smazat (zařízení se znovu zaregistruje)
        store.set_push_token(device_id, None, None)
        outcome = "invalid"
    except Exception:                               # FCM/APNs nedostupný
        outcome = "unavailable"
    record = core.encode_event("push_wake", {"realm": REALM, "node": NODE, "device_id": device_id,
                                             "user_id": store.user_of(device_id), "client_address": "",
                                             "outcome": outcome, "platform": platform, "reason": reason})
    audit_log.write(record.message)                 # pevné jméno a pole z katalogu; token se nezapisuje
```

Konec spojení zná relay sám – drží soket: když ho zavře nebo spadne, zavolá
`conn.transport_closed(...)` a spojení odebere z `connections` – **jen když tam je právě toto
spojení** (`if connections.get(dev) is conn`), jinak by zavření starého spojení smazalo nové; totéž po příkazu `close_transport`
(automat chce spojení zavřít). Funkce `handle` se volá pro každý příkaz z `conn.take_commands()` ve smyčce obsluhy spojení
(viz [`../api/ap_python.md`](../api/ap_python.md), kap. 7); `connections` je jeden registr
sdílený všemi spojeními procesu relay. **Vlákna:** příklad předpokládá, že všechna spojení
obsluhuje jedna smyčka (jedno vlákno, např. `asyncio`) – pak smí `handle` volat
`offer_notification` i na spojení cíle. Obsluhuje-li každé spojení vlastní vlákno, `ControlServer`
cíle se z cizího vlákna volat nesmí (jeden objekt = jedno vlákno): pošlete do fronty smyčky cíle
„oznam `mailbox_available`“ a `offer_notification` zavolá až ta smyčka; `False` / spojení mezitím
zaniklo → `wake(...)`. Neplatné parametry (`expires_in`, `max_items` mimo
rozsah) k relay nedojdou – automat je odmítne sám (`invalid`). Hodnoty `reason` u `push_wake`:
`mailbox` · `device_add` · `incoming_session`. Přesná pole auditu viz
[`ap-log-events.md`](../protocols/ap-log-events.md).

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
- Po `mailbox_put`: je-li cíl online → `offer_notification` / `offerNotification(MailboxAvailable{pending_items})`
  (vrátí `false` u spojení verze 1 nebo bez `session_ready` – pak jako offline); jinak push
  přes FCM/APNs s tokenem cíle → audit `push_wake` (`reason = mailbox`). Push nenese obsah.
- Po připojení cíle (`session_ready`) s neprázdnou frontou poslat `mailbox_available`.
- Úložiště push tokenů (šifrované v klidu); při odvolání zařízení (`revoke`) smazat jeho frontu
  i token.
- Buzení push omezit (politika relay, ne knihovny; např. nejvýš jedno `push_wake` s `reason =
  mailbox` za 60 s na zařízení, jiné důvody zvlášť), aby opakované `mailbox_put` nebylo
  zneužitelné k zahlcení push.
- Ověřit, že odesílatel smí cíli psát (`own_device`, jinak hrana kontaktu/skupiny); jinak `not_allowed`.
- Meze skupin `group_limit` (128 skupin účtu) a `group_member_limit` (32 členů) u `group_edges_sync`.
- `protocol_versions` nabízet `[1, 2]`.

## 8. Testy

- `tests/ap/control/test_messages_v2.cpp` – kodek, meze, příklady z `messages.json`.
- `tests/ap/control/test_flows_v2.cpp` – put/push_wake/available/fetch/ack, `mailbox_full`,
  ořez `mailbox_fetch` na velikost zprávy, parametry mimo schéma, protějšek verze 1.
- `python/tests/ap_api/test_pairing_mailbox.py` – totéž přes Python (`ControlClient` × `ControlServer`).
