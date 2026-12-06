# Cil ithaca::hooks (INTERFACE, jen hlavicky): kontrakty hook vrstvy mezi GUI a enginy / sluzbami.
# Z knihovny vklada jen core/result.h, aby ho mohl vlozit engine, modul i stranka GUI.
add_library(ithaca_hooks INTERFACE)
add_library(ithaca::hooks ALIAS ithaca_hooks)
target_include_directories(ithaca_hooks INTERFACE "${ITHACA_LIB_SOURCE_DIR}/include")
target_compile_features(ithaca_hooks INTERFACE cxx_std_20)
target_link_libraries(ithaca_hooks INTERFACE ithaca::core)
