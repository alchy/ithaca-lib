# Mapa kódu – ithaca-lib: `process`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_process["process"]
        n_include_ithaca_process_json_lines_h["<b>json_lines.h</b><br/>JobEventType<br/>jobEventTypeName()<br/>JobEvent<br/>parseEventLine()<br/>makeSetCommand()<br/>makeSyncCommand()<br/>makeRequestCommand()<br/>makeSimpleCommand()<br/>… +1"]:::c83
        n_include_ithaca_process_process_h["<b>process.h</b><br/>ProcessSpec<br/>ProcessExit<br/>ILineSink<br/>onStdoutLine()<br/>onStderrLine()<br/>IByteSink<br/>onStdoutBytes()<br/>onStderrBytes()<br/>… +18"]:::c83
        n_include_ithaca_process_process_job_h["<b>process_job.h</b><br/>ProcessJobOptions<br/>errorCodeFromProtocol()"]:::c83
        n_include_ithaca_process_pty_process_h["<b>pty_process.h</b><br/>PtySize<br/>PtySpec<br/>PtyProcess<br/>start()<br/>pump()<br/>writeSome()<br/>resize()<br/>terminate()<br/>… +1"]:::c83
        n_include_ithaca_process_worker_process_h["<b>worker_process.h</b><br/>WorkerOptions<br/>WorkerProcess<br/>send()<br/>poll()<br/>stop()<br/>kill()<br/>alive()<br/>handleEvent()<br/>… +1"]:::c83
        n_src_process_executable_path_cpp["<b>executable_path.cpp</b><br/>rawExecutablePath()<br/>buffer()<br/>util::u8path()<br/>currentExecutablePath()<br/>util::u8str()<br/>resolveSiblingExecutable()<br/>file_name()"]:::c83
        n_src_process_json_lines_cpp["<b>json_lines.cpp</b><br/>readString()<br/>readInt()<br/>readUnsigned()<br/>readBool()<br/>readJson()<br/>jobEventTypeName()<br/>parseEventLine()<br/>makeSetCommand()<br/>… +4"]:::c83
        n_src_process_process_common_cpp["<b>process_common.cpp</b><br/>OutputLog::open()<br/>OutputLog::line()<br/>OutputLog::close()<br/>Process::wait()<br/>exitInfo()<br/>venvPython()<br/>util::u8str()<br/>joinPathList()<br/>… +1"]:::c83
        n_src_process_process_job_cpp["<b>process_job.cpp</b><br/>nowMs()<br/>logLine()<br/>LOG_INFO()<br/>JobSink<br/>onStdoutLine()<br/>onStderrLine()<br/>errorCodeFromProtocol()<br/>sink()"]:::c83
        n_src_process_process_posix_cpp["<b>process_posix.cpp</b><br/>nowMs()<br/>closeFd()<br/>setCloexec()<br/>setNonBlocking()<br/>makePipe()<br/>addChdir()<br/>reportChildErrorAndExit()<br/>moveFdAboveStdio()<br/>… +20"]:::c83
        n_src_process_process_shared_h["<b>process_shared.h</b><br/>resolveExecCandidates()<br/>setForceForkChdirForTests()<br/>forceForkChdirForTests()<br/>LineBuffer<br/>append()<br/>finish()<br/>flush()<br/>OutputLog<br/>… +3"]:::c83
        n_src_process_process_win_cpp["<b>process_win.cpp</b><br/>Process<br/>emit()<br/>readAvailable()<br/>finish()<br/>Process::start()<br/>okStatus()<br/>Process::pump()<br/>Process::pumpBytes()<br/>… +6"]:::c83
        n_src_process_process_win_shared_h["<b>process_win_shared.h</b><br/>nowMs()<br/>widen()<br/>wide()<br/>narrow()<br/>utf8()<br/>InheritedHandleList<br/>prepare()<br/>appendQuoted()<br/>… +3"]:::c83
        n_src_process_pty_posix_cpp["<b>pty_posix.cpp</b><br/>nowMs()<br/>windowSize()<br/>resolve()<br/>environmentWith()<br/>PtyProcess<br/>signal()<br/>readAvailable()<br/>reap()<br/>… +7"]:::c83
        n_src_process_pty_win_cpp["<b>pty_win.cpp</b><br/>consoleSize()<br/>PtyProcess<br/>readAvailable()<br/>startClosing()<br/>finish()<br/>PtyProcess::start()<br/>okStatus()<br/>PtyProcess::pump()<br/>… +4"]:::c83
        n_src_process_worker_process_cpp["<b>worker_process.cpp</b><br/>nowMs()<br/>WorkerProcess<br/>onStdoutLine()<br/>onStderrLine()<br/>WorkerProcess::start()<br/>okStatus()<br/>WorkerProcess::send()<br/>WorkerProcess::handleEvent()<br/>… +4"]:::c83
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c71
    end
    subgraph n_sg_process_tests["process-tests"]
        n_tests_process_example_process_cpp["example_process.cpp"]:::c84
        n_tests_process_process_test_util_h["process_test_util.h"]:::c84
        n_tests_process_test_executable_path_cpp["test_executable_path.cpp"]:::c84
        n_tests_process_test_json_lines_cpp["test_json_lines.cpp"]:::c84
        n_tests_process_test_process_cpp["test_process.cpp"]:::c84
        n_tests_process_test_process_job_cpp["test_process_job.cpp"]:::c84
        n_tests_process_test_pty_cpp["test_pty.cpp"]:::c84
        n_tests_process_test_worker_cpp["test_worker.cpp"]:::c84
    end
    subgraph n_sg_tasks["tasks"]
        n_include_ithaca_tasks_job_manager_h["job_manager.h"]:::c90
        n_include_ithaca_tasks_thread_rules_h["thread_rules.h"]:::c90
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c97
    end
    n_include_ithaca_process_json_lines_h --> n_include_ithaca_process_process_h
    n_include_ithaca_process_process_h --> n_include_ithaca_core_result_h
    n_include_ithaca_process_process_job_h --> n_include_ithaca_process_json_lines_h
    n_include_ithaca_process_process_job_h --> n_include_ithaca_process_process_h
    n_include_ithaca_process_process_job_h --> n_include_ithaca_tasks_job_manager_h
    n_include_ithaca_process_pty_process_h --> n_include_ithaca_core_result_h
    n_include_ithaca_process_pty_process_h --> n_include_ithaca_process_process_h
    n_include_ithaca_process_worker_process_h --> n_include_ithaca_core_result_h
    n_include_ithaca_process_worker_process_h --> n_include_ithaca_process_json_lines_h
    n_include_ithaca_process_worker_process_h --> n_include_ithaca_process_process_h
    n_src_process_executable_path_cpp --> n_include_ithaca_process_process_h
    n_src_process_executable_path_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_process_json_lines_cpp --> n_include_ithaca_process_json_lines_h
    n_src_process_process_common_cpp --> n_include_ithaca_process_process_h
    n_src_process_process_common_cpp --> n_include_ithaca_tasks_thread_rules_h
    n_src_process_process_common_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_process_process_common_cpp --> n_src_process_process_shared_h
    n_src_process_process_job_cpp --> n_include_ithaca_log_log_h
    n_src_process_process_job_cpp --> n_include_ithaca_process_process_job_h
    n_src_process_process_posix_cpp --> n_include_ithaca_log_log_h
    n_src_process_process_posix_cpp --> n_include_ithaca_process_process_h
    n_src_process_process_posix_cpp --> n_src_process_process_shared_h
    n_src_process_process_win_cpp --> n_include_ithaca_log_log_h
    n_src_process_process_win_cpp --> n_include_ithaca_process_process_h
    n_src_process_process_win_cpp --> n_src_process_process_shared_h
    n_src_process_process_win_cpp --> n_src_process_process_win_shared_h
    n_src_process_pty_posix_cpp --> n_include_ithaca_core_result_h
    n_src_process_pty_posix_cpp --> n_include_ithaca_process_pty_process_h
    n_src_process_pty_win_cpp --> n_include_ithaca_core_result_h
    n_src_process_pty_win_cpp --> n_include_ithaca_process_pty_process_h
    n_src_process_pty_win_cpp --> n_src_process_process_win_shared_h
    n_src_process_worker_process_cpp --> n_include_ithaca_log_log_h
    n_src_process_worker_process_cpp --> n_include_ithaca_process_worker_process_h
    n_tests_process_example_process_cpp --> n_include_ithaca_process_json_lines_h
    n_tests_process_example_process_cpp --> n_include_ithaca_process_process_job_h
    n_tests_process_example_process_cpp --> n_include_ithaca_process_worker_process_h
    n_tests_process_process_test_util_h --> n_include_ithaca_process_json_lines_h
    n_tests_process_process_test_util_h --> n_include_ithaca_process_process_h
    n_tests_process_process_test_util_h --> n_include_ithaca_process_worker_process_h
    n_tests_process_test_executable_path_cpp --> n_include_ithaca_process_process_h
    n_tests_process_test_json_lines_cpp --> n_include_ithaca_process_json_lines_h
    n_tests_process_test_process_cpp --> n_include_ithaca_process_json_lines_h
    n_tests_process_test_process_cpp --> n_include_ithaca_process_process_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_process_json_lines_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_process_process_job_h
    n_tests_process_test_pty_cpp --> n_include_ithaca_process_pty_process_h
    n_tests_process_test_worker_cpp --> n_include_ithaca_process_json_lines_h
    n_tests_process_test_worker_cpp --> n_include_ithaca_process_worker_process_h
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
| `include/ithaca/process/json_lines.h` | Kodek protokolu ithaca-job-events/1 (JSON Lines): udalosti podprocesu a prikazy pro trvaly pracovni proces. | – | any | `JobEventType`, `jobEventTypeName()`, `JobEvent`, `parseEventLine()`, `makeSetCommand()`, `makeSyncCommand()`, `makeRequestCommand()`, `makeSimpleCommand()`, `encodeLine()` |
| `include/ithaca/process/process.h` | Podproces: spusteni bez shellu, stdout/stderr po radcich nebo jako surove bajty bez blokovani, stdin, ukonceni stromu, casovy limit. | core | worker | `ProcessSpec`, `ProcessExit`, `ILineSink`, `onStdoutLine()`, `onStderrLine()`, `IByteSink`, `onStdoutBytes()`, `onStderrBytes()`, `Process`, `start()`, `pump()`, `pumpBytes()`, `wait()`, `writeLine()`, `write()`, `writeSome()`, `closeStdin()`, `terminate()`, `running()`, `exitInfo()`, `pid()`, `venvPython()`, `currentExecutablePath()`, `resolveSiblingExecutable()`, `joinPathList()`, `threadLimitEnv()` |
| `include/ithaca/process/process_job.h` | Jednorazova uloha nad podprocesem: radky protokolu preklada na prubeh ulohy a vrati JobResult. | tasks | worker | `ProcessJobOptions`, `errorCodeFromProtocol()` |
| `include/ithaca/process/pty_process.h` | Podproces na pseudoterminalu (Windows ConPTY, POSIX pty): surove bajty obema smery, zmena velikosti, ukonceni, navratovy kod. | core | worker | `PtySize`, `PtySpec`, `PtyProcess`, `start()`, `pump()`, `writeSome()`, `resize()`, `terminate()`, `exitCode()` |
| `include/ithaca/process/worker_process.h` | Trvaly pracovni proces pro sluzbu: prikazy s potvrzenim dovnitr, udalosti ven, detekce padu a zaseknuti. | core | worker | `WorkerOptions`, `WorkerProcess`, `send()`, `poll()`, `stop()`, `kill()`, `alive()`, `handleEvent()`, `service()` |
| `src/process/executable_path.cpp` | Cesta k vlastnimu programu od OS a k pomocnemu programu ve stejne slozce (bez PATH a CWD). | util | worker | `rawExecutablePath()`, `buffer()`, `util::u8path()`, `currentExecutablePath()`, `util::u8str()`, `resolveSiblingExecutable()`, `file_name()` |
| `src/process/json_lines.cpp` | Rozbor radku protokolu ithaca-job-events/1 na udalosti a stavba prikazu, bez vyjimek. | – | any | `readString()`, `readInt()`, `readUnsigned()`, `readBool()`, `readJson()`, `jobEventTypeName()`, `parseEventLine()`, `makeSetCommand()`, `makeSyncCommand()`, `makeRequestCommand()`, `makeSimpleCommand()`, `encodeLine()` |
| `src/process/process_common.cpp` | Cast podprocesu spolecna pro vsechny platformy: wait(), cesta k Pythonu, seznam cest, strop vlaken, log. | tasks, util | worker | `OutputLog::open()`, `OutputLog::line()`, `OutputLog::close()`, `Process::wait()`, `exitInfo()`, `venvPython()`, `util::u8str()`, `joinPathList()`, `threadLimitEnv()` |
| `src/process/process_job.cpp` | Implementace jednorazove ulohy nad podprocesem: preklad udalosti, hlidani hello a ticha, zruseni. | log | worker | `nowMs()`, `logLine()`, `LOG_INFO()`, `JobSink`, `onStdoutLine()`, `onStderrLine()`, `errorCodeFromProtocol()`, `sink()` |
| `src/process/process_posix.cpp` | Podproces na POSIX (macOS, Linux, Android): posix_spawn (a fork+chdir zaloha pro Android API < 34) s vlastni skupinou procesu, rourami, poll, SIGTERM a SIGKILL. | log | worker | `nowMs()`, `closeFd()`, `setCloexec()`, `setNonBlocking()`, `makePipe()`, `addChdir()`, `reportChildErrorAndExit()`, `moveFdAboveStdio()`, `buildEnvironment()`, `resolveExecCandidates()`, `setForceForkChdirForTests()`, `forceForkChdirForTests()`, `Process`, `signalGroup()`, `readAvailable()`, `emit()`, `reapIfExited()`, `finish()`, `Process::start()`, `okStatus()`, `Process::pump()`, `Process::pumpBytes()`, `Process::writeLine()`, `data()`, `write()`, `Process::write()`, `Process::writeSome()`, `Process::terminate()` |
| `src/process/process_shared.h` | Vnitrni pomucky podprocesu spolecne pro POSIX i Windows: deleni vystupu na radky a soubor logu. | – | worker | `resolveExecCandidates()`, `setForceForkChdirForTests()`, `forceForkChdirForTests()`, `LineBuffer`, `append()`, `finish()`, `flush()`, `OutputLog`, `open()`, `line()`, `close()` |
| `src/process/process_win.cpp` | Podproces na Windows: CreateProcessW, anonymni roury, Job Object pro ukonceni celeho stromu. | log | worker | `Process`, `emit()`, `readAvailable()`, `finish()`, `Process::start()`, `okStatus()`, `Process::pump()`, `Process::pumpBytes()`, `Process::writeLine()`, `data()`, `write()`, `Process::write()`, `Process::writeSome()`, `Process::terminate()` |
| `src/process/process_win_shared.h` | Vnitrni pomocne funkce pro Windows spolecne pro Process a PtyProcess (UTF-16, uvozeni argumentu, prostredi, chyby). | – | any | `nowMs()`, `widen()`, `wide()`, `narrow()`, `utf8()`, `InheritedHandleList`, `prepare()`, `appendQuoted()`, `buildEnvironmentBlock()`, `closeHandle()`, `lastErrorText()` |
| `src/process/pty_posix.cpp` | PtyProcess na POSIX (macOS, Linux): posix_openpt, fork, nova relace s ridicim terminalem, poll, TIOCSWINSZ. | core | worker | `nowMs()`, `windowSize()`, `resolve()`, `environmentWith()`, `PtyProcess`, `signal()`, `readAvailable()`, `reap()`, `finish()`, `PtyProcess::start()`, `okStatus()`, `PtyProcess::pump()`, `PtyProcess::writeSome()`, `PtyProcess::resize()`, `PtyProcess::terminate()` |
| `src/process/pty_win.cpp` | PtyProcess na Windows: ConPTY (CreatePseudoConsole), dve anonymni roury, Job Object pro ukonceni stromu. | core | worker | `consoleSize()`, `PtyProcess`, `readAvailable()`, `startClosing()`, `finish()`, `PtyProcess::start()`, `okStatus()`, `PtyProcess::pump()`, `PtyProcess::writeSome()`, `PtyProcess::resize()`, `PtyProcess::terminate()`, `lock()` |
| `src/process/worker_process.cpp` | Implementace trvaleho pracovniho procesu: fronta udalosti, potvrzovani prikazu, ping, detekce zaseknuti. | log | worker | `nowMs()`, `WorkerProcess`, `onStdoutLine()`, `onStderrLine()`, `WorkerProcess::start()`, `okStatus()`, `WorkerProcess::send()`, `WorkerProcess::handleEvent()`, `WorkerProcess::service()`, `sink()`, `WorkerProcess::poll()`, `WorkerProcess::stop()` |
