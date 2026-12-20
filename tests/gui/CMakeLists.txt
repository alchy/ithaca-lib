# Testy komponenty gui (cil ithaca::gui). Stavi se jen s GUI.
#   test_gui_images, test_gui_dialogs_theme, test_gui_headless, test_gui_widgets, test_gui_input_map, test_gui_table, test_gui_status_texts, test_gui_last_box, test_gui_example
#       bez okna (FakeRenderer, beh bez okna nad skutecnymi widgety) - bezi i bez displeje;
#   test_gui_window      skryte okno s OpenGL; bez displeje se preskoci (kod 77);
#   test_gui_hello_app   ukazka examples/hello-gui se skrytym oknem a ulohou na pozadi.
# Zadny test neotvira viditelne okno a zadny nezapisuje do skutecne slozky konfigurace.
if(NOT ITHACA_LIB_WITH_GUI)
    return()
endif()

# Ukazkova stranka (tests/view/sample_page.h) a vnitrni hlavicky gui (dialog_results.h).
set(_gui_test_includes "${ITHACA_LIB_SOURCE_DIR}/tests/view" "${ITHACA_LIB_SOURCE_DIR}/src/gui")

foreach(_name images dialogs_theme headless widgets input_map table status_texts last_box)
    ithaca_add_test(test_gui_${_name} "${CMAKE_CURRENT_SOURCE_DIR}/test_${_name}.cpp" ithaca::gui ithaca::testkit)
    target_include_directories(test_gui_${_name} PRIVATE ${_gui_test_includes})
endforeach()
# Test prevodu modifikatoru a palet motivu vola ImGui primo (vnitrni hlavicky input_map.h,
# theme_internal.h): jen cesty hlavicek, knihovna ImGui uz je v ithaca::gui (druhe pridani by dalo
# varovani linkeru o zdvojene knihovne).
foreach(_imgui_test test_gui_input_map test_gui_dialogs_theme test_gui_headless)
    target_include_directories(${_imgui_test} PRIVATE $<TARGET_PROPERTY:ithaca::3p_imgui,INTERFACE_INCLUDE_DIRECTORIES>)
endforeach()

# Prekladany priklad ze stranky docs/api/gui.md.
ithaca_add_test(test_gui_example "${CMAKE_CURRENT_SOURCE_DIR}/example_gui.cpp" ithaca::gui ithaca::testkit)
target_include_directories(test_gui_example PRIVATE ${_gui_test_includes})

# Test se skrytym oknem ma vlastni main() (zkouska prostredi -> kod 77 = preskoceno).
add_executable(test_gui_window test_window.cpp)
ithaca_target_defaults(test_gui_window)
target_include_directories(test_gui_window PRIVATE ${_gui_test_includes})
target_link_libraries(test_gui_window PRIVATE ithaca::3p_doctest ithaca::gui ithaca::testkit)
add_test(NAME test_gui_window COMMAND test_gui_window)
set_tests_properties(test_gui_window PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)

# Ukazka hello-gui jako test: skryte okno, od 20. snimku bezi uloha na pozadi; program skonci,
# jakmile okno videlo 3 kroky ulohy (nezavisi na rychlosti stroje; strop 200 000 snimku je pojistka).
# Program vrati chybu, kdyz nektery snimek trval dele nez 250 ms (okno cekalo na ulohu), kdyz uloha
# nepokrocila nebo kdyz se obrazek odevzdavany z pracovniho vlakna nezmenil. Kod 2 = okno nejde
# otevrit (stroj bez displeje) -> preskoceno.
# Samostatne ukazky hello-gui a hello-3d se v CTestu spousteji bez obsluhy s --hidden / --frames /
# --screenshot; zapneme jim vychozi allow_test_capture_hooks pouze pri stavbe testu knihovny, zatimco
# samotne unit testy test_gui_* maji AppSpec::allow_test_capture_hooks ve vychozim stavu false (H-11).
if(ITHACA_GUI_ENABLE_TEST_CAPTURE)
    foreach(_example_target hello-gui hello-3d)
        if(TARGET ${_example_target})
            target_compile_definitions(${_example_target} PRIVATE ITHACA_GUI_DEFAULT_ALLOW_TEST_CAPTURE=1)
        endif()
    endforeach()
endif()

add_test(NAME test_gui_hello_app
    COMMAND hello-gui --hidden --frames 200000 --autostart 20 --until-steps 3 --max-frame-ms 250)
set_tests_properties(test_gui_hello_app PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 2)

# Ploche C11 ABI proti sdilene knihovne ithaca_gui (jen symboly z gui_c.h); header_check.c overuje,
# ze hlavicku prelozi cisty C11 prekladac. Na Windows test najde ithaca_gui.dll pres PATH.
ithaca_add_test(test_gui_c_api "${CMAKE_CURRENT_SOURCE_DIR}/c_api/test_gui_c.cpp" ithaca::gui_shared)
target_sources(test_gui_c_api PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/c_api/header_check.c")
set_tests_properties(test_gui_c_api PROPERTIES
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:ithaca_gui_shared>")

# --- Python balicek ithaca.gui (python/ithaca/gui) nad sdilenou knihovnou libithaca_gui -------
ithaca_find_python(ITHACA_LIB_PYTHON)
if(ITHACA_LIB_PYTHON)
    set(_gui_python_tests "${ITHACA_LIB_SOURCE_DIR}/python/tests")
    add_test(NAME test_gui_python
        COMMAND "${ITHACA_LIB_PYTHON}" "${_gui_python_tests}/run_with_python.py" -m unittest discover -v
                -s "${_gui_python_tests}" -t "${_gui_python_tests}" -p "test_gui.py")
    set_tests_properties(test_gui_python PROPERTIES
        SKIP_RETURN_CODE 77
        TIMEOUT 180
        ENVIRONMENT "ITHACA_PYTHON_REQUIRES=cffi;ITHACA_PYTHON_INSTALL=python3 -m pip install -r python/ithaca/gui/requirements.txt;ITHACA_GUI_LIBRARY=$<TARGET_FILE:ithaca_gui_shared>;ITHACA_GUI_HEADER=${ITHACA_LIB_SOURCE_DIR}/include/ithaca/gui/gui_c.h;ITHACA_LIB_ROOT=${ITHACA_LIB_SOURCE_DIR}")
else()
    message(WARNING "ithaca-lib: python3 nenalezen, test Python balicku gui (test_gui_python) se nespusti.")
endif()
