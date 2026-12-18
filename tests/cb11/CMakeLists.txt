# Testy modularniho jadra CB11 (jen s ITHACA_LIB_WITH_CB11=ON).
if(ITHACA_LIB_WITH_CB11)
    set(_cb11_fixtures "${ITHACA_LIB_SOURCE_DIR}/tests/fixtures/cb11")

    function(_cb11_tests layer)
        ithaca_add_tests(cb11_${layer} "${CMAKE_CURRENT_SOURCE_DIR}/${layer}" ${ARGN})
        file(GLOB _sources "${CMAKE_CURRENT_SOURCE_DIR}/${layer}/test_*.cpp")
        foreach(_source IN LISTS _sources)
            get_filename_component(_stem "${_source}" NAME_WE)
            string(REGEX REPLACE "^test_" "" _short "${_stem}")
            target_compile_definitions(test_cb11_${layer}_${_short}
                PRIVATE CB11_TEST_FIXTURE_DIR="${_cb11_fixtures}")
        endforeach()
    endfunction()

    _cb11_tests(blas    ithaca::cb11_blas ithaca::core)
    _cb11_tests(weights ithaca::cb11_weights ithaca::core ithaca::json)
    _cb11_tests(conllu  ithaca::cb11_conllu ithaca::core)
    _cb11_tests(graph   ithaca::cb11_graph ithaca::core ithaca::json)

    # Ploche C11 API proti sdilene knihovne ithaca_cb11; header_check.c overuje preklad v cistem C11.
    ithaca_add_test(test_cb11_c_api "${CMAKE_CURRENT_SOURCE_DIR}/c_api/test_cb11_c.cpp"
                    ithaca::cb11_shared ithaca::cb11_runtime ithaca::core)
    target_sources(test_cb11_c_api PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/c_api/header_check.c")
    set_tests_properties(test_cb11_c_api PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:ithaca_cb11_shared>")
endif()
