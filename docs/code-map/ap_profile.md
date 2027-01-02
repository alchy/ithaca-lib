# Mapa kódu – ithaca-lib: `ap_profile`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_profile["ap_profile"]
        n_include_ithaca_ap_profile_profile_h["<b>profile.h</b><br/>RegistrationState<br/>registrationStateName()<br/>Settings<br/>ServicePin<br/>Profile<br/>Options<br/>open()<br/>keyStore()<br/>… +27"]:::c19
        n_src_ap_profile_profile_cpp["<b>profile.cpp</b><br/>fileExists()<br/>std::filesystem::is_regular_file()<br/>surelyMissing()<br/>readFailure()<br/>removeFile()<br/>LockedDeviceKeys<br/>sign()<br/>signingPublicKey()<br/>… +52"]:::c19
        n_src_ap_profile_system_info_cpp["<b>system_info.cpp</b><br/>toUtf8()<br/>utf8()<br/>environmentOr()<br/>hostName()<br/>osAccountName()<br/>osVersion()"]:::c19
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_text_h["text.h"]:::c5
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_control_client_h["control_client.h"]:::c9
        n_include_ithaca_ap_control_messages_h["messages.h"]:::c9
    end
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_device_h["device.h"]:::c11
    end
    subgraph n_sg_ap_device_tests["ap_device-tests"]
        n_tests_ap_device_test_device_cpp["test_device.cpp"]:::c12
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_device_list_h["device_list.h"]:::c15
    end
    subgraph n_sg_ap_profile_tests["ap_profile-tests"]
        n_tests_ap_profile_test_profile_cpp["test_profile.cpp"]:::c20
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
        n_include_ithaca_ap_secure_types_h["types.h"]:::c21
    end
    subgraph n_sg_ap_transport["ap_transport"]
        n_include_ithaca_ap_transport_relay_address_h["relay_address.h"]:::c24
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
        n_include_ithaca_core_version_h["version.h"]:::c50
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_device_keys_h["device_keys.h"]:::c52
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c52
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c52
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_json_file_h["json_file.h"]:::c69
        n_include_ithaca_io_layered_config_h["layered_config.h"]:::c69
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c69
        n_include_ithaca_io_private_file_h["private_file.h"]:::c69
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c97
        n_include_ithaca_util_crc32_h["crc32.h"]:::c97
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c97
    end
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_profile_profile_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_ap_control_control_client_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_ap_control_messages_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_ap_transport_relay_address_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_crypto_x25519_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_ap_profile_profile_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_core_version_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_io_json_file_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_io_layered_config_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_io_private_file_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_util_config_dir_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_util_crc32_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_ap_profile_system_info_cpp --> n_include_ithaca_ap_profile_profile_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_profile_profile_h
    n_tests_ap_profile_test_profile_cpp --> n_include_ithaca_ap_profile_profile_h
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
| `include/ithaca/ap/profile/profile.h` | Profil zarizeni na disku: klice zarizeni (softwarove uloziste), nastaveni, ucet, podepsany seznam zarizeni a pripnuty klic sluzby relay; atomicke zapisy, zamek proti druhemu procesu. | core, crypto, ap_secure, ap_control, ap_transport | any | `RegistrationState`, `registrationStateName()`, `Settings`, `ServicePin`, `Profile`, `Options`, `open()`, `keyStore()`, `deviceInfo()`, `settings()`, `setSetting()`, `registrationState()`, `account()`, `accountRealm()`, `highestDeviceListVersion()`, `storeAccount()`, `storeDeviceList()`, `setAccountLost()`, `clearAccount()`, `rotateUnregisteredKeys()`, `servicePin()`, `pinServiceKey()`, `forgetServicePin()`, `releaseFiles()`, `filesReleased()`, `create()`, `load()`, `loadSettings()`, `loadAccount()`, `writeState()`, `file()`, `hostName()`, `osAccountName()`, `osVersion()`, `libraryVersion()` |
| `src/ap/profile/profile.cpp` | Profil zarizeni na disku: zalozeni a nacteni slozky profilu, softwarove uloziste klicu, ucet a seznam zarizeni s pravidly prijeti, pripnuti klice sluzby. | core, util, io, crypto, ap_codec, ap_secure, ap_identity | any | `fileExists()`, `std::filesystem::is_regular_file()`, `surelyMissing()`, `readFailure()`, `removeFile()`, `LockedDeviceKeys`, `sign()`, `signingPublicKey()`, `agree()`, `keyAgreementPublicKey()`, `deleteStoredKeys()`, `rotateStoredKeys()`, `replace()`, `writeKeys()`, `content()`, `io::writePrivateFile()`, `readKeys()`, `buffer()`, `validLogLevel()`, `validRealm()`, `validName()`, `std::none_of()`, `hiddenControlAt()`, `validNewName()`, `limitedName()`, `identity::acceptDeviceList()`, `registrationStateName()`, `libraryVersion()`, `Profile::file()`, `util::u8str()`, `Profile::open()`, `profile()`, `Profile::create()`, `writeState()`, `Profile::loadSettings()`, `okStatus()`, `Profile::load()`, `loadAccount()`, `Profile::loadAccount()`, `Profile::writeState()`, `Profile::deviceInfo()`, `Profile::settings()`, `lock()`, `Profile::releaseFiles()`, `Profile::filesReleased()`, `Profile::setSetting()`, `name()`, `Profile::registrationState()`, `Profile::account()`, `Profile::accountRealm()`, `Profile::highestDeviceListVersion()`, `Profile::storeAccount()`, `Profile::storeDeviceList()`, `Profile::setAccountLost()`, `Profile::clearAccount()`, `Profile::rotateUnregisteredKeys()`, `shared_keys()`, `Profile::servicePin()`, `Profile::pinServiceKey()`, `Profile::forgetServicePin()` |
| `src/ap/profile/system_info.cpp` | Udaje o pocitaci pro profil a device_info: jmeno pocitace, ucet OS a verze OS (Windows, POSIX). | – | any | `toUtf8()`, `utf8()`, `environmentOr()`, `hostName()`, `osAccountName()`, `osVersion()` |
