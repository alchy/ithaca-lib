# ap – řídicí zprávy verze 3: box výsledku pozvánky a oznámení o obnově účtu

Verze 3 řídicích zpráv **jen přidává** dvě věci. Obě slouží aplikacím, které nad `ap` staví
kontakty (pozvánky mezi účty):

1. **box výsledku pozvánky** (neplést s boxem pozvánky ani s boxem schránky) – tvůrce pozvánky může k `invite_done` přiložit neprůhledná data
   (1–256 B) pro toho, kdo pozvánku přijal; relay je doručí v `invite_result`, a pokud
   oznámení nedošlo, i ve výsledku `invite_status`;
2. **`contact_account_reset`** – relay oznámí bývalým kontaktům účtu, že si účet obnovil identitu
   (nový klíč účtu, stejné `user_id`).

Přehled zpráv: [`../protocols/ap-messages.md`](../protocols/ap-messages.md), kap. 10. Kódek:
`include/ithaca/ap/control/messages.h` (`kControlProtocolVersionInviteNotices = 3`,
`kInviteResultBoxMaxBytes = 256`).

## 1. Vyjednání

- Verze se vyjedná v `hello` jako dosud: relay zvolí nejvyšší verzi, kterou nabídlo zařízení
  i relay (`protocol_versions`). Od `AP_API_VERSION` 11500 je výchozí verzí **verze 4** (`{4}`),
  která vše z verze 3 již obsahuje bez další konfigurace (pro samotnou verzi 3 lze explicitně nastavit
  `protocol_versions = {1, 2, 3}`).
- **Spojení s vyjednanou verzí nižší než 3 nedostane nic z verze 3:**
  - `invite_done` s boxem od takového zařízení relay odmítne chybou `invalid`
    (klient ho ani neodešle: `completeInvite` s boxem vrátí `Unsupported`
    `version_incompatible`);
  - z `invite_result` relay box vypustí a pošle zprávu ve tvaru verze 2;
  - ve výsledku `invite_status` box vynechá;
  - `contact_account_reset` takovému spojení neodejde (`offerNotification` vrátí `false`,
    `notify` vrátí chybu). Oznámení dál čeká, dokud se zařízení nepřipojí s verzí 3 nebo
    nevyprší lhůta (kap. 3).
- Zpráva bez boxu má ve verzi 3 **stejné bajty** jako ve verzi 2.

## 2. Box výsledku pozvánky

| Zpráva | Směr | Nové pole | Pravidlo |
|---|---|---|---|
| `invite_done` | tvůrce → relay | `box` (1–256 B), nepovinné | jen spojení verze 3 |
| `invite_result` | relay → příjemce (oznámení) | `box`, nepovinné | jen s `outcome = "done"`; jen spojení verze 3 |
| výsledek `invite_status` | relay → příjemce | `box`, nepovinné | jen s `outcome = "done"`; jen spojení verze 3 |

- Pro relay je box **neprůhledný**: nečte ho, nemění ho a neloguje jeho obsah. Smí logovat
  jen to, že box byl přítomen, případně jeho délku.
- Relay uloží box spolu s výsledkem pozvánky. Doručí ho v `invite_result`, a dokud výsledek
  pozvánky drží, i v každé odpovědi na `invite_status` s `outcome = "done"`. To je záloha pro
  příjemce, kterému oznámení nedošlo (byl offline nebo spojení spadlo).
- Box u jiného výsledku než `done` je chyba obou stran:
  - kódek takovou zprávu nezakóduje ani nedekóduje (`invalid`);
  - `ControlServer::complete` s `invite_box` u jiného výsledku vrátí chybu, stejně jako s boxem
    delším než 256 B (i pro spojení nižší verze, kde se box jinak vynechá).
- Změna proti verzi 2: `invite_box` (v C API relay pole `"box"`) ve výsledku `invite_status` se
  dřív ignoroval; od 10500 se kontroluje a spojení verze 3 se předá.
- Co box obsahuje a jak se ověřuje, určuje aplikace. Typicky jde o druhou polovinu výměny se
  závazkem, ze které si obě strany spočítají krátký kód pro porovnání. Knihovna obsah boxu
  nijak nevykládá.

### Rozhraní

| Vrstva | Odeslání | Příjem |
|---|---|---|
| `ControlClient` | `completeInvite(handle, ByteView box, now_ms)` | `InviteResultReceived::box`, `InviteStatusReceived::box` (`std::optional`) |
| `ControlConnection`, `Device` | `Status completeInvite(const control::InviteHandle& handle, control::ByteView box)` | stejné typy událostí v `Device::Event`, jména `invite_result_received` / `invite_status_received` |
| C API (od `AP_API_VERSION` 10500) | `ap_device_invite_done_box(device, handle, 8, box, size)` | událost `invite_result_received` / `invite_status_received` s polem `"box"` (hex) |
| Python | `Device.invite_done(handle, box=b"…")` | událost `invite_result_received` / `invite_status_received`, čtěte `event.get("box")` (`bytes`, nebo `None`, když box chybí) |
| relay (`ControlServer`) | `InviteDoneCmd::box` | `notify(InviteResult{…, box})`, `CommandResult::invite_box` u `invite_status` |

Kterou variantu volat: s vyjednanou verzí 3 a boxem `completeInvite(handle, box)` /
`ap_device_invite_done_box` / `invite_done(handle, box=…)`; bez boxu (nebo na verzi 2) dosavadní
`completeInvite(handle)` / `ap_device_invite_done`. Záložní dotaz je `queryInviteStatus(handle)` /
`ap_device_invite_status(device, handle, 8)` / `invite_status(handle)`; všechny jen odešlou
požadavek a vrátí chybu odeslání, odpověď přijde jako událost (verzi 3 nepotřebují).

Typy: `InviteHandle` = `std::array<uint8_t, 8>`, `ByteView` = `std::span<const uint8_t>`, `box` v
událostech = `std::optional<std::vector<uint8_t>>`, `user_id` = `std::string` (`"u_"` + 32 hex).
Hodnoty `outcome`: `pending` (jen `invite_status`), `done`, `rejected`, `expired`; v C++
`control::InviteOutcome` (`Pending`, `Done`, `Rejected`, `Expired`), v C API a Pythonu text.
`expires_in` = `uint32_t` sekund (jen u `pending`). `handle` v JSON = hex, 16 znaků.

### Příjemce: výsledek bez boxu

| Situace | Co příjemce vidí | Co dělat |
|---|---|---|
| spojení nemá verzi 3 (relay nebo toto zařízení ji nenabídlo) | `outcome = done`, `box` chybí | verzi spojení zná aplikace z vlastní nabídky a z `ControlClient::protocolVersion()`; bez verze 3 box nikdy nepřijde |
| tvůrce box neposlal (starší aplikace) | `outcome = done`, `box` chybí | rozhodne aplikace (např. výsledek bez porovnání kódu nepřijmout) |
| `outcome` není `done` | `box` chybí vždy | pozvánka neskončila úspěchem |
| oznámení nedošlo (příjemce byl offline) | nic | `queryInviteStatus(handle)`; relay vrátí výsledek i s boxem, dokud výsledek pozvánky drží (box drží stejně dlouho jako výsledek; lhůtu určuje relay) |
| relay výsledek už nedrží (lhůta uplynula) | odpověď na `queryInviteStatus` je `operation_failed` s `operation = invite_status` a chybou `invite_invalid` | pozvánka je pro příjemce ztracená; nová pozvánka |

Chyby při odeslání:

- bez vyjednané verze 3: `Unsupported` (`version_incompatible`), v C API `AP_UNSUPPORTED`;
- prázdný box nebo box delší než 256 B: `InvalidArgument`, v C API `AP_INVALID_ARGUMENT`.

V obou případech se nic neodešle a pozvánka zůstává otevřená: lze ji dokončit bez boxu
(`completeInvite(handle)`), nebo zrušit.

Obsah boxu je čistě věc aplikace; ithaca ho nevykládá a nepředepisuje pro něj žádné primitivum
(primitiva párování zařízení s doménou `ap-pair-commit/1` jsou jen pro párování zařízení).

## 3. Oznámení `contact_account_reset`

```
contact_account_reset = {"type": "contact_account_reset", "user_id": user_id}
```

- Smysl: účet `user_id` si obnovil identitu. Má nový klíč účtu, `user_id` zůstává stejné.
  Zařízení příjemce si kontakt označí. Než mu znovu důvěřuje, musí aplikace nový klíč ověřit
  vlastní cestou.
- **Neověřené tvrzení relay.** Zpráva nenese nový klíč a nic neautorizuje. Smí jen spustit
  označení kontaktu a nové ověření.
- Klient zprávu přijme jen na registrovaném zařízení a jen na spojení verze 3. Když relay pravidla
  nedodrží a pošle data verze 3 spojení nižší verze, klient je ignoruje (box zahodí, oznámení
  nevydá). Zaloguje ji jako
  `contact_account_reset_received` (bez `user_id` – log profilu nenese seznam kontaktů) a vydá událost:
  - `ContactAccountResetReceived{user_id}`; v C API se jmenuje `contact_account_reset_received`
    pro automat a `contact_account_reset` pro `ap_device`;
  - v Pythonu `event.user_id`.
- Zpráva nemá potvrzení, takže může přijít **opakovaně** (například jednou na každé zařízení
  a znovu po výpadku). Opakované oznámení je k nerozeznání od prvního: jediný údaj je `user_id`,
  aplikace podle něj deduplikuje (zpracování musí být idempotentní).

### Povinnosti relay

1. Při obnově účtu si relay vezme seznam kontaktů účtu **dřív**, než smaže jeho hrany kontaktů.
2. Pro každý kontakt uloží čekající oznámení se lhůtou **nejvýš 30 dní**.
3. Online zařízením kontaktu ho pošle hned. Offline zařízení ho dostane po svém příštím `hello`,
   jakmile je spojení registrované (po `session_ready`); dřív `offerNotification` vrátí `false`.
4. Oznámení je doručené, když `offerNotification` vrátí `true`. Relay ho smaže, jakmile ho
   dostala všechna zařízení kontaktu, nebo po vypršení lhůty.
5. Spojení s verzí nižší než 3 oznámení nedostane, ani se mu nezapočítá jako doručené
   (kap. 1).

## 4. Kompatibilita

- Wire formát: verze 2 beze změny (bez boxu stejné bajty).
- C ABI: jen přidává (`ap_device_invite_done_box`, nová pole a událost v JSON).
- C++ API: zdrojově kompatibilní pro pozičně inicializované struktury (nová pole jsou na konci
  s výchozí hodnotou). Varianty `ClientEvent`, `Device::Event` a `Notification` mají novou
  alternativu na konci: vyčerpávající `std::visit` bez obecné větve je potřeba doplnit. C++ ABI
  (velikosti struktur a variant) se mění; stejný precedent jako verze 2.

## 5. Testy

- `tests/ap/control/test_messages_v3.cpp` – kódek: meze boxu, box jen u `done`, stejné bajty
  bez boxu, `contact_account_reset`.
- `tests/ap/control/test_server.cpp` (verze 3) – relay mezi spojeními verze 2 a 3.
- `tests/ap/control/test_flows_v3.cpp` – klient a relay spolu: box ve všech třech zprávách,
  událost a log `contact_account_reset`, protějšek verze 2 z obou stran.
- `python/tests/ap_api/test_device.py` (`test_invite_result_box_and_contact_account_reset_need_version_3`)
  – fasáda přes C API a Python, včetně doručení po příštím `hello`.
