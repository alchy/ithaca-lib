# Cil ithaca::core (STATIC): tri komponenty v jedne knihovne (docs/architecture.md, kap. 1.4 a 2.1):
#   core  - Result / Status, verze, Base32/Base45  (src/core, include/ithaca/core)
#   log   - logger                                 (src/log,  include/ithaca/log)
#   util  - konfigurace, zprava o padu, RT priorita, drobne nastroje (src/util, include/ithaca/util)
# Smer zavislosti uvnitr cile: core <- util <- log. Hlida ho lint (test_layers).
set(_ithaca_log_dir  "${CMAKE_CURRENT_SOURCE_DIR}/../log")
set(_ithaca_util_dir "${CMAKE_CURRENT_SOURCE_DIR}/../util")

add_library(ithaca_core STATIC
    base32.cpp
    base45.cpp
    version.cpp

    "${_ithaca_log_dir}/app_log.cpp"
    "${_ithaca_log_dir}/audio_thread_log.cpp"
    "${_ithaca_log_dir}/log.cpp"
    "${_ithaca_log_dir}/log_ring.cpp"

    "${_ithaca_util_dir}/audio_thread.cpp"
    "${_ithaca_util_dir}/config_dir.cpp"
    "${_ithaca_util_dir}/crash_handler.cpp"
    "${_ithaca_util_dir}/crc32.cpp"
    "${_ithaca_util_dir}/i18n.cpp"
    "${_ithaca_util_dir}/iso_time.cpp"
    "${_ithaca_util_dir}/parallel.cpp"
    "${_ithaca_util_dir}/rt_priority.cpp"
    "${_ithaca_util_dir}/safe_filename.cpp"
    "${_ithaca_util_dir}/sysinfo.cpp"
    "${_ithaca_util_dir}/utf8.cpp"
    "${_ithaca_util_dir}/utf8_path.cpp"
    "${_ithaca_util_dir}/console_input.cpp")
add_library(ithaca::core ALIAS ithaca_core)

# Jedina vkladaci cesta knihovny: #include <ithaca/log/log.h>
target_include_directories(ithaca_core PUBLIC "${ITHACA_LIB_SOURCE_DIR}/include")
target_compile_features(ithaca_core PUBLIC cxx_std_20)
ithaca_target_defaults(ithaca_core)

# Vlakna (flush vlakno loggeru, parallelFor).
find_package(Threads REQUIRED)
target_link_libraries(ithaca_core PUBLIC Threads::Threads)

# Systemove knihovny Windows: avrt = MMCSS (RT priorita), dbghelp = vypis zasobniku a minidump.
if(WIN32)
    target_link_libraries(ithaca_core PRIVATE avrt dbghelp)
endif()
