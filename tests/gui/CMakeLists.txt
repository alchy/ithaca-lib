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
# Test prevodu modifikatoru vola ImGui primo (vnitrni hlavicka input_map.h): jen cesty hlavicek,
# knihovna ImGui uz je v ithaca::gui (druhe pridani by dalo varovani linkeru o zdvojene knihovne).
target_include_directories(test_gui_input_map PRIVATE $<TARGET_PROPERTY:ithaca::3p_imgui,INTERFACE_INCLUDE_DIRECTORIES>)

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
add_test(NAME test_gui_hello_app
    COMMAND hello-gui --hidden --frames 200000 --autostart 20 --until-steps 3 --max-frame-ms 250)
set_tests_properties(test_gui_hello_app PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 2)
