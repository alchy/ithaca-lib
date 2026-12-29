# Mapa kódu – ithaca-lib: `process-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_process_tests["process-tests"]
        n_tests_process_example_process_cpp["<b>example_process.cpp</b><br/>FitService<br/>onStart()<br/>onCommand()<br/>step()<br/>waitFor()<br/>exampleProcess()<br/>jobs()<br/>fit()<br/>… +1"]:::c84
        n_tests_process_process_test_util_h["<b>process_test_util.h</b><br/>processId()<br/>_getpid()<br/>TempDir<br/>TempDir()<br/>inlineSpec()<br/>CollectSink<br/>onStdoutLine()<br/>waitUntil()<br/>… +2"]:::c84
        n_tests_process_scripts_oneshot_py["<b>oneshot.py</b><br/>emit()<br/>hello()<br/>exit_on_sigterm()<br/>mode_ok()<br/>mode_error()<br/>mode_crash()<br/>mode_exit_code()<br/>mode_no_result()<br/>… +11"]:::c84
        n_tests_process_scripts_worker_py["<b>worker.py</b><br/>emit()<br/>read_commands()<br/>save_checkpoint()<br/>main()"]:::c84
        n_tests_process_test_executable_path_cpp["<b>test_executable_path.cpp</b><br/>SiblingFile<br/>SiblingFile()<br/>path()<br/>with_nul()<br/>link()<br/>file()"]:::c84
        n_tests_process_test_json_lines_cpp["<b>test_json_lines.cpp</b>"]:::c84
        n_tests_process_test_process_cpp["<b>test_process.cpp</b><br/>elapsedMs()<br/>dir()<br/>big()<br/>Bytes<br/>ScopedForceForkChdir"]:::c84
        n_tests_process_test_process_job_cpp["<b>test_process_job.cpp</b><br/>Outcome<br/>countFiles()<br/>dir()<br/>jobs()"]:::c84
        n_tests_process_test_pty_cpp["<b>test_pty.cpp</b><br/>Screen<br/>shell()<br/>type()<br/>waitFor()<br/>finishes()"]:::c84
        n_tests_process_test_worker_cpp["<b>test_worker.cpp</b><br/>quickOptions()<br/>workerSpec()<br/>dir()"]:::c84
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_hooks["hooks"]
        n_include_ithaca_hooks_jobs_h["jobs.h"]:::c64
    end
    subgraph n_sg_process["process"]
        n_include_ithaca_process_json_lines_h["json_lines.h"]:::c83
        n_include_ithaca_process_process_h["process.h"]:::c83
        n_include_ithaca_process_process_job_h["process_job.h"]:::c83
        n_include_ithaca_process_pty_process_h["pty_process.h"]:::c83
        n_include_ithaca_process_worker_process_h["worker_process.h"]:::c83
    end
    subgraph n_sg_tasks["tasks"]
        n_include_ithaca_tasks_job_manager_h["job_manager.h"]:::c90
        n_include_ithaca_tasks_service_h["service.h"]:::c90
    end
    n_tests_process_example_process_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_process_example_process_cpp --> n_include_ithaca_process_json_lines_h
    n_tests_process_example_process_cpp --> n_include_ithaca_process_process_job_h
    n_tests_process_example_process_cpp --> n_include_ithaca_process_worker_process_h
    n_tests_process_example_process_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_process_example_process_cpp --> n_include_ithaca_tasks_service_h
    n_tests_process_example_process_cpp --> n_tests_process_process_test_util_h
    n_tests_process_process_test_util_h --> n_include_ithaca_process_json_lines_h
    n_tests_process_process_test_util_h --> n_include_ithaca_process_process_h
    n_tests_process_process_test_util_h --> n_include_ithaca_process_worker_process_h
    n_tests_process_test_executable_path_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_executable_path_cpp --> n_include_ithaca_process_process_h
    n_tests_process_test_json_lines_cpp --> n_include_ithaca_process_json_lines_h
    n_tests_process_test_process_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_process_cpp --> n_include_ithaca_process_json_lines_h
    n_tests_process_test_process_cpp --> n_include_ithaca_process_process_h
    n_tests_process_test_process_cpp --> n_tests_process_process_test_util_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_hooks_jobs_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_process_json_lines_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_process_process_job_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_tasks_job_manager_h
    n_tests_process_test_process_job_cpp --> n_tests_process_process_test_util_h
    n_tests_process_test_pty_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_pty_cpp --> n_include_ithaca_process_pty_process_h
    n_tests_process_test_worker_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_worker_cpp --> n_include_ithaca_process_json_lines_h
    n_tests_process_test_worker_cpp --> n_include_ithaca_process_worker_process_h
    n_tests_process_test_worker_cpp --> n_tests_process_process_test_util_h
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
| `tests/process/example_process.cpp` | Prekladany priklad ze stranky docs/api/process.md: jednorazova uloha v Pythonu a sluzba nad trvalym procesem. | process, tasks, hooks | – | `FitService`, `onStart()`, `onCommand()`, `step()`, `waitFor()`, `exampleProcess()`, `jobs()`, `fit()`, `dir()` |
| `tests/process/process_test_util.h` | Pomucky testu process: docasna slozka, cesta k Pythonu a testovacim skriptum, sberac radku a udalosti. | process | – | `processId()`, `_getpid()`, `TempDir`, `TempDir()`, `inlineSpec()`, `CollectSink`, `onStdoutLine()`, `waitUntil()`, `readTextFile()`, `file()` |
| `tests/process/scripts/oneshot.py` | Jednorazova uloha mluvici protokolem ithaca-job-events/1: prubeh, chyba, pad, zaseknuti, zruseni, navazani. | – | – | `emit()`, `hello()`, `exit_on_sigterm()`, `mode_ok()`, `mode_error()`, `mode_crash()`, `mode_exit_code()`, `mode_no_result()`, `mode_hang()`, `mode_no_hello()`, `mode_mismatch()`, `mode_slow()`, `mode_tree()`, `mode_orphan_pipe()`, `mode_env()`, `mode_hold()`, `mode_chunks()`, `mode_resume()`, `main()` |
| `tests/process/scripts/worker.py` | Trvaly worker protokolu ithaca-job-events/1: potvrzuje prikazy, vydava stavy, umi se zaseknout, spadnout a navazat. | – | – | `emit()`, `read_commands()`, `save_checkpoint()`, `main()` |
| `tests/process/test_executable_path.cpp` | Test currentExecutablePath a resolveSiblingExecutable: cesta od OS, chybne jmeno, chybejici soubor, odkaz, pravo spusteni. | process, core | – | `SiblingFile`, `SiblingFile()`, `path()`, `with_nul()`, `link()`, `file()` |
| `tests/process/test_json_lines.cpp` | Test kodeku JSON Lines: rozbor vsech udalosti protokolu, radky mimo protokol, prikazy pro worker. | process | – | – |
| `tests/process/test_process.cpp` | Test podprocesu se skutecnym skriptem v Pythonu: radky, stdin, kody, pad, limit casu, zruseni stromu, soubeh. | process, core | – | `elapsedMs()`, `dir()`, `big()`, `Bytes`, `ScopedForceForkChdir` |
| `tests/process/test_process_job.cpp` | Test jednorazove ulohy nad podprocesem: prubeh, chyba, pad, zaseknuti, zruseni, strop vlaken pro Python, navazani. | process, tasks, core, hooks | – | `Outcome`, `countFiles()`, `dir()`, `jobs()` |
| `tests/process/test_pty.cpp` | Test PtyProcess se skutecnym shellem: vstup a vystup, velikost a jeji zmena, navratovy kod, ukonceni. | process, core | – | `Screen`, `shell()`, `type()`, `waitFor()`, `finishes()` |
| `tests/process/test_worker.cpp` | Test trvaleho pracovniho procesu: potvrzovani prikazu, applied, sync, request, ping, pad, zaseknuti, navazani. | process, core | – | `quickOptions()`, `workerSpec()`, `dir()` |
