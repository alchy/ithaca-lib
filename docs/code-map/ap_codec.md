# Mapa kódu – ithaca-lib: `ap_codec`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_cbor_h["<b>cbor.h</b><br/>CborValue<br/>unsignedInteger()<br/>bytes()<br/>text()<br/>boolean()<br/>array()<br/>map()<br/>asText()<br/>… +10"]:::c5
        n_include_ithaca_ap_codec_text_h["<b>text.h</b><br/>toHexLower()<br/>toHexUpper()<br/>fromHex()<br/>isValidUtf8()<br/>utf8PrefixSize()"]:::c5
        n_src_ap_codec_cbor_cpp["<b>cbor.cpp</b><br/>CborAccess<br/>appendEntry()<br/>writeHead()<br/>encodeText()<br/>encodeItem()<br/>Reader<br/>fail()<br/>take()<br/>… +21"]:::c5
        n_src_ap_codec_text_cpp["<b>text.cpp</b><br/>toHex()<br/>hexDigit()<br/>fromHex()<br/>utf8PrefixSize()<br/>ithaca::util::utf8PrefixSize()"]:::c5
    end
    subgraph n_sg_ap_tests["ap-tests"]
        n_tests_ap_support_ap_test_util_h["ap_test_util.h"]:::c2
    end
    subgraph n_sg_ap_c["ap_c"]
        n_src_ap_c_api_ap_c_cpp["ap_c.cpp"]:::c3
        n_src_ap_c_api_json_values_cpp["json_values.cpp"]:::c3
    end
    subgraph n_sg_ap_codec_tests["ap_codec-tests"]
        n_tests_ap_codec_example_ap_codec_cpp["example_ap_codec.cpp"]:::c6
        n_tests_ap_codec_test_cbor_cpp["test_cbor.cpp"]:::c6
        n_tests_ap_codec_test_text_cpp["test_text.cpp"]:::c6
    end
    subgraph n_sg_ap_connection["ap_connection"]
        n_src_ap_connection_dns_pin_cpp["dns_pin.cpp"]:::c7
    end
    subgraph n_sg_ap_connection_tests["ap_connection-tests"]
        n_tests_ap_connection_test_dns_pin_cpp["test_dns_pin.cpp"]:::c8
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_messages_h["messages.h"]:::c9
        n_src_ap_control_control_client_cpp["control_client.cpp"]:::c9
        n_src_ap_control_messages_cpp["messages.cpp"]:::c9
    end
    subgraph n_sg_ap_control_tests["ap_control-tests"]
        n_tests_ap_control_test_flows_v4_cpp["test_flows_v4.cpp"]:::c10
    end
    subgraph n_sg_ap_device["ap_device"]
        n_src_ap_device_candidates_h["candidates.h"]:::c11
        n_src_ap_device_direct_cpp["direct.cpp"]:::c11
        n_src_ap_device_punch_cpp["punch.cpp"]:::c11
        n_src_ap_device_route_share_cpp["route_share.cpp"]:::c11
    end
    subgraph n_sg_ap_device_tests["ap_device-tests"]
        n_tests_ap_device_test_route_share_cpp["test_route_share.cpp"]:::c12
    end
    subgraph n_sg_ap_events["ap_events"]
        n_src_ap_events_event_cpp["event.cpp"]:::c13
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_src_ap_identity_device_list_cpp["device_list.cpp"]:::c15
    end
    subgraph n_sg_ap_identity_tests["ap_identity-tests"]
        n_tests_ap_identity_test_device_list_cpp["test_device_list.cpp"]:::c16
    end
    subgraph n_sg_ap_profile["ap_profile"]
        n_src_ap_profile_profile_cpp["profile.cpp"]:::c19
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_src_ap_secure_auth_frame_cpp["auth_frame.cpp"]:::c21
        n_src_ap_secure_fingerprint_cpp["fingerprint.cpp"]:::c21
        n_src_ap_secure_pairing_cpp["pairing.cpp"]:::c21
    end
    subgraph n_sg_ap_secure_tests["ap_secure-tests"]
        n_tests_ap_secure_test_auth_frame_cpp["test_auth_frame.cpp"]:::c22
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_utf8_h["utf8.h"]:::c97
    end
    n_include_ithaca_ap_codec_cbor_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_codec_text_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_c_api_json_values_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_codec_cbor_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_codec_cbor_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_codec_text_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_codec_text_cpp --> n_include_ithaca_util_utf8_h
    n_src_ap_connection_dns_pin_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_control_control_client_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_control_messages_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_device_candidates_h --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_device_direct_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_device_punch_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_device_route_share_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_events_event_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_identity_device_list_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_identity_device_list_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_secure_auth_frame_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_secure_fingerprint_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_secure_pairing_cpp --> n_include_ithaca_ap_codec_text_h
    n_tests_ap_codec_example_ap_codec_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_tests_ap_codec_example_ap_codec_cpp --> n_include_ithaca_ap_codec_text_h
    n_tests_ap_codec_test_cbor_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_tests_ap_codec_test_text_cpp --> n_include_ithaca_ap_codec_text_h
    n_tests_ap_connection_test_dns_pin_cpp --> n_include_ithaca_ap_codec_text_h
    n_tests_ap_control_test_flows_v4_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_tests_ap_device_test_route_share_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_tests_ap_identity_test_device_list_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_tests_ap_secure_test_auth_frame_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_tests_ap_support_ap_test_util_h --> n_include_ithaca_ap_codec_text_h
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
| `include/ithaca/ap/codec/cbor.h` | Deterministicke CBOR protokolu ap (RFC 8949, 4.2.1): hodnota, koder a prisny dekoder. | core | any | `CborValue`, `unsignedInteger()`, `bytes()`, `text()`, `boolean()`, `array()`, `map()`, `asText()`, `at()`, `keyAt()`, `append()`, `set()`, `find()`, `hasExactKeys()`, `wipe()`, `CborWipeGuard`, `encodeCbor()`, `decodeCbor()` |
| `include/ithaca/ap/codec/text.h` | Drobne prevody textu pro protokol ap: hex <-> bajty a kontrola a kraceni UTF-8. | core | any | `toHexLower()`, `toHexUpper()`, `fromHex()`, `isValidUtf8()`, `utf8PrefixSize()` |
| `src/ap/codec/cbor.cpp` | Implementace deterministickeho koderu CBOR a prisneho dekoderu pro protokol ap. | – | any | `CborAccess`, `appendEntry()`, `writeHead()`, `encodeText()`, `encodeItem()`, `Reader`, `fail()`, `take()`, `head()`, `item()`, `CborValue::unsignedInteger()`, `CborValue::bytes()`, `CborValue::text()`, `CborValue::boolean()`, `CborValue::array()`, `CborValue::map()`, `CborValue::asText()`, `std::string_view()`, `CborValue::at()`, `CborValue::keyAt()`, `CborValue::append()`, `CborValue::set()`, `CborValue::find()`, `CborValue::hasExactKeys()`, `zeroMemory()`, `CborValue::wipe()`, `encodeCbor()`, `decodeCbor()`, `reader()` |
| `src/ap/codec/text.cpp` | Implementace prevodu hex <-> bajty a kontroly a kraceni UTF-8 (delegovane na ithaca::util::utf8). | util | any | `toHex()`, `hexDigit()`, `fromHex()`, `utf8PrefixSize()`, `ithaca::util::utf8PrefixSize()` |
