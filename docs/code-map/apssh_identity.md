# Mapa kódu – ithaca-lib: `apssh_identity`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_identity["apssh_identity"]
        n_include_ithaca_apssh_identity_device_list_h["<b>device_list.h</b><br/>deviceClassName()<br/>DeviceEntry<br/>DeviceList<br/>encodeDeviceList()<br/>parseDeviceList()<br/>deviceListHash()<br/>SignedDeviceList<br/>encodeSignedDeviceList()<br/>… +9"]:::c18
        n_include_ithaca_apssh_identity_device_list_keeper_h["<b>device_list_keeper.h</b><br/>ListSource<br/>listSourceName()<br/>DeviceListKeeper<br/>DeviceListKeeper()<br/>accept()<br/>listState()<br/>signedDeviceList()<br/>isMember()"]:::c18
        n_src_apssh_identity_device_list_cpp["<b>device_list.cpp</b><br/>validUserId()<br/>std::all_of()<br/>validRealm()<br/>validDeviceName()<br/>isZeroHash()<br/>arrayOf()<br/>encodeEntry()<br/>parseEntry()<br/>… +18"]:::c18
        n_src_apssh_identity_device_list_keeper_cpp["<b>device_list_keeper.cpp</b><br/>listSourceName()<br/>DeviceListKeeper::accept()<br/>DeviceListKeeper::listState()<br/>DeviceListKeeper::acceptPeerList()<br/>DeviceListKeeper::isMember()<br/>hasList()"]:::c18
    end
    subgraph n_sg_apssh_c["apssh_c"]
        n_src_apssh_c_api_apssh_c_cpp["apssh_c.cpp"]:::c4
        n_src_apssh_c_api_apssh_c_device_cpp["apssh_c_device.cpp"]:::c4
    end
    subgraph n_sg_apssh_codec["apssh_codec"]
        n_include_ithaca_apssh_codec_cbor_h["cbor.h"]:::c8
        n_include_ithaca_apssh_codec_text_h["text.h"]:::c8
    end
    subgraph n_sg_apssh_control["apssh_control"]
        n_include_ithaca_apssh_control_control_client_h["control_client.h"]:::c12
        n_include_ithaca_apssh_control_device_session_h["device_session.h"]:::c12
        n_include_ithaca_apssh_control_messages_h["messages.h"]:::c12
        n_src_apssh_control_helpers_h["helpers.h"]:::c12
    end
    subgraph n_sg_apssh_control_tests["apssh_control-tests"]
        n_tests_apssh_control_control_test_relay_h["control_test_relay.h"]:::c13
        n_tests_apssh_control_test_device_session_cpp["test_device_session.cpp"]:::c13
    end
    subgraph n_sg_apssh_device["apssh_device"]
        n_src_apssh_device_device_cpp["device.cpp"]:::c14
    end
    subgraph n_sg_apssh_events["apssh_events"]
        n_include_ithaca_apssh_events_event_h["event.h"]:::c16
    end
    subgraph n_sg_apssh_identity_tests["apssh_identity-tests"]
        n_tests_apssh_identity_example_apssh_identity_cpp["example_apssh_identity.cpp"]:::c19
        n_tests_apssh_identity_test_device_list_cpp["test_device_list.cpp"]:::c19
        n_tests_apssh_identity_test_device_list_keeper_cpp["test_device_list_keeper.cpp"]:::c19
    end
    subgraph n_sg_apssh_local_ui["apssh_local_ui"]
        n_src_apssh_local_ui_local_service_cpp["local_service.cpp"]:::c20
    end
    subgraph n_sg_apssh_profile["apssh_profile"]
        n_src_apssh_profile_profile_cpp["profile.cpp"]:::c22
    end
    subgraph n_sg_apssh_profile_tests["apssh_profile-tests"]
        n_tests_apssh_profile_test_profile_cpp["test_profile.cpp"]:::c23
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_device_list_port_h["device_list_port.h"]:::c24
        n_include_ithaca_apssh_secure_fingerprint_h["fingerprint.h"]:::c24
        n_include_ithaca_apssh_secure_signatures_h["signatures.h"]:::c24
        n_include_ithaca_apssh_secure_types_h["types.h"]:::c24
    end
    subgraph n_sg_apssh_secure_tests["apssh_secure-tests"]
        n_tests_apssh_secure_test_device_channel_cpp["test_device_channel.cpp"]:::c25
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c39
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_hash_h["hash.h"]:::c41
        n_include_ithaca_crypto_p256_h["p256.h"]:::c41
    end
    subgraph n_sg_examples["examples"]
        n_examples_apssh_main_cpp["main.cpp"]:::c43
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c50
    end
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_apssh_identity_device_list_keeper_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_apssh_identity_device_list_keeper_h
    n_include_ithaca_apssh_control_messages_h --> n_include_ithaca_apssh_identity_device_list_h
    n_include_ithaca_apssh_identity_device_list_h --> n_include_ithaca_apssh_secure_types_h
    n_include_ithaca_apssh_identity_device_list_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_identity_device_list_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_apssh_identity_device_list_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_apssh_identity_device_list_h --> n_include_ithaca_log_log_h
    n_include_ithaca_apssh_identity_device_list_keeper_h --> n_include_ithaca_apssh_identity_device_list_h
    n_include_ithaca_apssh_identity_device_list_keeper_h --> n_include_ithaca_apssh_secure_device_list_port_h
    n_include_ithaca_apssh_identity_device_list_keeper_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_identity_device_list_keeper_h --> n_include_ithaca_log_log_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_src_apssh_c_api_apssh_c_device_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_src_apssh_control_helpers_h --> n_include_ithaca_apssh_identity_device_list_h
    n_src_apssh_device_device_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_src_apssh_identity_device_list_cpp --> n_include_ithaca_apssh_codec_cbor_h
    n_src_apssh_identity_device_list_cpp --> n_include_ithaca_apssh_codec_text_h
    n_src_apssh_identity_device_list_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_identity_device_list_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_src_apssh_identity_device_list_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_src_apssh_identity_device_list_cpp --> n_include_ithaca_apssh_secure_signatures_h
    n_src_apssh_identity_device_list_keeper_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_identity_device_list_keeper_cpp --> n_include_ithaca_apssh_identity_device_list_keeper_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_src_apssh_profile_profile_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_tests_apssh_control_control_test_relay_h --> n_include_ithaca_apssh_identity_device_list_h
    n_tests_apssh_control_test_device_session_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_tests_apssh_identity_example_apssh_identity_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_tests_apssh_identity_example_apssh_identity_cpp --> n_include_ithaca_apssh_identity_device_list_keeper_h
    n_tests_apssh_identity_test_device_list_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_tests_apssh_identity_test_device_list_keeper_cpp --> n_include_ithaca_apssh_identity_device_list_keeper_h
    n_tests_apssh_profile_test_profile_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_tests_apssh_secure_test_device_channel_cpp --> n_include_ithaca_apssh_identity_device_list_keeper_h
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
| `include/ithaca/apssh/identity/device_list.h` | Seznam zarizeni podepsany uzivatelskym klicem: kodovani, prisny rozbor, podpis, pravidla prijeti a nova verze. | core, crypto, log, apssh_secure | any | `deviceClassName()`, `DeviceEntry`, `DeviceList`, `encodeDeviceList()`, `parseDeviceList()`, `deviceListHash()`, `SignedDeviceList`, `encodeSignedDeviceList()`, `decodeSignedDeviceList()`, `signDeviceList()`, `listVerdictName()`, `Account`, `ListDecision`, `acceptDeviceList()`, `isDeviceInList()`, `NewDevice`, `SignedListResult` |
| `include/ithaca/apssh/identity/device_list_keeper.h` | DeviceListKeeper: drzeny seznam zarizeni uctu v pameti, pravidla prijeti s logem a port DeviceListPort pro apssh obal. | core, log, apssh_secure | any | `ListSource`, `listSourceName()`, `DeviceListKeeper`, `DeviceListKeeper()`, `accept()`, `listState()`, `signedDeviceList()`, `isMember()` |
| `src/apssh/identity/device_list.cpp` | Implementace seznamu zarizeni: deterministicke kodovani, prisny rozbor, podpis, pravidla prijeti, nova verze. | apssh_codec, apssh_events, apssh_secure | any | `validUserId()`, `std::all_of()`, `validRealm()`, `validDeviceName()`, `isZeroHash()`, `arrayOf()`, `encodeEntry()`, `parseEntry()`, `listSignatureInput()`, `input()`, `foldCase()`, `foldedName()`, `entryFor()`, `signNewList()`, `deviceClassName()`, `listVerdictName()`, `encodeDeviceList()`, `parseDeviceList()`, `encodeSignedDeviceList()`, `codec::encodeCbor()`, `decodeSignedDeviceList()`, `signDeviceList()`, `acceptDeviceList()`, `isDeviceInList()`, `std::any_of()`, `nextVersionOf()` |
| `src/apssh/identity/device_list_keeper.cpp` | Implementace DeviceListKeeper: drzeny seznam, pravidla prijeti s udalostmi logu a port pro apssh obal. | apssh_events | any | `listSourceName()`, `DeviceListKeeper::accept()`, `DeviceListKeeper::listState()`, `DeviceListKeeper::acceptPeerList()`, `DeviceListKeeper::isMember()`, `hasList()` |
