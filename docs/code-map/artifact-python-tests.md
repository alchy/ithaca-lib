# Mapa kódu – ithaca-lib: `artifact-python-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_artifact_python_tests["artifact-python-tests"]
        n_python_tests_cross_peer_py["<b>cross_peer.py</b><br/>length_a()<br/>raw_text()<br/>write_round()<br/>run_writer()<br/>check_snapshot()<br/>run_reader()<br/>main()"]:::c28
        n_python_tests_cross_run_py["<b>cross_run.py</b><br/>peer_command()<br/>main()"]:::c28
        n_python_tests_fixture_set_py["<b>fixture_set.py</b><br/>producer()<br/>array2x3()<br/>fix_updated()<br/>write_scalars()<br/>arrays_body()<br/>write_arrays()<br/>write_multi()<br/>write_derived()<br/>… +1"]:::c28
        n_python_tests_make_fixtures_py["<b>make_fixtures.py</b><br/>differences()<br/>main()"]:::c28
        n_python_tests_run_with_python_py["<b>run_with_python.py</b><br/>candidates()<br/>required_packages()<br/>missing_packages()<br/>main()"]:::c28
        n_python_tests_test_arrays_msgpack_py["<b>test_arrays_msgpack.py</b><br/>ArraysTest<br/>test_every_dtype_round_trips()<br/>test_data_is_row_major_little_endian()<br/>test_empty_array_and_scalar()<br/>test_copy_gives_a_writable_array()<br/>test_errors()<br/>test_decode_arrays_walks_the_document()<br/>MsgpackTest<br/>… +8"]:::c28
        n_python_tests_test_canonical_py["<b>test_canonical.py</b><br/>CanonicalTest<br/>test_number_table()<br/>test_number_reads_back_to_the_same_value()<br/>test_json_one_line_and_sorted_by_utf8_bytes()<br/>test_json_string_escapes()<br/>test_json_indented()<br/>test_integers_at_64_bit_limits()<br/>test_numpy_scalars_become_plain_numbers()<br/>… +4"]:::c28
        n_python_tests_test_docs_example_py["<b>test_docs_example.py</b><br/>example_source()<br/>DocsExampleTest<br/>test_example_from_the_api_page_runs()"]:::c28
        n_python_tests_test_fixtures_py["<b>test_fixtures.py</b><br/>lf()<br/>run_python_cli()<br/>FixturesTest<br/>assert_same_folders()<br/>test_python_set_in_the_repository_matches_what_the_module_writes_today()<br/>test_cpp_set_is_byte_identical_to_the_python_set()<br/>test_python_validates_every_artifact_of_both_sets()<br/>test_header_values_written_by_cpp()<br/>… +6"]:::c28
        n_python_tests_test_header_py["<b>test_header.py</b><br/>text_of()<br/>HeaderTest<br/>assert_format_error()<br/>test_minimal_header()<br/>test_full_header_and_unknown_fields_are_ignored()<br/>test_unknown_header_schema_version_is_a_clear_error()<br/>test_missing_and_wrong_fields()<br/>test_every_truncation_is_a_format_error()<br/>… +7"]:::c28
        n_python_tests_test_store_py["<b>test_store.py</b><br/>step_header()<br/>points()<br/>StoreTest<br/>setUp()<br/>tearDown()<br/>names()<br/>test_round_trip_with_attachments()<br/>test_input_header_is_not_modified_and_can_be_reused()<br/>… +14"]:::c28
        n_python_tests_test_throttled_watcher_py["<b>test_throttled_watcher.py</b><br/>FakeClock<br/>make_counter()<br/>make()<br/>ThrottledWriterTest<br/>setUp()<br/>tearDown()<br/>test_default_interval_is_two_seconds()<br/>test_first_offer_writes_then_waits_for_the_interval()<br/>… +11"]:::c28
    end
    subgraph n_sg_artifact_python["artifact-python"]
        n_python_ithaca_artifact___init___py["__init__.py"]:::c27
        n_python_ithaca_artifact_store_py["store.py"]:::c27
        n_python_ithaca_artifact_throttled_writer_py["throttled_writer.py"]:::c27
        n_python_ithaca_artifact_watcher_py["watcher.py"]:::c27
    end
    n_python_tests_cross_peer_py --> n_python_ithaca_artifact___init___py
    n_python_tests_fixture_set_py --> n_python_ithaca_artifact___init___py
    n_python_tests_make_fixtures_py --> n_python_tests_fixture_set_py
    n_python_tests_test_arrays_msgpack_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_canonical_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_docs_example_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_fixtures_py --> n_python_ithaca_artifact___init___py
    n_python_tests_test_fixtures_py --> n_python_tests_fixture_set_py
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
| `python/tests/cross_peer.py` | Zapisovatel nebo ctenar artefaktu nad skutecnymi soubory pro krizovy test soubehu (druhou stranu dela C++). | artifact-python | – | `length_a()`, `raw_text()`, `write_round()`, `run_writer()`, `check_snapshot()`, `run_reader()`, `main()` |
| `python/tests/cross_run.py` | Spusti soucasne zapisovatele a ctenare artefaktu ve dvou procesech (C++ x Python) nad docasnou slozkou a vyhodnoti vysledek. | – | – | `peer_command()`, `main()` |
| `python/tests/fixture_set.py` | Zapise sadu testovacich artefaktu modulem ithaca_artifact; stejnou sadu zapisuje C++ (tests/artifact/fixture_set.h). | artifact-python | – | `producer()`, `array2x3()`, `fix_updated()`, `write_scalars()`, `arrays_body()`, `write_arrays()`, `write_multi()`, `write_derived()`, `generate()` |
| `python/tests/make_fixtures.py` | Prikazova radka: zapise sadu fixtures do slozky, nebo overi, ze slozka odpovida tomu, co modul zapise dnes. | – | – | `differences()`, `main()` |
| `python/tests/run_with_python.py` | Najde interpret s potrebnymi balicky (promenne ITHACA_PYTHON a ITHACA_PYTHON_REQUIRES) a spusti pod nim test; kdyz zadny neni, test se preskoci a vypise proc. | – | – | `candidates()`, `required_packages()`, `missing_packages()`, `main()` |
| `python/tests/test_arrays_msgpack.py` | Test prevodu pole numpy <-> {dtype, shape, data} a bajtove presneho zapisu MessagePacku (poradi klicu, sirky cisel). | artifact-python | – | `ArraysTest`, `test_every_dtype_round_trips()`, `test_data_is_row_major_little_endian()`, `test_empty_array_and_scalar()`, `test_copy_gives_a_writable_array()`, `test_errors()`, `test_decode_arrays_walks_the_document()`, `MsgpackTest`, `test_map_keys_are_sorted_by_utf8_bytes()`, `test_integer_widths()`, `test_float_is_32_bit_only_when_exact()`, `test_strings_bytes_and_containers()`, `test_numpy_array_is_stored_as_dtype_shape_data()`, `test_round_trip_and_errors()`, `test_nesting_limit_matches_the_cpp_reader()`, `test_large_block_is_written_without_a_copy()` |
| `python/tests/test_canonical.py` | Test kanonickeho zapisu cisel a JSON, otisku CRC-32 a prevodu hodnot na ciste typy JSON. | artifact-python | – | `CanonicalTest`, `test_number_table()`, `test_number_reads_back_to_the_same_value()`, `test_json_one_line_and_sorted_by_utf8_bytes()`, `test_json_string_escapes()`, `test_json_indented()`, `test_integers_at_64_bit_limits()`, `test_numpy_scalars_become_plain_numbers()`, `test_normalize_rejects_what_cpp_cannot_read()`, `test_non_finite_is_null_in_canonical_text()`, `test_hash()`, `test_hash_file()` |
| `python/tests/test_docs_example.py` | Vyjme priklad v Pythonu ze stranky docs/api/artifact.md a spusti ho, aby dokumentace odpovidala modulu. | artifact-python | – | `example_source()`, `DocsExampleTest`, `test_example_from_the_api_page_runs()` |
| `python/tests/test_fixtures.py` | Python cte sadu zapsanou C++, sada zapsana Pythonem odpovida dnesnimu modulu, obe sady jsou bajtove shodne a prikazova radka vypisuje totez co nastroj v C++. | artifact-python | – | `lf()`, `run_python_cli()`, `FixturesTest`, `assert_same_folders()`, `test_python_set_in_the_repository_matches_what_the_module_writes_today()`, `test_cpp_set_is_byte_identical_to_the_python_set()`, `test_python_validates_every_artifact_of_both_sets()`, `test_header_values_written_by_cpp()`, `test_attachment_written_by_cpp_all_dtypes_and_number_limits()`, `test_unchanged_attachments_keep_the_revision_they_were_written_in()`, `test_inputs_with_fingerprints()`, `test_command_line_prints_the_same_as_the_cpp_tool()`, `test_cpp_agrees_on_the_fingerprint_of_thousands_of_random_numbers()`, `test_command_line_runs_as_a_module()` |
| `python/tests/test_header.py` | Test rozboru hlavicky, chyb s jasnym textem (verze formatu, chybejici pole), otisku obsahu a aktualnosti. | artifact-python | – | `text_of()`, `HeaderTest`, `assert_format_error()`, `test_minimal_header()`, `test_full_header_and_unknown_fields_are_ignored()`, `test_unknown_header_schema_version_is_a_clear_error()`, `test_missing_and_wrong_fields()`, `test_every_truncation_is_a_format_error()`, `test_attachment_path_must_be_a_plain_file_name()`, `test_check_type_messages()`, `test_content_fingerprint_follows_the_specification()`, `test_header_text_round_trip_keeps_the_fingerprint()`, `test_integer_outside_64_bits_is_read_as_a_float_like_cpp()`, `test_freshness()`, `test_library_version_matches_the_cpp_header()` |
| `python/tests/test_store.py` | Test atomickeho zapisu (poradi, selhani, uklid, nezmenena priloha), konzistentniho cteni a uplne kontroly. | artifact-python | – | `step_header()`, `points()`, `StoreTest`, `setUp()`, `tearDown()`, `names()`, `test_round_trip_with_attachments()`, `test_input_header_is_not_modified_and_can_be_reused()`, `test_header_named_plain_json_and_bare_file_name()`, `test_write_order_attachments_then_header_then_cleanup()`, `test_failed_header_commit_keeps_the_previous_revision()`, `test_failed_attachment_keeps_the_previous_revision()`, `test_damaged_header_does_not_block_writing()`, `test_unchanged_attachment_is_not_rewritten()`, `test_same_content_key_skips_the_write_function()`, `test_invalid_arguments_are_rejected_before_anything_is_written()`, `test_numpy_scalars_in_data_are_stored_as_plain_numbers()`, `test_errors_of_reading()`, `test_validate_detects_damage()`, `test_validate_detects_a_changed_header()`, `test_reader_retries_when_the_writer_cleaned_up_its_revision()`, `test_open_snapshot_survives_later_writes()` |
| `python/tests/test_throttled_watcher.py` | Test omezeni cetnosti zapisu (falesne hodiny) a sledovani zmen (zmena, smazani, poskozeni, cteni jen pri zmene souboru). | artifact-python | – | `FakeClock`, `make_counter()`, `make()`, `ThrottledWriterTest`, `setUp()`, `tearDown()`, `test_default_interval_is_two_seconds()`, `test_first_offer_writes_then_waits_for_the_interval()`, `test_flush_and_flush_final()`, `test_failed_write_keeps_the_state_pending()`, `WatcherTest`, `write()`, `drain()`, `scan()`, `test_defaults()`, `test_update_remove_invalid()`, `test_header_is_read_only_when_the_file_changed()`, `test_worker_thread_reports_changes()`, `test_unwatch_drops_the_waiting_change()` |
