# `ithaca::ap_events` – deterministický log protokolu ap (komponenta `ap_events`)

Cíl CMake `ithaca::ap_events` (statická knihovna). Staví se jen s volbou
`ITHACA_LIB_WITH_AP=ON` (výchozí `OFF`). Závazný katalog událostí je
[protocols/ap-log-events.md](../protocols/ap-log-events.md), jeho strojová podoba
`tests/fixtures/ap/log-events.json`.

## Účel

Všechno, co protokol ap loguje, je **událost z katalogu**: má pevné jméno, úroveň, kanál a pole
v pevném pořadí. Stejná událost dá vždy bajtově stejnou zprávu – kompaktní JSON
`{"event":"jméno","pole":hodnota,…}`, žádný volný text. Podle posloupnosti zpráv v logu tak jde
krok po kroku porovnat, co protokol udělal (klient i relay, C++ i Python).

Komponenta dává:

- **katalog v C++**: výčet `EventId` (103 událostí), popis události (`eventInfo`, `findEvent`) a
  jejích polí (`eventField`),
- **kodér zprávy** `encodeEvent` – ověří počet a typy polí proti katalogu a složí zprávu,
- **zápis do `ithaca::log`** `writeEvent` – kanál a úroveň bere z katalogu, zprávu zapíše celou
  (cestou bez ořezu `Logger::logFull`, viz [log.md](log.md)),
- `emailHint` (e-mail do logu jen zkráceně: `t***@example.com`),
- `relayLine` – řádek provozního a auditního logu relay složený ze záznamu loggeru,
- **vlastní katalog aplikace** (`EventCatalog`) – tentýž kodér a bajtově stejný formát zprávy pro
  události, které patří aplikaci nad knihovnou (viz [Vlastní katalog aplikace](#vlastní-katalog-aplikace)).

**Do logu nikdy nepatří** tajemství, hesla, kódy, tokeny ani klíče – jen otisky. Katalog pro ně
nemá pole; volný text, kam by šla vepsat, kodér nenabízí.

### Katalog se generuje

`include/ithaca/ap/events/event_id.h` a `src/ap/events/event_catalog_table.inc` vyrábí
`tools/ap/generate_event_catalog.py` z `log-events.json`. Ručně se neupravují.

```
python tools/ap/generate_event_catalog.py           # přepíše oba soubory
python tools/ap/generate_event_catalog.py --check   # nic nezapisuje; ověří, že soubory odpovídají katalogu
```

Po změně katalogu (`tools/ap/generate.py` → `log-events.json`) se generátor spustí znovu a
výstup se commitne. Shodu hlídají dva testy: `test_ap_events_catalog_generated` (`--check`) a
`test_ap_events_catalog` (tabulka přeložená v knihovně proti JSON).

## Závislosti

- Komponenty `core` (`Result`, `Status`), `log` (`Logger`, `LogEntry`, `Severity`) a
  [`ap_codec`](ap_codec.md) (hex, UTF-8; linkovaná `PRIVATE`).
- Připojení: `target_link_libraries(muj-cil PRIVATE ithaca::ap_events)`,
  vkládání `#include <ithaca/ap/events/event.h>`.

## Vlákna a real-time

- `eventInfo`, `findEvent` čtou statickou tabulku: libovolné vlákno, `RT-SAFE`.
- `encodeEvent`, `writeEvent`, `emailHint`, `relayLine` alokují; `writeEvent` navíc zamyká logger.
  **Nevolat z real-time vlákna.**
- Události jednoho spojení má psát jedno vlákno – pořadí záznamů je pořadí kroků protokolu.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/ap/events/event_id.h` | generovaný výčet `EventId`, `kEventCount`, `kEventMessageMaxBytes` |
| `ithaca/ap/events/event.h` | `EventInfo`, `FieldInfo`, `FieldType`, `Field`, `eventInfo`, `findEvent`, `eventField`, `encodeEvent`, `writeEvent`, `emailHint`, `relayLine`; katalog aplikace `EventSpec`, `EventCatalog`, `validateCatalog` |

## Klíčové typy

Hodnoty polí se předávají **v pořadí katalogu** jako `Field` – `Field::text(std::string_view)`,
`Field::integer(uint64_t)`, `Field::boolean(bool)`, `Field::bytes(std::span<const uint8_t>)`; `Field` si
hodnotu zkopíruje, dočasný `std::string` (např. z `emailHint`) tedy stačí:

| Typ pole v katalogu | Hodnota | Ve zprávě |
|---|---|---|
| `text` | `Field::text(...)` | řetězec JSON; delší než 64 znaků Unicode se zkrátí (před escapováním) |
| `integer`, `seconds` | `Field::integer(...)` | číslo |
| `boolean` | `Field::boolean(...)` | `true` / `false` |
| `id16`, `id32`, `fingerprint` | `Field::bytes(...)` – 16 / 32 / 32 bajtů | hex velkými písmeny; prázdné bajty = neznámé → `""` |
| `enum:<jméno>` | `Field::text(...)` | jen hodnota z výčtu katalogu, jinak chyba |

Kanály: `ap.transport`, `ap.secure`, `ap.identity`, `ap.service`,
`ap.relay`, `ap.audit`. Nejdelší možná zpráva má `kEventMessageMaxBytes` = 2 554 bajtů –
proto zápis nesmí jít přes `Logger::log()` (ořez na 255 bajtů) a `ithaca::log` dostal cestu bez
ořezu.

**Katalog aplikace.** Události, které patří aplikaci nad knihovnou (např. vzdálený terminál nebo
přenos souborů), v katalogu protokolu nejsou – viz [Vlastní katalog aplikace](#vlastní-katalog-aplikace).
Knihovna jména aplikací ani jejich události nezná.

## Vlastní katalog aplikace

Aplikace loguje **stejným formátem** jako protokol – kompaktní JSON `{"event":…, pole v pevném
pořadí}` přes `Logger::logFull` – ale z **vlastního katalogu**, typicky vygenerovaného z jejích
schémat. Kodér je tentýž, takže zpráva je bajtově shodná s tím, co by dal katalog protokolu pro
stejné jméno, pole a hodnoty (ověřuje test „zrcadlo“: všech 103 zlatých zpráv protokolu znovu přes
katalog aplikace). Katalog protokolu ani jeho chování se nemění.

**Tvar katalogu** je stejný jako u protokolu: událost = jméno, úroveň, kanál, pole v pořadí; pole =
jméno a typ (`text`, `integer`, `seconds`, `boolean`, `id16`, `id32`, `fingerprint`, výčet).

<!-- doc-check: skip: výpis typů a podpisů -->
```cpp
// <ithaca/ap/events/event.h>, namespace ithaca::ap::events
struct FieldInfo {                    // popis pole
    const char*        name = "";
    FieldType          type = FieldType::Text;   // Text, Integer, Boolean, Seconds, Id16, Id32, Fingerprint, Enum
    const char*        enum_name = "";           // jen u Enum
    const char* const* enum_values = nullptr;    // jen u Enum: povolené hodnoty
    size_t             enum_value_count = 0;
};
struct EventSpec {                    // popis události
    const char*      name = "";
    log::Severity    severity = log::Severity::Info;
    const char*      channel = "";               // jmenný prostor aplikace, ne "ap.*"
    const FieldInfo* fields = nullptr;
    size_t           field_count = 0;
};
struct EventCatalog {                 // celý katalog = pole EventSpec
    const EventSpec* events = nullptr;
    size_t           event_count = 0;
};

Status validateCatalog(const EventCatalog& catalog);
const EventSpec* findEvent(const EventCatalog& catalog, std::string_view name) noexcept;
Result<std::string> encodeEvent(const EventCatalog& catalog, size_t index, std::initializer_list<Field> fields);
Status writeEvent(log::Logger& logger, const EventCatalog& catalog, size_t index, std::initializer_list<Field> fields);
// + přetížení se std::span<const Field>; pro jednu událost i encodeEvent / writeEvent(const EventSpec&, …)
std::string emailHint(std::string_view email);
```

`Status`, `Result` a `errorText` jsou ve jmenném prostoru `ithaca` (`ithaca/core/result.h`). `writeEvent`
píše do předaného `log::Logger` (typicky globální `static Logger& log::Logger::instance()`); kam záznamy jdou (soubor, konzole,
odběratel `addSubscriber(std::function<void(const log::LogEntry&)>)`), nastavuje aplikace podle
[log](log.md). Výsledek: `Result<std::string>` má `ok()`, `value()` (zpráva JSON) a `error()`; `Status` má `ok()` a
`message` (anglický text chyby, `errorText(status)` dá „`InvalidArgument: …`“):

<!-- doc-check
#include <ithaca/ap/events/event.h>
using namespace ithaca;
namespace events = ithaca::ap::events;
namespace app_log { extern const events::EventCatalog kCatalog; enum Event : size_t { AppStarted = 0 }; }
void use(const std::string&);
-->
```cpp
Result<std::string> json = events::encodeEvent(app_log::kCatalog, app_log::AppStarted, {});   // katalog z příkladu níže
if (json.ok()) use(json.value());                   // {"event":"app_started"}
if (Status valid = events::validateCatalog(app_log::kCatalog); !valid.ok())
    std::fprintf(stderr, "%s\n", errorText(valid).c_str());   // jmenuje událost a pole
```

- **Tabulka je statická** (typicky `constexpr` pole vygenerované z kontraktů aplikace) a k ní výčet
  indexů. Ukazatele v tabulce musí žít, dokud se zapisuje. Hodnoty polí jsou `Field` v pořadí tabulky
  (tabulka typů v [Klíčové typy](#klíčové-typy)); `index` = pořadí události v `events` od 0.
- **`validateCatalog`** zavolejte jednou při startu nebo v testu aplikace: neprázdná a jedinečná jména
  událostí, neprázdný kanál mimo `ap.*`, jedinečná neprázdná jména polí (ne `event`), známý typ,
  výčet s aspoň jednou hodnotou. Chyba `InvalidArgument` jmenuje událost a pole. `encodeEvent` /
  `writeEvent` katalog znovu nekontrolují – kontrolují jen index a hodnoty polí.
- **Kontrola hodnot** při každém volání (stejná jako u protokolu): počet polí, typ hodnoty, hodnota
  z výčtu, délka id (16 / 32 B, prázdné = neznámé), platné UTF-8; text delší než 64 znaků se zkrátí.
  Při chybě `writeEvent` nic nezapíše.
- **E-mail** jde do logu jen zkráceně: hodnotu textového pole připravte `emailHint(email)`
  (`"Tomas@Firma.cz"` → `"t***@firma.cz"`), v Pythonu `core.email_hint(email: str) -> str`. Tajemství, kódy, tokeny ani
  klíče do katalogu aplikace také nepatří.
- **Vlákna:** jako u protokolu – libovolné mimo RT; katalog je jen ke čtení, smí ho sdílet víc vláken.

Příklad C++ (přeložený v `tests/ap/events/example_ap_events.cpp`):

```cpp
#include <ithaca/ap/events/event.h>
#include <ithaca/log/log.h>
#include <cstdint>
#include <vector>

namespace events = ithaca::ap::events;
namespace log = ithaca::log;

namespace app_log {
constexpr const char* kSides[] = {"left", "right"};
constexpr events::FieldInfo kGrantFields[] = {
    {"peer_device_id", events::FieldType::Id32},
    {"side", events::FieldType::Enum, "side", kSides, 2},
    {"granted", events::FieldType::Boolean},
    {"valid_for", events::FieldType::Seconds},
};
constexpr events::EventSpec kEvents[] = {
    {"app_started", log::Severity::Info, "app.core", nullptr, 0},
    {"app_grant_changed", log::Severity::Warning, "app.access", kGrantFields, 4},
};
enum Event : size_t { AppStarted = 0, AppGrantChanged = 1 };   // index do kEvents
constexpr events::EventCatalog kCatalog{kEvents, 2};
}  // namespace app_log

void logGrant(log::Logger& logger, const std::vector<uint8_t>& peer_device_id) {   // 32 B
    const ithaca::Status status = events::writeEvent(
        logger, app_log::kCatalog, app_log::AppGrantChanged,
        {events::Field::bytes(peer_device_id), events::Field::text("left"),
         events::Field::boolean(true), events::Field::integer(28800)});
    // kanál app.access, úroveň WARNING, zpráva:
    // {"event":"app_grant_changed","peer_device_id":"CDCD…","side":"left","granted":true,"valid_for":28800}
    if (!status.ok()) { /* chyba volajícího (InvalidArgument), do logu se nic nezapsalo */ }
}
// při startu: if (!events::validateCatalog(app_log::kCatalog).ok()) { ... }
```

**Python** (`ithaca.ap.core.AppEventCatalog`, přes C API `ap_app_catalog_create` / `ap_app_catalog_encode` /
`ap_app_catalog_free`) – tentýž kodér C++, výsledek je **záznam pro váš logger** (kanál, úroveň,
zpráva); zapisuje ho aplikace. Katalog se předá jako slovník ve tvaru `log-events.json`:

```python
from ithaca import ap
import ithaca.ap.core as core

catalog_json = {
    "enums": {"side": ["left", "right"]},
    "events": [
        {"event": "app_started", "level": "INFO", "channel": "app.core", "fields": []},
        {"event": "app_grant_changed", "level": "WARNING", "channel": "app.access", "fields": [
            {"name": "peer_device_id", "type": "id32"}, {"name": "side", "type": "enum:side"},
            {"name": "granted", "type": "boolean"}, {"name": "valid_for", "type": "seconds"}]},
    ],
}
with core.AppEventCatalog(catalog_json) as catalog:      # vadný katalog = ap.InvalidArgumentError
    record = catalog.encode("app_grant_changed", {
        "peer_device_id": bytes(32), "side": "left", "granted": True, "valid_for": 28800})
    print(record.channel, record.level, record.message)   # app.access WARNING {"event":"app_grant_changed",...}
    try:
        catalog.encode("app_grant_changed", {"peer_device_id": bytes(32), "side": "middle",
                                             "granted": True, "valid_for": 1})
    except ap.InvalidArgumentError as error:             # hodnota mimo výčet; nic nevzniklo
        print("chyba logu:", error)
```

- **Typy polí v JSON katalogu (Python):** `"text"`, `"integer"`, `"seconds"`, `"boolean"`, `"id16"`,
  `"id32"`, `"fingerprint"` a `"enum:<jméno>"` (jméno z `"enums"`); vadný katalog vyhodí už konstruktor.
- **Zápis v Pythonu:** knihovna z Pythonu do loggeru nepíše; `encode` vrátí záznam s `channel`, `level`
  a `message` a zapíše ho aplikace do svého logu, např.
  `logging.getLogger(record.channel).log(getattr(logging, record.level), record.message)`.
- `level` přijímá `debug`, `info`, `warning`, `error` (velikost písmen nerozhoduje); výsledek
  `record.level` je velkými písmeny (`"WARNING"`), jako u `core.encode_event`.
- Pole: bajty (`id16`, `id32`, `fingerprint`) jako `bytes` (`b""` = neznámé), čísla `int`,
  `boolean` `bool`, text a výčet `str`. Chybějící pole typu `text` = `""`; ostatní chybět nesmějí.
  Pole navíc nebo neznámá událost = `ap.InvalidArgumentError`. Po `free()` / konci `with` vyhodí
  `encode` `ValueError`.
- Konformita C++ = Python: `tests/fixtures/ap/app-events.json` (katalog, zlaté zprávy, chybné hodnoty
  a katalogy) čte C++ test `test_ap_events_encode` i Python `test_api.py`.

## Chyby

| Funkce | Kód | Kdy |
|---|---|---|
| `encodeEvent`, `writeEvent` | `InvalidArgument` | událost mimo katalog (u katalogu aplikace index mimo `event_count`), jiný počet polí, hodnota jiného typu, hodnota mimo výčet, id špatné délky, text není platné UTF-8 |
| `validateCatalog` | `InvalidArgument` | tvar katalogu aplikace (prázdné či opakované jméno, kanál `ap.*`, pole `event`, výčet bez hodnot) |
| `eventField` | `InvalidArgument` | událost nebo index pole mimo katalog |
| `relayLine` | `InvalidArgument` | zpráva záznamu není událost (`{"event":…}`) |

Při chybě `writeEvent` do loggeru **nic nezapíše**. Chyba je vždy chyba volajícího (kódu), ne
protistrany; komponenty protokolu ji proto u vlastních událostí zahazují (`(void)`).

## Příklad

Překládaný příklad: `tests/ap/events/example_ap_events.cpp`.

```cpp
#include <ithaca/ap/events/event.h>

namespace events = ithaca::ap::events;

ithaca::log::Logger logger;
const ithaca::Status status = events::writeEvent(
    logger, events::EventId::ControlConnecting,
    {events::Field::text("relay.example.com:443"), events::Field::integer(1)});
// kanál ap.transport, úroveň INFO, zpráva:
// {"event":"control_connecting","relay":"relay.example.com:443","attempt":1}

const std::string hint = events::emailHint("tomas@example.com");   // "t***@example.com"
```

## Testy

| Test | Co ověřuje |
|---|---|
| `test_ap_events_catalog` | tabulka v knihovně = `log-events.json`: 93 událostí, úrovně, kanály, pole, typy, hodnoty výčtů |
| `test_ap_events_catalog_generated` | generované soubory odpovídají katalogu (`generate_event_catalog.py --check`) |
| `test_ap_events_encode` | **všech 103 zlatých zpráv** bajt po bajtu včetně kanálu a úrovně přes odběratele loggeru; `encoding_examples` (escapování, krácení, čísla); `email_hint`; `relay_line`; nejdelší zpráva projde loggerem celá; chyby kodéru |
| `test_ap_events_encode` (katalog aplikace) | zrcadlo katalogu protokolu (103 zpráv bajt po bajtu přes `EventCatalog`), zlaté zprávy a chyby z `app-events.json`, `validateCatalog` |
| `test_ap_python` (`test_api.py`) | totéž z Pythonu přes `AppEventCatalog` (zrcadlo i `app-events.json`) |
| `test_ap_events_example` | příklady z této stránky (katalog protokolu i aplikace) |

## Hooky

Žádné. Kdo chce události číst za běhu, přihlásí se k loggeru (`Logger::addSubscriber`).

## Co zatím chybí

- Události vrstev L1, L3, L5 a relay zatím nikdo nepíše (vrstvy nejsou postavené); katalog a kodér
  je už pokrývají. Vrstvy L2 a L4 své události píší, viz [ap_secure.md](ap_secure.md) a
  [ap_identity.md](ap_identity.md).
