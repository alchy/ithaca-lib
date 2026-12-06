# Testy komponenty workflow (cil ithaca::workflow): kazdy test_*.cpp -> ctest test_workflow_<x>.
# Bez okna; soubory jsou v pameti (io::MemVfs) nebo v docasne slozce. Kroky v testech
# (workflow_test_steps.h) jsou spojene jen artefaktem.
# ithaca::testkit kvuli testu shody kroku (testkit/step_conformance.h).
ithaca_add_tests(workflow "${CMAKE_CURRENT_SOURCE_DIR}" ithaca::workflow ithaca::testkit)

# Prekladany priklad ze stranky docs/api/workflow.md.
ithaca_add_test(test_workflow_example "${CMAKE_CURRENT_SOURCE_DIR}/example_workflow.cpp" ithaca::workflow)

# Testy s vlakny (Watcher, sluzba): delsi limit pro zatizeny stroj (opakovani, -j 3, TSan).
set_tests_properties(test_workflow_session test_workflow_artifact_service test_workflow_cli PROPERTIES TIMEOUT 180)

# Ukazka examples/hello-steps jako test: zivy beh obou kroku (sluzba prubezne zapisuje artefakt,
# druhy krok na zmenu reaguje) a pote jeden krok z prikazove radky nad ulozenymi vstupy.
# Projekt lezi ve slozce sestaveni (ne ve zdrojich); opakovany beh navaze na hotovy vystup.
set(_hello_steps_dir "${CMAKE_CURRENT_BINARY_DIR}/hello-steps-project")
add_test(NAME test_workflow_hello_steps_run
    COMMAND hello-steps run "${_hello_steps_dir}" --items 30 --delay-ms 5 --write-ms 40)
add_test(NAME test_workflow_hello_steps_cli
    COMMAND hello-steps step report
            --in "count=${_hello_steps_dir}/count/count.artifact.json"
            --out "report=${_hello_steps_dir}/cli/report.artifact.json")
# Druhy test cte vystup prvniho; nesmeji bezet soucasne (ctest -j, opakovani).
set_tests_properties(test_workflow_hello_steps_run PROPERTIES
    FIXTURES_SETUP hello_steps_project RESOURCE_LOCK hello_steps_project TIMEOUT 120)
set_tests_properties(test_workflow_hello_steps_cli PROPERTIES
    FIXTURES_REQUIRED hello_steps_project RESOURCE_LOCK hello_steps_project TIMEOUT 120)
