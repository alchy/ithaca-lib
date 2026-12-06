// @component cmake-tests
// @purpose   Typy maleho ciziho projektu pro test funkci CMake (registr modulu a efektu jako v ithaca-legacy).
// @depends   -
// @thread    any
#pragma once

#include <string>
#include <vector>

namespace consumer {

// Kam se moduly a efekty prihlasuji.
struct Registrar {
    std::vector<std::string> names;
};

// Radek tabulky modulu.
struct Plugin {
    const char* name;
    void (*install)(Registrar&);
};

// GENEROVANO funkci ithaca_generate_registry. Vlakno: libovolne.
void installBuiltinPlugins(Registrar& registrar);
// GENEROVANO funkci ithaca_generate_registry. Vlakno: libovolne.
const std::vector<Plugin>& builtinPlugins();
// GENEROVANO funkci ithaca_generate_registry. Vlakno: libovolne.
void installBuiltinEffects(Registrar& registrar);

}  // namespace consumer
