# Cil ithaca::process (STATIC): podproces (spusteni, radky, ukonceni stromu), kodek JSON Lines
# protokolu ithaca-job-events/1, jednorazova uloha nad podprocesem a trvaly pracovni proces.
# docs/architecture.md, kap. 7.5-7.6; docs/api/process.md; docs/protocols/job-events.md.
if(WIN32)
    set(_ithaca_process_platform process_win.cpp pty_win.cpp)
else()
    set(_ithaca_process_platform process_posix.cpp pty_posix.cpp)
endif()

add_library(ithaca_process STATIC
    json_lines.cpp
    process_common.cpp
    executable_path.cpp
    process_job.cpp
    worker_process.cpp
    ${_ithaca_process_platform})
add_library(ithaca::process ALIAS ithaca_process)

ithaca_target_defaults(ithaca_process)
target_compile_features(ithaca_process PUBLIC cxx_std_20)

# ithaca::tasks je verejny (runProcessJob bere JobContext), ithaca::json take (JobEvent nese Json).
target_link_libraries(ithaca_process PUBLIC ithaca::tasks ithaca::json ithaca::core)
