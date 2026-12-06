# Testy komponenty view3d (3D pohled nad rendererem). Stavi se jen s ITHACA_LIB_WITH_VIEW3D.
#   test_view3d_input       bez okna (vstrikovana mys, vyber a tah se pocitaji na CPU) - bezi i bez displeje;
#   test_view3d_render      skryte okno s OpenGL: pixely jednoho oka a split-screen; bez displeje kod 77;
#   test_view3d_hello_app   ukazka examples/hello-3d se skrytym oknem.
# Zadny test neotvira viditelne okno a zadny nezapisuje do skutecne slozky konfigurace.
if(NOT ITHACA_LIB_WITH_VIEW3D)
    return()
endif()

ithaca_add_test(test_view3d_input "${CMAKE_CURRENT_SOURCE_DIR}/test_input.cpp" ithaca::view3d ithaca::testkit)

add_executable(test_view3d_render test_render.cpp)
ithaca_target_defaults(test_view3d_render)
target_link_libraries(test_view3d_render PRIVATE ithaca::3p_doctest ithaca::view3d ithaca::testkit)
add_test(NAME test_view3d_render COMMAND test_view3d_render)
set_tests_properties(test_view3d_render PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)

# Ukazka jako test: skryte okno, 40 snimku a snimek okna do slozky sestaveni (kod 2 = okno nejde
# otevrit -> preskoceno). Snimek pro cloveka: ITHACA_SCREENSHOT=logs/hello-3d.png (viz main.cpp).
add_test(NAME test_view3d_hello_app
    COMMAND hello-3d --hidden --frames 40 --screenshot "${CMAKE_CURRENT_BINARY_DIR}/hello-3d-test.png")
set_tests_properties(test_view3d_hello_app PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 2)
