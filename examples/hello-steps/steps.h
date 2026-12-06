// @component examples
// @purpose   Ukazka hello-steps: prihlasovaci funkce dvou modulu kroku (count a report).
// @depends   workflow
// @thread    any
//
// Program vidi z modulu JEN tyto dve funkce. Moduly se navzajem nevkladaji a potkavaji se pouze
// pres soubor formatu "demo-count" (hlavicka artefaktu, pole data: done, total, sum).
#pragma once

#include <ithaca/workflow/registry.h>

namespace hello_steps {

// Modul "count": sluzba pocita na pozadi a prubezne zapisuje svuj vystupni artefakt.
// Vlakno: start programu. Chybu nehlasi.
void install_count(ithaca::workflow::Registrar& registrar);

// Modul "report": sleduje zmeny vstupniho artefaktu a po kazde zmene prepocita svuj vystup.
// Vlakno: start programu. Chybu nehlasi.
void install_report(ithaca::workflow::Registrar& registrar);

}  // namespace hello_steps
