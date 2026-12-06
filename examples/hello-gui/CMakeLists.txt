# Ukazka hello-gui: ukazkova stranka (tests/view/sample_page.h) ve skutecnem okne, uloha na pozadi
# pres tasks::JobManager a obrazek menici se z pracovniho vlakna. Program vznikne v
# build/examples/hello-gui/. Zdroj nevklada ImGui, SDL ani OpenGL - jen ithaca::gui a ithaca::view.
if(NOT ITHACA_LIB_WITH_GUI)
    return()
endif()

add_executable(hello-gui main.cpp)
ithaca_target_defaults(hello-gui)
target_include_directories(hello-gui PRIVATE "${ITHACA_LIB_SOURCE_DIR}/tests/view")
target_link_libraries(hello-gui PRIVATE ithaca::gui ithaca::tasks)

# Ukazka je zaroven test (okno zustava zive pri bezici uloze): viz tests/gui/CMakeLists.txt.
