# Ukazka hello-3d: 3D pohled (view3d::Viewport) se siti, kotvami a split-screen stereem. Program
# vznikne v build/examples/hello-3d/. Zdroj nevklada ImGui, SDL ani OpenGL.
if(NOT ITHACA_LIB_WITH_VIEW3D)
    return()
endif()

add_executable(hello-3d main.cpp)
ithaca_target_defaults(hello-3d)
target_link_libraries(hello-3d PRIVATE ithaca::view3d)

# Ukazka je zaroven test (skryte okno): viz tests/view3d/CMakeLists.txt.
