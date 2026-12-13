# Balíček Pythonu `apssh` (komponenta `apssh-python`)

Složka `python/apssh/`. Tenká vrstva nad sdílenou knihovnou `apssh` ([`apssh_c`](apssh_c.md)):
**žádná logika protokolu v Pythonu**, každá metoda je jedno volání funkce z `apssh_c.h`.

## Účel

- **`apssh.core`** – klíče zařízení, otisky, párovací kód, čtení seznamu zařízení, kodér logu,
  automat zařízení `ControlClient` a relace mezi zařízeními `DeviceSession`.
- **`apssh.server`** – jádro protokolu pro `apssh-relay`: `ControlServer` (jedno řídicí spojení),
  tovární `create_relay_core`, pomocná `result()`.
- Výjimky `apssh.ApsshError` a podtřídy.

## Závislosti a instalace

- Python 3.9+, balíček **`cffi`**: `python3 -m pip install -r python/apssh/requirements.txt`.
- Sdílená knihovna `apssh` (cíl `ithaca::apssh_shared`, volba `ITHACA_LIB_WITH_APSSH=ON`).

**Proč cffi v režimu ABI** (`ffi.cdef` + `ffi.dlopen`): deklarace se čtou **přímo z `apssh_c.h`**
(část mezi značkami `APSSH-CDEF-BEGIN` a `APSSH-CDEF-END`), takže hlavička je jediný zdroj
signatur; při instalaci není potřeba překladač ani hlavičky Pythonu a jedna sdílená knihovna
slouží všem verzím Pythonu na dané platformě. Režim API by byl rychlejší na volání, ale pro
relay (jednotky volání na zprávu) to nehraje roli.

**Kde se hledá sdílená knihovna** (první nalezená):

1. proměnná prostředí `APSSH_LIBRARY` – celá cesta k souboru,
2. složka balíčku (`python/apssh/`) – tam ji dá budoucí wheel,
3. `build*/apssh/` v kořeni repozitáře knihovny (výstup `ithaca-lib-run build`).

Hlavička: proměnná `APSSH_HEADER`, složka balíčku, jinak `include/ithaca/apssh/apssh_c.h`
v repozitáři. Když se knihovna nebo hlavička nenajde, nesouhlasí hlavní číslo verze rozhraní nebo
chybí `cffi`, import skončí výjimkou `apssh.LibraryNotFoundError` s popisem, co udělat.

Spuštění ze zdrojového stromu:

```sh
PYTHONPATH=python APSSH_LIBRARY=build-linux/apssh/libapssh.so python3 -c "import apssh.core as c; print(c.API_VERSION)"
```

## Hodnoty

- Složené hodnoty jsou slovníky `Record` (pole i jako atributy: `command.pairing_id`); bajty
  jsou `bytes` (převod z hex dělá balíček podle jména pole).
- Chyba jádra = výjimka `ApsshError` s poli `code`, `name` (`"InvalidArgument"`), `message`;
  podtřídy `InvalidArgumentError`, `FormatError`, `VerificationFailedError`, `InternalError`.
- Čas se předává (`now_ms`); balíček nemá hodiny, síť ani vlákna.
- **Čas záznamu logu** (`entry.timestamp_us` z `take_log()`) je čas předaný voláním, při kterém
  záznam vznikl (`now_ms × 1000`), ne systémové hodiny; volání bez času nese poslední čas, který
  objekt dostal.
- Id v událostech jsou `bytes` (`pairing_id`, `session_id`, `peer_device_id`, …). U
  `hello_completed` je id rozpracované operace v poli **`pending_id`** (`bytes`, `b""` = žádná);
  starší `pending.id` zůstává hex text.

## `apssh.core`

| Jméno | Význam |
|---|---|
| `DeviceKeys.generate()`, `.from_serialized(bytes)`, `.describe()`, `.serialize_for_tests()` | softwarové klíče zařízení |
| `generate_service_key()`, `service_public_key(private_key)` | klíč služby relay |
| `fingerprint(role, key)`, `fingerprint_text(value, form)`, `pairing_code(signing_key, user_public_key)` | otisky a párovací kód |
| `describe_device_list(signed_device_list)` | obsah seznamu **bez ověření podpisu** |
| `encode_event(event, fields)`, `relay_line(...)`, `email_hint(email)`, `event_catalog()` | log podle katalogu |
| `ControlClient(config, keys, now_ms)` | automat zařízení: `receive`, `take_output`, `tick`, `next_wake_ms`, `transport_closed`, `close`, `take_events`, `take_log`, `take_wire_messages`, `state`, operace `start_registration`, `confirm_registration`, `cancel_registration`, `start_device_add`, `confirm_device_add`, `confirm_pairing_code`, `discard_device_add(now_ms=None)`, `approve_device_add`, `reject_device_add`, `connect`, `send_hello`, `open_session(event, now_ms)`, `accept_peer_device_list(signed_device_list, now_ms)` |
| `DeviceSession(config, keys, now_ms)` | relace mezi zařízeními nad datovou nohou: `take_output`, `receive`, `tick`, `next_wake_ms`, `transport_closed`, `send`, `take_received`, `close`, `take_events`, `take_log`, `state`; obvykle vzniká z `ControlClient.open_session` |

### Od `connect` k datům

Obě strany dělají totéž, liší se jen událostí, ze které relaci založí. Síť (WebSocket nohy
`wss://<relay>/apssh/v1/leg/<leg_node>`) patří volajícímu; `leg` níže je jeho objekt.

```python
import apssh.core as core

# Volající: žádost o spojení na řídicím spojení.
client.connect(target_device_id, "apssh", now_ms)
# … bajty řídicího spojení oběma směry …
for event in client.take_events():
    if event.event in ("connect_accepted", "incoming_session_received"):   # cíl dostane tu druhou
        session = client.open_session(event, now_ms)       # role, token, protějšek, účet a seznam
        leg = open_leg(event.leg_node)                      # WebSocket na stejný host jako řídicí spojení

leg.send(session.take_output())          # první výstup = přesně 32 B tokenu: první binární zpráva nohy
while True:
    data = session.take_output()         # další výstupy jsou proud
    if data:
        leg.send(data)
    session.receive(leg.read(), now_ms)  # VerificationFailedError / FormatError = relace skončila
    session.tick(now_ms)                 # nejpozději v session.next_wake_ms() (0 = žádná mez)
    for event in session.take_events():
        if event.event == "session_opened":            # protějšek je ověřený člen seznamu
            session.send(b"prvni bajty aplikace")
        elif event.event == "device_list_changed":     # protějšek doručil novější seznam: uložit a předat dál
            client.accept_peer_device_list(event.signed_device_list, now_ms)
        elif event.event == "session_failed":          # event.reason: peer_unknown, decrypt_failed, timeout, closed, …
            leg.close()
        elif event.event == "session_closed":          # event.clean == False: utnutí, ne řádný konec
            leg.close()
    received = session.take_received()   # ověřená data protějšku

session.close()                          # řádný konec: zavírací rámec
leg.send(session.take_output())
leg.close()
```

- Když noha skončí, řekni to relaci: `session.transport_closed("peer" | "network" | "protocol")`,
  kód zavření 4001 = `"token_invalid"`, 4002 = `"pair_timeout"`.
- `session.send` jde až po `session_opened`; dřív je to `InvalidArgumentError`.
- Relace na `ControlClient` nezávisí (vlastní kopie seznamu) a smí běžet na jiném vlákně.

## `apssh.server` – rozhraní pro relay

Relay drží **jen stav sdílený mezi spojeními**; vše, co je vidět na jednom spojení, drží jádro
([`apssh_control`](apssh_control.md)). Pro každé přijaté řídicí spojení relay založí jeden
`ControlServer` a točí kolem něj smyčku:

```python
import apssh.server

core = apssh.server.create_relay_core(service_private_key, node="1")
core.service_public_key()                                # do odpovědi `compat`
connection = core.create_connection(client_address, now_ms)

# pro každý kus bajtů z WebSocketu:
connection.receive(data, now_ms)                         # FormatError = obal relay selhal, spojení končí
for command in connection.take_commands():
    outcome = storage.handle(connection, command)        # stav sdílený mezi spojeními
    if command.awaits_result:
        connection.complete(command.id, outcome, now_ms)
websocket.send(connection.take_output())
for entry in connection.take_log():                      # události už zakódovalo jádro
    log.write(apssh.core.relay_line(entry.timestamp_us, entry.level, entry.channel, entry.message))
```

| Metoda `ControlServer` | Význam |
|---|---|
| `receive(data, now_ms)` / `take_output()` | bajty ze sítě a do sítě |
| `take_commands()` | seznam `Command` (`id`, `awaits_result`, `command`, pole příkazu) |
| `complete(command_id, result, now_ms)` | výsledek příkazu; `apssh.server.result(status, **pole)` |
| `notify(notification)` | oznámení zařízení: `{"type": …, pole zprávy}`; spojení, kterému oznámení nepatří, je výjimka |
| `offer_notification(notification)` | totéž, ale vrací `True` / `False` (odesláno / spojení ho teď nepřijímá: před `hello`, po konci, jiný stav zařízení); výjimkou zůstává jen vadné oznámení. Pro rozesílání více spojením |
| `close(reason)` | `bye` (`shutdown` · `replaced` · `revoked`) a konec |
| `tick(now_ms)`, `next_wake_ms()` | časové meze; relay volá `tick` nejpozději v `next_wake_ms()` |
| `transport_closed(reason)` | WebSocket skončil (`peer` · `network` · `protocol` = transport porušil protokol, např. textová zpráva; v auditu `protocol_error`) |
| `state()` | `closed`, `close_reason`, `authenticated`, `hello_done`, `device_state`, `device_id`, `device_signing_key`, `realm`, `user_id`, `device_info` |
| `take_log()`, `take_wire_messages()` | záznamy logu; otevřené zprávy (jen testy) |

### Příkazy a co na ně relay vrací

`command.command` je jedno z `apssh.server.COMMANDS`, stav výsledku jedno z
`apssh.server.STATUSES`. `unavailable` (s `retry_after`) smí relay vrátit na každý příkaz
s výsledkem.

| Příkaz (pole) | Relay udělá | Výsledek |
|---|---|---|
| `lookup_device` (`realm`) | najde účet zařízení a rozpracovanou operaci (`connection.state().device_id`) | `ok` + `account?` `{user_id, user_public_key, signed_device_list}`, `pending?` · `realm_unknown` |
| `store_device_list` (`user_id`, `realm`, `signed_device_list`, `version`, `list_hash`, `held_list_hash`) | uloží seznam, drží-li stále ten s `held_list_hash` | `ok` · `stale_list` |
| `session_ready` (`realm`, `user_id`, `device_info`, `list_changed`, `finished_device_add`) | zapíše spojení do rejstříku, předchozí spojení téhož zařízení zavře `close("replaced")`, uloží přítomnost; při `list_changed` pošle ostatním zařízením účtu `device_list_update`; `finished_device_add` = žádost, kterou smazat | `ok` |
| `start_registration` (`realm`, `email`, `device_name`, `device_class`) | meze, slot, založí registraci, pošle e-mail | `ok` + `id`, `registration_code`, `expires_at` · `throttled` + `retry_after`, `limit` · `realm_full` · `realm_locked` · `realm_unknown` · `email_failed` + `retry_after` |
| `verify_registration_code` (`registration_id`, `totp_code`) | ověří TOTP, obsadí slot, přidělí `user_id` | `ok` + `user_id`, `email`, `expires_at` · `bad_code` · `expired` · `not_allowed` · `throttled` · `realm_full` · `realm_locked` |
| `create_account` (`registration_id`, `user_id`, `realm`, `user_public_key`, `signed_device_list`, `version`, `list_hash`) | založí účet (nebo reset), uloží klíč a seznam | `ok` + `account_reset`, `email` · `expired` · `not_allowed` |
| `cancel_registration` (`registration_id`) | smaže registraci | `ok` |
| `start_device_add` (`realm`, `email`, `device_name`, `device_class`, `signing_key`, `key_agreement_key`, `key_agreement_signature`) | založí žádost (odpověď stejná, ať účet je, nebo ne) | `ok` + `id`, `expires_at` · `throttled` |
| `verify_device_add_code` (`pairing_id`, `totp_code`) | ověří TOTP účtu; po `ok` pošle počítačům účtu `device_add_pending` | `ok` + `user_id`, `user_public_key`, `email` · `bad_code` · `expired` · `not_allowed` · `throttled` · `peer_offline` |
| `approve_device_add` (`pairing_id`, `user_id`, `realm`, `signed_device_list`, `version`, `list_hash`, `held_list_hash`, `wrapped_user_key`, `new_device_id`, `removed_device_ids`) | atomicky: žádost čeká a relay drží seznam s `held_list_hash` → uloží seznam; pak novému zařízení `device_add_result`, ostatním `device_add_resolved` a `device_list_update`; odvolaná zařízení zavře `close("revoked")` | `ok` + `email` · `expired` · `already_resolved` · `stale_list` · `not_allowed` · `invalid` |
| `reject_device_add` (`pairing_id`, `user_id`) | rozhodne; novému zařízení `device_add_result`, ostatním `device_add_resolved` | `ok` + `email` · `expired` · `already_resolved` · `not_allowed` |
| `open_session` (`user_id`, `realm`, `target_device_id`, `application`) | ověří roli a přítomnost cíle, vydá tokeny, cíli pošle `incoming_session` | `ok` + `id`, `session_token`, `leg_node` · `not_allowed` · `peer_offline` |
| `refresh_presence` | obnoví přítomnost (TTL) | bez výsledku |
| `close_transport` (`reason`) | zavře WebSocket a uklidí rejstřík | bez výsledku |

`email` ve výsledku slouží jen auditnímu záznamu (`email_hint`), na drát nejde. Co jádro už
ověřilo, než příkaz vydá: stav zařízení a oprávnění ke zprávě, shodu jména a třídy s `hello`,
podpis dohodového klíče, pravidla přijetí seznamu, seznam verze 1 u `create_account`, že
schvalující počítač je v seznamu a nový seznam obsahuje nové zařízení, že cíl `open_session` je
v seznamu účtu a není to volající.

### Oznámení

`connection.notify({"type": "device_add_pending", "pairing_id": …, …})` – pole podle
[katalogu zpráv](../protocols/apssh-messages.md), bajty jako `bytes`, seznam jako bajty
`signed_device_list`. Typy: `register_email_confirmed`, `register_expired`, `device_add_pending`,
`device_add_result`, `device_add_resolved`, `incoming_session`, `device_list_update`,
`devices_status`. Jádro odmítne oznámení před `hello` a oznámení, které stavu zařízení nepatří
(`notify` výjimkou, `offer_notification` hodnotou `False`).

### Co relay nemusí testovat

Odpovědi `invalid` a `not_allowed` na `connect` (cíl je volající sám, cíl mimo seznam účtu)
vyrábí jádro dřív, než vydá příkaz `open_session`; kryjí je testy knihovny
(`test_apssh_control_server`, tok `connect` v `test_flows.py`). Stejně tak tabulku oprávnění
zpráv podle stavu zařízení. Relay testuje jen své vyřízení příkazu (`not_allowed` pro roli
`client`, `peer_offline`).

### Nastavení času a logu

- `config["timing"]` (`ControlServer` i `ControlClient`): `ping_interval_ms`,
  `keepalive_timeout_ms`, `unregistered_limit_ms`, `handshake_timeout_ms` (výchozí 30 000).
- `apssh.core.encode_event`: pole typu text smí chybět (zakóduje se `""`). Auditní událost
  `write` má pole `target_realm` (měněný realm), `setting` (položka) a `value` (nová hodnota).

### Co z dřívějšího návrhu `relay/apssh_relay/core_api.py` odpadá

Relay nepotřebuje zvlášť obal (`RelayEnvelope`), kodek zpráv (`MessageCodec`), pravidla seznamu
(`DeviceListRules`) ani kontroly podpisů (`CryptoChecks`) – to vše je uvnitř `ControlServer`.
Zůstává tovární `create_relay_core(service_private_key)` s `service_public_key()` a kodér logu
(`apssh.core.encode_event`, `email_hint`, `relay_line`) pro události mimo spojení.

## Testy

Test CTest **`test_apssh_python`** (`python/tests/apssh_api/`, unittest):

| Soubor | Co ověřuje |
|---|---|
| `test_flows.py` | **všech 11 toků** `control-flows.json` (registrace, reset, vypršení, zrušení, mez, přidání schválené / odmítnuté / vypršelé, dva počítače a `stale_list`, spojení, `pending` po výpadku): `ControlClient` proti `ControlServer` v paměti s malým relay v Pythonu (`flow_relay.py`); bajty každé zprávy a log zařízení i relay se rovnají vektoru; operace neskončí bez výsledku relay; čas záznamu logu, `offer_notification`, `discard_device_add(now_ms)`, důvod `protocol` |
| `test_session.py` | celý řetěz registrace dvou zařízení → přidání druhého → `connect` → `incoming_session` → dvě `DeviceSession` přes hloupou rouru → 1 MiB každým směrem → řádné zavření; novější seznam v obalu; zařízení mimo seznam, změněný a přehraný bajt, špatný token, časová mez, utnutí |
| `test_api.py` | seznam funkcí `apssh_c.h` = funkce v knihovně = funkce, které balíček používá; všech 93 událostí logu a řádky relay proti `log-events.json`; chybějící textové pole; klíče, otisky, seznam zařízení, výjimky |

Test spouští `python/tests/run_with_python.py`, který hledá interpret s balíčkem `cffi`
(`ITHACA_PYTHON`, `.venv` v kořeni, interpret CTestu). **Když `cffi` chybí, test se přeskočí
a vypíše proč a co nainstalovat**; CMake na to upozorní už při konfiguraci. S proměnnou
`ITHACA_PYTHON_STRICT=1` je chybějící balíček chyba, ne přeskočení.

Ručně:

```sh
PYTHONPATH=python APSSH_LIBRARY=<build>/apssh/<soubor knihovny> \
  python3 -m unittest discover -s python/tests/apssh_api -t python/tests/apssh_api
```

## Co zatím chybí

- Wheel (knihovna přibalená ve složce balíčku) – balíček už ji tam hledá.
- Fasáda `Client.open` / `connect`, síť a ukládání profilu (L1, L6).
- Typové anotace jednotlivých příkazů a událostí (dnes obecný `Record`).
