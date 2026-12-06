# Testy komponenty workflow (cil ithaca::workflow): kazdy test_*.cpp -> ctest test_workflow_<x>.
# Bez okna; soubory jsou v pameti (io::MemVfs) nebo v docasne slozce. Kroky v testech
# (workflow_test_steps.h) jsou spojene jen artefaktem.
ithaca_add_tests(workflow "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::workflow)

# Prekladany priklad ze stranky docs/api/workflow.md.
ithaca_add_test(test_workflow_example "${CMAKE_CURRENT_SOURCE_DIR}/example_workflow.cpp" ithaca::workflow)

# Testy s vlakny (Watcher, sluzba): delsi limit pro zatizeny stroj (opakovani, -j 3, TSan).
set_tests_properties(test_workflow_session test_workflow_artifact_service test_workflow_cli PROPERTIES TIMEOUT 180)
