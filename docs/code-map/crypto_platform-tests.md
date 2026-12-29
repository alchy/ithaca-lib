# Mapa kódu – ithaca-lib: `crypto_platform-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_crypto_platform_tests["crypto_platform-tests"]
        n_tests_crypto_platform_example_crypto_platform_cpp["<b>example_crypto_platform.cpp</b><br/>Cleanup<br/>main()"]:::c56
        n_tests_crypto_platform_linux_fake_secret_service_h["<b>fake_secret_service.h</b><br/>FakeSecretService<br/>setState()<br/>itemCount()<br/>values()<br/>failAfterProbe()<br/>wipeAll()<br/>probe()<br/>lookup()<br/>… +4"]:::c56
        n_tests_crypto_platform_linux_test_secret_file_cpp["<b>test_secret_file.cpp</b><br/>bytesOf()<br/>crypto::ByteView()<br/>modeOf()<br/>PrivateDir<br/>entryCount()<br/>dir()<br/>copy()<br/>content()"]:::c56
        n_tests_crypto_platform_linux_test_store_cpp["<b>test_store.cpp</b><br/>FakeService<br/>KeysFixture<br/>filesWith()<br/>readAll()<br/>in()<br/>directoryContains()<br/>modeOf()<br/>checkWorks()<br/>… +2"]:::c56
        n_tests_crypto_platform_os_keystore_os_keystore_test_h["<b>os_keystore_test.h</b><br/>optedIn()<br/>storeAvailable()<br/>announceSkip()"]:::c56
        n_tests_crypto_platform_os_keystore_test_device_keys_cpp["<b>test_device_keys.cpp</b><br/>Fixture<br/>filesIn()<br/>markerOf()<br/>readAll()<br/>in()<br/>scalarAccount()<br/>CHECK()"]:::c56
        n_tests_crypto_platform_os_keystore_test_secret_store_cpp["<b>test_secret_store.cpp</b><br/>Cleanup<br/>directoryContains()<br/>dir()<br/>replacement()<br/>seen()<br/>codes()"]:::c56
        n_tests_crypto_platform_platform_test_util_h["<b>platform_test_util.h</b><br/>processId()<br/>_getpid()<br/>uniqueName()<br/>TempDir<br/>TempDir()"]:::c56
        n_tests_crypto_platform_test_device_keys_cpp["<b>test_device_keys.cpp</b>"]:::c56
        n_tests_crypto_platform_test_pair_presence_cpp["<b>test_pair_presence.cpp</b>"]:::c56
        n_tests_crypto_platform_test_secret_store_cpp["<b>test_secret_store.cpp</b><br/>secret()<br/>too_big()<br/>dir()"]:::c56
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_hash_h["hash.h"]:::c52
    end
    subgraph n_sg_crypto_platform["crypto_platform"]
        n_include_ithaca_crypto_platform_device_keys_h["platform_device_keys.h"]:::c55
        n_include_ithaca_crypto_platform_secret_store_h["platform_secret_store.h"]:::c55
        n_src_crypto_platform_linux_store_h["linux_store.h"]:::c55
        n_src_crypto_platform_os_store_h["os_store.h"]:::c55
        n_src_crypto_platform_secret_file_posix_h["secret_file_posix.h"]:::c55
        n_src_crypto_platform_secret_service_h["secret_service.h"]:::c55
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_private_file_h["private_file.h"]:::c69
    end
    n_tests_crypto_platform_example_crypto_platform_cpp --> n_include_ithaca_crypto_platform_device_keys_h
    n_tests_crypto_platform_example_crypto_platform_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_tests_crypto_platform_example_crypto_platform_cpp --> n_include_ithaca_io_private_file_h
    n_tests_crypto_platform_example_crypto_platform_cpp --> n_tests_crypto_platform_os_keystore_os_keystore_test_h
    n_tests_crypto_platform_linux_fake_secret_service_h --> n_src_crypto_platform_secret_service_h
    n_tests_crypto_platform_linux_test_secret_file_cpp --> n_include_ithaca_io_private_file_h
    n_tests_crypto_platform_linux_test_secret_file_cpp --> n_src_crypto_platform_secret_file_posix_h
    n_tests_crypto_platform_linux_test_store_cpp --> n_include_ithaca_crypto_platform_device_keys_h
    n_tests_crypto_platform_linux_test_store_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_tests_crypto_platform_linux_test_store_cpp --> n_include_ithaca_io_private_file_h
    n_tests_crypto_platform_linux_test_store_cpp --> n_src_crypto_platform_linux_store_h
    n_tests_crypto_platform_linux_test_store_cpp --> n_tests_crypto_platform_linux_fake_secret_service_h
    n_tests_crypto_platform_os_keystore_os_keystore_test_h --> n_include_ithaca_crypto_platform_secret_store_h
    n_tests_crypto_platform_os_keystore_test_device_keys_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_platform_os_keystore_test_device_keys_cpp --> n_include_ithaca_crypto_platform_device_keys_h
    n_tests_crypto_platform_os_keystore_test_device_keys_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_tests_crypto_platform_os_keystore_test_device_keys_cpp --> n_include_ithaca_io_private_file_h
    n_tests_crypto_platform_os_keystore_test_device_keys_cpp --> n_tests_crypto_platform_os_keystore_os_keystore_test_h
    n_tests_crypto_platform_os_keystore_test_secret_store_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_tests_crypto_platform_os_keystore_test_secret_store_cpp --> n_tests_crypto_platform_os_keystore_os_keystore_test_h
    n_tests_crypto_platform_test_device_keys_cpp --> n_include_ithaca_crypto_platform_device_keys_h
    n_tests_crypto_platform_test_device_keys_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_tests_crypto_platform_test_device_keys_cpp --> n_tests_crypto_platform_os_keystore_os_keystore_test_h
    n_tests_crypto_platform_test_device_keys_cpp --> n_tests_crypto_platform_platform_test_util_h
    n_tests_crypto_platform_test_pair_presence_cpp --> n_src_crypto_platform_os_store_h
    n_tests_crypto_platform_test_secret_store_cpp --> n_include_ithaca_crypto_platform_secret_store_h
    n_tests_crypto_platform_test_secret_store_cpp --> n_tests_crypto_platform_os_keystore_os_keystore_test_h
    n_tests_crypto_platform_test_secret_store_cpp --> n_tests_crypto_platform_platform_test_util_h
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
| `tests/crypto_platform/example_crypto_platform.cpp` | Prekladany priklad ze stranky docs/api/crypto_platform.md: klice zarizeni a tajemstvi v ulozisti OS. | crypto_platform, io | – | `Cleanup`, `main()` |
| `tests/crypto_platform/linux/fake_secret_service.h` | Fake Secret Service pro testy linuxoveho uloziste: polozky v pameti, prepinatelny stav (je / neni / zamceny) a pocitadla volani; skutecny trezor se v testech nikdy nepouzije. | crypto_platform | – | `FakeSecretService`, `setState()`, `itemCount()`, `values()`, `failAfterProbe()`, `wipeAll()`, `probe()`, `lookup()`, `clear()`, `stateStatus()`, `keyOf()`, `matches()` |
| `tests/crypto_platform/linux/test_secret_file.cpp` | Test secret_file (POSIX zaklad souborove zalohy linux_file): prava 0600/0700, odmitnuti odkazu a volnych prav, zapis bez prepisu i s prepisem, soubeh, smazani s prepisem; bezi na macOS i Linuxu. | crypto_platform, io | – | `bytesOf()`, `crypto::ByteView()`, `modeOf()`, `PrivateDir`, `entryCount()`, `dir()`, `copy()`, `content()` |
| `tests/crypto_platform/linux/test_store.cpp` | Test PlatformDeviceKeys a PlatformSecretStore s linuxovym adapterem a fake Secret Service: trezor -> linux_keyring, bez trezoru -> linux_file s duvodem, zamceny trezor = Device, nikdy tiche oslabeni u ulozenych dat. | crypto_platform, io | – | `FakeService`, `KeysFixture`, `filesWith()`, `readAll()`, `in()`, `directoryContains()`, `modeOf()`, `checkWorks()`, `SecretFixture`, `replacement()` |
| `tests/crypto_platform/os_keystore/os_keystore_test.h` | Testy se skutecnym ulozistem OS jen na vyzadani (ITHACA_TEST_OS_KEYSTORE=1): je uloziste, je vyzadano, znacka pro ctest Skipped. | crypto_platform | – | `optedIn()`, `storeAvailable()`, `announceSkip()` |
| `tests/crypto_platform/os_keystore/test_device_keys.cpp` | Test PlatformDeviceKeys se skutecnym ulozistem OS, jen na vyzadani (audit C-07): ve slozce jen znacka bez tajemstvi, fail-closed pri chybejicim klici, osirelem klici a cizich pravech. | crypto_platform, crypto, io | – | `Fixture`, `filesIn()`, `markerOf()`, `readAll()`, `in()`, `scalarAccount()`, `CHECK()` |
| `tests/crypto_platform/os_keystore/test_secret_store.cpp` | Test PlatformSecretStore se skutecnym ulozistem OS, jen na vyzadani: ulozeni, nacteni, smazani a soubezne loadOrCreateSecret (regrese WIP: prepis tajemstvi). | crypto_platform | – | `Cleanup`, `directoryContains()`, `dir()`, `replacement()`, `seen()`, `codes()` |
| `tests/crypto_platform/platform_test_util.h` | Pomocnici testu uloziste OS: docasna slozka a jedinecne jmeno sluzby (polozky Keychain se nepotkaji mezi behy). | – | – | `processId()`, `_getpid()`, `uniqueName()`, `TempDir`, `TempDir()` |
| `tests/crypto_platform/test_device_keys.cpp` | Test PlatformDeviceKeys bez zapisu do uloziste OS: neplatne volby, Unsupported bez uloziste, jmena uloziste. Testy se skutecnym ulozistem: os_keystore/test_device_keys.cpp. | crypto_platform | – | – |
| `tests/crypto_platform/test_pair_presence.cpp` | Test vyhodnoceni paru klicu v cipu bez cipu (podvrzene vysledky otevreni): pulka paru = Format, ne NotFound. | crypto_platform | – | – |
| `tests/crypto_platform/test_secret_store.cpp` | Test PlatformSecretStore bez zapisu do uloziste OS: jmeno backendu, fail-closed vstupy, Unsupported bez uloziste. Testy se skutecnym ulozistem: os_keystore/test_secret_store.cpp. | crypto_platform | – | `secret()`, `too_big()`, `dir()` |
