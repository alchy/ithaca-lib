# `ithaca::artifact` – normalizovaný soubor mezi moduly (komponenta `artifact`)

Cíl CMake `ithaca::artifact` (STATIC). Staví na [`io`](io.md), [`core`](core.md), [`log`](log.md)
a [`util`](util.md). Formát hlavičky popisuje [`protocols/artifact-header.md`](../protocols/artifact-header.md).

## Účel

Moduly (kroky workflow) se potkávají **výhradně přes soubory** – i za běhu (rozhodnutí D4, D5).
Modul svůj výstup průběžně přepisuje, navazující modul sleduje změnu. Vrstva `artifact` k tomu dává:

- **hlavičku** – malý čitelný JSON: formát, verze, číslo revize, stav rozpracováno / hotovo, původ
  (kdo a z čeho soubor vytvořil), otisky;
- **přílohy** – velká data vedle hlavičky (binární JSON s číselnými poli, PNG …);
- **atomický zápis** hlavičky a příloh jako celku a **konzistentní čtení**;
- **`ThrottledWriter`** – omezení četnosti průběžného zápisu (výchozí odstup 2 s);
- **`Watcher`** – sledování změn na pracovním vlákně (dotaz jednou za 500 ms);
- **aktuálnost** výstupu vůči vstupům čistě z hlaviček, **úplnou kontrolu** otisků a nástroj
  příkazové řádky `ithaca-artifact`.

Banka `.ithaca` hudebních modulů artefaktem není (rozhodnutí O13).

## Závislosti

- `io` (`Vfs`, `IFileHandle`, `IFileWriter`, `Json`, binární JSON), `core` (`Result`, verze knihovny),
  `util` (`crc32`, `nowIso`), `log` (jediné varování: zánik `ThrottledWriter` s nezapsaným stavem).
- `ithaca::json` veřejně: `Header::data` je `io::Json`.
- Vlákna (`Threads::Threads`) pro pracovní vlákno `Watcher`.

## Vlákna a real-time

Nic z `artifact` není RT-bezpečné.

| Část | Vlákno |
|---|---|
| `readHeader`, `open`, `write`, `validate`, `readJsonAttachment`, `readAttachmentBytes`, `describe`, `runCli` | libovolné **mimo audio a GUI** (čtou a píšou disk) |
| `parseHeader`, `headerToJson`, `checkType`, `freshness`, `makeInputRef`, `summarizeJson` | libovolné mimo RT (jen paměť) |
| `ThrottledWriter` | **jedno vlákno** – vlákno služby modulu; objekt není pro souběžné volání |
| `Watcher::watch`, `unwatch`, `poll` | libovolné, **i GUI**: jen krátký zámek fronty, nikdy nečekají na disk |
| `Watcher::scanNow` | libovolné mimo audio a GUI (čte disk na volajícím vlákně) |
| pracovní vlákno `Watcher` | čte hlavičky; `Vfs` mu musí dovolit volání z jiného vlákna |

**Jeden artefakt smí zapisovat jen jeden zapisovatel** (jeden modul, jedno vlákno). Čtenářů může být
libovolně mnoho, i v jiných procesech.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/artifact/artifact.h` | `Header`, `State`, `InputRef`, `FileRef`, `Producer`, `ArtifactType`; `readHeader`, `parseHeader`, `headerToJson`, `checkType`; `Attachment`, `jsonAttachment`, `bytesAttachment`, `write`; `Snapshot`, `open`, `readJsonAttachment`, `readAttachmentBytes`; `validate`; `Freshness`, `CurrentInput`, `freshness`, `makeInputRef` |
| `ithaca/artifact/throttled_writer.h` | `ThrottledWriter` – `offer`, `tick`, `flush`, `flushFinal` |
| `ithaca/artifact/watcher.h` | `Watcher`, `Change`, `ChangeKind` |
| `ithaca/artifact/inspect.h` | `describe`, `summarizeJson`, `runCli` (logika nástroje `ithaca-artifact`) |

## Klíčové typy

### Soubory na disku

```
project/eye/
  eye.artifact.json            hlavicka (text JSON, typicky stovky bajtu)
  eye.r57.lid_curves.msgpack   priloha revize 57 (binarni JSON)
  eye.r41.canvas.png           priloha, ktera se od revize 41 nezmenila
```

Jméno přílohy je `<základ>.r<revize>.<jméno><přípona>`; základ je jméno hlavičky bez `.artifact.json`
(nebo bez `.json`). Přílohy leží vždy ve složce hlavičky.

### Hlavička – `artifact::Header`

```json
{
  "artifact": 1,
  "format": "ithaca-eye-fit",
  "version": 2,
  "revision": 57,
  "status": "draft",
  "updated": "2026-12-06T10:21:44Z",
  "fingerprint": "r57-3b9f02c1",
  "producer": { "module": "eye", "module_version": "0.3.0", "app": "ithaca-editor", "lib": "0.1.0" },
  "inputs": [
    { "role": "tracking", "format": "ithaca-head-tracking", "version": 1,
      "path": "../tracking/tracking.artifact.json", "revision": 17, "fingerprint": "r17-77a0e4d2" }
  ],
  "files": [
    { "name": "lid_curves", "path": "eye.r57.lid_curves.msgpack", "bytes": 48213, "fingerprint": "c01a55e0" }
  ],
  "data": { "frames_used": 42, "error_px": 1.8 }
}
```

| Pole | Význam | Kdo ho vyplní |
|---|---|---|
| `artifact` | verze tvaru samotné hlavičky (`kHeaderSchemaVersion` = 1) | `write` |
| `format`, `version` | jméno formátu (anglicky) a jeho verze ≥ 1 | modul |
| `revision` | pořadové číslo zápisu, roste o jedna | `write` |
| `status` | `draft` (bude se měnit) / `final` (hotovo) – v kódu `artifact::State` | modul / `ThrottledWriter` |
| `updated` | čas zápisu, ISO 8601 UTC | `write` |
| `fingerprint` | otisk obsahu `r<revize>-<crc>` | `write` |
| `producer` | modul, jeho verze, aplikace, verze `ithaca-lib` | modul (`lib` doplní `write`) |
| `inputs` | z čeho výstup vznikl: role, formát, verze, cesta, revize a otisk vstupu | modul (`makeInputRef`) |
| `files` | přílohy: jméno, soubor, velikost, otisk (CRC-32), nepovinný klíč obsahu | `write` |
| `data` | malá metadata modulu (objekt; doporučený strop 64 kB, tvrdý strop hlavičky 1 MiB) | modul |

**Otisky počítá zapisovatel při zápisu.** Otisk přílohy je CRC-32 jejích bajtů, počítaný průběžně
během zápisu (žádné druhé čtení). Otisk hlavičky je CRC-32 z otisků a velikostí příloh a z pole
`data`, s číslem revize vpředu. Čtenář otisky jen porovnává jako řetězce.

### Atomický zápis – `artifact::write`

Navazující modul nesmí nikdy vidět novou hlavičku se starou přílohou. Pořadí zápisu:

1. **Přílohy.** Každá do dočasného souboru a přejmenováním na jméno **s číslem nové revize**. Nové
   jméno nikdy nepřepíše soubor, na který odkazuje platná hlavička – dokud není zapsána hlavička,
   nové přílohy nikdo nevidí.
2. **Hlavička** – dočasný soubor a přejmenování. Teprve tímto jedním atomickým krokem začne nová
   revize platit.
3. **Úklid.** Smažou se přílohy, na které neodkazuje **nová ani předchozí** hlavička. Rozhoduje odkaz,
   ne číslo revize: nezměněná příloha nese staré číslo a zůstává.

Důsledky:

- Selže-li krok 1 nebo 2 (plný disk, pád), platí dál celá předchozí revize. Osiřelé přílohy uklidí
  příští zápis. Číslo nové revize je vždy vyšší než číslo předchozí hlavičky i všech příloh ve
  složce, takže nový soubor nikdy nepřepíše osiřelou přílohu stejného jména.
- Čtenář, který přečetl hlavičku revize N, své přílohy najde i po zápisu revize N+1. Když je
  zapisovatel rychlejší (N+2), přílohy revize N už neexistují – proto čtenář nepoužívá
  `readHeader` + vlastní otevírání, ale **`artifact::open`**: přečte hlavičku, otevře všechny přílohy
  a když některá chybí, přečte hlavičku znovu a zkusí novou revizi (nejvýš 8×, pak `Busy`).
  Otevřené přílohy drží `Snapshot` a jdou dočíst i poté, co je zapisovatel smaže.
- **Příloha, která se nezměnila, se nepřepisuje.** Buď má stejný *klíč obsahu* (`Attachment::key`,
  například číslo verze dat v modulu) – pak se zápisová funkce vůbec nezavolá –, nebo vyjde stejný
  otisk a velikost – pak se nový dočasný soubor zahodí. Hlavička v obou případech odkáže na starý soubor.
  Otisk je CRC-32: u přílohy stálé velikosti je pravděpodobnost, že se změněný obsah mylně vyhodnotí
  jako nezměněný, 2⁻³² na zápis. Modul, kterému to vadí, dává příloze klíč obsahu, který se s každou
  změnou liší.
- **Mezipaměť není artefakt.** Náhledy snímků, výřezy a podobné tisíce souborů se do příloh nedávají.

Testy: pořadí zápisů (`MemVfs::commitLog`), selhání každého jednotlivého přejmenování
(`MemVfs::setCommitHook`), čtení uprostřed zápisu, přesně načasovaný zapisovatel mezi čtením hlavičky
a příloh a souběh zapisovatele se třemi čtenáři přes skutečné soubory (200 kol).

### Čtení

- `readHeader` – jen malá hlavička (stav záložek, sledování změn). Přílohy neotvírá.
- `checkType(header, {format, version_min, version_max})` – jiný formát nebo neznámá verze je chyba
  `Format` s textem, například `artifact 'ithaca-eye-fit' has format version 3, this program reads versions 1 to 2`.
- `open` → `Snapshot` (hlavička + otevřené přílohy jedné revize); `readJsonAttachment` dekóduje přílohu
  s binárním JSON (kodek podle přípony), `readAttachmentBytes` vrátí bajty.
- `validate` – úplná kontrola: velikosti a otisky příloh (čte po 1 MiB), otisk hlavičky, volitelně typ.

### Aktuálnost – `artifact::freshness`

`freshness(output, current_inputs)` porovná otisky uložené ve výstupu (`Header::inputs`) s hlavičkami
dnešních vstupů. **Nic nečte z disku a nic nepočítá** – jen řetězce.

| Výsledek | Kdy |
|---|---|
| `Missing` | výstup neexistuje (`output == nullptr`) |
| `Fresh` | každý použitý vstup má dnes stejný otisk a verzi a žádný vstup nepřibyl |
| `Stale` | vstup se změnil, zmizel, nebo přibyl vstup, o kterém výstup neví |
| `Invalid` | na místě vstupu leží soubor jiného formátu |

Pravidlo pro moduly: rozpracovaný vstup → rozpracovaný výstup. `final` smí modul vydat, jen když
byly `final` všechny vstupy, ze kterých počítal.

### `artifact::ThrottledWriter`

Služba modulu volá `offer(make)` po každé iteraci a `tick()` ve své smyčce. První nabídka a nabídka
po uplynutí odstupu (výchozí **2 s**) se zapíše hned; jinak se `make` odloží (novější nahradí starší)
a zapíše ji `tick()`, jakmile odstup uplyne. **Poslední stav se zapíše vždy, pokud služba volá
`tick()` a na konci `flush()` nebo `flushFinal()`**: `flush()` zapíše odložený stav hned,
`flushFinal(make)` konečný stav se statusem `final`. Objekt nemá vlastní vlákno ani časovač a jeho
destruktor nezapisuje (odložená `make` už může ukazovat na zaniklé objekty) – jen zapíše varování do logu. Funkce `make` se volá
jen při skutečném zápisu, takže se data zbytečně nepřipravují. Hodiny jde dosadit (testy používají
falešné). Při chybě zápisu zůstává stav odložený a příští `tick()` to zkusí znovu.

### `artifact::Watcher`

Vlastní pracovní vlákno jednou za **500 ms** přečte hlavičky sledovaných artefaktů; žádné systémové
notifikace, stejné chování na macOS i Windows. `poll(change)` jen vyzvedne změnu z fronty – smí se
volat z GUI vlákna a nikdy nečeká na disk.

| `ChangeKind` | Kdy |
|---|---|
| `Updated` | artefakt se objevil nebo má jinou revizi či otisk než posledně (`Change::header`) |
| `Removed` | artefakt, který už byl vidět, zmizel |
| `Invalid` | hlavička nejde přečíst – poškozený soubor (`Change::error`) |

Každý stav se ohlásí jednou. Více změn mezi dvěma vyzvednutími se sloučí do posledního stavu (fronta
drží nejvýš jednu změnu na cestu). Hlavička se čte při každém dotazu celá (kolem 15 µs); porovnání
velikosti a času změny souboru se záměrně nepoužívá – dvě revize mají často stejnou velikost a čas
souboru může být hrubý.

### Nástroj `ithaca-artifact`

Zdroj `examples/ithaca-artifact/`, program `build/examples/ithaca-artifact/ithaca-artifact`.

```
ithaca-artifact dump <soubor>     čitelný JSON: hlavička + shrnutí příloh
ithaca-artifact header <soubor>   jen hlavička
ithaca-artifact verify <soubor>   úplná kontrola otisků a velikostí
```

`dump` velká data nevypisuje: číselné pole nahradí `{"$array": {"dtype", "shape", "bytes"}}`, binární
blok `{"$binary": počet}`, dlouhé seznamy zkrátí. Návratový kód: 0 v pořádku, 1 artefakt nejde
přečíst nebo neprošel kontrolou, 2 špatné použití.

### Měření kodeků binárního JSON

Program `build/tests/artifact/ithaca_bench_codecs` (není v `ctest`). Mac s Apple M4 Pro, sestavení
Release, soubory v dočasné složce přes `nativeVfs()`, medián ze tří běhů, čtení z diskové mezipaměti.
Data nejsou komprimovaná, takže velikost je u všech kodeků stejná (režie desítek bajtů).

| Data | Kodek | Velikost [MiB] | Zápis [ms] | Čtení [ms] | Binární blok po čtení |
|---|---|---|---|---|---|
| síť 50 tis. vrcholů (vrcholy, normály, UV, 100 tis. trojúhelníků) | MessagePack | 2,68 | 2,2 | 5,8 | ano |
| | CBOR | 2,68 | 2,2 | 6,3 | ano |
| | BJData | 2,68 | 2,8 | 68,0 | **ne – pole čísel** |
| pole 10 000 × 68 × 2 float32 | MessagePack | 5,19 | 4,1 | 11,1 | ano |
| | CBOR | 5,19 | 4,4 | 11,1 | ano |
| | BJData | 5,19 | 4,4 | 160,8 | **ne – pole čísel** |
| plátno RGBA 4096 × 4096 uint8 | MessagePack | 64,00 | 54,1 | 141,0 | ano |
| | CBOR | 64,00 | 65,4 | 140,1 | ano |
| | BJData | 64,00 | 54,1 | 1 689,9 | **ne – pole čísel** |

Závěr:

- **MessagePack a CBOR jsou rovnocenné** (rozdíly jsou v šumu měření). Výchozí zůstává **MessagePack**;
  CBOR je plnohodnotná náhrada změnou jedné konstanty.
- **BJData je s nlohmann/json 3.11.3 nevhodný**: binární blok zapíše jako typované pole a při čtení
  z něj udělá pole čísel – čtení je 12–15× pomalejší, v paměti 16 B na prvek (plátno 64 MiB zabere
  přes 1 GiB; jeho čtení se proto měří jen s přepínačem `--bjdata-canvas`) a `arrayFromJson` takový
  objekt odmítne.
- Čtení je 2,5× pomalejší než zápis, protože dekodér nlohmann kopíruje blok bajt po bajtu. Kdyby to
  vadilo, řešením je vlastní čtení bloku, ne jiný kodek.

**Cena průběžného zápisu velkého plátna (otázka O14):**

| Operace nad plátnem 4096 × 4096 RGBA (64 MiB) | Čas [ms] |
|---|---|
| `artifact::write`, plátno se změnilo (kódování + otisk + zápis + přejmenování) | 80,5 |
| `artifact::write`, plátno se nezměnilo (stejný klíč obsahu, příloha se nepíše) | 0,22 |
| `artifact::readHeader` (to, co dělá `Watcher` dvakrát za sekundu) | 0,014 |
| `artifact::open` + `readJsonAttachment` (navazující modul načte plátno) | 144,3 |
| `artifact::validate` (přepočet otisku 64 MiB) | 32,7 |

Přepsat celé plátno jednou za 2 s tedy stojí asi 80 ms na straně zapisovatele a 145 ms na straně
čtenáře – kolem 11 % jednoho jádra při nepřetržitých změnách a 32 MiB/s zápisu na disk. Odstup 2 s
je s tím v pořádku. Paměť: zápis jednu kopii dat (blok se do JSON přesouvá a kodek píše rovnou do
souboru), čtení krátkodobě asi čtyřnásobek (258 MiB pro 64 MiB). Co měření **nepokrývá**: skutečný
(studený) disk, nahrání textury do grafické karty a Windows. Když se plátno nemění, zápis nestojí nic –
modul má proto přílohám dávat klíč obsahu.

## Chyby

- `readHeader`: `NotFound` (soubor není), `Format` (není to JSON, chybí povinné pole – text ho jmenuje –,
  špatný typ pole, hlavička nad 1 MiB, neznámá verze tvaru hlavičky: `header schema version 2 is not
  supported (this library reads version 1)`). Zkrácená hlavička je vždy `Format` (test zkouší každé
  zkrácení).
- Cesta přílohy v hlavičce je nedůvěryhodný vstup: smí to být jen jméno souboru vedle hlavičky
  (žádné složky, žádné `..`), jinak `Format`.
- `checkType`: `Format` s oběma verzemi nebo formáty v textu.
- `write`: `InvalidArgument` (prázdný formát, verze < 1, `data` není objekt nebo je příliš velké,
  špatné či opakované jméno přílohy, chybí zápisová funkce) – odmítne se dřív, než se cokoli zapíše;
  `Io` (zápis selhal, platí dál předchozí revize); chyba ze zápisové funkce přílohy se vrátí se
  jménem přílohy.
- `open`: `NotFound` (hlavička nebo příloha chybí), `Format` (příloha má jinou velikost než v hlavičce),
  `Busy` (zapisovatel přepisuje rychleji, než jde artefakt otevřít).
- `validate`: `Format` s popisem – `attachment … is damaged: fingerprint …, the header says …` nebo
  `artifact header was changed after writing`.
- `readJsonAttachment`: `NotFound` (taková příloha není), `Unsupported` (přípona není binární JSON),
  `Format` (poškozená data).
- `Watcher` chyby nevrací: nečitelná hlavička je změna `Invalid`.
- Poškozená hlavička zápisu nebrání: `write` odvodí číslo revize ze jmen příloh ve složce a artefakt
  přepíše platnou revizí.
- Windows: smazání přílohy, kterou má čtenář otevřenou, může selhat – úklid chybu ignoruje a zkusí to
  při příštím zápisu. **Na Windows to zatím nikdo nespustil.**

## Příklad

Stejný kód se překládá a spouští jako test `test_artifact_example` (`tests/artifact/example_artifact.cpp`).

```cpp
#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/throttled_writer.h>
#include <ithaca/artifact/watcher.h>
#include <ithaca/core/result.h>
#include <ithaca/io/ndarray.h>

#include <string>
#include <utility>
#include <vector>

// Dva moduly spojene JEN souborem. Modul "tracking" prubezne zapisuje body obliceje, modul
// "fit" jeho vystup sleduje, cte a zapisuje vlastni vysledek s odkazem na vstup.

// --- modul A: zapisovatel ---------------------------------------------------------------------

// Stav sluzby modulu tracking (uvnitr modulu se predava v pameti).
struct TrackingState {
    std::vector<float> points_xy;   // x0, y0, x1, y1, ...
    int frames_done = 0;
};

// Pripravi hlavicku a prilohu z aktualniho stavu. Vola se jen kdyz se opravdu zapisuje.
ithaca::artifact::ThrottledWriter::MakeFn makeTrackingArtifact(const TrackingState& state) {
    return [&state](ithaca::artifact::Header& header, std::vector<ithaca::artifact::Attachment>& attachments) -> ithaca::Status {
        namespace io = ithaca::io;
        header.format = "ithaca-head-tracking";
        header.version = 1;
        header.producer.module = "tracking";
        header.producer.app = "ithaca-editor";
        header.data["frames_done"] = state.frames_done;   // jen mala metadata

        // Velka data patri do prilohy: pole {dtype, shape, data} v binarnim JSON.
        io::NdArray points = io::makeArray<float>({state.points_xy.size() / 2, 2}, state.points_xy.data(), state.points_xy.size());
        ithaca::Result<io::Json> points_json = io::arrayToJson(std::move(points));
        if (!points_json.ok()) return points_json.error();
        io::Json body;
        body["points"] = points_json.take();
        attachments.push_back(ithaca::artifact::jsonAttachment("points", std::move(body)));
        return ithaca::okStatus();
    };
}

// Jedna iterace sluzby: spocita dalsi snimek a nabidne stav k zapisu. Zapisovac sam ohlida,
// aby se nezapisovalo casteji nez jednou za 2 s.
ithaca::Status trackingIteration(TrackingState& state, ithaca::artifact::ThrottledWriter& writer) {
    state.frames_done += 1;
    state.points_xy.push_back(static_cast<float>(state.frames_done));
    state.points_xy.push_back(static_cast<float>(state.frames_done) * 0.5f);
    return writer.offer(makeTrackingArtifact(state));
}

// --- modul B: ctenar ----------------------------------------------------------------------------

// Zpracuje jednu zmenu vstupu: overi format, precte prilohu z TEZE revize jako hlavicku a zapise
// vlastni vystup. Rozpracovany vstup -> rozpracovany vystup.
ithaca::Status fitFromTracking(ithaca::io::Vfs& vfs, const std::string& tracking_path, const std::string& fit_path) {
    namespace artifact = ithaca::artifact;
    namespace io = ithaca::io;

    // Hlavicka + otevrene prilohy z jedne revize (i kdyz zapisovatel prave prepisuje).
    ithaca::Result<artifact::Snapshot> input = artifact::open(vfs, tracking_path);
    if (!input.ok()) return input.error();

    // Jiny format nebo neznama verze = jasna chyba, ne tichy nesmysl.
    const artifact::ArtifactType expected{"ithaca-head-tracking", 1, 1};
    ithaca::Status status = artifact::checkType(input.value().header, expected);
    if (!status.ok()) return status;

    ithaca::Result<io::Json> body = artifact::readJsonAttachment(input.value(), "points");
    if (!body.ok()) return body.error();
    if (!body.value().contains("points")) return ithaca::makeError(ithaca::ErrorCode::Format, "tracking artifact has no points");
    ithaca::Result<io::NdArray> points = io::arrayFromJson(std::move(body.value()["points"]));
    if (!points.ok()) return points.error();

    // Vypocet modulu (tady jen pocet bodu).
    artifact::Header output;
    output.format = "ithaca-head-fit";
    output.version = 1;
    output.producer.module = "fit";
    output.status = input.value().header.status;   // draft vstup -> draft vystup
    output.inputs.push_back(artifact::makeInputRef("tracking", tracking_path, input.value().header));
    output.data["points_used"] = points.value().shape.empty() ? 0 : points.value().shape[0];

    ithaca::Result<artifact::Header> written = artifact::write(vfs, fit_path, std::move(output));
    return written.ok() ? ithaca::okStatus() : written.error();
}

// Smycka modulu B: vyzvedne zmeny (neblokuje - smi se volat i z GUI vlakna) a na kazdou reaguje.
// Vraci pocet zpracovanych zmen.
int fitPump(ithaca::io::Vfs& vfs, ithaca::artifact::Watcher& watcher, const std::string& fit_path) {
    int handled = 0;
    ithaca::artifact::Change change;
    while (watcher.poll(change)) {
        if (change.kind != ithaca::artifact::ChangeKind::Updated) continue;   // smazany / poskozeny vstup: neni z ceho pocitat
        if (fitFromTracking(vfs, change.path, fit_path).ok()) ++handled;
    }
    return handled;
}

// Je vystup modulu B aktualni? Jen z hlavicek, nic se nepocita.
ithaca::artifact::Freshness fitFreshness(ithaca::io::Vfs& vfs, const std::string& tracking_path, const std::string& fit_path) {
    namespace artifact = ithaca::artifact;
    const ithaca::Result<artifact::Header> output = artifact::readHeader(vfs, fit_path);
    const ithaca::Result<artifact::Header> tracking = artifact::readHeader(vfs, tracking_path);
    return artifact::freshness(output.ok() ? &output.value() : nullptr,
                               {{"tracking", tracking.ok() ? &tracking.value() : nullptr}});
}
```

## Hooky

Komponenta `artifact` nemá hooky hook vrstvy; mezi moduly je kanálem soubor. Místa, kde modul
dosazuje vlastní chování:

- **`Attachment::write`** – funkce, která zapíše obsah přílohy do `io::IFileWriter` (libovolný formát);
- **`ThrottledWriter::MakeFn`** – příprava hlavičky a příloh, volaná jen při skutečném zápisu;
- **`ThrottledWriter::ClockFn`** – hodiny (testy dosazují falešné);
- **`io::Vfs`** – disk, paměť nebo vlastní obal.

Vrstva `workflow` (M4) nad tím postaví krok workflow: `Watcher` na vstupy, služba, `ThrottledWriter`
na výstup.
