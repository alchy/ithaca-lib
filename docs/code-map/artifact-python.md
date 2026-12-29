# Mapa kódu – ithaca-lib: `artifact-python`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_artifact_python["artifact-python"]
        n_python_ithaca_artifact___init___py["<b>__init__.py</b>"]:::c27
        n_python_ithaca_artifact___main___py["<b>__main__.py</b>"]:::c27
        n_python_ithaca_artifact_arrays_py["<b>arrays.py</b><br/>array_to_json()<br/>is_array_json()<br/>array_from_json()<br/>decode_arrays()"]:::c27
        n_python_ithaca_artifact_canonical_py["<b>canonical.py</b><br/>hash_hex()<br/>hash_bytes()<br/>crc_of_file()<br/>hash_file()<br/>canonical_number()<br/>_quoted()<br/>normalize_json()<br/>_append()<br/>… +2"]:::c27
        n_python_ithaca_artifact_describe_py["<b>describe.py</b><br/>summarize_json()<br/>_codec_name()<br/>describe()<br/>run_cli()"]:::c27
        n_python_ithaca_artifact_errors_py["<b>errors.py</b><br/>ArtifactError"]:::c27
        n_python_ithaca_artifact_header_py["<b>header.py</b><br/>Producer<br/>InputRef<br/>FileRef<br/>Header<br/>find_file()<br/>_format_error()<br/>_reject_constant()<br/>_parse_float()<br/>… +16"]:::c27
        n_python_ithaca_artifact_msgpack_codec_py["<b>msgpack_codec.py</b><br/>_pack_float()<br/>_container_header()<br/>_bin_header()<br/>_pack()<br/>pack()<br/>packb()<br/>unpackb()"]:::c27
        n_python_ithaca_artifact_store_py["<b>store.py</b><br/>_base_name()<br/>_revision_from_file_name()<br/>_folder_of()<br/>_file_on_disk()<br/>_replace()<br/>_remove_quietly()<br/>_now_iso()<br/>_FingerprintWriter<br/>… +15"]:::c27
        n_python_ithaca_artifact_throttled_writer_py["<b>throttled_writer.py</b><br/>_steady_now_ms()<br/>ThrottledWriter<br/>pending()<br/>_due()<br/>_write_now()<br/>offer()<br/>tick()<br/>flush()<br/>… +1"]:::c27
        n_python_ithaca_artifact_watcher_py["<b>watcher.py</b><br/>Change<br/>_Watched<br/>_steady_now_ms()<br/>Watcher<br/>close()<br/>watch()<br/>unwatch()<br/>poll()<br/>… +4"]:::c27
    end
    subgraph n_sg_artifact_python_tests["artifact-python-tests"]
        n_python_tests_cross_peer_py["cross_peer.py"]:::c28
        n_python_tests_fixture_set_py["fixture_set.py"]:::c28
        n_python_tests_test_arrays_msgpack_py["test_arrays_msgpack.py"]:::c28
        n_python_tests_test_canonical_py["test_canonical.py"]:::c28
        n_python_tests_test_docs_example_py["test_docs_example.py"]:::c28
        n_python_tests_test_fixtures_py["test_fixtures.py"]:::c28
        n_python_tests_test_header_py["test_header.py"]:::c28
        n_python_tests_test_store_py["test_store.py"]:::c28
        n_python_tests_test_throttled_watcher_py["test_throttled_watcher.py"]:::c28
    end
    n_python_ithaca_artifact___init___py --> n_python_ithaca_artifact_arrays_py
    n_python_ithaca_artifact___init___py --> n_python_ithaca_artifact_canonical_py
    n_python_ithaca_artifact___init___py --> n_python_ithaca_artifact_describe_py
    n_python_ithaca_artifact___init___py --> n_python_ithaca_artifact_errors_py
    n_python_ithaca_artifact___init___py --> n_python_ithaca_artifact_header_py
    n_python_ithaca_artifact___init___py --> n_python_ithaca_artifact_msgpack_codec_py
    n_python_ithaca_artifact___init___py --> n_python_ithaca_artifact_store_py
    n_python_ithaca_artifact___init___py --> n_python_ithaca_artifact_throttled_writer_py
    n_python_ithaca_artifact___init___py --> n_python_ithaca_artifact_watcher_py
    n_python_ithaca_artifact___main___py --> n_python_ithaca_artifact_describe_py
    n_python_ithaca_artifact_arrays_py --> n_python_ithaca_artifact_errors_py
    n_python_ithaca_artifact_canonical_py --> n_python_ithaca_artifact_errors_py
    n_python_ithaca_artifact_describe_py --> n_python_ithaca_artifact_arrays_py
    n_python_ithaca_artifact_describe_py --> n_python_ithaca_artifact_canonical_py
    n_python_ithaca_artifact_describe_py --> n_python_ithaca_artifact_errors_py
    n_python_ithaca_artifact_describe_py --> n_python_ithaca_artifact_header_py
    n_python_ithaca_artifact_describe_py --> n_python_ithaca_artifact_store_py
    n_python_ithaca_artifact_header_py --> n_python_ithaca_artifact_canonical_py
    n_python_ithaca_artifact_header_py --> n_python_ithaca_artifact_errors_py
    n_python_ithaca_artifact_msgpack_codec_py --> n_python_ithaca_artifact_arrays_py
    n_python_ithaca_artifact_msgpack_codec_py --> n_python_ithaca_artifact_canonical_py
    n_python_ithaca_artifact_msgpack_codec_py --> n_python_ithaca_artifact_errors_py
    n_python_ithaca_artifact_store_py --> n_python_ithaca_artifact_arrays_py
    n_python_ithaca_artifact_store_py --> n_python_ithaca_artifact_canonical_py
    n_python_ithaca_artifact_store_py --> n_python_ithaca_artifact_errors_py
    n_python_ithaca_artifact_store_py --> n_python_ithaca_artifact_header_py
    n_python_ithaca_artifact_store_py --> n_python_ithaca_artifact_msgpack_codec_py
    n_python_ithaca_artifact_throttled_writer_py --> n_python_ithaca_artifact_header_py
    n_python_ithaca_artifact_throttled_writer_py --> n_python_ithaca_artifact_store_py
    n_python_ithaca_artifact_watcher_py --> n_python_ithaca_artifact_errors_py
    n_python_ithaca_artifact_watcher_py --> n_python_ithaca_artifact_header_py
    n_python_tests_cross_peer_py --> n_python_ithaca_artifact___init___py
    n_python_tests_fixture_set_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_arrays_msgpack_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_canonical_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_docs_example_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_fixtures_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_header_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_store_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_store_py --> n_python_ithaca_artifact_store_py
    n_python_tests_test_throttled_watcher_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_throttled_watcher_py --> n_python_ithaca_artifact_throttled_writer_py
    n_python_tests_test_throttled_watcher_py --> n_python_ithaca_artifact_watcher_py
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
| `python/ithaca_artifact/__init__.py` | Verejne rozhrani modulu ithaca_artifact: hlavicka, atomicky zapis, konzistentni cteni, ThrottledWriter, Watcher, pole numpy. | – | – | – |
| `python/ithaca_artifact/__main__.py` | Vstupni bod prikazove radky modulu ithaca_artifact (tenky obal nad describe.run_cli). | – | – | – |
| `python/ithaca_artifact/arrays.py` | Prevod pole numpy na objekt {dtype, shape, data} s binarnim blokem a zpet (stejny tvar jako io/ndarray.h v C++). | – | – | `array_to_json()`, `is_array_json()`, `array_from_json()`, `decode_arrays()` |
| `python/ithaca_artifact/canonical.py` | Otisk CRC-32 (8 hexadecimalnich znaku) a kanonicky text JSON - stejne bajty jako io/hash.h v C++. | – | – | `hash_hex()`, `hash_bytes()`, `crc_of_file()`, `hash_file()`, `canonical_number()`, `_quoted()`, `normalize_json()`, `_append()`, `canonical_json()`, `hash_json()` |
| `python/ithaca_artifact/describe.py` | Shrnuti obsahu artefaktu pro cloveka a prikazy dump / header / verify se stejnym vystupem jako nastroj ithaca-artifact v C++. | – | – | `summarize_json()`, `_codec_name()`, `describe()`, `run_cli()` |
| `python/ithaca_artifact/errors.py` | Vyjimka ArtifactError s kodem chyby stejnym jako ithaca::ErrorCode v C++. | – | – | `ArtifactError` |
| `python/ithaca_artifact/header.py` | Hlavicka artefaktu: datove typy, rozbor a zapis textu, otisk obsahu, kontrola formatu, aktualnost vuci vstupum. | – | – | `Producer`, `InputRef`, `FileRef`, `Header`, `find_file()`, `_format_error()`, `_reject_constant()`, `_parse_float()`, `_parse_int()`, `_read_string()`, `_read_unsigned()`, `_read_int()`, `_read_object_array()`, `_is_plain_file_name()`, `parse_header()`, `header_to_json()`, `header_text()`, `content_fingerprint()`, `open_for_reading()`, `read_header()`, `check_type()`, `make_input_ref()`, `freshness()`, `normalized_data()` |
| `python/ithaca_artifact/msgpack_codec.py` | Zapis hodnoty do MessagePacku presne tak, jak ho zapise C++ (nlohmann/json), a cteni prilohy. | – | – | `_pack_float()`, `_container_header()`, `_bin_header()`, `_pack()`, `pack()`, `packb()`, `unpackb()` |
| `python/ithaca_artifact/store.py` | Zapis revize artefaktu s prilohami (stejne poradi a pravidla jako C++), konzistentni cteni a uplna kontrola otisku. | – | – | `_base_name()`, `_revision_from_file_name()`, `_folder_of()`, `_file_on_disk()`, `_replace()`, `_remove_quietly()`, `_now_iso()`, `_FingerprintWriter`, `write()`, `Attachment`, `json_attachment()`, `bytes_attachment()`, `write_bytes()`, `write()`, `OpenFile`, `Snapshot`, `find()`, `close()`, `open_artifact()`, `_find_or_raise()`, `read_attachment_bytes()`, `read_json_attachment()`, `validate()` |
| `python/ithaca_artifact/throttled_writer.py` | ThrottledWriter: zapis artefaktu nejvys jednou za interval, posledni stav se zapise vzdy (jako v C++). | – | – | `_steady_now_ms()`, `ThrottledWriter`, `pending()`, `_due()`, `_write_now()`, `offer()`, `tick()`, `flush()`, `flush_final()` |
| `python/ithaca_artifact/watcher.py` | Watcher: pracovni vlakno se pta na hlavicky sledovanych artefaktu, volajici si zmeny jen vyzveda (jako v C++). | – | – | `Change`, `_Watched`, `_steady_now_ms()`, `Watcher`, `close()`, `watch()`, `unwatch()`, `poll()`, `scan_now()`, `_push()`, `_scan_path()`, `_thread_main()` |
