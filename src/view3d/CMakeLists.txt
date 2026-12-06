# Cil ithaca::view3d_core (INTERFACE, vzdy, jen hlavicky): kamera, stereo, paprsek, vyber a omezeni
# tahu - cista matematika bez grafiky (view3d/math.h, camera.h, stereo.h, picking.h).
add_library(ithaca_view3d_core INTERFACE)
add_library(ithaca::view3d_core ALIAS ithaca_view3d_core)
target_include_directories(ithaca_view3d_core INTERFACE "${ITHACA_LIB_SOURCE_DIR}/include")
target_compile_features(ithaca_view3d_core INTERFACE cxx_std_20)
target_link_libraries(ithaca_view3d_core INTERFACE ithaca::view)

# Cil ithaca::view3d (STATIC, jen s ITHACA_LIB_WITH_VIEW3D, ktera vyzaduje GUI): 3D pohled
# kresleny rendererem do cile mimo obrazovku a ukazany pres view::Ui (view3d/viewport.h).
# Grafiku vidi jen pres render::IRenderer - zadne OpenGL, ImGui ani SDL.
if(NOT ITHACA_LIB_WITH_VIEW3D)
    return()
endif()

add_library(ithaca_view3d STATIC viewport.cpp)
add_library(ithaca::view3d ALIAS ithaca_view3d)
ithaca_target_defaults(ithaca_view3d)
target_compile_features(ithaca_view3d PUBLIC cxx_std_20)
target_link_libraries(ithaca_view3d PUBLIC ithaca::view3d_core ithaca::gui ithaca::render_api ithaca::io ithaca::core)
