# Cil ithaca::view (INTERFACE, jen hlavicky): kontrakt kresleni a ovladani bez ImGui, SDL a OpenGL
# (geometrie, mrizka, styl, vstup, Canvas, Ui, dialogy, stranka a aplikace).
add_library(ithaca_view INTERFACE)
add_library(ithaca::view ALIAS ithaca_view)
target_include_directories(ithaca_view INTERFACE "${ITHACA_LIB_SOURCE_DIR}/include")
target_compile_features(ithaca_view INTERFACE cxx_std_20)
target_link_libraries(ithaca_view INTERFACE ithaca::hooks)
