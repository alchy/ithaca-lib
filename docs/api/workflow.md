# `ithaca::workflow` – moduly kroků workflow (komponenta `workflow`)

Cíl CMake `ithaca::workflow` (STATIC). Staví na [`artifact`](artifact.md), [`tasks`](tasks.md),
[`io`](io.md), [`core`](core.md) a kontraktech [`view`](view.md) a [`hooks`](hooks.md).
Návrh: [`architecture.md`](../architecture.md), kap. 9.2–9.3.

## Účel

Každý krok workflow je **samostatný modul** (rozhodnutí D4) a s ostatními se potkává **výhradně
přes soubory** – i za běhu (rozhodnutí D5). Vrstva `workflow` k tomu dává:

- **`IWorkflowStep`** – kontrakt modulu kroku: vstupní a výstupní artefakty s formátem a verzí,
  život kroku, vlastní stránka, vstupní bod bez okna;
- **`StepRegistry`** – registr kroků: přihlášení modulu jednou funkcí, **strom** (podzáložky –
  modul oka nebo úst jako samostatný krok pod fitem), **explicitní propojení** výstup → vstup
  a **více zdrojů na roli**;
- **stav kroku z hlaviček artefaktů** – `Ready`, `Draft`, `Done`, `Stale`, `Blocked` a souhrn
  `fresh` / `stale` / `missing`; nic se nepřepočítává, jen se porovnávají řetězce v hlavičkách;
- **`Session`** – relace: soubory každého kroku podle propojení, hlavičky v paměti plněné
  `artifact::Watcher`, stav všech kroků pro záložky bez čtení disku na vlákně GUI;
- **`ArtifactService`** – služba, která svůj výstupní artefakt průběžně zapisuje sama (časovač
  místo ručního `tick()`);
- **`runStepCli`** – hotový vstupní bod příkazové řádky: krok nad uloženými vstupy.

## Závislosti

- `artifact` (hlavička, `freshness`, `Watcher`, `ThrottledWriter`), `tasks` (`JobManager`, `Service`),
  `io` (`Vfs`), `core`.
- `view` jen kvůli podpisu `IWorkflowStep::draw(view::Ui&, view::Box)` – stránka kroku kreslí přes
  kontrakt, takže modul jde přeložit a testovat **bez okna**; `workflow` nezná `gui`.
- `workflow` **nezná** `process`: podproces patří modulu, ne vrstvě kroků.

## Vlákna a real-time

Nic z `workflow` není RT-bezpečné.

| Volání | Vlákno |
|---|---|
| `IWorkflowStep::info`, `inputs`, `outputs` | libovolné, bez I/O |
| `IWorkflowStep::open`, `close`, `bake`, `runHeadless` | pracovní vlákno nebo program příkazové řádky – čtou a píšou disk, **ne GUI** |
| `IWorkflowStep::onFrameBegin`, `draw`, `blockedReason` | GUI – nesmějí číst disk ani čekat |
| `Session::pump`, `status`, `steps`, `paths`, `setRunning`, `setFailed`, `step`, `isOpen` | **GUI** – nikdy nečtou disk |
| `Session::configure`, `refreshNow`, `open`, `close` | čtou disk – při startu, jinak ne z GUI |
| `evaluateStep`, `inputKey`, `makeInputRef`, `StepRegistry` (čtení) | libovolné, jen paměť |
| `readHeaders`, `defaultState`, `runStepCli`, `pumpUntil` | čtou disk nebo blokují – **ne GUI** |
| `ArtifactService` (`offerArtifact`, `finishArtifact`, `makeArtifact`, `onTick`) | vlákno služby |

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/workflow/step.h` | `IWorkflowStep`, `StepInfo`, `Slot`, `StepState`, `StepPaths`, `StepContext`, `stepStateName` |
| `ithaca/workflow/registry.h` | `StepRegistry`, `Registrar`, `Link`, `StepNode` |
| `ithaca/workflow/state.h` | `evaluateStep`, `StepStatus`, `StepFlags`, `HeaderCache`, `CachedHeader`, `readHeaders`, `defaultState`, `inputKey`, `makeInputRef` |
| `ithaca/workflow/session.h` | `Session`, `SessionSpec` |
| `ithaca/workflow/artifact_service.h` | `ArtifactService<State, Command>`, `kArtifactTickMs` |
| `ithaca/workflow/cli.h` | `runStepCli`, `pumpUntil` |

Test shody modulu je v [`testkit`](testkit.md): `ithaca/testkit/step_conformance.h`.

## Klíčové typy

### Modul kroku – `IWorkflowStep`

| Část | Význam |
|---|---|
| `info()` → `StepInfo` | `id` (= adresář = jméno v příkazové řádce), `title`, `version` (jde do `artifact::Producer`), `parent` (prázdné = hlavní záložka; jinak id kroku, pod kterým je modul podzáložkou), `order` |
| `inputs()`, `outputs()` → `Slot` | `role`, `type` (formát a rozsah verzí), `optional`, `many` (více souborů na roli) |
| `open(context)` / `close()` | načte vstupy a rozpracovaný stav, spustí vlastní služby / zastaví je a zapíše poslední stav |
| `bake()` | „zapeče“ výsledek jako `final` pro další krok |
| `hasPage()`, `onFrameBegin()`, `draw(ui, area)` | vlastní stránka (záložka); krok bez GUI vrací `false` |
| `runHeadless(args)` | stejná práce bez okna (příkazová řádka, testy); `0` = úspěch |
| `blockedReason()` | vlastní důvod, proč krok na tomto stroji nemůže pracovat (chybí zařízení pro trénink); prázdné = může |

`StepContext` je vše, co krok od okolí dostane: `vfs`, `work_dir`, `inputs` (role → cesty
k hlavičkám), `outputs` (role → cesta), `jobs` (správce úloh) a `watcher` (sledování změn vstupů
za běhu – **patří jen tomuto kroku**). Žádný jiný modul v tom není.

Pravidla modulu: vkládá jen knihovnu a sebe, **nikdy jiný modul**; o sousedech ví jen přes formáty
artefaktů; **žádný typ stavu služby neopouští modul**; vnitřní soubory drží ve svém `work_dir`;
všechno, co jde z okna, jde i přes `runHeadless` (stejný kód, ne druhá implementace).

Odchylka od návrhu: návrh měl v rozhraní `state()`, které si krok počítal sám. Stav teď počítá
**knihovna** z hlaviček (jednotně pro všechny kroky a bez čtení disku na vlákně GUI); krok přispívá
jen metodou `blockedReason()`.

### Registr – `StepRegistry`

Modul se přihlásí **jednou funkcí** `void install_<modul>(workflow::Registrar&)`; žádná
samoregistrace statickými objekty. Registr se naplní při startu a pak se nemění.

- `steps()` – **strom** do hloubky: hlavní kroky podle `order` a hned za každým jeho podzáložky
  (`StepNode::depth`); `children(parent)` – přímé podzáložky.
- `check()` – chyby přihlášení (opakované id, prázdná továrna, id se liší od `info().id`,
  neznámý rodič, cyklus rodičů, opakovaná role).
- `checkLinks(links)` – **propojení je explicitní** (`Link{from_step, from_role, to_step, to_role}`,
  popis workflow aplikace): role musí existovat, formát výstupu = formát vstupu, rozsahy verzí se
  musí překrývat, více propojení na roli jen s `many`, žádný cyklus. Nehádá se podle formátu –
  dva kroky smějí vydávat stejný formát (model hlavy z fitu a model upravený modulem oka) a je
  jasné, který kdo čte.

Přidání modulu = nový adresář + řádek v seznamu CMake aplikace + řádky v popisu workflow.

### Stav kroku z hlaviček – `evaluateStep`

| `StepState` | Kdy |
|---|---|
| `Blocked` | povinný vstup není propojen, chybí, nejde přečíst nebo má jiný formát či verzi; nebo krok sám hlásí `blockedReason()` |
| `Ready` | vstupy jsou, žádný výstup ještě neexistuje |
| `Stale` | některý výstup vznikl z jiné revize vstupu, než jaká dnes leží na disku (vstup se změnil, přibyl nebo ubyl) |
| `Draft` | výstupy jsou čerstvé, ale některý je rozpracovaný (`draft`) nebo ještě chybí |
| `Done` | všechny výstupy existují, jsou `final` a čerstvé |
| `Running`, `Failed` | říká volající (`StepFlags`: běží úloha nebo služba kroku; poslední běh selhal) |

Pořadí rozhodování: `Running` > `Failed` > `Blocked` > `Ready` > `Stale` > `Draft` > `Done`.
`StepStatus` nese i `reason` a souhrnnou aktuálnost výstupů (`artifact::Freshness`: `Missing`,
`Fresh`, `Stale`, `Invalid`).

`evaluateStep(inputs, outputs, paths, headers, flags)` je čistá funkce nad hlavičkami v paměti
(`HeaderCache`: cesta → hlavička) – smí se volat z GUI. `defaultState(step, context)` hlavičky
přečte z disku (příkazová řádka, testy). **Otisky se nepočítají při dotazu** – spočítal je
zapisovatel artefaktu.

**Více zdrojů na roli.** `artifact::freshness` páruje vstupy podle role. U role s `many` má proto
každý soubor vlastní klíč `role#index` (`inputKey`). Stejný klíč musí krok zapsat do
`Header::inputs` svého výstupu – k tomu je `makeInputRef(slot, index, path, header)`:

<!-- doc-check
#include <ithaca/workflow/state.h>
namespace workflow = ithaca::workflow;
ithaca::artifact::Header output, input_header; workflow::Slot slot; size_t source_index; std::string path;
-->
```cpp
output.inputs.push_back(workflow::makeInputRef(slot, source_index, path, input_header));   // source_index = poradi souboru v roli
```

### Relace – `Session`

`Session::configure(spec)` z registru a popisu workflow (`SessionSpec`: složka projektu, `links`,
`sources`) sestaví běžící projekt:

| Soubor kroku | Cesta |
|---|---|
| výstup role | `<projekt>/<krok>/<role>.artifact.json` |
| pracovní složka | `<projekt>/<krok>/work` |
| vstup role | výstupní soubor propojeného kroku (`links`), nebo vnější zdroj (`sources`: krok → role → cesty; importovaná videa, šablona) |

Relace všechny tyto soubory sleduje jedním `artifact::Watcher` a jejich hlavičky drží v paměti.
`pump()` (GUI, jednou za snímek) převezme změny **bez čtení disku** a přepočítá stavy; `status(id)`
vrátí stav pro záložku. Tok změny mezi dvěma moduly:

```
krok A prepise vystup -> Watcher precte hlavicku (pracovni vlakno) -> pump() -> krok B je Stale
krok B prepocita a zapise vystup s novymi odkazy na vstupy       -> pump() -> krok B je Draft / Done
```

`open(id)` otevře krok s jeho soubory a **vlastním Watcherem** (změny svých vstupů si krok vyzvedá
sám), `close(id)` ho zavře. `setRunning` a `setFailed` doplní to, co z hlaviček poznat nejde.
`refreshNow()` přečte hlavičky hned na volajícím vlákně (start, testy).

**Otevřený návrh (2026-12, úkol `lib-gaps`, neimplementováno): kroky po zdrojích.** Projekt editoru
avatara má výstupy typu `extractor/<zdroj>/tracking.artifact.json` – **tentýž krok běží jednou pro
každý zdroj** (video, kamera). `Session` dnes zná jen jednu instanci kroku a pevnou cestu
`<projekt>/<krok>/<role>.artifact.json`, proto ji editor nepoužívá a stav záložek čte z hlaviček sám.
(`sources/<zdroj>.source…` už pokrývá `SessionSpec::sources`, `texture/work/…` odpovídá
`<projekt>/<krok>/work`.) Pouhá šablona cesty s `{source}` nestačí – ze dvou zdrojů by vznikly dva
výstupy téže role a stav kroku by nebyl jednoznačný. Návrh:

1. `SessionSpec::instances`: krok → seznam klíčů instancí (`{"extractor", {"cam1", "cam2"}}`). Relace
   vytvoří instance s id `extractor@cam1` (každá vlastní `StepPaths`, stav, `open`/`close`), registr
   kroků se nemění.
2. Cesty instance: `<projekt>/<krok>/<klíč>/<role>.artifact.json` a `<projekt>/<krok>/<klíč>/work`
   (výchozí šablona `{step}/{instance}/{role}`; volitelně `SessionSpec::path_templates` pro jinou
   strukturu bez zásahu do kroků).
3. Propojení: `Link` z kroku s instancemi na krok bez instancí dá vstupu role s `many` **všechny**
   výstupy instancí; `Link` mezi dvěma kroky se stejnými klíči spojí instance se stejným klíčem.
4. Stav nadřazené záložky = nejhorší stav instancí (Blocked > Failed > Stale > Draft > Done), instance
   jsou podzáložky (`StepNode` už strom umí).

Rozsah: `session.cpp` (sestavení cest a stavů), `checkLinks`, testy a `hello-steps`; odhadem jeden
samostatný úkol, proto zde jen návrh. Do té doby aplikace drží vlastní seznam artefaktů a změny
sleduje přes `artifact::Watcher::watchFolder`.

### Služba se zápisem artefaktu – `ArtifactService`

Služba žije uvnitř modulu a ven mluví jen souborem. `ArtifactService<State, Command>` spojuje
[`tasks::Service`](tasks.md) s [`artifact::ThrottledWriter`](artifact.md) tak, aby aplikace nikde
nevolala `tick()` ručně:

| Krok | Kdo |
|---|---|
| po každém `publish()` zavolat `offerArtifact()` | autor služby; první stav a stav po uplynutí odstupu se zapíše hned, jinak se odloží |
| zapsat odložený stav, jakmile odstup uplyne | **časovač služby** (`onTick`, výchozí po 250 ms) – i když služba čeká nebo je pozastavená |
| na konci `finishArtifact(final)` v `onStop()` | autor služby; `final` jen když byly `final` všechny vstupy |
| připravit obsah: `makeArtifact(header, attachments)` | autor služby; volá se jen při skutečném zápisu |

Výchozí nejkratší odstup zápisů je 2 s. `artifactRevision()`, `artifactWrites()` a `artifactError()`
smí číst kterékoli vlákno. Třída odvozená od služby musí v destruktoru zavolat `stopAndWait()`.

### Příkazová řádka – `runStepCli`

```
<program> steps
<program> state <id> --in role=cesta [--in ...] --out role=cesta [--out ...]
<program> step  <id> --in role=cesta [--in ...] --out role=cesta [--out ...] [--work slozka] [-- argumenty kroku]
```

`steps` vypíše strom kroků s kontrakty, `state` stav spočítaný z hlaviček, `step` krok otevře,
zavolá `runHeadless(argumenty)` a zavře. Roli s `many` lze zadat vícekrát. Návratový kód: `0`
úspěch, `1` krok selhal nebo je `Blocked`, `2` špatné použití. V programu stačí
`return workflow::runStepCli(registry, argc, argv);`.

`pumpUntil(jobs, done, timeout_ms)` je pomůcka pro `runHeadless` v programu příkazové řádky: pumpuje
správce úloh na volajícím vlákně, dokud podmínka neplatí. V aplikaci s oknem pumpuje jen vlákno GUI.

### Test shody modulu – `testkit::checkStepConformance`

Nad uloženou sadou vstupů ověří kontrakt modulu: bez povinného vstupu `Blocked`; se vstupy
`runHeadless` skončí nulou; vzniknou deklarované výstupy, projdou `artifact::validate` a nesou
v `inputs` revize a otisky skutečných vstupů; `final` jen z `final` vstupů; po přepsání vstupu
novou revizí `Stale`; stránka se vykreslí do `RecordingUi` bez pádu. Vrací seznam porušení.

### Ukázka `examples/hello-steps`

Dva moduly spojené jen souborem formátu `demo-count`: služba kroku `count` počítá na pozadí
a průběžně přepisuje výstup, krok `report` změnu sleduje a přepočítává. Přerušenou práci další
spuštění dokončí (naváže na to, co už ve výstupu je).

```
build/examples/hello-steps/hello-steps run /tmp/hello-steps --items 60
build/examples/hello-steps/hello-steps steps
build/examples/hello-steps/hello-steps step report \
    --in count=/tmp/hello-steps/count/count.artifact.json --out report=/tmp/report.artifact.json
```

## Chyby

- `StepRegistry::check`: `InvalidArgument` s výčtem problémů (`step 'a' is registered twice; …`).
- `StepRegistry::checkLinks`: `InvalidArgument` (neznámý krok nebo role, více zdrojů na roli bez
  `many`, cyklus), `Format` (jiný formát nebo verze: `link fit.head -> old.head: output is
  'ithaca-head-shape' v2-2, input expects 'ithaca-head-shape' v1-1`).
- `Session::configure`: chyby registru a propojení; `InvalidArgument` (prázdná složka projektu,
  zdroj pro neznámý krok nebo roli) – při chybě zůstane relace, jak byla.
- `Session::open`: `NotFound` (neznámý krok), chyba z `IWorkflowStep::open`.
- Stav kroku chyby nevrací: problém je stav `Blocked` nebo `Stale` s textem v `reason`
  (`input 'numbers' is missing (/p/numbers.artifact.json)`).
- `runStepCli`: návratový kód a text v `err` (neznámý krok vypíše seznam známých).
- `ArtifactService`: chyba zápisu neshodí službu; je v `artifactError()` a zápis se zkusí znovu
  při dalším tiku.

## Příklad

Stejný kód se překládá a spouští jako test `test_workflow_example` (`tests/workflow/example_workflow.cpp`).

<!-- doc-check
#define CHECK(expression) (void)(expression)   // doctest v testu
-->
```cpp
#include <ithaca/artifact/artifact.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/workflow/cli.h>
#include <ithaca/workflow/registry.h>
#include <ithaca/workflow/session.h>
#include <ithaca/workflow/state.h>
#include <ithaca/workflow/step.h>

#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace ithaca;

// --- Modul kroku "double": precte cislo ze vstupu "source" a vyda dvojnasobek ---------------------
// O kroku, ktery vstup vyrabi, nevi nic - zna jen format artefaktu "demo-number".
class DoubleStep : public workflow::IWorkflowStep {
public:
    workflow::StepInfo info() const override { return {"double", "Double", "1.0.0", "", 20}; }
    std::vector<workflow::Slot> inputs() const override { return {{"source", {"demo-number", 1, 1}, false, false}}; }
    std::vector<workflow::Slot> outputs() const override { return {{"result", {"demo-number", 1, 1}, false, false}}; }

    Status open(workflow::StepContext& context) override {
        context_ = &context;                              // soubory, spravce uloh a Watcher kroku
        return okStatus();
    }
    void close() override { context_ = nullptr; }
    Status bake() override { return compute(); }
    int runHeadless(const std::vector<std::string>&) override { return compute().ok() ? 0 : 1; }

private:
    Status compute() {
        const std::string& source_path = context_->inputs.at("source").front();
        Result<artifact::Header> source = artifact::readHeader(context_->vfs, source_path);
        if (!source.ok()) return source.error();

        artifact::Header output;
        output.format = "demo-number";
        output.version = 1;
        output.producer.module = "double";
        output.status = source.value().status;            // rozpracovany vstup -> rozpracovany vystup
        output.data["value"] = source.value().data["value"].get<int>() * 2;
        // Z ceho vystup vznikl: podle toho knihovna pozna, ze je zastaraly.
        output.inputs.push_back(workflow::makeInputRef(inputs()[0], 0, source_path, source.value()));
        Result<artifact::Header> written = artifact::write(context_->vfs, context_->outputs.at("result"), output);
        return written.ok() ? okStatus() : written.error();
    }
    workflow::StepContext* context_ = nullptr;
};

// Modul se prihlasi JEDNOU funkci.
void install_double(workflow::Registrar& registrar) {
    registrar.addStep("double", [] { return std::make_unique<DoubleStep>(); });
}

// Vnejsi zdroj: soubor, ktery nevyrabi zadny krok (importovana data s hlavickou).
static void writeSource(io::Vfs& vfs, int value) {
    artifact::Header header;
    header.format = "demo-number";
    header.version = 1;
    header.status = artifact::State::Final;
    header.data["value"] = value;
    CHECK(artifact::write(vfs, "/import/number.artifact.json", header).ok());
}

static void exampleWorkflow() {
    io::MemVfs vfs;                                       // v aplikaci io::nativeVfs()
    tasks::JobManager jobs(2);
    workflow::StepRegistry registry;
    registry.install(install_double);

    // Popis workflow aplikace: kde lezi projekt, ktere soubory jsou vstupem ktereho kroku.
    workflow::SessionSpec spec;
    spec.project_dir = "/project";
    spec.sources["double"]["source"] = {"/import/number.artifact.json"};
    workflow::Session session(vfs, registry, jobs);
    CHECK(session.configure(spec).ok());
    CHECK(session.status("double").state == workflow::StepState::Blocked);    // vstup jeste neni

    writeSource(vfs, 21);
    session.refreshNow();                                 // v GUI staci session.pump() jednou za snimek
    CHECK(session.status("double").state == workflow::StepState::Ready);

    // Spocitat krok (z okna tlacitkem; tady primo).
    Result<workflow::IWorkflowStep*> step = session.open("double");
    CHECK(step.ok());
    CHECK(step.value()->runHeadless({}) == 0);
    session.close("double");
    session.refreshNow();
    CHECK(session.status("double").state == workflow::StepState::Done);

    // Vstup se zmenil -> krok je zastaraly; stav se pozna jen z hlavicek souboru.
    writeSource(vfs, 50);
    session.refreshNow();
    CHECK(session.status("double").state == workflow::StepState::Stale);

    // Tentyz krok z prikazove radky nad ulozenymi vstupy (v programu: runStepCli(registry, argc, argv)).
    std::ostringstream out, err;
    const int code = workflow::runStepCli(registry,
        {"step", "double", "--in", "source=/import/number.artifact.json",
         "--out", "result=/project/double/result.artifact.json"}, vfs, out, err);
    CHECK(code == 0);
    CHECK(out.str() == "step 'double': ok, state Done\n");
    CHECK(artifact::readHeader(vfs, "/project/double/result.artifact.json").value().data["value"] == 100);
}
```

## Hooky

Místa, kde se modul a aplikace do vrstvy napojují:

| Hook | Kdo ho píše | K čemu |
|---|---|---|
| `install_<modul>(workflow::Registrar&)` | modul | přihlášení kroků do registru |
| `IWorkflowStep` | modul | kontrakty, život kroku, stránka, běh bez okna |
| `IWorkflowStep::draw(view::Ui&, view::Box)` | modul | stránka kroku přes kontrakt [`view`](view.md); testuje se `testkit::RecordingUi` |
| `ArtifactService::makeArtifact` | modul | obsah průběžně zapisovaného výstupu |
| `SessionSpec` (`links`, `sources`) | aplikace | popis workflow: které výstupy plní které vstupy |
| `Session::status` → `view::StepTab` | aplikace | stav a důvod každé záložky (`ui.stepTabs`) |

Služby kroku se s jeho stránkou potkávají přes kontrakty [`hooks`](hooks.md) (`IStateStream`,
`ICommandQueue`, `IServiceControl`); mezi kroky žádný hook v paměti není – jen soubory.
