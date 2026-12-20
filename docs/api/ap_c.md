# `ap_c` – ploché C API a sdílená knihovna `ap` (komponenta `ap_c`)

Cíl CMake `ithaca::ap_shared` (sdílená knihovna `ap.dll` / `libap.so` /
`libap.dylib`). Staví se jen s volbou `ITHACA_LIB_WITH_AP=ON`. Jediná hlavička:
`include/ithaca/ap/ap_c.h`.

## Účel

Jádro protokolu ap pro jiné jazyky (zákon 8: knihovna jde snadno použít z Pythonu). Sdílená
knihovna obsahuje vrstvy L2, L4 a L5 ([`ap_secure`](ap_secure.md),
[`ap_identity`](ap_identity.md), [`ap_control`](ap_control.md)), kodér logu
([`ap_events`](ap_events.md)), transport L1 a spojení nad sítí
([`ap_transport`](ap_transport.md), [`ap_connection`](ap_connection.md), `net`)
a mbedTLS; navenek vystavuje **jen funkce z `ap_c.h`**.
Nad ní stojí balíček Pythonu [`ithaca.ap`](ap_python.md).

Rozhraní pokrývá: automat zařízení (`ap_client_*`), automat relay (`ap_server_*`), relaci
mezi zařízeními nad datovou nohou (`ap_session_*`), kodér
událostí logu, otisky a párovací kód, softwarové klíče zařízení, klíč služby a čtení front
(události, příkazy, log, otevřené zprávy) – to vše **bez sítě a hodin** – a totéž
**nad skutečnou sítí**: dotaz `compat` (`ap_relay_compat`), řídicí spojení
(`ap_connection_*`) a relaci nad datovou nohou (`ap_session_connection_*`). **Fasáda**
([`ap_device`](ap_device.md)): zařízení s profilem na disku (`ap_device_*`) a jeho relace
(`ap_device_session_*`) – to je rozhraní pro aplikace; vše ostatní zůstává pro relay, testy a nástroje.
Volba `default_realm` v `ap_device_open` určuje realm nového profilu (volí aplikace; bez ní vychozí realm knihovny `ap`). Volba `client_role_applications` v `ap_device_open` určuje aplikace, jejichž příchozí relace
zařízení s rolí `client` přijme (výchozí žádné; knihovna sama žádné jméno aplikace nezná).

**Verze.** Rozhraní `ap_*` začíná řadou **1.0.0** (`AP_API_VERSION` = `10000`).
Funkce konkrétních koncových aplikací (vzdálená správa, chat aj.) v této hlavičce nejsou;
aplikace je může přidat do vlastní sdílené knihovny jako rozšíření níže. Volající přijme knihovnu
se stejným hlavním číslem a aspoň svou verzí (Python `ithaca.ap` to kontroluje).

**Rozšíření v jiné sdílené knihovně** (`include/ithaca/ap/ap_c_extension.h`): aplikace přeloží
zdroje C API (cíl `ithaca::ap_c`, objektová knihovna) spolu se svými funkcemi do vlastní sdílené
knihovny (objekty `ithaca_ap_c`; nic z SSH). Ta exportuje všechna `ap_*` i funkce aplikace; rozšíření dostane `Device` za
`ap_device*` (`deviceOf`), chyby a buffery stejné jako `ap_*` (`guardedCall`, `giveJson`, …) a
vazbu `linkOf`: zavislý objekt se v ní zaregistruje a `ap_device_free` ho zavře dřív, než zařízení
zanikne.

## Pravidla rozhraní

- **Každá funkce vrací kód chyby** (`AP_OK` = 0; hodnoty shodné s `ithaca::ErrorCode`). Text
  poslední chyby vlákna dá `ap_last_error`. Přes hranici nejde žádná výjimka.
- **Objekty jsou neprůhledné ukazatele** (`ap_client`, `ap_server`, `ap_session`,
  `ap_device_keys`, `ap_connection`, `ap_session_connection`);
  uvolňuje je `*_free` (NULL je dovolený).
- **Paměť vrácená knihovnou** je vždy `ap_buffer {data, size}`; uvolňuje ji
  `ap_buffer_free`, která obsah před uvolněním bezpečně vynuluje (`crypto::secureZero`). Při chybě
  zůstane buffer `{NULL, 0}`.
- Bajty se předávají jako (ukazatel, délka), texty jako UTF-8 ukončené nulou. Předání
  `(NULL, size > 0)` je vždy chyba `AP_INVALID_ARGUMENT` (prázdný vstup je `(NULL, 0)` nebo
  `(ptr, 0)`).
- **Složené hodnoty jdou jako JSON** v UTF-8; bajty jsou v něm **hex malými písmeny**. Neznámý
  klíč ve vstupním JSON je chyba (`AP_INVALID_ARGUMENT`).
- **Čas se předává** (`now_ms` = milisekundy od epochy UTC). Automaty (`ap_client_*`,
  `ap_server_*`, `ap_session_*`) nemají hodiny, sokety ani vlákna; bajty nosí volající
  (`receive` / `take_output`).
- Jeden objekt patří jednomu vláknu; různé objekty smějí běžet na různých vláknech.
- **Výjimka: funkce nad sítí** (`ap_relay_compat`, `ap_connection_*`,
  `ap_session_connection_*`). Ty síť, systémové hodiny i vlákno mají: každé spojení vede
  vlastní vlákno knihovny, funkce smí volat víc vláken zároveň (kromě `*_free`) a události se
  čtou s čekáním (`timeout_ms`: 0 = nečeká, < 0 = bez meze). Z vlákna knihovny se do volajícího
  nic nevolá.
- **Verze:** `AP_API_VERSION` = hlavní × 10000 + menší × 100 + oprava (dnes `10100`: doplnění [primitiv](#primitiva) zvedlo menší číslo z `10000`);
  `ap_api_version()` vrací verzi přeložené knihovny. Hlavní číslo roste při změně, která
  rozbije stávající volání; verze 1.1.0 jen přidává (relace, `…_at`, `offer_notification`),
  verze 1.2.0 jen přidává funkce nad sítí.

## Funkce (190)

| Skupina | Funkce |
|---|---|
| obecné | `ap_api_version`, `ap_buffer_free`, `ap_last_error`, `ap_last_error_json`, `ap_error_name` |
| klíče zařízení (SW i HW callbacky) a P-256 | `ap_device_keys_generate`, `ap_device_keys_from_serialized`, `ap_device_keys_from_callbacks` (vtable `ap_device_keys_callbacks` včetně volitelného `delete_keys`; při selhání vytvoření se `destroy` nevolá), `ap_device_keys_serialize_for_tests`, `ap_device_keys_describe`, `ap_device_keys_delete_hardware`, `ap_device_keys_free`, `ap_p256_der_to_raw64` |
| klíč služby | `ap_service_key_generate`, `ap_service_public_key` |
| otisky a seznam | `ap_fingerprint`, `ap_fingerprint_text`, `ap_pairing_code`, `ap_device_list_describe` |
| log | `ap_event_encode`, `ap_relay_line`, `ap_email_hint`, `ap_event_catalog` |
| automat zařízení – život a fronty | `ap_client_create`, `ap_client_free`, `ap_client_receive`, `ap_client_take_output`, `ap_client_tick`, `ap_client_next_wake_ms`, `ap_client_transport_closed`, `ap_client_close`, `ap_client_take_events`, `ap_client_take_log`, `ap_client_take_wire_messages`, `ap_client_state`, `ap_client_push_random` |
| automat zařízení – operace | `ap_client_start_registration`, `ap_client_confirm_registration`, `ap_client_cancel_registration`, `ap_client_start_device_add`, `ap_client_confirm_device_add`, `ap_client_confirm_pairing_code`, `ap_client_discard_device_add`, `ap_client_discard_device_add_at` (s časem volání), `ap_client_approve_device_add`, `ap_client_reject_device_add`, `ap_client_connect`, `ap_client_send_hello`, `ap_client_open_session` (relace z události `connect_accepted` / `incoming_session_received`), `ap_client_accept_peer_device_list` |
| relace mezi zařízeními | `ap_session_create`, `ap_session_free`, `ap_session_receive`, `ap_session_take_output`, `ap_session_tick`, `ap_session_next_wake_ms`, `ap_session_transport_closed`, `ap_session_send`, `ap_session_take_received`, `ap_session_close`, `ap_session_take_events`, `ap_session_take_log`, `ap_session_state`, `ap_session_push_random` |
| automat relay | `ap_server_create`, `ap_server_free`, `ap_server_receive`, `ap_server_take_output`, `ap_server_tick`, `ap_server_next_wake_ms`, `ap_server_transport_closed`, `ap_server_take_commands`, `ap_server_complete`, `ap_server_notify`, `ap_server_offer_notification` (místo chyby vrátí `out_sent` = 0, když spojení oznámení nepřijímá), `ap_server_close`, `ap_server_take_log`, `ap_server_take_wire_messages`, `ap_server_state` |
| s časem volání (1.3.0) | `ap_client_transport_closed_at`, `ap_client_close_at`, `ap_session_transport_closed_at`, `ap_session_close_at`, `ap_server_transport_closed_at`, `ap_server_notify_at`, `ap_server_offer_notification_at`, `ap_server_close_at` – jako funkce bez `_at`, ale s `now_ms`: záznamy logu nesou čas **tohoto** volání (bez něj čas posledního volání, které čas předalo) |
| výstup relace po kusech (1.3.0) | `ap_session_take_output_limited(session, max_bytes, out)` – nejvýš `max_bytes` bajtů (zprávy nohy do 64 KiB) |
| odvolání a přejmenování (1.3.0) | `ap_client_revoke_device`, `ap_client_rename_device`, `ap_connection_revoke_device`, `ap_connection_rename_device` |
| primitiva (`10100`) | `ap_base32_*`, `ap_crockford_*`, `ap_base45_*`, `ap_hmac_sha1`, `ap_hmac_sha512`, `ap_blake2b`, `ap_sha256_stream_*`, `ap_argon2id`, `ap_seal_to_device*`, `ap_verify_key_agreement_signature`, `ap_open_from_device`, `ap_read_private_file`, `ap_shred_file` – viz [Primitiva](#primitiva) |
| nad sítí – compat | `ap_relay_compat` |
| nad sítí – řídicí spojení | `ap_connection_open`, `ap_connection_free`, `ap_connection_close`, `ap_connection_wait_events`, `ap_connection_take_log`, `ap_connection_state`, `ap_connection_reconnect_now`, `ap_connection_start_registration`, `ap_connection_confirm_registration`, `ap_connection_cancel_registration`, `ap_connection_start_device_add`, `ap_connection_confirm_device_add`, `ap_connection_confirm_pairing_code`, `ap_connection_discard_device_add`, `ap_connection_approve_device_add`, `ap_connection_reject_device_add`, `ap_connection_connect`, `ap_connection_send_hello`, `ap_connection_accept_peer_device_list`, `ap_connection_open_session` |
| nad sítí – relace nad nohou | `ap_session_connection_free`, `ap_session_connection_wait`, `ap_session_connection_send`, `ap_session_connection_state`, `ap_session_connection_take_log`, `ap_session_connection_close` |

| **fasáda – zařízení (1.3.0+)** | `ap_device_open`, `ap_device_open_with_keys` (s HW `ap_device_keys_callbacks`), `ap_device_set_primary_pin`, `ap_device_set_secondary_relay`, `ap_device_set_invisible`, `ap_device_set_contact_peers`, `ap_device_delete_hardware_keys`, `ap_device_free`, `ap_device_status`, `ap_device_set_setting`, `ap_device_connect`, `ap_device_wait_connected`, `ap_device_disconnect`, `ap_device_reconnect_now`, `ap_device_wait_events`, `ap_device_register_account`, `ap_device_complete_registration`, `ap_device_cancel_registration`, `ap_device_request_device_add`, `ap_device_confirm_device_add`, `ap_device_confirm_pairing_code`, `ap_device_discard_device_add`, `ap_device_pending_requests`, `ap_device_approve_device_add`, `ap_device_reject_device_add`, `ap_device_devices`, `ap_device_rename`, `ap_device_revoke`, `ap_device_reset_account`, `ap_device_forget_service_key`, `ap_device_invite_create`, `ap_device_invite_cancel`, `ap_device_invite_fetch`, `ap_device_invite_accept`, `ap_device_invite_done`, `ap_device_invite_reject`, `ap_device_invite_status`, `ap_device_contact_remove`, `ap_device_group_edges_sync`, `ap_device_connect_to`, `ap_device_accept_incoming`, `ap_device_reject_incoming`, `ap_device_pending_incoming`, `ap_device_sessions` |
| **fasáda – relace (1.3.0)** | `ap_device_session_free`, `ap_device_session_wait_open`, `ap_device_session_send`, `ap_device_session_receive`, `ap_device_session_state`, `ap_device_session_close` |

Signatury a komentáře jsou v hlavičce; stránka je neopisuje.

### Fasáda

`ap_device_open(options_json)` (a `ap_device_open_with_keys(options_json, callbacks)`) bere
`{"profile", "create", "log", "transport", "reconnect", "default_realm", "client_role_applications", "contact_applications", "primary_service_key_pin", "secondary_relay": {"relay", "service_key"}, "require_service_key_pin", "invisible", "allow_phone_user_key"}`
(vše volitelné; `profile` = složka, jinak `ITHACA_CONFIG_DIR` / výchozí; `log` = log do
`<profil>/ap.log`). `ap_device_status` vrací kromě údajů o profilu, účtu a lince také `"gateway_state"` (`"unconfigured"` · `"connecting"` · `"connected_primary"` · `"connected_secondary"` · `"offline_retrying"` · `"pin_mismatch_mitm"`) a `"invisible"`. Stav, zařízení, žádosti a události jsou JSON podle
[`ap_device`](ap_device.md): události `{"event": "<jméno>", …pole}`; id a kódy jako hex,
kódy k zobrazení mají navíc text ve skupinách pod klíčem `<jméno>_display` (`pairing_code_display`,
`safety_code_display`, `fingerprint_display`). Kódy z telefonu jdou parametrem `const char*` a
knihovna je nikam nezapisuje. `ap_device_session_receive` vrací zvlášť JSON
`{"closed","clean","reason","failure"}` a zvlášť data. Objekty fasády smí volat víc vláken;
`*_free` ne během jiného volání nad stejným objektem.

## Tvary JSON

Jména polí jsou stejná jako v katalogu zpráv a v typech [`ap_control`](ap_control.md).

| Hodnota | Tvar |
|---|---|
| konfigurace zařízení | `{service_key, realm, device_info, account?, protocol_versions?, timing?, record_messages?, random?}` |
| `device_info` | `{device_name, device_class, role, os_account, os_version, ap_version}` |
| `account` (zařízení) | `{user_id, user_public_key, signed_device_list, wrapped_user_key?}` |
| konfigurace relay | `{service_private_key, node, client_address, allow_phone_user_key?, max_devices?, cross_account_applications?, protocol_versions?, timing?, record_messages?, random?}` |
| `timing` | `{ping_interval_ms?, keepalive_timeout_ms?, unregistered_limit_ms?, handshake_timeout_ms?}` (výchozí 25 000 / 60 000 / 2 100 000 / 30 000) |
| konfigurace relace | `{role: "caller" \| "target", session_id, session_token, peer_device_id, leg_node?, account: {user_id, user_public_key, realm, signed_device_list}, protocol_versions?, timing?: {handshake_timeout_ms?}, random?}` – obvykle ji skládá `ap_client_open_session` |
| událost relace | `{"event": jméno, …pole}`: `session_opened` (`peer_device_id`), `session_failed` (`reason` = výčet `handshake_failure`, `transport_reason`), `session_closed` (`reason` = výčet `close_reason`, `clean`), `device_list_changed` (`signed_device_list`, `version`) |
| stav relace | `{state, role, session_id, leg_node, device_id, peer_device_id, device_list_version, signed_device_list, bytes_sent, bytes_received}`; `state`: `handshake`, `open`, `closed` |
| důvod konce transportu | řídicí spojení: `peer`, `network`, `protocol` (transport porušil protokol, např. textová zpráva WebSocketu; ve stavu a v logu `protocol_error`); relace navíc `token_invalid` (kód 4001) a `pair_timeout` (kód 4002) |
| událost zařízení | `{"event": jméno, …pole}`; `hello_completed` nese `pending` (objekt, `id` hex) a navíc `pending_id` (id rozpracované operace samostatně, `""` = žádná); jména: `hello_completed`, `operation_failed`, `registration_created`, `registration_email_confirmed`, `registration_expired`, `registration_cancelled`, `registration_completed`, `device_add_created`, `device_add_code_ready`, `device_add_completed`, `device_add_ended`, `device_add_requested`, `device_add_decided`, `device_add_resolved_elsewhere`, `device_list_changed`, `devices_status_received`, `connect_accepted`, `incoming_session_received`, `connection_closed` |
| příkaz relay | `{"id", "awaits_result", "command": jméno, …pole}`; jména: `lookup_device`, `store_device_list`, `session_ready`, `start_registration`, `verify_registration_code`, `create_account`, `cancel_registration`, `start_device_add`, `verify_device_add_code`, `approve_device_add`, `reject_device_add`, `open_session`, `refresh_presence`, `close_transport`, `invite_create`, `invite_cancel`, `invite_fetch`, `invite_accept`, `invite_done`, `invite_reject`, `invite_status`, `contact_remove`, `group_edges_sync` |
| výsledek příkazu | `{"status", retry_after?, limit?, user_id?, email?, id?, registration_code?, expires_at?, account?, realm_policy?, pending?, user_public_key?, account_reset?, session_token?, leg_node?, handle?, box?, expires_in?, outcome?}`; `status`: `ok`, `invalid`, `not_allowed`, `expired`, `bad_code`, `throttled`, `realm_unknown`, `realm_full`, `realm_locked`, `peer_offline`, `already_resolved`, `stale_list`, `email_failed`, `unavailable`, `invite_invalid`, `invite_expired`, `contact_limit` |
| `account` (výsledek `lookup_device`) | `{user_id, user_public_key, signed_device_list, device_list_hash?}` |
| `realm_policy` (výsledek `lookup_device`) | `{allow_phone_user_key?, max_devices?, cross_account_applications?}` |
| `pending` | `{kind, id, state, expires_at, user_id?, user_public_key?, device_list?, wrapped_user_key?}` |
| oznámení | `{"type": jméno zprávy, …pole podle CDDL}`; `type`: `register_email_confirmed`, `register_expired`, `device_add_pending`, `device_add_result`, `device_add_resolved`, `incoming_session`, `device_list_update`, `devices_status`. Pole `device_list` = hex bajtů `signed_device_list`. `bye` posílá `ap_server_close`. |
| záznam logu | `{timestamp_us, channel, level, message}` – `message` je zakódovaná událost katalogu |
| otevřená zpráva | `{"from": "device" \| "relay", "cbor": hex}` (jen s `record_messages`; obsahuje kódy a tokeny – jen testy) |
| stav zařízení | `{state, close_reason, registered, device_id, user_id, device_list_version, signed_device_list}`; `state`: `handshake`, `hello`, `ready`, `closed` |
| stav relay | `{closed, close_reason, authenticated, hello_done, device_state, device_id, device_signing_key, realm, user_id, device_info}` |

`close_reason` má hodnoty výčtu `close_reason` z katalogu logu a navíc `none` (spojení běží)
a `handshake_failed` (obal relay se nesestavil; důvod je v logu).

Která pole nese který příkaz a který výsledek k němu patří, říká tabulka na stránce
[`ap_control`](ap_control.md) a komentáře v `control_server.h`.

### Log

Jádro píše události do loggeru uvnitř sdílené knihovny (bez konzole a souboru). Záznam se uloží
do fronty toho objektu, nad kterým právě běží volání, a vyzvedne se `ap_client_take_log` /
`ap_server_take_log` / `ap_session_take_log`. Pořadí záznamů = pořadí kroků protokolu.
Volající je zapíše, kam potřebuje (relay: `ap_relay_line` udělá z každého řádek svého logu).

**Čas záznamu** (`timestamp_us`) je čas **předaný voláním**: `now_ms × 1000` toho volání, při
kterém záznam vznikl; u volání bez času (`close`, `transport_closed`, `notify`, …) poslední čas,
který objekt dostal. Systémové hodiny knihovna nečte, takže log je v testech opakovatelný a sedí
s časem volajícího. Jednotka a epocha pole se nezměnily (mikrosekundy od epochy UTC).

**`ap_event_encode`:** pole katalogu typu **text** smí v JSON chybět – zakóduje se jako `""`
(v logu „neznámé“). Díky tomu přidání textového pole do katalogu nerozbije volajícího, který ho
ještě neposílá (např. `write.target_realm`). Pole ostatních typů jsou povinná, neznámé pole je
chyba.

### Spojení nad sítí

```c
ap_buffer compat = {0, 0};
ap_relay_compat("relay.example.org", "0.1.0", NULL, 0, &compat);   /* JSON: compatible, relay_version, minimum_client_version, service_key */

/* config = konfigurace ap_client_create + "relay" (+ volitelne "transport", "reconnect") */
ap_connection* connection = NULL;
ap_connection_open(config_json, config_size, keys, &connection);  /* hned se vrati; spojuje vlakno knihovny */
ap_buffer events = {0, 0};
ap_connection_wait_events(connection, 1000, &events);             /* JSON pole; ceka nejdele 1 s */
ap_connection_start_registration(connection, "tomas@firma.cz");   /* operace jako ap_client_*, bez casu */
ap_connection_close(connection);                                  /* bye, zavreni linky, konec vlakna */
ap_connection_free(connection);
```

| Hodnota | Tvar |
|---|---|
| konfigurace spojení | pole konfigurace zařízení (viz výše) a navíc `relay` (`"relay.example.org"` nebo `"relay.example.org:8443"`), volitelně `transport` a `reconnect`. Pole `random` a `record_messages` se **odmítnou** – patří jen automatu bez sítě (testy) |
| `transport` | `{connect_timeout_ms, open_timeout_ms, test_root}`; `test_root` = certifikát (PEM nebo DER, hex), kterému se má věřit **místo** úložiště systému – **jen pro testy**. Volba, která by ověření certifikátu vypnula, neexistuje (neznámý klíč je chyba) |
| `reconnect` | `{enabled, first_delay_ms, max_delay_ms}`; výchozí zapnuto, 1 s až 30 s |
| události spojení | události automatu (jako `ap_client_take_events`) a události linky: `link_connecting {attempt}`, `link_opened {attempt, description}`, `link_connect_failed {attempt, reason, detail}` (`reason`: `dns`, `tcp`, `tls`, `certificate`, `websocket`, `timeout`), `link_closed {cause, code, reason, detail}`, `retry_scheduled {attempt, delay_ms}`, `connection_stopped` (poslední) |
| stav spojení | `{relay, link, attempt, state, close_reason, registered, device_id, user_id, device_list_version, signed_device_list}`; `link`: `connecting`, `open`, `waiting`, `stopped` |
| stav relace nad nohou | `{state, role, session_id, leg_node, device_id, peer_device_id, bytes_sent, bytes_received, stopped}` |

- Operace `ap_connection_*` selžou hned kódem `AP_IO`, když linka právě není otevřená
  (neukládají se na později).
- `ap_connection_open_session` bere událost `connect_accepted` nebo
  `incoming_session_received` tak, jak ji vrátil `wait_events`, a vrátí relaci s vlastním vláknem;
  `ap_session_connection_wait` dá naráz události (JSON) i přijatá data (bajty),
  `ap_session_connection_send` čeká při zahlcené lince (zpětný tlak).
- Klíče zařízení (`ap_device_keys`) musí spojení i jeho relace **přežít**.
- **Log** spojení (`ap_connection_take_log`, `ap_session_connection_take_log`) má
  `timestamp_us` ze **systémových hodin** – spojení běží ve skutečném čase.
- Chování (opakování po výpadku, zpětný tlak, kódy zavření nohy) popisuje
  [`ap_connection`](ap_connection.md).

### Relace mezi zařízeními

```c
/* udalost connect_accepted (volajici) nebo incoming_session_received (cil) tak, jak ji vratil take_events */
ap_session* session = NULL;
ap_client_open_session(client, event_json, event_size, now_ms, &session);
ap_buffer out = {0, 0};
ap_session_take_output(session, &out);     /* prvni vystup = presne 32 B tokenu: prvni zprava WebSocketu nohy */
/* … dalsi vystupy jsou proud; bajty z nohy: ap_session_receive(session, data, size, now_ms) … */
/* po udalosti session_opened: ap_session_send / ap_session_take_received */
ap_session_close(session);                 /* zaviraci ramec; vyzvednout take_output a zavrit WebSocket */
ap_session_free(session);
```

Relace na automatu řídicího spojení nezávisí (má vlastní kopii seznamu), smí běžet na jiném
vlákně a přežije `ap_client_free`. Novější seznam od protějšku (`device_list_changed`) patří
uložit a předat `ap_client_accept_peer_device_list`.

## Primitiva

Od verze 1.1.0 (`AP_API_VERSION` 10100) C API zpřístupňuje i primitiva pod protokolem pro
aplikace a jiné jazyky. Chování, meze a chyby jsou stejné jako u funkcí C++, které volají
([core](core.md#kódování-textu-base32-crockford-base32-base45), [crypto](crypto.md#doplňky-hmac-sha1512-sha-256-po-částech-blake2b-argon2id),
[io](io.md#soukromý-soubor-čtení-a-skartace), [ap_secure](ap_secure.md#zapečetění-pro-zařízení-sealtodevice-openfromdevice));
z Pythonu je volá `ithaca.ap.primitives` ([ap_python](ap_python.md#12-primitiva-pod-protokolem-ithacaapprimitives)).

| Funkce | C++ pod ní |
|---|---|
| `ap_base32_encode(data, size, padding, out_text)`, `ap_base32_decode(text, text_size, padding, out_data)` | `core::base32Encode/Decode`; `padding` 1 = `Required`, 0 = `None` |
| `ap_crockford_encode(data, size, out_text)`, `ap_crockford_decode(text, text_size, human, out_data)` | `core::crockfordEncode/Decode`; `human` 1 = `CrockfordInput::Human` |
| `ap_base45_encode(data, size, out_text)`, `ap_base45_decode(text, text_size, out_data)` | `core::base45Encode/Decode` |
| `ap_hmac_sha1(key, key_size, data, size, out_mac)`, `ap_hmac_sha512(…)` | `crypto::hmacSha1/hmacSha512` |
| `ap_blake2b(key, key_size, data, size, output_size, out_digest)` | `crypto::blake2bKeyed` (`key_size` 0 = bez klíče) |
| `ap_sha256_stream_create(&stream)`, `ap_sha256_stream_update(stream, data, size)`, `ap_sha256_stream_finish(stream, out_digest)`, `ap_sha256_stream_reset(stream)`, `ap_sha256_stream_free(stream)` | `crypto::Sha256Stream`; jeden objekt v jednu chvíli jen jedno vlákno (střídání se synchronizací smí) |
| `ap_argon2id(password, password_size, salt, salt_size, secret, secret_size, associated_data, associated_data_size, memory_kib, iterations, parallelism, output_size, out_key)` | `crypto::argon2idWithSecret` (prázdné `secret` a AAD = `argon2id`) |
| `ap_seal_to_device_overhead_bytes()` | `secure::kSealToDeviceOverheadBytes` (82) |
| `ap_seal_to_device(plaintext, size, associated_data, size, recipient_device_id, 32, key_agreement_key, 65, out_sealed)` | `secure::sealToDevice` |
| `ap_verify_key_agreement_signature(signing_key, 65, key_agreement_key, 65, signature, 64)` | `secure::verifyKeyAgreementSignature` (před zapečetěním) |
| `ap_open_from_device(keys, sealed, size, associated_data, size, out_plaintext)` | `secure::openFromDevice` |
| `ap_read_private_file(path, max_size, out_data)`, `ap_shred_file(path)` | `io::readPrivateFile`, `io::shredFile` (cesta UTF-8) |

- Výstupy jdou do `ap_buffer` (text bez koncové nuly, `size` = délka); uvolní je `ap_buffer_free`,
  která paměť **před uvolněním vynuluje** – platí i pro klíč z `ap_argon2id`, otevřená data z
  `ap_open_from_device` a obsah z `ap_read_private_file`. Tajné vstupy knihovna kopíruje jen do
  paměti, kterou po použití vynuluje.
- Návratové kódy jako u ostatních funkcí (`AP_OK`, `AP_INVALID_ARGUMENT`, `AP_NOT_FOUND`, `AP_IO`,
  `AP_FORMAT`, `AP_DEVICE`, `AP_INTERNAL`, `AP_VERIFICATION_FAILED`); které funkce vrací který, je u funkce
  C++ (odkazy výše). Vstupní ukazatel smí být `NULL`, když je jeho délka 0. Text chyby (`ap_last_error(&text)`,
  bez koncové nuly; pomocná `print_ap_error` z příkladů viz [crypto](crypto.md)) neobsahuje tajemství ani dekódovaná data.

Příklady v C jsou i u jednotlivých funkcí na stránkách C++.

```c
#include <ithaca/ap/ap_c.h>
#include <stdio.h>

ap_buffer key = {0};
if (ap_argon2id(pin, pin_size, salt, 16, NULL, 0, NULL, 0, 19456, 2, 1, 32, &key) != AP_OK) {
    print_ap_error("argon2id");
    return 1;
}
/* … použít key.data, key.size … */
ap_buffer_free(&key);   /* vynuluje a uvolní */
```

## Závislosti

- Uvnitř: `core`, `log`, [`crypto`](crypto.md), [`net`](net.md), `ap_codec`, `ap_events`,
  `ap_secure`, `ap_identity`, `ap_control`, `ap_transport`, `ap_connection`,
  nlohmann/json, mbedTLS – vše přilinkované staticky a **neexportované**.
- Systémové knihovny: Windows `bcrypt`, `crypt32`, `ws2_32`; macOS `Security.framework`,
  `CoreFoundation`; Linux jen libc a vlákna.
- Připojení z CMake: `target_link_libraries(muj-cil PRIVATE ithaca::ap_shared)`,
  `#include <ithaca/ap/ap_c.h>`. Kdo linkuje jádro staticky do vlastního programu
  a hlavičku používá bez sdílené knihovny, definuje `AP_STATIC`.

## Sestavení a instalace

- Soubor vzniká v **`<build>/ap/`** (`build-win/ap/ap.dll`, `build-linux/ap/libap.so`,
  `build-mac/ap/libap.dylib`) – stejné místo pro všechny generátory.
- **Export:** Windows `__declspec(dllexport)` z makra `AP_API` (žádný soubor `.def`); Linux
  skrytá viditelnost, `--exclude-libs,ALL` a seznam exportů linkeru (jen `ap_*`); macOS skrytá viditelnost a seznam exportů
  `_ap_*`. Statické cíle knihovny se překládají jako kód nezávislý na umístění
  (`ITHACA_LIB_POSITION_INDEPENDENT_CODE`, výchozí `ON`).
- **Instalace** knihovny a hlavičky (mimo výchozí instalaci):
  `cmake --install <build> --component ap --prefix <kam>` → `bin/` nebo `lib/` a
  `include/ithaca/ap/ap_c.h`.

## Vlákna a real-time

Nic není `RT-SAFE`. Text poslední chyby je uložený pro každé vlákno zvlášť. Logger uvnitř
knihovny má vlastní vlákno pro zápis; do protokolu nezasahuje. Každé `ap_connection`
a `ap_session_connection` má jedno vlastní vlákno; `*_free` na ně počká.

## Příklad

```c
#include <ithaca/ap/ap_c.h>

ap_server* connection = NULL;
const char* config = "{\"service_private_key\":\"…64 hex…\",\"node\":\"1\",\"client_address\":\"198.51.100.24\"}";
if (ap_server_create((const uint8_t*)config, strlen(config), now_ms, &connection) != AP_OK) {
    ap_buffer text = {0, 0};
    ap_last_error(&text);          /* text chyby tohoto vlákna */
    ap_buffer_free(&text);
}
ap_server_receive(connection, data, size, now_ms);     /* bajty ze sítě */
ap_buffer commands = {0, 0};
ap_server_take_commands(connection, &commands);        /* JSON pole příkazů */
/* … relay odpoví: ap_server_complete(connection, id, result_json, result_size, now_ms) … */
ap_buffer_free(&commands);
ap_server_free(connection);
```

## Testy

| Test | Co ověřuje |
|---|---|
| `test_ap_c_api` | proti sdílené knihovně: hlavička jde přeložit čistým C (`header_check.c`), verze, jména chyb, NULL argumenty, chyba nechá text a žádný objekt, chat (id konverzací a rámce proti vektorům, nadbytečný klíč, služba nad profilem: zapnutí, nastavení, předání událostí), handshake a `hello` mezi oběma automaty, fronty logu a čas záznamu z volání, `offer_notification`, `pending_id`, důvod `protocol`, chyby založení relace; funkce nad sítí: NULL a špatné argumenty, volba vypínající ověření certifikátu se odmítne, spojení na zavřený port (události, log, stav, operace s `AP_IO`), zavření a uvolnění |
| `test_ap_python` | celé rozhraní přes Python: seznam funkcí hlavičky = funkce v knihovně = funkce použité balíčkem; na Linuxu a macOS i to, že knihovna neexportuje nic dalšího (`nm`); toky proti vektorům – viz [`ap_python`](ap_python.md) |

## Hooky

Žádné.

## Co zatím chybí

- Cesta přes HTTP proxy a přímá cesta
  ([`ap_transport`](ap_transport.md#co-zatím-chybí)).
- Skutečný čip (TPM, Secure Enclave): klíče zařízení jsou zatím softwarové (v profilu v souboru
  jen pro uživatele). Místní IPC ke službě na pozadí.
- Balíček wheel; dnes se knihovna hledá ve složce sestavení ([`ap_python`](ap_python.md)).
