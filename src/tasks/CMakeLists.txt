# Cil ithaca::tasks (STATIC): spravce uloh na pozadi (fronta, strop vlaken, zamky dat) a sluzby
# (schranka prikazu, publikovany snimek s verzi). docs/architecture.md, kap. 7.1-7.4; docs/api/tasks.md.
add_library(ithaca_tasks STATIC
    job_manager.cpp
    service.cpp
    thread_rules.cpp)
add_library(ithaca::tasks ALIAS ithaca_tasks)

ithaca_target_defaults(ithaca_tasks)
target_compile_features(ithaca_tasks PUBLIC cxx_std_20)

# ithaca::hooks je verejny (JobInfo, LockInfo, IServiceControl jsou v rozhrani); ithaca::core
# kvuli Result a loggeru. Vlakna: kazda bezici uloha ma vlastni vlakno.
find_package(Threads REQUIRED)
target_link_libraries(ithaca_tasks PUBLIC ithaca::hooks ithaca::core Threads::Threads)
