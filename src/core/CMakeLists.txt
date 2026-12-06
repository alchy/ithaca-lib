# Vrstva core -> cil ithaca::core (STATIC). Zatim jen verze knihovny; Result, logger a util
# pribydou v milniku M1 (docs/architecture.md, kap. 2.1 a 10).
add_library(ithaca_core STATIC
    version.cpp)
add_library(ithaca::core ALIAS ithaca_core)

# Jedina vkladaci cesta knihovny: #include <ithaca/core/version.h>
target_include_directories(ithaca_core PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
target_compile_features(ithaca_core PUBLIC cxx_std_20)
ithaca_target_defaults(ithaca_core)
