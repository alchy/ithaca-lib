# Testy komponenty tasks (cil ithaca::tasks): kazdy test_*.cpp -> ctest test_tasks_<x>.
# Bez okna a bez disku; ulohy v testech ridi zavory (tasks_test_util.h), ne casovani.
ithaca_add_tests(tasks "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::tasks)

# Prekladany priklad ze stranky docs/api/tasks.md.
ithaca_add_test(test_tasks_example "${CMAKE_CURRENT_SOURCE_DIR}/example_tasks.cpp" ithaca::tasks)

# Testy s vlakny: delsi limit pro zatizeny stroj (opakovani, -j 3, ThreadSanitizer).
set_tests_properties(test_tasks_job_manager test_tasks_locks test_tasks_service PROPERTIES TIMEOUT 180)
