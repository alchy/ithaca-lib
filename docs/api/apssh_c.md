# `apssh_c` – ploché C API a sdílená knihovna `apssh` (komponenta `apssh_c`)

Cíl CMake `ithaca::apssh_shared` (sdílená knihovna `apssh.dll` / `libapssh.so` /
`libapssh.dylib`). Staví se jen s volbou `ITHACA_LIB_WITH_APSSH=ON`. Jediná hlavička:
`include/ithaca/apssh/apssh_c.h`.

## Účel

Jádro protokolu apssh pro jiné jazyky (zákon 8: knihovna jde snadno použít z Pythonu). Sdílená
knihovna obsahuje vrstvy L2, L4 a L5 ([`apssh_secure`](apssh_secure.md),
[`apssh_identity`](apssh_identity.md), [`apssh_control`](apssh_control.md)), kodér logu
([`apssh_events`](apssh_events.md)) a mbedTLS; navenek vystavuje **jen funkce z `apssh_c.h`**.
Nad ní stojí balíček Pythonu [`apssh`](apssh_python.md).

Rozhraní pokrývá: automat zařízení (`apssh_client_*`), automat relay (`apssh_server_*`), kodér
událostí logu, otisky a párovací kód, softwarové klíče zařízení, klíč služby a čtení front
(události, příkazy, log, otevřené zprávy).

## Pravidla rozhraní

- **Každá funkce vrací kód chyby** (`APSSH_OK` = 0; hodnoty shodné s `ithaca::ErrorCode`). Text
  poslední chyby vlákna dá `apssh_last_error`. Přes hranici nejde žádná výjimka.
- **Objekty jsou neprůhledné ukazatele** (`apssh_client`, `apssh_server`, `apssh_device_keys`);
  uvolňuje je `*_free` (NULL je dovolený).
- **Paměť vrácená knihovnou** je vždy `apssh_buffer {data, size}`; uvolňuje ji
  `apssh_buffer_free`. Při chybě zůstane buffer `{NULL, 0}`.
- Bajty se předávají jako (ukazatel, délka), texty jako UTF-8 ukončené nulou.
- **Složené hodnoty jdou jako JSON** v UTF-8; bajty jsou v něm **hex malými písmeny**. Neznámý
  klíč ve vstupním JSON je chyba (`APSSH_INVALID_ARGUMENT`).
- **Čas se předává** (`now_ms` = milisekundy od epochy UTC). Knihovna nemá hodiny, sokety ani
  vlákna protokolu; bajty nosí volající (`receive` / `take_output`).
- Jeden objekt patří jednomu vláknu; různé objekty smějí běžet na různých vláknech.
- **Verze:** `APSSH_API_VERSION` = hlavní × 10000 + menší × 100 + oprava (dnes `10000`);
  `apssh_api_version()` vrací verzi přeložené knihovny. Hlavní číslo roste při změně, která
  rozbije stávající volání.

## Funkce (57)

| Skupina | Funkce |
|---|---|
| obecné | `apssh_api_version`, `apssh_buffer_free`, `apssh_last_error`, `apssh_error_name` |
| klíče zařízení (softwarové) | `apssh_device_keys_generate`, `apssh_device_keys_from_serialized`, `apssh_device_keys_serialize_for_tests`, `apssh_device_keys_describe`, `apssh_device_keys_free` |
| klíč služby | `apssh_service_key_generate`, `apssh_service_public_key` |
| otisky a seznam | `apssh_fingerprint`, `apssh_fingerprint_text`, `apssh_pairing_code`, `apssh_device_list_describe` |
| log | `apssh_event_encode`, `apssh_relay_line`, `apssh_email_hint`, `apssh_event_catalog` |
| automat zařízení – život a fronty | `apssh_client_create`, `apssh_client_free`, `apssh_client_receive`, `apssh_client_take_output`, `apssh_client_tick`, `apssh_client_next_wake_ms`, `apssh_client_transport_closed`, `apssh_client_close`, `apssh_client_take_events`, `apssh_client_take_log`, `apssh_client_take_wire_messages`, `apssh_client_state`, `apssh_client_push_random` |
| automat zařízení – operace | `apssh_client_start_registration`, `apssh_client_confirm_registration`, `apssh_client_cancel_registration`, `apssh_client_start_device_add`, `apssh_client_confirm_device_add`, `apssh_client_confirm_pairing_code`, `apssh_client_discard_device_add`, `apssh_client_approve_device_add`, `apssh_client_reject_device_add`, `apssh_client_connect`, `apssh_client_send_hello` |
| automat relay | `apssh_server_create`, `apssh_server_free`, `apssh_server_receive`, `apssh_server_take_output`, `apssh_server_tick`, `apssh_server_next_wake_ms`, `apssh_server_transport_closed`, `apssh_server_take_commands`, `apssh_server_complete`, `apssh_server_notify`, `apssh_server_close`, `apssh_server_take_log`, `apssh_server_take_wire_messages`, `apssh_server_state` |

Signatury a komentáře jsou v hlavičce; stránka je neopisuje.

## Tvary JSON

Jména polí jsou stejná jako v katalogu zpráv a v typech [`apssh_control`](apssh_control.md).

| Hodnota | Tvar |
|---|---|
| konfigurace zařízení | `{service_key, realm, device_info, account?, protocol_versions?, timing?, record_messages?, random?}` |
| `device_info` | `{device_name, device_class, role, os_account, os_version, apssh_version}` |
| `account` (zařízení) | `{user_id, user_public_key, signed_device_list, wrapped_user_key?}` |
| konfigurace relay | `{service_private_key, node, client_address, protocol_versions?, timing?, record_messages?, random?}` |
| `timing` | `{ping_interval_ms?, keepalive_timeout_ms?, unregistered_limit_ms?}` |
| událost zařízení | `{"event": jméno, …pole}`; jména: `hello_completed`, `operation_failed`, `registration_created`, `registration_email_confirmed`, `registration_expired`, `registration_cancelled`, `registration_completed`, `device_add_created`, `device_add_code_ready`, `device_add_completed`, `device_add_ended`, `device_add_requested`, `device_add_decided`, `device_add_resolved_elsewhere`, `device_list_changed`, `devices_status_received`, `connect_accepted`, `incoming_session_received`, `connection_closed` |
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
`apssh_server_take_log`. Pořadí záznamů = pořadí kroků protokolu. Volající je zapíše, kam
potřebuje (relay: `apssh_relay_line` udělá z každého řádek svého logu).

## Závislosti

- Uvnitř: `core`, `log`, [`crypto`](crypto.md), `apssh_codec`, `apssh_events`, `apssh_secure`,
  `apssh_identity`, `apssh_control`, nlohmann/json, mbedTLS – vše přilinkované staticky
  a **neexportované**.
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
knihovny má vlastní vlákno pro zápis; do protokolu nezasahuje.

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
| `test_apssh_c_api` | proti sdílené knihovně: hlavička jde přeložit čistým C (`header_check.c`), verze, jména chyb, NULL argumenty, chyba nechá text a žádný objekt, handshake a `hello` mezi oběma automaty, fronty logu |
| `test_apssh_python` | celé rozhraní přes Python: seznam funkcí hlavičky = funkce v knihovně = funkce použité balíčkem; na Linuxu a macOS i to, že knihovna neexportuje nic dalšího (`nm`); toky proti vektorům – viz [`apssh_python`](apssh_python.md) |

## Hooky

Žádné.

## Co zatím chybí

- **apssh obal mezi zařízeními** (`secure::DeviceChannel`) a datová noha – přijdou s L1 a L3.
- Fasáda L6 (`Client.open` / `connect`), ukládání profilu, skutečný čip (TPM, Secure Enclave):
  C API zatím umí jen softwarové klíče.
- Balíček wheel; dnes se knihovna hledá ve složce sestavení ([`apssh_python`](apssh_python.md)).
