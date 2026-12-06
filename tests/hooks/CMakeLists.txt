# Testy komponenty hooks (cil ithaca::hooks): kazdy test_*.cpp -> ctest test_hooks_<x>.
ithaca_add_tests(hooks "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::hooks ithaca::testkit)

# Prekladany priklad ze stranky docs/api/hooks.md.
ithaca_add_test(test_hooks_example "${CMAKE_CURRENT_SOURCE_DIR}/example_hooks.cpp" ithaca::hooks ithaca::testkit)
