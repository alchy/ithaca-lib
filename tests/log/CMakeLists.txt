# Testy komponenty log (cil ithaca::core): kazdy test_*.cpp -> ctest test_log_<x>.
ithaca_add_tests(log "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::core)

# Prekladany priklad ze stranky docs/api/log.md.
ithaca_add_test(test_log_example "${CMAKE_CURRENT_SOURCE_DIR}/example_log.cpp" ithaca::core)

# Pomocny program, ktery opravdu spadne (bez doctestu). Test zpravy o padu dostane jeho cestu.
add_executable(ithaca_test_crash_child "${CMAKE_CURRENT_SOURCE_DIR}/crash_child.cpp")
ithaca_target_defaults(ithaca_test_crash_child)
target_link_libraries(ithaca_test_crash_child PRIVATE ithaca::core)
add_dependencies(test_log_crash_report ithaca_test_crash_child)
target_compile_definitions(test_log_crash_report PRIVATE
    ITHACA_TEST_CRASH_CHILD="$<TARGET_FILE:ithaca_test_crash_child>")

# Pojistka: kdyby nektery test zapomnel predat docasnou slozku, zapise do slozky sestaveni a ne
# do skutecne uzivatelske slozky (~/Library/Application Support/.ithaca-config).
get_property(_log_tests DIRECTORY PROPERTY TESTS)
set_tests_properties(${_log_tests} PROPERTIES ENVIRONMENT
    "ITHACA_CONFIG_DIR=${CMAKE_CURRENT_BINARY_DIR}/test-user-dir/config;ITHACA_LOG_DIR=${CMAKE_CURRENT_BINARY_DIR}/test-user-dir/logs")
