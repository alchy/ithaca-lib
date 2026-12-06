# Mapa kódu – ithaca-lib: `core`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["<b>result.h</b><br/>ErrorCode<br/>errorCodeName()<br/>Error<br/>makeError()<br/>errorText()<br/>value()<br/>take()"]:::c4
        n_include_ithaca_core_version_h["<b>version.h</b><br/>versionString()<br/>versionMajor()<br/>versionMinor()<br/>versionPatch()"]:::c4
        n_src_core_version_cpp["<b>version.cpp</b><br/>versionString()"]:::c4
    end
    subgraph n_sg_core_tests["core-tests"]
        n_tests_core_example_core_cpp["example_core.cpp"]:::c5
        n_tests_core_test_result_cpp["test_result.cpp"]:::c5
        n_tests_core_test_version_cpp["test_version.cpp"]:::c5
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_app_log_h["app_log.h"]:::c6
        n_include_ithaca_log_log_h["log.h"]:::c6
    end
    subgraph n_sg_log_tests["log-tests"]
        n_tests_log_crash_child_cpp["crash_child.cpp"]:::c7
        n_tests_log_example_log_cpp["example_log.cpp"]:::c7
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c19
        n_include_ithaca_util_crash_handler_h["crash_handler.h"]:::c19
    end
    subgraph n_sg_util_tests["util-tests"]
        n_tests_util_example_util_cpp["example_util.cpp"]:::c20
    end
    n_include_ithaca_log_app_log_h --> n_include_ithaca_core_result_h
    n_include_ithaca_log_log_h --> n_include_ithaca_core_result_h
    n_include_ithaca_util_config_dir_h --> n_include_ithaca_core_result_h
    n_include_ithaca_util_crash_handler_h --> n_include_ithaca_core_result_h
    n_src_core_version_cpp --> n_include_ithaca_core_version_h
    n_tests_core_example_core_cpp --> n_include_ithaca_core_result_h
    n_tests_core_example_core_cpp --> n_include_ithaca_core_version_h
    n_tests_core_test_result_cpp --> n_include_ithaca_core_result_h
    n_tests_core_test_version_cpp --> n_include_ithaca_core_version_h
    n_tests_log_crash_child_cpp --> n_include_ithaca_core_result_h
    n_tests_log_example_log_cpp --> n_include_ithaca_core_result_h
    n_tests_util_example_util_cpp --> n_include_ithaca_core_result_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/core/result.h` | Jednotne hlaseni chyb hodnotou: ErrorCode, Error (Status) a Result<T>. | – | any | `ErrorCode`, `errorCodeName()`, `Error`, `makeError()`, `errorText()`, `value()`, `take()` |
| `include/ithaca/core/version.h` | Verze knihovny ithaca-lib: cisla verze a funkce vracejici retezec verze. | – | any | `versionString()`, `versionMajor()`, `versionMinor()`, `versionPatch()` |
| `src/core/version.cpp` | Implementace funkci vracejicich verzi knihovny. | – | any | `versionString()` |
