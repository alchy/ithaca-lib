# Ukazka hello-gui: ukazkova stranka (tests/view/sample_page.h) ve skutecnem okne, uloha na pozadi
# pres tasks::JobManager a obrazek menici se z pracovniho vlakna. Program vznikne v
# build/examples/hello-gui/. Zdroj nevklada ImGui, SDL ani OpenGL - jen ithaca::gui a ithaca::view.
if(NOT ITHACA_LIB_WITH_GUI)
    return()
endif()

# Jako aplikace: ithaca_add_executable s volbou GUI (bez varovani linkeru o zdvojenych knihovnach).
ithaca_add_executable(hello-gui GUI SOURCES main.cpp DEPS ithaca::tasks ithaca::core)
target_include_directories(hello-gui PRIVATE "${ITHACA_LIB_SOURCE_DIR}/tests/view")

# Ukazka je zaroven test (okno zustava zive pri bezici uloze): viz tests/gui/CMakeLists.txt.
