# Mapa kódu – ithaca-lib: `tasks`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_tasks["tasks"]
        n_include_ithaca_tasks_job_manager_h["<b>job_manager.h</b><br/>JobContext<br/>JobContext()<br/>setTotal()<br/>setDone()<br/>step()<br/>setPhase()<br/>setMessage()<br/>setValue()<br/>… +28"]:::c90
        n_include_ithaca_tasks_mailbox_h["<b>mailbox.h</b><br/>Mailbox<br/>post()<br/>take()<br/>waitFor()<br/>pending()<br/>lastPosted()"]:::c90
        n_include_ithaca_tasks_published_h["<b>published.h</b><br/>Published<br/>publish()<br/>latest()"]:::c90
        n_include_ithaca_tasks_service_h["<b>service.h</b><br/>StepResult<br/>ServiceOptions<br/>ServiceCore<br/>start()<br/>pause()<br/>resume()<br/>stop()<br/>status()<br/>… +14"]:::c90
        n_include_ithaca_tasks_thread_rules_h["<b>thread_rules.h</b><br/>threadLimitFrom()<br/>defaultThreadLimit()<br/>markGuiThread()<br/>clearGuiThread()<br/>isGuiThread()"]:::c90
        n_src_tasks_job_manager_cpp["<b>job_manager.cpp</b><br/>Record<br/>isActive()<br/>JobManager<br/>infoLocked()<br/>lockHolderLocked()<br/>runningOfKindLocked()<br/>takeThreadsLocked()<br/>cancelQueuedLocked()<br/>… +38"]:::c90
        n_src_tasks_service_cpp["<b>service.cpp</b><br/>ServiceCore<br/>wake()<br/>jobs_()<br/>ServiceCore::start()<br/>lock()<br/>okStatus()<br/>ServiceCore::pause()<br/>ServiceCore::resume()<br/>… +7"]:::c90
        n_src_tasks_thread_rules_cpp["<b>thread_rules.cpp</b><br/>threadLimitFrom()<br/>util::workerBudgetFrom()<br/>defaultThreadLimit()<br/>util::workerBudget()<br/>isGuiThread()"]:::c90
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_gui_main_cpp["main.cpp"]:::c57
        n_examples_hello_steps_count_step_cpp["count_step.cpp"]:::c57
        n_examples_hello_steps_main_cpp["main.cpp"]:::c57
    end
    subgraph n_sg_hooks["hooks"]
        n_include_ithaca_hooks_command_h["command.h"]:::c64
        n_include_ithaca_hooks_jobs_h["jobs.h"]:::c64
        n_include_ithaca_hooks_progress_h["progress.h"]:::c64
        n_include_ithaca_hooks_service_h["service.h"]:::c64
        n_include_ithaca_hooks_state_h["state.h"]:::c64
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c71
    end
    subgraph n_sg_process["process"]
        n_include_ithaca_process_process_job_h["process_job.h"]:::c83
        n_src_process_process_common_cpp["process_common.cpp"]:::c83
    end
    subgraph n_sg_process_tests["process-tests"]
        n_tests_process_example_process_cpp["example_process.cpp"]:::c84
        n_tests_process_test_process_job_cpp["test_process_job.cpp"]:::c84
    end
    subgraph n_sg_tasks_tests["tasks-tests"]
        n_tests_tasks_example_tasks_cpp["example_tasks.cpp"]:::c91
        n_tests_tasks_tasks_test_util_h["tasks_test_util.h"]:::c91
        n_tests_tasks_test_job_manager_cpp["test_job_manager.cpp"]:::c91
        n_tests_tasks_test_locks_cpp["test_locks.cpp"]:::c91
        n_tests_tasks_test_service_cpp["test_service.cpp"]:::c91
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_step_conformance_h["step_conformance.h"]:::c92
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_parallel_h["parallel.h"]:::c97
    end
    subgraph n_sg_workflow["workflow"]
        n_include_ithaca_workflow_artifact_service_h["artifact_service.h"]:::c105
        n_include_ithaca_workflow_cli_h["cli.h"]:::c105
        n_include_ithaca_workflow_session_h["session.h"]:::c105
        n_include_ithaca_workflow_step_h["step.h"]:::c105
    end
    subgraph n_sg_workflow_tests["workflow-tests"]
        n_tests_workflow_example_workflow_cpp["example_workflow.cpp"]:::c106
        n_tests_workflow_test_artifact_service_cpp["test_artifact_service.cpp"]:::c106
        n_tests_workflow_test_cli_cpp["test_cli.cpp"]:::c106
        n_tests_workflow_test_session_cpp["test_session.cpp"]:::c106
        n_tests_workflow_test_state_cpp["test_state.cpp"]:::c106
    end
    n_examples_hello_gui_main_cpp --> n_include_ithaca_tasks_job_manager_h
    n_examples_hello_steps_count_step_cpp --> n_include_ithaca_tasks_service_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_process_process_job_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_tasks_job_manager_h --> n_include_ithaca_core_result_h
    n_include_ithaca_tasks_job_manager_h --> n_include_ithaca_hooks_jobs_h
    n_include_ithaca_tasks_job_manager_h --> n_include_ithaca_hooks_progress_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_hooks_command_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_hooks_jobs_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_hooks_service_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_hooks_state_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_tasks_mailbox_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_tasks_published_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_tasks_service_h
    n_include_ithaca_workflow_cli_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_tasks_job_manager_h
    n_src_process_process_common_cpp --> n_include_ithaca_tasks_thread_rules_h
    n_src_tasks_job_manager_cpp --> n_include_ithaca_log_log_h
    n_src_tasks_job_manager_cpp --> n_include_ithaca_tasks_job_manager_h
    n_src_tasks_job_manager_cpp --> n_include_ithaca_tasks_thread_rules_h
    n_src_tasks_service_cpp --> n_include_ithaca_tasks_service_h
    n_src_tasks_service_cpp --> n_include_ithaca_tasks_thread_rules_h
    n_src_tasks_thread_rules_cpp --> n_include_ithaca_tasks_thread_rules_h
    n_src_tasks_thread_rules_cpp --> n_include_ithaca_util_parallel_h
    n_tests_process_example_process_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_process_example_process_cpp --> n_include_ithaca_tasks_service_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_tasks_example_tasks_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_tasks_example_tasks_cpp --> n_include_ithaca_tasks_service_h
    n_tests_tasks_tasks_test_util_h --> n_include_ithaca_tasks_job_manager_h
    n_tests_tasks_test_job_manager_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_tasks_test_job_manager_cpp --> n_include_ithaca_tasks_thread_rules_h
    n_tests_tasks_test_locks_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_tasks_test_service_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_tasks_test_service_cpp --> n_include_ithaca_tasks_mailbox_h
    n_tests_tasks_test_service_cpp --> n_include_ithaca_tasks_published_h
    n_tests_tasks_test_service_cpp --> n_include_ithaca_tasks_service_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_workflow_test_artifact_service_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_workflow_test_session_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_workflow_test_state_cpp --> n_include_ithaca_tasks_job_manager_h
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
| `include/ithaca/tasks/job_manager.h` | Spravce uloh na pozadi: soubeh se stropem vlaken, fronta, priority, zamky dat, doruceni vysledku v pump(). | core, hooks | any | `JobContext`, `JobContext()`, `setTotal()`, `setDone()`, `step()`, `setPhase()`, `setMessage()`, `setValue()`, `setLogPath()`, `progress()`, `logPath()`, `requestCancel()`, `setCancelHook()`, `idleBegin()`, `idleEnd()`, `JobResult`, `cancelledResult()`, `failedResult()`, `JobSpec`, `JobManager`, `JobManager()`, `setMaxParallel()`, `maxParallel()`, `setKindLimit()`, `setAbandonTimeoutMs()`, `cancel()`, `cancelAll()`, `dismiss()`, `list()`, `lockOf()`, `pump()`, `idle()`, `requestShutdown()`, `waitShutdown()`, `usedThreads()`, `peakThreads()` |
| `include/ithaca/tasks/mailbox.h` | Postovni schranka: prikazy z libovolneho vlakna DOVNITR sluzby, kazdy s poradovym cislem. | – | any | `Mailbox`, `post()`, `take()`, `waitFor()`, `pending()`, `lastPosted()` |
| `include/ithaca/tasks/published.h` | Publikovany stav: sluzba vymeni ukazatel na nemenny snimek, ctenar si ho jen zkopiruje. | – | any | `Published`, `publish()`, `latest()` |
| `include/ithaca/tasks/service.h` | Sluzba: dlouho zijici objekt s vlastni smyckou, prikazy dovnitr za behu a nemennymi snimky stavu ven. | core, hooks | any | `StepResult`, `ServiceOptions`, `ServiceCore`, `start()`, `pause()`, `resume()`, `stop()`, `status()`, `stopAndWait()`, `jobId()`, `onStart()`, `step()`, `setError()`, `wake()`, `notePublished()`, `drainCommands()`, `run()`, `sleepUntilWake()`, `Service`, `post()`, `onCommand()`, `publish()` |
| `include/ithaca/tasks/thread_rules.h` | Pravidla vlaken: strop pracovnich vlaken projektu (polovina jader) a oznaceni GUI vlakna. | – | any | `threadLimitFrom()`, `defaultThreadLimit()`, `markGuiThread()`, `clearGuiThread()`, `isGuiThread()` |
| `src/tasks/job_manager.cpp` | Implementace spravce uloh: fronta, rozpocet vlaken, zamky dat, vlakna uloh, doruceni vysledku. | log | any | `Record`, `isActive()`, `JobManager`, `infoLocked()`, `lockHolderLocked()`, `runningOfKindLocked()`, `takeThreadsLocked()`, `cancelQueuedLocked()`, `scheduleLocked()`, `runJobThread()`, `JobContext`, `JobManager::Core::scheduleLocked()`, `JobManager::Core::runJobThread()`, `JobContext::setTotal()`, `lock()`, `JobContext::setDone()`, `JobContext::step()`, `JobContext::setPhase()`, `JobContext::setMessage()`, `JobContext::setValue()`, `JobContext::setLogPath()`, `JobContext::progress()`, `JobContext::logPath()`, `JobContext::requestCancel()`, `JobContext::setCancelHook()`, `JobContext::idleBegin()`, `JobContext::idleEnd()`, `cancelledResult()`, `failedResult()`, `JobManager::setMaxParallel()`, `JobManager::maxParallel()`, `JobManager::setKindLimit()`, `JobManager::setAbandonTimeoutMs()`, `JobManager::submit()`, `JobManager::cancel()`, `JobManager::cancelAll()`, `JobManager::dismiss()`, `JobManager::list()`, `JobManager::lockOf()`, `JobManager::pump()`, `Delivery`, `JobManager::idle()`, `JobManager::requestShutdown()`, `JobManager::waitShutdown()`, `JobManager::usedThreads()`, `JobManager::peakThreads()` |
| `src/tasks/service.cpp` | Smycka a zivotni cyklus sluzby: start, pauza, pokracovani, stop, tik, stav. | – | any | `ServiceCore`, `wake()`, `jobs_()`, `ServiceCore::start()`, `lock()`, `okStatus()`, `ServiceCore::pause()`, `ServiceCore::resume()`, `ServiceCore::stop()`, `ServiceCore::status()`, `ServiceCore::stopAndWait()`, `ServiceCore::jobId()`, `ServiceCore::notePublished()`, `ServiceCore::sleepUntilWake()`, `ServiceCore::run()` |
| `src/tasks/thread_rules.cpp` | Strop pracovnich vlaken (polovina jader, ITHACA_JOBS) a oznaceni GUI vlakna. | util | any | `threadLimitFrom()`, `util::workerBudgetFrom()`, `defaultThreadLimit()`, `util::workerBudget()`, `isGuiThread()` |
