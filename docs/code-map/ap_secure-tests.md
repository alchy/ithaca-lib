# Mapa kódu – ithaca-lib: `ap_secure-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_secure_tests["ap_secure-tests"]
        n_tests_ap_secure_example_ap_secure_cpp["<b>example_ap_secure.cpp</b>"]:::c22
        n_tests_ap_secure_test_account_signatures_cpp["<b>test_account_signatures.cpp</b><br/>bindingOf()<br/>startsWith()"]:::c22
        n_tests_ap_secure_test_auth_frame_cpp["<b>test_auth_frame.cpp</b><br/>Scenario<br/>responderExpectation()<br/>encodeAuthFrame()"]:::c22
        n_tests_ap_secure_test_device_channel_cpp["<b>test_device_channel.cpp</b><br/>BrokenSigner<br/>sign()<br/>FakeDeviceList<br/>Scenario<br/>account()<br/>caseList()<br/>initiatorConfig()<br/>responderConfig()<br/>… +10"]:::c22
        n_tests_ap_secure_test_fingerprint_cpp["<b>test_fingerprint.cpp</b><br/>fingerprintFor()<br/>serviceKeyFingerprint()<br/>items()"]:::c22
        n_tests_ap_secure_test_frame_cpp["<b>test_frame.cpp</b><br/>cipherWithKey()<br/>FrameCipher()<br/>message()"]:::c22
        n_tests_ap_secure_test_noise_cpp["<b>test_noise.cpp</b><br/>Pair<br/>key()"]:::c22
        n_tests_ap_secure_test_pairing_cpp["<b>test_pairing.cpp</b><br/>Vector<br/>loadVector()"]:::c22
        n_tests_ap_secure_test_primitives_vectors_cpp["<b>test_primitives_vectors.cpp</b>"]:::c22
        n_tests_ap_secure_test_relay_channel_cpp["<b>test_relay_channel.cpp</b><br/>Scenario<br/>open()<br/>ManualClient<br/>large()"]:::c22
        n_tests_ap_secure_test_seal_cpp["<b>test_seal.cpp</b><br/>Fixture<br/>short_input()<br/>huge()"]:::c22
        n_tests_ap_secure_test_secret_wrap_cpp["<b>test_secret_wrap.cpp</b><br/>Fixture<br/>randomWith()<br/>keysFor()"]:::c22
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_cbor_h["cbor.h"]:::c5
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_device_list_keeper_h["device_list_keeper.h"]:::c15
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_auth_frame_h["auth_frame.h"]:::c21
        n_include_ithaca_ap_secure_device_channel_h["device_channel.h"]:::c21
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
        n_include_ithaca_ap_secure_frame_h["frame.h"]:::c21
        n_include_ithaca_ap_secure_noise_h["noise.h"]:::c21
        n_include_ithaca_ap_secure_pairing_h["pairing.h"]:::c21
        n_include_ithaca_ap_secure_relay_channel_h["relay_channel.h"]:::c21
        n_include_ithaca_ap_secure_seal_h["seal.h"]:::c21
        n_include_ithaca_ap_secure_secret_wrap_h["secret_wrap.h"]:::c21
        n_include_ithaca_ap_secure_signatures_h["signatures.h"]:::c21
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_base32_h["base32.h"]:::c50
        n_include_ithaca_core_base45_h["base45.h"]:::c50
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_argon2_h["argon2.h"]:::c52
        n_include_ithaca_crypto_blake2b_h["blake2b.h"]:::c52
        n_include_ithaca_crypto_hash_h["hash.h"]:::c52
        n_include_ithaca_crypto_p256_h["p256.h"]:::c52
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c52
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c52
    end
    n_tests_ap_secure_example_ap_secure_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_secure_example_ap_secure_cpp --> n_include_ithaca_ap_secure_relay_channel_h
    n_tests_ap_secure_example_ap_secure_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_secure_example_ap_secure_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_ap_secure_test_account_signatures_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_test_account_signatures_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_secure_test_auth_frame_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_tests_ap_secure_test_auth_frame_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_tests_ap_secure_test_auth_frame_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_secure_test_auth_frame_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_identity_device_list_keeper_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_secure_device_channel_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_secure_frame_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_secure_noise_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_test_fingerprint_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_secure_test_fingerprint_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_test_fingerprint_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_secure_test_frame_cpp --> n_include_ithaca_ap_secure_frame_h
    n_tests_ap_secure_test_noise_cpp --> n_include_ithaca_ap_secure_frame_h
    n_tests_ap_secure_test_noise_cpp --> n_include_ithaca_ap_secure_noise_h
    n_tests_ap_secure_test_pairing_cpp --> n_include_ithaca_ap_secure_pairing_h
    n_tests_ap_secure_test_primitives_vectors_cpp --> n_include_ithaca_core_base32_h
    n_tests_ap_secure_test_primitives_vectors_cpp --> n_include_ithaca_core_base45_h
    n_tests_ap_secure_test_primitives_vectors_cpp --> n_include_ithaca_crypto_argon2_h
    n_tests_ap_secure_test_primitives_vectors_cpp --> n_include_ithaca_crypto_blake2b_h
    n_tests_ap_secure_test_primitives_vectors_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_ap_secure_frame_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_ap_secure_noise_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_ap_secure_relay_channel_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_ap_secure_test_seal_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_secure_test_seal_cpp --> n_include_ithaca_ap_secure_seal_h
    n_tests_ap_secure_test_seal_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_secure_test_secret_wrap_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_secure_test_secret_wrap_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_secure_test_secret_wrap_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_test_secret_wrap_cpp --> n_include_ithaca_crypto_p256_h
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
| `tests/ap/secure/example_ap_secure.cpp` | Prekladany priklad ze stranky docs/api/ap_secure.md: obal relay v pameti - handshake, overeni zarizeni a ridici zprava. | ap_secure, crypto | – | – |
| `tests/ap/secure/test_account_signatures.cpp` | Test podpisu vazanych na ucet proti zlatym vektorum: dohodovy klic ap-ka/2 a podpis uctu pri pridani zarizeni (ap-add-account/1), formaty realm/user_id a oddeleni kontextu uzivatelskeho klice. | ap_secure, crypto | – | `bindingOf()`, `startsWith()` |
| `tests/ap/secure/test_auth_frame.cpp` | Test overovaciho ramce a ramce stavu seznamu: zlate bajty, kontroly 1-5 v zavaznem poradi (auth_frame_checks) a odmitani vadnych tvaru. | ap_secure, ap_codec | – | `Scenario`, `responderExpectation()`, `encodeAuthFrame()` |
| `tests/ap/secure/test_device_channel.cpp` | Test ap obalu (Noise NN): bajty na drate podle vektoru vcetne vymeny seznamu, posloupnost logu a zaporne pripady kontrol 1-6. | ap_secure, ap_identity | – | `BrokenSigner`, `sign()`, `FakeDeviceList`, `Scenario`, `account()`, `caseList()`, `initiatorConfig()`, `responderConfig()`, `hold()`, `create()`, `pump()`, `eventNames()`, `data()`, `big()`, `forked()`, `broken()`, `to_initiator()`, `ContactOnlyPort` |
| `tests/ap/secure/test_fingerprint.cpp` | Test otisku, parovaciho kodu, podpisu handshaku a podpisu dohodoveho klice proti zlatym vektorum. | ap_secure, crypto | – | `fingerprintFor()`, `serviceKeyFingerprint()`, `items()` |
| `tests/ap/secure/test_frame.cpp` | Test ramcu obalu: delkovy prefix, skladani z proudu po kouscich, meze delky otevreneho textu a sifroveho ramce. | ap_secure | – | `cipherWithKey()`, `FrameCipher()`, `message()` |
| `tests/ap/secure/test_noise.cpp` | Test Noise NN / NK proti verejnym vektorum (cacophony) a proti vektorum ap: zpravy handshaku, hash, klice smeru, rekey. | ap_secure | – | `Pair`, `key()` |
| `tests/ap/secure/test_pairing.cpp` | Test parovaciho kodu se zavazkem: zavazek, SAS (6 cislic), text QR a jeho overeni proti zlatemu vektoru pairing-sas.json. | ap_secure | – | `Vector`, `loadVector()` |
| `tests/ap/secure/test_primitives_vectors.cpp` | Konformita C++ = Python pro primitiva: Base32, Crockford, Base45, SHA-256 (najednou i po castech), BLAKE2b, HMAC-SHA1/512 a Argon2id proti vektorum z nezavislych implementaci Pythonu (tests/fixtures/ap/primitives.json). | core, crypto | – | – |
| `tests/ap/secure/test_relay_channel.cpp` | Test obalu relay (Noise NK): bajty na drate podle vektoru, uplny handshake v pameti, posloupnost logu a zaporne pripady. | ap_secure, crypto | – | `Scenario`, `open()`, `ManualClient`, `large()` |
| `tests/ap/secure/test_seal.cpp` | Test zapeceteni pro zarizeni: zlate bajty z referencniho generatoru (Python), rezie 82 B pro 0 B, 1 B a 32768 - 82 B, zaporne vektory a vzdy novy jednorazovy klic. | ap_secure, crypto | – | `Fixture`, `short_input()`, `huge()` |
| `tests/ap/secure/test_secret_wrap.cpp` | Test obaleni tajemstvi: zlate bajty obalu, soubor s obalenym uzivatelskym klicem, zaporne vektory a povinna kontrola user_public_key. | ap_secure, crypto | – | `Fixture`, `randomWith()`, `keysFor()` |
