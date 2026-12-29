# `ithaca::process` – podprocesy a most do Pythonu (komponenta `process`)

Cíl CMake `ithaca::process` (STATIC). Staví na [`tasks`](tasks.md), [`core`](core.md),
[`log`](log.md) a `ithaca::json`. Protokol na drátě popisuje závazně
[`protocols/job-events.md`](../protocols/job-events.md). Návrh: [`architecture.md`](../architecture.md),
kap. 7.5–7.6.

## Účel

Výpočty mimo C++ (Python, Blender) běží jako **podproces** a mluví s aplikací **řádky JSON** přes
stdin a stdout – žádný REST, sockety ani sdílená paměť. Knihovna neví nic o Pythonu ani o avataru;
dodává:

- **`Process`** – spuštění bez shellu, stdout a stderr po řádcích bez blokování, stdin, návratový
  kód, časový limit a ukončení **celého stromu** procesů;
- **kodek JSON Lines** protokolu `ithaca-job-events/1` – události `hello`, `progress`, `log`,
  `state`, `ack`, `result`, `error` a příkazy `set`, `sync`, `request`, `pause`, `resume`, `stop`,
  `ping`;
- **`runProcessJob`** – jednorázová úloha nad podprocesem: průběh z událostí, zrušení ukončí strom,
  **strop vláken úlohy se předá podprocesu**;
- **`WorkerProcess`** – trvalý pracovní proces pro službu: potvrzování příkazů, detekce **pádu**
  a **zaseknutí**, navázání po novém startu.

## Závislosti

- `tasks` veřejně (`runProcessJob` bere `tasks::JobContext` a vrací `tasks::JobResult`).
- `ithaca::json` veřejně: `JobEvent` nese `nlohmann::json`. `process/json_lines.h` je jedno ze dvou
  míst knihovny, která smějí vložit `nlohmann/json.hpp` (druhé je `io`).
- `core` (`Result`), `log` (kanál `proc.<job>`), `util` (cesty v UTF-8).
- `process` **nezná** `io`, `artifact`, `workflow` ani GUI. Soubor logu procesu píše přímo.

## Vlákna a real-time

Nic z `process` není RT-bezpečné. **Vlákno GUI nikdy nečeká na podproces.**

| Volání | Vlákno |
|---|---|
| `Process::start`, `pump`, `wait`, `writeLine`, `write`, `writeSome`, `closeStdin`, `exitInfo` | **jedno** vlákno obsluhy (úloha nebo služba); **ne GUI** |
| `Process::terminate`, `running`, `pid` | libovolné |
| `ILineSink` | vlákno, které volá `pump` / `wait` |
| `runProcessJob` | vlákno úlohy (blokuje do konce procesu) |
| `WorkerProcess` (vše) | vlákno služby, která proces vlastní |
| `parseEventLine`, `make*Command`, `encodeLine`, `venvPython`, `joinPathList`, `threadLimitEnv` | libovolné mimo RT |
| `currentExecutablePath`, `resolveSiblingExecutable` | libovolné mimo audio a GUI (ptají se disku) |

`Process::wait` hlídá v ladicím sestavení `assert`, že neběží na označeném vlákně GUI.

## Hlavičky

| Hlavička | K čemu je |
|---|---|
| `ithaca/process/process.h` | `Process`, `ProcessSpec`, `ProcessExit`, `ILineSink`, `IByteSink`; `venvPython`, `joinPathList`, `threadLimitEnv`, `kThreadsEnv`; `currentExecutablePath`, `resolveSiblingExecutable` |
| `ithaca/process/json_lines.h` | `JobEvent`, `JobEventType`, `parseEventLine`, `kJobEventsProtocol`, návratové kódy `kExit*`; `makeSetCommand`, `makeSyncCommand`, `makeRequestCommand`, `makeSimpleCommand`, `encodeLine` |
| `ithaca/process/process_job.h` | `runProcessJob`, `ProcessJobOptions`, `errorCodeFromProtocol` |
| `ithaca/process/worker_process.h` | `WorkerProcess`, `WorkerOptions` |

## Klíčové typy

### `Process`

| Pole `ProcessSpec` | Význam |
|---|---|
| `args` | `args[0]` = program (cesta, nebo jméno hledané v `PATH`); **bez shellu** |
| `working_dir`, `env` | pracovní složka a přidané / přepsané proměnné prostředí |
| `merge_stderr` | `false`: stdout = protokol, stderr = volný text do logu |
| `open_stdin` | lze posílat řádky dovnitř (`writeLine`) |
| `timeout_s` | časový limit; po něm se strom procesů ukončí (`ProcessExit::timed_out`) |
| `log_file` | soubor s celým výstupem; řádky stderr mají předponu `[stderr] ` |
| `thread_limit` | strop vláken podprocesu, viz níže |
| `kill_grace_ms` | odstup mezi `SIGTERM` a `SIGKILL` (výchozí 3 s) |

`pump(sink, timeout_ms)` počká nejdéle zadanou dobu na výstup, předá hotové řádky (bez `\n`
a `\r`; řádek smí přijít po částech; poslední řádek bez konce řádku se předá na konci) a vrátí
`true`, dokud proces běží. `wait(sink, cancel)` je smyčka nad `pump`; příznak zrušení kontroluje
nejpozději po 50 ms. `ProcessExit` říká kód (u zabití signálem `128 + signál`), `signaled`,
`timed_out`, `cancelled`.

`pumpBytes(sink, timeout_ms)` dělá totéž jako `pump`, ale výstup předá jako **surové bajty**
(`IByteSink::onStdoutBytes` / `onStderrBytes`): nic se nedělí na řádky, konce řádků se nemění a do
souboru logu se nezapisuje. Je pro binární výstup a pro vzdálené spouštění příkazů.
Jeden proces se obsluhuje buď přes `pump` / `wait`, nebo přes
`pumpBytes` – nemíchat. `write(bajty)` pošle na vstup procesu bajty tak, jak jsou (`writeLine` přidá
`\n`); když proces nečte, čeká nejdéle 2 s. `writeSome(bajty)` nečeká nikdy: zapíše, co se do roury právě
vejde, a vrátí počet bajtů (0 = roura je plná, zkus to v dalším kole). Je pro smyčku, která obsluhuje víc
věcí najednou a nesmí se zastavit kvůli procesu, který zrovna nečte (vzdálený `exec`). `writeSome` nemá
žádnou časovou mez: když proces nemusí číst nikdy, hlídá volající vlastní mez (nebo `terminate()`). Po
`closeStdin()` se výstup dál čte přes `pumpBytes`, dokud nevrátí `false` (proces skončil a vše je přečteno):

```cpp
#include <ithaca/process/process.h>
#include <cstdint>
#include <span>
#include <vector>

// Jedno kolo smyčky: pošli, co jde; zbytek (pending od taken dál) zůstane na další kolo.
bool feedInput(ithaca::process::Process& process, const std::vector<uint8_t>& pending, size_t& taken) {
    while (taken < pending.size()) {
        ithaca::Result<size_t> written = process.writeSome(std::span<const uint8_t>(pending).subspan(taken));
        if (!written.ok()) return false;          // Io: proces vstup zavřel nebo skončil
        if (written.value() == 0) return true;    // roura plná: nečekat, zkusit v dalším kole
        taken += written.value();
    }
    return true;
}
```

`terminate()` ukončí **celý strom** (Python si pouští další procesy): proces běží ve vlastní skupině
procesů, dostane `SIGTERM` a po `kill_grace_ms` `SIGKILL`; po zrušení nezůstane ani potomek, který
`SIGTERM` ignoruje (test se „vnukem“).

Na co implementace POSIX pamatuje (každý bod má test):

| Riziko | Řešení |
|---|---|
| dvě vlákna spouštějí procesy současně a zdědí si navzájem roury → konec výstupu nepřijde | roury a spuštění pod jedním zámkem, `FD_CLOEXEC`, na macOS `POSIX_SPAWN_CLOEXEC_DEFAULT` |
| zápis do stdin mrtvého procesu zabije aplikaci (`SIGPIPE`) | macOS `F_SETNOSIGPIPE`; zápis vrátí `Io` |
| proces nečte stdin, roura se zaplní | neblokující zápis; po 2 s `Timeout` |
| potomek potomka drží rouru otevřenou | konec se pozná podle konce procesu; zbytek výstupu se čte nejvýš 200 ms |
| Android NDK API < 34 nemá `posix_spawn_file_actions_addchdir_np` | při neprázdném `working_dir` bezpečná POSIX záloha `fork` + `setpgid` + `chdir` + `execve` (přesný přenos `errno` zpět rodiči `FD_CLOEXEC` stavovou rourou, před-fork příprava kandidátů `PATH`, bez alokací v dítěti); záloha se překládá na všech POSIX systémech a ověřuje ji unit test na macOS/Linuxu |

**Platformy.** POSIX (`process_posix.cpp`): **ověřeno testy na macOS** (včetně přímého testu
zálohy `fork+chdir+execve` pro Android API < 34); větve pro Linux
(ignorování `SIGPIPE`) jsou neověřené. Windows (`process_win.cpp`: `CreateProcessW`, anonymní
roury, Job Object s `KILL_ON_JOB_CLOSE`): **ověřeno testy na Windows 11 (MSVC).** Rozdíly:
ukončení je okamžité (`TerminateJobObject`, bez obdoby `SIGTERM`); pád procesu se pozná podle
kódu výjimky (≥ `0xC0000000`). Zápis na stdin je neblokující jako na POSIX (`PIPE_NOWAIT`):
plná roura vrátí po 2 s `Timeout`.

### Strop vláken pro podproces (rozhodnutí D7)

Procesy projektu smějí dohromady použít nejvýš polovinu jader. Řetěz je:

1. `tasks::JobManager` má strop vláken (výchozí polovina jader) a úloha v `JobSpec::threads` říká,
   kolik si jich bere; součet běžících úloh strop nepřekročí.
2. `runProcessJob` předá podprocesu **přesně počet vláken přidělený úloze** (`JobContext::threads()`),
   pokud `ProcessSpec::thread_limit` není nastaven ručně.
3. `Process::start` z `thread_limit` vyrobí proměnné prostředí (`threadLimitEnv`):
   **`ITHACA_THREADS`** a pro běžné početní knihovny `OMP_NUM_THREADS`, `OPENBLAS_NUM_THREADS`,
   `MKL_NUM_THREADS`, `VECLIB_MAXIMUM_THREADS`, `NUMEXPR_NUM_THREADS`.

Součet `ITHACA_THREADS` přes všechny souběžně běžící procesy tak nepřekročí strop správce (test
`strop vlaken se predava Pythonu`). Služba nad trvalým procesem předá `context.threads()` v
`onStart` (viz příklad). Worker je povinen číslo respektovat (nastavit podle něj i knihovny, které
proměnné nečtou, např. OpenCV a onnxruntime) – to už je věc skriptu.

### Události a příkazy – `json_lines.h`

`parseEventLine(line)` nikdy nevyhodí výjimku. Řádek, který není objekt JSON se známým polem
`event`, **není chyba** – vrátí se jako `JobEventType::Text` (cizí knihovny tisknou na stdout).
Pole špatného typu se ignoruje. `JobEvent::raw` nese celý objekt i s poli, která knihovna nezná.

| `JobEventType` | Odkud | Pole `JobEvent` |
|---|---|---|
| `Hello` | proces | `protocol`, `job`, `pid`, `worker_version`, `capabilities` |
| `Progress` | proces | `phase`, `done`, `total`, `message` |
| `Log` | proces | `level`, `message` |
| `State` | proces | `seq`, `applied`, `iteration`, `data`, `path`; `applied_tag` doplní `WorkerProcess` |
| `Ack` | proces | `id`, `ok`, `error` |
| `Result` | proces | `path`, `data` |
| `Error` | proces | `code`, `message`, `detail`, `fatal` |
| `Text` | knihovna | `text` – řádek mimo protokol |
| `Exited` | knihovna | `exit` – proces skončil |
| `Stalled` | knihovna | `code` (`ack_timeout`, `hello_timeout`), `id`, `message` – proces se zasekl |

Příkazy staví `makeSetCommand(key, value)`, `makeSyncCommand(state)`, `makeRequestCommand(what, args)`
a `makeSimpleCommand("pause" | "resume" | "stop" | "ping")`; pole `id` doplní `WorkerProcess::send`.

### Jednorázová úloha – `runProcessJob`

<!-- doc-check
#include <ithaca/process/process_job.h>
#include <ithaca/tasks/job_manager.h>
using namespace ithaca;
tasks::JobManager jobs(1); tasks::JobSpec spec; process::ProcessSpec process_spec;
-->
```cpp
jobs.submit(spec, [=](tasks::JobContext& context) { return process::runProcessJob(process_spec, context); });
```

Úloha je v seznamu úloh, průběh plní události `progress`, `log` a volný text jdou do logu (kanál
`proc.<job>`), cesta k `log_file` je v `JobInfo::log_path`. **Úspěch = přišla událost `result`
a návratový kód je 0.** Zrušení úlohy ukončí strom procesů.

| `ProcessJobOptions` | Význam |
|---|---|
| `hello_timeout_ms` (10 s) | do kdy musí přijít `hello`; `0` = nevyžaduje se (starý skript s tenkým obalem, který vydá jen `result`) |
| `silence_timeout_ms` (0) | > 0: proces, který tak dlouho nic nevypsal, je **zaseknutý** a ukončí se |

**Dlouhá přerušitelná úloha s navázáním**: proces si po každé položce atomicky uloží kontrolní bod
do pracovní složky; po zrušení nebo pádu ho další spuštění načte, ohlásí to v `hello` (pole
`resumed`, dostupné v `JobEvent::raw`) a pokračuje od první chybějící položky (test
`po zruseni navaze na kontrolni bod`).

### Trvalý pracovní proces – `WorkerProcess`

Pro službu, která drží v Pythonu nahrané modely a průběžně počítá. Všechny metody volá vlákno
služby: `onStart` → `start`, `onCommand` → `send`, `step` → `poll`, `onStop` → `stop`.

| Co hlídá | Jak |
|---|---|
| **potvrzení příkazu** | `send(command, tag)` doplní rostoucí `id`; proces musí hned odpovědět `ack` |
| **zapracování příkazu** | událost `state` nese `applied` = `id` posledního příkazu, který se už projevil; `WorkerProcess` ho přeloží na **značku volajícího** (`applied_tag`, typicky číslo příkazu ze schránky služby) → `Service::publish(state, event.applied_tag)` → `ServiceStatus::applied_command` |
| **pád** | proces skončí → `poll` vydá `Exited` s kódem. **Žádný automatický restart**: služba přejde do `Failed`; po novém `start()` pošle novému procesu celý svůj stav příkazem `sync` |
| **zaseknutí** | potvrzení nepřišlo do `ack_timeout_ms` → `Stalled` (`ack_timeout`). Když je ticho, `poll` sám pošle `ping` (po `ping_interval_ms`), takže zaseknutí se pozná i bez příkazu od uživatele. Chybí `hello` do `hello_timeout_ms` → `Stalled` (`hello_timeout`) |
| **jiný protokol** | `hello` s jinou verzí → událost `Error` s kódem `protocol_mismatch` a proces se ukončí |
| **zastavení** | `stop()` pošle `{"cmd":"stop"}`, počká `stop_timeout_ms` a pak ukončí strom; události vydané mezitím (poslední `state`, `result`) zůstanou k vyzvednutí. `kill()` ukončí strom hned |

Výchozí limity (`WorkerOptions`): `hello` 10 s, `ack` 5 s, `ping` po 2 s ticha, `stop` 5 s.

### Pomocné funkce

`venvPython(venv_dir)` vrátí `<venv>/bin/python` (Windows `<venv>\Scripts\python.exe`) nebo
`NotFound` s příkazem, jak prostředí vytvořit. `joinPathList(paths)` spojí cesty pro `PYTHONPATH`
(`:` / `;`).

**Pomocný program vedle aplikace** (původ: doplněk č. 23 ze seznamu doplňků ithaca-lib v kanonu projektu,
nález auditu LIB-1 – jen odkaz, pro použití není potřeba). Aplikace spouští pomocné programy, které leží ve stejné složce jako ona (např. oddělený proces
`ap-totp` s tajemstvími TOTP). Cestu k nim nesmí brát z `PATH`, z pracovní složky ani z `argv[0]` –
tam může útočník podstrčit vlastní program.

<!-- doc-check: skip - vypis podpisu -->
```cpp
namespace ithaca::process {
Result<std::string> currentExecutablePath();                          // UTF-8, absolutní, kanonická
Result<std::string> resolveSiblingExecutable(std::string_view exe_name);
}
```

- `currentExecutablePath()` – cesta k právě běžícímu programu přímo od OS (macOS
  `_NSGetExecutablePath`, Linux `/proc/self/exe`, Windows `GetModuleFileNameW`), převedená na
  kanonickou (bez `..` a symbolických odkazů). Smazaný nebo nahrazený program = `Io`.
- `resolveSiblingExecutable("ap-totp")` – cesta k souboru `ap-totp` (na Windows `ap-totp.exe`;
  přípona se doplní, když chybí) ve složce aplikace. Vrací cestu, kterou lze dát do `ProcessSpec::args[0]`.

| Chyba | Kdy |
|---|---|
| `InvalidArgument` | prázdné jméno, `.`, `..`, jméno s `/`, `\`, `:` nebo nulovým znakem |
| `NotFound` | soubor ve složce aplikace není (v `PATH` se nehledá) |
| `Io` | soubor je symbolický odkaz (mohl by vést mimo složku aplikace), není běžný soubor, na POSIX nemá právo spuštění, nebo OS nevydal cestu |

Kontroly platí v okamžiku volání; mezi nimi a spuštěním programu nic nebrání výměně souboru. Ochrana
proto předpokládá, že do složky aplikace smí zapisovat jen instalátor (správce), ne běžný uživatel ani útočník.

Funkce nelogují; chybu loguje volající (text chyby obsahuje cestu, ne tajemství). **V Pythonu se
nepoužívá a Python obdobu nemá**: pomocné programy (enklávu `ap-totp`) spouští jen aplikace v C++;
Python skripty ithaca-lib žádný program vedle sebe nespouštějí.

```cpp
#include <ithaca/process/process.h>

using namespace ithaca;

// `enclave` patří službě (člen objektu) a musí žít, dokud má program běžet: destruktor `Process`
// ukončí celý strom procesů.
Status startEnclave(process::Process& enclave) {
const Result<std::string> helper = process::resolveSiblingExecutable("ap-totp");
if (!helper.ok()) {
    // helper.error().code: ErrorCode::NotFound = instalace je neúplná; Io = podezřelý soubor (odkaz,
    // bez práva spuštění); helper.error().message = anglický text s cestou pro log.
    return helper.error();
}
process::ProcessSpec spec;
spec.args = {helper.value(), "--serve"};
return enclave.start(spec);
}
```

## Pseudoterminál (`PtyProcess`)

`<ithaca/process/pty_process.h>` spustí program na pseudoterminálu (Windows ConPTY, macOS a
Linux pty). Používá ho interaktivní shell vzdáleného přístupu; na jednotlivé příkazy zůstává
`Process` s rourami.

| Metoda | Co dělá |
|---|---|
| `start(spec)` | spustí `args` na terminálu velikosti `spec.size`; objekt jde použít jen jednou |
| `pump(sink, timeout_ms)` | předá výstup (jeden proud se sekvencemi VT) do `sink->onStdoutBytes`; `false` = konec |
| `writeSome(data)` | zapíše na vstup, co se vejde, a vrátí počet bajtů; zbytek se pošle po dalším `pump` |
| `resize(size)` | nová velikost (1–1000 sloupců a řádků) |
| `terminate()` | Windows ukončí strom procesu; POSIX zavěsí terminál (SIGHUP, po 2 s SIGKILL) |
| `exitCode()` | návratový kód; na POSIX 128 + číslo signálu |

Na POSIX mohou po `terminate()` přežít úlohy spuštěné přes `nohup` (stejně jako u `sshd`).

## Chyby

- `Process::start`: `InvalidArgument` (prázdné `args`, proces už běží), `NotFound` (program nebo
  pracovní složka neexistuje), `Io` (roury, spuštění, soubor logu).
- `Process::writeLine`, `Process::write`: `InvalidArgument` (stdin není otevřený), `Io` (proces vstup zavřel nebo
  skončil), `Timeout` (proces vstup nečte).
- `Process::writeSome`: `InvalidArgument` (stdin není otevřený), `Io` (proces vstup zavřel nebo skončil); plná
  roura není chyba, ale 0 zapsaných bajtů.
- `Process::wait`: `InvalidArgument` (proces nebyl spuštěn).
- `runProcessJob` – výsledek úlohy:

| Situace | `JobResult::error` |
|---|---|
| zrušení úlohy | `Cancelled` |
| `timeout_s`, chybějící `hello`, ticho | `Timeout` |
| jiná verze protokolu | `Format` (`protocol_mismatch: …`) |
| událost `error` | podle kódu: `input_missing`, `model_missing` → `NotFound`; `input_format`, `input_stale` → `Format`; `device_unavailable` → `Unsupported`; `cancelled` → `Cancelled`; jinak `Internal`. Text `kód: zpráva` |
| pád, nenulový kód, konec bez `result` | `Internal` (`process crashed (signal 9)`, `process exited with code 3`, `process finished without a result event`) |

- `WorkerProcess::send`: `InvalidArgument` (proces neběží, příkaz není objekt), `Io`, `Timeout`.
  Pád a zaseknutí nepřicházejí návratovou hodnotou, ale jako události `Exited` a `Stalled`.

## Příklad

Stejný kód se překládá a spouští jako test `test_process_example` (`tests/process/example_process.cpp`)
nad skripty `tests/process/scripts/oneshot.py` a `worker.py` (jen standardní knihovna Pythonu).

<!-- doc-check
#define CHECK(expression) (void)(expression)   // doctest v testu
-->
```cpp
#include <ithaca/hooks/jobs.h>
#include <ithaca/process/json_lines.h>
#include <ithaca/process/process_job.h>
#include <ithaca/process/worker_process.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/tasks/service.h>

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <thread>

using namespace ithaca;

// --- Sluzba nad trvalym procesem: pravdu o parametrech drzi sluzba v C++, proces jen pocita ---
struct FitState   { long long value = 0; int increment = 0; };
struct FitCommand { int increment = 1; };

class FitService : public tasks::Service<FitState, FitCommand> {
public:
    FitService(tasks::JobManager& jobs, process::ProcessSpec spec)
        : Service(jobs, {"Fit", "fit"}), spec_(std::move(spec)) {}
    ~FitService() override { stopAndWait(); }

protected:
    Status onStart(tasks::JobContext& context) override {
        spec_.thread_limit = context.threads();           // strop vlaken sluzby -> ITHACA_THREADS
        const Status started = worker_.start(spec_);
        if (!started.ok()) return started;
        // Novy proces dostane CELY stav parametru (i po padu a novem startu).
        return worker_.send(process::makeSyncCommand({{"increment", increment_}})).error();
    }
    void onCommand(const FitCommand& command) override {
        increment_ = command.increment;                   // zmena za behu: jen maly prikaz procesu
        // Kdyz zapis selze (proces skoncil), ohlasi to step() udalosti Exited.
        (void)worker_.send(process::makeSetCommand("increment", increment_), takenCommand());
    }
    tasks::StepResult step(tasks::JobContext&) override {
        process::JobEvent event;
        if (!worker_.poll(event, 20)) return tasks::StepResult::Continue;
        switch (event.type) {
            case process::JobEventType::State: {
                auto state = std::make_shared<FitState>();
                state->value = event.data.value("value", 0LL);
                state->increment = event.data.value("increment", 0);
                publish(std::move(state), event.applied_tag);     // ktery prikaz uz stav odrazi
                return tasks::StepResult::Continue;
            }
            case process::JobEventType::Exited:           // pad: zadny automaticky restart
                setError("worker exited with code " + std::to_string(event.exit.code));
                return tasks::StepResult::Failed;
            case process::JobEventType::Stalled:          // zaseknuti: ukoncit a ohlasit
                worker_.kill();
                setError("worker is stalled: " + event.message);
                return tasks::StepResult::Failed;
            default:
                return tasks::StepResult::Continue;       // hello, ack, log ...
        }
    }
    void onStop() override { worker_.stop(); }            // {"cmd":"stop"}, po limitu ukonci strom

private:
    process::ProcessSpec   spec_;
    process::WorkerProcess worker_;
    int                    increment_ = 1;
};

static void waitFor(const std::function<bool()>& condition) {
    while (!condition()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

static void exampleProcess(const process::ProcessSpec& oneshot, const process::ProcessSpec& worker) {
    tasks::JobManager jobs(2);

    // --- Jednorazovy vypocet v Pythonu: uloha v seznamu, prubeh z udalosti, zruseni ukonci strom ---
    tasks::JobSpec job;
    job.label = "Track head";
    job.kind = "python";
    job.threads = 2;                                      // podproces dostane ITHACA_THREADS=2
    bool done = false;
    std::string answer;
    CHECK(jobs.submit(job,
        [oneshot](tasks::JobContext& context) { return process::runProcessJob(oneshot, context); },
        [&](const hooks::JobInfo& info, const tasks::JobResult& result) {
            done = true;
            if (info.state == hooks::JobState::Succeeded) answer = result.data_json;
        }).ok());
    waitFor([&] { jobs.pump(); return done; });           // GUI: pump() jednou za snimek
    CHECK(answer == R"({"answer":42})");

    // --- Prubezny vypocet: sluzba, prikaz za behu, stav s cislem zapracovaneho prikazu ---
    FitService fit(jobs, worker);
    CHECK(fit.start().ok());
    const uint64_t command = fit.post({100});
    waitFor([&] { return fit.status().applied_command == command; });
    CHECK(fit.latest()->increment == 100);
}
```

## Hooky

Vrstva `process` nemá vlastní hooky hook vrstvy – napojuje se přes [`tasks`](tasks.md):

| Potřeba | Stavebnice | Co vidí GUI |
|---|---|---|
| jednorázový výpočet v Pythonu | `JobManager::submit` + `runProcessJob` | `JobInfo` s průběhem a cestou k logu; tlačítko Zrušit |
| průběžný výpočet v Pythonu | `tasks::Service`, jejíž `step()` čte `WorkerProcess::poll` | `IServiceControl`, `IStateStream`, `ICommandQueue` služby |

Místa, kde autor dosazuje vlastní chování: `ILineSink` (vlastní zpracování řádků), `on_event`
u `runProcessJob` (každá událost včetně závěrečné `Exited`), obsah příkazů a schémata `data`
(definuje aplikace, ne knihovna).
