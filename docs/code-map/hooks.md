# Mapa kódu – ithaca-lib: `hooks`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_hooks["hooks"]
        n_include_ithaca_hooks_command_h["<b>command.h</b><br/>ICommandQueue<br/>post()"]:::c64
        n_include_ithaca_hooks_jobs_h["<b>jobs.h</b><br/>JobState<br/>jobStateName()<br/>jobFinished()<br/>JobInfo<br/>LockInfo<br/>lockFromJobs()"]:::c64
        n_include_ithaca_hooks_params_h["<b>params.h</b><br/>ParamKind<br/>ParamInfo<br/>IParamSet<br/>count()<br/>info()<br/>indexOf()<br/>get()<br/>set()<br/>… +2"]:::c64
        n_include_ithaca_hooks_progress_h["<b>progress.h</b><br/>ProgressValue<br/>Progress<br/>progressFraction()<br/>copyProgressText()<br/>setProgressPhase()<br/>setProgressMessage()<br/>setProgressValue()<br/>progressValue()"]:::c64
        n_include_ithaca_hooks_service_h["<b>service.h</b><br/>ServicePhase<br/>servicePhaseName()<br/>ServiceStatus<br/>IServiceControl<br/>start()<br/>pause()<br/>resume()<br/>stop()<br/>… +1"]:::c64
        n_include_ithaca_hooks_state_h["<b>state.h</b><br/>ISnapshotSource<br/>snapshot()<br/>IStateStream<br/>latest()<br/>version()"]:::c64
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_gui_main_cpp["main.cpp"]:::c57
        n_examples_hello_steps_main_cpp["main.cpp"]:::c57
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_gui_test_app_h["gui_test_app.h"]:::c61
        n_tests_gui_test_status_texts_cpp["test_status_texts.cpp"]:::c61
    end
    subgraph n_sg_hooks_tests["hooks-tests"]
        n_tests_hooks_example_hooks_cpp["example_hooks.cpp"]:::c65
        n_tests_hooks_test_jobs_cpp["test_jobs.cpp"]:::c65
        n_tests_hooks_test_params_cpp["test_params.cpp"]:::c65
        n_tests_hooks_test_service_state_cpp["test_service_state.cpp"]:::c65
    end
    subgraph n_sg_process_tests["process-tests"]
        n_tests_process_example_process_cpp["example_process.cpp"]:::c84
        n_tests_process_test_process_job_cpp["test_process_job.cpp"]:::c84
    end
    subgraph n_sg_tasks["tasks"]
        n_include_ithaca_tasks_job_manager_h["job_manager.h"]:::c90
        n_include_ithaca_tasks_service_h["service.h"]:::c90
    end
    subgraph n_sg_tasks_tests["tasks-tests"]
        n_tests_tasks_example_tasks_cpp["example_tasks.cpp"]:::c91
        n_tests_tasks_test_job_manager_cpp["test_job_manager.cpp"]:::c91
        n_tests_tasks_test_locks_cpp["test_locks.cpp"]:::c91
        n_tests_tasks_test_service_cpp["test_service.cpp"]:::c91
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_fake_hooks_h["fake_hooks.h"]:::c92
        n_include_ithaca_testkit_recording_ui_h["recording_ui.h"]:::c92
    end
    subgraph n_sg_testkit_tests["testkit-tests"]
        n_tests_testkit_example_testkit_cpp["example_testkit.cpp"]:::c93
        n_tests_testkit_test_recording_ui_cpp["test_recording_ui.cpp"]:::c93
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_ui_h["ui.h"]:::c99
    end
    subgraph n_sg_view_tests["view-tests"]
        n_tests_view_example_view_cpp["example_view.cpp"]:::c100
        n_tests_view_sample_page_h["sample_page.h"]:::c100
        n_tests_view_test_sample_page_cpp["test_sample_page.cpp"]:::c100
    end
    n_examples_hello_gui_main_cpp --> n_include_ithaca_hooks_jobs_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_hooks_params_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_hooks_state_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_hooks_jobs_h
    n_include_ithaca_hooks_jobs_h --> n_include_ithaca_hooks_progress_h
    n_include_ithaca_hooks_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_tasks_job_manager_h --> n_include_ithaca_hooks_jobs_h
    n_include_ithaca_tasks_job_manager_h --> n_include_ithaca_hooks_progress_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_hooks_command_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_hooks_jobs_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_hooks_service_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_hooks_state_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_hooks_command_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_hooks_jobs_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_hooks_params_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_hooks_service_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_hooks_state_h
    n_include_ithaca_testkit_recording_ui_h --> n_include_ithaca_hooks_jobs_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_hooks_jobs_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_hooks_params_h
    n_include_ithaca_view_ui_h --> n_include_ithaca_hooks_service_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_hooks_jobs_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_hooks_example_hooks_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_hooks_example_hooks_cpp --> n_include_ithaca_hooks_params_h
    n_tests_hooks_example_hooks_cpp --> n_include_ithaca_hooks_state_h
    n_tests_hooks_test_jobs_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_hooks_test_jobs_cpp --> n_include_ithaca_hooks_progress_h
    n_tests_hooks_test_params_cpp --> n_include_ithaca_hooks_params_h
    n_tests_hooks_test_service_state_cpp --> n_include_ithaca_hooks_command_h
    n_tests_hooks_test_service_state_cpp --> n_include_ithaca_hooks_service_h
    n_tests_hooks_test_service_state_cpp --> n_include_ithaca_hooks_state_h
    n_tests_process_example_process_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_tasks_example_tasks_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_tasks_test_job_manager_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_tasks_test_locks_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_tasks_test_service_cpp --> n_include_ithaca_hooks_service_h
    n_tests_testkit_example_testkit_cpp --> n_include_ithaca_hooks_command_h
    n_tests_testkit_test_recording_ui_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_view_example_view_cpp --> n_include_ithaca_hooks_params_h
    n_tests_view_sample_page_h --> n_include_ithaca_hooks_jobs_h
    n_tests_view_sample_page_h --> n_include_ithaca_hooks_params_h
    n_tests_view_sample_page_h --> n_include_ithaca_hooks_state_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_view_test_sample_page_cpp --> n_include_ithaca_hooks_params_h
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
| `include/ithaca/hooks/command.h` | Typovane prikazy z GUI dovnitr sluzby za behu (ICommandQueue) - okamzita cesta. | – | gui | `ICommandQueue`, `post()` |
| `include/ithaca/hooks/jobs.h` | Data o ulohach na pozadi, ktera vidi GUI: JobInfo (seznam uloh) a LockInfo (zamek ovladacu). | – | gui | `JobState`, `jobStateName()`, `jobFinished()`, `JobInfo`, `LockInfo`, `lockFromJobs()` |
| `include/ithaca/hooks/params.h` | Parametry podle staleho id (IParamSet): popis, cteni, okamzity zapis, vychozi hodnota, vypinac skupiny. | – | gui | `ParamKind`, `ParamInfo`, `IParamSet`, `count()`, `info()`, `indexOf()`, `get()`, `set()`, `defaultOf()`, `resetToDefaults()` |
| `include/ithaca/hooks/progress.h` | Prubeh dlouhe operace (Progress) s pevnymi buffery: kopie bez alokace kazdy snimek. | – | any | `ProgressValue`, `Progress`, `progressFraction()`, `copyProgressText()`, `setProgressPhase()`, `setProgressMessage()`, `setProgressValue()`, `progressValue()` |
| `include/ithaca/hooks/service.h` | Rozhrani sluzby z pohledu GUI: start, pauza, pokracovani, stop a stav (IServiceControl). | core | gui | `ServicePhase`, `servicePhaseName()`, `ServiceStatus`, `IServiceControl`, `start()`, `pause()`, `resume()`, `stop()`, `status()` |
| `include/ithaca/hooks/state.h` | Cteni stavu enginu a sluzeb z GUI: snimek na pozadani a proud nemennych snimku s verzi. | – | gui | `ISnapshotSource`, `snapshot()`, `IStateStream`, `latest()`, `version()` |
