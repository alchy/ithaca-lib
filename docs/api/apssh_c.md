# `apssh_c` – ploché C API a sdílená knihovna `apssh` (komponenta `apssh_c`)

Cíl CMake `ithaca::apssh_shared` (sdílená knihovna `apssh.dll` / `libapssh.so` /
`libapssh.dylib`). Staví se jen s volbou `ITHACA_LIB_WITH_APSSH=ON`. Jediná hlavička:
`include/ithaca/apssh/apssh_c.h`.

## Účel

Jádro protokolu apssh pro jiné jazyky (zákon 8: knihovna jde snadno použít z Pythonu). Sdílená
knihovna obsahuje vrstvy L2, L4 a L5 ([`apssh_secure`](apssh_secure.md),
[`apssh_identity`](apssh_identity.md), [`apssh_control`](apssh_control.md)), kodér logu
([`apssh_events`](apssh_events.md)), transport L1 a spojení nad sítí
([`apssh_transport`](apssh_transport.md), [`apssh_connection`](apssh_connection.md), `net`)
a mbedTLS; navenek vystavuje **jen funkce z `apssh_c.h`**.
Nad ní stojí balíček Pythonu [`apssh`](apssh_python.md).

Rozhraní pokrývá: automat zařízení (`apssh_client_*`), automat relay (`apssh_server_*`), relaci
mezi zařízeními nad datovou nohou (`apssh_session_*`), kodér
událostí logu, otisky a párovací kód, softwarové klíče zařízení, klíč služby a čtení front
(události, příkazy, log, otevřené zprávy) – to vše **bez sítě a hodin** – a od verze 1.2.0 totéž
**nad skutečnou sítí**: dotaz `compat` (`apssh_relay_compat`), řídicí spojení
(`apssh_connection_*`) a relaci nad datovou nohou (`apssh_session_connection_*`). Od verze
**1.3.0** přibyla **fasáda** ([`apssh_device`](apssh_device.md)): zařízení s profilem na disku
(`apssh_device_*`) a jeho relace (`apssh_device_session_*`) – to je rozhraní pro aplikace; vše
ostatní zůstává pro relay, testy a nástroje. Verze 1.3.0 jen přidává, nic nemění.
Od verze **1.4.0** přibyl **vzdálený přístup** ([`apssh_access`](apssh_access.md)): příkaz na jiném
zařízení účtu (`apssh_device_exec`) a služba cíle (`apssh_access_service_*`) – SSH uvnitř relace
mezi zařízeními. Verze 1.4.0 jen přidává. Knihovna sestavená bez SSH
(`ITHACA_LIB_WITH_APSSH_SSH=OFF`, výchozí – tak ji staví relay) má všechny funkce také, jen vracejí
`APSSH_UNSUPPORTED` a `apssh_access_available()` vrací 0.
Od verze **1.5.0** přibyl **chat** mezi zařízeními účtu ([`apssh_chat`](apssh_chat.md)):
`apssh_chat_*`. Verze 1.5.0 jen přidává; událost `operation_failed` u operace `connect` nese navíc
`target_device_id` a `application`.

## Pravidla rozhraní

- **Každá funkce vrací kód chyby** (`APSSH_OK` = 0; hodnoty shodné s `ithaca::ErrorCode`). Text
  poslední chyby vlákna dá `apssh_last_error`. Přes hranici nejde žádná výjimka.
- **Objekty jsou neprůhledné ukazatele** (`apssh_client`, `apssh_server`, `apssh_session`,
  `apssh_device_keys`, `apssh_connection`, `apssh_session_connection`);
  uvolňuje je `*_free` (NULL je dovolený).
- **Paměť vrácená knihovnou** je vždy `apssh_buffer {data, size}`; uvolňuje ji
  `apssh_buffer_free`. Při chybě zůstane buffer `{NULL, 0}`.
- Bajty se předávají jako (ukazatel, délka), texty jako UTF-8 ukončené nulou.
- **Složené hodnoty jdou jako JSON** v UTF-8; bajty jsou v něm **hex malými písmeny**. Neznámý
  klíč ve vstupním JSON je chyba (`APSSH_INVALID_ARGUMENT`).
- **Čas se předává** (`now_ms` = milisekundy od epochy UTC). Automaty (`apssh_client_*`,
  `apssh_server_*`, `apssh_session_*`) nemají hodiny, sokety ani vlákna; bajty nosí volající
  (`receive` / `take_output`).
- Jeden objekt patří jednomu vláknu; různé objekty smějí běžet na různých vláknech.
- **Výjimka: funkce nad sítí** (`apssh_relay_compat`, `apssh_connection_*`,
  `apssh_session_connection_*`). Ty síť, systémové hodiny i vlákno mají: každé spojení vede
  vlastní vlákno knihovny, funkce smí volat víc vláken zároveň (kromě `*_free`) a události se
  čtou s čekáním (`timeout_ms`: 0 = nečeká, < 0 = bez meze). Z vlákna knihovny se do volajícího
  nic nevolá.
- **Verze:** `APSSH_API_VERSION` = hlavní × 10000 + menší × 100 + oprava (dnes `10200`);
  `apssh_api_version()` vrací verzi přeložené knihovny. Hlavní číslo roste při změně, která
  rozbije stávající volání; verze 1.1.0 jen přidává (relace, `…_at`, `offer_notification`),
  verze 1.2.0 jen přidává funkce nad sítí.

## Funkce (184)

| Skupina | Funkce |
|---|---|
| obecné | `apssh_api_version`, `apssh_buffer_free`, `apssh_last_error`, `apssh_error_name` |
| klíče zařízení (softwarové) | `apssh_device_keys_generate`, `apssh_device_keys_from_serialized`, `apssh_device_keys_serialize_for_tests`, `apssh_device_keys_describe`, `apssh_device_keys_free` |
| klíč služby | `apssh_service_key_generate`, `apssh_service_public_key` |
| otisky a seznam | `apssh_fingerprint`, `apssh_fingerprint_text`, `apssh_pairing_code`, `apssh_device_list_describe` |
| log | `apssh_event_encode`, `apssh_relay_line`, `apssh_email_hint`, `apssh_event_catalog` |
| automat zařízení – život a fronty | `apssh_client_create`, `apssh_client_free`, `apssh_client_receive`, `apssh_client_take_output`, `apssh_client_tick`, `apssh_client_next_wake_ms`, `apssh_client_transport_closed`, `apssh_client_close`, `apssh_client_take_events`, `apssh_client_take_log`, `apssh_client_take_wire_messages`, `apssh_client_state`, `apssh_client_push_random` |
| automat zařízení – operace | `apssh_client_start_registration`, `apssh_client_confirm_registration`, `apssh_client_cancel_registration`, `apssh_client_start_device_add`, `apssh_client_confirm_device_add`, `apssh_client_confirm_pairing_code`, `apssh_client_discard_device_add`, `apssh_client_discard_device_add_at` (s časem volání), `apssh_client_approve_device_add`, `apssh_client_reject_device_add`, `apssh_client_connect`, `apssh_client_send_hello`, `apssh_client_open_session` (relace z události `connect_accepted` / `incoming_session_received`), `apssh_client_accept_peer_device_list` |
| relace mezi zařízeními | `apssh_session_create`, `apssh_session_free`, `apssh_session_receive`, `apssh_session_take_output`, `apssh_session_tick`, `apssh_session_next_wake_ms`, `apssh_session_transport_closed`, `apssh_session_send`, `apssh_session_take_received`, `apssh_session_close`, `apssh_session_take_events`, `apssh_session_take_log`, `apssh_session_state`, `apssh_session_push_random` |
| automat relay | `apssh_server_create`, `apssh_server_free`, `apssh_server_receive`, `apssh_server_take_output`, `apssh_server_tick`, `apssh_server_next_wake_ms`, `apssh_server_transport_closed`, `apssh_server_take_commands`, `apssh_server_complete`, `apssh_server_notify`, `apssh_server_offer_notification` (místo chyby vrátí `out_sent` = 0, když spojení oznámení nepřijímá), `apssh_server_close`, `apssh_server_take_log`, `apssh_server_take_wire_messages`, `apssh_server_state` |
| s časem volání (1.3.0) | `apssh_client_transport_closed_at`, `apssh_client_close_at`, `apssh_session_transport_closed_at`, `apssh_session_close_at`, `apssh_server_transport_closed_at`, `apssh_server_notify_at`, `apssh_server_offer_notification_at`, `apssh_server_close_at` – jako funkce bez `_at`, ale s `now_ms`: záznamy logu nesou čas **tohoto** volání (bez něj čas posledního volání, které čas předalo) |
| výstup relace po kusech (1.3.0) | `apssh_session_take_output_limited(session, max_bytes, out)` – nejvýš `max_bytes` bajtů (zprávy nohy do 64 KiB) |
| odvolání a přejmenování (1.3.0) | `apssh_client_revoke_device`, `apssh_client_rename_device`, `apssh_connection_revoke_device`, `apssh_connection_rename_device` |
| nad sítí – compat | `apssh_relay_compat` |
| nad sítí – řídicí spojení | `apssh_connection_open`, `apssh_connection_free`, `apssh_connection_close`, `apssh_connection_wait_events`, `apssh_connection_take_log`, `apssh_connection_state`, `apssh_connection_reconnect_now`, `apssh_connection_start_registration`, `apssh_connection_confirm_registration`, `apssh_connection_cancel_registration`, `apssh_connection_start_device_add`, `apssh_connection_confirm_device_add`, `apssh_connection_confirm_pairing_code`, `apssh_connection_discard_device_add`, `apssh_connection_approve_device_add`, `apssh_connection_reject_device_add`, `apssh_connection_connect`, `apssh_connection_send_hello`, `apssh_connection_accept_peer_device_list`, `apssh_connection_open_session` |
| nad sítí – relace nad nohou | `apssh_session_connection_free`, `apssh_session_connection_wait`, `apssh_session_connection_send`, `apssh_session_connection_state`, `apssh_session_connection_take_log`, `apssh_session_connection_close` |

| **fasáda – zařízení (1.3.0)** | `apssh_device_open`, `apssh_device_free`, `apssh_device_status`, `apssh_device_set_setting`, `apssh_device_connect`, `apssh_device_wait_connected`, `apssh_device_disconnect`, `apssh_device_reconnect_now`, `apssh_device_wait_events`, `apssh_device_register_account`, `apssh_device_complete_registration`, `apssh_device_cancel_registration`, `apssh_device_request_device_add`, `apssh_device_confirm_device_add`, `apssh_device_confirm_pairing_code`, `apssh_device_discard_device_add`, `apssh_device_pending_requests`, `apssh_device_approve_device_add`, `apssh_device_reject_device_add`, `apssh_device_devices`, `apssh_device_rename`, `apssh_device_revoke`, `apssh_device_reset_account`, `apssh_device_forget_service_key`, `apssh_device_connect_to`, `apssh_device_accept_incoming`, `apssh_device_reject_incoming`, `apssh_device_pending_incoming`, `apssh_device_sessions` |
| **fasáda – relace (1.3.0)** | `apssh_device_session_free`, `apssh_device_session_wait_open`, `apssh_device_session_send`, `apssh_device_session_receive`, `apssh_device_session_state`, `apssh_device_session_close` |
| **vzdálený přístup – cíl (1.4.0)** | `apssh_access_available`, `apssh_access_service_open`, `apssh_access_service_open_for_tests` (jen testy), `apssh_access_service_free`, `apssh_access_service_info`, `apssh_access_service_set_allow_exec`, `apssh_access_service_accept`, `apssh_access_service_grants`, `apssh_access_service_revoke`, `apssh_access_service_revoke_all` |
| **vzdálený přístup – volající (1.4.0)** | `apssh_device_exec`, `apssh_device_end_access` |
| **chat – služba (1.5.0)** | `apssh_chat_open`, `apssh_chat_free`, `apssh_chat_start`, `apssh_chat_close`, `apssh_chat_settings`, `apssh_chat_set_enabled`, `apssh_chat_set_visibility`, `apssh_chat_set_presence`, `apssh_chat_accept`, `apssh_chat_wake`, `apssh_chat_handle_device_event`, `apssh_chat_conversations`, `apssh_chat_history`, `apssh_chat_send`, `apssh_chat_mark_read`, `apssh_chat_delete_conversation`, `apssh_chat_set_typing`, `apssh_chat_peers`, `apssh_chat_wait_events` |
| **chat – bez sítě (1.5.0)** | `apssh_chat_conversation_id`, `apssh_chat_frame_encode`, `apssh_chat_frame_decode` |

Signatury a komentáře jsou v hlavičce; stránka je neopisuje.

### Fasáda

`apssh_device_open(options_json)` bere `{"profile", "create", "log", "transport", "reconnect"}`
(vše volitelné; `profile` = složka, jinak `ITHACA_CONFIG_DIR` / výchozí; `log` = log do
`<profil>/apssh.log`). Stav, zařízení, žádosti a události jsou JSON podle
[`apssh_device`](apssh_device.md): události `{"event": "<jméno>", …pole}`; id a kódy jako hex,
kódy k zobrazení mají navíc text ve skupinách pod klíčem `<jméno>_display` (`pairing_code_display`,
`safety_code_display`, `fingerprint_display`). Kódy z telefonu jdou parametrem `const char*` a
knihovna je nikam nezapisuje. `apssh_device_session_receive` vrací zvlášť JSON
`{"closed","clean","reason","failure"}` a zvlášť data. Objekty fasády smí volat víc vláken;
`*_free` ne během jiného volání nad stejným objektem.

### Vzdálený přístup

Cíl: `apssh_access_service_open(device, options_json)` s `{"allow_exec", "failure_delay_ms",
"max_failures", "block_seconds", "max_connections"}` (vše volitelné; **`allow_exec` je výchozí
`false`** – cíl pak každý příkaz odmítne). U události `incoming_session` s `"application":"apssh"`
aplikace zavolá `apssh_access_service_accept(service, session_id)`; relaci pak obslouží vlákno
služby. `apssh_access_service_info` → `{"account","host_key_fingerprint","allow_exec","verifier",
"verifier_available","verifier_test_only","connections"}`, `apssh_access_service_grants` →
`[{"device_id","granted_at_ms"}]`. Službu uvolni dřív než zařízení.

Volající: `apssh_device_exec(device, device_id, request_json, input, password, …)` s
`{"command", "timeout_ms", "connect_timeout_ms", "max_output_bytes"}` blokuje do konce příkazu
a vrací zvlášť JSON
`{"exit_status","exit_signal","used_password","host_key_fingerprint","output_truncated"}`
(`exit_status` je `null`, když cíl kód neposlal), zvlášť bajty stdout a stderr. Výstup se drží
v paměti jen do meze `max_output_bytes` (stdout a stderr dohromady; výchozí 16 MiB, `0` = bez
meze): co se nevejde, se zahodí, `output_truncated` je `true`, příkaz doběhne a jeho kód platí.

**Heslo** jde jen parametrem `password` (ukazatel + délka, smí být NULL) – nikdy v JSON. Použije se
jen když ho cíl chce, a jen jednou: jedno volání = nejvýš jeden pokus. Knihovna ho drží v paměti,
kterou po použití nuluje, a nikam ho nepíše. Aplikace volá nejdřív bez hesla; chybu
`VERIFICATION_FAILED` s textem končícím `password_required` bere jako pokyn zeptat se uživatele.

| Kód | Konec textu `apssh_last_error` | Význam |
|---|---|---|
| `APSSH_UNSUPPORTED` | `policy_denied` | cíl vzdálené příkazy nepovoluje |
| `APSSH_UNSUPPORTED` | `verifier_unavailable` | cíl heslo neumí ověřit |
| `APSSH_VERIFICATION_FAILED` | `password_required` | cíl chce heslo a žádné nebylo předáno |
| `APSSH_VERIFICATION_FAILED` | `bad_password` | heslo cíl odmítl (třetí špatné = blokace) |
| `APSSH_VERIFICATION_FAILED` | `host_key_mismatch` | SSH se prokázalo jiným klíčem než ověřená relace |
| `APSSH_BUSY` | `blocked:<sekund>` | příliš mnoho špatných hesel |

`apssh_access_service_open_for_tests` je **jen pro testy**: heslo neověřuje operační systém, přijme
se přesně předané testovací heslo (služba hlásí `"verifier_test_only": true`). Žádný program ji
nevolá; existuje, aby testy nikdy nepotřebovaly skutečné heslo účtu.

### Chat

`apssh_chat_open(device, options_json)` bere `{"idle_close_ms","poll_ms","connect_timeout_ms",
"retry_first_ms","retry_max_ms","max_sessions","max_queued_events","store_directory","memory_store"}`
(vše volitelné, neznámý klíč = `INVALID_ARGUMENT`). Aplikace předá **každou** událost zařízení nejdřív
`apssh_chat_handle_device_event(chat, event_json, &handled)`; `handled` = 1 znamená, že událost
patřila chatu (příchozí relace `chat`, selhání jeho `connect`) a dál se nezpracuje. Zprávy jsou
`{"conversation_id","origin_device_id","stream","seq","sent_at_ms","received_at_ms","arrival","text","own"}`
(historie navíc `delivered_to`, `recipients`), události chatu `{"event": "message_added" | "message_delivered" |
"presence_changed" | "typing_changed" | "peer_link_changed" | "conversation_changed" | "storage_failed" |
"events_dropped", …}`. `apssh_chat_conversation_id("self", user_id, NULL, 0, NULL, 0)` nebo
`("device", NULL, a, 32, b, 32)` vrací 16 B id; `apssh_chat_frame_encode` / `_decode` převádí rámec mezi
JSON (tvar v [`apssh-chat.md`](../protocols/apssh-chat.md), kap. 9) a tělem CBOR bez 2 B délky. Službu
uvolni dřív než zařízení.

## Tvary JSON

Jména polí jsou stejná jako v katalogu zpráv a v typech [`apssh_control`](apssh_control.md).

| Hodnota | Tvar |
|---|---|
| konfigurace zařízení | `{service_key, realm, device_info, account?, protocol_versions?, timing?, record_messages?, random?}` |
| `device_info` | `{device_name, device_class, role, os_account, os_version, apssh_version}` |
| `account` (zařízení) | `{user_id, user_public_key, signed_device_list, wrapped_user_key?}` |
| konfigurace relay | `{service_private_key, node, client_address, protocol_versions?, timing?, record_messages?, random?}` |
| `timing` | `{ping_interval_ms?, keepalive_timeout_ms?, unregistered_limit_ms?, handshake_timeout_ms?}` (výchozí 25 000 / 60 000 / 2 100 000 / 30 000) |
| konfigurace relace | `{role: "caller" \| "target", session_id, session_token, peer_device_id, leg_node?, account: {user_id, user_public_key, realm, signed_device_list}, protocol_versions?, timing?: {handshake_timeout_ms?}, random?}` – obvykle ji skládá `apssh_client_open_session` |
| událost relace | `{"event": jméno, …pole}`: `session_opened` (`peer_device_id`), `session_failed` (`reason` = výčet `handshake_failure`, `transport_reason`), `session_closed` (`reason` = výčet `close_reason`, `clean`), `device_list_changed` (`signed_device_list`, `version`) |
| stav relace | `{state, role, session_id, leg_node, device_id, peer_device_id, device_list_version, signed_device_list, bytes_sent, bytes_received}`; `state`: `handshake`, `open`, `closed` |
| důvod konce transportu | řídicí spojení: `peer`, `network`, `protocol` (transport porušil protokol, např. textová zpráva WebSocketu; ve stavu a v logu `protocol_error`); relace navíc `token_invalid` (kód 4001) a `pair_timeout` (kód 4002) |
| událost zařízení | `{"event": jméno, …pole}`; `hello_completed` nese `pending` (objekt, `id` hex) a navíc `pending_id` (id rozpracované operace samostatně, `""` = žádná); jména: `hello_completed`, `operation_failed`, `registration_created`, `registration_email_confirmed`, `registration_expired`, `registration_cancelled`, `registration_completed`, `device_add_created`, `device_add_code_ready`, `device_add_completed`, `device_add_ended`, `device_add_requested`, `device_add_decided`, `device_add_resolved_elsewhere`, `device_list_changed`, `devices_status_received`, `connect_accepted`, `incoming_session_received`, `connection_closed` |
| příkaz relay | `{"id", "awaits_result", "command": jméno, …pole}`; jména: `lookup_device`, `store_device_list`, `session_ready`, `start_registration`, `verify_registration_code`, `create_account`, `cancel_registration`, `start_device_add`, `verify_device_add_code`, `approve_device_add`, `reject_device_add`, `open_session`, `refresh_presence`, `close_transport` |
| výsledek příkazu | `{"status", retry_after?, limit?, user_id?, email?, id?, registration_code?, expires_at?, account?, pending?, user_public_key?, account_reset?, session_token?, leg_node?}`; `status`: `ok`, `invalid`, `not_allowed`, `expired`, `bad_code`, `throttled`, `realm_unknown`, `realm_full`, `realm_locked`, `peer_offline`, `already_resolved`, `stale_list`, `email_failed`, `unavailable` |
| `account` (výsledek `lookup_device`) | `{user_id, user_public_key, signed_device_list}` |
| `pending` | `{kind, id, state, expires_at, user_id?, user_public_key?, device_list?, wrapped_user_key?}` |
| oznámení | `{"type": jméno zprávy, …pole podle CDDL}`; `type`: `register_email_confirmed`, `register_expired`, `device_add_pending`, `device_add_result`, `device_add_resolved`, `incoming_session`, `device_list_update`, `devices_status`. Pole `device_list` = hex bajtů `signed_device_list`. `bye` posílá `apssh_server_close`. |
| záznam logu | `{timestamp_us, channel, level, message}` – `message` je zakódovaná událost katalogu |
| otevřená zpráva | `{"from": "device" \| "relay", "cbor": hex}` (jen s `record_messages`; obsahuje kódy a tokeny – jen testy) |
| stav zařízení | `{state, close_reason, registered, device_id, user_id, device_list_version, signed_device_list}`; `state`: `handshake`, `hello`, `ready`, `closed` |
| stav relay | `{closed, close_reason, authenticated, hello_done, device_state, device_id, device_signing_key, realm, user_id, device_info}` |

`close_reason` má hodnoty výčtu `close_reason` z katalogu logu a navíc `none` (spojení běží)
a `handshake_failed` (obal relay se nesestavil; důvod je v logu).

Která pole nese který příkaz a který výsledek k němu patří, říká tabulka na stránce
[`apssh_control`](apssh_control.md) a komentáře v `control_server.h`.

### Log

Jádro píše události do loggeru uvnitř sdílené knihovny (bez konzole a souboru). Záznam se uloží
do fronty toho objektu, nad kterým právě běží volání, a vyzvedne se `apssh_client_take_log` /
`apssh_server_take_log` / `apssh_session_take_log`. Pořadí záznamů = pořadí kroků protokolu.
Volající je zapíše, kam potřebuje (relay: `apssh_relay_line` udělá z každého řádek svého logu).

**Čas záznamu** (`timestamp_us`) je čas **předaný voláním**: `now_ms × 1000` toho volání, při
kterém záznam vznikl; u volání bez času (`close`, `transport_closed`, `notify`, …) poslední čas,
který objekt dostal. Systémové hodiny knihovna nečte, takže log je v testech opakovatelný a sedí
s časem volajícího. Jednotka a epocha pole se nezměnily (mikrosekundy od epochy UTC).

**`apssh_event_encode`:** pole katalogu typu **text** smí v JSON chybět – zakóduje se jako `""`
(v logu „neznámé“). Díky tomu přidání textového pole do katalogu nerozbije volajícího, který ho
ještě neposílá (např. `write.target_realm`). Pole ostatních typů jsou povinná, neznámé pole je
chyba.

### Spojení nad sítí

```c
apssh_buffer compat = {0, 0};
apssh_relay_compat("relay.example.org", "0.1.0", NULL, 0, &compat);   /* JSON: compatible, relay_version, minimum_client_version, service_key */

/* config = konfigurace apssh_client_create + "relay" (+ volitelne "transport", "reconnect") */
apssh_connection* connection = NULL;
apssh_connection_open(config_json, config_size, keys, &connection);  /* hned se vrati; spojuje vlakno knihovny */
apssh_buffer events = {0, 0};
apssh_connection_wait_events(connection, 1000, &events);             /* JSON pole; ceka nejdele 1 s */
apssh_connection_start_registration(connection, "tomas@firma.cz");   /* operace jako apssh_client_*, bez casu */
apssh_connection_close(connection);                                  /* bye, zavreni linky, konec vlakna */
apssh_connection_free(connection);
```

| Hodnota | Tvar |
|---|---|
| konfigurace spojení | pole konfigurace zařízení (viz výše) a navíc `relay` (`"relay.example.org"` nebo `"relay.example.org:8443"`), volitelně `transport` a `reconnect`. Pole `random` a `record_messages` se **odmítnou** – patří jen automatu bez sítě (testy) |
| `transport` | `{connect_timeout_ms, open_timeout_ms, test_root}`; `test_root` = certifikát (PEM nebo DER, hex), kterému se má věřit **místo** úložiště systému – **jen pro testy**. Volba, která by ověření certifikátu vypnula, neexistuje (neznámý klíč je chyba) |
| `reconnect` | `{enabled, first_delay_ms, max_delay_ms}`; výchozí zapnuto, 1 s až 30 s |
| události spojení | události automatu (jako `apssh_client_take_events`) a události linky: `link_connecting {attempt}`, `link_opened {attempt, description}`, `link_connect_failed {attempt, reason, detail}` (`reason`: `dns`, `tcp`, `tls`, `certificate`, `websocket`, `timeout`), `link_closed {cause, code, reason, detail}`, `retry_scheduled {attempt, delay_ms}`, `connection_stopped` (poslední) |
| stav spojení | `{relay, link, attempt, state, close_reason, registered, device_id, user_id, device_list_version, signed_device_list}`; `link`: `connecting`, `open`, `waiting`, `stopped` |
| stav relace nad nohou | `{state, role, session_id, leg_node, device_id, peer_device_id, bytes_sent, bytes_received, stopped}` |

- Operace `apssh_connection_*` selžou hned kódem `APSSH_IO`, když linka právě není otevřená
  (neukládají se na později).
- `apssh_connection_open_session` bere událost `connect_accepted` nebo
  `incoming_session_received` tak, jak ji vrátil `wait_events`, a vrátí relaci s vlastním vláknem;
  `apssh_session_connection_wait` dá naráz události (JSON) i přijatá data (bajty),
  `apssh_session_connection_send` čeká při zahlcené lince (zpětný tlak).
- Klíče zařízení (`apssh_device_keys`) musí spojení i jeho relace **přežít**.
- **Log** spojení (`apssh_connection_take_log`, `apssh_session_connection_take_log`) má
  `timestamp_us` ze **systémových hodin** – spojení běží ve skutečném čase.
- Chování (opakování po výpadku, zpětný tlak, kódy zavření nohy) popisuje
  [`apssh_connection`](apssh_connection.md).

### Relace mezi zařízeními

```c
/* udalost connect_accepted (volajici) nebo incoming_session_received (cil) tak, jak ji vratil take_events */
apssh_session* session = NULL;
apssh_client_open_session(client, event_json, event_size, now_ms, &session);
apssh_buffer out = {0, 0};
apssh_session_take_output(session, &out);     /* prvni vystup = presne 32 B tokenu: prvni zprava WebSocketu nohy */
/* … dalsi vystupy jsou proud; bajty z nohy: apssh_session_receive(session, data, size, now_ms) … */
/* po udalosti session_opened: apssh_session_send / apssh_session_take_received */
apssh_session_close(session);                 /* zaviraci ramec; vyzvednout take_output a zavrit WebSocket */
apssh_session_free(session);
```

Relace na automatu řídicího spojení nezávisí (má vlastní kopii seznamu), smí běžet na jiném
vlákně a přežije `apssh_client_free`. Novější seznam od protějšku (`device_list_changed`) patří
uložit a předat `apssh_client_accept_peer_device_list`.

## Závislosti

- Uvnitř: `core`, `log`, [`crypto`](crypto.md), [`net`](net.md), `apssh_codec`, `apssh_events`,
  `apssh_secure`, `apssh_identity`, `apssh_control`, `apssh_transport`, `apssh_connection`,
  nlohmann/json, mbedTLS – vše přilinkované staticky a **neexportované**.
- S `ITHACA_LIB_WITH_APSSH_SSH=ON` navíc `apssh_access`, `apssh_ssh`, `osauth` a **libssh**
  (LGPL-2.1) – také staticky a neexportované; knihovna `apssh` zůstává jediný soubor. Kdo ji
  takto šíří, přikládá text licence libssh a odkaz na zdroje, viz
  [third_party](third_party.md#libssh). Systém: Windows `advapi32`, `secur32`, `iphlpapi`; Linux
  `libpam` (je-li při sestavení).
- Systémové knihovny: Windows `bcrypt`, `crypt32`, `ws2_32`; macOS `Security.framework`,
  `CoreFoundation`; Linux jen libc a vlákna.
- Připojení z CMake: `target_link_libraries(muj-cil PRIVATE ithaca::apssh_shared)`,
  `#include <ithaca/apssh/apssh_c.h>`. Kdo linkuje jádro staticky do vlastního programu
  a hlavičku používá bez sdílené knihovny, definuje `APSSH_STATIC`.

## Sestavení a instalace

- Soubor vzniká v **`<build>/apssh/`** (`build-win/apssh/apssh.dll`, `build-linux/apssh/libapssh.so`,
  `build-mac/apssh/libapssh.dylib`) – stejné místo pro všechny generátory.
- **Export:** Windows `__declspec(dllexport)` z makra `APSSH_API` (žádný soubor `.def`); Linux
  skrytá viditelnost, `--exclude-libs,ALL` a seznam exportů linkeru (jen `apssh_*`); macOS skrytá viditelnost a seznam exportů
  `_apssh_*`. Statické cíle knihovny se překládají jako kód nezávislý na umístění
  (`ITHACA_LIB_POSITION_INDEPENDENT_CODE`, výchozí `ON`).
- **Instalace** knihovny a hlavičky (mimo výchozí instalaci):
  `cmake --install <build> --component apssh --prefix <kam>` → `bin/` nebo `lib/` a
  `include/ithaca/apssh/apssh_c.h`.

## Vlákna a real-time

Nic není `RT-SAFE`. Text poslední chyby je uložený pro každé vlákno zvlášť. Logger uvnitř
knihovny má vlastní vlákno pro zápis; do protokolu nezasahuje. Každé `apssh_connection`
a `apssh_session_connection` má jedno vlastní vlákno; `*_free` na ně počká.

## Příklad

```c
#include <ithaca/apssh/apssh_c.h>

apssh_server* connection = NULL;
const char* config = "{\"service_private_key\":\"…64 hex…\",\"node\":\"1\",\"client_address\":\"198.51.100.24\"}";
if (apssh_server_create((const uint8_t*)config, strlen(config), now_ms, &connection) != APSSH_OK) {
    apssh_buffer text = {0, 0};
    apssh_last_error(&text);          /* text chyby tohoto vlákna */
    apssh_buffer_free(&text);
}
apssh_server_receive(connection, data, size, now_ms);     /* bajty ze sítě */
apssh_buffer commands = {0, 0};
apssh_server_take_commands(connection, &commands);        /* JSON pole příkazů */
/* … relay odpoví: apssh_server_complete(connection, id, result_json, result_size, now_ms) … */
apssh_buffer_free(&commands);
apssh_server_free(connection);
```

## Testy

| Test | Co ověřuje |
|---|---|
| `test_apssh_c_api` | proti sdílené knihovně: hlavička jde přeložit čistým C (`header_check.c`), verze, jména chyb, NULL argumenty, chyba nechá text a žádný objekt, funkce vzdáleného přístupu (NULL → `INVALID_ARGUMENT`, bez SSH v sestavení `UNSUPPORTED`), chat (id konverzací a rámce proti vektorům, nadbytečný klíč, služba nad profilem: zapnutí, nastavení, předání událostí), handshake a `hello` mezi oběma automaty, fronty logu a čas záznamu z volání, `offer_notification`, `pending_id`, důvod `protocol`, chyby založení relace; funkce nad sítí: NULL a špatné argumenty, volba vypínající ověření certifikátu se odmítne, spojení na zavřený port (události, log, stav, operace s `APSSH_IO`), zavření a uvolnění |
| `test_apssh_python` | vzdálený přístup celý (viz [`apssh_access`](apssh_access.md#testy)); celé rozhraní přes Python: seznam funkcí hlavičky = funkce v knihovně = funkce použité balíčkem; na Linuxu a macOS i to, že knihovna neexportuje nic dalšího (`nm`); toky proti vektorům – viz [`apssh_python`](apssh_python.md) |

## Hooky

Žádné.

## Co zatím chybí

- Shell s terminálem a přenos souborů nad SSH (dnes jen `exec`). Cesta přes HTTP proxy a přímá cesta
  ([`apssh_transport`](apssh_transport.md#co-zatím-chybí)).
- Skutečný čip (TPM, Secure Enclave): klíče zařízení jsou zatím softwarové (v profilu v souboru
  jen pro uživatele). Místní IPC ke službě na pozadí.
- Balíček wheel; dnes se knihovna hledá ve složce sestavení ([`apssh_python`](apssh_python.md)).
