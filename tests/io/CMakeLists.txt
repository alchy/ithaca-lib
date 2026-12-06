# Testy komponenty io (cil ithaca::io): kazdy test_*.cpp -> ctest test_io_<x>.
# Testy pisi jen do docasnych slozek (tests/io/io_test_dir.h) nebo do pameti (io::MemVfs).
ithaca_add_tests(io "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::io)

# test_io_image si vyrabi testovaci JPG kodovacem stb (knihovna sama JPG nezapisuje).
target_link_libraries(test_io_image PRIVATE ithaca::3p_stb)

# Prekladany priklad ze stranky docs/api/io.md.
ithaca_add_test(test_io_example "${CMAKE_CURRENT_SOURCE_DIR}/example_io.cpp" ithaca::io)
ithaca_add_test(test_io_example_settings "${CMAKE_CURRENT_SOURCE_DIR}/example_settings.cpp" ithaca::io)
