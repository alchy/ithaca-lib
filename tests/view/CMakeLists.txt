# Testy komponenty view (cil ithaca::view): kazdy test_*.cpp -> ctest test_view_<x>.
# Vsechny bezi bez okna, proti zapisujicimu Ui a platnu z ithaca::testkit.
ithaca_add_tests(view "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::view ithaca::testkit)

# Prekladany priklad ze stranky docs/api/view.md.
ithaca_add_test(test_view_example "${CMAKE_CURRENT_SOURCE_DIR}/example_view.cpp" ithaca::view ithaca::testkit)

# Golden soubory ukazkove stranky lezi vedle testu (tests/view/golden/*.txt).
target_compile_definitions(test_view_sample_page PRIVATE
    ITHACA_TEST_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")

# Test verejnych hlavicek cte zdrojovy strom (zadne imgui / SDL / OpenGL ve view, hooks, testkit).
target_compile_definitions(test_view_public_headers PRIVATE
    ITHACA_TEST_INCLUDE_DIR="${ITHACA_LIB_SOURCE_DIR}/include/ithaca")
