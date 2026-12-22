# ap – řídicí zprávy verze 3: box výsledku pozvánky a oznámení o obnově účtu

Verze 3 řídicích zpráv **jen přidává** dvě věci. Obě slouží aplikacím, které nad `ap` staví
kontakty (pozvánky mezi účty):

1. **box výsledku pozvánky** – tvůrce pozvánky může k `invite_done` přiložit neprůhledná data
   (1–256 B) pro toho, kdo pozvánku přijal; relay je doručí v `invite_result`, a pokud
   oznámení nedošlo, i ve výsledku `invite_status`;
2. **`contact_account_reset`** – relay oznámí bývalým kontaktům účtu, že si účet obnovil identitu
   (nový klíč účtu, stejné `user_id`).

Přehled zpráv: [`../protocols/ap-messages.md`](../protocols/ap-messages.md), kap. 10. Kódek:
`include/ithaca/ap/control/messages.h` (`kControlProtocolVersionInviteNotices = 3`,
`kInviteResultBoxMaxBytes = 256`).

## 1. Vyjednání

- Verze se vyjedná v `hello` jako dosud: relay zvolí nejvyšší verzi, kterou nabídlo zařízení
  i relay (`protocol_versions`). Zařízení verzi 3 zapne tak, že ji nabídne
  (`ControlClient::Config::protocol_versions = {1, 2, 3}`, v C API a Pythonu volba
  `"protocol_versions": [1, 2, 3]`).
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
  - `ControlServer::complete` s `invite_box` u jiného výsledku vrátí chybu.
- Co box obsahuje a jak se ověřuje, určuje aplikace. Typicky jde o druhou polovinu výměny se
  závazkem, ze které si obě strany spočítají krátký kód pro porovnání. Knihovna obsah boxu
  nijak nevykládá.

### Rozhraní

| Vrstva | Odeslání | Příjem |
|---|---|---|
| `ControlClient` | `completeInvite(handle, ByteView box, now_ms)` | `InviteResultReceived::box`, `InviteStatusReceived::box` (`std::optional`) |
| `ControlConnection`, `Device` | `completeInvite(handle, box)` | stejné události (`Device::Event`) |
| C API (od `AP_API_VERSION` 10500) | `ap_device_invite_done_box(device, handle, 8, box, size)` | událost `invite_result` / `invite_status` s polem `"box"` (hex) |
| Python | `Device.invite_done(handle, box=b"…")` | `event.box` (`bytes`) |
| relay (`ControlServer`) | `InviteDoneCmd::box` | `notify(InviteResult{…, box})`, `CommandResult::invite_box` u `invite_status` |

Chyby při odeslání:

- bez vyjednané verze 3: `Unsupported` (`version_incompatible`), v C API `AP_UNSUPPORTED`;
- prázdný box nebo box delší než 256 B: `InvalidArgument`, v C API `AP_INVALID_ARGUMENT`.

## 3. Oznámení `contact_account_reset`

```
contact_account_reset = {"type": "contact_account_reset", "user_id": user_id}
```

- Smysl: účet `user_id` si obnovil identitu. Má nový klíč účtu, `user_id` zůstává stejné.
  Zařízení příjemce si kontakt označí. Než mu znovu důvěřuje, musí aplikace nový klíč ověřit
  vlastní cestou.
- **Neověřené tvrzení relay.** Zpráva nenese nový klíč a nic neautorizuje. Smí jen spustit
  označení kontaktu a nové ověření.
- Klient zprávu přijme jen na registrovaném zařízení. Zaloguje ji jako
  `contact_account_reset_received` (pole `user_id`) a vydá událost:
  - `ContactAccountResetReceived{user_id}`; v C API se jmenuje `contact_account_reset_received`
    pro automat a `contact_account_reset` pro `ap_device`;
  - v Pythonu `event.user_id`.
- Zpráva nemá potvrzení, takže může přijít **opakovaně** (například jednou na každé zařízení
  a znovu po výpadku). Aplikace ji musí zpracovat idempotentně.

### Povinnosti relay

1. Při obnově účtu si relay vezme seznam kontaktů účtu **dřív**, než smaže jeho hrany kontaktů.
2. Pro každý kontakt uloží čekající oznámení se lhůtou **nejvýš 30 dní**.
3. Online zařízením kontaktu ho pošle hned. Offline zařízení ho dostane po svém příštím `hello`.
4. Oznámení je doručené, když `offerNotification` vrátí `true`. Relay ho smaže, jakmile ho
   dostala všechna zařízení kontaktu, nebo po vypršení lhůty.
5. Spojení s verzí nižší než 3 oznámení nedostane, ani se mu nezapočítá jako doručené
   (kap. 1).

## 4. Testy

- `tests/ap/control/test_messages_v3.cpp` – kódek: meze boxu, box jen u `done`, stejné bajty
  bez boxu, `contact_account_reset`.
- `tests/ap/control/test_server.cpp` (verze 3) – relay mezi spojeními verze 2 a 3.
- `tests/ap/control/test_flows_v3.cpp` – klient a relay spolu: box ve všech třech zprávách,
  událost a log `contact_account_reset`, protějšek verze 2 z obou stran.
- `python/tests/ap_api/test_device.py` (`test_invite_result_box_and_contact_account_reset_need_version_3`)
  – fasáda přes C API a Python, včetně doručení po příštím `hello`.
