// @component cmake-tests
// @purpose   Typy a deklarace maleho prikladu pro test funkce CMake ithaca_generate_registry.
// @depends   -
// @thread    any
//
// Polozka registru je funkce  void demo::install_<jmeno>(demo::Log&). Generovany zdroj (viz
// tests/cmake/CMakeLists.txt) definuje funkce deklarovane dole.
#pragma once

#include <string>
#include <vector>

namespace demo {

// Kam se polozky prihlasuji: prosty seznam jmen v poradi volani.
using Log = std::vector<std::string>;

// Radek tabulky registru: jmeno polozky z CMake a jeji prihlasovaci funkce.
struct Entry {
    const char* name;
    void (*install)(Log&);
};

// Zavola prihlasovaci funkce vsech polozek v poradi z CMake. GENEROVANO. Vlakno: libovolne.
void installAll(Log& log);
// Tabulka polozek v poradi z CMake. GENEROVANO. Vlakno: libovolne.
const std::vector<Entry>& entries();
// Registr bez polozek. GENEROVANO. Vlakno: libovolne.
void installNone(Log& log);

}  // namespace demo
