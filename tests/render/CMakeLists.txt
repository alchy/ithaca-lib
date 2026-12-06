# Testy komponent render_api a render.
# Priklad ze stranky docs/api/render.md bezi vzdy (jen rozhrani a renderer v pameti, bez okna).
ithaca_add_test(test_render_example "${CMAKE_CURRENT_SOURCE_DIR}/example_render.cpp" ithaca::render_api)

if(ITHACA_LIB_WITH_GUI)
    # Test nad skutecnym OpenGL ma vlastni main(): bez displeje skonci kodem 77 a CTest ho
    # oznaci jako preskoceny (Skipped), ne jako chybu. Kontext vytvari SDL primo v testu.
    add_executable(test_render_gl_renderer test_gl_renderer.cpp)
    ithaca_target_defaults(test_render_gl_renderer)
    target_link_libraries(test_render_gl_renderer PRIVATE ithaca::3p_doctest ithaca::render SDL3::SDL3-static)
    add_test(NAME test_render_gl_renderer COMMAND test_render_gl_renderer)
    set_tests_properties(test_render_gl_renderer PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
endif()
