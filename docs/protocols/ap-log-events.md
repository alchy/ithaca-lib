# ap – katalog událostí logu, verze 1

Všechno, co protokol ap loguje, je **událost z tohoto katalogu** (zákon 9; [`../ap/design.md`](../ap/design.md),
A2). Žádný volný text. Stejný katalog a stejný kodér používá klient i relay, C++ i Python.
Strojově čitelný katalog a zlaté zprávy: `tests/fixtures/ap/log-events.json`.

## 1. Událost v loggeru

Událost je běžný záznam `ithaca::log::Logger` (`LogEntry`):

| Část záznamu | Hodnota |
|---|---|
| kanál (`topic`) | z katalogu: `ap.transport`, `ap.secure`, `ap.identity`, `ap.service`; relay `ap.relay` (provozní log) a `ap.audit` (auditní stopa) |
| úroveň (`sev`) | z katalogu: `DEBUG`, `INFO`, `WARNING`, `ERROR` (`FATAL` se nepoužívá) |
| zpráva (`message`) | kompaktní JSON objekt `{"event":"<jméno>",<pole v pořadí z katalogu>}` |
| čas (`timestamp_us`) | přidává logger; do zprávy nepatří |

- **Stejná událost dá vždy stejnou zprávu.** Každá událost má vždy **všechna** svá pole, v pořadí
  z katalogu; pole, které se nehodí nebo není známé, má `""` (text, id) nebo `0` (číslo).
- Události píše jen vlákno služby L6, v pořadí kroků protokolu. Test si připojí odběratele
  (`addSubscriber`) a posloupnost (kanál, úroveň, zpráva) porovná bajt po bajtu se zlatým souborem.
- **Zpráva se nesmí oříznout** – oříznutý JSON není platný. Nejdelší zpráva katalogu má při
  hodnotách na mezích `maximum_message_bytes` bajtů (viz `log-events.json`), běžně do 450 B.

## 2. Serializace zprávy

- Jeden objekt JSON v UTF-8, **bez mezer** a bez konce řádku; první klíč je `event`, pak pole
  v pořadí z katalogu. Žádné jiné klíče.
- **Text:** v uvozovkách; `"` → `\"`, `\` → `\\`; U+0008, U+000C, U+000A, U+000D, U+0009 →
  `\b`, `\f`, `\n`, `\r`, `\t`; ostatní znaky pod U+0020 → `\u00xx` (hex malými písmeny); vše
  ostatní včetně znaků mimo ASCII a U+007F přímo v UTF-8 (nikdy `\u` pro znaky od U+0020, nikdy
  náhradní páry, `/` se neescapuje). Text delší než **64 znaků Unicode** se před escapováním
  zkrátí na prvních 64.
- **Číslo:** celé nezáporné, desítkově, bez úvodních nul, znaménka a exponentu (0 … 2⁶⁴−1).
- **Logická hodnota:** `true` / `false`. `null`, desetinná čísla, pole a vnořené objekty se
  nepoužívají.

Výsledek je shodný s `json.dumps(…, ensure_ascii=False, separators=(",", ":"))` v Pythonu
a s `nlohmann::ordered_json::dump()` v C++.

Typy polí v katalogu:

| Typ | Zápis |
|---|---|
| `text` | text (pravidla výše) |
| `integer` | číslo |
| `boolean` | logická hodnota |
| `seconds` | číslo – čas v sekundách od epochy (UTC), jak jde ve zprávách protokolu |
| `id16` | 16 bajtů jako 32 hex znaků `0–9A–F` (`session_id`, `registration_id`, `pairing_id`) |
| `id32` | 32 bajtů jako 64 hex znaků `0–9A–F` (`device_id` – stejné znaky jako zobrazený otisk, bez mezer) |
| `fingerprint` | otisk nebo hash, 64 hex znaků `0–9A–F` |
| výčet | text, jen hodnoty z tabulky Výčty |

## 3. Co se nikdy neloguje

- Tajemství, hesla, kódy (TOTP, `registration_code`, párovací kód), tokeny (`session_token`,
  token registrační stránky), klíče (ani veřejné – jen jejich otisky), příkazy `exec` a jejich
  výstup, obsah spojení.
- **E-mail jen zkráceně** (`email_hint`): první znak části před `@`, `***`, `@` a celá doména,
  malými písmeny – `tomas@firma.cz` → `t***@firma.cz`.
- Jména zařízení a účtů OS se nelogují; zařízení se uvádí svým `device_id`.

## 4. Řádek relay

Relay si připojí odběratele a z každého záznamu složí jeden řádek JSON (provozní log na
`stdout` / `stderr`, auditní stopa do úložiště služby):

```
{"time":<ms>,"level":"<úroveň>","component":"<kanál>",<zpráva bez úvodní závorky>
```

- `time` = `timestamp_us` děleno 1000 dolů (milisekundy od epochy, UTC); `level` = úroveň malými
  písmeny (`debug`, `info`, `warning`, `error`); `component` = kanál.
- Za tyto tři klíče se vloží zpráva tak, jak je (od `"event"` dál) – nic se nekóduje znovu.
  Řádek končí `LF`.
- Kanál `ap.audit` jde do auditní stopy realmu a nikam jinam; `ap.relay` do provozního logu.
  Jméno auditní události (`connect`, `register`, …) je v klíči `event`.
- Audit `device_add` s krokem `expired` píše relay jednou za žádost, s `outcome` `expired` a poli
  žádosti (`device_id`, `client_address` a `email_hint` žadatele, `user_id` účtu nebo `""`, `pairing_id`
  žádosti, `limit` `""`). Pole `reason` říká proč: `deadline` = vypršela lhůta žádosti, `replaced` =
  totéž zařízení založilo novou operaci (registraci nebo žádost) a stará skončila, `link_closed` = skončilo
  spojení žadatele u žádosti se závazkem (bez něj ji žadatel nedokončí). U ostatních kroků je `reason` `""`.

## 5. Katalog

Sloupec „Pole“ udává pořadí a typy polí zprávy (za klíčem `event`). Tabulky generuje
`tools/ap/generate.py` z `tools/ap/ap_log_catalog.py`; `--check` hlídá shodu.

Události aplikací nad protokolem (např. vzdálený terminál nebo přenos zpráv) tento katalog
neobsahuje; aplikace je popisuje vlastním katalogem (`events::EventSpec`, [ap_events](../api/ap_events.md))
se stejnými pravidly zápisu a vlastním kanálem.

<!-- BEGIN katalog (generuje tools/ap/generate.py) -->

### Řídicí spojení a datová noha (L1)

Klient. `attempt` počítá pokusy od posledního úspěšného spojení (od 1).

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `control_connecting` | INFO | `ap.transport` | `relay` text, `attempt` integer | začíná pokus o řídicí spojení (`relay` = `host:port`) |
| `control_connected` | INFO | `ap.transport` | `relay` text, `attempt` integer, `proxy` text | WebSocket řídicího spojení je otevřený (`proxy` = `host:port` použité proxy, `none` = napřímo) |
| `control_connect_failed` | WARNING | `ap.transport` | `relay` text, `attempt` integer, `reason` výčet connect_failure | pokus o řídicí spojení selhal |
| `control_retry_scheduled` | INFO | `ap.transport` | `attempt` integer, `delay_seconds` integer | naplánován další pokus; `delay_seconds` je základ 1, 2, 4 … 30 bez náhodné odchylky |
| `control_disconnected` | WARNING | `ap.transport` | `relay` text, `reason` výčet close_reason | řídicí spojení skončilo |
| `leg_connecting` | INFO | `ap.transport` | `session_id` id16, `leg_node` text | otevírá se datová noha |
| `leg_connected` | INFO | `ap.transport` | `session_id` id16, `leg_node` text | noha je otevřená a `session_token` odeslán |
| `leg_connect_failed` | WARNING | `ap.transport` | `session_id` id16, `leg_node` text, `reason` výčet connect_failure | nohu se nepodařilo otevřít |
| `leg_closed` | INFO | `ap.transport` | `session_id` id16, `reason` výčet close_reason | noha skončila |
| `direct_path_used` | INFO | `ap.transport` | `session_id` id16, `address` text | relace jde přímou cestou (`address` = `direct <adresa>:<port>` protějšku) |
| `direct_path_not_used` | INFO | `ap.transport` | `session_id` id16, `reason` výčet direct_reason, `detail` text | relace jde přes relay a `reason` říká proč: `off` (přímá cesta vypnutá), `recent_failure` (nedávný neúspěch s tímto zařízením), `busy` (jiný pokus běží), `helper_refused` / `helper_not_opened` (pomocná relace `direct` se neotevřela), `no_answer` / `no_address` (protějšek neodpověděl nebo nenabídl adresu), `no_path` (žádný průzkum nedostal odpověď), `internal`, `cancelled`; u volaného `not_offered` (volající přímou cestu nenabídl) a `relay_first` (první data přišla po relay); `detail` = krátká anglická věta s čísly |

### Obaly (L2)

Klient. `role` je role v handshaku ap obalu (`init` = volající).

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `relay_handshake_started` | INFO | `ap.secure` | `service_key_fingerprint` fingerprint | odeslána první zpráva obalu relay |
| `relay_handshake_completed` | INFO | `ap.secure` | `service_key_fingerprint` fingerprint, `device_id` id32 | obal relay stojí, ověřovací rámec odeslán |
| `relay_handshake_failed` | ERROR | `ap.secure` | `service_key_fingerprint` fingerprint, `reason` výčet handshake_failure | obal relay selhal |
| `e2e_handshake_started` | INFO | `ap.secure` | `session_id` id16, `role` výčet handshake_role, `peer_device_id` id32 | začíná handshake ap obalu (`peer_device_id` = očekávaný protějšek) |
| `e2e_handshake_completed` | INFO | `ap.secure` | `session_id` id16, `role` výčet handshake_role, `peer_device_id` id32, `protocol_version` integer | protějšek je ověřený (podpis, id, verze, seznam zařízení) |
| `e2e_handshake_failed` | WARNING | `ap.secure` | `session_id` id16, `role` výčet handshake_role, `peer_device_id` id32, `reason` výčet handshake_failure | ap obal selhal, spojení se zavírá bez odpovědi |
| `e2e_closed` | INFO | `ap.secure` | `session_id` id16, `role` výčet handshake_role, `peer_device_id` id32, `reason` výčet close_reason, `clean` boolean | ověřený ap obal skončil; `clean` = řádné zavření zavíracím rámcem (`local` = poslala ho tato strana, `peer` = protějšek), jinak utnutí nebo chyba (`peer` / `network` / `protocol_error` = konec transportu bez zavíracího rámce, `decrypt_failed`) |

### Identita a seznam zařízení (L4)

Klient. `list_hash` = SHA-256 nad `list_bytes`; neznámá hodnota je `0` nebo `""`.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `device_identity_created` | INFO | `ap.identity` | `device_id` id32, `device_class` výčet device_class | po instalaci vznikla identita zařízení |
| `user_key_created` | INFO | `ap.identity` | `user_key_fingerprint` fingerprint | vznikl uživatelský klíč (registrace) |
| `user_key_stored` | INFO | `ap.identity` | `user_key_fingerprint` fingerprint | uživatelský klíč je zamčený dohodovým klíčem čipu a uložený (`ap.user_key.wrapped`) |
| `device_list_signed` | INFO | `ap.identity` | `version` integer, `list_hash` fingerprint, `device_count` integer | zařízení podepsalo novou verzi seznamu |
| `device_list_accepted` | INFO | `ap.identity` | `source` výčet list_source, `version` integer, `list_hash` fingerprint, `device_count` integer | přijat a uložen novější seznam |
| `device_list_unchanged` | DEBUG | `ap.identity` | `source` výčet list_source, `version` integer, `list_hash` fingerprint | přišel seznam shodný s uloženým |
| `device_list_rejected` | WARNING | `ap.identity` | `source` výčet list_source, `version` integer, `list_hash` fingerprint, `reason` výčet list_rejection | seznam odmítnut; nic se nemění |
| `device_list_state_exchanged` | INFO | `ap.identity` | `session_id` id16, `own_version` integer, `peer_version` integer, `action` výčet list_action | výměna stavu seznamu uvnitř ap obalu |

### Řídicí zprávy: hello (L5)

Klient.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `hello_completed` | INFO | `ap.service` | `realm` text, `device_state` výčet device_state, `user_id` text, `protocol_version` integer, `pending_kind` výčet pending_kind, `pending_state` výčet pending_state | relay odpověděl na `hello` |
| `hello_failed` | ERROR | `ap.service` | `realm` text, `error_code` výčet error_code | `hello` skončilo chybou |
| `registration_lost` | WARNING | `ap.service` | `realm` text, `user_id` text | zařízení je místně registrované, ale relay hlásí `unregistered` (účet byl založen znovu) |
| `control_message_rejected` | WARNING | `ap.service` | `reason` výčet message_rejection | přijatá řídicí zpráva je chybná; spojení se zavírá |
| `devices_status_received` | DEBUG | `ap.service` | `device_count` integer, `online_count` integer | přišel `devices_status` |

### Registrace (R1, včetně resetu účtu)

Klient. Reset účtu klient od registrace nerozliší; pozná ho jen relay (audit `account_reset`) a staré zařízení (`registration_lost`).

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `registration_started` | INFO | `ap.service` | `realm` text, `email_hint` text | odesláno `register` |
| `registration_created` | INFO | `ap.service` | `registration_id` id16, `expires_at` seconds | relay registraci založil a poslal e-mail |
| `registration_email_confirmed` | INFO | `ap.service` | `registration_id` id16, `expires_at` seconds | e-mail potvrzen na stránce; běží 5 minut na kód |
| `registration_code_submitted` | INFO | `ap.service` | `registration_id` id16 | odesláno `register_confirm` |
| `registration_code_accepted` | INFO | `ap.service` | `registration_id` id16, `user_id` text | kód z telefonu přijat |
| `registration_completed` | INFO | `ap.service` | `registration_id` id16, `user_id` text, `user_key_fingerprint` fingerprint, `device_list_version` integer | `account_init` přijat, účet je aktivní |
| `registration_failed` | WARNING | `ap.service` | `registration_id` id16, `step` výčet registration_step, `error_code` výčet error_code, `retry_after` integer | krok registrace skončil chybou (`registration_id` u kroku `register` prázdné; `retry_after` 0, když ho chyba nenese) |
| `registration_expired` | WARNING | `ap.service` | `registration_id` id16 | přišlo `register_expired` |
| `registration_cancelled` | INFO | `ap.service` | `registration_id` id16 | uživatel registraci zrušil |

### Přidání zařízení – nové zařízení (R2)

Klient na novém zařízení.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `device_add_started` | INFO | `ap.service` | `realm` text, `email_hint` text | odesláno `device_add_request` |
| `device_add_created` | INFO | `ap.service` | `pairing_id` id16, `expires_at` seconds | relay párování založil |
| `device_add_code_submitted` | INFO | `ap.service` | `pairing_id` id16 | odesláno `device_add_confirm` |
| `device_add_code_accepted` | INFO | `ap.service` | `pairing_id` id16, `user_key_fingerprint` fingerprint | kód z telefonu přijat; z klíče účtu je spočítaný párovací kód |
| `device_add_confirmed` | INFO | `ap.service` | `pairing_id` id16, `user_key_fingerprint` fingerprint | uživatel potvrdil párovací kód na tomto zařízení |
| `device_add_result_received` | INFO | `ap.service` | `pairing_id` id16, `outcome` výčet device_add_outcome | přišlo `device_add_result` |
| `device_add_completed` | INFO | `ap.service` | `pairing_id` id16, `user_id` text, `device_list_version` integer | seznam a uživatelský klíč jsou ověřené a uložené |
| `device_add_discarded` | ERROR | `ap.service` | `pairing_id` id16, `reason` výčet device_add_discard | výsledek přidání zahozen (R2) |
| `device_add_failed` | WARNING | `ap.service` | `pairing_id` id16, `step` výčet device_add_step, `error_code` výčet error_code, `retry_after` integer | krok přidání skončil chybou (`pairing_id` u kroku `request` prázdné) |

### Přidání zařízení – schvalující počítač (R2)

Klient na počítači účtu.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `device_add_pending_received` | INFO | `ap.service` | `pairing_id` id16, `new_device_id` id32, `device_class` výčet device_class, `client_address` text | přišlo `device_add_pending` |
| `device_add_approved` | INFO | `ap.service` | `pairing_id` id16, `new_device_id` id32, `replaced_device_id` id32, `device_list_version` integer | uživatel potvrdil kód; odesláno `device_add_approve` (`replaced_device_id` prázdné, když se nic nenahrazuje) |
| `device_add_rejected` | WARNING | `ap.service` | `pairing_id` id16, `new_device_id` id32, `reason` výčet device_add_rejection | odesláno `device_add_reject` |
| `device_add_approve_failed` | WARNING | `ap.service` | `pairing_id` id16, `error_code` výčet error_code | relay `device_add_approve` nebo `device_add_reject` odmítl |
| `device_add_resolved_received` | INFO | `ap.service` | `pairing_id` id16, `outcome` výčet device_add_outcome, `resolved_by_device_id` id32 | o přidání rozhodl jiný počítač |

### Spojení (R4)

Klient; `connect_*` na volajícím, `incoming_session_*` na cíli.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `connect_requested` | INFO | `ap.service` | `target_device_id` id32, `application` text | odesláno `connect` |
| `connect_accepted` | INFO | `ap.service` | `session_id` id16, `target_device_id` id32, `leg_node` text | relay vydal token nohy |
| `connect_failed` | WARNING | `ap.service` | `target_device_id` id32, `error_code` výčet error_code, `retry_after` integer | `connect` skončilo chybou |
| `incoming_session_received` | INFO | `ap.service` | `session_id` id16, `from_device_id` id32, `application` text, `leg_node` text | přišlo `incoming_session` |
| `incoming_session_refused` | WARNING | `ap.service` | `session_id` id16, `from_device_id` id32, `reason` výčet session_refusal | cíl nohu neotevře |

### Relay – provozní log

Jen to, co nastane dřív, než je znám realm (část S).

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `relay_started` | INFO | `ap.relay` | `node` text, `relay_version` text | uzel běží |
| `compat_requested` | INFO | `ap.relay` | `node` text, `client_address` text, `client_version` text, `compatible` boolean | dotaz `compat` |
| `realms_requested` | INFO | `ap.relay` | `node` text, `client_address` text | dotaz `realms` |
| `request_throttled` | WARNING | `ap.relay` | `node` text, `client_address` text, `limit` výčet throttle_limit | zasáhl limit dřív, než je znám realm (`compat`, `realms`); je-li realm znám, jde omezení do auditu (pole `limit` událostí `register` a `device_add`) |
| `proxy_header_rejected` | ERROR | `ap.relay` | `node` text | požadavek bez platné tajné hlavičky od proxy (nginx) |
| `relay_handshake_rejected` | WARNING | `ap.relay` | `node` text, `client_address` text, `reason` výčet handshake_failure | handshake obalu relay selhal |
| `hello_rejected` | WARNING | `ap.relay` | `node` text, `client_address` text, `device_id` id32, `error_code` výčet error_code | `hello` odmítnuto dřív, než je znám realm |
| `leg_rejected` | WARNING | `ap.relay` | `node` text, `client_address` text, `reason` výčet close_reason | datová noha odmítnuta (`token_invalid`, `pair_timeout`) |

### Relay – auditní stopa realmu

Společná pole v tomto pořadí: `realm`, `node`, `device_id`, `user_id`, `client_address`, `outcome`; pak pole události. Neznámé `device_id` nebo `user_id` je `""`. Události správce (`admin_created`, `admin_login`, `admin_logout`, `write`) mají `realm` = jméno realmu konzole, `user_id` = účet správce a `device_id` prázdné. Pole `limit` je vyplněné jen u výsledku `throttled` (který limit nebo blokace zasáhla), jinak `""`.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `connect` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `device_state` výčet device_state, `ap_version` text, `os_version` text | `hello` vyřízeno |
| `disconnect` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `reason` výčet close_reason | řídicí spojení skončilo |
| `register` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `registration_id` id16, `step` výčet audit_register_step, `email_hint` text, `limit` výčet audit_limit | krok registrace |
| `account_created` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `registration_id` id16 | účet je aktivní (nový) |
| `account_reset` | WARNING | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `registration_id` id16 | účet založen znovu pod stejným e-mailem; starý registr smazán |
| `device_add` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `pairing_id` id16, `step` výčet audit_device_add_step, `email_hint` text, `limit` výčet audit_limit, `reason` výčet audit_device_add_expiry | krok přidání zařízení |
| `device_added` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `pairing_id` id16, `new_device_id` id32, `replaced_device_id` id32, `device_list_version` integer | zařízení přidáno do účtu |
| `device_list_stored` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `version` integer, `list_hash` fingerprint | relay převzal novější seznam |
| `device_list_refused` | WARNING | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `version` integer, `list_hash` fingerprint, `reason` výčet list_rejection | relay seznam odmítl |
| `session_open` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `session_id` id16, `target_device_id` id32, `application` text | `connect` vyřízeno |
| `session_close` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `session_id` id16, `reason` výčet close_reason, `bytes_to_target` integer, `bytes_to_caller` integer | datové nohy skončily; `bytes_to_target` a `bytes_to_caller` jsou bajty přenesené datovou nohou k cíli a k volajícímu; `reason` je i `pair_timeout` (druhá noha nepřišla do 30 s) |
| `email_failed` | WARNING | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `email_kind` výčet email_kind, `email_hint` text | e-mail se nepodařilo odeslat (u registrace dostane zařízení `unavailable` s `retry_after`) |
| `admin_created` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome | účet správce založen z příkazové řádky relay |
| `admin_login` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome | přihlášení správce do konzole |
| `admin_logout` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome | odhlášení správce |
| `write` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `target_realm` text, `setting` výčet write_setting, `value` text | změna nastavení realmu správcem: `target_realm` = měněný realm, `setting` = položka, `value` = nová hodnota |

### Párování se závazkem (verze 2)

Klient. B = nové zařízení, A = schvalující zařízení. Párovací kód (SAS) ani nonce se nikdy nelogují.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `pairing_challenge_sent` | INFO | `ap.service` | `pairing_id` id16, `new_device_id` id32 | A otevřelo žádost a poslalo `device_add_challenge` (relay žádost váže na A) |
| `pairing_challenge_received` | INFO | `ap.service` | `pairing_id` id16 | B dostalo `device_add_challenged` a odhalilo nonce (`device_add_reveal`) |
| `pairing_sas_ready` | INFO | `ap.service` | `pairing_id` id16 | obě nonce jsou známá, závazek sedí a krátký kód je spočítaný (kód se nezapisuje) |
| `pairing_commit_mismatch` | ERROR | `ap.service` | `pairing_id` id16, `new_device_id` id32 | odhalené nonce nesedí se závazkem z žádosti; žádost se zamítá (možný podvrh relay) |
| `pairing_qr_checked` | INFO | `ap.service` | `pairing_id` id16, `outcome` výčet pairing_qr_outcome | A ověřilo naskenovaný QR proti žádosti (`mismatch` = klíče se liší, možný podvrh relay) |
| `device_add_claimed_received` | INFO | `ap.service` | `pairing_id` id16, `claimed_by_device_id` id32 | žádost otevřelo jiné zařízení účtu |

### Offline schránka a push (verze 2)

Klient. Token push a obsah boxů se nikdy nelogují; `from_device_id` je tvrzení relay.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `push_registered` | INFO | `ap.service` | `platform` výčet push_platform, `request_id` integer | relay přijal token push |
| `push_unregistered` | INFO | `ap.service` | `request_id` integer | relay token push zapomněl |
| `mailbox_put_accepted` | INFO | `ap.service` | `item_id` id16, `target_device_id` id32, `size` integer, `request_id` integer | relay uložil box do schránky cílového zařízení |
| `mailbox_fetched` | INFO | `ap.service` | `count` integer, `more` boolean, `request_id` integer | relay vydal položky schránky tohoto zařízení |
| `mailbox_acked` | INFO | `ap.service` | `count` integer, `request_id` integer | relay potvrzené položky smazal |
| `mailbox_available_received` | INFO | `ap.service` | `pending_items` integer | přišlo `mailbox_available` |
| `mailbox_failed` | WARNING | `ap.service` | `operation` výčet mailbox_operation, `error_code` výčet error_code, `retry_after` integer, `request_id` integer | operace schránky nebo push skončila chybou (`mailbox_full` = plná schránka cíle; `request_id` = číslo požadavku spojení, korelace s výsledkem) |

### Relay – audit schránky a push (verze 2)

Společná pole jako v auditní stopě realmu. `push_wake` a `mailbox_expired` píše relay sám (koder `ap_events`); `device_id` je u nich cílové zařízení.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `push_register` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `platform` výčet push_platform | `push_register` vyřízeno (token se nezapisuje) |
| `push_unregister` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome | `push_unregister` vyřízeno |
| `push_wake` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `platform` výčet push_platform, `reason` výčet push_wake_reason | relay poslal zařízení bez řídicího spojení buzení přes push (bez obsahu) |
| `mailbox_put` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `item_id` id16, `target_device_id` id32, `size` integer | `mailbox_put` vyřízeno (`outcome` `mailbox_full` = cíl má plnou schránku) |
| `mailbox_fetch` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `count` integer, `more` boolean | `mailbox_fetch` vyřízeno |
| `mailbox_ack` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `count` integer | `mailbox_ack` vyřízeno |
| `mailbox_expired` | INFO | `ap.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `count` integer | relay smazal položky schránky po uplynutí `expires_at` |

### Párování se závazkem – obrana proti relay (verze 2)

Klient, schvalující zařízení A. Relay není důvěryhodný: zprávy, které by přepsaly stav žádosti, se ignorují nebo vedou k zamítnutí.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `device_add_pending_ignored` | WARNING | `ap.service` | `pairing_id` id16, `new_device_id` id32, `reason` výčet device_add_pending_ignore | `device_add_pending` se nepřijalo: `duplicate` = znovu tatáž žádost (stejné klíče a závazek), `finished` = žádost už skončila, `limit` = zařízení si pamatuje 256 žádostí spojení |
| `pairing_sas_confirmed` | INFO | `ap.service` | `pairing_id` id16 | uživatel na A potvrdil shodu krátkého kódu (`confirmPairingSas`; kód se nezapisuje) |
| `device_add_claimed_ignored` | WARNING | `ap.service` | `pairing_id` id16, `claimed_by_device_id` id32 | `device_add_claimed` k žádosti, kterou otevřelo toto zařízení, se ignoruje (relay ji nesmí zablokovat) |

### Pozvánky a kontakty (verze 3)

Klient. Box výsledku pozvánky ani `user_id` kontaktu z `contact_account_reset` (neověřené tvrzení relay) se nelogují – log profilu nesmí nést seznam kontaktů.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `contact_account_reset_received` | INFO | `ap.service` | – | přišlo `contact_account_reset` (účet kontaktu byl obnoven; jen tvrzení relay) |

### Přidání zařízení – opožděné odpovědi relay

Klient, nové zařízení. Odpověď, která už nepatří probíhajícímu přidání, se zahodí a nehlásí se aplikaci.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `device_add_reply_ignored` | WARNING | `ap.service` | `pairing_id` id16, `reason` výčet device_add_reply_ignore | odpověď relay na `device_add_confirm` se ignoruje: `other_pairing` = patří jinému párování než probíhajícímu, `wrong_step` = přišla mimo krok odeslaného kódu (např. po `discardDeviceAdd`); `pairing_id` = id z požadavku. `stale_request` = odpověď na starší `device_add_request`, kterou `discardDeviceAdd` zahodil a nahradila ji nová žádost (`pairing_id` z odpovědi, u chyby nuly) |

### Přidání zařízení vázané na účet (verze 4)

Klient. B = nové zařízení, A = schvalující zařízení. Účet (realm, user_id) ani podpisy se nelogují.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `device_add_account_sent` | INFO | `ap.service` | `pairing_id` id16, `new_device_id` id32 | A po ověření krátkého kódu poslalo účet zapečetěný pro B (`device_add_account`) |
| `device_add_key_signed` | INFO | `ap.service` | `pairing_id` id16 | B ověřilo podpis účtu uživatelským klíčem z SAS a podepsalo dohodový klíč pro účet (`device_add_signed`) |
| `device_add_signature_received` | INFO | `ap.service` | `pairing_id` id16, `new_device_id` id32 | A ověřilo podpis dohodového klíče B pro vlastní účet; schválení může pokračovat |

### Podezření na podvrh při přidání zařízení (verze 4)

Klient A. Podpis ani účet se nelogují.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `device_add_signature_forged` | ERROR | `ap.service` | `pairing_id` id16, `new_device_id` id32 | podpis dohodového klíče B v `device_add_signature` neplatí pro účet A, ač ho relay měl ověřit; žádost se zamítá (možný podvrh relay, ne běžná chyba zařízení B) |

### Výčty

| Výčet | Hodnoty |
|---|---|
| error_code | `version_incompatible` · `realm_unknown` · `realm_full` · `realm_locked` · `bad_code` · `throttled` · `expired` · `peer_offline` · `already_resolved` · `stale_list` · `not_allowed` · `invalid` · `unknown_type` · `unavailable` · `invite_invalid` · `invite_expired` · `contact_limit` · `mailbox_full` · `group_limit` · `group_member_limit` |
| outcome | `ok` · `email_failed` · `version_incompatible` · `realm_unknown` · `realm_full` · `realm_locked` · `bad_code` · `throttled` · `expired` · `peer_offline` · `already_resolved` · `stale_list` · `not_allowed` · `invalid` · `unknown_type` · `unavailable` · `invite_invalid` · `invite_expired` · `contact_limit` · `mailbox_full` · `group_limit` · `group_member_limit` |
| connect_failure | `dns` · `tcp` · `tls` · `certificate` · `websocket` · `timeout` · `proxy` |
| close_reason | `local` · `peer` · `network` · `keepalive_timeout` · `bye_shutdown` · `bye_replaced` · `bye_revoked` · `bye_invalid` · `bye_expired` · `decrypt_failed` · `protocol_error` · `token_invalid` · `pair_timeout` |
| direct_reason | `off` · `not_eligible` · `recent_failure` · `busy` · `helper_refused` · `helper_not_opened` · `no_answer` · `no_address` · `no_path` · `internal` · `cancelled` · `not_offered` · `relay_first` |
| handshake_role | `init` · `resp` |
| handshake_failure | `message_length` · `decrypt_failed` · `auth_frame_invalid` · `peer_is_self` · `peer_mismatch` · `signature_invalid` · `version_mismatch` · `peer_unknown` · `list_fork` · `list_rejected` · `list_state_invalid` · `closed` · `timeout` |
| device_class | `computer` · `phone` |
| device_state | `unregistered` · `registered` |
| pending_kind | `""` · `registration` · `device_add` |
| pending_state | `""` · `waiting_email` · `waiting_code` · `waiting_account_init` · `waiting_approval` · `approved` · `rejected` |
| list_source | `local` · `relay` · `peer` · `device` |
| list_rejection | `invalid` · `bad_signature` · `wrong_account` · `older` · `fork` · `broken_chain` |
| list_action | `none` · `send` · `receive` |
| registration_step | `register` · `confirm` · `account_init` |
| device_add_step | `request` · `confirm` · `result` · `challenge` · `reveal` · `account` · `signed` |
| device_add_outcome | `approved` · `rejected` · `expired` |
| device_add_discard | `not_confirmed` · `list_rejected` · `user_key_mismatch` · `unwrap_failed` · `commitment_lost` · `reveal_failed` · `sas_failed` · `account_invalid` · `account_mismatch` · `signed_failed` · `link_closed` · `result_unexpected` |
| device_add_rejection | `user_rejected` · `device_id_mismatch` · `key_agreement_signature_invalid` · `pending_conflict` · `commitment_missing` · `sas_failed` |
| session_refusal | `role_client` · `unknown_device` · `self` |
| message_rejection | `invalid` · `unknown_type` · `too_large` · `unexpected_reply` |
| throttle_limit | `compat` · `realms` · `registration_address` · `registration_email` · `device_add_address` · `totp` |
| audit_limit | `""` · `registration_address` · `registration_email` · `device_add_address` · `totp` |
| email_kind | `registration` · `account_reset` · `device_added` |
| audit_register_step | `register` · `email_sent` · `email_confirmed` · `confirm` · `account_init` · `expired` · `cancelled` |
| audit_device_add_step | `request` · `confirm` · `approve` · `reject` · `expired` · `challenge` · `reveal` · `account` · `signed` |
| write_setting | `slots_total` · `locked` |
| pairing_qr_outcome | `match` · `mismatch` · `other_request` · `malformed` · `unsupported` |
| push_platform | `fcm` · `apns` |
| push_wake_reason | `mailbox` · `device_add` · `incoming_session` |
| mailbox_operation | `push_register` · `push_unregister` · `mailbox_put` · `mailbox_fetch` · `mailbox_ack` |
| device_add_pending_ignore | `duplicate` · `finished` · `limit` |
| device_add_reply_ignore | `other_pairing` · `wrong_step` · `stale_request` |
| audit_device_add_expiry | `""` · `deadline` · `replaced` · `link_closed` |

<!-- END katalog -->
