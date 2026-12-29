# `ithaca::core` – nástroje (komponenta `util`)

Součást cíle CMake `ithaca::core`. Ostatní komponenty téhož cíle: [`core`](core.md), [`log`](log.md).

## Účel

Malé nástroje bez třetích stran, které potřebují obě aplikace: společná složka konfigurace se jmény
souborů podle aplikace, obsluha pádu se zprávou, real-time priorita a nastavení audio vlákna,
bezzámková RT-bezpečná primitiva (`ScopedFlushDenormals`, `RtRetireQueue`, `TripleBuffer`), dotazy na
paměť, CRC-32, pořadí bajtů (big- a little-endian), převod cest UTF-8, fork-join a jednotný rozpočet
pracovních vláken (`ITHACA_JOBS`), čas ISO 8601 a mechanismus překladu textů rozhraní.
Vychází z `sdk/util` a `lib/util` v `ithaca-legacy`; kód pro Raspberry Pi a šifrování se nepřenáší.

## Závislosti

- Jen `core` (`Result`, `Status`). Komponenta `util` **nesmí** záviset na loggeru – proto
  `setupAudioThreadOnce` jen vrací stav a obsluha pádu čte černou skříňku přes ukazatel na funkci.
- Systém: macOS Mach (`thread_policy_set`, `host_statistics64`), Windows `avrt` (MMCSS) a `dbghelp`
  (zásobník, minidump).

## Vlákna a real-time

| Hlavička | Vlákno |
|---|---|
| `denormals.h`, `rt_priority.h`, `audio_thread.h` | audio vlákno; `RT-SAFE` (bez alokace a zámku); `ScopedFlushDenormals` lze použít na libovolném vlákně |
| `rt_retire_queue.h` | `push()`: libovolné vlákno, MPMC, `RT-SAFE`; `collect()` a destruktor: libovolné **ne-RT** vlákno (volá `delete`) |
| `triple_buffer.h` | SPSC (jeden zapisovatel, jeden čtenář); `consume()`, `read()`, `current()`, `hasPending()`, `prepareWrite()`, `commitWrite()` jsou wait-free a `RT-SAFE`; `publish()` je `RT-SAFE` pro nealokující `T` |
| `crc32.h` | libovolné, `RT-SAFE`; tabulky se spočítají při prvním volání v procesu (udělej ho mimo audio vlákno) |
| `endian.h` | libovolné, `RT-SAFE` (bez alokace, zámku a stavu) |
| `utf8.h` | `isValidUtf8`, `utf8PrefixSize`, `utf8TruncateBytes`, `utf8CodepointCount`: libovolné, `RT-SAFE`; `normalizeUtf8Nfc*`, `utf8NfcEncodedSize`: libovolné mimo RT (alokují vnitřní vektory, které před návratem bezpečně vynulují) |
| `safe_filename.h` | libovolné mimo RT (čistá práce s textem, 0 I/O, alokuje výsledný řetězec) |
| `iso_time.h` – `nowMicros()` | libovolné, `RT-SAFE` |
| `config_dir.h`, `crash_handler.h` (`install`), `sysinfo.h`, `utf8_path.h`, `console_input.h`, `iso_time.h` (texty) | libovolné mimo RT (I/O, alokace) |
| `parallel.h` | `parallelFor`: libovolné kromě GUI a audio (blokuje); `workerBudget` / `loaderWorkers`: libovolné mimo RT (čte `ITHACA_JOBS`); `workerBudgetFrom`: libovolné (čistá funkce) |
| `i18n.h` | `add`, `addDefault`, `addScoped`, `tr()`, `setLang`, `lang`: libovolné ne-RT vlákno (vláknově bezpečné přes `std::shared_mutex` a stabilní ukazatele v `std::deque`); `Scope` platí pro volající vlákno; `clearForTests()` jen v testech z jednoho vlákna |
| zápis zprávy o pádu | obsluha signálu / SEH; bez alokace a zámků |

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/util/config_dir.h` | společná složka `.ithaca-config`, `appDirs`, `configFile`, `configSubdir`, `isValidAppId` |
| `ithaca/util/crash_handler.h` | `crash::install`, `markCleanExit`, zpráva o pádu se zásobníkem a černou skříňkou |
| `ithaca/util/rt_priority.h` | `enableRealtimeAudio`, `disableRealtimeAudio` (macOS, Windows) |
| `ithaca/util/audio_thread.h` | `setupAudioThreadOnce` – denormály a RT priorita jednou na vlákno |
| `ithaca/util/denormals.h` | `enableFlushDenormals`, `ScopedFlushDenormals` (x86, ARM64; maskované uložení/obnovení) |
| `ithaca/util/rt_retire_queue.h` | `RtRetireQueue<T, N>` – MPMC bezzámková fronta odloženého `delete` ([RT souběh](#rt-souběh-a-rozpočet-vláken)) |
| `ithaca/util/triple_buffer.h` | `TripleBuffer<T>`, `kCacheLineSize` – wait-free SPSC trojitý buffer ([RT souběh](#rt-souběh-a-rozpočet-vláken)) |
| `ithaca/util/sysinfo.h` | `systemTotalRamBytes`, `systemAvailableRamBytes` |
| `ithaca/util/crc32.h` | `crc32`, `crc32Update` (IEEE, jako zlib) |
| `ithaca/util/endian.h` | `putBe16/32/64`, `getBe16/32/64`, `putLe16/32/64`, `getLe16/32/64` – čísla do bajtů a zpět v daném pořadí ([Pořadí bajtů](#pořadí-bajtů-endianh)) |
| `ithaca/util/utf8.h` | `isValidUtf8`, `utf8PrefixSize`, `utf8TruncateBytes`, `utf8CodepointCount`, `normalizeUtf8Nfc`, `utf8NfcEncodedSize`, `normalizeUtf8NfcInto` ([UTF-8 a deterministické NFC](#utf-8-validace-a-deterministické-nfc-utf8h)) |
| `ithaca/util/safe_filename.h` | `SafeFilenameOptions`, `sanitizeFilename` – bezpečná sanitizace názvu souboru bez I/O ([Bezpečné názvy souborů](#bezpečné-názvy-souborů-safe_filenameh)) |
| `ithaca/util/utf8_path.h` | `u8path`, `u8str`, `processIsUtf8`, `requireProcessUtf8` (první krok `main`: při chybě hláška na stderr, u GUI i okno; pak exit 2), `ConsoleUtf8` (výstup do konzole v UTF-8 po dobu života objektu, jen Windows; stránku vstupu nemění) |
| `ithaca/util/console_input.h` | `readInput` (kus stdin, např. pro vzdálený shell), `readInputLine` (řádek, i heslo bez realokace), `inputBuffered` (data připravená bez dalšího čtení – Windows konzole; kdo čeká na handle konzole, má čekání při true přeskočit) – vždy UTF-8; na Windows z konzole přes `ReadConsoleW`, z roury/souboru beze změny |
| `ithaca/util/parallel.h` | `parallelFor`, `loaderWorkers`, `workerBudget`, `workerBudgetFrom`, `kWorkerBudgetEnv`, `kMaxWorkerBudget` |
| `ithaca/util/iso_time.h` | `nowMicros`, `microsToIso`, `nowIso` |
| `ithaca/util/i18n.h` | `i18n::tr`, `add`, `addDefault`, `addScoped`, `Scope`, `setLang` – vláknově bezpečný mechanismus překladu bez tabulky |

## Klíčové typy

**Složka konfigurace (rozhodnutí D6).** Všechny aplikace smějí zapisovat do jedné společné složky
`.ithaca-config` (macOS `~/Library/Application Support/.ithaca-config`, Windows `%APPDATA%\.ithaca-config`,
záložní `~/.ithaca-config`). Jméno **každého** souboru začíná povinným identifikátorem aplikace:

| Volání | Soubor |
|---|---|
| `configFile(dirs, ".json")` | `ithaca-editor.json` |
| `configFile(dirs, ".layout.json")` | `ithaca-editor.layout.json` |
| `configSubdir(dirs, ".presets")` | složka `ithaca-editor.presets/` |
| `log::openAppLog` | `logs/ithaca-editor.log` |
| `crash::install` | `ithaca-editor.running`, `ithaca-editor.crash-<datum-čas>.txt` |

- **`util::AppDirs`** – výsledek `appDirs(app, override_dir)`: identifikátor a připravená složka.
  Složku lze přesměrovat parametrem `override_dir`, potom proměnnou prostředí `ITHACA_CONFIG_DIR`;
  jinak platí výchozí umístění. Testy vždy předávají dočasnou složku.
- **`util::ConfigDirScope`** – `Roaming` (výchozí) nebo `Local`: místní, nesynchronizovaná složka. Liší se
  jen na Windows (`%LOCALAPPDATA%\.ithaca-config` místo `%APPDATA%`); je pro data, která nesmějí cestovat
  s profilem uživatele na jiný stroj (identita zařízení ap). Předává se do `appDirs(app, override_dir,
  scope)` a `defaultConfigDirCandidates(scope)`; přesměrování složky má přednost.
- **`util::ConfigDir`**, `resolveConfigDir(primary, fallback)` – vytvoření složky a zkouška zápisu;
  `defaultConfigDirCandidates()` jen spočítá výchozí cesty a nic nevytváří.
- **`crash::Options`** – `app` (povinný), `version`, `dir`, `black_box` (ukazatel na funkci, která vypíše
  poslední záznamy logu). **`crash::PreviousRun`** – zda minulý běh téže aplikace skončil pádem a kde je zpráva.
- **`util::RtAudioStatus`** (`Full`, `Partial`, `Failed`), **`util::AudioThreadSetup`** – co se při
  nastavení audio vlákna stalo; logování přidává `log::setupAudioThreadOnceLogged`.
- **`util::i18n::Lang`**, **`i18n::Scope`** – jazyk a oblast překladu platná pro vlákno. Tabulku překladů
  registruje aplikace (`add`, `addDefault`, `addScoped`); knihovna žádné texty nenese. Registrace
  (`add`, `addDefault`, `addScoped`) i překlad `tr()` jsou vláknově bezpečné (synchronizované přes
  `std::shared_mutex` nad stabilním úložištěm řetězců v `std::deque`), takže více instancí pluginů
  v jednom procesu může bezpečně registrovat a číst texty souběžně a vrácené ukazatele `const char*`
  zůstávají platné po celou dobu běhu procesu.

Funkce z `ithaca-legacy` jsou nově ve jmenném prostoru `ithaca::util` (`u8path`, `crc32`, `parallelFor`,
`enableFlushDenormals`, `enableRealtimeAudio`, `setupAudioThreadOnce`, `systemTotalRamBytes`), překlad v
`ithaca::util::i18n`, obsluha pádu zůstává v `ithaca::crash`.

## RT souběh a rozpočet vláken

Čtyři čisté nástroje v `ithaca::util` pro audio cestu a jednotné řízení počtu pracovních vláken
(oddělené od [`tasks`](tasks.md), které není RT-bezpečné):

- **`ScopedFlushDenormals`** (`denormals.h`) – RAII strážce (nekopírovatelný, nepřesunutelný,
  `noexcept`, `RT-SAFE`). Zapne FTZ+DAZ (x86 s SSE2+) nebo FPCR bit 24 `FZ` (ARM64 GCC/Clang i MSVC)
  a v destruktoru obnoví **jen** tyto bity – rounding mode (`fesetround`) ani sticky exception flagy
  (`FE_INEXACT` ap.) nepřepisuje. Pokud se stav nezměnil (např. při vnoření), zápis do MXCSR/FPCR
  přeskočí.
- **`workerBudget` / `workerBudgetFrom`** (`parallel.h`) – jediný zdroj pravdy (SSOT) pro strop
  pracovních vláken podle `ITHACA_JOBS` (`kWorkerBudgetEnv`, rozsah `1..1024`). Přísné parsování
  čistých ASCII číslic bez `strtol`/`locale`; neplatná nebo přetékající hodnota spadne na
  `hardware_cores / 2` oříznuté do `[min_workers, max_workers]`. Platné `ITHACA_JOBS=1` smí jít pod
  `min_workers` (ořízne se jen do `[1, max_workers]`). Delegují sem jak `util::loaderWorkers()`
  (`2..8`), tak `tasks::defaultThreadLimit()` / `tasks::threadLimitFrom()` (`1..1024`).
- **`RtRetireQueue<T, N>`** (`rt_retire_queue.h`) – pevná bezzámková MPMC fronta odloženého uvolnění
  ukazatelů alokovaných skalárním `new`. `push(ptr)` je `RT-SAFE` (0 alokací, `noexcept`): při návratu
  `true` přebírá fronta vlastnictví a uvolní objekt přes `delete` v `collect()` nebo v destruktoru
  (`push(nullptr)` vrací `true` a nezabírá slot); při návratu `false` (fronta je plná) vlastnictví
  zůstává volajícímu. **`collect()` i destruktor nejsou RT-bezpečné** (volají `delete`).
- **`TripleBuffer<T>`** (`triple_buffer.h`) – wait-free SPSC trojitý buffer (latest-wins) se sloty
  zarovnanými na `max(kCacheLineSize, alignof(T))` (`128` B na Apple Silicon, `64` B jinde).
  `consume()`, `read()`, `current()`, `hasPending()`, `prepareWrite()` a `commitWrite()` jsou
  wait-free, `noexcept` a `RT-SAFE`. Pozor: `prepareWrite()` vrací **2-generace-starý** back-buffer
  (nikoli poslední publikovaný snímek), takže zapisovatel musí přepsat všechna pole, která čtenář
  používá. Při výjimce v `operator=` během `publish()` se `commitWrite()` nevolá a čtenář dál vidí
  předchozí platný snímek.

```cpp
#include <ithaca/util/denormals.h>
#include <ithaca/util/parallel.h>
#include <ithaca/util/rt_retire_queue.h>
#include <ithaca/util/triple_buffer.h>

#include <atomic>
#include <cstdint>

struct MeterSnapshot {
    float peak_l = 0.0f;
    float peak_r = 0.0f;
};

struct ActiveGraph {
    std::uint64_t generation = 0;
};

void rtPrimitivesExample() {
    // 1. Jednotny rozpocet pracovnich vlaken (respektuje ITHACA_JOBS).
    const int workers = ithaca::util::workerBudget(2, 8);
    (void)workers;

    // 2. Wait-free predani mereni z audio vlakna do GUI (SPSC, latest-wins).
    ithaca::util::TripleBuffer<MeterSnapshot> meters;
    {
        ithaca::util::ScopedFlushDenormals flush_guard;
        MeterSnapshot& back = meters.prepareWrite();
        back.peak_l = 0.5f;
        back.peak_r = 0.4f;
        meters.commitWrite();
    }
    if (meters.hasPending()) {
        const MeterSnapshot& latest = meters.read();
        (void)latest;
    }

    // 3. Odlozene uvolneni stareho grafu z RT vlakna na ne-RT vlakno.
    ithaca::util::RtRetireQueue<ActiveGraph, 16> retired;
    std::atomic<ActiveGraph*> active{new ActiveGraph{1}};
    ActiveGraph* old_graph = active.exchange(new ActiveGraph{2}, std::memory_order_acq_rel);
    if (!retired.push(old_graph)) {
        // Fronta plna: vlastnictvi zustava volajicimu (na ne-RT vlakne smazat / zkusit pozdeji).
        delete old_graph;
    }
    (void)retired.collect();   // volat jen na ne-RT vlakne
    delete active.exchange(nullptr, std::memory_order_acq_rel);
}
```

## Pořadí bajtů (`endian.h`)

Zápis a čtení celých čísel bez znaménka do bajtového bufferu v pevném pořadí, nezávisle na
procesoru: **big-endian** (`Be`, nejvyšší bajt první – síťové pořadí, záhlaví síťových rámců) a
**little-endian** (`Le`, nejnižší bajt první – WAV, ZIP a většina souborových formátů PC).

| Funkce | Co dělá |
|---|---|
| `constexpr void putBe16(uint8_t* out, uint16_t value) noexcept` (a `putBe32` s `uint32_t`, `putBe64` s `uint64_t`) | zapíše 2 / 4 / 8 bajtů od `out[0]`, nejvyšší bajt první |
| `constexpr uint16_t getBe16(const uint8_t* in) noexcept` (a `getBe32` → `uint32_t`, `getBe64` → `uint64_t`) | přečte 2 / 4 / 8 bajtů od `in[0]`, nejvyšší bajt první |
| `constexpr void putLe16(uint8_t* out, uint16_t value) noexcept` (a `putLe32` s `uint32_t`, `putLe64` s `uint64_t`) | zapíše 2 / 4 / 8 bajtů od `out[0]`, nejnižší bajt první |
| `constexpr uint16_t getLe16(const uint8_t* in) noexcept` (a `getLe32` → `uint32_t`, `getLe64` → `uint64_t`) | přečte 2 / 4 / 8 bajtů od `in[0]`, nejnižší bajt první |

- Vše ve jmenném prostoru `ithaca::util`, jen hlavička (bez knihovny navíc; stačí cíl `ithaca::core`).
- **Délku hlídá volající:** ukazatel musí mít k dispozici aspoň 2 / 4 / 8 bajtů. Funkce nic
  nekontrolují a chybu nevracejí (jako `memcpy`); před čtením přijatých dat ověřte délku sami.
- Zarovnání se nevyžaduje: pracuje se po bajtech, bez `reinterpret_cast` a bez nedefinovaného
  chování. Funkce jsou `constexpr`, takže jdou použít i v konstantním výrazu, např.
  `static_assert(ithaca::util::getBe16(kMagic) == 0x4954);` nad `constexpr uint8_t kMagic[] = {0x49, 0x54};`.
- Zapisuje se jen do svých 2 / 4 / 8 bajtů, okolní bajty zůstanou.
- Chyby (krátká data, nesmyslná hodnota) řeší kód volajícího; v knihovně se hlásí typem
  `ithaca::Status` z `<ithaca/core/result.h>`: `ithaca::okStatus()` = úspěch,
  `ithaca::makeError(ithaca::ErrorCode::Format, "text")` = chyba (kódy a `Result<T>` viz [`core.md`](core.md)).
  Doporučené kódy: `Format` = data jsou kratší, než formát žádá, nebo hodnota v nich nedává smysl;
  `InvalidArgument` = volající předal hodnotu, která se do pole nevejde (např. délka nad `UINT32_MAX`
  pro 4 B pole); chyby souboru (`NotFound`, `Io`) hlásí kód, který soubor otevírá – `endian.h` soubory nečte.
- Hodnota, která se do pole nevejde, se **tiše ořízne** převodem typu (`static_cast<uint32_t>`);
  kontrolu rozsahu dělá volající před zápisem (viz `makeFrame` níže).

**Proč jen C++ (ne C API ani Python).** Jde o vnitřní pomocníky pro C++ kód nad knihovnou (vlastní
binární formáty, rámce, čítače), ne o funkci protokolu. Volání přes hranici C nebo z Pythonu by
stálo víc než samotný posun bitů; v C je to pár řádků s posuny a Python má modul `struct`
(`struct.pack(">I", x)` = big-endian, `"<I"` = little-endian). Proto `endian.h` nemá protějšek
v `ap_c.h` ani v balíčcích Pythonu.

Příklad (obě pořadí v jednom záhlaví): rozložení je jen ilustrace. Délka v něm počítá **jen data za záhlavím**.

```cpp
#include <ithaca/core/result.h>
#include <ithaca/util/endian.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

// Zahlavi ramce (14 B): 2 B typ (big-endian), 4 B delka dat (big-endian),
// 8 B cas v ms (little-endian); za nim `delka` bajtu dat.
constexpr size_t kFrameHeaderSize = 14;

// Delka dat musi projit 4 B polem; bez kontroly by ji static_cast tise oriznul.
ithaca::Status makeFrame(uint16_t type, uint64_t time_ms, const std::vector<uint8_t>& payload,
                         std::vector<uint8_t>& frame) {
    if (payload.size() > std::numeric_limits<uint32_t>::max()) {
        return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "payload longer than 4 GiB");
    }
    frame.assign(kFrameHeaderSize + payload.size(), 0);
    ithaca::util::putBe16(frame.data(), type);
    ithaca::util::putBe32(frame.data() + 2, static_cast<uint32_t>(payload.size()));
    ithaca::util::putLe64(frame.data() + 6, time_ms);
    std::copy(payload.begin(), payload.end(), frame.begin() + kFrameHeaderSize);
    return ithaca::okStatus();
}

// Cteni: delku hlida volajici - funkce get* ji nekontroluji.
ithaca::Status readFrame(const std::vector<uint8_t>& frame, uint16_t& type, uint64_t& time_ms) {
    if (frame.size() < kFrameHeaderSize) return ithaca::makeError(ithaca::ErrorCode::Format, "frame shorter than its header");
    const uint32_t length = ithaca::util::getBe32(frame.data() + 2);
    if (length != frame.size() - kFrameHeaderSize) return ithaca::makeError(ithaca::ErrorCode::Format, "frame length mismatch");
    type = ithaca::util::getBe16(frame.data());
    time_ms = ithaca::util::getLe64(frame.data() + 6);
    return ithaca::okStatus();
}
```

## UTF-8 validace a deterministické NFC (`utf8.h`)

Hlavička `<ithaca/util/utf8.h>` (jmenný prostor `ithaca::util`, součást `ithaca::core` – vždy k
dispozici i při `ITHACA_LIB_WITH_AP=OFF`, bez ICU a bez I/O) poskytuje přísnou validaci a krácení
UTF-8 podle RFC 3629 a deterministickou normalizaci do tvaru **Unicode NFC (UAX #15)**.

| Funkce | Co dělá | Chyby |
|---|---|---|
| `bool isValidUtf8(std::string_view text) noexcept` | přísná validace RFC 3629 (odmítá overlong sekvence, surrogáty `U+D800..U+DFFF` i hodnoty `> U+10FFFF`) | – |
| `size_t utf8PrefixSize(std::string_view text, size_t max_code_points) noexcept` | počet bajtů nejvýše `max_code_points` platných znaků na začátku `text` | – |
| `size_t utf8TruncateBytes(std::string_view text, size_t max_bytes) noexcept` | největší délka `≤ max_bytes` končící na hranici platného znaku UTF-8 | – |
| `Result<size_t> utf8CodepointCount(std::string_view text) noexcept` | počet Unicode codepointů v platném UTF-8 | `Format` |
| `Result<std::string> normalizeUtf8Nfc(std::string_view input)` | deterministická normalizace UTF-8 do tvaru NFC | `Format` |
| `Result<size_t> utf8NfcEncodedSize(std::string_view input)` | přesný počet bajtů výsledku NFC (pro alokaci cíle `normalizeUtf8NfcInto`) | `Format` |
| `Result<size_t> normalizeUtf8NfcInto(std::string_view input, std::span<uint8_t> output)` | normalizace NFC přímo do paměti volajícího bez heap `std::string`; při chybě celý `output` bezpečně vynuluje | `Format`, `InvalidArgument` |

**Pokrytí vestavěných Unicode NFC tabulek (bez ICU):**

| Oblast Unicode | Mechanismus |
|---|---|
| Latin-1, Latin Extended-A, Latin Extended-B, Latin Extended Additional | vestavěné kanonické rozklady a složení (čeština, němčina, vietnamština aj.) |
| Řečtina (Greek) a azbuka (Cyrillic) | vestavěné kanonické rozklady a složení |
| Hangul (`U+AC00..U+D7A3`, `U+1100..U+11C2`) | algoritmický rozklad a složení podle Unicode Standardu |
| Hiragana a Katakana (dakuten / handakuten `U+3099`, `U+309A`) | vestavěné tabulky + `CCC = 8` |
| Kanonické singletony (např. `U+212B` Å → `U+00C5`, `U+212A` K, `U+2126` Ω) | kanonický rozklad bez zpětného složení |
| Canonical Combining Class (CCC) | tabulka pro `U+0300..U+036F` + `U+3099`/`U+309A` se stabilním řazením a blokováním |

**Bezpečnost pro hesla:** všechny vnitřní dočasné vektory codepointů během NFD/NFC výpočtu hlídá
RAII stráž s `volatile` nulováním. Pro citlivá hesla před předáním do KDF (`argon2id`,
`pbkdf2HmacSha256`) použijte `utf8NfcEncodedSize` + `normalizeUtf8NfcInto` přímo do
`crypto::SecretBytes::mutableView()`, aby normalizované heslo vůbec nevzniklo v běžném `std::string`.
V C ABI (`AP_API_VERSION` 11500) a Pythonu jsou k dispozici `ap_utf8_is_valid` / `ap_utf8_normalize_nfc`
a `ithaca.crypto.utf8_is_valid` / `utf8_normalize_nfc` (též `ithaca.ap.primitives`).

```cpp
#include <ithaca/util/utf8.h>

#include <cstdint>
#include <string>
#include <vector>

ithaca::Result<std::vector<uint8_t>> normalizePasswordIntoBuffer(std::string_view raw_password) {
    const ithaca::Result<size_t> needed = ithaca::util::utf8NfcEncodedSize(raw_password);
    if (!needed.ok()) return needed.error();
    std::vector<uint8_t> out(needed.value());
    const ithaca::Result<size_t> written = ithaca::util::normalizeUtf8NfcInto(raw_password, out);
    if (!written.ok()) return written.error();
    out.resize(written.value());
    return out;
}
```

## Bezpečné názvy souborů (`safe_filename.h`)

Hlavička `<ithaca/util/safe_filename.h>` (jmenný prostor `ithaca::util`, čistá práce s textem bez
jakéhokoli diskového I/O) převádí nedůvěryhodný název souboru (např. jméno přílohy ze sítě) na
bezpečný lokální název pro macOS, Linux i Windows:

- vybere jen poslední segment cesty (za posledním `/` nebo `\`) a zlikviduje sekvence `..`,
- **odstraní řídicí znaky obousměrného textu Unicode BiDi** (`U+061C`, `U+200E`, `U+200F`,
  `U+202A..U+202E` včetně RLO a `U+2066..U+2069`), takže útočník nemůže podvrhnout vizuální příponu,
- nahradí ASCII/C1 řídicí znaky, neplatné UTF-8 bajty a zakázané znaky Windows (`< > : " / \ | ? *`)
  podtržítkem `_`,
- ořízne úvodní a koncové tečky a mezery,
- předřadí `_` rezervovaným jménům Windows (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`, `LPT1`–`LPT9`,
  včetně variant s příponou či mezerou typu `CON .txt`),
- zkrátí výsledek na hranici platného UTF-8 znaku nejvýše na `options.max_bytes` bajtů (výchozí 128)
  se snahou zachovat krátkou příponu,
- při prázdném výsledku vrátí sanitizovaný `options.fallback` (výchozí `"file"`).

V C ABI (`AP_API_VERSION` 11500) a Pythonu je k dispozici `ap_sanitize_filename` a
`ithaca.crypto.sanitize_filename` (též `ithaca.ap.primitives`).

```cpp
#include <ithaca/util/safe_filename.h>

#include <string>

static std::string exportSafeName(std::string_view untrusted) {
    return ithaca::util::sanitizeFilename(untrusted, {.max_bytes = 128, .fallback = "attachment"});
}
```

## Čtení vstupu (`console_input.h`)

Jmenný prostor `ithaca::util`, hlavička `<ithaca/util/console_input.h>`. Všechny funkce jsou `noexcept`, výjimky nehází a nevracejí `Result`: konec vstupu i chyba čtení se hlásí stejně (0 / `false`) a nerozlišují se.

| Funkce | Co dělá |
|---|---|
| `size_t readInput(uint8_t* out, size_t capacity) noexcept` | Přečte ze stdin nejvýš `capacity` bajtů UTF-8 do `out` a vrátí jejich počet. Blokuje, dokud nepřijde aspoň jeden znak; přerušit ho jiná událost nemůže (na Windows lze blokující čtení zrušit jen `CancelSynchronousIo` z jiného vlákna). `capacity` musí být aspoň 4 B (jeden znak UTF-8), jinak vrátí hned 0. Znak se mezi volání nerozdělí: co se nevejde, vrátí příští volání. **0 = konec vstupu nebo chyba**, nikdy „zatím nic“. Windows konzole: čte přes `ReadConsoleW` jen znaky (události myši, fokusu a uvolnění klávesy přeskočí a čeká dál); roura a soubor: bajty beze změny. |
| `bool readInputLine(std::string& line, size_t max_bytes) noexcept` | Jeden řádek bez konce řádku; `false` = konec vstupu nebo chyba. Podrobnosti (délka, Ctrl+Z, míchání s `readInput`) v komentáři hlavičky. |
| `bool inputBuffered() noexcept` | `true` = `readInput` má data, aniž by četl ze systému: na Windows konzoli bajty z posledního `ReadConsoleW`, které si volající ještě nevzal (např. vložený text delší než jeden `readInput`), nebo nespárovaný horní surrogát. Taková data **nemění stav handle konzole** (handle už nemusí být signalizovaný), takže kdo před `readInput` čeká na handle (`WaitForMultipleObjects`), by čekal zbytečně, i navždy: při `true` čekání přeskočí a čte hned. `false` = v mezipaměti nic, čekat na handle. Stav je jeden pro celý proces (stdin procesu). Jiné systémy a roura: vždy `false`. Sám nečte ze systému a nečeká na vstup. |

Vlákna: stdin čte najednou jedno vlákno, funkce se vzájemně vylučují jedním zámkem. `inputBuffered` bere týž zámek: volat ho ze čtecího vlákna (z jiného by čekal za probíhajícím `readInput`).

Čtecí vlákno na Windows konzoli (stop = událost, kterou nastaví jiné vlákno):

<!-- doc-check: skip - jen Windows (windows.h) -->
```cpp
#include <ithaca/util/console_input.h>

#include <windows.h>

#include <cstdint>
#include <vector>

// false = konec vstupu, chyba cekani nebo stop; jinak `size` bajtu UTF-8 v `buffer`.
bool readSome(HANDLE stop, std::vector<uint8_t>& buffer, size_t& size) {
    const HANDLE console = GetStdHandle(STD_INPUT_HANDLE);
    if (!ithaca::util::inputBuffered()) {   // data v mezipameti: handle uz nesignalizuje, necekat
        const HANDLE waits[2] = {stop, console};
        if (WaitForMultipleObjects(2, waits, FALSE, INFINITE) != WAIT_OBJECT_0 + 1) return false;   // stop / WAIT_FAILED
    }
    size = ithaca::util::readInput(buffer.data(), buffer.size());   // buffer.size() >= 4
    return size > 0;   // 0 = konec vstupu nebo chyba
}
```

Pozor: signalizovaný handle konzole může nést jen události bez znaku; `readInput` je přeskočí a blokuje do další klávesy. Kdo potřebuje stop vidět i tehdy, zahodí je před čtením sám (`PeekConsoleInputW` / `ReadConsoleInputW`).

Zastavení čtecího vlákna: stop (událost s ručním resetem, `CreateEventW(nullptr, TRUE, FALSE, nullptr)`) zabere jen během čekání. Když vlákno už blokuje v `readInput` (roura bez dat, konzole po události bez znaku), jiné vlákno zavolá `CancelSynchronousIo` na handle čtecího vlákna (opakovaně, dokud vlákno neskončí – zrušení těsně před vstupem do čtení se mine); `readInput` pak vrátí 0 a vlákno podle stopu pozná, že nejde o konec vstupu. Handle konzole je `GetStdHandle(STD_INPUT_HANDLE)`; stdin je konzole, když `GetConsoleMode(handle, &mode)` uspěje (roura, soubor, chybějící stdin: selže). Na handle roury se čekat nedá (je stále signalizovaný), z roury se proto čte rovnou. Handle čtecího vlákna: s `std::thread` (jeho `native_handle()` není na všech překladačích `HANDLE`) si ho vlákno vezme samo – `DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &self, 0, FALSE, DUPLICATE_SAME_ACCESS)`, záloha `OpenThread(THREAD_TERMINATE | SYNCHRONIZE, FALSE, GetCurrentThreadId())`; s `CreateThread` stačí jeho vrácený handle. `CancelSynchronousIo` potřebuje právo `THREAD_TERMINATE`; `FALSE` s `ERROR_NOT_FOUND` = vlákno zrovna nečte (běžné, opakovat), zruší jen blokující čtení, ne `WaitForMultipleObjects` (to ukončí stop). Opakovat po desítkách ms (např. 20 ms) s mezí (např. 2 s). Když čtení ani pak neskončí, rozhoduje **aplikace** (knihovna proces nikdy neukončuje): vlákno nepřipojí (`std::thread::detach`), vlákno dál drží zámek čtení ithaca, proto aplikace po svém úklidu skončí bez statických destruktorů (`fflush` + `ExitProcess`), aby na zámek nečekaly. Ctrl+C v konzoli: se `ENABLE_PROCESSED_INPUT` ho dostane obsluha `SetConsoleCtrlHandler` (ta nastaví stop a zruší čtení jako výše), bez něj přijde jako bajt 0x03 ve vstupu. Po zrušení zůstane stav čtení konzistentní (nic nepřečteno). `WAIT_FAILED` u čekání = konec čtení (jinak by smyčka točila naprázdno). Čtenář stdin smí být v procesu jen jeden (stav `inputBuffered` je společný). Jinde než na Windows je `inputBuffered` vždy `false` a čeká se přes `poll` na stdin spolu s vlastní rourou probuzení; `readInput` pak data má a neblokuje.

## Chyby

- **Bez platného identifikátoru aplikace knihovna cestu nevydá**: `appDirs`, `configFile`, `configSubdir`,
  `crash::install` i `log::openAppLog` vracejí `InvalidArgument`. Platný identifikátor má 1–48 znaků
  `a-z A-Z 0-9 - _`. Tečka v něm být nesmí: odděluje identifikátor od zbytku jména, takže část jména
  před první tečkou je vždy přesně identifikátor a dvě aplikace (ani `ithaca-legacy` a `ithaca-legacy-gui`)
  se na stejném souboru nepotkají.
- `appDirs` vrací `Io`, když žádné umístění nejde vytvořit nebo do něj zapsat. U výslovně přesměrované
  složky se záložní umístění nezkouší (kdo si složku určil, chce vědět, že nejde použít). Když se použije
  záložní složka v domově, `AppDirs::fallback` je `true` a `note` nese text pro log.
- `configFile` a `configSubdir` vyžadují příponu začínající tečkou, bez lomítek a bez `..`.
- `enableRealtimeAudio` vrací stav a kód systému; selhání není fatální (zvuk běží s běžnou prioritou).
- `systemTotalRamBytes` a `systemAvailableRamBytes` vracejí `0` = neznámé.
- `i18n::tr` vrací při chybějícím překladu anglický klíč.
- Zpráva o pádu se píše „nejlepší snahou“: při chybě zápisu se pád jen neohlásí, proces skončí stejně.

## Příklad

Stejný kód se překládá a spouští jako test `test_util_example` (`tests/util/example_util.cpp`).

```cpp
#include <ithaca/core/result.h>
#include <ithaca/util/config_dir.h>
#include <ithaca/util/crash_handler.h>
#include <ithaca/util/crc32.h>
#include <ithaca/util/utf8_path.h>

#include <cstdint>
#include <fstream>
#include <string>

// Start aplikace: slozka konfigurace, obsluha padu a ulozeni nastaveni.
// `config_override` je prazdny v beznem behu; testy a prenosna instalace sem daji vlastni slozku.
ithaca::Status startApplication(const std::string& config_override) {
    // 1. Spolecna slozka konfigurace. Identifikator aplikace je povinny.
    ithaca::Result<ithaca::util::AppDirs> dirs = ithaca::util::appDirs("ithaca-editor", config_override);
    if (!dirs.ok()) return dirs.error();

    // 2. Obsluha padu: zpravy <app>.crash-*.txt pujdou do teze slozky.
    ithaca::crash::Options crash_options;
    crash_options.app = dirs.value().app;
    crash_options.version = "1.0.0";
    crash_options.dir = dirs.value().config_dir;
    ithaca::Result<ithaca::crash::PreviousRun> previous = ithaca::crash::install(crash_options);
    if (!previous.ok()) return previous.error();
    // previous.value().unclean == true znamena, ze minuly beh spadl (report = cesta ke zprave).

    // 3. Soubor nastaveni se jmenuje podle aplikace: .../ithaca-editor.json
    ithaca::Result<std::string> settings_path = ithaca::util::configFile(dirs.value(), ".json");
    if (!settings_path.ok()) return settings_path.error();

    const std::string settings = "{\"theme\": \"dark\"}";
    std::ofstream file(ithaca::util::u8path(settings_path.value()), std::ios::binary | std::ios::trunc);
    file << settings;
    if (!file) return ithaca::makeError(ithaca::ErrorCode::Io, "cannot write " + settings_path.value());

    // 4. Kontrolni soucet obsahu (napr. pro overeni pri pristim nacteni).
    const uint32_t checksum = ithaca::util::crc32(settings.data(), settings.size());
    (void)checksum;

    ithaca::crash::markCleanExit();   // radny konec behu
    return ithaca::okStatus();
}
```

## Hooky

- **Černá skříňka** (`crash::Options::black_box`): funkce `void(BlackBoxSink sink, void* user)`, kterou
  obsluha pádu zavolá uprostřed pádu; nesmí alokovat ani zamykat. Pro logger procesu je připravena
  `ithaca::log::dumpProcessBlackBox`.
- **Překlady** (`i18n::add`, `i18n::addDefault`, `i18n::addScoped`): aplikace, knihovna i více
  instancí pluginů v jednom procesu mohou své texty registrovat i číst souběžně; stránky modulu si
  zapnou oblast objektem `i18n::Scope`.
