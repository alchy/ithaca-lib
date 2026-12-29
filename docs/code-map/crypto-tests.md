# Mapa kódu – ithaca-lib: `crypto-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_crypto_tests["crypto-tests"]
        n_tests_crypto_crypto_test_util_h["<b>crypto_test_util.h</b><br/>fromHex()<br/>toHex()<br/>bytesOf()"]:::c54
        n_tests_crypto_example_crypto_cpp["<b>example_crypto.cpp</b><br/>bytesOf()<br/>crypto::ByteView()<br/>Wrapped<br/>wrapFor()<br/>unwrap()"]:::c54
        n_tests_crypto_internal_ca_directory_cpp["<b>internal_ca_directory.cpp</b><br/>Fixture<br/>write()<br/>Loaded<br/>chainHas()<br/>load()"]:::c54
        n_tests_crypto_test_aead_cpp["<b>test_aead.cpp</b>"]:::c54
        n_tests_crypto_test_aead_pages_cpp["<b>test_aead_pages.cpp</b><br/>master()<br/>info()<br/>page()<br/>out()<br/>short_rec()"]:::c54
        n_tests_crypto_test_argon2_cpp["<b>test_argon2.cpp</b><br/>filled()<br/>crypto::SecretBytes()<br/>salt()<br/>associated_data()"]:::c54
        n_tests_crypto_test_blake2b_cpp["<b>test_blake2b.cpp</b><br/>selftestSequence()<br/>out()<br/>long_key()<br/>max_key()"]:::c54
        n_tests_crypto_test_callback_device_keys_cpp["<b>test_callback_device_keys.cpp</b><br/>MockStore<br/>cbSigningPub()<br/>cbAgreePub()<br/>cbSign()<br/>cbAgree()<br/>cbDelete()<br/>makeCallbacks()"]:::c54
        n_tests_crypto_test_device_keys_cpp["<b>test_device_keys.cpp</b><br/>seededKeys()<br/>off_curve()"]:::c54
        n_tests_crypto_test_hash_cpp["<b>test_hash.cpp</b><br/>sha256Hex()<br/>toHex()<br/>hmacHex()"]:::c54
        n_tests_crypto_test_hmac_cpp["<b>test_hmac.cpp</b><br/>HmacVector<br/>key()"]:::c54
        n_tests_crypto_test_p256_cpp["<b>test_p256.cpp</b><br/>compressed()<br/>r_small()"]:::c54
        n_tests_crypto_test_pbkdf2_cpp["<b>test_pbkdf2.cpp</b><br/>t1()<br/>t2()"]:::c54
        n_tests_crypto_test_secret_bytes_cpp["<b>test_secret_bytes.cpp</b><br/>zeros()<br/>secret()<br/>target()<br/>large()"]:::c54
        n_tests_crypto_test_sha256_stream_cpp["<b>test_sha256_stream.cpp</b><br/>streamHex()<br/>toHex()<br/>data()<br/>moved()"]:::c54
        n_tests_crypto_test_system_trust_cpp["<b>test_system_trust.cpp</b><br/>SilentStream<br/>createWithSystemTrust()<br/>okStatus()<br/>TempDirectory<br/>ScopedEnvironment<br/>no_file()<br/>no_directory()"]:::c54
        n_tests_crypto_test_x25519_cpp["<b>test_x25519.cpp</b>"]:::c54
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_aead_h["aead.h"]:::c52
        n_include_ithaca_crypto_aead_pages_h["aead_pages.h"]:::c52
        n_include_ithaca_crypto_argon2_h["argon2.h"]:::c52
        n_include_ithaca_crypto_blake2b_h["blake2b.h"]:::c52
        n_include_ithaca_crypto_c_device_keys_h["c_device_keys.h"]:::c52
        n_include_ithaca_crypto_device_keys_h["device_keys.h"]:::c52
        n_include_ithaca_crypto_hash_h["hash.h"]:::c52
        n_include_ithaca_crypto_p256_h["p256.h"]:::c52
        n_include_ithaca_crypto_pbkdf2_h["pbkdf2.h"]:::c52
        n_include_ithaca_crypto_random_h["random.h"]:::c52
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c52
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c52
        n_include_ithaca_crypto_tls_h["tls.h"]:::c52
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c52
        n_src_crypto_psa_support_h["psa_support.h"]:::c52
        n_src_crypto_tls_internal_h["tls_internal.h"]:::c52
    end
    n_tests_crypto_crypto_test_util_h --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_aead_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_device_keys_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_random_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_crypto_internal_ca_directory_cpp --> n_src_crypto_psa_support_h
    n_tests_crypto_internal_ca_directory_cpp --> n_src_crypto_tls_internal_h
    n_tests_crypto_test_aead_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_aead_cpp --> n_include_ithaca_crypto_aead_h
    n_tests_crypto_test_aead_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_aead_pages_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_aead_pages_cpp --> n_include_ithaca_crypto_aead_h
    n_tests_crypto_test_aead_pages_cpp --> n_include_ithaca_crypto_aead_pages_h
    n_tests_crypto_test_aead_pages_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_aead_pages_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_argon2_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_argon2_cpp --> n_include_ithaca_crypto_argon2_h
    n_tests_crypto_test_argon2_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_blake2b_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_blake2b_cpp --> n_include_ithaca_crypto_blake2b_h
    n_tests_crypto_test_blake2b_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_callback_device_keys_cpp --> n_include_ithaca_crypto_c_device_keys_h
    n_tests_crypto_test_callback_device_keys_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_test_callback_device_keys_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_device_keys_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_crypto_test_device_keys_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_hash_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_hash_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_hash_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_hmac_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_hmac_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_hmac_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_p256_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_p256_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_test_p256_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_pbkdf2_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_pbkdf2_cpp --> n_include_ithaca_crypto_pbkdf2_h
    n_tests_crypto_test_pbkdf2_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_crypto_random_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_crypto_test_secret_bytes_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_sha256_stream_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_sha256_stream_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_sha256_stream_cpp --> n_tests_crypto_crypto_test_util_h
    n_tests_crypto_test_system_trust_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_system_trust_cpp --> n_include_ithaca_crypto_tls_h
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
| `tests/crypto/crypto_test_util.h` | Pomocnici testu crypto: prevod hex <-> bajty a text -> bajty pro zname vektory. | crypto | – | `fromHex()`, `toHex()`, `bytesOf()` |
| `tests/crypto/example_crypto.cpp` | Prekladany priklad ze stranky docs/api/crypto.md: obaleni tajemstvi pro zarizeni a podpis. | crypto, core | – | `bytesOf()`, `crypto::ByteView()`, `Wrapped`, `wrapFor()`, `unwrap()` |
| `tests/crypto/internal_ca_directory.cpp` | Test vnitrni funkce addCaDirectory: slozka CA ve tvaru Androidu a vynechani CA vypnutych uzivatelem (cacerts-removed). | crypto | – | `Fixture`, `write()`, `Loaded`, `chainHas()`, `load()` |
| `tests/crypto/test_aead.cpp` | Test AEAD: ChaCha20-Poly1305 (RFC 8439), AES-256-GCM (vektory NIST / McGrew-Viega), pozmenena data. | crypto, core | – | – |
| `tests/crypto/test_aead_pages.cpp` | Test sans-I/O strankoveho a chunkovaneho AEAD kodeku (crypto/aead_pages.h): HKDF podklice, AAD vazba, deterministicke nonce a nulovani pri chybe. | crypto, core | – | `master()`, `info()`, `page()`, `out()`, `short_rec()` |
| `tests/crypto/test_argon2.cpp` | Test Argon2id: oficialni vektor RFC 9106, kap. 5.3 (tajemstvi, pridruzena data, 4 drahy), shoda argon2id a argon2idWithSecret, meze parametru. | crypto, core | – | `filled()`, `crypto::SecretBytes()`, `salt()`, `associated_data()` |
| `tests/crypto/test_blake2b.cpp` | Test BLAKE2b: vektor RFC 7693 (priloha A) a samotest RFC 7693 (priloha E: bez klice i s klicem, delky 20-64 B), negativni pripady. | crypto, core | – | `selftestSequence()`, `out()`, `long_key()`, `max_key()` |
| `tests/crypto/test_callback_device_keys.cpp` | Test ithaca::crypto::makeCallbackDeviceKeys (staticka knihovna ithaca::crypto bez ap_c): validace callbacku, podpis, ECDH, deleteStoredKeys a pravidlo arm(). | crypto | – | `MockStore`, `cbSigningPub()`, `cbAgreePub()`, `cbSign()`, `cbAgree()`, `cbDelete()`, `makeCallbacks()` |
| `tests/crypto/test_device_keys.cpp` | Test portu DeviceKeys nad SoftwareDeviceKeys: podpis, dohoda, klice ze semena, serializace. | crypto, core | – | `seededKeys()`, `off_curve()` |
| `tests/crypto/test_hash.cpp` | Test SHA-256 (FIPS 180-4), HMAC-SHA256 (RFC 4231) a HKDF-SHA256 (RFC 5869) na znamych vektorech. | crypto, core | – | `sha256Hex()`, `toHex()`, `hmacHex()` |
| `tests/crypto/test_hmac.cpp` | Test HMAC-SHA1 (RFC 2202, vsech 7 pripadu) a HMAC-SHA512 (RFC 4231, vsech 7 pripadu; pripad 5 zkraceny na 128 bitu). | crypto, core | – | `HmacVector`, `key()` |
| `tests/crypto/test_p256.cpp` | Test P-256: deterministicky ECDSA (RFC 6979 A.2.5), ECDH (RFC 5903), validace bodu, negativni pripady. | crypto, core | – | `compressed()`, `r_small()` |
| `tests/crypto/test_pbkdf2.cpp` | Test PBKDF2-HMAC-SHA256 a PBKDF2-HMAC-SHA512 (crypto/pbkdf2.h): RFC 6070 / 8018 vektory, hranice parametru a soubezny beh bez PSA zamku. | crypto, core | – | `t1()`, `t2()` |
| `tests/crypto/test_secret_bytes.cpp` | Test SecretBytes (vznik, kopie, presun), secureZero, constantTimeEqual a nahody. | crypto, core | – | `zeros()`, `secret()`, `target()`, `large()` |
| `tests/crypto/test_sha256_stream.cpp` | Test Sha256Stream: shoda s sha256() pri libovolnem deleni dat (FIPS 180-4 vektory), dvojity finish, reset a presun. | crypto, core | – | `streamHex()`, `toHex()`, `data()`, `moved()` |
| `tests/crypto/test_system_trust.cpp` | Test uloziste duvery systemu pro TLS: soubory CA ve tvaru Androidu, cteni slozky z SSL_CERT_DIR, na Androidu slozka CA systemu. | crypto, core | – | `SilentStream`, `createWithSystemTrust()`, `okStatus()`, `TempDirectory`, `ScopedEnvironment`, `no_file()`, `no_directory()` |
| `tests/crypto/test_x25519.cpp` | Test X25519: vektory RFC 7748, nahodne pary, odmitnuti bodu maleho radu a kratkych vstupu. | crypto, core | – | – |
