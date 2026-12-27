# `ithaca::tasks` – úlohy na pozadí a služby (komponenta `tasks`)

Cíl CMake `ithaca::tasks` (STATIC). Staví na [`core`](core.md), [`log`](log.md) a kontraktech
[`hooks`](hooks.md). Na `tasks` staví [`process`](process.md) (podprocesy) a [`workflow`](workflow.md)
(moduly kroků). Návrh: [`architecture.md`](../architecture.md), kap. 7.1–7.4.

## Účel

Dvě věci, které aplikace potřebuje, aby **běžící práce nikdy nezamkla okno**:

- **`JobManager`** – správce jednorázových úloh: více úloh souběžně pod **stropem vláken**, fronta
  s prioritami, **výlučné zámky dat** (zamknou se jen ovladače nad stejnými daty), kooperativní
  zrušení, nezrušitelná úloha, „poslední vyhrává“ a doručení výsledku na vlákně GUI v `pump()`.
- **`Service`** – dlouho žijící objekt s vlastní smyčkou: příkazy dovnitř **za běhu** (změna
  parametru bez restartu), **neměnné snímky stavu s verzí** ven, start / pauza / pokračování / stop
  a pravidelný tik (například pro průběžný zápis výstupního souboru).

Základní pravidlo: **vlákno GUI nikdy nečeká na výpočet.** Vše, co GUI volá (`submit`, `cancel`,
`list`, `lockOf`, `pump`, `post`, `latest`, `status`), drží nejvýš krátký zámek nad malou strukturou.

## Závislosti

- `hooks` veřejně: `JobInfo`, `JobState`, `LockInfo`, `Progress`, `IServiceControl`, `IStateStream`,
  `ICommandQueue` jsou součást rozhraní – GUI je čte, aniž by `tasks` znalo.
- `core` (`Result`, `Status`), `log` (varování o neúspěšné úloze a o opuštěných vláknech).
- Vlákna (`Threads::Threads`). Žádná cizí knihovna, žádné I/O.
- `tasks` **nezná** podprocesy, soubory ani GUI. Zápis výstupního artefaktu služby proto řeší až
  `workflow::ArtifactService` (vrstva `workflow` smí znát `artifact` i `tasks`).

## Vlákna a real-time

**Nic z `tasks` není RT-bezpečné** (zámky, alokace, podmínkové proměnné). Na audio cestě se
`Service`, `Mailbox` ani `Published` nesmějí použít – tam zůstává bezzámková fronta a atomiky
(kap. 7.4 návrhu); připravená RT-bezpečná primitiva poskytuje [`util`](util.md)
(`ithaca/util/triple_buffer.h`, `ithaca/util/rt_retire_queue.h`, `ithaca/util/denormals.h`).

| Volání | Vlákno |
|---|---|
| `JobManager::submit`, `cancel`, `cancelAll`, `dismiss`, `list`, `lockOf`, `idle`, `requestShutdown` | libovolné, **i GUI** – neblokují |
| `JobManager::pump` | **GUI** (vždy stejné vlákno); zavolá `on_done` a na nic nečeká |
| `JobFn` (funkce úlohy), `JobContext::set*`, `step`, `idleBegin`, `idleEnd` | vlákno úlohy |
| `JobManager::waitShutdown`, destruktor `JobManager` | **ne z GUI vlákna** uprostřed práce (jen při ukončování) |
| `Service::start`, `pause`, `resume`, `stop`, `status`, `post`, `latest`, `version` | libovolné, **i GUI** – žádosti, neblokují |
| `onStart`, `onCommand`, `step`, `onTick`, `onStop`, `publish` | vlákno služby |
| `ServiceCore::stopAndWait`, `Mailbox::waitFor`, `JobContext::idleEnd` | blokují – **ne z GUI vlákna** |

Blokující volání hlídá v ladicím sestavení `assert`, pokud aplikace při startu označí vlákno GUI
(`tasks::markGuiThread()`).

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/tasks/job_manager.h` | `JobManager`, `JobSpec`, `JobContext`, `JobResult`, `JobFn`, `DoneFn`, `cancelledResult`, `failedResult` |
| `ithaca/tasks/service.h` | `Service<State, Command>`, `ServiceCore`, `ServiceOptions`, `StepResult` |
| `ithaca/tasks/mailbox.h` | `Mailbox<Command>` – příkazy dovnitř, každý s pořadovým číslem |
| `ithaca/tasks/published.h` | `Published<State>` – neměnný snímek s verzí ven |
| `ithaca/tasks/thread_rules.h` | `defaultThreadLimit`, `threadLimitFrom`, `kThreadLimitEnv`; `markGuiThread`, `isGuiThread`, `clearGuiThread` |

## Klíčové typy

### Strop vláken (rozhodnutí D7)

Procesy projektu smějí dohromady použít **nejvýš polovinu jader**. `JobManager` to vynucuje jako
**rozpočet vláken**:

- strop `maxParallel()` je výchozí `defaultThreadLimit()` = `hardware_concurrency() / 2`, nejméně 1
  (deleguje na společný SSOT `util::workerBudget(1, 1024)` / `util::workerBudgetFrom` v
  `ithaca/util/parallel.h`); proměnná prostředí `ITHACA_JOBS` (stejná jako u wrapperů překladu) ho
  přepíše; aplikace ho smí nastavit konstruktorem nebo `setMaxParallel()`;
- každá úloha říká v `JobSpec::threads`, **kolik vláken ze stropu zabere** (výchozí 1; hodnota se
  ořízne na 1 až strop). Úloha se spustí, až je tolik vláken volných; přidělený počet čte přes
  `JobContext::threads()` – tolik vláken smí sama použít a **totéž číslo předá podprocesu**
  (`process::runProcessJob` → `ITHACA_THREADS`);
- **součet `threads` všech právě počítajících úloh nikdy nepřekročí strop** (`usedThreads()`,
  `peakThreads()`; test `strop vlaken neni nikdy prekrocen`);
- úloha, která **spí a nepočítá** (služba čekající na příkaz, pozastavená služba), svá vlákna
  dočasně vrací: `JobContext::idleBegin()` a před dalším výpočtem `idleEnd()`, které počká na volný
  rozpočet (má přednost před frontou). `Service` to dělá sama, takže strop platí i pro služby.

Odchylka od návrhu: návrh měl pevný výchozí strop 3 a služby (`dedicated_thread`) do něj
nepočítal. Rozhodnutí D7 má přednost – počítají se všichni, služby jen když opravdu počítají.

### Úloha – `JobSpec`, `JobFn`, `JobContext`, `JobResult`

| Pole `JobSpec` | Význam |
|---|---|
| `label`, `kind` | popisek (anglicky, GUI přeloží) a druh pro filtr a limity (`setKindLimit("nn", 1)`) |
| `locks` | výlučné klíče dat, viz Zámky |
| `priority` | vyšší číslo jde ve frontě dřív; při shodě rozhoduje pořadí podání |
| `threads` | kolik vláken ze stropu úloha zabere |
| `cancellable` | `false` = **běžící** úlohu nejde přerušit (načtení nástroje). `JobInfo::cancellable` je `false`, seznam úloh neukáže Zrušit a `cancel()` ji nechá doběhnout. Čekající úlohu zrušit jde vždy |
| `replace_key` | **„poslední vyhrává“**: nová úloha zruší *čekající* úlohy se stejným klíčem; běžící doběhne |
| `may_abandon` | při ukončení se na úlohu nečeká déle než `setAbandonTimeoutMs` (zavření MIDI portu) |
| `reject_if_busy` | při kolizi zámku vrátí `submit` hned `Busy` místo čekání ve frontě |
| `dedicated_thread` | dlouho žijící služba: ve frontě má přednost před úlohami |

Funkce úlohy dostane `JobContext`: hlásí průběh (`setTotal`, `setDone`, `step`, `setPhase`,
`setMessage`, `setValue`, `setLogPath`) a **musí se pravidelně ptát `cancelled()`** – zrušení je
kooperativní. Vrací `JobResult` (`error`, `result_path`, `data_json`); `error.ok()` = úspěch.
Vyhozená výjimka se zachytí a úloha skončí `Failed` s kódem `Internal`.

### Fronta, pořadí a stavy

Úloha se spustí na vlastním vlákně, jakmile (1) nikdo nedrží její klíče dat, (2) není vyčerpán
limit jejího druhu a (3) je volný rozpočet vláken. Pořadí ve frontě: služby, vyšší priorita,
pořadí podání. Úloha čekající **na zámek nebo limit druhu nebrzdí** pozdější úlohy nad jinými
daty; úloha čekající **na rozpočet** pozdější úlohy brzdí (jinak by velká úloha nikdy nepřišla na
řadu). Proč čeká, říká `JobInfo::waiting_for` (`head.anchors locked by job 7`).

| Stav (`hooks::JobState`) | Kdy |
|---|---|
| `Queued` | čeká ve frontě |
| `Running` | běží |
| `Cancelling` | běžící úloha dostala žádost o zrušení a ještě dobíhá |
| `Succeeded` / `Failed` / `Cancelled` | skončila; `Failed` má text v `JobInfo::error` |

Úloha je `Cancelled`, když vrátí chybu `Cancelled`, nebo když byla (zrušitelná) požádána
o zrušení – i kdyby pak vrátila úspěch. **Konečný stav je v `list()` vidět hned**, jak úloha
doběhne, a hned se uvolní její zámky (další úloha startuje bez čekání na GUI).

### Doručení výsledku – `pump()`

`on_done(info, result)` se **nevolá na vlákně úlohy**, ale v `pump()` – na vlákně, které `pump()`
volá (GUI, jednou za snímek). Pořadí doručení = pořadí, v jakém úlohy skončily; každá podaná úloha
je doručena **právě jednou** (i zrušená ve frontě a nahrazená přes `replace_key`). Stránka tak mění
svůj stav bez zámků. `on_done` smí podat další úlohu – řetěz kroků není zvláštní třída.

Po doručení zmizí ze seznamu úlohy `Succeeded` a `Cancelled`; `Failed` zůstává, dokud ji uživatel
neodklidí (`dismiss`).

### Zámky dat – jen kolidující ovladače

Jediný účel: **dvě úlohy nesmějí současně pracovat nad stejnými daty.** Klíče (`"head.anchors"`,
`"file.head_obj"`) definuje aplikace; shoda je přesná, zámek výlučný, bez hierarchie. Knihovna
**nikdy nezamyká celé okno**:

<!-- doc-check
#include <ithaca/tasks/job_manager.h>
#include <ithaca/view/ui.h>
extern ithaca::view::Ui& ui; extern ithaca::tasks::JobManager& jobs; float value; ithaca::view::SliderSpec spec;
-->
```cpp
ui.beginLocked(jobs.lockOf("head.anchors"));     // sede ovladace + tooltip s popiskem ulohy
ui.sliderFloat("chin_height", "CHIN HEIGHT", value, spec);
ui.endLocked();
// prepinani kroku, nahledy, 3D kamera a ostatni panely zustavaji zive
```

`lockOf(key)` vrací `hooks::LockInfo` (drží někdo klíč, která úloha, její popisek) – stejnou
odpověď jako `hooks::lockFromJobs(list(), key)`. **Služby zámky nedrží**: změny přijímají za běhu,
takže se jejich ovladače nezamykají vůbec. Zámky nejsou mechanismus „co je aktuální“ – na to je
verze snímku uvnitř modulu a revize v hlavičce souboru mezi moduly.

### Ukončení aplikace

`idle()` říká, zda nic neběží ani nečeká. `requestShutdown()` zruší vše, další úlohy odmítá a
nečeká; okno se zavře, až úlohy doběhnou (`waitShutdown(timeout)`; smyčka GUI běží dál). Destruktor
čeká na všechna vlákna úloh bez limitu, na úlohy s `may_abandon` nejvýš `abandonTimeoutMs`
(výchozí 2 s) – ty pak doběhnou samy (drží si sdílený stav správce) a jejich výsledek se zahodí.

### Služba – `Service<State, Command>`

Služba = dlouho žijící objekt **uvnitř jednoho modulu**. Její smyčka běží jako úloha správce
(`dedicated_thread`, bez zámků), takže je vidět v seznamu úloh a jde zastavit stejně. Smyčka celá:

```
onStart()
opakuj, dokud neprisel stop():
    prikazy = schranka.take()   -> pro kazdy onCommand(prikaz)
    kdyz uplynul interval       -> onTick()        (i behem pauzy a cekani)
    kdyz je pauza               -> spi, dokud neprijde prikaz, resume nebo tik; pokracuj
    vysledek = step()
        Continue -> dal
        Wait     -> hotovo pro ted; spi, dokud neprijde prikaz nebo tik
        Finished / Failed -> konec smycky
onStop()
```

| Co | Jak |
|---|---|
| **čtyři fáze** | `Stopped`, `Running`, `Waiting`, `Failed` (`hooks::ServicePhase`); pauza není fáze, ale příznak `ServiceStatus::paused` |
| **příkazy dovnitř** | `post(command)` uloží příkaz do `Mailbox` a vrátí jeho pořadové číslo (1, 2, 3 …); smyčka ho předá `onCommand()` – **bez restartu** služby. Uvnitř `onCommand()` vrací `takenCommand()` číslo právě zpracovávaného příkazu |
| **snímky ven** | `publish(state)` vymění ukazatel na **neměnný** snímek a zvýší verzi; `latest()` a `version()` čte kdokoli a nikdy nečeká na výpočet |
| **potvrzení příkazu** | `ServiceStatus::applied_command` = číslo posledního příkazu, který publikovaný snímek už odráží. Nastavuje se **při `publish()`**, ne při přijetí příkazu. Služba nad pracovním procesem předá číslo, které proces potvrdil: `publish(state, applied)` |
| **pauza / pokračování** | během pauzy se `step()` nevolá, příkazy se dál přijímají (`onCommand`) a projeví se po `resume()` |
| **tik** | `ServiceOptions::tick_interval_ms > 0` → `onTick()` nejvýš jednou za interval, i když služba čeká nebo je pozastavená |
| **chyba** | `onStart()` vrátí chybu, nebo `step()` vrátí `Failed` po `setError(text)` → fáze `Failed`, text v `ServiceStatus::error`, úloha služby je v seznamu jako `Failed`. Poslední snímek zůstává k dispozici |
| **znovu** | po `Stopped` i `Failed` jde zavolat `start()` znovu; příkazy poslané zastavené službě počkají ve schránce |

**Životnost:** třída odvozená od `Service` musí ve svém destruktoru zavolat `stopAndWait()` – smyčka
volá její virtuální metody. Typy `State` a `Command` patří modulu a **nesmějí modul opustit**; ven
mluví služba jen souborem ([`workflow::ArtifactService`](workflow.md)).

`Player` z legacy službou uvnitř být nesmí (audio cesta); navenek nabízí `ISnapshotSource` – viz
kap. 7.4 návrhu. Co z legacy na `tasks` sedí: načtení nástroje (`cancellable = false` +
`replace_key`), přepnutí MIDI portu (`may_abandon`), analýzy a exporty (souběh a seznam úloh).

## Chyby

- `submit`: `InvalidArgument` (prázdná funkce), `Busy` (`reject_if_busy` a klíč dat drží nebo na něj
  čeká jiná úloha – text jmenuje klíč a úlohu), `Cancelled` (správce se ukončuje).
- Úloha: `JobResult::error` → `Failed` s textem `Kód: zpráva` v `JobInfo::error`; výjimka →
  `Internal: exception in job: …`; zrušení → `Cancelled`.
- `Service::start`: `Busy` (už běží nebo ještě dobíhá), `Cancelled` (správce se ukončuje). Chyba
  běhu služby nepřichází návratovou hodnotou, ale ve `status()`.
- `cancel`, `dismiss` s neznámým číslem úlohy se ignorují.

## Příklad

Stejný kód se překládá a spouští jako test `test_tasks_example` (`tests/tasks/example_tasks.cpp`).

<!-- doc-check
#define CHECK(expression) (void)(expression)         // doctest v testu
#define CHECK_FALSE(expression) (void)(expression)
-->
```cpp
#include <ithaca/hooks/jobs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/tasks/service.h>

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <thread>

using namespace ithaca;

// --- Sluzba: typ stavu a prikazu patri modulu a modul neopousti ---------------------------------
struct BlurState   { int radius = 0; int frames_done = 0; };
struct BlurCommand { int radius = 0; };

class BlurService : public tasks::Service<BlurState, BlurCommand> {
public:
    explicit BlurService(tasks::JobManager& jobs) : Service(jobs, {"Blur preview", "preview"}) {}
    ~BlurService() override { stopAndWait(); }           // povinne: zastav smycku pred zanikem

protected:
    Status onStart(tasks::JobContext&) override { return okStatus(); }
    void onCommand(const BlurCommand& command) override { radius_ = command.radius; }   // zmena ZA BEHU
    tasks::StepResult step(tasks::JobContext&) override {
        ++frames_done_;                                   // jedna kratka iterace vypoctu
        auto state = std::make_shared<BlurState>();
        state->radius = radius_;
        state->frames_done = frames_done_;
        publish(std::move(state));                        // nemenny snimek ven, verze +1
        return frames_done_ % 10 == 0 ? tasks::StepResult::Wait : tasks::StepResult::Continue;
    }

private:
    int radius_ = 1;
    int frames_done_ = 0;
};

// Kratke cekani pro priklad; skutecna aplikace misto toho bezi dal a pta se jednou za snimek.
static void waitFor(const std::function<bool()>& condition) {
    while (!condition()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

static void exampleTasks() {
    tasks::JobManager jobs(2);                            // strop: nejvys 2 pocitajici vlakna

    // --- Jednorazova uloha se zamkem dat ---
    tasks::JobSpec spec;
    spec.label = "Export head";
    spec.kind = "export";
    spec.locks = {"head.anchors"};                        // nikdo jiny ted nesmi menit kotvy
    bool exported = false;
    Result<hooks::JobId> id = jobs.submit(
        spec,
        [](tasks::JobContext& context) {                  // vlakno ulohy
            context.setTotal(100);
            for (int i = 0; i < 100; ++i) {
                if (context.cancelled()) return tasks::cancelledResult();
                context.step();
            }
            tasks::JobResult result;
            result.result_path = "head.obj";
            return result;
        },
        [&](const hooks::JobInfo& info, const tasks::JobResult& result) {   // vlakno, ktere vola pump()
            exported = info.state == hooks::JobState::Succeeded && result.error.ok();
        });
    CHECK(id.ok());

    // GUI jednou za snimek: zamkne JEN ovladace nad stejnymi daty a doruci hotove vysledky.
    hooks::LockInfo anchors_lock = jobs.lockOf("head.anchors");   // -> ui.beginLocked(anchors_lock)
    (void)anchors_lock;
    waitFor([&] { jobs.pump(); return exported; });
    CHECK_FALSE(jobs.lockOf("head.anchors").locked);

    // --- Sluzba: prikaz dovnitr za behu, snimky s verzi ven ---
    BlurService blur(jobs);
    CHECK(blur.start().ok());
    const uint64_t command = blur.post({5});              // posuvnik v GUI; sluzba se nerestartuje
    waitFor([&] { return blur.status().applied_command == command; });

    uint64_t seen_version = 0;
    if (blur.version() != seen_version) {                 // stranka: prevezmi data, jen kdyz se zmenila
        std::shared_ptr<const BlurState> state = blur.latest();
        CHECK(state->radius == 5);
        seen_version = blur.version();
    }
    blur.pause();                                         // pauza = priznak; prikazy se prijimaji dal
    blur.resume();
    blur.stop();                                          // jen zadost; destruktor pocka na dobeh
}
```

## Hooky

Vrstva `tasks` je implementací kontraktů hook vrstvy z [`hooks`](hooks.md):

| Kontrakt (`hooks`) | Implementace (`tasks`) | Kdo ho čte |
|---|---|---|
| `JobInfo`, `JobState`, `Progress` | `JobManager::list` | widget seznamu úloh (`ui.jobList`, `ui.jobBadge`) |
| `LockInfo` | `JobManager::lockOf` | `ui.beginLocked` – zamčení jen kolidujících ovladačů |
| `IServiceControl`, `ServiceStatus` | `ServiceCore` | tlačítka start / pauza / stop a stav služby |
| `IStateStream<State>` | `Service::latest`, `version` | stránka modulu (převezme data, jen když se změnila verze) |
| `ICommandQueue<Command>` | `Service::post` | ovladače stránky (tah kotvy, posuvník) |

Místa, kde autor dosazuje vlastní chování: `JobFn` a `DoneFn` u úlohy; `onStart`, `onCommand`,
`step`, `onTick`, `onStop` u služby; `JobContext::setCancelHook` (probuzení úlohy spící na vlastní
podmínkové proměnné při zrušení).
