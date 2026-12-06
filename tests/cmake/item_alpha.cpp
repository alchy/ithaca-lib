// @component cmake-tests
// @purpose   Polozka "alpha" prikladu registru: prihlasovaci funkce ve vlastni knihovne.
// @depends   -
// @thread    any
#include "registry_demo.h"

namespace demo {

// Prihlasi polozku alpha. Vlakno: libovolne. Chybu nehlasi.
void install_alpha(Log& log) { log.push_back("alpha"); }

}  // namespace demo
