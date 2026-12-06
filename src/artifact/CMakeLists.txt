# Cil ithaca::artifact (STATIC): normalizovany soubor mezi moduly - hlavicka + prilohy,
# atomicky zapis, ThrottledWriter, Watcher (docs/architecture.md, kap. 9.1; docs/api/artifact.md).
add_library(ithaca_artifact STATIC
    artifact.cpp
    inspect.cpp
    throttled_writer.cpp
    watcher.cpp)
add_library(ithaca::artifact ALIAS ithaca_artifact)

ithaca_target_defaults(ithaca_artifact)
target_compile_features(ithaca_artifact PUBLIC cxx_std_20)

# ithaca::io je verejny (artifact.h vklada io/vfs.h a io/json_file.h, tedy i ithaca::json).
# Vlakna: pracovni vlakno Watcheru.
find_package(Threads REQUIRED)
target_link_libraries(ithaca_artifact PUBLIC ithaca::io Threads::Threads)
