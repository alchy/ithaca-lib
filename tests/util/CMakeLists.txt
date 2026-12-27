# Testy komponenty util (cil ithaca::core): kazdy test_*.cpp -> ctest test_util_<x>.
ithaca_add_tests(util "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::core)

# Prekladany priklad ze stranky docs/api/util.md.
ithaca_add_test(test_util_example "${CMAKE_CURRENT_SOURCE_DIR}/example_util.cpp" ithaca::core)

# Vicevlaknove stress testy potrebuji vetsi rezervu casoveho limitu.
set_tests_properties(test_util_rt_retire_queue test_util_triple_buffer PROPERTIES TIMEOUT 180)

# Pojistka: kdyby nektery test zapomnel predat docasnou slozku, zapise do slozky sestaveni a ne
# do skutecne uzivatelske slozky (~/Library/Application Support/.ithaca-config).
get_property(_util_tests DIRECTORY PROPERTY TESTS)
set_tests_properties(${_util_tests} PROPERTIES ENVIRONMENT
    "ITHACA_CONFIG_DIR=${CMAKE_CURRENT_BINARY_DIR}/test-user-dir/config;ITHACA_LOG_DIR=${CMAKE_CURRENT_BINARY_DIR}/test-user-dir/logs")
