# Testy komponenty artifact (cil ithaca::artifact): kazdy test_*.cpp -> ctest test_artifact_<x>.
# Vsechny odpovidaji vyberu `ctest -R artifact` (soubeh, ThrottledWriter, Watcher).
# Testy pisi jen do docasnych slozek (artifact_test_dir.h) nebo do pameti (io::MemVfs).
ithaca_add_tests(artifact "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::artifact)

# Prekladany priklad ze stranky docs/api/artifact.md.
ithaca_add_test(test_artifact_example "${CMAKE_CURRENT_SOURCE_DIR}/example_artifact.cpp" ithaca::artifact)

# Testy s vlakny a velkym souborem: delsi limit pro zatizeny stroj (opakovani, -j 3).
set_tests_properties(test_artifact_concurrency test_artifact_watcher test_artifact_large PROPERTIES TIMEOUT 180)

# Mereni kodeku binarniho JSON. Neni to test: spousti se rucne (viz docs/api/artifact.md).
add_executable(ithaca_bench_codecs "${CMAKE_CURRENT_SOURCE_DIR}/bench_codecs.cpp")
ithaca_target_defaults(ithaca_bench_codecs)
target_link_libraries(ithaca_bench_codecs PRIVATE ithaca::artifact)
