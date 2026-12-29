# Mapa kódu – ithaca-lib: `io-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_io_tests["io-tests"]
        n_tests_io_example_io_cpp["<b>example_io.cpp</b><br/>io::savePng()<br/>loadPoints()<br/>temp()"]:::c70
        n_tests_io_example_settings_cpp["<b>example_settings.cpp</b><br/>AppSettings<br/>recent()<br/>saveSettings()<br/>io::savePrefsFile()<br/>temp()"]:::c70
        n_tests_io_io_test_dir_h["<b>io_test_dir.h</b><br/>processId()<br/>_getpid()<br/>TempDir<br/>TempDir()"]:::c70
        n_tests_io_test_file_handle_cpp["<b>test_file_handle.cpp</b><br/>makePatternFile()<br/>out()<br/>dir()<br/>reader()<br/>foreign_reader()"]:::c70
        n_tests_io_test_flat_json_cpp["<b>test_flat_json.cpp</b>"]:::c70
        n_tests_io_test_hash_cpp["<b>test_hash.cpp</b><br/>setCommaLocale()<br/>random()"]:::c70
        n_tests_io_test_image_cpp["<b>test_image.cpp</b><br/>gradient()<br/>appendToVector()<br/>dir()"]:::c70
        n_tests_io_test_json_cpp["<b>test_json.cpp</b><br/>sampleDocument()<br/>values()"]:::c70
        n_tests_io_test_layered_config_cpp["<b>test_layered_config.cpp</b><br/>setEnv()"]:::c70
        n_tests_io_test_msgpack_reader_cpp["<b>test_msgpack_reader.cpp</b><br/>readDirect()<br/>io::readMsgpack()<br/>checkSameAsReference()<br/>sampleDocument()"]:::c70
        n_tests_io_test_prefs_cpp["<b>test_prefs.cpp</b><br/>dirsFor()<br/>dir()<br/>recent()<br/>read_back()<br/>none()"]:::c70
        n_tests_io_test_private_directory_cpp["<b>test_private_directory.cpp</b><br/>modeOf()<br/>dir()"]:::c70
        n_tests_io_test_private_file_cpp["<b>test_private_file.cpp</b><br/>dir()"]:::c70
        n_tests_io_test_private_file_read_shred_cpp["<b>test_private_file_read_shred.cpp</b><br/>writePlain()<br/>out()<br/>readPlain()<br/>in()<br/>std::string()<br/>dir()<br/>before()<br/>after_shred()"]:::c70
        n_tests_io_test_vfs_cpp["<b>test_vfs.cpp</b><br/>checkVfsContract()<br/>dir()"]:::c70
        n_tests_io_test_work_dir_cpp["<b>test_work_dir.cpp</b><br/>dir()"]:::c70
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_file_handle_h["file_handle.h"]:::c69
        n_include_ithaca_io_flat_json_h["flat_json.h"]:::c69
        n_include_ithaca_io_hash_h["hash.h"]:::c69
        n_include_ithaca_io_image_h["image.h"]:::c69
        n_include_ithaca_io_json_file_h["json_file.h"]:::c69
        n_include_ithaca_io_layered_config_h["layered_config.h"]:::c69
        n_include_ithaca_io_mem_vfs_h["mem_vfs.h"]:::c69
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c69
        n_include_ithaca_io_ndarray_h["ndarray.h"]:::c69
        n_include_ithaca_io_prefs_h["prefs.h"]:::c69
        n_include_ithaca_io_private_file_h["private_file.h"]:::c69
        n_include_ithaca_io_vfs_h["vfs.h"]:::c69
        n_include_ithaca_io_work_dir_h["work_dir.h"]:::c69
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c97
    end
    n_tests_io_example_io_cpp --> n_include_ithaca_core_result_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_image_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_json_file_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_vfs_h
    n_tests_io_example_io_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_core_result_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_flat_json_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_layered_config_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_prefs_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_vfs_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_work_dir_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_util_config_dir_h
    n_tests_io_example_settings_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_test_file_handle_cpp --> n_include_ithaca_io_file_handle_h
    n_tests_io_test_file_handle_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_test_flat_json_cpp --> n_include_ithaca_io_flat_json_h
    n_tests_io_test_flat_json_cpp --> n_include_ithaca_io_json_file_h
    n_tests_io_test_flat_json_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_hash_cpp --> n_include_ithaca_io_hash_h
    n_tests_io_test_hash_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_image_cpp --> n_include_ithaca_io_image_h
    n_tests_io_test_image_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_image_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_image_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_test_json_cpp --> n_include_ithaca_io_json_file_h
    n_tests_io_test_json_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_json_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_io_test_layered_config_cpp --> n_include_ithaca_io_flat_json_h
    n_tests_io_test_layered_config_cpp --> n_include_ithaca_io_layered_config_h
    n_tests_io_test_layered_config_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_msgpack_reader_cpp --> n_include_ithaca_io_json_file_h
    n_tests_io_test_msgpack_reader_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_msgpack_reader_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_io_test_prefs_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_prefs_cpp --> n_include_ithaca_io_prefs_h
    n_tests_io_test_prefs_cpp --> n_include_ithaca_util_config_dir_h
    n_tests_io_test_prefs_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_test_private_directory_cpp --> n_include_ithaca_io_private_file_h
    n_tests_io_test_private_directory_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_test_private_file_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_private_file_cpp --> n_include_ithaca_io_private_file_h
    n_tests_io_test_private_file_cpp --> n_include_ithaca_io_vfs_h
    n_tests_io_test_private_file_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_test_private_file_read_shred_cpp --> n_include_ithaca_io_private_file_h
    n_tests_io_test_private_file_read_shred_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_test_vfs_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_vfs_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_vfs_cpp --> n_include_ithaca_io_vfs_h
    n_tests_io_test_vfs_cpp --> n_tests_io_io_test_dir_h
    n_tests_io_test_work_dir_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_work_dir_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_work_dir_cpp --> n_include_ithaca_io_work_dir_h
    n_tests_io_test_work_dir_cpp --> n_tests_io_io_test_dir_h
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
| `tests/io/example_io.cpp` | Prekladany priklad ze stranky docs/api/io.md (kod mezi znackami je v dokumentaci). | io, core | – | `io::savePng()`, `loadPoints()`, `temp()` |
| `tests/io/example_settings.cpp` | Prekladany priklad ze stranky docs/api/io.md: konfigurace, predvolby a pracovni slozka aplikace (kod mezi znackami je v dokumentaci). | io, core, util | – | `AppSettings`, `recent()`, `saveSettings()`, `io::savePrefsFile()`, `temp()` |
| `tests/io/io_test_dir.h` | Docasna slozka pro testy io: jedinecna pro proces i volani, po testu se smaze. | – | – | `processId()`, `_getpid()`, `TempDir`, `TempDir()` |
| `tests/io/test_file_handle.cpp` | Test IFileHandle: pozicovane cteni, soubeh vlaken, postupne cteni, soubor vetsi nez 4 GB. | io | – | `makePatternFile()`, `out()`, `dir()`, `reader()`, `foreign_reader()` |
| `tests/io/test_flat_json.cpp` | Test plocheho JSON: tolerantni cteni, escapovani, zapis v poradi pridani, atomicke ulozeni. | io | – | – |
| `tests/io/test_hash.cpp` | Test otisku (CRC-32 bloku a souboru) a kanonickeho JSON: zapis cisel, razeni klicu, nezavislost na jazyku systemu. | io | – | `setCommaLocale()`, `random()` |
| `tests/io/test_image.cpp` | Test obrazku: PNG tam a zpet ve trech formatech, dekodovani JPG, poskozena data, chyby. | io | – | `gradient()`, `appendToVector()`, `dir()` |
| `tests/io/test_json.cpp` | Test JSON: text tam a zpet, tri binarni kodeky, poskozena a zkracena data, ciselna pole. | io | – | `sampleDocument()`, `values()` |
| `tests/io/test_layered_config.cpp` | Test vrstvene konfigurace: poradi vrstev (vychozi, uzivatel, prostredi, prikazova radka), zapis uzivatelske vrstvy, cteni cisel. | io | – | `setEnv()` |
| `tests/io/test_msgpack_reader.cpp` | Test vlastni ctecky MessagePacku: stejny vysledek jako dekoder nlohmann/json pro vsechny tvary hodnot, kazde zkraceni a poskozeny vstup. | io | – | `readDirect()`, `io::readMsgpack()`, `checkSameAsReference()`, `sampleDocument()` |
| `tests/io/test_prefs.cpp` | Test predvoleb aplikace: soubor <app>.prefs.json ve spolecne slozce, vychozi hodnoty, seznam nedavnych polozek, dve aplikace vedle sebe. | io, util | – | `dirsFor()`, `dir()`, `recent()`, `read_back()`, `none()` |
| `tests/io/test_private_directory.cpp` | Test soukrome slozky (doplnek S19 bod 19): zalozeni 0700, zprisneni 0755 i se soukromymi soubory uvnitr, odmitnuti symlinku, souboru a prazdne cesty. | io | – | `modeOf()`, `dir()` |
| `tests/io/test_private_file.cpp` | Test souboru jen pro uzivatele (atomicky zapis, prava 0600 / ACL, kontrola prav) a vyhradniho zamku souboru. | io | – | `dir()` |
| `tests/io/test_private_file_read_shred.cpp` | Test cteni soukromeho souboru (fail-closed: prava 0600, vlastnik, symbolicky odkaz, mez velikosti) a prepsani se smazanim (shredFile: odkaz se nenasleduje, chybejici soubor). | io | – | `writePlain()`, `out()`, `readPlain()`, `in()`, `std::string()`, `dir()`, `before()`, `after_shred()` |
| `tests/io/test_vfs.cpp` | Test portu Vfs: nativni adapter i MemVfs proti stejnemu kontraktu, atomicky zapis, pomocne funkce. | io | – | `checkVfsContract()`, `dir()` |
| `tests/io/test_work_dir.cpp` | Test pracovni slozky nastroje: cesta, zalozeni se znackou, vycisteni jen oznacene slozky (na disku i v pameti). | io | – | `dir()` |
