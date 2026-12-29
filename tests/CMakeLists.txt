# Testy knihovny (doctest + CTest). Jeden soubor test_*.cpp = jeden program = jeden test.
# Spusteni: ctest --test-dir build --output-on-failure   (nebo ./ithaca-lib-run.sh test)

# --- core ------------------------------------------------------------------------------------
ithaca_add_tests(core "${CMAKE_CURRENT_SOURCE_DIR}/core" ithaca::core)
# Test overi i to, ze CMake precetl verzi z hlavicky spravne.
target_compile_definitions(test_core_version PRIVATE ITHACA_TEST_CMAKE_PROJECT_VERSION="${PROJECT_VERSION}")
# core/c_buffer.h musi jit prelozit cistym C.
target_sources(test_core_c_buffer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/core/c_buffer_check.c")
# Prekladany priklad ze stranky docs/api/core.md.
ithaca_add_test(test_core_example "${CMAKE_CURRENT_SOURCE_DIR}/core/example_core.cpp" ithaca::core)

# --- log, util (soucast cile ithaca::core; vlastni CMakeLists.txt ve slozce testu) -----------------
add_subdirectory(log)
add_subdirectory(util)

# --- io a artifact (cile ithaca::io, ithaca::artifact) ---------------------------------------
add_subdirectory(io)
add_subdirectory(artifact)
# --- kontrakty GUI (hlavickove cile, bez okna): hooks, view, testkit ---------------------------
add_subdirectory(hooks)
add_subdirectory(view)
add_subdirectory(testkit)

# --- zvuk a MIDI: porty, falesne adaptery, adaptery, priklady z dokumentace ------------------
add_subdirectory(audio)
add_subdirectory(midi)

# --- smoke testy cizich knihoven -------------------------------------------------------------
add_subdirectory(third_party)

# --- ulohy, sluzby, podprocesy a kroky workflow (cile ithaca::tasks, process, workflow) ------
add_subdirectory(tasks)
add_subdirectory(process)
add_subdirectory(workflow)

# --- render a gui: rozhrani rendereru, OpenGL, okno, widgety nad ImGui (cile ithaca::render, gui) ---
add_subdirectory(render)
add_subdirectory(gui)

# --- 3D: matematika (vzdy) a 3D pohled nad rendererem (jen s ITHACA_LIB_WITH_VIEW3D) -------------
add_subdirectory(view3d_core)
add_subdirectory(view3d)

# --- net: sokety TCP (jen s ITHACA_LIB_WITH_AP) ---------------------------------------------
add_subdirectory(net)

# --- crypto: obalka nad mbedTLS a port identity zarizeni (jen s ITHACA_LIB_WITH_AP) -----------
add_subdirectory(crypto)
# --- crypto_platform: uloziste klicu a tajemstvi OS (doplnek S19 body 17-18) ------------------
add_subdirectory(crypto_platform)


# --- ap: jadro protokolu bez I/O (kodek, udalosti logu, bezpecny kanal, identita, rizeni), transport a spojeni nad siti (jen s ITHACA_LIB_WITH_AP) ---
add_subdirectory(ap)

# --- cb11: modularni neuro-symbolicke jadro a ploche C11 API (jen s ITHACA_LIB_WITH_CB11) ---
add_subdirectory(cb11)

# --- pomocne funkce CMake pro aplikace (registr, spustitelny program, kontrola verze) ----------
add_subdirectory(cmake)

# --- test_layers: hlavicky souboru a pravidla vrstev (orchestrator/codemap.py) ------------------------
# Python z lokalniho .venv, kdyz existuje; jinak systemovy python3.
if(WIN32)
    set(_venv_python "${ITHACA_LIB_SOURCE_DIR}/.venv/Scripts/python.exe")
else()
    set(_venv_python "${ITHACA_LIB_SOURCE_DIR}/.venv/bin/python")
endif()
if(EXISTS "${_venv_python}")
    set(_lint_python "${_venv_python}")
else()
    ithaca_find_python(ITHACA_LIB_PYTHON)
    set(_lint_python "${ITHACA_LIB_PYTHON}")
endif()
if(_lint_python)
    add_test(NAME test_layers
        COMMAND "${_lint_python}" "${ITHACA_LIB_SOURCE_DIR}/orchestrator/codemap.py"
                --root "${ITHACA_LIB_SOURCE_DIR}" --lint --layers "${ITHACA_LIB_SOURCE_DIR}/docs/layers.json")
    set_tests_properties(test_layers PROPERTIES TIMEOUT 120)
    # Testy samotneho nastroje (poradi nezavisle na systemu, kontrola bez ohledu na konce radku).
    add_test(NAME test_codemap
        COMMAND "${_lint_python}" "${ITHACA_LIB_SOURCE_DIR}/orchestrator/tests/test_codemap.py")
    set_tests_properties(test_codemap PROPERTIES TIMEOUT 120)
    # Rozsah iteratoru ze dvou volani tehoz pristupu (begin a end dvou docasnych hodnot).
    add_test(NAME test_lint_temporaries
        COMMAND "${_lint_python}" "${ITHACA_LIB_SOURCE_DIR}/tools/lint_temporaries.py"
                --root "${ITHACA_LIB_SOURCE_DIR}" src include tests)
    set_tests_properties(test_lint_temporaries PROPERTIES TIMEOUT 120)
    add_test(NAME test_lint_temporaries_tool
        COMMAND "${_lint_python}" "${ITHACA_LIB_SOURCE_DIR}/tools/tests/test_lint_temporaries.py")
    set_tests_properties(test_lint_temporaries_tool PROPERTIES TIMEOUT 120)
    # Test sdileneho nacitace CFFI (python/ithaca/_cffi_loader.py) - bez cffi a bez sdilene knihovny.
    add_test(NAME test_python_cffi_loader
        COMMAND "${_lint_python}" -m unittest discover -v
                -s "${ITHACA_LIB_SOURCE_DIR}/python/tests" -p "test_cffi_loader.py")
    set_tests_properties(test_python_cffi_loader PROPERTIES TIMEOUT 60)
    # Priklady kodu v docs/api a docs/ap: ```cpp / ```c preklad -fsyntax-only, ```python syntaxe.
    # Jen prekladace s -fsyntax-only (Clang, GCC); MSVC ho nema.
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU" AND CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        add_test(NAME test_doc_examples
            COMMAND "${_lint_python}" "${ITHACA_LIB_SOURCE_DIR}/tools/doc_examples.py"
                    --root "${ITHACA_LIB_SOURCE_DIR}" --cxx "${CMAKE_CXX_COMPILER}" --cc "${CMAKE_C_COMPILER}"
                    docs/api docs/ap)
        set_tests_properties(test_doc_examples PROPERTIES TIMEOUT 600)
        add_test(NAME test_doc_examples_tool
            COMMAND "${_lint_python}" "${ITHACA_LIB_SOURCE_DIR}/tools/tests/test_doc_examples.py")
        set_tests_properties(test_doc_examples_tool PROPERTIES TIMEOUT 120)
    endif()
else()
    message(WARNING "ithaca-lib: python3 nenalezen, test_layers (lint hlavicek a vrstev) se nespusti.")
endif()
