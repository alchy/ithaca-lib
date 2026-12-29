# Mapa kódu – ithaca-lib: `artifact-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_artifact_tests["artifact-tests"]
        n_tests_artifact_artifact_test_dir_h["<b>artifact_test_dir.h</b><br/>processId()<br/>_getpid()<br/>TempDir<br/>TempDir()"]:::c29
        n_tests_artifact_bench_codecs_cpp["<b>bench_codecs.cpp</b><br/>millisecondsOf()<br/>medianOfThree()<br/>randomArray()<br/>values()<br/>io::arrayToJson()<br/>makeMesh()<br/>makeLandmarks()<br/>makeCanvas()<br/>… +3"]:::c29
        n_tests_artifact_cross_peer_cpp["<b>cross_peer.cpp</b><br/>rawText()<br/>writeRound()<br/>values_a()<br/>values_b()<br/>runWriter()<br/>checkSnapshot()<br/>runReader()<br/>main()"]:::c29
        n_tests_artifact_example_artifact_cpp["<b>example_artifact.cpp</b><br/>TrackingState<br/>makeTrackingArtifact()<br/>trackingIteration()<br/>fitFromTracking()<br/>fitPump()<br/>fitFreshness()"]:::c29
        n_tests_artifact_fixture_set_h["<b>fixture_set.h</b><br/>headerNames()<br/>producer()<br/>array2x3()<br/>fixUpdated()<br/>ithaca::io::writeText()<br/>writeScalars()<br/>arraysBody()<br/>blob()<br/>… +5"]:::c29
        n_tests_artifact_make_fixtures_cpp["<b>make_fixtures.cpp</b><br/>main()"]:::c29
        n_tests_artifact_test_concurrency_cpp["<b>test_concurrency.cpp</b><br/>roundHeader()<br/>meshAttachment()<br/>values()<br/>artifact::jsonAttachment()<br/>canvasAttachment()<br/>artifact::bytesAttachment()<br/>Errors<br/>add()<br/>… +3"]:::c29
        n_tests_artifact_test_fixtures_cpp["<b>test_fixtures.cpp</b><br/>readFolder()<br/>checkSameFolders()<br/>arrayOf()<br/>dir()"]:::c29
        n_tests_artifact_test_header_cpp["<b>test_header.cpp</b><br/>headerWith()<br/>io::dumpJson()<br/>headerFor()"]:::c29
        n_tests_artifact_test_inspect_cpp["<b>test_inspect.cpp</b><br/>writeSample()<br/>vertices()<br/>triangles()"]:::c29
        n_tests_artifact_test_large_cpp["<b>test_large.cpp</b><br/>peakMemoryBytes()<br/>dir()"]:::c29
        n_tests_artifact_test_throttled_writer_cpp["<b>test_throttled_writer.cpp</b><br/>Service<br/>make()"]:::c29
        n_tests_artifact_test_watcher_cpp["<b>test_watcher.cpp</b><br/>stepHeader()<br/>drain()<br/>waitForChange()<br/>watcher()<br/>dir()<br/>CountingVfs<br/>openRead()<br/>vfs()<br/>… +1"]:::c29
        n_tests_artifact_test_write_cpp["<b>test_write.cpp</b><br/>eyeHeader()<br/>values()<br/>artifact::jsonAttachment()<br/>noteAttachment()<br/>artifact::bytesAttachment()<br/>filesIn()<br/>firstValue()<br/>InterleavingVfs<br/>… +2"]:::c29
    end
    subgraph n_sg_artifact["artifact"]
        n_include_ithaca_artifact_artifact_h["artifact.h"]:::c26
        n_include_ithaca_artifact_inspect_h["inspect.h"]:::c26
        n_include_ithaca_artifact_throttled_writer_h["throttled_writer.h"]:::c26
        n_include_ithaca_artifact_watcher_h["watcher.h"]:::c26
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_hash_h["hash.h"]:::c69
        n_include_ithaca_io_json_file_h["json_file.h"]:::c69
        n_include_ithaca_io_mem_vfs_h["mem_vfs.h"]:::c69
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c69
        n_include_ithaca_io_ndarray_h["ndarray.h"]:::c69
        n_include_ithaca_io_vfs_h["vfs.h"]:::c69
    end
    n_tests_artifact_bench_codecs_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_bench_codecs_cpp --> n_include_ithaca_io_json_file_h
    n_tests_artifact_bench_codecs_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_bench_codecs_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_bench_codecs_cpp --> n_tests_artifact_artifact_test_dir_h
    n_tests_artifact_cross_peer_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_cross_peer_cpp --> n_include_ithaca_io_hash_h
    n_tests_artifact_cross_peer_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_cross_peer_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_artifact_throttled_writer_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_artifact_watcher_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_core_result_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_fixture_set_h --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_fixture_set_h --> n_include_ithaca_core_result_h
    n_tests_artifact_fixture_set_h --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_fixture_set_h --> n_include_ithaca_io_vfs_h
    n_tests_artifact_make_fixtures_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_make_fixtures_cpp --> n_tests_artifact_fixture_set_h
    n_tests_artifact_test_concurrency_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_concurrency_cpp --> n_include_ithaca_artifact_watcher_h
    n_tests_artifact_test_concurrency_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_test_concurrency_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_test_concurrency_cpp --> n_tests_artifact_artifact_test_dir_h
    n_tests_artifact_test_fixtures_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_fixtures_cpp --> n_include_ithaca_artifact_inspect_h
    n_tests_artifact_test_fixtures_cpp --> n_include_ithaca_io_hash_h
    n_tests_artifact_test_fixtures_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_test_fixtures_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_test_fixtures_cpp --> n_tests_artifact_artifact_test_dir_h
    n_tests_artifact_test_fixtures_cpp --> n_tests_artifact_fixture_set_h
    n_tests_artifact_test_header_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_header_cpp --> n_include_ithaca_io_hash_h
    n_tests_artifact_test_header_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_test_inspect_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_inspect_cpp --> n_include_ithaca_artifact_inspect_h
    n_tests_artifact_test_inspect_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_test_inspect_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_test_large_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_large_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_test_large_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_test_large_cpp --> n_tests_artifact_artifact_test_dir_h
    n_tests_artifact_test_throttled_writer_cpp --> n_include_ithaca_artifact_throttled_writer_h
    n_tests_artifact_test_throttled_writer_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_test_watcher_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_watcher_cpp --> n_include_ithaca_artifact_watcher_h
    n_tests_artifact_test_watcher_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_test_watcher_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_test_watcher_cpp --> n_tests_artifact_artifact_test_dir_h
    n_tests_artifact_test_write_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_write_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_test_write_cpp --> n_include_ithaca_io_ndarray_h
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
| `tests/artifact/artifact_test_dir.h` | Docasna slozka pro testy artifact: jedinecna pro proces i volani, po testu se smaze. | – | – | `processId()`, `_getpid()`, `TempDir`, `TempDir()` |
| `tests/artifact/bench_codecs.cpp` | Mereni kodeku binarniho JSON (MessagePack, CBOR, BJData) na syntetickych datech: cas zapisu, cteni, velikost. | artifact, io | – | `millisecondsOf()`, `medianOfThree()`, `randomArray()`, `values()`, `io::arrayToJson()`, `makeMesh()`, `makeLandmarks()`, `makeCanvas()`, `Dataset`, `main()`, `dir()` |
| `tests/artifact/cross_peer.cpp` | Protejsek krizoveho testu soubehu v C++: zapisovatel nebo ctenar artefaktu nad skutecnymi soubory (druhou stranu dela Python). | artifact, io | – | `rawText()`, `writeRound()`, `values_a()`, `values_b()`, `runWriter()`, `checkSnapshot()`, `runReader()`, `main()` |
| `tests/artifact/example_artifact.cpp` | Prekladany priklad ze stranky docs/api/artifact.md (kod mezi znackami je v dokumentaci). | artifact, io, core | – | `TrackingState`, `makeTrackingArtifact()`, `trackingIteration()`, `fitFromTracking()`, `fitPump()`, `fitFreshness()` |
| `tests/artifact/fixture_set.h` | Spolecna sada testovacich artefaktu (fixtures) zapsana pres C++; stejnou sadu zapisuje python/tests/fixture_set.py. | artifact, core, io | – | `headerNames()`, `producer()`, `array2x3()`, `fixUpdated()`, `ithaca::io::writeText()`, `writeScalars()`, `arraysBody()`, `blob()`, `writeArrays()`, `writeMulti()`, `ithaca::okStatus()`, `writeDerived()`, `generate()` |
| `tests/artifact/make_fixtures.cpp` | Generator spolecnych testovacich souboru zapsanych C++: zapise sadu fixtures do zadane slozky. | io | – | `main()` |
| `tests/artifact/test_concurrency.cpp` | Test soubehu zapisovatele a ctenaru pres skutecne soubory: ctenar nikdy neprecte nekonzistentni stav. | artifact, io | – | `roundHeader()`, `meshAttachment()`, `values()`, `artifact::jsonAttachment()`, `canvasAttachment()`, `artifact::bytesAttachment()`, `Errors`, `add()`, `checkSnapshot()`, `dir()`, `watcher()` |
| `tests/artifact/test_fixtures.cpp` | Test spolecnych testovacich souboru: C++ cte sadu zapsanou Pythonem, sada zapsana C++ odpovida dnesnimu kodu a obe sady jsou bajtove shodne. | artifact, io | – | `readFolder()`, `checkSameFolders()`, `arrayOf()`, `dir()` |
| `tests/artifact/test_header.cpp` | Test hlavicky artefaktu: rozbor, povinna pole, poskozene a zkracene soubory, verze formatu, aktualnost. | artifact, io | – | `headerWith()`, `io::dumpJson()`, `headerFor()` |
| `tests/artifact/test_inspect.cpp` | Test vypisu artefaktu a logiky nastroje ithaca-artifact (dump, header, verify, chyby pouziti). | artifact, io | – | `writeSample()`, `vertices()`, `triangles()` |
| `tests/artifact/test_large.cpp` | Test velke prilohy: platno RGBA 4096 x 4096 (64 MiB) tam a zpet pres skutecny soubor s rozumnou pameti. | artifact, io | – | `peakMemoryBytes()`, `dir()` |
| `tests/artifact/test_throttled_writer.cpp` | Test ThrottledWriter s falesnymi hodinami: odstup zapisu, odlozeny posledni stav, final, chyby. | artifact, io | – | `Service`, `make()` |
| `tests/artifact/test_watcher.cpp` | Test Watcheru: zmena revize, smazani, poskozeny soubor, slouceni zmen, sledovani slozky podle vzoru jmena, pracovni vlakno nad skutecnymi soubory. | artifact, io | – | `stepHeader()`, `drain()`, `waitForChange()`, `watcher()`, `dir()`, `CountingVfs`, `openRead()`, `vfs()`, `CoarseTimeVfs` |
| `tests/artifact/test_write.cpp` | Test zapisu artefaktu: revize, poradi zapisu, selhani uprostred, uklid priloh, opakovane pouziti, kontrola otisku. | artifact, io | – | `eyeHeader()`, `values()`, `artifact::jsonAttachment()`, `noteAttachment()`, `artifact::bytesAttachment()`, `filesIn()`, `firstValue()`, `InterleavingVfs`, `openRead()`, `vfs()` |
