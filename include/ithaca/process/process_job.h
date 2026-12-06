// @component process
// @purpose   Jednorazova uloha nad podprocesem: radky protokolu preklada na prubeh ulohy a vrati JobResult.
// @depends   tasks
// @thread    worker
//
// NENI RT-SAFE. Pouziti (uloha v seznamu uloh, prubeh z udalosti progress, zruseni ukonci strom procesu):
//
//   jobs.submit(spec, [=](tasks::JobContext& context) {
//       return process::runProcessJob(process_spec, context);
//   });
//
// Uloha je uspesna, jen kdyz prisla udalost `result` A navratovy kod je 0.
//
// STROP VLAKEN (rozhodnuti D7): kdyz ProcessSpec::thread_limit neni nastaven, dostane podproces
// v ITHACA_THREADS presne tolik vlaken, kolik ma uloha pridelenych od spravce uloh
// (JobContext::threads()). Soucet pres vsechny soucasne bezici procesy tak neprekroci strop spravce.
#pragma once

#include <ithaca/process/json_lines.h>
#include <ithaca/process/process.h>
#include <ithaca/tasks/job_manager.h>

#include <functional>

namespace ithaca::process {

// Hlidani jednorazove ulohy.
struct ProcessJobOptions {
    int hello_timeout_ms = 10000;        // do kdy musi prijit hello; 0 = hello se nevyzaduje
                                         // (stary skript s tenkym obalem, ktery vyda jen result)
    int silence_timeout_ms = 0;          // > 0: proces, ktery tak dlouho nic nevypsal, je zaseknuty
                                         // a ukonci se; 0 = nehlidat (tiche dlouhe vypocty)
};

// Spusti proces, cte radky az do konce a vrati vysledek ulohy. Udalost `progress` plni prubeh
// v `context`, `log` a volny text jdou do logu (kanal "proc.<job>"), `on_event` (smi byt prazdna)
// dostane kazdou udalost vcetne zaverecne Exited - vola se na vlakne ulohy.
// NE Z GUI VLAKNA (blokuje do konce procesu). Vlakno: ulohy.
// Vysledek: ok (result_path, data_json z udalosti result) | Cancelled (zruseno, strom procesu
// ukoncen) | Timeout (casovy limit, chybejici hello, ticho) | Format (jina verze protokolu) |
// NotFound / Format / Unsupported / Internal podle kodu udalosti `error` | Internal (nenulovy
// navratovy kod, pad, konec bez udalosti result) | chyba z Process::start.
tasks::JobResult runProcessJob(const ProcessSpec& spec, tasks::JobContext& context,
                               const std::function<void(const JobEvent&)>& on_event = {},
                               const ProcessJobOptions& options = {});

// Prevede kod chyby protokolu ("input_missing") na ErrorCode knihovny. Neznamy kod = Internal.
// Vlakno: libovolne. Chybu nehlasi.
ErrorCode errorCodeFromProtocol(std::string_view code) noexcept;

}  // namespace ithaca::process
