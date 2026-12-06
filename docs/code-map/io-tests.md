# Mapa kódu – ithaca-lib: `io-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_io_tests["io-tests"]
        n_tests_io_example_io_cpp["<b>example_io.cpp</b><br/>io::savePng()<br/>loadPoints()<br/>temp()"]:::c12
        n_tests_io_io_test_dir_h["<b>io_test_dir.h</b><br/>processId()<br/>_getpid()<br/>TempDir<br/>TempDir()"]:::c12
        n_tests_io_test_file_handle_cpp["<b>test_file_handle.cpp</b><br/>makePatternFile()<br/>out()<br/>dir()<br/>reader()"]:::c12
        n_tests_io_test_flat_json_cpp["<b>test_flat_json.cpp</b>"]:::c12
        n_tests_io_test_image_cpp["<b>test_image.cpp</b><br/>gradient()<br/>appendToVector()<br/>dir()"]:::c12
        n_tests_io_test_json_cpp["<b>test_json.cpp</b><br/>sampleDocument()<br/>values()"]:::c12
        n_tests_io_test_vfs_cpp["<b>test_vfs.cpp</b><br/>checkVfsContract()<br/>dir()"]:::c12
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c6
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_file_handle_h["file_handle.h"]:::c11
        n_include_ithaca_io_flat_json_h["flat_json.h"]:::c11
        n_include_ithaca_io_image_h["image.h"]:::c11
        n_include_ithaca_io_json_file_h["json_file.h"]:::c11
        n_include_ithaca_io_mem_vfs_h["mem_vfs.h"]:::c11
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c11
        n_include_ithaca_io_ndarray_h["ndarray.h"]:::c11
        n_include_ithaca_io_vfs_h["vfs.h"]:::c11
    end
    n_tests_io_example_io_cpp --> n_include_ithaca_core_result_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_image_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_json_file_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_vfs_h
    n_tests_io_example_io_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_test_file_handle_cpp --> n_include_ithaca_io_file_handle_h
    n_tests_io_test_file_handle_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_test_flat_json_cpp --> n_include_ithaca_io_flat_json_h
    n_tests_io_test_flat_json_cpp --> n_include_ithaca_io_json_file_h
    n_tests_io_test_flat_json_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_image_cpp --> n_include_ithaca_io_image_h
    n_tests_io_test_image_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_image_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_image_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_test_json_cpp --> n_include_ithaca_io_json_file_h
    n_tests_io_test_json_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_json_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_io_test_vfs_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_vfs_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_vfs_cpp --> n_include_ithaca_io_vfs_h
    n_tests_io_test_vfs_cpp --> n_tests_io_io_test_dir_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `tests/io/example_io.cpp` | Prekladany priklad ze stranky docs/api/io.md (kod mezi znackami je v dokumentaci). | io, core | – | `io::savePng()`, `loadPoints()`, `temp()` |
| `tests/io/io_test_dir.h` | Docasna slozka pro testy io: jedinecna pro proces i volani, po testu se smaze. | – | – | `processId()`, `_getpid()`, `TempDir`, `TempDir()` |
| `tests/io/test_file_handle.cpp` | Test IFileHandle: pozicovane cteni, soubeh vlaken, postupne cteni, soubor vetsi nez 4 GB. | io | – | `makePatternFile()`, `out()`, `dir()`, `reader()` |
| `tests/io/test_flat_json.cpp` | Test plocheho JSON: tolerantni cteni, escapovani, zapis v poradi pridani, atomicke ulozeni. | io | – | – |
| `tests/io/test_image.cpp` | Test obrazku: PNG tam a zpet ve trech formatech, dekodovani JPG, poskozena data, chyby. | io | – | `gradient()`, `appendToVector()`, `dir()` |
| `tests/io/test_json.cpp` | Test JSON: text tam a zpet, tri binarni kodeky, poskozena a zkracena data, ciselna pole. | io | – | `sampleDocument()`, `values()` |
| `tests/io/test_vfs.cpp` | Test portu Vfs: nativni adapter i MemVfs proti stejnemu kontraktu, atomicky zapis, pomocne funkce. | io | – | `checkVfsContract()`, `dir()` |
