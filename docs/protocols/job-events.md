# Protokol `ithaca-job-events/1` – JSON Lines mezi aplikací a podprocesem

Závazný popis řádkového protokolu, kterým aplikace v C++ mluví s podprocesem (typicky Python).
Čte a píše ho vrstva [`ithaca::process`](../api/process.md); jméno a verze odpovídají konstantě
`ithaca::process::kJobEventsProtocol` = `"ithaca-job-events/1"`.

Knihovna definuje **obálku** (druhy zpráv, potvrzování, zrušení, pád, zaseknutí). **Co se posílá**
v polích `data`, `state`, `key`, `what` a jaké jsou úlohy, definuje aplikace na své stránce
(editor: `docs/protocols/python-bridge.md`).

## Zásady

1. Podproces patří **vždy jednomu modulu**. Mezi moduly se přes něj nic nepředává – na to jsou
   soubory (artefakty).
2. Žádný REST, sockety ani sdílená paměť: **stdin a stdout po řádcích JSON** + soubory.
3. **Jeden objekt JSON na řádek**, kódování UTF-8, bez zalomení uvnitř, řádek končí `\n`
   (`\r\n` se přijme). Proces každý řádek hned vyprázdní (`flush`).
4. `stdout` nese **jen** zprávy protokolu. `stderr` je volný text do logu (kanál `proc.<job>`).
5. Řádek na `stdout`, který není objekt JSON se známým polem `event`, **není chyba** – zapíše se
   do logu jako text (cizí knihovny občas tisknou na stdout). Neznámá pole se ignorují; neznámý
   druh události je text.
6. Zprávy jsou strukturované a **anglické**; GUI zobrazuje vlastní překlad podle kódů. Žádné
   rozpoznávání podle českých řetězců.
7. Pravdu o parametrech drží **služba v C++**, ne proces. Proces je vyměnitelný výpočet.

## Spuštění

- Bez shellu, argumenty jako pole. Vstup jednorázové úlohy je soubor (např. `job.json`), ne JSON
  v argumentu; schéma definuje aplikace.
- Prostředí, které nastaví knihovna z `ProcessSpec::thread_limit`: **`ITHACA_THREADS=<n>`** = strop
  vláken procesu (rozhodnutí D7: procesy projektu dohromady nejvýš polovina jader) a stejná hodnota
  v `OMP_NUM_THREADS`, `OPENBLAS_NUM_THREADS`, `MKL_NUM_THREADS`, `VECLIB_MAXIMUM_THREADS`,
  `NUMEXPR_NUM_THREADS`. Proces je povinen strop dodržet i u knihoven, které tyto proměnné nečtou.
- Ostatní proměnné (`PYTHONUNBUFFERED=1`, `PYTHONUTF8=1`, cesty k modelům) přidává aplikace.

## Události: proces → aplikace (stdout)

| `event` | Pole | Význam |
|---|---|---|
| `hello` | `protocol` (povinné), `job`, `pid`, `worker_version`, `capabilities` (objekt), volitelně `resumed` | **první řádek**, do 10 s od startu. `protocol` musí být `ithaca-job-events/1`. `capabilities` říkají, co proces na tomto stroji umí. `resumed` (libovolný objekt) hlásí, že proces navázal na uložený kontrolní bod |
| `progress` | `phase`, `done`, `total`, `message` | průběh; `total` 0 = rozsah není znám; nejvýš 10× za sekundu |
| `log` | `level` (`debug` \| `info` \| `warning` \| `error`; výchozí `info`), `message` | zpráva do logu modulu |
| `state` | `seq`, `applied`, `iteration`, `data`, volitelně `path` | mezivýsledek trvalého procesu. `seq` roste o jedna; `applied` = `id` posledního **zapracovaného** příkazu (0 = žádný); `data` malá data (do ~64 kB); `path` = soubor s velkými daty |
| `ack` | `id`, `ok`, volitelně `error` | potvrzení **přijetí** příkazu `id` (ne jeho zapracování). `ok: false` + `error` = příkaz odmítnut, stav se nemění |
| `result` | `path`, `data` | konec úspěšné práce |
| `error` | `code`, `message`, volitelně `detail`, `fatal` | chyba; `fatal: true` = proces skončí |

```
{"event":"hello","protocol":"ithaca-job-events/1","job":"fit_head","pid":4711,"worker_version":"0.1.0","capabilities":{"device":"cpu","train":false}}
{"event":"progress","phase":"load","done":0,"total":6,"message":"reading frames"}
{"event":"state","seq":1,"applied":0,"iteration":1,"data":{"error_pct_iod":3.11}}
{"event":"ack","id":1,"ok":true}
{"event":"state","seq":2,"applied":1,"iteration":2,"data":{"error_pct_iod":2.84}}
{"event":"result","path":"/abs/work/result.json","data":{"error_pct_iod":2.39,"iterations":42}}
```

Knihovna k nim přidává tři vlastní druhy, které po drátě nejdou: `Text` (řádek mimo protokol),
`Exited` (proces skončil) a `Stalled` (proces se zasekl).

### Kódy chyb (`error.code`)

Kódy definuje aplikace; knihovna rozumí těmto a převádí je na `ErrorCode` úlohy:

| `code` | `ErrorCode` |
|---|---|
| `input_missing`, `model_missing` | `NotFound` |
| `input_format`, `input_stale`, `protocol_mismatch` | `Format` |
| `device_unavailable` | `Unsupported` |
| `cancelled` | `Cancelled` |
| cokoli jiného (`no_face`, `out_of_memory`, `internal` …) | `Internal` |

## Příkazy: aplikace → trvalý proces (stdin)

Jen pro trvalý pracovní proces (`WorkerProcess`). **Každý příkaz nese `id`** – rostoucí celé číslo
od 1, které přiděluje knihovna při odeslání (nová řada po každém startu procesu).

| `cmd` | Pole | Význam |
|---|---|---|
| `set` | `id`, `key`, `value` | změna jednoho parametru nebo cíle za běhu |
| `sync` | `id`, `state` | **celý** stav parametrů služby najednou – po startu a po novém startu procesu |
| `request` | `id`, `what`, `args` | jednorázová žádost uvnitř služby; odpovědí je `state` |
| `pause` / `resume` | `id` | pozastavení a pokračování výpočtu; proces dál čte příkazy |
| `stop` | `id` | uložit stav a skončit s kódem 0 (smí předtím vydat `result`) |
| `ping` | `id` | kontrola, že proces žije; odpovědí je `ack` |

```
{"cmd":"set","id":1,"key":"anchor.chin_height.target","value":[0.0,-1.2,0.4]}
{"cmd":"ping","id":2}
```

### Potvrzování příkazů

1. Proces po přečtení příkazu **hned** pošle `ack` s jeho `id`. Potvrzení přicházejí v pořadí
   příkazů; potvrzení `id` N kryje i starší nepotvrzené.
2. Jakmile se příkaz projeví ve výpočtu, nese to nejbližší `state` v poli `applied`. Více `set`
   téhož klíče, které dorazí před další iterací, smí proces sloučit – `applied` pak nese `id`
   posledního z nich.
3. Knihovna překládá `applied` na značku volajícího (`applied_tag`, číslo příkazu ve schránce
   služby); služba ji promítne do `ServiceStatus::applied_command`. GUI tak ví, zda zobrazený stav
   už odpovídá tahu.

## Časové limity, pád a zaseknutí

| Limit | Výchozí | Co se stane |
|---|---|---|
| `hello` | 10 s od startu | jednorázová úloha: chyba `Timeout`, strom se ukončí; trvalý proces: událost `Stalled` (`hello_timeout`) |
| `ack` | 5 s od odeslání příkazu | událost `Stalled` (`ack_timeout`, `id` příkazu) |
| `ping` | po 2 s ticha bez čekajícího potvrzení | knihovna pošle `ping` sama; bez `ack` do 5 s = `Stalled` |
| `stop` | 5 s | po limitu se strom procesů ukončí |
| ukončení | 3 s mezi `SIGTERM` a `SIGKILL` | po zrušení nezůstane žádný potomek |
| ticho jednorázové úlohy | vypnuto | volitelně: bez výstupu déle než limit = zaseknutí, chyba `Timeout` |

Všechny limity jsou nastavitelné (`WorkerOptions`, `ProcessJobOptions`, `ProcessSpec`).

- **Pád** (proces skončí bez `result`): knihovna vydá `Exited` s kódem. **Žádný automatický
  restart.** Služba přejde do `Failed`; po novém startu pošle novému procesu `sync` s celým stavem.
- **Zaseknutí**: knihovna vydá `Stalled` jednou; o ukončení rozhodne služba (`stop()` zaseknutému
  procesu už nic neposílá a ukončí strom).
- **Neshoda protokolu** v `hello`: chyba `protocol_mismatch` a proces se ukončí.
- **Zavření stdin** (aplikace skončila): proces pozná konec vstupu, uloží stav a skončí s kódem 0.

## Zrušení a návratové kódy

| Kód | Význam |
|---|---|
| `0` | úspěch |
| `1` | chyba vstupu |
| `2` | chyba výpočtu |
| `130` | zrušeno |

Zrušení jednorázové úlohy = ukončení stromu procesů (`SIGTERM`, po 3 s `SIGKILL`; Windows Job
Object). Proces má `SIGTERM` obsloužit: smazat rozepsané soubory a skončit s kódem 130.
**Jednorázová úloha je úspěšná, jen když přišla událost `result` a kód je 0.**

## Mezivýsledky a navázání

- Malá data jdou přímo v `data`. Velká data proces **přepisuje do jednoho souboru** atomicky
  (dočasný soubor + přejmenování) a v události pošle jeho cestu v `path`; číslované soubory na
  každou iteraci se nepoužívají.
- **Dlouhá přerušitelná práce**: proces ukládá kontrolní bod do pracovní složky (atomicky, nejméně
  jednou za 60 s) a po `stop`, zrušení i pádu od něj další spuštění pokračuje. Navázání hlásí pole
  `resumed` v `hello`. Kontrolní bod smí proces použít, jen když sedí otisky vstupů.
- Dočasné soubory procesu leží v pracovní složce kroku a nikdo jiný je nečte.

## Rozdíly proti `python-bridge.md` editoru

Stránka editoru (`ithaca-avatar-editor-wlib/docs/protocols/python-bridge.md`) tento protokol
konkretizuje pro avatar editor. Rozšíření `ack`, `seq`, `sync`, `request`, `ping` knihovna přijala
beze změny tvaru. Odchylky a upřesnění:

| Téma | `python-bridge.md` | Knihovna |
|---|---|---|
| kdo přiděluje `id` | „služba v C++“ | `WorkerProcess::send` (rostoucí od 1, nová řada po každém startu procesu); služba k příkazu přidá vlastní značku a dostane ji zpět v `applied_tag` |
| `id` u `pause`, `resume`, `stop`, `ping` | uvedeno | posílá se vždy; i tyto příkazy se potvrzují `ack` |
| zaseknutí | „bez `ack` do 5 s (nebo bez odpovědi na `ping`)“ | totéž + knihovna posílá `ping` **sama** po 2 s ticha; výsledkem je událost `Stalled`, kterou stránka editoru nejmenuje |
| chybějící `hello` | „`Failed` s kódem `protocol_mismatch` / `internal`“ | jednorázová úloha: `Timeout`; trvalý proces: `Stalled` (`hello_timeout`). Neshoda verze: `protocol_mismatch` |
| strop vláken | „součet ≤ 7“ | součet ≤ strop správce úloh (výchozí polovina jader; 7 na stroji se 14 jádry), hodnota na proces = `JobSpec::threads` úlohy |
| navázání | „worker si smí načíst vlastní rozpracovaný stav“ | navíc doporučené pole `resumed` v `hello` (knihovna ho nevyžaduje; je v `JobEvent::raw`) |
| `job.json`, `mode`, tabulka úloh, `ITHACA_MODELS_DIR`, kódy `no_face` apod. | definuje | knihovna nezná – věc editoru |
| zavření stdin, kód 130 při zrušení | definuje | knihovna jen spoléhá na chování procesu; netestuje ho u cizích skriptů |

Žádná z odchylek nemění tvar zpráv na drátě – skript psaný podle `python-bridge.md` s knihovnou
funguje.
