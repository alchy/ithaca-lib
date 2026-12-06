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

# --- spolecne testovaci soubory (tests/fixtures/artifact) a krizove testy C++ x Python ---------
# Sada zapsana C++ a sada zapsana Pythonem lezi v Gitu; testy je jen ctou.
target_compile_definitions(test_artifact_fixtures PRIVATE
    ITHACA_TEST_FIXTURE_DIR="${ITHACA_LIB_SOURCE_DIR}/tests/fixtures/artifact")

# Generator sady zapsane C++ (spousti se rucne, viz tests/fixtures/artifact/README.md).
add_executable(ithaca_make_artifact_fixtures "${CMAKE_CURRENT_SOURCE_DIR}/make_fixtures.cpp")
ithaca_target_defaults(ithaca_make_artifact_fixtures)
target_link_libraries(ithaca_make_artifact_fixtures PRIVATE ithaca::artifact)

# Protejsek krizoveho testu soubehu (zapisovatel / ctenar v C++; druhou stranu dela Python).
add_executable(ithaca_artifact_cross_peer "${CMAKE_CURRENT_SOURCE_DIR}/cross_peer.cpp")
ithaca_target_defaults(ithaca_artifact_cross_peer)
target_link_libraries(ithaca_artifact_cross_peer PRIVATE ithaca::artifact)

# Testy Python modulu python/ithaca_artifact. Spoustec run_with_python.py (jen standardni
# knihovna) najde interpret s balicky msgpack a numpy: promenna prostredi ITHACA_PYTHON, jinak
# .venv v koreni repozitare. Kdyz takovy neni, test skonci kodem 77 = preskoceno (se zpravou proc).
# Preklad C++ na Pythonu nezavisi a nic nestahuje.
find_program(ITHACA_LIB_PYTHON NAMES python3 python)
if(ITHACA_LIB_PYTHON)
    set(_python_tests "${ITHACA_LIB_SOURCE_DIR}/python/tests")
    set(_run_python "${ITHACA_LIB_PYTHON}" "${_python_tests}/run_with_python.py")

    # Jednotkove testy modulu, cteni sady zapsane C++, priklad z docs/api/artifact.md.
    add_test(NAME test_artifact_python
        COMMAND ${_run_python} -m unittest discover -s "${_python_tests}" -t "${_python_tests}" -p "test_*.py")
    # Soubeh pres skutecne soubory: zapisovatel v jedne implementaci, ctenar ve druhe.
    add_test(NAME test_artifact_cross_python_writer
        COMMAND ${_run_python} "${_python_tests}/cross_run.py" --cpp-peer $<TARGET_FILE:ithaca_artifact_cross_peer> --writer python)
    add_test(NAME test_artifact_cross_cpp_writer
        COMMAND ${_run_python} "${_python_tests}/cross_run.py" --cpp-peer $<TARGET_FILE:ithaca_artifact_cross_peer> --writer cpp)
    set_tests_properties(test_artifact_python test_artifact_cross_python_writer test_artifact_cross_cpp_writer PROPERTIES
        SKIP_RETURN_CODE 77
        TIMEOUT 240
        ENVIRONMENT "ITHACA_ARTIFACT_TOOL=$<TARGET_FILE:ithaca-artifact>;ITHACA_LIB_ROOT=${ITHACA_LIB_SOURCE_DIR}")
else()
    message(WARNING "ithaca-lib: python3 nenalezen, testy Python modulu ithaca_artifact se nespusti.")
endif()
