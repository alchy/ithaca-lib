# Cil ithaca::testkit (INTERFACE, jen hlavicky): zapisujici Ui a platno, falesne zdroje hooku a
# golden testy. Funguje i s vypnutym GUI (nevklada SDL, ImGui ani OpenGL).
add_library(ithaca_testkit INTERFACE)
add_library(ithaca::testkit ALIAS ithaca_testkit)
target_include_directories(ithaca_testkit INTERFACE "${ITHACA_LIB_SOURCE_DIR}/include")
target_compile_features(ithaca_testkit INTERFACE cxx_std_20)
# ithaca::render_api (rozhrani rendereru + renderer v pameti) kvuli testkit::FakeRenderer; stavi se vzdy.
target_link_libraries(ithaca_testkit INTERFACE ithaca::view ithaca::hooks ithaca::core ithaca::render_api)
