# Mapa kódu – ithaca-lib: `workflow-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_workflow_tests["workflow-tests"]
        n_tests_workflow_example_workflow_cpp["<b>example_workflow.cpp</b><br/>DoubleStep<br/>open()<br/>compute()<br/>install_double()<br/>writeSource()<br/>exampleWorkflow()<br/>jobs()<br/>session()"]:::c106
        n_tests_workflow_test_artifact_service_cpp["<b>test_artifact_service.cpp</b><br/>CountService<br/>step()<br/>makeArtifact()<br/>options()<br/>valueOnDisk()<br/>jobs()<br/>watcher()"]:::c106
        n_tests_workflow_test_cli_cpp["<b>test_cli.cpp</b><br/>Run<br/>run()<br/>makeRegistry()<br/>jobs()"]:::c106
        n_tests_workflow_test_conformance_cpp["<b>test_conformance.cpp</b><br/>SloppyStep<br/>runHeadless()<br/>open()"]:::c106
        n_tests_workflow_test_registry_cpp["<b>test_registry.cpp</b><br/>FakeStep"]:::c106
        n_tests_workflow_test_session_cpp["<b>test_session.cpp</b><br/>Fixture<br/>session()"]:::c106
        n_tests_workflow_test_state_cpp["<b>test_state.cpp</b><br/>header()<br/>put()<br/>paths()<br/>jobs()<br/>watcher()<br/>context()"]:::c106
        n_tests_workflow_workflow_test_steps_h["<b>workflow_test_steps.h</b><br/>writeNumbers()<br/>NumbersStep<br/>open()<br/>runHeadless()<br/>SumStep<br/>inputs()<br/>takeInputChanges()<br/>compute()<br/>… +4"]:::c106
    end
    subgraph n_sg_artifact["artifact"]
        n_include_ithaca_artifact_artifact_h["artifact.h"]:::c26
        n_include_ithaca_artifact_watcher_h["watcher.h"]:::c26
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_json_file_h["json_file.h"]:::c69
        n_include_ithaca_io_mem_vfs_h["mem_vfs.h"]:::c69
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c69
        n_include_ithaca_io_vfs_h["vfs.h"]:::c69
    end
    subgraph n_sg_tasks["tasks"]
        n_include_ithaca_tasks_job_manager_h["job_manager.h"]:::c90
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_step_conformance_h["step_conformance.h"]:::c92
    end
    subgraph n_sg_workflow["workflow"]
        n_include_ithaca_workflow_artifact_service_h["artifact_service.h"]:::c105
        n_include_ithaca_workflow_cli_h["cli.h"]:::c105
        n_include_ithaca_workflow_registry_h["registry.h"]:::c105
        n_include_ithaca_workflow_session_h["session.h"]:::c105
        n_include_ithaca_workflow_state_h["state.h"]:::c105
        n_include_ithaca_workflow_step_h["step.h"]:::c105
    end
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_workflow_cli_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_workflow_registry_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_workflow_session_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_workflow_state_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_workflow_step_h
    n_tests_workflow_test_artifact_service_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_test_artifact_service_cpp --> n_include_ithaca_artifact_watcher_h
    n_tests_workflow_test_artifact_service_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_test_artifact_service_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_workflow_test_artifact_service_cpp --> n_include_ithaca_workflow_artifact_service_h
    n_tests_workflow_test_artifact_service_cpp --> n_tests_workflow_workflow_test_steps_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_workflow_cli_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_workflow_registry_h
    n_tests_workflow_test_cli_cpp --> n_tests_workflow_workflow_test_steps_h
    n_tests_workflow_test_conformance_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_test_conformance_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_test_conformance_cpp --> n_include_ithaca_testkit_step_conformance_h
    n_tests_workflow_test_conformance_cpp --> n_include_ithaca_workflow_registry_h
    n_tests_workflow_test_conformance_cpp --> n_tests_workflow_workflow_test_steps_h
    n_tests_workflow_test_registry_cpp --> n_include_ithaca_core_result_h
    n_tests_workflow_test_registry_cpp --> n_include_ithaca_workflow_registry_h
    n_tests_workflow_test_registry_cpp --> n_tests_workflow_workflow_test_steps_h
    n_tests_workflow_test_session_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_test_session_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_test_session_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_workflow_test_session_cpp --> n_include_ithaca_workflow_registry_h
    n_tests_workflow_test_session_cpp --> n_include_ithaca_workflow_session_h
    n_tests_workflow_test_session_cpp --> n_tests_workflow_workflow_test_steps_h
    n_tests_workflow_test_state_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_test_state_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_test_state_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_workflow_test_state_cpp --> n_include_ithaca_workflow_state_h
    n_tests_workflow_test_state_cpp --> n_tests_workflow_workflow_test_steps_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_core_result_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_io_json_file_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_io_vfs_h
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
| `tests/workflow/example_workflow.cpp` | Prekladany priklad ze stranky docs/api/workflow.md: modul kroku, registr, propojeni, relace a prikazova radka. | workflow, artifact, io, tasks | – | `DoubleStep`, `open()`, `compute()`, `install_double()`, `writeSource()`, `exampleWorkflow()`, `jobs()`, `session()` |
| `tests/workflow/test_artifact_service.cpp` | Test sluzby zapisujici artefakt: casovac misto rucniho tick(), omezena cetnost zapisu, final na konci, ctenar za behu. | workflow, artifact, io, tasks | – | `CountService`, `step()`, `makeArtifact()`, `options()`, `valueOnDisk()`, `jobs()`, `watcher()` |
| `tests/workflow/test_cli.cpp` | Test prikazove radky kroku: vypis kroku, stav z hlavicek, beh kroku nad ulozenymi vstupy, chyby pouziti. | workflow, artifact, io, tasks | – | `Run`, `run()`, `makeRegistry()`, `jobs()` |
| `tests/workflow/test_conformance.cpp` | Test testu shody kroku: vyhovujici kroky projdou, krok porusujici kontrakt modulu je odhalen. | workflow, testkit, artifact, io | – | `SloppyStep`, `runHeadless()`, `open()` |
| `tests/workflow/test_registry.cpp` | Test registru kroku: prihlaseni, strom podzalozek, kontrola explicitniho propojeni vystup -> vstup. | workflow, core | – | `FakeStep` |
| `tests/workflow/test_session.cpp` | Test relace workflow: dva kroky spojene artefaktem - zmena vstupu, zastaraly naslednik, prepocet, cerstvy. | workflow, artifact, io, tasks | – | `Fixture`, `session()` |
| `tests/workflow/test_state.cpp` | Test vypoctu stavu kroku z hlavicek artefaktu: Blocked, Ready, Draft, Done, Stale, vice zdroju na roli. | workflow, artifact, io, tasks | – | `header()`, `put()`, `paths()`, `jobs()`, `watcher()`, `context()` |
| `tests/workflow/workflow_test_steps.h` | Dva male kroky workflow pro testy: "numbers" vyda cisla, "sum" je secte; spojene jen artefaktem. | workflow, artifact, io, core | – | `writeNumbers()`, `NumbersStep`, `open()`, `runHeadless()`, `SumStep`, `inputs()`, `takeInputChanges()`, `compute()`, `SumDetailStep`, `install_numbers()`, `install_sum()`, `waitUntil()` |
