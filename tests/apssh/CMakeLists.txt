# Testy jadra apssh (cile ithaca::apssh_codec, apssh_events, apssh_secure, apssh_identity).
# Kazdy test_*.cpp -> ctest test_apssh_<vrstva>_<x>. Testy ctou zlate vektory z
# tests/fixtures/apssh (jen cteni); jinak nic na disk nepisou a sit nepouzivaji.
if(ITHACA_LIB_WITH_APSSH)
    set(_apssh_fixtures "${ITHACA_LIB_SOURCE_DIR}/tests/fixtures/apssh")
    set(_apssh_all ithaca::apssh_identity ithaca::apssh_secure ithaca::apssh_events ithaca::apssh_codec
                   ithaca::crypto ithaca::io)

    function(_apssh_tests layer)
        ithaca_add_tests(apssh_${layer} "${CMAKE_CURRENT_SOURCE_DIR}/${layer}" ${ARGN})
        file(GLOB _sources "${CMAKE_CURRENT_SOURCE_DIR}/${layer}/test_*.cpp")
        foreach(_source IN LISTS _sources)
            get_filename_component(_stem "${_source}" NAME_WE)
            string(REGEX REPLACE "^test_" "" _short "${_stem}")
            target_compile_definitions(test_apssh_${layer}_${_short} PRIVATE APSSH_TEST_FIXTURE_DIR="${_apssh_fixtures}")
        endforeach()
    endfunction()

    _apssh_tests(codec    ithaca::apssh_codec ithaca::crypto ithaca::io)
    _apssh_tests(events   ithaca::apssh_events ithaca::apssh_codec ithaca::crypto ithaca::io)
    _apssh_tests(secure   ${_apssh_all})
    _apssh_tests(identity ${_apssh_all})

    # Prekladane priklady ze stranek docs/api/apssh_*.md.
    ithaca_add_test(test_apssh_codec_example "${CMAKE_CURRENT_SOURCE_DIR}/codec/example_apssh_codec.cpp" ithaca::apssh_codec)
    ithaca_add_test(test_apssh_events_example "${CMAKE_CURRENT_SOURCE_DIR}/events/example_apssh_events.cpp" ithaca::apssh_events)
    ithaca_add_test(test_apssh_secure_example "${CMAKE_CURRENT_SOURCE_DIR}/secure/example_apssh_secure.cpp" ${_apssh_all})
    ithaca_add_test(test_apssh_identity_example "${CMAKE_CURRENT_SOURCE_DIR}/identity/example_apssh_identity.cpp" ${_apssh_all})

    # Katalog udalosti v knihovne (event_id.h, event_catalog_table.inc) musi odpovidat log-events.json.
    ithaca_find_python(ITHACA_LIB_PYTHON)
    if(ITHACA_LIB_PYTHON)
        add_test(NAME test_apssh_events_catalog_generated
            COMMAND "${ITHACA_LIB_PYTHON}" "${ITHACA_LIB_SOURCE_DIR}/tools/apssh/generate_event_catalog.py" --check)
        set_tests_properties(test_apssh_events_catalog_generated PROPERTIES TIMEOUT 60)
    else()
        message(WARNING "ithaca-lib: python3 nenalezen, test_apssh_events_catalog_generated se nespusti.")
    endif()
endif()
