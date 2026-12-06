// @component workflow
// @purpose   Hotovy vstupni bod prikazove radky: spusti jeden krok workflow nad ulozenymi vstupy, vypise kroky a stav.
// @depends   io, tasks
// @thread    worker
//
// NENI RT-SAFE. Vse, co jde z okna, jde i z prikazove radky - stejnym kodem kroku (runHeadless).
//
//   <program> steps
//       vypise strom kroku: id, titulek, vstupy a vystupy s formatem
//   <program> state <id> --in role=cesta [--in ...] --out role=cesta [--out ...]
//       vypise stav kroku spocitany z hlavicek (Ready, Stale, Done ...) a duvod
//   <program> step <id> --in role=cesta [--in ...] --out role=cesta [--out ...] [--work slozka] [-- argumenty kroku]
//       otevre krok, zavola runHeadless(argumenty) a krok zavre
//
// Roli s `many` lze zadat vicekrat (--in video=a.json --in video=b.json). Bez --work je pracovni
// slozka "<slozka prvniho vystupu>/work".
// Navratovy kod: 0 uspech (u `state` vzdy, kdyz stav jde spocitat), 1 krok selhal nebo je Blocked,
// 2 spatne pouziti (neznamy krok, role, chybejici vystup).
#pragma once

#include <ithaca/io/vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/workflow/registry.h>

#include <functional>
#include <ostream>
#include <string>
#include <vector>

namespace ithaca::workflow {

// Spusti prikaz z argumentu `args` (BEZ jmena programu). Vypisy jdou do `out`, chyby do `err`.
// `vfs` = soubory (program predava io::nativeVfs(), testy docasnou slozku nebo pamet).
// NE Z GUI VLAKNA (blokuje do konce kroku). Chyby hlasi navratovym kodem a textem v `err`.
int runStepCli(const StepRegistry& registry, const std::vector<std::string>& args, io::Vfs& vfs,
               std::ostream& out, std::ostream& err);

// Totez pro main(): argumenty z argv (argv[0] se preskoci), soubory pres io::nativeVfs(), vypisy
// na std::cout a std::cerr. NE Z GUI VLAKNA.
int runStepCli(const StepRegistry& registry, int argc, char** argv);

// Pomucka pro runHeadless(): pumpuje spravce uloh (doruceni vysledku na volajicim vlakne) a spi
// po 2 ms, dokud `done` nevrati true; nejdele `timeout_ms` (zaporne = bez limitu). Vraci false,
// kdyz vyprsel limit. NE Z GUI VLAKNA.
bool pumpUntil(tasks::JobManager& jobs, const std::function<bool()>& done, int timeout_ms = -1);

}  // namespace ithaca::workflow
