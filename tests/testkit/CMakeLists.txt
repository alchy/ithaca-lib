# Testy komponenty testkit (cil ithaca::testkit): kazdy test_*.cpp -> ctest test_testkit_<x>.
ithaca_add_tests(testkit "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::testkit)

# Prekladany priklad ze stranky docs/api/testkit.md.
ithaca_add_test(test_testkit_example "${CMAKE_CURRENT_SOURCE_DIR}/example_testkit.cpp" ithaca::testkit)

# Test golden souboru zapisuje do docasne slozky ve slozce sestaveni, ne do repozitare.
target_compile_definitions(test_testkit_golden PRIVATE
    ITHACA_TEST_TEMP_DIR="${CMAKE_CURRENT_BINARY_DIR}/golden-temp")
