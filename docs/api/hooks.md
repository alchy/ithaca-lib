# `ithaca::hooks` – kontrakty hook vrstvy

Cíl CMake `ithaca::hooks` (hlavičkový, staví se vždy). Stav: **milník M3, kontrakt je pracovní** –
zmrazí se po bráně M3b.

## Účel

Hook vrstva je jediné místo, kde se GUI potkává s enginem, se službami a s úlohami na pozadí.
Knihovna dává **obecný mechanismus** (žádné hudební ani avataří typy); konkrétní fasádu
(`PlayerHooks`, hooky kroku editoru) si napíše každá aplikace nad těmito rozhraními.

Celá vrstva se vejde na jednu stránku – pět rozhraní a tři datové struktury:

| Co | K čemu | Kdo ho implementuje |
|---|---|---|
| `ISnapshotSource<State>` | stav na požádání: zdroj zkopíruje stav do připravené struktury (bez alokace) | real-time engine (fasáda přehrávače) |
| `IStateStream<State>` | proud stavů: poslední publikovaný neměnný snímek + číslo verze | služby (`tasks::Service`, M4) |
| `ICommandQueue<Command>` | typované příkazy dovnitř služby za běhu | služby |
| `IServiceControl` | start, pauza, pokračování, stop, stav služby | služby |
| `IParamSet` | parametry podle stálého id; knihovna z něj umí vykreslit panel | enginy, efekty, služby |
| `Progress`, `JobInfo`, `LockInfo` | data o úlohách pro seznam úloh a zamykání ovladačů | správce úloh (`tasks::JobManager`, M4) |

Nic dalšího ve vrstvě není: žádná obecná struktura příkazu, žádná sběrnice událostí, žádný „zdroj
výsledku“. Výsledky úloh doručuje správce úloh; příkazy jsou buď typované pro službu
(`ICommandQueue`), nebo obyčejné typované metody fasády aplikace.

**Čtyři pravidla, která stačí znát:**

1. **GUI čte snímky a posílá příkazy.** Nikdy nedostane holý ukazatel dovnitř běžícího enginu a nikdy
   na engine, úlohu ani službu nečeká.
2. **Okamžitá cesta.** Co je bezpečné udělat hned, udělá se hned na vlákně GUI: nota (bezzámková
   fronta), nastavení parametru (`IParamSet::set` = zápis atomiky), příkaz službě (`post`). Žádné
   čekání na další snímek – u not by to přidalo 16 ms latence.
3. **Odložená cesta jen pro změny struktury** (složení řetězu efektů, přidání objektu): fasáda je
   provede na začátku dalšího snímku (`view::IApp::onFrameBegin`), nikdy uprostřed kreslení.
4. **Velká data vlastnictvím.** Příkaz nebo metoda fasády nese `std::shared_ptr<const T>` na neměnná
   data (blok PCM, rozpracovaná banka, pole poloh) – ne kopii a ne holý ukazatel.

A jedno pravidlo pro úlohy: **běžící úloha nezamyká okno.** Zamkne se jen skupina ovladačů nad daty,
která úloha právě drží (`LockInfo` → `view::Ui::beginLocked`); zbytek okna zůstává živý.

## Závislosti

- Jen `core` – a z něj jen `core/result.h` (`Status` u `IServiceControl::start`). Proto vrstvu smí
  vložit engine, modul i stránka GUI.
- Žádné třetí strany, žádná vlákna, žádné I/O.
- Připojení: `target_link_libraries(moje-aplikace PRIVATE ithaca::hooks)`, vkládání
  `#include <ithaca/hooks/params.h>`.

## Vlákna a real-time

| Co | Vlákno |
|---|---|
| `ISnapshotSource::snapshot` | GUI, jednou za snímek; implementace nesmí čekat ani alokovat (čte atomiky nebo bere krátký zámek) |
| `IStateStream::latest`, `version` | libovolné – snímek je neměnný a sdílený |
| `ICommandQueue::post` | GUI (nebo jiné podle implementace); neblokuje |
| `IServiceControl::*` | GUI; všechna volání jsou žádosti a neblokují |
| `IParamSet::get`, `set`, `setEnabled` | GUI; `set` se provede hned (zápis atomiky) |
| `Progress` a funkce `setProgress*`, `progressFraction` | libovolné, `RT-SAFE` (pevné buffery, žádná alokace) |
| `JobInfo`, `LockInfo`, `lockFromJobs` | GUI (nesou `std::string`, nejsou pro real-time cestu) |

Audio vlákno z hook vrstvy nic nevolá. Směr je vždy GUI → zdroj.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/hooks/state.h` | `ISnapshotSource<State>`, `IStateStream<State>` |
| `ithaca/hooks/command.h` | `ICommandQueue<Command>` a tři pravidla pro příkazy |
| `ithaca/hooks/service.h` | `ServicePhase`, `ServiceStatus`, `IServiceControl`, `servicePhaseName` |
| `ithaca/hooks/params.h` | `ParamKind`, `ParamInfo`, příznaky `kParam*`, `IParamSet`, `resetToDefaults` |
| `ithaca/hooks/progress.h` | `Progress`, `ProgressValue`, `setProgressPhase/Message/Value`, `progressFraction`, `progressValue` |
| `ithaca/hooks/jobs.h` | `JobId`, `JobState`, `JobInfo`, `LockInfo`, `jobStateName`, `jobFinished`, `lockFromJobs` |

Referenční pravdou jsou komentáře v hlavičkách; tato stránka signatury neopisuje.

## Klíčové typy

- **`ISnapshotSource<State>`** – `snapshot(State& out)`. Typ `State` patří aplikaci (např.
  `PlayerState` se 128 klávesami). Kopie do struktury volajícího, žádný `shared_ptr` za snímek.
- **`IStateStream<State>`** – `latest()` vrací `shared_ptr<const State>`, `version()` číslo verze.
  Stránka si pamatuje poslední viděnou verzi a data převezme, jen když se změní.
- **`ICommandQueue<Command>`** – `post(command)` vrací pořadové číslo příkazu (1, 2, 3 …). Služba hlásí
  poslední zapracovaný příkaz v `ServiceStatus::applied_command`, takže stránka pozná, zda stav už její
  příkaz odráží (např. tah kotvy).
- **`IServiceControl`** – `start()` (vrací `Status`), `pause()`, `resume()`, `stop()`, `status()`.
  `ServicePhase` má čtyři hodnoty: `Stopped`, `Running`, `Waiting` (běží, ale nemá co počítat),
  `Failed`. Pauza je příznak `paused`, ne další fáze.
- **`IParamSet`** – `count`, `info(index)`, `indexOf(id)`, `get`, `set`, `defaultOf`, `valueName`,
  volitelný vypínač skupiny `hasEnable/enabled/setEnabled`.
  - Stálé id (`"master.gain"`) slouží konfiguraci, presetům a automatizaci. Stránka si index zjistí
    jednou (`indexOf`) a dál pracuje s indexem.
  - `defaultOf` je metoda, ne pole v `ParamInfo`: výchozí hodnota se smí změnit za běhu (jiný načtený
    nástroj). Na ní stojí RESET, dvojklik a značka „změněno“.
  - `valueName(index, value)` dává jména hodnot druhu `Choice`; `nullptr` = bez jmen.
  - Příznaky: `kParamReadOnly`, `kParamLog`, `kParamHidden`, `kParamSetup`, `kParamNextNote`.
  - Měřič, volič předvoleb, graf a vlastní pohled modulu do `IParamSet` **nepatří** – zůstávají v
    `params::IParamPage` v `ithaca-legacy`, které si nad ním napíše adaptér.
- **`Progress`** – `done`, `total` (0 = neznámo), `phase[24]`, `message[120]`, až 4 doplňkové údaje
  (`ProgressValue { key, value }`: bajty, strop paměti …). Pevné buffery: kopie každý snímek nealokuje.
- **`JobInfo`** – snímek jedné úlohy: `id`, `label`, `kind`, `state`, `progress`, `error`, `log_path`,
  `locks` (klíče dat), `cancellable`, `waiting_for`.
- **`LockInfo`** – `locked`, `job`, `job_label`. Klíče dat jsou řetězce, které definuje aplikace
  (`"head.anchors"`); shoda je přesná, žádná hierarchie.

## Chyby

- Rozhraní hook vrstvy výjimky nevyhazují. Chybu vrací jen `IServiceControl::start()` (`Status`, např.
  `Busy`); selhání služby za běhu je fáze `Failed` s textem v `ServiceStatus::error`.
- `IParamSet::indexOf` hlásí neznámé id hodnotou `-1`; `set` vrací `false` u parametru jen pro čtení
  nebo u indexu mimo rozsah. Hodnota mimo rozsah se ořízne.
- `ICommandQueue::post` vrací `0`, když příkaz zahodí (služba neběží).
- Selhání úlohy je stav `JobState::Failed` s textem v `JobInfo::error`; úloha zůstane v seznamu, dokud
  ji uživatel neodklidí.
- Texty (`label`, `error`, `message`) jsou anglicky; GUI je překládá.

## Příklad

Stejný kód se překládá a spouští jako test `test_hooks_example` (`tests/hooks/example_hooks.cpp`).

```cpp
#include <ithaca/hooks/jobs.h>
#include <ithaca/hooks/params.h>
#include <ithaca/hooks/state.h>

#include <string>
#include <vector>

// Stav, ktery prehravac vydava do GUI. Typ patri aplikaci, knihovna ho nezna.
struct PlayerState {
    int   voices = 0;
    float peak = 0.f;
};

// Fasada aplikace (hook vrstva): JEDINE, co stranky GUI z prehravace vidi. Uvnitr drzi engine,
// stranky ho nikdy nedostanou do ruky.
class PlayerHooks : public ithaca::hooks::ISnapshotSource<PlayerState> {
public:
    virtual ithaca::hooks::IParamSet& masterParams() = 0;
    virtual void noteOn(int key, int velocity) = 0;                       // okamzita cesta
    virtual void listJobs(std::vector<ithaca::hooks::JobInfo>& out) = 0;  // snimek uloh pro GUI
};

// Co stranka dela kazdy snimek: precte stav, nastavi parametr, zjisti zamek nad daty.
struct FrameResult {
    int  voices = 0;
    bool gain_applied = false;
    bool bank_locked = false;
};

FrameResult oneFrame(PlayerHooks& hooks, float wanted_gain) {
    FrameResult result;

    // 1. Stav: jedna kopie za snimek, zadny ukazatel do enginu.
    PlayerState state;
    hooks.snapshot(state);
    result.voices = state.voices;

    // 2. Parametr podle staleho id. Index se hleda jednou; set() plati HNED.
    ithaca::hooks::IParamSet& master = hooks.masterParams();
    const int gain = master.indexOf("master.gain");
    if (gain >= 0) result.gain_applied = master.set(gain, wanted_gain);

    // 3. Zamek: drzi nekdo data banky? Zamkne se jen skupina ovladacu nad nimi, ne okno.
    std::vector<ithaca::hooks::JobInfo> jobs;
    hooks.listJobs(jobs);
    result.bank_locked = ithaca::hooks::lockFromJobs(jobs.data(), static_cast<int>(jobs.size()), "bank.current").locked;
    return result;
}
```

## Hooky

Tato vrstva **je** hook vrstva knihovny. Kdo co implementuje:

- **aplikace** – fasádu nad enginem (`ISnapshotSource`, `IParamSet`, typované metody pro noty a velká
  data) ve vlastní složce `hooks/`; stránky GUI vkládají jen `ithaca/view/*`, `ithaca/hooks/*` a tuto
  fasádu;
- **vrstva `tasks`** (M4) – `IStateStream`, `ICommandQueue`, `IServiceControl` nad `tasks::Service` a
  plnění `JobInfo` / `LockInfo` ve správci úloh;
- **vrstva `view`** – čte `IParamSet`, `JobInfo`, `LockInfo` a `ServiceStatus` ve widgetech
  `paramPanel`, `jobList`, `jobBadge`, `beginLocked` a `serviceControls`;
- **testy** – falešné zdroje `testkit::FakeParamSet`, `FakeSnapshotSource`, `FakeStateStream`,
  `FakeCommandQueue`, `FakeServiceControl` ([testkit.md](testkit.md)).

Typovaná zadní vrátka do enginu (`extension()`) knihovna nenabízí; kde je aplikace potřebuje, zůstanou
schovaná za typovanou metodou její fasády.
