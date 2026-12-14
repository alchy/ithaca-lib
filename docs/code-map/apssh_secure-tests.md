# Mapa kódu – ithaca-lib: `apssh_secure-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_secure_tests["apssh_secure-tests"]
        n_tests_apssh_secure_example_apssh_secure_cpp["<b>example_apssh_secure.cpp</b>"]:::c25
        n_tests_apssh_secure_test_auth_frame_cpp["<b>test_auth_frame.cpp</b><br/>Scenario<br/>responderExpectation()<br/>encodeAuthFrame()"]:::c25
        n_tests_apssh_secure_test_device_channel_cpp["<b>test_device_channel.cpp</b><br/>BrokenSigner<br/>sign()<br/>FakeDeviceList<br/>Scenario<br/>account()<br/>caseList()<br/>initiatorConfig()<br/>responderConfig()<br/>… +8"]:::c25
        n_tests_apssh_secure_test_fingerprint_cpp["<b>test_fingerprint.cpp</b><br/>fingerprintFor()<br/>serviceKeyFingerprint()<br/>items()"]:::c25
        n_tests_apssh_secure_test_frame_cpp["<b>test_frame.cpp</b><br/>cipherWithKey()<br/>FrameCipher()<br/>message()"]:::c25
        n_tests_apssh_secure_test_noise_cpp["<b>test_noise.cpp</b><br/>Pair<br/>key()"]:::c25
        n_tests_apssh_secure_test_relay_channel_cpp["<b>test_relay_channel.cpp</b><br/>Scenario<br/>open()<br/>ManualClient<br/>large()"]:::c25
        n_tests_apssh_secure_test_secret_wrap_cpp["<b>test_secret_wrap.cpp</b><br/>Fixture<br/>randomWith()<br/>keysFor()"]:::c25
    end
    subgraph n_sg_apssh_codec["apssh_codec"]
        n_include_ithaca_apssh_codec_cbor_h["cbor.h"]:::c8
    end
    subgraph n_sg_apssh_identity["apssh_identity"]
        n_include_ithaca_apssh_identity_device_list_keeper_h["device_list_keeper.h"]:::c18
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_auth_frame_h["auth_frame.h"]:::c24
        n_include_ithaca_apssh_secure_device_channel_h["device_channel.h"]:::c24
        n_include_ithaca_apssh_secure_fingerprint_h["fingerprint.h"]:::c24
        n_include_ithaca_apssh_secure_frame_h["frame.h"]:::c24
        n_include_ithaca_apssh_secure_noise_h["noise.h"]:::c24
        n_include_ithaca_apssh_secure_relay_channel_h["relay_channel.h"]:::c24
        n_include_ithaca_apssh_secure_secret_wrap_h["secret_wrap.h"]:::c24
        n_include_ithaca_apssh_secure_signatures_h["signatures.h"]:::c24
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_p256_h["p256.h"]:::c41
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c41
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c41
    end
    n_tests_apssh_secure_example_apssh_secure_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_tests_apssh_secure_example_apssh_secure_cpp --> n_include_ithaca_apssh_secure_relay_channel_h
    n_tests_apssh_secure_example_apssh_secure_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_apssh_secure_example_apssh_secure_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_apssh_secure_test_auth_frame_cpp --> n_include_ithaca_apssh_codec_cbor_h
    n_tests_apssh_secure_test_auth_frame_cpp --> n_include_ithaca_apssh_secure_auth_frame_h
    n_tests_apssh_secure_test_auth_frame_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_tests_apssh_secure_test_auth_frame_cpp --> n_include_ithaca_apssh_secure_signatures_h
    n_tests_apssh_secure_test_device_channel_cpp --> n_include_ithaca_apssh_identity_device_list_keeper_h
    n_tests_apssh_secure_test_device_channel_cpp --> n_include_ithaca_apssh_secure_auth_frame_h
    n_tests_apssh_secure_test_device_channel_cpp --> n_include_ithaca_apssh_secure_device_channel_h
    n_tests_apssh_secure_test_device_channel_cpp --> n_include_ithaca_apssh_secure_frame_h
    n_tests_apssh_secure_test_device_channel_cpp --> n_include_ithaca_apssh_secure_noise_h
    n_tests_apssh_secure_test_device_channel_cpp --> n_include_ithaca_apssh_secure_signatures_h
    n_tests_apssh_secure_test_fingerprint_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_tests_apssh_secure_test_fingerprint_cpp --> n_include_ithaca_apssh_secure_signatures_h
    n_tests_apssh_secure_test_fingerprint_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_apssh_secure_test_frame_cpp --> n_include_ithaca_apssh_secure_frame_h
    n_tests_apssh_secure_test_noise_cpp --> n_include_ithaca_apssh_secure_frame_h
    n_tests_apssh_secure_test_noise_cpp --> n_include_ithaca_apssh_secure_noise_h
    n_tests_apssh_secure_test_relay_channel_cpp --> n_include_ithaca_apssh_secure_auth_frame_h
    n_tests_apssh_secure_test_relay_channel_cpp --> n_include_ithaca_apssh_secure_frame_h
    n_tests_apssh_secure_test_relay_channel_cpp --> n_include_ithaca_apssh_secure_noise_h
    n_tests_apssh_secure_test_relay_channel_cpp --> n_include_ithaca_apssh_secure_relay_channel_h
    n_tests_apssh_secure_test_relay_channel_cpp --> n_include_ithaca_apssh_secure_signatures_h
    n_tests_apssh_secure_test_relay_channel_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_apssh_secure_test_secret_wrap_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_tests_apssh_secure_test_secret_wrap_cpp --> n_include_ithaca_apssh_secure_secret_wrap_h
    n_tests_apssh_secure_test_secret_wrap_cpp --> n_include_ithaca_apssh_secure_signatures_h
    n_tests_apssh_secure_test_secret_wrap_cpp --> n_include_ithaca_crypto_p256_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `tests/apssh/secure/example_apssh_secure.cpp` | Prekladany priklad ze stranky docs/api/apssh_secure.md: obal relay v pameti - handshake, overeni zarizeni a ridici zprava. | apssh_secure, crypto | – | – |
| `tests/apssh/secure/test_auth_frame.cpp` | Test overovaciho ramce a ramce stavu seznamu: zlate bajty, kontroly 1-5 v zavaznem poradi (auth_frame_checks) a odmitani vadnych tvaru. | apssh_secure, apssh_codec | – | `Scenario`, `responderExpectation()`, `encodeAuthFrame()` |
| `tests/apssh/secure/test_device_channel.cpp` | Test apssh obalu (Noise NN): bajty na drate podle vektoru vcetne vymeny seznamu, posloupnost logu a zaporne pripady kontrol 1-6. | apssh_secure, apssh_identity | – | `BrokenSigner`, `sign()`, `FakeDeviceList`, `Scenario`, `account()`, `caseList()`, `initiatorConfig()`, `responderConfig()`, `hold()`, `create()`, `pump()`, `eventNames()`, `data()`, `forked()`, `broken()`, `to_initiator()` |
| `tests/apssh/secure/test_fingerprint.cpp` | Test otisku, parovaciho kodu, podpisu handshaku a podpisu dohodoveho klice proti zlatym vektorum. | apssh_secure, crypto | – | `fingerprintFor()`, `serviceKeyFingerprint()`, `items()` |
| `tests/apssh/secure/test_frame.cpp` | Test ramcu obalu: delkovy prefix, skladani z proudu po kouscich, meze delky otevreneho textu a sifroveho ramce. | apssh_secure | – | `cipherWithKey()`, `FrameCipher()`, `message()` |
| `tests/apssh/secure/test_noise.cpp` | Test Noise NN / NK proti verejnym vektorum (cacophony) a proti vektorum apssh: zpravy handshaku, hash, klice smeru, rekey. | apssh_secure | – | `Pair`, `key()` |
| `tests/apssh/secure/test_relay_channel.cpp` | Test obalu relay (Noise NK): bajty na drate podle vektoru, uplny handshake v pameti, posloupnost logu a zaporne pripady. | apssh_secure, crypto | – | `Scenario`, `open()`, `ManualClient`, `large()` |
| `tests/apssh/secure/test_secret_wrap.cpp` | Test obaleni tajemstvi: zlate bajty obalu, soubor s obalenym uzivatelskym klicem, zaporne vektory a povinna kontrola user_public_key. | apssh_secure, crypto | – | `Fixture`, `randomWith()`, `keysFor()` |
