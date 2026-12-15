# Mapa kódu – ithaca-lib: `ap_identity`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_contact_directory_h["<b>contact_directory.h</b><br/>ContactRecord<br/>ContactDirectory<br/>pin()<br/>update()<br/>remove()<br/>find()<br/>findByDevice()<br/>list()<br/>… +5"]:::c15
        n_include_ithaca_ap_identity_contact_invite_h["<b>contact_invite.h</b><br/>InviteCode<br/>createInviteCode()<br/>formatInviteCode()<br/>parseInviteCode()<br/>InviteBundle<br/>encodeInviteBundle()<br/>decodeInviteBundle()<br/>openInviteBoxA()<br/>… +2"]:::c15
        n_include_ithaca_ap_identity_device_list_h["<b>device_list.h</b><br/>deviceClassName()<br/>DeviceEntry<br/>DeviceList<br/>encodeDeviceList()<br/>parseDeviceList()<br/>deviceListHash()<br/>SignedDeviceList<br/>encodeSignedDeviceList()<br/>… +9"]:::c15
        n_include_ithaca_ap_identity_device_list_keeper_h["<b>device_list_keeper.h</b><br/>ListSource<br/>listSourceName()<br/>DeviceListKeeper<br/>DeviceListKeeper()<br/>accept()<br/>listState()<br/>signedDeviceList()<br/>isMember()"]:::c15
        n_src_ap_identity_contact_directory_cpp["<b>contact_directory.cpp</b><br/>makeRecord()<br/>ContactDirectory::overlaps()<br/>ContactDirectory::pin()<br/>lock()<br/>ContactDirectory::update()<br/>ContactDirectory::remove()<br/>ContactDirectory::find()<br/>ContactDirectory::findByDevice()<br/>… +4"]:::c15
        n_src_ap_identity_contact_invite_cpp["<b>contact_invite.cpp</b><br/>checksum()<br/>validLabel()<br/>validName()<br/>std::all_of()<br/>info()<br/>crypto::hkdfSha256()<br/>sealBox()<br/>box()<br/>… +12"]:::c15
        n_src_ap_identity_device_list_cpp["<b>device_list.cpp</b><br/>validUserId()<br/>std::all_of()<br/>validRealm()<br/>validDeviceName()<br/>isZeroHash()<br/>arrayOf()<br/>encodeEntry()<br/>parseEntry()<br/>… +18"]:::c15
        n_src_ap_identity_device_list_keeper_cpp["<b>device_list_keeper.cpp</b><br/>listSourceName()<br/>DeviceListKeeper::accept()<br/>DeviceListKeeper::listState()<br/>DeviceListKeeper::acceptPeerList()<br/>DeviceListKeeper::isMember()<br/>hasList()"]:::c15
    end
    subgraph n_sg_ap_c["ap_c"]
        n_src_ap_c_api_ap_c_cpp["ap_c.cpp"]:::c3
        n_src_ap_c_api_ap_c_device_cpp["ap_c_device.cpp"]:::c3
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_cbor_h["cbor.h"]:::c5
        n_include_ithaca_ap_codec_text_h["text.h"]:::c5
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_control_client_h["control_client.h"]:::c9
        n_include_ithaca_ap_control_device_session_h["device_session.h"]:::c9
        n_include_ithaca_ap_control_messages_h["messages.h"]:::c9
        n_src_ap_control_helpers_h["helpers.h"]:::c9
    end
    subgraph n_sg_ap_control_tests["ap_control-tests"]
        n_tests_ap_control_control_test_relay_h["control_test_relay.h"]:::c10
        n_tests_ap_control_test_client_cpp["test_client.cpp"]:::c10
        n_tests_ap_control_test_contact_session_cpp["test_contact_session.cpp"]:::c10
        n_tests_ap_control_test_device_session_cpp["test_device_session.cpp"]:::c10
    end
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_device_h["device.h"]:::c11
        n_src_ap_device_device_cpp["device.cpp"]:::c11
    end
    subgraph n_sg_ap_events["ap_events"]
        n_include_ithaca_ap_events_event_h["event.h"]:::c13
    end
    subgraph n_sg_ap_identity_tests["ap_identity-tests"]
        n_tests_ap_identity_example_ap_identity_cpp["example_ap_identity.cpp"]:::c16
        n_tests_ap_identity_test_contact_invite_cpp["test_contact_invite.cpp"]:::c16
        n_tests_ap_identity_test_device_list_cpp["test_device_list.cpp"]:::c16
        n_tests_ap_identity_test_device_list_keeper_cpp["test_device_list_keeper.cpp"]:::c16
    end
    subgraph n_sg_ap_profile["ap_profile"]
        n_src_ap_profile_profile_cpp["profile.cpp"]:::c19
    end
    subgraph n_sg_ap_profile_tests["ap_profile-tests"]
        n_tests_ap_profile_test_profile_cpp["test_profile.cpp"]:::c20
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_device_list_port_h["device_list_port.h"]:::c21
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
        n_include_ithaca_ap_secure_random_source_h["random_source.h"]:::c21
        n_include_ithaca_ap_secure_signatures_h["signatures.h"]:::c21
        n_include_ithaca_ap_secure_types_h["types.h"]:::c21
    end
    subgraph n_sg_ap_secure_tests["ap_secure-tests"]
        n_tests_ap_secure_test_device_channel_cpp["test_device_channel.cpp"]:::c22
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c34
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_aead_h["aead.h"]:::c36
        n_include_ithaca_crypto_hash_h["hash.h"]:::c36
        n_include_ithaca_crypto_p256_h["p256.h"]:::c36
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c45
    end
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_identity_contact_directory_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_identity_device_list_keeper_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_ap_identity_contact_directory_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_ap_identity_device_list_keeper_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_ap_identity_device_list_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_identity_contact_directory_h
    n_include_ithaca_ap_identity_contact_directory_h --> n_include_ithaca_ap_identity_device_list_h
    n_include_ithaca_ap_identity_contact_directory_h --> n_include_ithaca_ap_secure_device_list_port_h
    n_include_ithaca_ap_identity_contact_directory_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_identity_contact_directory_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_ap_identity_contact_directory_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_identity_contact_invite_h --> n_include_ithaca_ap_secure_random_source_h
    n_include_ithaca_ap_identity_contact_invite_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_identity_contact_invite_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_identity_contact_invite_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_identity_device_list_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_identity_device_list_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_identity_device_list_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_ap_identity_device_list_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_identity_device_list_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_identity_device_list_keeper_h --> n_include_ithaca_ap_identity_device_list_h
    n_include_ithaca_ap_identity_device_list_keeper_h --> n_include_ithaca_ap_secure_device_list_port_h
    n_include_ithaca_ap_identity_device_list_keeper_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_identity_device_list_keeper_h --> n_include_ithaca_log_log_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_src_ap_c_api_ap_c_device_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_src_ap_control_helpers_h --> n_include_ithaca_ap_identity_device_list_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_src_ap_identity_contact_directory_cpp --> n_include_ithaca_ap_identity_contact_directory_h
    n_src_ap_identity_contact_invite_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_identity_contact_invite_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_identity_contact_invite_cpp --> n_include_ithaca_ap_identity_contact_invite_h
    n_src_ap_identity_contact_invite_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_identity_contact_invite_cpp --> n_include_ithaca_crypto_aead_h
    n_src_ap_identity_contact_invite_cpp --> n_include_ithaca_crypto_hash_h
    n_src_ap_identity_device_list_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_identity_device_list_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_identity_device_list_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_identity_device_list_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_src_ap_identity_device_list_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_identity_device_list_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_identity_device_list_keeper_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_identity_device_list_keeper_cpp --> n_include_ithaca_ap_identity_device_list_keeper_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_control_control_test_relay_h --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_control_test_client_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_control_test_contact_session_cpp --> n_include_ithaca_ap_identity_contact_directory_h
    n_tests_ap_control_test_contact_session_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_control_test_device_session_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_identity_example_ap_identity_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_identity_example_ap_identity_cpp --> n_include_ithaca_ap_identity_device_list_keeper_h
    n_tests_ap_identity_test_contact_invite_cpp --> n_include_ithaca_ap_identity_contact_invite_h
    n_tests_ap_identity_test_device_list_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_identity_test_device_list_keeper_cpp --> n_include_ithaca_ap_identity_device_list_keeper_h
    n_tests_ap_profile_test_profile_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_identity_device_list_keeper_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/ap/identity/contact_directory.h` | ContactDirectory: registr kontaktu na zarizeni - pripnuty uzivatelsky klic a podepsany seznam zarizeni kazdeho kontaktu; port ap obalu pro relace mezi ucty. | core, crypto, ap_secure | any | `ContactRecord`, `ContactDirectory`, `pin()`, `update()`, `remove()`, `find()`, `findByDevice()`, `list()`, `changeCount()`, `overlaps()`, `ContactPeerPort`, `acceptContactList()`, `isMember()` |
| `include/ithaca/ap/identity/contact_invite.h` | Osobni pozvanka do kontaktu: kod (uchyt, tajemstvi, kontrolni soucet), klice a boxy, balik s klicem a seznamem, kod bezpecnosti dvojice. | core, crypto, ap_secure | any | `InviteCode`, `createInviteCode()`, `formatInviteCode()`, `parseInviteCode()`, `InviteBundle`, `encodeInviteBundle()`, `decodeInviteBundle()`, `openInviteBoxA()`, `inviteSecurityCode()`, `inviteSecurityCodeDisplay()` |
| `include/ithaca/ap/identity/device_list.h` | Seznam zarizeni podepsany uzivatelskym klicem: kodovani, prisny rozbor, podpis, pravidla prijeti a nova verze. | core, crypto, log, ap_secure | any | `deviceClassName()`, `DeviceEntry`, `DeviceList`, `encodeDeviceList()`, `parseDeviceList()`, `deviceListHash()`, `SignedDeviceList`, `encodeSignedDeviceList()`, `decodeSignedDeviceList()`, `signDeviceList()`, `listVerdictName()`, `Account`, `ListDecision`, `acceptDeviceList()`, `isDeviceInList()`, `NewDevice`, `SignedListResult` |
| `include/ithaca/ap/identity/device_list_keeper.h` | DeviceListKeeper: drzeny seznam zarizeni uctu v pameti, pravidla prijeti s logem a port DeviceListPort pro ap obal. | core, log, ap_secure | any | `ListSource`, `listSourceName()`, `DeviceListKeeper`, `DeviceListKeeper()`, `accept()`, `listState()`, `signedDeviceList()`, `isMember()` |
| `src/ap/identity/contact_directory.cpp` | Implementace ContactDirectory a ContactPeerPort: pripnuti klice a seznamu kontaktu, aktualizace pravidly prijeti, vyhledani podle zarizeni. | – | any | `makeRecord()`, `ContactDirectory::overlaps()`, `ContactDirectory::pin()`, `lock()`, `ContactDirectory::update()`, `ContactDirectory::remove()`, `ContactDirectory::find()`, `ContactDirectory::findByDevice()`, `ContactDirectory::list()`, `ContactDirectory::changeCount()`, `ContactPeerPort::acceptContactList()`, `ContactPeerPort::isMember()` |
| `src/ap/identity/contact_invite.cpp` | Implementace osobni pozvanky: kod Crockford base32, HKDF a AES-256-GCM boxy, balik CBOR, kod bezpecnosti dvojice. | crypto, ap_codec, ap_secure | any | `checksum()`, `validLabel()`, `validName()`, `std::all_of()`, `info()`, `crypto::hkdfSha256()`, `sealBox()`, `box()`, `openBox()`, `nonce()`, `rest()`, `decodeInviteBundle()`, `digitOf()`, `createInviteCode()`, `formatInviteCode()`, `parseInviteCode()`, `encodeInviteBundle()`, `codec::encodeCbor()`, `openInviteBoxA()`, `inviteSecurityCode()` |
| `src/ap/identity/device_list.cpp` | Implementace seznamu zarizeni: deterministicke kodovani, prisny rozbor, podpis, pravidla prijeti, nova verze. | ap_codec, ap_events, ap_secure | any | `validUserId()`, `std::all_of()`, `validRealm()`, `validDeviceName()`, `isZeroHash()`, `arrayOf()`, `encodeEntry()`, `parseEntry()`, `listSignatureInput()`, `input()`, `foldCase()`, `foldedName()`, `entryFor()`, `signNewList()`, `deviceClassName()`, `listVerdictName()`, `encodeDeviceList()`, `parseDeviceList()`, `encodeSignedDeviceList()`, `codec::encodeCbor()`, `decodeSignedDeviceList()`, `signDeviceList()`, `acceptDeviceList()`, `isDeviceInList()`, `std::any_of()`, `nextVersionOf()` |
| `src/ap/identity/device_list_keeper.cpp` | Implementace DeviceListKeeper: drzeny seznam, pravidla prijeti s udalostmi logu a port pro ap obal. | ap_events | any | `listSourceName()`, `DeviceListKeeper::accept()`, `DeviceListKeeper::listState()`, `DeviceListKeeper::acceptPeerList()`, `DeviceListKeeper::isMember()`, `hasList()` |
