# Mapa kódu – ithaca-lib: `util-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_util_tests["util-tests"]
        n_tests_util_example_util_cpp["<b>example_util.cpp</b><br/>startApplication()<br/>file()<br/>ithaca::okStatus()<br/>temp()"]:::c95
        n_tests_util_test_config_dir_cpp["<b>test_config_dir.cpp</b><br/>blockedPath()<br/>readFile()<br/>file()<br/>writeFile()<br/>endsWith()<br/>entryCount()<br/>temp()<br/>by_parameter()<br/>… +1"]:::c95
        n_tests_util_test_console_input_cpp["<b>test_console_input.cpp</b><br/>OwnConsole<br/>type()<br/>readGuarded()<br/>lineGuarded()<br/>inputGuarded()"]:::c95
        n_tests_util_test_crash_handler_cpp["<b>test_crash_handler.cpp</b><br/>fakeBlackBox()<br/>readFile()<br/>file()<br/>countFiles()<br/>options()<br/>dir()"]:::c95
        n_tests_util_test_crc32_cpp["<b>test_crc32.cpp</b><br/>referenceCrc32()<br/>data()"]:::c95
        n_tests_util_test_endian_cpp["<b>test_endian.cpp</b><br/>roundTripBe32()<br/>util::getBe32()<br/>roundTripLe64()<br/>util::getLe64()"]:::c95
        n_tests_util_test_i18n_cpp["<b>test_i18n.cpp</b><br/>sampler()"]:::c95
        n_tests_util_test_i18n_threads_cpp["<b>test_i18n_threads.cpp</b>"]:::c95
        n_tests_util_test_rt_retire_queue_cpp["<b>test_rt_retire_queue.cpp</b><br/>countedAlloc()<br/>countedAlignedAlloc()<br/>alignedFree()<br/>AllocationCounter<br/>TrackedItem<br/>TrackedItem()<br/>resetTrackedCounters()<br/>new()"]:::c95
        n_tests_util_test_rt_retire_queue_cpp["<b>test_rt_retire_queue.cpp</b><br/>countedAlloc()<br/>countedAlignedAlloc()<br/>alignedFree()<br/>AllocationCounter<br/>TrackedItem<br/>TrackedItem()<br/>resetTrackedCounters()<br/>new()"]:::c95
        n_tests_util_test_rt_retire_queue_cpp["<b>test_rt_retire_queue.cpp</b><br/>countedAlloc()<br/>countedAlignedAlloc()<br/>alignedFree()<br/>AllocationCounter<br/>TrackedItem<br/>TrackedItem()<br/>resetTrackedCounters()<br/>new()"]:::c95
        n_tests_util_test_system_cpp["<b>test_system.cpp</b><br/>hits()"]:::c95
        n_tests_util_test_triple_buffer_cpp["<b>test_triple_buffer.cpp</b><br/>countedAlloc()<br/>countedAlignedAlloc()<br/>alignedFree()<br/>AllocationCounter<br/>NonDefault<br/>ThrowOnAssign<br/>ThrowOnAssign()<br/>StressFrame<br/>… +5"]:::c95
        n_tests_util_test_triple_buffer_cpp["<b>test_triple_buffer.cpp</b><br/>countedAlloc()<br/>countedAlignedAlloc()<br/>alignedFree()<br/>AllocationCounter<br/>NonDefault<br/>ThrowOnAssign<br/>ThrowOnAssign()<br/>StressFrame<br/>… +5"]:::c95
        n_tests_util_test_triple_buffer_cpp["<b>test_triple_buffer.cpp</b><br/>countedAlloc()<br/>countedAlignedAlloc()<br/>alignedFree()<br/>AllocationCounter<br/>NonDefault<br/>ThrowOnAssign<br/>ThrowOnAssign()<br/>StressFrame<br/>… +5"]:::c95
        n_tests_util_test_utf8_path_cpp["<b>test_utf8_path.cpp</b><br/>temp()<br/>in()"]:::c95
        n_tests_util_util_test_dir_h["<b>util_test_dir.h</b><br/>processId()<br/>_getpid()<br/>TempDir<br/>TempDir()<br/>setEnv()"]:::c95
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_audio_thread_h["audio_thread.h"]:::c94
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c94
        n_include_ithaca_util_console_input_h["console_input.h"]:::c94
        n_include_ithaca_util_crash_handler_h["crash_handler.h"]:::c94
        n_include_ithaca_util_crc32_h["crc32.h"]:::c94
        n_include_ithaca_util_denormals_h["denormals.h"]:::c94
        n_include_ithaca_util_endian_h["endian.h"]:::c94
        n_include_ithaca_util_i18n_h["i18n.h"]:::c94
        n_include_ithaca_util_iso_time_h["iso_time.h"]:::c94
        n_include_ithaca_util_parallel_h["parallel.h"]:::c94
        n_include_ithaca_util_rt_priority_h["rt_priority.h"]:::c94
        n_include_ithaca_util_rt_retire_queue_h["rt_retire_queue.h"]:::c94
        n_include_ithaca_util_sysinfo_h["sysinfo.h"]:::c94
        n_include_ithaca_util_triple_buffer_h["triple_buffer.h"]:::c94
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c94
    end
    n_tests_util_example_util_cpp --> n_include_ithaca_core_result_h
    n_tests_util_example_util_cpp --> n_include_ithaca_util_config_dir_h
    n_tests_util_example_util_cpp --> n_include_ithaca_util_crash_handler_h
    n_tests_util_example_util_cpp --> n_include_ithaca_util_crc32_h
    n_tests_util_example_util_cpp --> n_include_ithaca_util_utf8_path_h
    n_tests_util_example_util_cpp --> n_tests_util_util_test_dir_h
    n_tests_util_test_config_dir_cpp --> n_include_ithaca_util_config_dir_h
    n_tests_util_test_config_dir_cpp --> n_tests_util_util_test_dir_h
    n_tests_util_test_console_input_cpp --> n_include_ithaca_util_console_input_h
    n_tests_util_test_crash_handler_cpp --> n_include_ithaca_util_crash_handler_h
    n_tests_util_test_crash_handler_cpp --> n_tests_util_util_test_dir_h
    n_tests_util_test_crc32_cpp --> n_include_ithaca_util_crc32_h
    n_tests_util_test_endian_cpp --> n_include_ithaca_util_endian_h
    n_tests_util_test_i18n_cpp --> n_include_ithaca_util_i18n_h
    n_tests_util_test_i18n_threads_cpp --> n_include_ithaca_util_i18n_h
    n_tests_util_test_rt_retire_queue_cpp --> n_include_ithaca_util_rt_retire_queue_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_audio_thread_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_denormals_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_iso_time_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_parallel_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_rt_priority_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_sysinfo_h
    n_tests_util_test_triple_buffer_cpp --> n_include_ithaca_util_triple_buffer_h
    n_tests_util_test_utf8_path_cpp --> n_include_ithaca_util_utf8_path_h
    n_tests_util_test_utf8_path_cpp --> n_tests_util_util_test_dir_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `tests/util/example_util.cpp` | Prekladany priklad ze stranky docs/api/util.md (kod mezi znackami je v dokumentaci). | util, core | – | `startApplication()`, `file()`, `ithaca::okStatus()`, `temp()` |
| `tests/util/test_config_dir.cpp` | Test slozky konfigurace: hlavni a zalozni umisteni, presmerovani, jmena souboru podle aplikace. | util | – | `blockedPath()`, `readFile()`, `file()`, `writeFile()`, `endsWith()`, `entryCount()`, `temp()`, `by_parameter()`, `by_env()` |
| `tests/util/test_console_input.cpp` | Test cteni vstupu: na Windows text psany do vlastni skryte konzole (WriteConsoleInputW) prijde v UTF-8. | util | – | `OwnConsole`, `type()`, `readGuarded()`, `lineGuarded()`, `inputGuarded()` |
| `tests/util/test_crash_handler.cpp` | Test obsluhy padu bez skutecneho padu: zprava, cerna skrinka, znacka behu, mazani starych zprav. | util | – | `fakeBlackBox()`, `readFile()`, `file()`, `countFiles()`, `options()`, `dir()` |
| `tests/util/test_crc32.cpp` | Test CRC-32: zname hodnoty, prubezny vypocet, shoda s bajtovou referencni variantou. | util | – | `referenceCrc32()`, `data()` |
| `tests/util/test_endian.cpp` | Test pomocniku poradi bajtu: zname vzory big- i little-endian, krajni hodnoty, nezarovnane adresy, zpetne cteni a vypocet za prekladu (constexpr). | util | – | `roundTripBe32()`, `util::getBe32()`, `roundTripLe64()`, `util::getLe64()` |
| `tests/util/test_i18n.cpp` | Test mechanismu prekladu: jazyk, spolecne preklady, oblasti, chybejici preklad. | util | – | `sampler()` |
| `tests/util/test_i18n_threads.cpp` | Vicevlaknovy stress test util::i18n: soubezna registrace spolecnych i oblastnich prekladu a cteni tr() ze 4 vlaken. | util | – | – |
| `tests/util/test_rt_retire_queue.cpp` | Testy RtRetireQueue: plna fronta, nullptr, collect, destruktor, MPMC stress, 0 alokaci. | util | – | `countedAlloc()`, `countedAlignedAlloc()`, `alignedFree()`, `AllocationCounter`, `TrackedItem`, `TrackedItem()`, `resetTrackedCounters()`, `new()` |
| `tests/util/test_rt_retire_queue.cpp` | Testy RtRetireQueue: plna fronta, nullptr, collect, destruktor, MPMC stress, 0 alokaci. | util | – | `countedAlloc()`, `countedAlignedAlloc()`, `alignedFree()`, `AllocationCounter`, `TrackedItem`, `TrackedItem()`, `resetTrackedCounters()`, `new()` |
| `tests/util/test_rt_retire_queue.cpp` | Testy RtRetireQueue: plna fronta, nullptr, collect, destruktor, MPMC stress, 0 alokaci. | util | – | `countedAlloc()`, `countedAlignedAlloc()`, `alignedFree()`, `AllocationCounter`, `TrackedItem`, `TrackedItem()`, `resetTrackedCounters()`, `new()` |
| `tests/util/test_system.cpp` | Test drobnych nastroju: pamet pocitace, cas ISO, parallelFor, denormaly, nastaveni audio vlakna. | util | – | `hits()` |
| `tests/util/test_triple_buffer.cpp` | Testy TripleBuffer: zakladni operace, latest-wins, SPSC stress 1M, vyjimky, zarovnani, 0 alokaci. | util | – | `countedAlloc()`, `countedAlignedAlloc()`, `alignedFree()`, `AllocationCounter`, `NonDefault`, `ThrowOnAssign`, `ThrowOnAssign()`, `StressFrame`, `frameChecksum()`, `new()`, `buf()`, `Pair`, `PodState` |
| `tests/util/test_triple_buffer.cpp` | Testy TripleBuffer: zakladni operace, latest-wins, SPSC stress 1M, vyjimky, zarovnani, 0 alokaci. | util | – | `countedAlloc()`, `countedAlignedAlloc()`, `alignedFree()`, `AllocationCounter`, `NonDefault`, `ThrowOnAssign`, `ThrowOnAssign()`, `StressFrame`, `frameChecksum()`, `new()`, `buf()`, `Pair`, `PodState` |
| `tests/util/test_triple_buffer.cpp` | Testy TripleBuffer: zakladni operace, latest-wins, SPSC stress 1M, vyjimky, zarovnani, 0 alokaci. | util | – | `countedAlloc()`, `countedAlignedAlloc()`, `alignedFree()`, `AllocationCounter`, `NonDefault`, `ThrowOnAssign`, `ThrowOnAssign()`, `StressFrame`, `frameChecksum()`, `new()`, `buf()`, `Pair`, `PodState` |
| `tests/util/test_utf8_path.cpp` | Test prevodu cest UTF-8: znaky mimo ASCII, zapis a cteni souboru v takove slozce. | util | – | `temp()`, `in()` |
| `tests/util/util_test_dir.h` | Docasna slozka pro testy: jedinecna pro proces i volani, po testu se smaze. | – | – | `processId()`, `_getpid()`, `TempDir`, `TempDir()`, `setEnv()` |
