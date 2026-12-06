# Cil ithaca::workflow (STATIC): kontrakt modulu kroku, registr kroku (strom, explicitni propojeni),
# stav kroku z hlavicek artefaktu, relace se sledovanim zmen, sluzba zapisujici artefakt a vstupni
# bod prikazove radky. docs/architecture.md, kap. 9.2-9.3; docs/api/workflow.md.
# Zavisi na view jen kvuli podpisu IWorkflowStep::draw (stranka kroku kresli pres view::Ui) -
# okno, ImGui ani SDL nepotrebuje, takze krok jde prelozit a testovat bez GUI.
add_library(ithaca_workflow STATIC
    cli.cpp
    registry.cpp
    session.cpp
    state.cpp)
add_library(ithaca::workflow ALIAS ithaca_workflow)

ithaca_target_defaults(ithaca_workflow)
target_compile_features(ithaca_workflow PUBLIC cxx_std_20)

target_link_libraries(ithaca_workflow PUBLIC
    ithaca::artifact ithaca::tasks ithaca::view ithaca::hooks ithaca::io ithaca::core)
