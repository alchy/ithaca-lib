// @component util
// @purpose   Aktualni cas: mikrosekundy od roku 1970 a text ISO 8601 (metadata souboru, logy).
// @depends   -
// @thread    any
#pragma once

#include <cstdint>
#include <string>

namespace ithaca::util {

// Mikrosekundy od 1. 1. 1970 (systemove hodiny). Vlakno: libovolne, RT-SAFE. Chybu nehlasi.
uint64_t nowMicros() noexcept;

// Prevede mikrosekundy od 1970 na text ISO 8601 v UTC, napr. "2026-12-06T07:15:02Z".
// Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
std::string microsToIso(uint64_t micros_since_epoch);

// Aktualni cas v UTC jako text ISO 8601. Vlakno: libovolne mimo RT (alokuje). Chybu nehlasi.
std::string nowIso();

}  // namespace ithaca::util
