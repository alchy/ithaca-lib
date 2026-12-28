# Testy ap (cile ithaca::ap_codec, ap_events, ap_secure, ap_identity, ap_control,
# ap_transport, ap_connection, ap_profile, ap_device). Kazdy test_*.cpp -> ctest
# test_ap_<vrstva>_<x>. Testy ctou zlate vektory z tests/fixtures/ap (jen cteni); na disk pisi
# jen testy profilu a fasady, a to do docasnych slozek. Sit pouzivaji jen testy
# test_ap_network_* (a test_ap_python), a to vyhradne 127.0.0.1 proti vlastnimu serveru.
if(ITHACA_LIB_WITH_AP)
    set(_ap_fixtures "${ITHACA_LIB_SOURCE_DIR}/tests/fixtures/ap")
    set(_ap_all ithaca::ap_identity ithaca::ap_secure ithaca::ap_events ithaca::ap_codec
                   ithaca::crypto ithaca::io)

    function(_ap_tests layer)
        ithaca_add_tests(ap_${layer} "${CMAKE_CURRENT_SOURCE_DIR}/${layer}" ${ARGN})
        file(GLOB _sources "${CMAKE_CURRENT_SOURCE_DIR}/${layer}/test_*.cpp")
        foreach(_source IN LISTS _sources)
            get_filename_component(_stem "${_source}" NAME_WE)
            string(REGEX REPLACE "^test_" "" _short "${_stem}")
            target_compile_definitions(test_ap_${layer}_${_short} PRIVATE AP_TEST_FIXTURE_DIR="${_ap_fixtures}")
        endforeach()
    endfunction()

    _ap_tests(codec    ithaca::ap_codec ithaca::crypto ithaca::io)
    _ap_tests(events   ithaca::ap_events ithaca::ap_codec ithaca::crypto ithaca::io)
    _ap_tests(secure   ${_ap_all})
    _ap_tests(identity ${_ap_all})
    _ap_tests(control  ithaca::ap_control ${_ap_all})

    # Transport bez site: kodek WebSocketu, adresa relay, trubka v pameti a vlakno spojeni.
    _ap_tests(transport ithaca::ap_transport ithaca::net ithaca::crypto)
    # Mereni propustnosti udp_link (spodni mez 3.0 MiB/s) pri paralelnim behu ctest na malo jadrech
    # nedosahne meze; bezi samostatne, mez zustava.
    set_tests_properties(test_ap_transport_udp_link PROPERTIES RUN_SERIAL TRUE)

    # Spojeni nad trubkou v pameti (bez site), profil zarizeni a fasada bez site. Profil a fasada
    # pisi jen do docasnych slozek (tests/io/io_test_dir.h).
    _ap_tests(connection ithaca::ap_connection ithaca::ap_control ithaca::ap_transport ${_ap_all})
    _ap_tests(profile ithaca::ap_profile ithaca::ap_control ithaca::ap_transport ${_ap_all})
    _ap_tests(device ithaca::ap_device ithaca::ap_testkit ithaca::ap_profile ithaca::ap_control ${_ap_all})
    # Mistni webove rozhrani bez relay a bez sluzby aplikace: server HTTP na 127.0.0.1, ochrana
    # pozadavku, vlastni sluzba a stranka testu.
    _ap_tests(local_ui ithaca::ap_local_web ithaca::net ${_ap_all})

    # --- sitove testy: klient proti testovacimu serveru TLS + WebSocket na 127.0.0.1 --------------
    # Program testu spousti tests/ap/transport/run_with_test_server.py: nastartuje server (jen
    # standardni knihovna Pythonu) a porty preda v promennych AP_TEST_PORT_*. Bez Pythonu se
    # program spusti primo a SELZE na chybejicich promennych - sitove testy se nikdy nepreskakuji.
    ithaca_find_python(ITHACA_LIB_PYTHON)
    function(_ap_network_test short)
        set(_name test_ap_network_${short})
        ithaca_internal_add_executable(${_name} "${CMAKE_CURRENT_SOURCE_DIR}/network/test_${short}.cpp")
        ithaca_target_defaults(${_name})
        target_link_libraries(${_name} PRIVATE ithaca::test_main ${ARGN})
        target_compile_definitions(${_name} PRIVATE AP_TEST_FIXTURE_DIR="${_ap_fixtures}")
        if(WIN32)
            target_sources(${_name} PRIVATE "${ITHACA_LIB_SOURCE_DIR}/cmake/win/utf8.manifest")
        endif()
        if(ITHACA_LIB_PYTHON)
            add_test(NAME ${_name}
                COMMAND "${ITHACA_LIB_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/transport/run_with_test_server.py" $<TARGET_FILE:${_name}>)
        else()
            message(WARNING "ithaca-lib: python3 nenalezen - sitovy test ${_name} SELZE (potrebuje testovaci server).")
            add_test(NAME ${_name} COMMAND ${_name})
        endif()
        set_tests_properties(${_name} PROPERTIES TIMEOUT 60)
    endfunction()
    _ap_network_test(websocket_link ithaca::ap_connection ithaca::ap_transport ithaca::net ithaca::crypto)
    _ap_network_test(connections ithaca::ap_connection ithaca::ap_control ithaca::ap_transport ithaca::net ${_ap_all})
    _ap_network_test(device_network ithaca::ap_device ithaca::ap_connection ithaca::ap_control ithaca::ap_transport ithaca::net ${_ap_all})
    # Zero-TOFU pres DNS TXT (doplnek S19 bod 20): Device s podvrzenym DnsPinResolver, bez DoH.
    _ap_network_test(device_dns_pin ithaca::ap_device ithaca::ap_connection ithaca::ap_control ithaca::ap_transport ithaca::net ${_ap_all})
    # Dotaz DoH proti testovacimu serveru (Accept, poradi resolveru); vnitrni hlavicka dns_pin_internal.h.
    _ap_network_test(dns_pin_doh ithaca::ap_connection ithaca::ap_transport ithaca::net ithaca::crypto)
    target_include_directories(test_ap_network_dns_pin_doh PRIVATE "${ITHACA_LIB_SOURCE_DIR}/src/ap/connection")

    # Prekladane priklady ze stranek docs/api/ap_*.md.
    ithaca_add_test(test_ap_codec_example "${CMAKE_CURRENT_SOURCE_DIR}/codec/example_ap_codec.cpp" ithaca::ap_codec)
    ithaca_add_test(test_ap_events_example "${CMAKE_CURRENT_SOURCE_DIR}/events/example_ap_events.cpp" ithaca::ap_events)
    ithaca_add_test(test_ap_secure_example "${CMAKE_CURRENT_SOURCE_DIR}/secure/example_ap_secure.cpp" ${_ap_all})
    ithaca_add_test(test_ap_identity_example "${CMAKE_CURRENT_SOURCE_DIR}/identity/example_ap_identity.cpp" ${_ap_all})
    ithaca_add_test(test_ap_control_example "${CMAKE_CURRENT_SOURCE_DIR}/control/example_ap_control.cpp" ithaca::ap_control ${_ap_all})

    # Ploche C API proti sdilene knihovne ap (jen symboly z ap_c.h); header_check.c overuje,
    # ze hlavicku prelozi cisty C. Na Windows test najde ap.dll pres PATH.
    ithaca_add_test(test_ap_c_api "${CMAKE_CURRENT_SOURCE_DIR}/c_api/test_ap_c.cpp" ithaca::ap_shared)
    target_sources(test_ap_c_api PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/c_api/header_check.c"
                                         "${CMAKE_CURRENT_SOURCE_DIR}/c_api/header_order_check.c")
    set_tests_properties(test_ap_c_api PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:ithaca_ap_shared>")
    # Rozsireni C API (ap_c_extension.h) proti objektove knihovne ithaca::ap_c (bez sdilene knihovny).
    ithaca_add_test(test_ap_c_extension "${CMAKE_CURRENT_SOURCE_DIR}/c_api/test_ap_c_extension.cpp" ithaca::ap_c)
    # JSON udalosti fasady (vnitrni deviceEventJson, stejna cesta jako ap_device_wait_events).
    ithaca_add_test(test_ap_c_event_json "${CMAKE_CURRENT_SOURCE_DIR}/c_api/test_ap_c_event_json.cpp" ithaca::ap_c)

    # Katalog udalosti v knihovne (event_id.h, event_catalog_table.inc) musi odpovidat log-events.json.
    ithaca_find_python(ITHACA_LIB_PYTHON)
    if(ITHACA_LIB_PYTHON)
        add_test(NAME test_ap_events_catalog_generated
            COMMAND "${ITHACA_LIB_PYTHON}" "${ITHACA_LIB_SOURCE_DIR}/tools/ap/generate_event_catalog.py" --check)
        set_tests_properties(test_ap_events_catalog_generated PROPERTIES TIMEOUT 60)
        # Knihovna a dokumentace neobsahuji proprietarni jmena aplikaci ani odkazy.
        add_test(NAME test_ap_no_app_names
            COMMAND "${ITHACA_LIB_PYTHON}" "${ITHACA_LIB_SOURCE_DIR}/tools/ap/check_app_names.py")
        set_tests_properties(test_ap_no_app_names PROPERTIES TIMEOUT 60)
    else()
        message(WARNING "ithaca-lib: python3 nenalezen, test_ap_events_catalog_generated se nespusti.")
    endif()
endif()

# --- Python balicek ap (python/ithaca/ap) nad sdilenou knihovnou ap -------------------------
# Testy bezi pres spoustec python/tests/run_with_python.py: potrebuji balicek cffi
# (python3 -m pip install -r python/ithaca/ap/requirements.txt). Kdyz chybi, test se preskoci
# (kod 77) a vypise, co doinstalovat; uz pri konfiguraci na to upozorni zprava nize.
# Knihovnu testy dostanou cestou v AP_LIBRARY, hlavicku v AP_HEADER.
ithaca_find_python(ITHACA_LIB_PYTHON)
if(NOT ITHACA_LIB_WITH_AP)
    # bez ap neexistuje sdilena knihovna (cil ithaca_ap_shared) - neni co zkouset
elseif(ITHACA_LIB_PYTHON)
    set(_python_tests "${ITHACA_LIB_SOURCE_DIR}/python/tests")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env ITHACA_PYTHON_REQUIRES=cffi
                "${ITHACA_LIB_PYTHON}" "${_python_tests}/run_with_python.py" -c "pass"
        RESULT_VARIABLE _ap_python_probe OUTPUT_QUIET ERROR_QUIET)
    if(NOT _ap_python_probe EQUAL 0)
        message(WARNING "ithaca-lib: Python nema balicek cffi - test test_ap_python se PRESKOCI. "
                        "Doinstaluj: python3 -m pip install -r python/ithaca/ap/requirements.txt")
    endif()
    add_test(NAME test_ap_python
        COMMAND "${ITHACA_LIB_PYTHON}" "${_python_tests}/run_with_python.py" -m unittest discover -v
                -s "${_python_tests}/ap_api" -t "${_python_tests}/ap_api" -p "test_*.py")
    set_tests_properties(test_ap_python PROPERTIES
        SKIP_RETURN_CODE 77
        TIMEOUT 300
        ENVIRONMENT "ITHACA_PYTHON_REQUIRES=cffi;ITHACA_PYTHON_INSTALL=python3 -m pip install -r python/ithaca/ap/requirements.txt;AP_LIBRARY=$<TARGET_FILE:ithaca_ap_shared>;AP_HEADER=${ITHACA_LIB_SOURCE_DIR}/include/ithaca/ap/ap_c.h;ITHACA_LIB_ROOT=${ITHACA_LIB_SOURCE_DIR}")
else()
    message(WARNING "ithaca-lib: python3 nenalezen, test Python balicku ap (test_ap_python) se nespusti.")
endif()
