# Mapa kódu – ithaca-lib: `log-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_log_tests["log-tests"]
        n_tests_log_crash_child_cpp["<b>crash_child.cpp</b><br/>main()"]:::c72
        n_tests_log_example_log_cpp["<b>example_log.cpp</b><br/>startLogging()<br/>ithaca::okStatus()<br/>loadBank()<br/>renderBlock()<br/>stopLogging()<br/>temp()<br/>ring()"]:::c72
        n_tests_log_log_test_dir_h["<b>log_test_dir.h</b><br/>processId()<br/>_getpid()<br/>TempDir<br/>TempDir()<br/>setEnv()"]:::c72
        n_tests_log_test_crash_report_cpp["<b>test_crash_report.cpp</b><br/>runChild()<br/>std::system()<br/>readReport()<br/>sameAppOptions()<br/>dir()"]:::c72
        n_tests_log_test_log_cpp["<b>test_log.cpp</b><br/>waitUntil()<br/>long_text()<br/>long_channel()"]:::c72
        n_tests_log_test_log_black_box_cpp["<b>test_log_black_box.cpp</b><br/>dump()<br/>countOccurrences()"]:::c72
        n_tests_log_test_log_file_cpp["<b>test_log_file.cpp</b><br/>readLines()<br/>file()<br/>CleanEnv<br/>quietOptions()<br/>temp()<br/>by_option()<br/>by_env()<br/>config()<br/>… +1"]:::c72
        n_tests_log_test_log_full_cpp["<b>test_log_full.cpp</b><br/>readLines()<br/>file()<br/>longMessage()<br/>BlackBoxText<br/>dir()"]:::c72
        n_tests_log_test_log_ring_cpp["<b>test_log_ring.cpp</b><br/>ring()<br/>out()<br/>tiny()"]:::c72
        n_tests_log_test_log_rt_noalloc_cpp["<b>test_log_rt_noalloc.cpp</b><br/>countedAlloc()<br/>AllocationCounter<br/>long_text()"]:::c72
        n_tests_log_test_log_rt_threads_cpp["<b>test_log_rt_threads.cpp</b><br/>writeRecord()<br/>Collector<br/>onEntry()<br/>waitUntil()<br/>checkFlood()"]:::c72
        n_tests_log_test_log_subscribers_cpp["<b>test_log_subscribers.cpp</b><br/>waitUntil()"]:::c72
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_app_log_h["app_log.h"]:::c71
        n_include_ithaca_log_audio_thread_log_h["audio_thread_log.h"]:::c71
        n_include_ithaca_log_log_h["log.h"]:::c71
        n_include_ithaca_log_log_ring_h["log_ring.h"]:::c71
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c97
        n_include_ithaca_util_crash_handler_h["crash_handler.h"]:::c97
    end
    n_tests_log_crash_child_cpp --> n_include_ithaca_core_result_h
    n_tests_log_crash_child_cpp --> n_include_ithaca_log_log_h
    n_tests_log_crash_child_cpp --> n_include_ithaca_util_crash_handler_h
    n_tests_log_example_log_cpp --> n_include_ithaca_core_result_h
    n_tests_log_example_log_cpp --> n_include_ithaca_log_app_log_h
    n_tests_log_example_log_cpp --> n_include_ithaca_log_log_h
    n_tests_log_example_log_cpp --> n_include_ithaca_log_log_ring_h
    n_tests_log_example_log_cpp --> n_tests_log_log_test_dir_h
    n_tests_log_test_crash_report_cpp --> n_include_ithaca_util_crash_handler_h
    n_tests_log_test_crash_report_cpp --> n_tests_log_log_test_dir_h
    n_tests_log_test_log_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_black_box_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_file_cpp --> n_include_ithaca_log_app_log_h
    n_tests_log_test_log_file_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_file_cpp --> n_include_ithaca_util_config_dir_h
    n_tests_log_test_log_file_cpp --> n_tests_log_log_test_dir_h
    n_tests_log_test_log_full_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_full_cpp --> n_tests_log_log_test_dir_h
    n_tests_log_test_log_ring_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_ring_cpp --> n_include_ithaca_log_log_ring_h
    n_tests_log_test_log_rt_noalloc_cpp --> n_include_ithaca_log_audio_thread_log_h
    n_tests_log_test_log_rt_noalloc_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_rt_threads_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_subscribers_cpp --> n_include_ithaca_log_log_h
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
| `tests/log/crash_child.cpp` | Pomocny program testu zpravy o padu: nainstaluje obsluhu, zaloguje znacky a opravdu spadne. | log, util, core | – | `main()` |
| `tests/log/example_log.cpp` | Prekladany priklad ze stranky docs/api/log.md (kod mezi znackami je v dokumentaci). | log, core | – | `startLogging()`, `ithaca::okStatus()`, `loadBank()`, `renderBlock()`, `stopLogging()`, `temp()`, `ring()` |
| `tests/log/log_test_dir.h` | Docasna slozka pro testy: jedinecna pro proces i volani, po testu se smaze. | – | – | `processId()`, `_getpid()`, `TempDir`, `TempDir()`, `setEnv()` |
| `tests/log/test_crash_report.cpp` | Test zpravy o skutecnem padu: detsky proces spadne, zprava nese duvod, zasobnik a cernou skrinku. | util | – | `runChild()`, `std::system()`, `readReport()`, `sameAppOptions()`, `dir()` |
| `tests/log/test_log.cpp` | Zakladni testy loggeru: urovne, kanaly, RT fronta a jeji vyprazdneni, flush vlakno. | log | – | `waitUntil()`, `long_text()`, `long_channel()` |
| `tests/log/test_log_black_box.cpp` | Test cerne skrinky loggeru: vsechny urovne, poslednich 512 zaznamu, cekajici RT zaznamy. | log | – | `dump()`, `countOccurrences()` |
| `tests/log/test_log_file.cpp` | Test zapisu logu do souboru: format radku, rotace, slozka logu, soubor podle programu. | log, util | – | `readLines()`, `file()`, `CleanEnv`, `quietOptions()`, `temp()`, `by_option()`, `by_env()`, `config()`, `logs()` |
| `tests/log/test_log_full.cpp` | Test Logger::logFull: zprava delsi nez kMessageMax jde bez orezu odberatelum i do souboru, log() se orezava dal. | log | – | `readLines()`, `file()`, `longMessage()`, `BlackBoxText`, `dir()` |
| `tests/log/test_log_ring.cpp` | Test kruhoveho bufferu logu (LogRing) a jeho pripojeni k loggeru. | log | – | `ring()`, `out()`, `tiny()` |
| `tests/log/test_log_rt_noalloc.cpp` | Test, ze real-time cesta loggeru (logRT) nealokuje pamet - pocitadlem pretizeneho operator new. | log | – | `countedAlloc()`, `AllocationCounter`, `long_text()` |
| `tests/log/test_log_rt_threads.cpp` | Vicevlaknovy test RT fronty loggeru: vice zapisovatelu, zadna ztrata ani poskozeni zaznamu. | log | – | `writeRecord()`, `Collector`, `onEntry()`, `waitUntil()`, `checkFlood()` |
| `tests/log/test_log_subscribers.cpp` | Test odberatelu loggeru: id a odhlaseni, vnorene logovani, zakazana volani z odberatele. | log | – | `waitUntil()` |
