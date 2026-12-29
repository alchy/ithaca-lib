# Mapa kódu – ithaca-lib: `core-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_core_tests["core-tests"]
        n_tests_core_c_buffer_check_c["<b>c_buffer_check.c</b><br/>ithaca_c_buffer_check()"]:::c51
        n_tests_core_example_core_cpp["<b>example_core.cpp</b><br/>parsePort()<br/>checkLibraryVersion()<br/>ithaca::okStatus()<br/>describePort()"]:::c51
        n_tests_core_test_base32_cpp["<b>test_base32.cpp</b><br/>base32Error()<br/>crockfordError()"]:::c51
        n_tests_core_test_base45_cpp["<b>test_base45.cpp</b><br/>decodeError()"]:::c51
        n_tests_core_test_c_abi_guard_cpp["<b>test_c_abi_guard.cpp</b><br/>deep()"]:::c51
        n_tests_core_test_c_buffer_cpp["<b>test_c_buffer.cpp</b>"]:::c51
        n_tests_core_test_jni_raii_cpp["<b>test_jni_raii.cpp</b><br/>MockByteArray<br/>MockString<br/>JNIEnv<br/>GetByteArrayRegion()<br/>SetByteArrayRegion()<br/>NewByteArray()<br/>GetStringUTFRegion()<br/>GetStringUTFChars()<br/>… +6"]:::c51
        n_tests_core_test_result_cpp["<b>test_result.cpp</b><br/>divide()<br/>checkPositive()<br/>ithaca::okStatus()<br/>r()"]:::c51
        n_tests_core_test_version_cpp["<b>test_version.cpp</b>"]:::c51
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_base32_h["base32.h"]:::c50
        n_include_ithaca_core_base45_h["base45.h"]:::c50
        n_include_ithaca_core_c_abi_guard_h["c_abi_guard.h"]:::c50
        n_include_ithaca_core_c_buffer_h["c_buffer.h"]:::c50
        n_include_ithaca_core_jni_raii_h["jni_raii.h"]:::c50
        n_include_ithaca_core_result_h["result.h"]:::c50
        n_include_ithaca_core_version_h["version.h"]:::c50
    end
    n_tests_core_c_buffer_check_c --> n_include_ithaca_core_c_buffer_h
    n_tests_core_example_core_cpp --> n_include_ithaca_core_result_h
    n_tests_core_example_core_cpp --> n_include_ithaca_core_version_h
    n_tests_core_test_base32_cpp --> n_include_ithaca_core_base32_h
    n_tests_core_test_base32_cpp --> n_include_ithaca_core_result_h
    n_tests_core_test_base45_cpp --> n_include_ithaca_core_base45_h
    n_tests_core_test_base45_cpp --> n_include_ithaca_core_result_h
    n_tests_core_test_c_abi_guard_cpp --> n_include_ithaca_core_c_abi_guard_h
    n_tests_core_test_c_buffer_cpp --> n_include_ithaca_core_c_buffer_h
    n_tests_core_test_c_buffer_cpp --> n_include_ithaca_core_result_h
    n_tests_core_test_jni_raii_cpp --> n_include_ithaca_core_c_buffer_h
    n_tests_core_test_jni_raii_cpp --> n_include_ithaca_core_jni_raii_h
    n_tests_core_test_result_cpp --> n_include_ithaca_core_result_h
    n_tests_core_test_version_cpp --> n_include_ithaca_core_version_h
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
| `tests/core/c_buffer_check.c` | Overeni, ze hlavicka core/c_buffer.h jde prelozit cistym C (bez ap_c.h) a ze kody AP_* maji ocekavane hodnoty. | core | – | `ithaca_c_buffer_check()` |
| `tests/core/example_core.cpp` | Prekladany priklad ze stranky docs/api/core.md (kod mezi znackami je v dokumentaci). | core | – | `parsePort()`, `checkLibraryVersion()`, `ithaca::okStatus()`, `describePort()` |
| `tests/core/test_base32.cpp` | Test Base32 (vektory RFC 4648, kap. 10) a Crockford Base32 (abeceda a aliasy podle specifikace): kodovani, striktni dekodovani a negativni pripady. | core | – | `base32Error()`, `crockfordError()` |
| `tests/core/test_base45.cpp` | Test Base45: vektory RFC 9285 (kap. 4.3 a 4.4), meze z kap. 6 ("FGW" platne, "GGW" ne) a negativni pripady. | core | – | `decodeError()` |
| `tests/core/test_c_abi_guard.cpp` | Test c_abi_guard.h: wipeMemory/wipeString, hex prevody, checkJsonDepthLimit a guardedCAbiCall bez nlohmann/json. | core | – | `deep()` |
| `tests/core/test_c_buffer.cpp` | Test hlavicky core/c_buffer.h: preklad cistym C, shoda AP_* s ErrorCode, plneni a uvolneni bufferu s nulovanim. | core | – | – |
| `tests/core/test_jni_raii.cpp` | Test core/jni_raii.h s minimalnim mockem JavaVM/JNIEnv (bez zavislosti na Android NDK nebo JDK). | core | – | `MockByteArray`, `MockString`, `JNIEnv`, `GetByteArrayRegion()`, `SetByteArrayRegion()`, `NewByteArray()`, `GetStringUTFRegion()`, `GetStringUTFChars()`, `ReleaseStringUTFChars()`, `JavaVM`, `GetEnv()`, `AttachCurrentThread()`, `DetachCurrentThread()`, `countingBufferFree()` |
| `tests/core/test_result.cpp` | Test Result<T>, Status a pomocnych funkci pro chyby. | core | – | `divide()`, `checkPositive()`, `ithaca::okStatus()`, `r()` |
| `tests/core/test_version.cpp` | Test verze knihovny: retezec odpovida makrum i cislum z funkci. | core | – | – |
