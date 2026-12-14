# Testy apssh (cile ithaca::apssh_codec, apssh_events, apssh_secure, apssh_identity, apssh_control,
# apssh_transport, apssh_connection, apssh_profile, apssh_device). Kazdy test_*.cpp -> ctest
# test_apssh_<vrstva>_<x>. Testy ctou zlate vektory z tests/fixtures/apssh (jen cteni); na disk pisi
# jen testy profilu a fasady, a to do docasnych slozek. Sit pouzivaji jen testy
# test_apssh_network_* (a test_apssh_python), a to vyhradne 127.0.0.1 proti vlastnimu serveru.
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
    _apssh_tests(control  ithaca::apssh_control ${_apssh_all})

    # Transport bez site: kodek WebSocketu, adresa relay, trubka v pameti a vlakno spojeni.
    _apssh_tests(transport ithaca::apssh_transport ithaca::net ithaca::crypto)

    # Spojeni nad trubkou v pameti (bez site), profil zarizeni a fasada bez site. Profil a fasada
    # pisi jen do docasnych slozek (tests/io/io_test_dir.h).
    _apssh_tests(connection ithaca::apssh_connection ithaca::apssh_control ithaca::apssh_transport ${_apssh_all})
    _apssh_tests(profile ithaca::apssh_profile ithaca::apssh_control ithaca::apssh_transport ${_apssh_all})
    _apssh_tests(device ithaca::apssh_device ithaca::apssh_profile ithaca::apssh_control ${_apssh_all})
    # Chat bez site: ramce proti zlatym vektorum, uloziste v docasnych slozkach, dva automaty relace proti sobe.
    _apssh_tests(chat ithaca::apssh_chat ithaca::apssh_device ithaca::apssh_profile ithaca::apssh_control ${_apssh_all})
    # Webove rozhrani `apssh gui` bez relay: server HTTP na 127.0.0.1, ochrana pozadavku, sluzba.
    _apssh_tests(local_ui ithaca::apssh_local_ui ithaca::apssh_device ithaca::net ${_apssh_all})

    # SSH nad proudem v pameti (jen s ITHACA_LIB_WITH_APSSH_SSH): klient i server v jednom procesu,
    # heslo overuje testovaci overovac.
    if(ITHACA_LIB_WITH_APSSH_SSH)
        _apssh_tests(ssh ithaca::apssh_ssh ithaca::osauth ithaca::process ${_apssh_all})
        file(GLOB _ssh_sources "${CMAKE_CURRENT_SOURCE_DIR}/ssh/test_*.cpp")
        foreach(_source IN LISTS _ssh_sources)
            get_filename_component(_stem "${_source}" NAME_WE)
            string(REGEX REPLACE "^test_" "" _short "${_stem}")
            set_tests_properties(test_apssh_ssh_${_short} PROPERTIES TIMEOUT 120)
        endforeach()
        # Test mezi serveru mluvi s cilem primo pres libssh a vnitrni most (src/apssh/ssh/bridge.h).
        target_link_libraries(test_apssh_ssh_server_limits PRIVATE ithaca::3p_libssh ithaca::net)
        # Prekladany priklad ze stranky docs/api/apssh_ssh.md.
        ithaca_add_test(test_apssh_ssh_example "${CMAKE_CURRENT_SOURCE_DIR}/ssh/example_apssh_ssh.cpp" ithaca::apssh_ssh ithaca::osauth)
        set_tests_properties(test_apssh_ssh_example PROPERTIES TIMEOUT 120)
    endif()

    # --- sitove testy: klient proti testovacimu serveru TLS + WebSocket na 127.0.0.1 --------------
    # Program testu spousti tests/apssh/transport/run_with_test_server.py: nastartuje server (jen
    # standardni knihovna Pythonu) a porty preda v promennych APSSH_TEST_PORT_*. Bez Pythonu se
    # program spusti primo a SELZE na chybejicich promennych - sitove testy se nikdy nepreskakuji.
    ithaca_find_python(ITHACA_LIB_PYTHON)
    function(_apssh_network_test short)
        set(_name test_apssh_network_${short})
        ithaca_internal_add_executable(${_name} "${CMAKE_CURRENT_SOURCE_DIR}/network/test_${short}.cpp")
        ithaca_target_defaults(${_name})
        target_link_libraries(${_name} PRIVATE ithaca::test_main ${ARGN})
        target_compile_definitions(${_name} PRIVATE APSSH_TEST_FIXTURE_DIR="${_apssh_fixtures}")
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
    _apssh_network_test(websocket_link ithaca::apssh_connection ithaca::apssh_transport ithaca::net ithaca::crypto)
    _apssh_network_test(connections ithaca::apssh_connection ithaca::apssh_control ithaca::apssh_transport ithaca::net ${_apssh_all})

    # Prekladane priklady ze stranek docs/api/apssh_*.md.
    ithaca_add_test(test_apssh_codec_example "${CMAKE_CURRENT_SOURCE_DIR}/codec/example_apssh_codec.cpp" ithaca::apssh_codec)
    ithaca_add_test(test_apssh_events_example "${CMAKE_CURRENT_SOURCE_DIR}/events/example_apssh_events.cpp" ithaca::apssh_events)
    ithaca_add_test(test_apssh_secure_example "${CMAKE_CURRENT_SOURCE_DIR}/secure/example_apssh_secure.cpp" ${_apssh_all})
    ithaca_add_test(test_apssh_identity_example "${CMAKE_CURRENT_SOURCE_DIR}/identity/example_apssh_identity.cpp" ${_apssh_all})
    ithaca_add_test(test_apssh_control_example "${CMAKE_CURRENT_SOURCE_DIR}/control/example_apssh_control.cpp" ithaca::apssh_control ${_apssh_all})

    # Ploche C API proti sdilene knihovne apssh (jen symboly z apssh_c.h); header_check.c overuje,
    # ze hlavicku prelozi cisty C. Na Windows test najde apssh.dll pres PATH.
    ithaca_add_test(test_apssh_c_api "${CMAKE_CURRENT_SOURCE_DIR}/c_api/test_apssh_c.cpp" ithaca::apssh_shared)
    target_sources(test_apssh_c_api PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/c_api/header_check.c")
    set_tests_properties(test_apssh_c_api PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:ithaca_apssh_shared>")

    # Katalog udalosti v knihovne (event_id.h, event_catalog_table.inc) musi odpovidat log-events.json.
    ithaca_find_python(ITHACA_LIB_PYTHON)
    if(ITHACA_LIB_PYTHON)
        add_test(NAME test_apssh_events_catalog_generated
            COMMAND "${ITHACA_LIB_PYTHON}" "${ITHACA_LIB_SOURCE_DIR}/tools/apssh/generate_event_catalog.py" --check)
        set_tests_properties(test_apssh_events_catalog_generated PROPERTIES TIMEOUT 60)
        # Zlate vektory chatu (chat-frames.json) musi odpovidat generatoru (jen standardni knihovna Pythonu).
        add_test(NAME test_apssh_chat_fixture_generated
            COMMAND "${ITHACA_LIB_PYTHON}" "${ITHACA_LIB_SOURCE_DIR}/tools/apssh/generate_chat_fixture.py" --check)
        set_tests_properties(test_apssh_chat_fixture_generated PROPERTIES TIMEOUT 60)
    else()
        message(WARNING "ithaca-lib: python3 nenalezen, test_apssh_events_catalog_generated se nespusti.")
    endif()
endif()

# --- Python balicek apssh (python/apssh) nad sdilenou knihovnou apssh -------------------------
# Testy bezi pres spoustec python/tests/run_with_python.py: potrebuji balicek cffi
# (python3 -m pip install -r python/apssh/requirements.txt). Kdyz chybi, test se preskoci
# (kod 77) a vypise, co doinstalovat; uz pri konfiguraci na to upozorni zprava nize.
# Knihovnu testy dostanou cestou v APSSH_LIBRARY, hlavicku v APSSH_HEADER.
ithaca_find_python(ITHACA_LIB_PYTHON)
if(NOT ITHACA_LIB_WITH_APSSH)
    # bez apssh neexistuje sdilena knihovna (cil ithaca_apssh_shared) - neni co zkouset
elseif(ITHACA_LIB_PYTHON)
    set(_python_tests "${ITHACA_LIB_SOURCE_DIR}/python/tests")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env ITHACA_PYTHON_REQUIRES=cffi
                "${ITHACA_LIB_PYTHON}" "${_python_tests}/run_with_python.py" -c "pass"
        RESULT_VARIABLE _apssh_python_probe OUTPUT_QUIET ERROR_QUIET)
    if(NOT _apssh_python_probe EQUAL 0)
        message(WARNING "ithaca-lib: Python nema balicek cffi - test test_apssh_python se PRESKOCI. "
                        "Doinstaluj: python3 -m pip install -r python/apssh/requirements.txt")
    endif()
    add_test(NAME test_apssh_python
        COMMAND "${ITHACA_LIB_PYTHON}" "${_python_tests}/run_with_python.py" -m unittest discover -v
                -s "${_python_tests}/apssh_api" -t "${_python_tests}/apssh_api" -p "test_*.py")
    set_tests_properties(test_apssh_python PROPERTIES
        SKIP_RETURN_CODE 77
        TIMEOUT 300
        ENVIRONMENT "ITHACA_PYTHON_REQUIRES=cffi;ITHACA_PYTHON_INSTALL=python3 -m pip install -r python/apssh/requirements.txt;APSSH_LIBRARY=$<TARGET_FILE:ithaca_apssh_shared>;APSSH_HEADER=${ITHACA_LIB_SOURCE_DIR}/include/ithaca/apssh/apssh_c.h;ITHACA_LIB_ROOT=${ITHACA_LIB_SOURCE_DIR};APSSH_PROGRAM=$<TARGET_FILE:apssh>")
else()
    message(WARNING "ithaca-lib: python3 nenalezen, test Python balicku apssh (test_apssh_python) se nespusti.")
endif()
