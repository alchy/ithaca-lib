# Testy komponenty process (cil ithaca::process): kazdy test_*.cpp -> ctest test_process_<x>.
# Testy s podprocesem spousteji skutecne male skripty v Pythonu (tests/process/scripts, jen
# standardni knihovna). Python se hleda pri konfiguraci; bez nej se tyto testy preskoci.
# Vse se pise jen do docasnych slozek (process_test_util.h).
ithaca_add_tests(process "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::process)

# Prekladany priklad ze stranky docs/api/process.md.
ithaca_add_test(test_process_example "${CMAKE_CURRENT_SOURCE_DIR}/example_process.cpp" ithaca::process)

find_program(ITHACA_TEST_PYTHON_EXECUTABLE NAMES python3 python)
if(NOT ITHACA_TEST_PYTHON_EXECUTABLE)
    message(WARNING "ithaca-lib: python3 nenalezen, testy podprocesu (test_process_*) se preskoci.")
    set(ITHACA_TEST_PYTHON_EXECUTABLE "")
endif()

get_property(_process_tests DIRECTORY PROPERTY TESTS)
foreach(_test IN LISTS _process_tests)
    target_compile_definitions(${_test} PRIVATE
        ITHACA_TEST_PYTHON="${ITHACA_TEST_PYTHON_EXECUTABLE}"
        ITHACA_TEST_SCRIPTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/scripts")
endforeach()

# Skutecne procesy a cekani na limity: delsi limit pro zatizeny stroj (opakovani, -j 3, TSan).
set_tests_properties(${_process_tests} PROPERTIES TIMEOUT 180)
