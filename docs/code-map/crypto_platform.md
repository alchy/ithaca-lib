# Mapa kódu – ithaca-lib: `crypto_platform`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_crypto_platform["crypto_platform"]
        n_include_ithaca_crypto_platform_device_keys_h["<b>platform_device_keys.h</b><br/>deviceKeyStorageName()<br/>PlatformDeviceKeys<br/>Options<br/>open()<br/>profileIdFromDirectory()<br/>deleteKeys()<br/>sign()<br/>signingPublicKey()<br/>… +7"]:::c54
        n_include_ithaca_crypto_platform_secret_store_h["<b>platform_secret_store.h</b><br/>PlatformSecretStore<br/>deleteSecret()<br/>backendName()"]:::c54
        n_src_crypto_platform_device_keys_cpp["<b>device_keys.cpp</b><br/>kindId()<br/>Slot<br/>validate()<br/>okStatus()<br/>slotOf()<br/>scalarSlot()<br/>markerDigest()<br/>material()<br/>… +27"]:::c54
        n_src_crypto_platform_os_store_h["<b>os_store.h</b><br/>slotHex()<br/>readPrivateSmallFile()<br/>classifyPairPresence()<br/>SecretSlot<br/>secretBackendName()<br/>storeSecret()<br/>storeSecretIfAbsent()<br/>loadSecret()<br/>… +12"]:::c54
        n_src_crypto_platform_os_store_common_cpp["<b>os_store_common.cpp</b><br/>readPrivateSmallFile()<br/>io::readPrivateFile()<br/>classifyPairPresence()"]:::c54
        n_src_crypto_platform_os_store_macos_cpp["<b>os_store_macos.cpp</b><br/>CfOwned<br/>reset()<br/>out()<br/>keychainMutex()<br/>newDictionary()<br/>cfString()<br/>cfData()<br/>passwordQuery()<br/>… +29"]:::c54
        n_src_crypto_platform_os_store_none_cpp["<b>os_store_none.cpp</b><br/>unsupported()<br/>makeError()"]:::c54
        n_src_crypto_platform_os_store_windows_cpp["<b>os_store_windows.cpp</b><br/>ncryptStatus()<br/>envelopePath()<br/>util::u8str()<br/>entropyOf()<br/>entropy()<br/>sealEnvelope()<br/>envelope()<br/>storeSecret()<br/>… +24"]:::c54
        n_src_crypto_platform_secret_store_cpp["<b>secret_store.cpp</b><br/>slotHex()<br/>slotOf()<br/>checkSize()<br/>okStatus()<br/>makeError()<br/>platform::storeSecret()<br/>platform::loadSecret()<br/>PlatformSecretStore::deleteSecret()<br/>… +1"]:::c54
    end
    subgraph n_sg_ap_c["ap_c"]
        n_src_ap_c_api_ap_c_cpp["ap_c.cpp"]:::c3
        n_src_ap_c_api_ap_c_platform_cpp["ap_c_platform.cpp"]:::c3
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_device_keys_h["device_keys.h"]:::c52
        n_include_ithaca_crypto_hash_h["hash.h"]:::c52
        n_include_ithaca_crypto_p256_h["p256.h"]:::c52
        n_include_ithaca_crypto_random_h["random.h"]:::c52
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c52
    end
    subgraph n_sg_crypto_platform_tests["crypto_platform-tests"]
        n_tests_crypto_platform_example_crypto_platform_cpp["example_crypto_platform.cpp"]:::c55
        n_tests_crypto_platform_test_device_keys_cpp["test_device_keys.cpp"]:::c55
        n_tests_crypto_platform_test_pair_presence_cpp["test_pair_presence.cpp"]:::c55
        n_tests_crypto_platform_test_secret_store_cpp["test_secret_store.cpp"]:::c55
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_private_file_h["private_file.h"]:::c68
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c94
    end
    n_include_ithaca_crypto_platform_device_keys_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_platform_device_keys_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_crypto_platform_device_keys_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_crypto_platform_device_keys_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_platform_secret_store_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_platform_secret_store_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_crypto_platform_device_keys_h
    n_src_ap_c_api_ap_c_platform_cpp --> n_include_ithaca_crypto_platform_device_keys_h
    n_src_ap_c_api_ap_c_platform_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_src_crypto_platform_device_keys_cpp --> n_include_ithaca_crypto_hash_h
    n_src_crypto_platform_device_keys_cpp --> n_include_ithaca_crypto_platform_device_keys_h
    n_src_crypto_platform_device_keys_cpp --> n_include_ithaca_io_private_file_h
    n_src_crypto_platform_device_keys_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_crypto_platform_device_keys_cpp --> n_src_crypto_platform_os_store_h
    n_src_crypto_platform_os_store_h --> n_include_ithaca_core_result_h
    n_src_crypto_platform_os_store_h --> n_include_ithaca_crypto_p256_h
    n_src_crypto_platform_os_store_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_crypto_platform_os_store_common_cpp --> n_include_ithaca_io_private_file_h
    n_src_crypto_platform_os_store_common_cpp --> n_src_crypto_platform_os_store_h
    n_src_crypto_platform_os_store_macos_cpp --> n_include_ithaca_core_result_h
    n_src_crypto_platform_os_store_macos_cpp --> n_include_ithaca_crypto_p256_h
    n_src_crypto_platform_os_store_macos_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_src_crypto_platform_os_store_macos_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_crypto_platform_os_store_macos_cpp --> n_src_crypto_platform_os_store_h
    n_src_crypto_platform_os_store_none_cpp --> n_src_crypto_platform_os_store_h
    n_src_crypto_platform_os_store_windows_cpp --> n_include_ithaca_crypto_hash_h
    n_src_crypto_platform_os_store_windows_cpp --> n_include_ithaca_crypto_random_h
    n_src_crypto_platform_os_store_windows_cpp --> n_include_ithaca_io_private_file_h
    n_src_crypto_platform_os_store_windows_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_crypto_platform_os_store_windows_cpp --> n_src_crypto_platform_os_store_h
    n_src_crypto_platform_secret_store_cpp --> n_include_ithaca_crypto_hash_h
    n_src_crypto_platform_secret_store_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_src_crypto_platform_secret_store_cpp --> n_include_ithaca_crypto_random_h
    n_src_crypto_platform_secret_store_cpp --> n_src_crypto_platform_os_store_h
    n_tests_crypto_platform_example_crypto_platform_cpp --> n_include_ithaca_crypto_platform_device_keys_h
    n_tests_crypto_platform_example_crypto_platform_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_tests_crypto_platform_test_device_keys_cpp --> n_include_ithaca_crypto_platform_device_keys_h
    n_tests_crypto_platform_test_device_keys_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_tests_crypto_platform_test_pair_presence_cpp --> n_src_crypto_platform_os_store_h
    n_tests_crypto_platform_test_secret_store_cpp --> n_include_ithaca_crypto_platform_secret_store_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/crypto/platform_device_keys.h` | PlatformDeviceKeys: adapter portu DeviceKeys nad ulozistem klicu OS (Secure Enclave / Keychain, TPM / CNG); soukrome klice nikdy na disku. | core, crypto | any | `deviceKeyStorageName()`, `PlatformDeviceKeys`, `Options`, `open()`, `profileIdFromDirectory()`, `deleteKeys()`, `sign()`, `signingPublicKey()`, `agree()`, `keyAgreementPublicKey()`, `storeKind()`, `created()`, `storage()`, `fallbackReason()`, `PlatformDeviceKeys()` |
| `include/ithaca/crypto/platform_secret_store.h` | PlatformSecretStore: kratke tajemstvi (napr. 32B klic lokalni databaze) v ulozisti operacniho systemu, bez bajtu tajemstvi v otevrenem tvaru na disku. | core, crypto | any | `PlatformSecretStore`, `deleteSecret()`, `backendName()` |
| `src/crypto/platform/device_keys.cpp` | PlatformDeviceKeys: pravidla fail-closed (znacka v profilu, osirely klic, zadna nova identita), samotest a volba uloziste nad adapterem OS. | util, io, crypto | any | `kindId()`, `Slot`, `validate()`, `okStatus()`, `slotOf()`, `scalarSlot()`, `markerDigest()`, `material()`, `sha256()`, `Marker`, `encodeMarker()`, `bytes()`, `decodeMarker()`, `selfTest()`, `probe()`, `withCleanup()`, `PlatformDeviceKeys`, `PlatformDeviceKeys::profileIdFromDirectory()`, `PlatformDeviceKeys::open()`, `scalars()`, `PlatformDeviceKeys::deleteKeys()`, `PlatformDeviceKeys::sign()`, `lock()`, `p256Sign()`, `PlatformDeviceKeys::signingPublicKey()`, `PlatformDeviceKeys::agree()`, `p256SharedSecret()`, `PlatformDeviceKeys::keyAgreementPublicKey()`, `PlatformDeviceKeys::deleteStoredKeys()`, `deleteKeys()`, `PlatformDeviceKeys::storeKind()`, `PlatformDeviceKeys::created()`, `PlatformDeviceKeys::storage()`, `PlatformDeviceKeys::fallbackReason()`, `deviceKeyStorageName()` |
| `src/crypto/platform/os_store.h` | Vnitrni port uloziste OS pro PlatformSecretStore a PlatformDeviceKeys; adaptery os_store_macos / os_store_windows / os_store_none. | core, crypto | any | `slotHex()`, `readPrivateSmallFile()`, `classifyPairPresence()`, `SecretSlot`, `secretBackendName()`, `storeSecret()`, `storeSecretIfAbsent()`, `loadSecret()`, `deleteSecret()`, `NativeKeyPair`, `sign()`, `agree()`, `signingPublicKey()`, `agreementPublicKey()`, `NativeKind`, `nativeKinds()`, `secretHeldKind()`, `openNative()`, `createNative()`, `deleteNative()` |
| `src/crypto/platform/os_store_common.cpp` | Spolecne pomocne funkce vnitrniho portu uloziste OS (vsechny platformy): cteni soukromeho souboru znacky a vyhodnoceni, zda je par klicu cely. | io | any | `readPrivateSmallFile()`, `io::readPrivateFile()`, `classifyPairPresence()` |
| `src/crypto/platform/os_store_macos.cpp` | Adapter uloziste OS pro macOS: tajemstvi v Keychain (generic password) a par klicu P-256 v Secure Enclave. | core, crypto | any | `CfOwned`, `reset()`, `out()`, `keychainMutex()`, `newDictionary()`, `cfString()`, `cfData()`, `passwordQuery()`, `addPassword()`, `secureEnclaveUnavailable()`, `cfErrorText()`, `enclaveKeyQuery()`, `loadEnclaveKey()`, `owned()`, `deleteEnclaveKey()`, `makeError()`, `createEnclaveKey()`, `bits_number()`, `key()`, `publicKeyOf()`, `public_key()`, `data()`, `p256ParsePublicKey()`, `EnclaveKeyPair`, `sign()`, `agree()`, `pairOf()`, `storeSecret()`, `lock()`, `okStatus()`, `storeSecretIfAbsent()`, `loadSecret()`, `SecretBytes()`, `deleteSecret()`, `openNative()`, `createNative()`, `deleteNative()` |
| `src/crypto/platform/os_store_none.cpp` | Adapter uloziste OS pro systemy bez podpory (Linux a dalsi): kazda operace vraci Unsupported. | – | any | `unsupported()`, `makeError()` |
| `src/crypto/platform/os_store_windows.cpp` | Adapter uloziste OS pro Windows: tajemstvi v obalce DPAPI (soubor jen pro uzivatele) a par klicu P-256 v NCrypt (TPM 2.0, jinak softwarovy KSP). | util, io, crypto | any | `ncryptStatus()`, `envelopePath()`, `util::u8str()`, `entropyOf()`, `entropy()`, `sealEnvelope()`, `envelope()`, `storeSecret()`, `io::writePrivateFile()`, `storeSecretIfAbsent()`, `makeError()`, `loadSecret()`, `secret()`, `deleteSecret()`, `okStatus()`, `NcryptOwned`, `reset()`, `out()`, `keyName()`, `providerUnavailable()`, `openProvider()`, `exportPublic()`, `p256ParsePublicKey()`, `NcryptKeyPair`, `sign()`, `agree()`, `deleteKeyIfPresent()`, `createKey()`, `pairOf()`, `openNative()`, `createNative()`, `deleteNative()` |
| `src/crypto/platform/secret_store.cpp` | PlatformSecretStore: kontrola vstupu, jmeno slotu a pravidlo "nove tajemstvi jen kdyz zadne neni" nad adapterem uloziste OS. | crypto | any | `slotHex()`, `slotOf()`, `checkSize()`, `okStatus()`, `makeError()`, `platform::storeSecret()`, `platform::loadSecret()`, `PlatformSecretStore::deleteSecret()`, `platform::deleteSecret()` |
