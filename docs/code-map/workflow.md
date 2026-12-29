# Mapa kódu – ithaca-lib: `workflow`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_workflow["workflow"]
        n_include_ithaca_workflow_artifact_service_h["<b>artifact_service.h</b><br/>ArtifactService<br/>artifactError()<br/>makeArtifact()<br/>offerArtifact()<br/>finishArtifact()<br/>withTick()<br/>makeFn()<br/>outputIsFinal()<br/>… +1"]:::c105
        n_include_ithaca_workflow_cli_h["<b>cli.h</b><br/>runStepCli()<br/>pumpUntil()"]:::c105
        n_include_ithaca_workflow_registry_h["<b>registry.h</b><br/>Registrar<br/>addStep()<br/>Link<br/>StepNode<br/>StepRegistry<br/>install()<br/>check()<br/>steps()<br/>… +8"]:::c105
        n_include_ithaca_workflow_session_h["<b>session.h</b><br/>SessionSpec<br/>Session<br/>configure()<br/>paths()<br/>pump()<br/>status()<br/>setRunning()<br/>setFailed()<br/>… +9"]:::c105
        n_include_ithaca_workflow_state_h["<b>state.h</b><br/>CachedHeader<br/>StepStatus<br/>inputKey()<br/>StepFlags<br/>readHeaders()"]:::c105
        n_include_ithaca_workflow_step_h["<b>step.h</b><br/>StepInfo<br/>Slot<br/>StepState<br/>stepStateName()<br/>StepPaths<br/>StepContext<br/>IWorkflowStep<br/>info()<br/>… +7"]:::c105
        n_src_workflow_cli_cpp["<b>cli.cpp</b><br/>printUsage()<br/>slotText()<br/>listSteps()<br/>Parsed<br/>splitAssignment()<br/>pumpUntil()<br/>watcher()<br/>context()<br/>… +1"]:::c105
        n_src_workflow_registry_cpp["<b>registry.cpp</b><br/>siblingLess()<br/>findSlot()<br/>linkText()<br/>typeText()<br/>StepRegistry::install()<br/>StepRegistry::addStep()<br/>StepRegistry::find()<br/>StepRegistry::check()<br/>… +8"]:::c105
        n_src_workflow_session_cpp["<b>session.cpp</b><br/>findSlot()<br/>Session::find()<br/>Session::configure()<br/>okStatus()<br/>Session::paths()<br/>Session::applyChange()<br/>Session::recompute()<br/>Session::pump()<br/>… +10"]:::c105
        n_src_workflow_state_cpp["<b>state.cpp</b><br/>inputKey()<br/>artifact::makeInputRef()<br/>readHeaders()<br/>defaultState()"]:::c105
    end
    subgraph n_sg_artifact["artifact"]
        n_include_ithaca_artifact_artifact_h["artifact.h"]:::c26
        n_include_ithaca_artifact_throttled_writer_h["throttled_writer.h"]:::c26
        n_include_ithaca_artifact_watcher_h["watcher.h"]:::c26
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_steps_count_step_cpp["count_step.cpp"]:::c57
        n_examples_hello_steps_main_cpp["main.cpp"]:::c57
        n_examples_hello_steps_report_step_cpp["report_step.cpp"]:::c57
        n_examples_hello_steps_steps_h["steps.h"]:::c57
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c69
        n_include_ithaca_io_vfs_h["vfs.h"]:::c69
    end
    subgraph n_sg_tasks["tasks"]
        n_include_ithaca_tasks_job_manager_h["job_manager.h"]:::c90
        n_include_ithaca_tasks_service_h["service.h"]:::c90
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_step_conformance_h["step_conformance.h"]:::c92
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_geometry_h["geometry.h"]:::c99
        n_include_ithaca_view_ui_h["ui.h"]:::c99
    end
    subgraph n_sg_workflow_tests["workflow-tests"]
        n_tests_workflow_example_workflow_cpp["example_workflow.cpp"]:::c106
        n_tests_workflow_test_artifact_service_cpp["test_artifact_service.cpp"]:::c106
        n_tests_workflow_test_cli_cpp["test_cli.cpp"]:::c106
        n_tests_workflow_test_conformance_cpp["test_conformance.cpp"]:::c106
        n_tests_workflow_test_registry_cpp["test_registry.cpp"]:::c106
        n_tests_workflow_test_session_cpp["test_session.cpp"]:::c106
        n_tests_workflow_test_state_cpp["test_state.cpp"]:::c106
        n_tests_workflow_workflow_test_steps_h["workflow_test_steps.h"]:::c106
    end
    n_examples_hello_steps_count_step_cpp --> n_include_ithaca_workflow_artifact_service_h
    n_examples_hello_steps_count_step_cpp --> n_include_ithaca_workflow_step_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_workflow_cli_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_workflow_registry_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_workflow_session_h
    n_examples_hello_steps_report_step_cpp --> n_include_ithaca_workflow_state_h
    n_examples_hello_steps_report_step_cpp --> n_include_ithaca_workflow_step_h
    n_examples_hello_steps_steps_h --> n_include_ithaca_workflow_registry_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_workflow_registry_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_workflow_state_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_workflow_step_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_artifact_artifact_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_artifact_throttled_writer_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_tasks_service_h
    n_include_ithaca_workflow_cli_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_workflow_cli_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_workflow_cli_h --> n_include_ithaca_workflow_registry_h
    n_include_ithaca_workflow_registry_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_registry_h --> n_include_ithaca_workflow_step_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_artifact_watcher_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_workflow_registry_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_workflow_state_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_workflow_step_h
    n_include_ithaca_workflow_state_h --> n_include_ithaca_artifact_artifact_h
    n_include_ithaca_workflow_state_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_state_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_workflow_state_h --> n_include_ithaca_workflow_step_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_artifact_artifact_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_artifact_watcher_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_view_geometry_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_view_ui_h
    n_src_workflow_cli_cpp --> n_include_ithaca_artifact_watcher_h
    n_src_workflow_cli_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_workflow_cli_cpp --> n_include_ithaca_workflow_cli_h
    n_src_workflow_cli_cpp --> n_include_ithaca_workflow_state_h
    n_src_workflow_cli_cpp --> n_include_ithaca_workflow_step_h
    n_src_workflow_registry_cpp --> n_include_ithaca_workflow_registry_h
    n_src_workflow_session_cpp --> n_include_ithaca_workflow_session_h
    n_src_workflow_state_cpp --> n_include_ithaca_workflow_state_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_workflow_cli_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_workflow_registry_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_workflow_session_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_workflow_state_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_workflow_step_h
    n_tests_workflow_test_artifact_service_cpp --> n_include_ithaca_workflow_artifact_service_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_workflow_cli_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_workflow_registry_h
    n_tests_workflow_test_conformance_cpp --> n_include_ithaca_workflow_registry_h
    n_tests_workflow_test_registry_cpp --> n_include_ithaca_workflow_registry_h
    n_tests_workflow_test_session_cpp --> n_include_ithaca_workflow_registry_h
    n_tests_workflow_test_session_cpp --> n_include_ithaca_workflow_session_h
    n_tests_workflow_test_state_cpp --> n_include_ithaca_workflow_state_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_workflow_registry_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_workflow_state_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_workflow_step_h
    classDef c0 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c1 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c2 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c3 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c4 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c5 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c6 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c7 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c8 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c9 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c10 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c11 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c12 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c13 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c14 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c15 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c16 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c17 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c18 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c19 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c20 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c21 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c22 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c23 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c24 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c25 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c26 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c27 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c28 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c29 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c30 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c31 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c32 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c33 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c34 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c35 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c36 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c37 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c38 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c39 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c40 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c41 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c42 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c43 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c44 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c45 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c46 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c47 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c48 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c49 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c50 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c51 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c52 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c53 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c54 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c55 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c56 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c57 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c58 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c59 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c60 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c61 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c62 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c63 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c64 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c65 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c66 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c67 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c68 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c69 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c70 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c71 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c72 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c73 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c74 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c75 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c76 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c77 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c78 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c79 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c80 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c81 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c82 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c83 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c84 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c85 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c86 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c87 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c88 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c89 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c90 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c91 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c92 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c93 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c94 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c95 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef c96 fill:#dbeafe,stroke:#2563eb,stroke-width:1px,color:#111827;
    classDef c97 fill:#dcfce7,stroke:#16a34a,stroke-width:1px,color:#111827;
    classDef c98 fill:#fef3c7,stroke:#d97706,stroke-width:1px,color:#111827;
    classDef c99 fill:#fce7f3,stroke:#db2777,stroke-width:1px,color:#111827;
    classDef c100 fill:#ede9fe,stroke:#7c3aed,stroke-width:1px,color:#111827;
    classDef c101 fill:#cffafe,stroke:#0891b2,stroke-width:1px,color:#111827;
    classDef c102 fill:#ffe4e6,stroke:#e11d48,stroke-width:1px,color:#111827;
    classDef c103 fill:#ecfccb,stroke:#65a30d,stroke-width:1px,color:#111827;
    classDef c104 fill:#ffedd5,stroke:#ea580c,stroke-width:1px,color:#111827;
    classDef c105 fill:#e0e7ff,stroke:#4f46e5,stroke-width:1px,color:#111827;
    classDef c106 fill:#f1f5f9,stroke:#475569,stroke-width:1px,color:#111827;
    classDef c107 fill:#fae8ff,stroke:#c026d3,stroke-width:1px,color:#111827;
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/workflow/artifact_service.h` | Sluzba, ktera sama prubezne zapisuje svuj vystupni artefakt: tasks::Service + artifact::ThrottledWriter s casovacem. | core, io, artifact, tasks | any | `ArtifactService`, `artifactError()`, `makeArtifact()`, `offerArtifact()`, `finishArtifact()`, `withTick()`, `makeFn()`, `outputIsFinal()`, `note()` |
| `include/ithaca/workflow/cli.h` | Hotovy vstupni bod prikazove radky: spusti jeden krok workflow nad ulozenymi vstupy, vypise kroky a stav. | io, tasks | worker | `runStepCli()`, `pumpUntil()` |
| `include/ithaca/workflow/registry.h` | Registr kroku workflow: prihlaseni modulu, strom kroku (podzalozky) a explicitni propojeni vystup -> vstup. | core | any | `Registrar`, `addStep()`, `Link`, `StepNode`, `StepRegistry`, `install()`, `check()`, `steps()`, `children()`, `has()`, `inputsOf()`, `outputsOf()`, `create()`, `checkLinks()`, `Entry`, `find()` |
| `include/ithaca/workflow/session.h` | Relace workflow: kroky projektu, jejich soubory podle propojeni, stav kazdeho kroku z hlavicek a sledovani zmen. | core, io, artifact, tasks | gui | `SessionSpec`, `Session`, `configure()`, `paths()`, `pump()`, `status()`, `setRunning()`, `setFailed()`, `refreshNow()`, `open()`, `close()`, `step()`, `isOpen()`, `Entry`, `find()`, `applyChange()`, `recompute()` |
| `include/ithaca/workflow/state.h` | Vypocet stavu kroku (fresh / stale / missing, zalozka) jen z hlavicek artefaktu. | core, io, artifact | any | `CachedHeader`, `StepStatus`, `inputKey()`, `StepFlags`, `readHeaders()` |
| `include/ithaca/workflow/step.h` | Kontrakt modulu kroku workflow: identita, vstupni a vystupni artefakty, zivot kroku, stranka, beh bez okna. | core, io, artifact, tasks, view | any | `StepInfo`, `Slot`, `StepState`, `stepStateName()`, `StepPaths`, `StepContext`, `IWorkflowStep`, `info()`, `inputs()`, `outputs()`, `open()`, `close()`, `bake()`, `draw()`, `runHeadless()` |
| `src/workflow/cli.cpp` | Implementace prikazove radky kroku: rozbor argumentu, vypis kroku a stavu, beh kroku bez okna. | io, artifact | worker | `printUsage()`, `slotText()`, `listSteps()`, `Parsed`, `splitAssignment()`, `pumpUntil()`, `watcher()`, `context()`, `runStepCli()` |
| `src/workflow/registry.cpp` | Implementace registru kroku: prihlaseni, strom podzalozek, kontrola propojeni vystup -> vstup. | – | any | `siblingLess()`, `findSlot()`, `linkText()`, `typeText()`, `StepRegistry::install()`, `StepRegistry::addStep()`, `StepRegistry::find()`, `StepRegistry::check()`, `makeError()`, `StepRegistry::children()`, `StepRegistry::steps()`, `StepRegistry::inputsOf()`, `StepRegistry::outputsOf()`, `StepRegistry::create()`, `StepRegistry::checkLinks()`, `okStatus()` |
| `src/workflow/session.cpp` | Implementace relace workflow: soubory kroku podle propojeni, pamet hlavicek, stavy, otevirani kroku. | – | gui | `findSlot()`, `Session::find()`, `Session::configure()`, `okStatus()`, `Session::paths()`, `Session::applyChange()`, `Session::recompute()`, `Session::pump()`, `recompute()`, `Session::refreshNow()`, `pump()`, `Session::status()`, `Session::setRunning()`, `Session::setFailed()`, `Session::open()`, `Session::close()`, `Session::step()`, `Session::isOpen()` |
| `src/workflow/state.cpp` | Implementace vypoctu stavu kroku z hlavicek artefaktu a cteni hlavicek z disku. | – | any | `inputKey()`, `artifact::makeInputRef()`, `readHeaders()`, `defaultState()` |
