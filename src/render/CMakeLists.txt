# Cil ithaca::render_api (INTERFACE, vzdy): rozhrani rendereru bez grafiky + renderer v pameti
# (render/renderer.h, render/memory_renderer.h). Stavi se i s vypnutym GUI - pouziva ho testkit.
add_library(ithaca_render_api INTERFACE)
add_library(ithaca::render_api ALIAS ithaca_render_api)
target_include_directories(ithaca_render_api INTERFACE "${ITHACA_LIB_SOURCE_DIR}/include")
target_compile_features(ithaca_render_api INTERFACE cxx_std_20)
target_link_libraries(ithaca_render_api INTERFACE ithaca::core ithaca::io)

# Cil ithaca::render (STATIC, jen s GUI): implementace nad OpenGL 3.3 core.
# macOS: systemove hlavicky a framework OpenGL. Jinde: zavadec glad z 3rd-party (NEOVERENO).
if(ITHACA_LIB_WITH_GUI)
    add_library(ithaca_render STATIC gl_renderer.cpp gl_scene.cpp mesh_expand.cpp)
    add_library(ithaca::render ALIAS ithaca_render)
    ithaca_target_defaults(ithaca_render)
    target_compile_features(ithaca_render PUBLIC cxx_std_20)
    set_target_properties(ithaca_render PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(ithaca_render PUBLIC ithaca::render_api ithaca::core ithaca::io)
    if(APPLE)
        target_link_libraries(ithaca_render PRIVATE "-framework OpenGL")
    else()
        target_link_libraries(ithaca_render PRIVATE ithaca::3p_glad)
    endif()
endif()
