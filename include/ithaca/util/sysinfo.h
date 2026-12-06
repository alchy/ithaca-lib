// @component util
// @purpose   Dotazy na pamet pocitace: celkova a prave volna fyzicka RAM.
// @depends   -
// @thread    any
#pragma once

#include <cstdint>

namespace ithaca::util {

// Celkova fyzicka RAM v bajtech. Vlakno: libovolne mimo RT (systemove volani).
// Chyba: vraci 0 = nezname (volajici pak napr. vypne strop pameti).
uint64_t systemTotalRamBytes() noexcept;

// Prave pouzitelna fyzicka RAM v bajtech (macOS: volne + neaktivni + vyprazdnitelne stranky,
// Windows: ullAvailPhys). Vlakno: libovolne mimo RT. Chyba: vraci 0 = nezname.
uint64_t systemAvailableRamBytes() noexcept;

}  // namespace ithaca::util
