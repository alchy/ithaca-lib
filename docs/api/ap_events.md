# `ithaca::apssh_events` – deterministický log protokolu apssh (komponenta `apssh_events`)

Cíl CMake `ithaca::apssh_events` (statická knihovna). Staví se jen s volbou
`ITHACA_LIB_WITH_APSSH=ON` (výchozí `OFF`). Závazný katalog událostí je
[protocols/apssh-log-events.md](../protocols/apssh-log-events.md), jeho strojová podoba
`tests/fixtures/apssh/log-events.json`.

## Účel

Všechno, co protokol apssh loguje, je **událost z katalogu**: má pevné jméno, úroveň, kanál a pole
v pevném pořadí. Stejná událost dá vždy bajtově stejnou zprávu – kompaktní JSON
`{"event":"jméno","pole":hodnota,…}`, žádný volný text. Podle posloupnosti zpráv v logu tak jde
krok po kroku porovnat, co protokol udělal (klient i relay, C++ i Python).

Komponenta dává:

- **katalog v C++**: výčet `EventId` (93 událostí), popis události (`eventInfo`, `findEvent`) a
  jejích polí (`eventField`),
- **kodér zprávy** `encodeEvent` – ověří počet a typy polí proti katalogu a složí zprávu,
- **zápis do `ithaca::log`** `writeEvent` – kanál a úroveň bere z katalogu, zprávu zapíše celou
  (cestou bez ořezu `Logger::logFull`, viz [log.md](log.md)),
- `emailHint` (e-mail do logu jen zkráceně: `t***@example.com`),
- `relayLine` – řádek provozního a auditního logu relay složený ze záznamu loggeru.

**Do logu nikdy nepatří** tajemství, hesla, kódy, tokeny ani klíče – jen otisky. Katalog pro ně
nemá pole; volný text, kam by šla vepsat, kodér nenabízí.

### Katalog se generuje

`include/ithaca/apssh/events/event_id.h` a `src/apssh/events/event_catalog_table.inc` vyrábí
`tools/apssh/generate_event_catalog.py` z `log-events.json`. Ručně se neupravují.

```
python tools/apssh/generate_event_catalog.py           # přepíše oba soubory
python tools/apssh/generate_event_catalog.py --check   # nic nezapisuje; ověří, že soubory odpovídají katalogu
```

Po změně katalogu (`tools/apssh/generate.py` → `log-events.json`) se generátor spustí znovu a
výstup se commitne. Shodu hlídají dva testy: `test_apssh_events_catalog_generated` (`--check`) a
`test_apssh_events_catalog` (tabulka přeložená v knihovně proti JSON).

## Závislosti

- Komponenty `core` (`Result`, `Status`), `log` (`Logger`, `LogEntry`, `Severity`) a
  [`apssh_codec`](apssh_codec.md) (hex, UTF-8; linkovaná `PRIVATE`).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::apssh_events)`,
  vkládání `#include <ithaca/apssh/events/event.h>`.

## Vlákna a real-time

- `eventInfo`, `findEvent` čtou statickou tabulku: libovolné vlákno, `RT-SAFE`.
- `encodeEvent`, `writeEvent`, `emailHint`, `relayLine` alokují; `writeEvent` navíc zamyká logger.
  **Nevolat z real-time vlákna.**
- Události jednoho spojení má psát jedno vlákno – pořadí záznamů je pořadí kroků protokolu.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/apssh/events/event_id.h` | generovaný výčet `EventId`, `kEventCount`, `kEventMessageMaxBytes` |
| `ithaca/apssh/events/event.h` | `EventInfo`, `FieldInfo`, `FieldType`, `Field`, `eventInfo`, `findEvent`, `eventField`, `encodeEvent`, `writeEvent`, `emailHint`, `relayLine` |

## Klíčové typy

Hodnoty polí se předávají **v pořadí katalogu** jako `Field`:

| Typ pole v katalogu | Hodnota | Ve zprávě |
|---|---|---|
| `text` | `Field::text(...)` | řetězec JSON; delší než 64 znaků Unicode se zkrátí (před escapováním) |
| `integer`, `seconds` | `Field::integer(...)` | číslo |
| `boolean` | `Field::boolean(...)` | `true` / `false` |
| `id16`, `id32`, `fingerprint` | `Field::bytes(...)` – 16 / 32 / 32 bajtů | hex velkými písmeny; prázdné bajty = neznámé → `""` |
| `enum:<jméno>` | `Field::text(...)` | jen hodnota z výčtu katalogu, jinak chyba |

Kanály: `apssh.transport`, `apssh.secure`, `apssh.session`, `apssh.identity`, `apssh.service`,
`apssh.relay`, `apssh.audit`. Nejdelší možná zpráva má `kEventMessageMaxBytes` = 2 554 bajtů –
proto zápis nesmí jít přes `Logger::log()` (ořez na 255 bajtů) a `ithaca::log` dostal cestu bez
ořezu.

## Chyby

| Funkce | Kód | Kdy |
|---|---|---|
| `encodeEvent`, `writeEvent` | `InvalidArgument` | událost mimo katalog, jiný počet polí, hodnota jiného typu, hodnota mimo výčet, id špatné délky, text není platné UTF-8 |
| `eventField` | `InvalidArgument` | událost nebo index pole mimo katalog |
| `relayLine` | `InvalidArgument` | zpráva záznamu není událost (`{"event":…}`) |

Při chybě `writeEvent` do loggeru **nic nezapíše**. Chyba je vždy chyba volajícího (kódu), ne
protistrany; komponenty protokolu ji proto u vlastních událostí zahazují (`(void)`).

## Příklad

Překládaný příklad: `tests/apssh/events/example_apssh_events.cpp`.

```cpp
#include <ithaca/apssh/events/event.h>

namespace events = ithaca::apssh::events;

ithaca::log::Logger logger;
const ithaca::Status status = events::writeEvent(
    logger, events::EventId::ControlConnecting,
    {events::Field::text("relay.example.com:443"), events::Field::integer(1)});
// kanál apssh.transport, úroveň INFO, zpráva:
// {"event":"control_connecting","relay":"relay.example.com:443","attempt":1}

const std::string hint = events::emailHint("tomas@example.com");   // "t***@example.com"
```

## Testy

| Test | Co ověřuje |
|---|---|
| `test_apssh_events_catalog` | tabulka v knihovně = `log-events.json`: 93 událostí, úrovně, kanály, pole, typy, hodnoty výčtů |
| `test_apssh_events_catalog_generated` | generované soubory odpovídají katalogu (`generate_event_catalog.py --check`) |
| `test_apssh_events_encode` | **všech 93 zlatých zpráv** bajt po bajtu včetně kanálu a úrovně přes odběratele loggeru; `encoding_examples` (escapování, krácení, čísla); `email_hint`; `relay_line`; nejdelší zpráva projde loggerem celá; chyby kodéru |
| `test_apssh_events_example` | příklad z této stránky |

## Hooky

Žádné. Kdo chce události číst za běhu, přihlásí se k loggeru (`Logger::addSubscriber`).

## Co zatím chybí

- Události vrstev L1, L3, L5 a relay zatím nikdo nepíše (vrstvy nejsou postavené); katalog a kodér
  je už pokrývají. Vrstvy L2 a L4 své události píší, viz [apssh_secure.md](apssh_secure.md) a
  [apssh_identity.md](apssh_identity.md).
- Vazba pro Python (relay) – přijde s plochým C API.
