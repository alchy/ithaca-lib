// @component cmake-tests
// @purpose   Program ciziho projektu: zavola oba generovane registry a vypise poradi.
// @depends   core
// @thread    any
#include "consumer.h"

#include <ithaca/core/version.h>

#include <cstdio>

int main() {
    consumer::Registrar registrar;
    consumer::installBuiltinPlugins(registrar);
    consumer::installBuiltinEffects(registrar);
    std::printf("ithaca-lib %s:", ithaca::core::versionString());
    for (const std::string& name : registrar.names) std::printf(" %s", name.c_str());
    std::printf("\n");
    return registrar.names.size() == 3 && consumer::builtinPlugins().size() == 1 ? 0 : 1;
}
