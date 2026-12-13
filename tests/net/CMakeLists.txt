# Testy komponenty net (cil ithaca::net): kazdy test_*.cpp -> ctest test_net_<x>.
# Jen smycka 127.0.0.1; zadny provoz ven.
if(ITHACA_LIB_WITH_APSSH)
    ithaca_add_tests(net "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::net)

    # Prekladany priklad ze stranky docs/api/net.md.
    ithaca_add_test(test_net_example "${CMAKE_CURRENT_SOURCE_DIR}/example_net.cpp" ithaca::net)
endif()
