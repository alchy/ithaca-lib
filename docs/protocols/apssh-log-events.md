# apssh – katalog událostí logu, verze 1

Všechno, co protokol apssh loguje, je **událost z tohoto katalogu** (zákon 9; [`../apssh/design.md`](../apssh/design.md),
A2). Žádný volný text. Stejný katalog a stejný kodér používá klient i relay, C++ i Python.
Strojově čitelný katalog a zlaté zprávy: `tests/fixtures/apssh/log-events.json`.

## 1. Událost v loggeru

Událost je běžný záznam `ithaca::log::Logger` (`LogEntry`):

| Část záznamu | Hodnota |
|---|---|
| kanál (`topic`) | z katalogu: `apssh.transport`, `apssh.secure`, `apssh.session`, `apssh.identity`, `apssh.service`; relay `apssh.relay` (provozní log) a `apssh.audit` (auditní stopa) |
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
`stdout` / `stderr`, auditní stopa do Redisu; apssh `docs/spec/design.md`, část S):

```
{"time":<ms>,"level":"<úroveň>","component":"<kanál>",<zpráva bez úvodní závorky>
```

- `time` = `timestamp_us` děleno 1000 dolů (milisekundy od epochy, UTC); `level` = úroveň malými
  písmeny (`debug`, `info`, `warning`, `error`); `component` = kanál.
- Za tyto tři klíče se vloží zpráva tak, jak je (od `"event"` dál) – nic se nekóduje znovu.
  Řádek končí `LF`.
- Kanál `apssh.audit` jde do auditní stopy realmu a nikam jinam; `apssh.relay` do provozního logu.
  Jméno auditní události (`connect`, `register`, …) je v klíči `event`.

## 5. Katalog

Sloupec „Pole“ udává pořadí a typy polí zprávy (za klíčem `event`). Tabulky generuje
`tools/apssh/generate.py` z `tools/apssh/apssh_log_catalog.py`; `--check` hlídá shodu.

<!-- BEGIN katalog (generuje tools/apssh/generate.py) -->

### Řídicí spojení a datová noha (L1)

Klient. `attempt` počítá pokusy od posledního úspěšného spojení (od 1).

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `control_connecting` | INFO | `apssh.transport` | `relay` text, `attempt` integer | začíná pokus o řídicí spojení (`relay` = `host:port`) |
| `control_connected` | INFO | `apssh.transport` | `relay` text, `attempt` integer, `proxy` text | WebSocket řídicího spojení je otevřený (`proxy` = `host:port` použité proxy, `none` = napřímo) |
| `control_connect_failed` | WARNING | `apssh.transport` | `relay` text, `attempt` integer, `reason` výčet connect_failure | pokus o řídicí spojení selhal |
| `control_retry_scheduled` | INFO | `apssh.transport` | `attempt` integer, `delay_seconds` integer | naplánován další pokus; `delay_seconds` je základ 1, 2, 4 … 30 bez náhodné odchylky |
| `control_disconnected` | WARNING | `apssh.transport` | `relay` text, `reason` výčet close_reason | řídicí spojení skončilo |
| `leg_connecting` | INFO | `apssh.transport` | `session_id` id16, `leg_node` text | otevírá se datová noha |
| `leg_connected` | INFO | `apssh.transport` | `session_id` id16, `leg_node` text | noha je otevřená a `session_token` odeslán |
| `leg_connect_failed` | WARNING | `apssh.transport` | `session_id` id16, `leg_node` text, `reason` výčet connect_failure | nohu se nepodařilo otevřít |
| `leg_closed` | INFO | `apssh.transport` | `session_id` id16, `reason` výčet close_reason | noha skončila |

### Obaly (L2)

Klient. `role` je role v handshaku apssh obalu (`init` = volající).

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `relay_handshake_started` | INFO | `apssh.secure` | `service_key_fingerprint` fingerprint | odeslána první zpráva obalu relay |
| `relay_handshake_completed` | INFO | `apssh.secure` | `service_key_fingerprint` fingerprint, `device_id` id32 | obal relay stojí, ověřovací rámec odeslán |
| `relay_handshake_failed` | ERROR | `apssh.secure` | `service_key_fingerprint` fingerprint, `reason` výčet handshake_failure | obal relay selhal |
| `e2e_handshake_started` | INFO | `apssh.secure` | `session_id` id16, `role` výčet handshake_role, `peer_device_id` id32 | začíná handshake apssh obalu (`peer_device_id` = očekávaný protějšek) |
| `e2e_handshake_completed` | INFO | `apssh.secure` | `session_id` id16, `role` výčet handshake_role, `peer_device_id` id32, `protocol_version` integer | protějšek je ověřený (podpis, id, verze, seznam zařízení) |
| `e2e_handshake_failed` | WARNING | `apssh.secure` | `session_id` id16, `role` výčet handshake_role, `peer_device_id` id32, `reason` výčet handshake_failure | apssh obal selhal, spojení se zavírá bez odpovědi |
| `e2e_closed` | INFO | `apssh.secure` | `session_id` id16, `role` výčet handshake_role, `peer_device_id` id32, `reason` výčet close_reason, `clean` boolean | ověřený apssh obal skončil; `clean` = řádné zavření zavíracím rámcem (`local` = poslala ho tato strana, `peer` = protějšek), jinak utnutí nebo chyba (`peer` / `network` / `protocol_error` = konec transportu bez zavíracího rámce, `decrypt_failed`) |

### Identita a seznam zařízení (L4)

Klient. `list_hash` = SHA-256 nad `list_bytes`; neznámá hodnota je `0` nebo `""`.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `device_identity_created` | INFO | `apssh.identity` | `device_id` id32, `device_class` výčet device_class | po instalaci vznikla identita zařízení |
| `user_key_created` | INFO | `apssh.identity` | `user_key_fingerprint` fingerprint | vznikl uživatelský klíč (registrace) |
| `user_key_stored` | INFO | `apssh.identity` | `user_key_fingerprint` fingerprint | uživatelský klíč je zamčený dohodovým klíčem čipu a uložený (`apssh.user_key.wrapped`) |
| `device_list_signed` | INFO | `apssh.identity` | `version` integer, `list_hash` fingerprint, `device_count` integer | zařízení podepsalo novou verzi seznamu |
| `device_list_accepted` | INFO | `apssh.identity` | `source` výčet list_source, `version` integer, `list_hash` fingerprint, `device_count` integer | přijat a uložen novější seznam |
| `device_list_unchanged` | DEBUG | `apssh.identity` | `source` výčet list_source, `version` integer, `list_hash` fingerprint | přišel seznam shodný s uloženým |
| `device_list_rejected` | WARNING | `apssh.identity` | `source` výčet list_source, `version` integer, `list_hash` fingerprint, `reason` výčet list_rejection | seznam odmítnut; nic se nemění |
| `device_list_state_exchanged` | INFO | `apssh.identity` | `session_id` id16, `own_version` integer, `peer_version` integer, `action` výčet list_action | výměna stavu seznamu uvnitř apssh obalu |

### Řídicí zprávy: hello (L5)

Klient.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `hello_completed` | INFO | `apssh.service` | `realm` text, `device_state` výčet device_state, `user_id` text, `protocol_version` integer, `pending_kind` výčet pending_kind, `pending_state` výčet pending_state | relay odpověděl na `hello` |
| `hello_failed` | ERROR | `apssh.service` | `realm` text, `error_code` výčet error_code | `hello` skončilo chybou |
| `registration_lost` | WARNING | `apssh.service` | `realm` text, `user_id` text | zařízení je místně registrované, ale relay hlásí `unregistered` (účet byl založen znovu) |
| `control_message_rejected` | WARNING | `apssh.service` | `reason` výčet message_rejection | přijatá řídicí zpráva je chybná; spojení se zavírá |
| `devices_status_received` | DEBUG | `apssh.service` | `device_count` integer, `online_count` integer | přišel `devices_status` |

### Registrace (R1, včetně resetu účtu)

Klient. Reset účtu klient od registrace nerozliší; pozná ho jen relay (audit `account_reset`) a staré zařízení (`registration_lost`).

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `registration_started` | INFO | `apssh.service` | `realm` text, `email_hint` text | odesláno `register` |
| `registration_created` | INFO | `apssh.service` | `registration_id` id16, `expires_at` seconds | relay registraci založil a poslal e-mail |
| `registration_email_confirmed` | INFO | `apssh.service` | `registration_id` id16, `expires_at` seconds | e-mail potvrzen na stránce; běží 5 minut na kód |
| `registration_code_submitted` | INFO | `apssh.service` | `registration_id` id16 | odesláno `register_confirm` |
| `registration_code_accepted` | INFO | `apssh.service` | `registration_id` id16, `user_id` text | kód z telefonu přijat |
| `registration_completed` | INFO | `apssh.service` | `registration_id` id16, `user_id` text, `user_key_fingerprint` fingerprint, `device_list_version` integer | `account_init` přijat, účet je aktivní |
| `registration_failed` | WARNING | `apssh.service` | `registration_id` id16, `step` výčet registration_step, `error_code` výčet error_code, `retry_after` integer | krok registrace skončil chybou (`registration_id` u kroku `register` prázdné; `retry_after` 0, když ho chyba nenese) |
| `registration_expired` | WARNING | `apssh.service` | `registration_id` id16 | přišlo `register_expired` |
| `registration_cancelled` | INFO | `apssh.service` | `registration_id` id16 | uživatel registraci zrušil |

### Přidání zařízení – nové zařízení (R2)

Klient na novém zařízení.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `device_add_started` | INFO | `apssh.service` | `realm` text, `email_hint` text | odesláno `device_add_request` |
| `device_add_created` | INFO | `apssh.service` | `pairing_id` id16, `expires_at` seconds | relay párování založil |
| `device_add_code_submitted` | INFO | `apssh.service` | `pairing_id` id16 | odesláno `device_add_confirm` |
| `device_add_code_accepted` | INFO | `apssh.service` | `pairing_id` id16, `user_key_fingerprint` fingerprint | kód z telefonu přijat; z klíče účtu je spočítaný párovací kód |
| `device_add_confirmed` | INFO | `apssh.service` | `pairing_id` id16, `user_key_fingerprint` fingerprint | uživatel potvrdil párovací kód na tomto zařízení |
| `device_add_result_received` | INFO | `apssh.service` | `pairing_id` id16, `outcome` výčet device_add_outcome | přišlo `device_add_result` |
| `device_add_completed` | INFO | `apssh.service` | `pairing_id` id16, `user_id` text, `device_list_version` integer | seznam a uživatelský klíč jsou ověřené a uložené |
| `device_add_discarded` | ERROR | `apssh.service` | `pairing_id` id16, `reason` výčet device_add_discard | výsledek přidání zahozen (R2) |
| `device_add_failed` | WARNING | `apssh.service` | `pairing_id` id16, `step` výčet device_add_step, `error_code` výčet error_code, `retry_after` integer | krok přidání skončil chybou (`pairing_id` u kroku `request` prázdné) |

### Přidání zařízení – schvalující počítač (R2)

Klient na počítači účtu.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `device_add_pending_received` | INFO | `apssh.service` | `pairing_id` id16, `new_device_id` id32, `device_class` výčet device_class, `client_address` text | přišlo `device_add_pending` |
| `device_add_approved` | INFO | `apssh.service` | `pairing_id` id16, `new_device_id` id32, `replaced_device_id` id32, `device_list_version` integer | uživatel potvrdil kód; odesláno `device_add_approve` (`replaced_device_id` prázdné, když se nic nenahrazuje) |
| `device_add_rejected` | WARNING | `apssh.service` | `pairing_id` id16, `new_device_id` id32, `reason` výčet device_add_rejection | odesláno `device_add_reject` |
| `device_add_approve_failed` | WARNING | `apssh.service` | `pairing_id` id16, `error_code` výčet error_code | relay `device_add_approve` nebo `device_add_reject` odmítl |
| `device_add_resolved_received` | INFO | `apssh.service` | `pairing_id` id16, `outcome` výčet device_add_outcome, `resolved_by_device_id` id32 | o přidání rozhodl jiný počítač |

### Spojení (R4)

Klient; `connect_*` na volajícím, `incoming_session_*` na cíli.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `connect_requested` | INFO | `apssh.service` | `target_device_id` id32, `application` text | odesláno `connect` |
| `connect_accepted` | INFO | `apssh.service` | `session_id` id16, `target_device_id` id32, `leg_node` text | relay vydal token nohy |
| `connect_failed` | WARNING | `apssh.service` | `target_device_id` id32, `error_code` výčet error_code, `retry_after` integer | `connect` skončilo chybou |
| `incoming_session_received` | INFO | `apssh.service` | `session_id` id16, `from_device_id` id32, `application` text, `leg_node` text | přišlo `incoming_session` |
| `incoming_session_refused` | WARNING | `apssh.service` | `session_id` id16, `from_device_id` id32, `reason` výčet session_refusal | cíl nohu neotevře |

### SSH, přihlášení a kanály (L3)

Klient. `channel` je číslo kanálu SSH na této straně. Příkaz ani jeho výstup se nelogují.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `ssh_started` | INFO | `apssh.session` | `session_id` id16, `role` výčet ssh_role | uvnitř apssh obalu začíná SSH |
| `ssh_authentication_requested` | INFO | `apssh.session` | `session_id` id16, `peer_device_id` id32, `request` výčet ssh_request | cíl rozhodl, co chce: `none` (zařízení má povolení) nebo heslo účtu OS |
| `ssh_authenticated` | INFO | `apssh.session` | `session_id` id16, `peer_device_id` id32, `method` výčet ssh_method | přihlášení uspělo heslem (`password`) nebo povolením (`grant`) |
| `ssh_authentication_failed` | WARNING | `apssh.session` | `session_id` id16, `peer_device_id` id32, `reason` výčet ssh_failure, `attempts_left` integer | přihlášení selhalo |
| `access_granted` | INFO | `apssh.session` | `peer_device_id` id32 | cíl zapsal povolení pro volající zařízení |
| `access_ended` | INFO | `apssh.session` | `peer_device_id` id32, `reason` výčet access_end | povolení skončilo (`access-end@apssh` nebo odvolání na cíli) |
| `access_blocked` | WARNING | `apssh.session` | `peer_device_id` id32, `blocked_until` seconds | tři špatná hesla – blokace 15 minut |
| `channel_opened` | INFO | `apssh.session` | `session_id` id16, `channel` integer, `channel_type` text | otevřen kanál |
| `exec_started` | INFO | `apssh.session` | `session_id` id16, `channel` integer | na kanálu spuštěn příkaz |
| `exec_finished` | INFO | `apssh.session` | `session_id` id16, `channel` integer, `exit_status` integer | příkaz skončil |
| `channel_closed` | INFO | `apssh.session` | `session_id` id16, `channel` integer | kanál zavřen |
| `session_closed` | INFO | `apssh.session` | `session_id` id16, `reason` výčet close_reason | spojení skončilo |

### Relay – provozní log

Jen to, co nastane dřív, než je znám realm (část S).

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `relay_started` | INFO | `apssh.relay` | `node` text, `relay_version` text | uzel běží |
| `compat_requested` | INFO | `apssh.relay` | `node` text, `client_address` text, `client_version` text, `compatible` boolean | dotaz `compat` |
| `realms_requested` | INFO | `apssh.relay` | `node` text, `client_address` text | dotaz `realms` |
| `request_throttled` | WARNING | `apssh.relay` | `node` text, `client_address` text, `limit` výčet throttle_limit | zasáhl limit dřív, než je znám realm (`compat`, `realms`); je-li realm znám, jde omezení do auditu (pole `limit` událostí `register` a `device_add`) |
| `proxy_header_rejected` | ERROR | `apssh.relay` | `node` text | požadavek bez platné hlavičky `X-Apssh-Proxy` |
| `relay_handshake_rejected` | WARNING | `apssh.relay` | `node` text, `client_address` text, `reason` výčet handshake_failure | handshake obalu relay selhal |
| `hello_rejected` | WARNING | `apssh.relay` | `node` text, `client_address` text, `device_id` id32, `error_code` výčet error_code | `hello` odmítnuto dřív, než je znám realm |
| `leg_rejected` | WARNING | `apssh.relay` | `node` text, `client_address` text, `reason` výčet close_reason | datová noha odmítnuta (`token_invalid`, `pair_timeout`) |

### Relay – auditní stopa realmu

Společná pole v tomto pořadí: `realm`, `node`, `device_id`, `user_id`, `client_address`, `outcome`; pak pole události. Neznámé `device_id` nebo `user_id` je `""`. Události správce (`admin_created`, `admin_login`, `admin_logout`, `write`) mají `realm` = jméno realmu konzole, `user_id` = účet správce a `device_id` prázdné. Pole `limit` je vyplněné jen u výsledku `throttled` (který limit nebo blokace zasáhla), jinak `""`.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `connect` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `device_state` výčet device_state, `apssh_version` text, `os_version` text | `hello` vyřízeno |
| `disconnect` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `reason` výčet close_reason | řídicí spojení skončilo |
| `register` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `registration_id` id16, `step` výčet audit_register_step, `email_hint` text, `limit` výčet audit_limit | krok registrace |
| `account_created` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `registration_id` id16 | účet je aktivní (nový) |
| `account_reset` | WARNING | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `registration_id` id16 | účet založen znovu pod stejným e-mailem; starý registr smazán |
| `device_add` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `pairing_id` id16, `step` výčet audit_device_add_step, `email_hint` text, `limit` výčet audit_limit | krok přidání zařízení |
| `device_added` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `pairing_id` id16, `new_device_id` id32, `replaced_device_id` id32, `device_list_version` integer | zařízení přidáno do účtu |
| `device_list_stored` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `version` integer, `list_hash` fingerprint | relay převzal novější seznam |
| `device_list_refused` | WARNING | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `version` integer, `list_hash` fingerprint, `reason` výčet list_rejection | relay seznam odmítl |
| `session_open` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `session_id` id16, `target_device_id` id32, `application` text | `connect` vyřízeno |
| `session_close` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `session_id` id16, `reason` výčet close_reason, `bytes_to_target` integer, `bytes_to_caller` integer | datové nohy skončily; `bytes_to_target` a `bytes_to_caller` jsou bajty přenesené datovou nohou k cíli a k volajícímu; `reason` je i `pair_timeout` (druhá noha nepřišla do 30 s) |
| `email_failed` | WARNING | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `email_kind` výčet email_kind, `email_hint` text | e-mail se nepodařilo odeslat (u registrace dostane zařízení `unavailable` s `retry_after`) |
| `admin_created` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome | účet správce založen z příkazové řádky relay |
| `admin_login` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome | přihlášení správce do konzole |
| `admin_logout` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome | odhlášení správce |
| `write` | INFO | `apssh.audit` | `realm` text, `node` text, `device_id` id32, `user_id` text, `client_address` text, `outcome` výčet outcome, `target_realm` text, `setting` výčet write_setting, `value` text | změna nastavení realmu správcem: `target_realm` = měněný realm, `setting` = položka, `value` = nová hodnota |

### Chat (L7, aplikace chat)

Klient. Text zpráv, poznámka ke stavu ani id konverzace se nelogují.

| Událost | Úroveň | Kanál | Pole (v tomto pořadí) | Kdy |
|---|---|---|---|---|
| `chat_session_opened` | INFO | `apssh.chat` | `peer_device_id` id32, `direction` výčet chat_direction, `protocol_version` integer | relace chatu prošla výměnou `hello` |
| `chat_session_closed` | INFO | `apssh.chat` | `peer_device_id` id32, `reason` výčet chat_close_reason, `by_peer` boolean, `messages_sent` integer, `messages_received` integer | relace chatu skončila; `by_peer` = důvod poslal protějšek |
| `chat_session_refused` | INFO | `apssh.chat` | `peer_device_id` id32, `reason` výčet chat_session_refusal | příchozí relace odmítnuta bez otevření (`peer_device_id` od relay, neověřeno) |
| `chat_frame_refused` | WARNING | `apssh.chat` | `peer_device_id` id32, `reason` výčet chat_refusal | protějšek poslal rámec mimo protokol; relace končí |
| `chat_store_failed` | ERROR | `apssh.chat` | `part` výčet chat_store_part, `reason` výčet chat_store_failure, `quarantined` boolean | čtení nebo zápis úložiště chatu selhal; `quarantined` = složka odložena stranou |

### Výčty

| Výčet | Hodnoty |
|---|---|
| error_code | `version_incompatible` · `realm_unknown` · `realm_full` · `realm_locked` · `bad_code` · `throttled` · `expired` · `peer_offline` · `already_resolved` · `stale_list` · `not_allowed` · `invalid` · `unknown_type` · `unavailable` |
| outcome | `ok` · `email_failed` · `version_incompatible` · `realm_unknown` · `realm_full` · `realm_locked` · `bad_code` · `throttled` · `expired` · `peer_offline` · `already_resolved` · `stale_list` · `not_allowed` · `invalid` · `unknown_type` · `unavailable` |
| connect_failure | `dns` · `tcp` · `tls` · `certificate` · `websocket` · `timeout` · `proxy` |
| close_reason | `local` · `peer` · `network` · `keepalive_timeout` · `bye_shutdown` · `bye_replaced` · `bye_revoked` · `bye_invalid` · `bye_expired` · `decrypt_failed` · `protocol_error` · `token_invalid` · `pair_timeout` |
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
| device_add_step | `request` · `confirm` · `result` |
| device_add_outcome | `approved` · `rejected` · `expired` |
| device_add_discard | `not_confirmed` · `list_rejected` · `user_key_mismatch` · `unwrap_failed` |
| device_add_rejection | `user_rejected` · `device_id_mismatch` · `key_agreement_signature_invalid` |
| session_refusal | `role_client` · `unknown_device` · `self` |
| message_rejection | `invalid` · `unknown_type` · `too_large` · `unexpected_reply` |
| ssh_role | `client` · `server` |
| ssh_request | `none` · `keyboard_interactive` |
| ssh_method | `password` · `grant` |
| ssh_failure | `bad_password` · `blocked` · `policy_denied` · `cancelled` · `account_locked` · `password_expired` · `account_restricted` |
| access_end | `caller_request` · `local_revoke` |
| throttle_limit | `compat` · `realms` · `registration_address` · `registration_email` · `device_add_address` · `totp` |
| audit_limit | `""` · `registration_address` · `registration_email` · `device_add_address` · `totp` |
| email_kind | `registration` · `account_reset` · `device_added` |
| audit_register_step | `register` · `email_sent` · `email_confirmed` · `confirm` · `account_init` · `expired` · `cancelled` |
| audit_device_add_step | `request` · `confirm` · `approve` · `reject` · `expired` |
| write_setting | `slots_total` · `locked` |
| chat_direction | `incoming` · `outgoing` |
| chat_close_reason | `idle` · `shutdown` · `disabled` · `duplicate` · `invalid` · `version_incompatible` · `limit` · `timeout` · `storage` · `network` |
| chat_refusal | `frame_length` · `decode` · `unknown_type` · `field` · `text` · `have_order` · `not_member` · `conversation_kind` · `origin` · `hello_missing` · `hello_repeated` · `hello_identity` · `version` · `sync_repeated` · `time_order` · `rate` |
| chat_session_refusal | `limit` · `not_started` |
| chat_store_part | `key` · `state` · `segment` |
| chat_store_failure | `io` · `format` · `verification` · `unsupported` · `quota` |

<!-- END katalog -->
