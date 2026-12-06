# Testy komponenty view3d_core (cista matematika, bez okna): bezi vzdy, i s vypnutym GUI.
ithaca_add_tests(view3d_core "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::view3d_core ithaca::testkit)

# Prekladany priklad ze stranky docs/api/view3d.md.
ithaca_add_test(test_view3d_core_example "${CMAKE_CURRENT_SOURCE_DIR}/example_view3d.cpp" ithaca::view3d_core ithaca::testkit)
