# `ithaca::core` – logger (komponenta `log`)

Součást cíle CMake `ithaca::core`. Ostatní komponenty téhož cíle: [`core`](core.md), [`util`](util.md).

## Účel

Sdílený logger pro všechny aplikace projektu: úrovně, kanály po částech programu, zápis z běžných i
real-time vláken, odběratelé (stránka logu v GUI), soubor s rotací a „černá skříňka“ pro zprávu o pádu.
Vychází z loggeru v `ithaca-legacy` (`sdk/util/log.*`) a zachovává jeho chování: formát řádku
`[HH:MM:SS.mmm] [component] [SEVERITY]: message`, makra `LOG_*` a `LOG_RT_*`, tečkovou hierarchii
kanálů a počítadlo zahozených RT zpráv.

## Závislosti

- `core` (`Result`, `Status`) a `util` (`config_dir` pro složku logu, `utf8_path`, `iso_time`, `audio_thread`).
- Žádná třetí strana. Připojení: `ithaca::core`, vkládání `#include <ithaca/log/log.h>`.

## Vlákna a real-time

| Co | Z jakého vlákna | Poznámka |
|---|---|---|
| `LOG_DEBUG/INFO/WARN/ERROR/FATAL`, `log()`, `vlog()` | libovolné **kromě** real-time | zámek, zápis na konzoli a do souboru, může alokovat |
| `logFull()` | libovolné **kromě** real-time | hotová zpráva libovolné délky bez ořezu a bez formátování; zámek, alokace |
| `LOG_RT_DEBUG/INFO/WARN/ERROR`, `logRT()`, `vlogRT()` | vlákna s real-time prioritou | `RT-SAFE`: bez alokace, zámku a výjimky; více zapisovatelů současně |
| `effectiveSeverity()`, `getMinSeverity()`, `rtDroppedCount()` | libovolné | `RT-SAFE`, čtení bez zámku |
| nastavení (`setMinSeverity`, kanály, `openFile`, odběratelé, `startRtFlush`) | libovolné mimo RT | odběratelé a flush se nesmějí řídit **z odběratele** |
| `dumpBlackBox()`, `dumpProcessBlackBox()` | libovolné, i obsluha signálu | nezamyká, nealokuje; „nejlepší snaha“ |

Jak funguje RT cesta:

- `logRT` uloží záznam do ohraničené bezzámkové fronty **MPSC** (více zapisovatelů, jeden čtenář;
  1024 slotů, zpráva 256 B, kanál 32 B). Plná fronta = zpráva se zahodí a započítá (`rtDroppedCount()`).
- Záznam jde do fronty **vždy**, úroveň se filtruje až při vyprázdnění (kvůli černé skříňce a aby audio
  vlákno nehledalo v tabulce kanálů).
- Frontu vyprazdňuje **flush vlákno loggeru** (`startRtFlush()`, výchozí perioda 10 ms; `openAppLog` ho
  spustí samo). `flushRtNow()` se smí volat i vedle běžícího vlákna – čtenář je serializovaný zámkem.
  `stopRtFlush()` i destruktor frontu naposledy vyprázdní.
- Zápis je bezzámkový (smyčka CAS), ne „wait-free“. `logRT` proto mají volat jen vlákna s real-time
  prioritou; vlákno s nízkou prioritou přerušené uprostřed zápisu by zdrželo vyprazdňování.
- Pořadí záznamů se zachovává v rámci jednoho vlákna, mezi vlákny ne.
- Na RT cestě formátuj jen celá čísla a řetězce (`%d`, `%u`, `%x`, `%s`); formátování desetinných čísel
  může v některých knihovnách C alokovat.

Odběratelé běží na vlákně, které loguje, nebo na flush vlákně. Odběratel smí logovat – takové vnořené
záznamy jdou na konzoli a do souboru, ale odběratelům se už nedoručí (počítá je
`nestedSuppressedCount()`). Po návratu z `removeSubscriber(id)` už odběratel neběží a nebude zavolán.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/log/log.h` | `Severity`, `LogEntry`, třída `Logger`, makra `LOG_*`, `LOG_RT_*`, `ITHACA_LOG_CHANNEL`, `dumpProcessBlackBox` |
| `ithaca/log/log_ring.h` | `LogRing` – kruhový buffer posledních záznamů pro stránku logu v GUI |
| `ithaca/log/app_log.h` | `AppLogOptions`, `resolveLogDir`, `openAppLog` – soubor logu aplikace |
| `ithaca/log/audio_thread_log.h` | `setupAudioThreadOnceLogged` – nastavení audio vlákna s hlášením do RT logu |

## Klíčové typy

- **`log::Severity`** – `Debug`, `Info`, `Warning`, `Error`, `Fatal`, `Off` (`Off` potlačí vše).
  Převod `severity_to_string`, `severity_from_string(text, out)` (vrací `bool`).
- **`log::LogEntry`** – záznam pro odběratele: `timestamp_us`, `topic`, `sev`, `message` (beze změny
  proti `ithaca-legacy`).
- **`log::Logger`** – logger. `Logger::instance()` je logger procesu, který používají makra; testy si
  staví vlastní instance veřejným konstruktorem. Kanály: `setChannelLevel`, `setChannelLevels("sampler=debug,midi=off")`,
  `channelLevelsSpec`, `effectiveSeverity`, `channels`. Soubor: `openFile(path, rotate_bytes)` (rotace na
  `<path>.1` při otevření i za běhu), `closeFile`. Odběratelé: `addSubscriber` vrací id, `removeSubscriber(id)`.
- **`log::LogRing`** – `LogRing ring(256); ring.attach(Logger::instance());` a GUI čte `ring.snapshot()`.
  V destruktoru se sám odhlásí.
- **`log::AppLogOptions`** – `app` (povinný identifikátor aplikace), `program` (jméno souboru logu,
  výchozí = `app`), `log_dir`, `config_dir`, `rotate_bytes`, `start_rt_flush`, `logger`.

Soubor logu: složka se určí v pořadí `AppLogOptions::log_dir` (sem aplikace předá parametr `--log-dir`) →
proměnná prostředí `ITHACA_LOG_DIR` (spouštěcí wrappery ji nastavují na `./logs`) →
`<společná složka konfigurace>/logs`. Soubor se jmenuje `<program>.log`: přehrávač a nástroj běží běžně
současně a nesmějí si navzájem rotovat tentýž soubor.

Přejmenování proti `ithaca-legacy`:

| Legacy | Knihovna |
|---|---|
| `Logger::default_()` | `Logger::instance()` |
| `setOutputMode(console, file)`, `setLogFile`, `closeLogFile` | `setConsole`, `openFile` (s rotací), `closeFile` |
| `flushRTBuffer()` | `flushRtNow()`, `startRtFlush()`, `stopRtFlush()` |
| `clearSubscribers()` | `removeSubscriber(id)` (`clearSubscribers()` zůstává pro testy) |
| `severity_from_string(text, default)` | `severity_from_string(text, out)` vrací `bool` |
| `gui::LogRingBuffer` | `log::LogRing` |
| `openAppLog(app_name)` v `config_dir.h` | `log::openAppLog(AppLogOptions)` |
| `setupAudioThreadOnce` (logovalo samo) | `log::setupAudioThreadOnceLogged` (`util::setupAudioThreadOnce` jen vrací stav) |

## Chyby

- `openFile` vrací `Status` (`InvalidArgument` pro prázdnou cestu, `Io` když složku nebo soubor nejde
  vytvořit). Při chybě logger dál píše na konzoli.
- `resolveLogDir` a `openAppLog` vracejí `Result<std::string>`: `InvalidArgument` (chybějící nebo neplatný
  identifikátor aplikace či jméno programu), `Io` (složku nebo soubor nejde vytvořit).
- `logRT` chybu nehlásí: plná fronta zprávu zahodí a zvýší `rtDroppedCount()`.
- Řídicí volání z odběratele (`addSubscriber`, `removeSubscriber`, `clearSubscribers`, `flushRtNow`,
  `startRtFlush`, `stopRtFlush`) logger odmítne: neudělá nic a vrátí `0` / `false`.
- Zpráva delší než 255 znaků a jméno kanálu delší než 31 znaků se oříznou. Výjimkou je
  `Logger::logFull(kanál, úroveň, zpráva)`: hotovou zprávu libovolné délky zapíše **bez ořezu a bez
  formátování** (žádné značky `printf`) na konzoli, do souboru i odběratelům – pro strojové záznamy,
  které se oříznout nesmějí (JSON událostí protokolu apssh, [apssh_events.md](apssh_events.md)). Zpráva
  má být jeden řádek. Černá skříňka má záznamy pevné délky a uloží jen prvních 255 bajtů. `logFull`
  alokuje a zamyká, na RT cestu nepatří; `log`, `vlog` a `logRT` se nezměnily.
- Tabulka kanálů s vlastní úrovní má 32 míst; další kanály se tiše ignorují.

## Příklad

Stejný kód se překládá a spouští jako test `test_log_example` (`tests/log/example_log.cpp`).

```cpp
#include <ithaca/core/result.h>
#include <ithaca/log/app_log.h>
#include <ithaca/log/log.h>
#include <ithaca/log/log_ring.h>

#include <string>
#include <vector>

// Jmeno kanalu pro tento soubor (v zasuvnem modulu by bylo "<modul>.example").
ITHACA_LOG_CHANNEL(kLog, "example");

// Start aplikace: otevre soubor logu a spusti flush vlakno RT zprav.
// `log_dir` je prazdny v beznem behu (plati ITHACA_LOG_DIR, jinak slozka konfigurace).
ithaca::Status startLogging(const std::string& log_dir) {
    ithaca::log::AppLogOptions options;
    options.app = "ithaca-editor";      // povinny identifikator aplikace
    options.log_dir = log_dir;
    ithaca::Result<std::string> path = ithaca::log::openAppLog(options);
    if (!path.ok()) return path.error();

    LOG_INFO(kLog, "log file: %s", path.value().c_str());
    return ithaca::okStatus();
}

// Bezne vlakno: makra LOG_* (styl printf).
void loadBank(int layer_count) {
    LOG_DEBUG(kLog, "loading %d layers", layer_count);
    if (layer_count == 0) LOG_WARN(kLog, "bank is empty");
}

// Audio vlakno: jen makra LOG_RT_* - bez alokace a zamku.
void renderBlock(int underruns) noexcept {
    if (underruns > 0) LOG_RT_WARN(kLog, "underrun count=%d", underruns);
}

// Stranka logu v GUI: kruhovy buffer pripojeny k loggeru, GUI si cte kopii.
std::vector<ithaca::log::LogEntry> lastLines(ithaca::log::LogRing& ring) { return ring.snapshot(); }

// Konec aplikace: zastavi flush vlakno (frontu pritom vyprazdni) a zavre soubor.
void stopLogging() {
    ithaca::log::Logger::instance().stopRtFlush();
    ithaca::log::Logger::instance().closeFile();
}
```

## Hooky

- **Odběratel logu** (`Logger::addSubscriber`) je jediný hook loggeru: funkce `void(const LogEntry&)`.
  GUI ho nepoužívá přímo, ale přes `LogRing` (widget `ui.logView(ring)` jen čte `snapshot()`).
- **Černá skříňka pro obsluhu pádu**: `crash::Options::black_box = &ithaca::log::dumpProcessBlackBox`
  (viz [`util`](util.md)). Vypíše posledních 512 záznamů všech úrovní a za ně i RT záznamy, které ještě
  čekají ve frontě.
- **Hák logování hudebních jader** (`EngineHooks::log(level, rt, component, text)` v `ithaca-legacy`) se
  napojí na `log("%s", text)` / `logRT("%s", text)` beze změny.
