# Mapa kódu – ithaca-lib: `artifact`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_artifact["artifact"]
        n_include_ithaca_artifact_artifact_h["<b>artifact.h</b><br/>ArtifactType<br/>InputRef<br/>FileRef<br/>Producer<br/>Header<br/>parseHeader()<br/>headerToJson()<br/>contentFingerprint()<br/>… +14"]:::c26
        n_include_ithaca_artifact_inspect_h["<b>inspect.h</b><br/>summarizeJson()<br/>describe()<br/>runCli()"]:::c26
        n_include_ithaca_artifact_throttled_writer_h["<b>throttled_writer.h</b><br/>ThrottledWriter<br/>offer()<br/>tick()<br/>flush()<br/>flushFinal()<br/>writeNow()<br/>due()"]:::c26
        n_include_ithaca_artifact_watcher_h["<b>watcher.h</b><br/>FolderWatch<br/>matchesPattern()<br/>Change<br/>Watcher<br/>watch()<br/>watchFolder()<br/>unwatchFolder()<br/>unwatch()<br/>… +7"]:::c26
        n_src_artifact_artifact_cpp["<b>artifact.cpp</b><br/>baseName()<br/>isSafeName()<br/>isSafeExtension()<br/>isPlainFileName()<br/>revisionFromFileName()<br/>folderOf()<br/>findFile()<br/>fileOnDisk()<br/>… +29"]:::c26
        n_src_artifact_inspect_cpp["<b>inspect.cpp</b><br/>summarizeJson()<br/>describe()<br/>runCli()"]:::c26
        n_src_artifact_throttled_writer_cpp["<b>throttled_writer.cpp</b><br/>steadyNowMs()<br/>ThrottledWriter::due()<br/>ThrottledWriter::writeNow()<br/>okStatus()<br/>ThrottledWriter::offer()<br/>tick()<br/>ThrottledWriter::tick()<br/>flush()<br/>… +3"]:::c26
        n_src_artifact_watcher_cpp["<b>watcher.cpp</b><br/>steadyNowMs()<br/>listMatching()<br/>matchesPattern()<br/>vfs_()<br/>Watcher::watch()<br/>Watcher::watchFolder()<br/>Watcher::unwatchFolder()<br/>lock()<br/>… +8"]:::c26
    end
    subgraph n_sg_artifact_tests["artifact-tests"]
        n_tests_artifact_bench_codecs_cpp["bench_codecs.cpp"]:::c29
        n_tests_artifact_cross_peer_cpp["cross_peer.cpp"]:::c29
        n_tests_artifact_example_artifact_cpp["example_artifact.cpp"]:::c29
        n_tests_artifact_fixture_set_h["fixture_set.h"]:::c29
        n_tests_artifact_test_concurrency_cpp["test_concurrency.cpp"]:::c29
        n_tests_artifact_test_fixtures_cpp["test_fixtures.cpp"]:::c29
        n_tests_artifact_test_header_cpp["test_header.cpp"]:::c29
        n_tests_artifact_test_inspect_cpp["test_inspect.cpp"]:::c29
        n_tests_artifact_test_large_cpp["test_large.cpp"]:::c29
        n_tests_artifact_test_throttled_writer_cpp["test_throttled_writer.cpp"]:::c29
        n_tests_artifact_test_watcher_cpp["test_watcher.cpp"]:::c29
        n_tests_artifact_test_write_cpp["test_write.cpp"]:::c29
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
        n_include_ithaca_core_version_h["version.h"]:::c50
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_steps_count_step_cpp["count_step.cpp"]:::c57
        n_examples_hello_steps_report_step_cpp["report_step.cpp"]:::c57
        n_examples_ithaca_artifact_main_cpp["main.cpp"]:::c57
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_hash_h["hash.h"]:::c69
        n_include_ithaca_io_json_file_h["json_file.h"]:::c69
        n_include_ithaca_io_ndarray_h["ndarray.h"]:::c69
        n_include_ithaca_io_vfs_h["vfs.h"]:::c69
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c71
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_step_conformance_h["step_conformance.h"]:::c92
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_crc32_h["crc32.h"]:::c97
        n_include_ithaca_util_iso_time_h["iso_time.h"]:::c97
    end
    subgraph n_sg_workflow["workflow"]
        n_include_ithaca_workflow_artifact_service_h["artifact_service.h"]:::c105
        n_include_ithaca_workflow_session_h["session.h"]:::c105
        n_include_ithaca_workflow_state_h["state.h"]:::c105
        n_include_ithaca_workflow_step_h["step.h"]:::c105
        n_src_workflow_cli_cpp["cli.cpp"]:::c105
    end
    subgraph n_sg_workflow_tests["workflow-tests"]
        n_tests_workflow_example_workflow_cpp["example_workflow.cpp"]:::c106
        n_tests_workflow_test_artifact_service_cpp["test_artifact_service.cpp"]:::c106
        n_tests_workflow_test_cli_cpp["test_cli.cpp"]:::c106
        n_tests_workflow_test_conformance_cpp["test_conformance.cpp"]:::c106
        n_tests_workflow_test_session_cpp["test_session.cpp"]:::c106
        n_tests_workflow_test_state_cpp["test_state.cpp"]:::c106
        n_tests_workflow_workflow_test_steps_h["workflow_test_steps.h"]:::c106
    end
    n_examples_hello_steps_count_step_cpp --> n_include_ithaca_artifact_artifact_h
    n_examples_hello_steps_report_step_cpp --> n_include_ithaca_artifact_artifact_h
    n_examples_hello_steps_report_step_cpp --> n_include_ithaca_artifact_watcher_h
    n_examples_ithaca_artifact_main_cpp --> n_include_ithaca_artifact_inspect_h
    n_include_ithaca_artifact_artifact_h --> n_include_ithaca_core_result_h
    n_include_ithaca_artifact_artifact_h --> n_include_ithaca_io_json_file_h
    n_include_ithaca_artifact_artifact_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_artifact_inspect_h --> n_include_ithaca_core_result_h
    n_include_ithaca_artifact_inspect_h --> n_include_ithaca_io_json_file_h
    n_include_ithaca_artifact_inspect_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_artifact_throttled_writer_h --> n_include_ithaca_artifact_artifact_h
    n_include_ithaca_artifact_watcher_h --> n_include_ithaca_artifact_artifact_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_artifact_artifact_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_artifact_watcher_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_artifact_artifact_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_artifact_throttled_writer_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_artifact_watcher_h
    n_include_ithaca_workflow_state_h --> n_include_ithaca_artifact_artifact_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_artifact_artifact_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_artifact_watcher_h
    n_src_artifact_artifact_cpp --> n_include_ithaca_artifact_artifact_h
    n_src_artifact_artifact_cpp --> n_include_ithaca_core_version_h
    n_src_artifact_artifact_cpp --> n_include_ithaca_io_hash_h
    n_src_artifact_artifact_cpp --> n_include_ithaca_util_crc32_h
    n_src_artifact_artifact_cpp --> n_include_ithaca_util_iso_time_h
    n_src_artifact_inspect_cpp --> n_include_ithaca_artifact_artifact_h
    n_src_artifact_inspect_cpp --> n_include_ithaca_artifact_inspect_h
    n_src_artifact_inspect_cpp --> n_include_ithaca_io_hash_h
    n_src_artifact_inspect_cpp --> n_include_ithaca_io_ndarray_h
    n_src_artifact_throttled_writer_cpp --> n_include_ithaca_artifact_throttled_writer_h
    n_src_artifact_throttled_writer_cpp --> n_include_ithaca_log_log_h
    n_src_artifact_watcher_cpp --> n_include_ithaca_artifact_watcher_h
    n_src_workflow_cli_cpp --> n_include_ithaca_artifact_watcher_h
    n_tests_artifact_bench_codecs_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_cross_peer_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_artifact_throttled_writer_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_artifact_watcher_h
    n_tests_artifact_fixture_set_h --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_concurrency_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_concurrency_cpp --> n_include_ithaca_artifact_watcher_h
    n_tests_artifact_test_fixtures_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_fixtures_cpp --> n_include_ithaca_artifact_inspect_h
    n_tests_artifact_test_header_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_inspect_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_inspect_cpp --> n_include_ithaca_artifact_inspect_h
    n_tests_artifact_test_large_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_throttled_writer_cpp --> n_include_ithaca_artifact_throttled_writer_h
    n_tests_artifact_test_watcher_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_artifact_test_watcher_cpp --> n_include_ithaca_artifact_watcher_h
    n_tests_artifact_test_write_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_test_artifact_service_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_test_artifact_service_cpp --> n_include_ithaca_artifact_watcher_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_test_conformance_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_test_session_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_test_state_cpp --> n_include_ithaca_artifact_artifact_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_artifact_artifact_h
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
| `include/ithaca/artifact/artifact.h` | Normalizovany soubor mezi moduly: mala hlavicka JSON + prilohy, atomicky zapis, konzistentni cteni. | core, io | worker | `ArtifactType`, `InputRef`, `FileRef`, `Producer`, `Header`, `parseHeader()`, `headerToJson()`, `contentFingerprint()`, `readHeader()`, `checkType()`, `Attachment`, `OpenFile`, `Snapshot`, `find()`, `open()`, `validate()`, `Freshness`, `CurrentInput`, `freshness()`, `makeInputRef()`, `stateName()`, `freshnessName()` |
| `include/ithaca/artifact/inspect.h` | Citelny vypis artefaktu (hlavicka + shrnuti priloh) a logika nastroje prikazove radky ithaca-artifact. | core, io | worker | `summarizeJson()`, `describe()`, `runCli()` |
| `include/ithaca/artifact/throttled_writer.h` | Omezeni cetnosti prubezneho zapisu artefaktu: nejvys jednou za interval, posledni stav se zapise vzdy. | – | worker | `ThrottledWriter`, `offer()`, `tick()`, `flush()`, `flushFinal()`, `writeNow()`, `due()` |
| `include/ithaca/artifact/watcher.h` | Sledovani zmen artefaktu: pracovni vlakno se pta na hlavicky, GUI si zmeny jen vyzveda. | – | any | `FolderWatch`, `matchesPattern()`, `Change`, `Watcher`, `watch()`, `watchFolder()`, `unwatchFolder()`, `unwatch()`, `poll()`, `scanNow()`, `Watched`, `scanFolders()`, `scanPath()`, `threadMain()`, `pushLocked()` |
| `src/artifact/artifact.cpp` | Hlavicka artefaktu (rozbor, zapis), atomicky zapis revize s prilohami, konzistentni cteni, kontrola. | core, io, util | worker | `baseName()`, `isSafeName()`, `isSafeExtension()`, `isPlainFileName()`, `revisionFromFileName()`, `folderOf()`, `findFile()`, `fileOnDisk()`, `FingerprintWriter`, `write()`, `writeAt()`, `commit()`, `fingerprint()`, `readString()`, `okStatus()`, `readUnsigned()`, `readInt()`, `readObjectArray()`, `parseHeaderJson()`, `contentFingerprint()`, `parseHeader()`, `headerToJson()`, `headerText()`, `readHeader()`, `checkType()`, `jsonAttachment()`, `bytesAttachment()`, `Snapshot::find()`, `open()`, `makeError()`, `readAttachmentBytes()`, `bytes()`, `readJsonAttachment()`, `validate()`, `freshness()`, `makeInputRef()`, `freshnessName()` |
| `src/artifact/inspect.cpp` | Shrnuti obsahu artefaktu pro cloveka a prikazy dump / header / verify. | io | worker | `summarizeJson()`, `describe()`, `runCli()` |
| `src/artifact/throttled_writer.cpp` | ThrottledWriter: zapis artefaktu nejvys jednou za interval, s odlozenim posledniho stavu. | log | worker | `steadyNowMs()`, `ThrottledWriter::due()`, `ThrottledWriter::writeNow()`, `okStatus()`, `ThrottledWriter::offer()`, `tick()`, `ThrottledWriter::tick()`, `flush()`, `ThrottledWriter::flush()`, `ThrottledWriter::flushFinal()`, `writeNow()` |
| `src/artifact/watcher.cpp` | Watcher: pracovni vlakno cte hlavicky sledovanych artefaktu a zmeny radi do fronty. | – | worker | `steadyNowMs()`, `listMatching()`, `matchesPattern()`, `vfs_()`, `Watcher::watch()`, `Watcher::watchFolder()`, `Watcher::unwatchFolder()`, `lock()`, `Watcher::scanFolders()`, `Watcher::unwatch()`, `Watcher::poll()`, `Watcher::pushLocked()`, `Watcher::scanNow()`, `scan_lock()`, `Watcher::scanPath()`, `Watcher::threadMain()` |
