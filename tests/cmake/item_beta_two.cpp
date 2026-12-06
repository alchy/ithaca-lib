// @component cmake-tests
// @purpose   Polozka "beta-two" prikladu registru: jmeno s pomlckou se v C++ pise s podtrzitkem.
// @depends   -
// @thread    any
#include "registry_demo.h"

namespace demo {

// Prihlasi polozku beta-two. Vlakno: libovolne. Chybu nehlasi.
void install_beta_two(Log& log) { log.push_back("beta-two"); }

}  // namespace demo
