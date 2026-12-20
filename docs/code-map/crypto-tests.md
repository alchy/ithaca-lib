# Mapa kódu – ithaca-lib: `crypto-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_crypto_tests["crypto-tests"]
        n_tests_crypto_crypto_test_util_h["<b>crypto_test_util.h</b><br/>fromHex()<br/>toHex()<br/>bytesOf()"]:::c52
        n_tests_crypto_example_crypto_cpp["<b>example_crypto.cpp</b><br/>bytesOf()<br/>crypto::ByteView()<br/>Wrapped<br/>wrapFor()<br/>unwrap()"]:::c52
        n_tests_crypto_test_aead_cpp["<b>test_aead.cpp</b>"]:::c52
        n_tests_crypto_test_device_keys_cpp["<b>test_device_keys.cpp</b><br/>seededKeys()<br/>off_curve()"]:::c52
        n_tests_crypto_test_hash_cpp["<b>test_hash.cpp</b><br/>sha256Hex()<br/>toHex()<br/>hmacHex()"]:::c52
        n_tests_crypto_test_p256_cpp["<b>test_p256.cpp</b><br/>compressed()<br/>r_small()"]:::c52
        n_tests_crypto_test_platform_device_keys_cpp["<b>test_platform_device_keys.cpp</b><br/>uniqueToken()<br/>toHex()<br/>pathToUtf8()<br/>std::string()<br/>ScopedPdkTestProfile<br/>ScopedPdkTestProfile()<br/>envelopeFiles()<br/>prof_a()<br/>… +5"]:::c52
        n_tests_crypto_test_platform_secret_store_cpp["<b>test_platform_secret_store.cpp</b><br/>uniqueToken()<br/>toHex()<br/>ScopedSecretTestSlot<br/>ScopedSecretTestSlot()<br/>anyFileContainsSubsequence()<br/>slot()<br/>slot_a()<br/>slot_b()"]:::c52
        n_tests_crypto_test_secret_bytes_cpp["<b>test_secret_bytes.cpp</b><br/>zeros()<br/>secret()<br/>target()<br/>large()"]:::c52
        n_tests_crypto_test_x25519_cpp["<b>test_x25519.cpp</b>"]:::c52
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c49
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_aead_h["aead.h"]:::c51
        n_include_ithaca_crypto_device_keys_h["device_keys.h"]:::c51
        n_include_ithaca_crypto_hash_h["hash.h"]:::c51
        n_include_ithaca_crypto_p256_h["p256.h"]:::c51
        n_include_ithaca_crypto_platform_device_keys_h["platform_device_keys.h"]:::c51
        n_include_ithaca_crypto_platform_secret_store_h["platform_secret_store.h"]:::c51
        n_include_ithaca_crypto_random_h["random.h"]:::c51
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c51
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c51
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c51
    end
    n_tests_crypto_crypto_test_util_h --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_aead_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_device_keys_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_random_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_crypto_test_aead_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_aead_cpp --> n_include_ithaca_crypto_aead_h
    n_tests_crypto_test_aead_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_device_keys_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_crypto_test_device_keys_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_hash_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_hash_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_hash_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_p256_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_p256_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_test_p256_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_platform_device_keys_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_platform_device_keys_cpp --> n_include_ithaca_crypto_device_keys_h
    n_tests_crypto_test_platform_device_keys_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_test_platform_device_keys_cpp --> n_include_ithaca_crypto_platform_device_keys_h
    n_tests_crypto_test_platform_device_keys_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_tests_crypto_test_platform_device_keys_cpp --> n_include_ithaca_crypto_random_h
    n_tests_crypto_test_platform_device_keys_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_crypto_test_platform_device_keys_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_platform_secret_store_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_platform_secret_store_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_tests_crypto_test_platform_secret_store_cpp --> n_include_ithaca_crypto_random_h
    n_tests_crypto_test_platform_secret_store_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_crypto_test_platform_secret_store_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_crypto_random_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_crypto_test_secret_bytes_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_x25519_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_x25519_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_crypto_test_x25519_cpp --> n_tests_crypto_crypto_test_util_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `tests/crypto/crypto_test_util.h` | Pomocnici testu crypto: prevod hex <-> bajty a text -> bajty pro zname vektory. | crypto | – | `fromHex()`, `toHex()`, `bytesOf()` |
| `tests/crypto/example_crypto.cpp` | Prekladany priklad ze stranky docs/api/crypto.md: obaleni tajemstvi pro zarizeni a podpis. | crypto, core | – | `bytesOf()`, `crypto::ByteView()`, `Wrapped`, `wrapFor()`, `unwrap()` |
| `tests/crypto/test_aead.cpp` | Test AEAD: ChaCha20-Poly1305 (RFC 8439), AES-256-GCM (vektory NIST / McGrew-Viega), pozmenena data. | crypto, core | – | – |
| `tests/crypto/test_device_keys.cpp` | Test portu DeviceKeys nad SoftwareDeviceKeys: podpis, dohoda, klice ze semena, serializace. | crypto, core | – | `seededKeys()`, `off_curve()` |
| `tests/crypto/test_hash.cpp` | Test SHA-256 (FIPS 180-4), HMAC-SHA256 (RFC 4231) a HKDF-SHA256 (RFC 5869) na znamych vektorech. | crypto, core | – | `sha256Hex()`, `toHex()`, `hmacHex()` |
| `tests/crypto/test_p256.cpp` | Test P-256: deterministicky ECDSA (RFC 6979 A.2.5), ECDH (RFC 5903), validace bodu, negativni pripady. | crypto, core | – | `compressed()`, `r_small()` |
| `tests/crypto/test_platform_device_keys.cpp` | Test PlatformDeviceKeys: perzistence v OS ulozisti, podpis/ECDH, nulovy plaintext na disku, fail-closed pri poskozeni a ciste smazani. | crypto, core | – | `uniqueToken()`, `toHex()`, `pathToUtf8()`, `std::string()`, `ScopedPdkTestProfile`, `ScopedPdkTestProfile()`, `envelopeFiles()`, `prof_a()`, `prof_b()`, `prof()`, `prof_1()`, `prof_2()`, `prof_other()` |
| `tests/crypto/test_platform_secret_store.cpp` | Test PlatformSecretStore: ulozeni, aktualizace, persistence, fail-closed pri chybe, nulovy plaintext na disku a ciste mazani. | crypto, core | – | `uniqueToken()`, `toHex()`, `ScopedSecretTestSlot`, `ScopedSecretTestSlot()`, `anyFileContainsSubsequence()`, `slot()`, `slot_a()`, `slot_b()` |
| `tests/crypto/test_secret_bytes.cpp` | Test SecretBytes (vznik, kopie, presun), secureZero, constantTimeEqual a nahody. | crypto, core | – | `zeros()`, `secret()`, `target()`, `large()` |
| `tests/crypto/test_x25519.cpp` | Test X25519: vektory RFC 7748, nahodne pary, odmitnuti bodu maleho radu a kratkych vstupu. | crypto, core | – | – |
