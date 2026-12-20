# Mapa kódu – ithaca-lib: `ap_c`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_c["ap_c"]
        n_include_ithaca_ap_ap_c_h["<b>ap_c.h</b><br/>ap_api_version()<br/>ap_buffer_free()<br/>ap_last_error()<br/>ap_last_error_json()<br/>ap_error_name()<br/>ap_device_keys_generate()<br/>ap_device_keys_from_serialized()<br/>ap_device_keys_from_callbacks()<br/>… +172"]:::c3
        n_include_ithaca_ap_ap_c_h["<b>ap_c.h</b><br/>ap_api_version()<br/>ap_buffer_free()<br/>ap_last_error()<br/>ap_last_error_json()<br/>ap_error_name()<br/>ap_device_keys_generate()<br/>ap_device_keys_from_serialized()<br/>ap_device_keys_from_callbacks()<br/>… +172"]:::c3
        n_include_ithaca_ap_ap_c_h["<b>ap_c.h</b><br/>ap_api_version()<br/>ap_buffer_free()<br/>ap_last_error()<br/>ap_last_error_json()<br/>ap_error_name()<br/>ap_device_keys_generate()<br/>ap_device_keys_from_serialized()<br/>ap_device_keys_from_callbacks()<br/>… +172"]:::c3
        n_include_ithaca_ap_ap_c_extension_h["<b>ap_c_extension.h</b><br/>finishCall()<br/>guardedCall()<br/>giveBytes()<br/>giveText()<br/>resetBuffer()<br/>hexOf()<br/>parseObject()<br/>ObjectReader<br/>… +17"]:::c3
        n_src_ap_c_api_ap_c_cpp["<b>ap_c.cpp</b><br/>sharedLogger()<br/>LogScope<br/>errorCategoryName()<br/>finish()<br/>guarded()<br/>give()<br/>okStatus()<br/>reset()<br/>… +110"]:::c3
        n_src_ap_c_api_ap_c_connection_cpp["<b>ap_c_connection.cpp</b><br/>ap_connection<br/>ap_session_connection<br/>readTransportText()<br/>c_api::readTransport()<br/>clientStateName()<br/>linkEventJson()<br/>connectionEventJson()<br/>c_api::clientEventJson()<br/>… +42"]:::c3
        n_src_ap_c_api_ap_c_device_cpp["<b>ap_c_device.cpp</b><br/>onDevice()<br/>onSession()<br/>fixedArray()<br/>putCode()<br/>requestJson()<br/>incomingJson()<br/>Overloaded<br/>eventJson()<br/>… +59"]:::c3
        n_src_ap_c_api_ap_c_primitives_cpp["<b>ap_c_primitives.cpp</b><br/>ap_sha256_stream<br/>textOf()<br/>giveDecoded()<br/>ap_base32_encode()<br/>ap_base32_decode()<br/>ap_crockford_encode()<br/>ap_crockford_decode()<br/>ap_base45_encode()<br/>… +9"]:::c3
        n_src_ap_c_api_c_api_support_h["<b>c_api_support.h</b><br/>LogRecord<br/>ThreadLog<br/>coreLogger()<br/>setThreadLog()<br/>takeLogJson()<br/>finishCall()<br/>guardedCall()<br/>giveBytes()<br/>… +8"]:::c3
        n_src_ap_c_api_device_handles_h["<b>device_handles.h</b><br/>ap_device<br/>ap_device_session"]:::c3
        n_src_ap_c_api_json_values_cpp["<b>json_values.cpp</b><br/>enumFromName()<br/>readEnum()<br/>readDeviceClass()<br/>deviceAddEndName()<br/>deviceStatusJson()<br/>parseObject()<br/>ObjectReader::fail()<br/>ObjectReader::has()<br/>… +40"]:::c3
        n_src_ap_c_api_json_values_h["<b>json_values.h</b><br/>deviceInfoJson()<br/>pendingJson()<br/>clientEventJson()<br/>sessionEventJson()<br/>commandJson()<br/>wireMessagesJson()<br/>closeReasonText()<br/>deviceInfoFromJson()<br/>… +11"]:::c3
    end
    subgraph n_sg_ap_c_tests["ap_c-tests"]
        n_tests_ap_c_api_header_check_c["header_check.c"]:::c4
        n_tests_ap_c_api_header_order_check_c["header_order_check.c"]:::c4
        n_tests_ap_c_api_test_ap_c_cpp["test_ap_c.cpp"]:::c4
        n_tests_ap_c_api_test_ap_c_extension_cpp["test_ap_c_extension.cpp"]:::c4
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_text_h["text.h"]:::c5
    end
    subgraph n_sg_ap_connection["ap_connection"]
        n_include_ithaca_ap_connection_compat_h["compat.h"]:::c7
        n_include_ithaca_ap_connection_control_connection_h["control_connection.h"]:::c7
        n_include_ithaca_ap_connection_session_connection_h["session_connection.h"]:::c7
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_control_client_h["control_client.h"]:::c9
        n_include_ithaca_ap_control_control_server_h["control_server.h"]:::c9
    end
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_device_h["device.h"]:::c11
    end
    subgraph n_sg_ap_events["ap_events"]
        n_include_ithaca_ap_events_event_h["event.h"]:::c13
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_device_list_h["device_list.h"]:::c15
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
        n_include_ithaca_ap_secure_random_source_h["random_source.h"]:::c21
        n_include_ithaca_ap_secure_seal_h["seal.h"]:::c21
        n_include_ithaca_ap_secure_signatures_h["signatures.h"]:::c21
    end
    subgraph n_sg_ap_transport["ap_transport"]
        n_include_ithaca_ap_transport_relay_address_h["relay_address.h"]:::c24
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_base32_h["base32.h"]:::c50
        n_include_ithaca_core_base45_h["base45.h"]:::c50
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_argon2_h["argon2.h"]:::c52
        n_include_ithaca_crypto_blake2b_h["blake2b.h"]:::c52
        n_include_ithaca_crypto_device_keys_h["device_keys.h"]:::c52
        n_include_ithaca_crypto_hash_h["hash.h"]:::c52
        n_include_ithaca_crypto_p256_h["p256.h"]:::c52
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c52
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c52
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c52
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_private_file_h["private_file.h"]:::c66
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c68
    end
    n_include_ithaca_ap_ap_c_extension_h --> n_include_ithaca_ap_ap_c_h
    n_include_ithaca_ap_ap_c_extension_h --> n_include_ithaca_ap_device_device_h
    n_include_ithaca_ap_ap_c_extension_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_ap_c_extension_h --> n_include_ithaca_crypto_device_keys_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_ap_c_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_control_control_client_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_control_control_server_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_secure_random_source_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_secure_seal_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_crypto_p256_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_crypto_x25519_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_log_log_h
    n_src_ap_c_api_ap_c_cpp --> n_src_ap_c_api_c_api_support_h
    n_src_ap_c_api_ap_c_cpp --> n_src_ap_c_api_json_values_h
    n_src_ap_c_api_ap_c_connection_cpp --> n_include_ithaca_ap_ap_c_h
    n_src_ap_c_api_ap_c_connection_cpp --> n_include_ithaca_ap_connection_compat_h
    n_src_ap_c_api_ap_c_connection_cpp --> n_include_ithaca_ap_connection_control_connection_h
    n_src_ap_c_api_ap_c_connection_cpp --> n_include_ithaca_ap_connection_session_connection_h
    n_src_ap_c_api_ap_c_connection_cpp --> n_include_ithaca_ap_transport_relay_address_h
    n_src_ap_c_api_ap_c_connection_cpp --> n_src_ap_c_api_c_api_support_h
    n_src_ap_c_api_ap_c_connection_cpp --> n_src_ap_c_api_json_values_h
    n_src_ap_c_api_ap_c_device_cpp --> n_include_ithaca_ap_ap_c_h
    n_src_ap_c_api_ap_c_device_cpp --> n_include_ithaca_ap_device_device_h
    n_src_ap_c_api_ap_c_device_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_src_ap_c_api_ap_c_device_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_c_api_ap_c_device_cpp --> n_src_ap_c_api_c_api_support_h
    n_src_ap_c_api_ap_c_device_cpp --> n_src_ap_c_api_device_handles_h
    n_src_ap_c_api_ap_c_device_cpp --> n_src_ap_c_api_json_values_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_core_base32_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_core_base45_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_crypto_argon2_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_crypto_blake2b_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_crypto_hash_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_io_private_file_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_src_ap_c_api_c_api_support_h
    n_src_ap_c_api_c_api_support_h --> n_include_ithaca_ap_ap_c_h
    n_src_ap_c_api_c_api_support_h --> n_include_ithaca_ap_connection_control_connection_h
    n_src_ap_c_api_c_api_support_h --> n_include_ithaca_ap_control_control_client_h
    n_src_ap_c_api_c_api_support_h --> n_include_ithaca_ap_secure_random_source_h
    n_src_ap_c_api_c_api_support_h --> n_include_ithaca_core_result_h
    n_src_ap_c_api_c_api_support_h --> n_include_ithaca_log_log_h
    n_src_ap_c_api_c_api_support_h --> n_src_ap_c_api_json_values_h
    n_src_ap_c_api_device_handles_h --> n_include_ithaca_ap_ap_c_h
    n_src_ap_c_api_device_handles_h --> n_include_ithaca_ap_ap_c_extension_h
    n_src_ap_c_api_device_handles_h --> n_include_ithaca_ap_device_device_h
    n_src_ap_c_api_json_values_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_c_api_json_values_cpp --> n_src_ap_c_api_json_values_h
    n_src_ap_c_api_json_values_h --> n_include_ithaca_ap_ap_c_extension_h
    n_src_ap_c_api_json_values_h --> n_include_ithaca_ap_control_control_client_h
    n_src_ap_c_api_json_values_h --> n_include_ithaca_ap_control_control_server_h
    n_src_ap_c_api_json_values_h --> n_include_ithaca_core_result_h
    n_tests_ap_c_api_header_check_c --> n_include_ithaca_ap_ap_c_h
    n_tests_ap_c_api_header_order_check_c --> n_include_ithaca_ap_ap_c_h
    n_tests_ap_c_api_test_ap_c_cpp --> n_include_ithaca_ap_ap_c_h
    n_tests_ap_c_api_test_ap_c_extension_cpp --> n_include_ithaca_ap_ap_c_extension_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/ap/ap_c.h` | Ploche C API ap pro sdilenou knihovnu: automat zarizeni, automat relay, relace mezi zarizenimi, koder logu, otisky a softwarove klice, nad siti dotaz compat, ridici spojeni a relace nad datovou nohou, a fasada zarizeni s profilem na disku. | – | any | `ap_api_version()`, `ap_buffer_free()`, `ap_last_error()`, `ap_last_error_json()`, `ap_error_name()`, `ap_device_keys_generate()`, `ap_device_keys_from_serialized()`, `ap_device_keys_from_callbacks()`, `ap_device_keys_serialize_for_tests()`, `ap_device_keys_describe()`, `ap_device_keys_delete_hardware()`, `ap_device_keys_free()`, `ap_p256_der_to_raw64()`, `ap_service_key_generate()`, `ap_service_public_key()`, `ap_fingerprint()`, `ap_fingerprint_text()`, `ap_pairing_sas()`, `ap_pairing_qr_text()`, `ap_pairing_qr_parse()`, `ap_pairing_qr_verify()`, `ap_device_list_describe()`, `ap_email_hint()`, `ap_event_catalog()`, `ap_client_free()`, `ap_client_receive()`, `ap_client_take_output()`, `ap_client_tick()`, `ap_client_next_wake_ms()`, `ap_client_transport_closed()`, `ap_client_close()`, `ap_client_take_events()`, `ap_client_take_log()`, `ap_client_take_wire_messages()`, `ap_client_state()`, `ap_client_push_random()`, `ap_client_start_registration()`, `ap_client_confirm_registration()`, `ap_client_cancel_registration()`, `ap_client_start_device_add()`, `ap_client_confirm_device_add()`, `ap_client_confirm_pairing_code()`, `ap_client_discard_device_add()`, `ap_client_discard_device_add_at()`, `ap_client_approve_device_add()`, `ap_client_reject_device_add()`, `ap_client_send_hello()`, `ap_session_free()`, `ap_session_receive()`, `ap_session_take_output()`, `ap_session_tick()`, `ap_session_next_wake_ms()`, `ap_session_transport_closed()`, `ap_session_send()`, `ap_session_take_received()`, `ap_session_close()`, `ap_session_take_events()`, `ap_session_take_log()`, `ap_session_state()`, `ap_session_push_random()`, `ap_server_create()`, `ap_server_free()`, `ap_server_receive()`, `ap_server_take_output()`, `ap_server_tick()`, `ap_server_next_wake_ms()`, `ap_server_transport_closed()`, `ap_server_take_commands()`, `ap_server_notify()`, `ap_server_close()`, `ap_server_take_log()`, `ap_server_take_wire_messages()`, `ap_server_state()`, `ap_connection_free()`, `ap_connection_close()`, `ap_connection_wait_events()`, `ap_connection_take_log()`, `ap_connection_state()`, `ap_connection_reconnect_now()`, `ap_connection_start_registration()`, `ap_connection_confirm_registration()`, `ap_connection_cancel_registration()`, `ap_connection_start_device_add()`, `ap_connection_confirm_device_add()`, `ap_connection_confirm_pairing_code()`, `ap_connection_discard_device_add()`, `ap_connection_approve_device_add()`, `ap_connection_reject_device_add()`, `ap_connection_send_hello()`, `ap_session_connection_free()`, `ap_session_connection_send()`, `ap_session_connection_state()`, `ap_session_connection_take_log()`, `ap_session_connection_close()`, `ap_session_connection_wake()`, `ap_client_transport_closed_at()`, `ap_client_close_at()`, `ap_session_transport_closed_at()`, `ap_session_close_at()`, `ap_server_transport_closed_at()`, `ap_server_close_at()`, `ap_session_take_output_limited()`, `ap_client_revoke_device()`, `ap_connection_revoke_device()`, `ap_device_open()`, `ap_device_set_primary_pin()`, `ap_device_set_invisible()`, `ap_device_set_contact_peers()`, `ap_device_delete_hardware_keys()`, `ap_device_free()`, `ap_device_status()`, `ap_device_set_setting()`, `ap_device_connect()`, `ap_device_wait_connected()`, `ap_device_disconnect()`, `ap_device_reconnect_now()`, `ap_device_wait_events()`, `ap_device_register_account()`, `ap_device_complete_registration()`, `ap_device_cancel_registration()`, `ap_device_request_device_add()`, `ap_device_confirm_device_add()`, `ap_device_confirm_pairing_code()`, `ap_device_discard_device_add()`, `ap_device_pending_requests()`, `ap_device_approve_device_add()`, `ap_device_reject_device_add()`, `ap_device_devices()`, `ap_device_rename()`, `ap_device_revoke()`, `ap_device_reset_account()`, `ap_device_forget_service_key()`, `ap_device_invite_cancel()`, `ap_device_invite_fetch()`, `ap_device_invite_done()`, `ap_device_invite_reject()`, `ap_device_invite_status()`, `ap_device_contact_remove()`, `ap_device_reject_incoming()`, `ap_device_pending_incoming()`, `ap_device_sessions()`, `ap_device_session_free()`, `ap_device_session_wait_open()`, `ap_device_session_send()`, `ap_device_session_state()`, `ap_device_session_close()`, `ap_device_session_wake()`, `ap_base32_encode()`, `ap_base32_decode()`, `ap_crockford_encode()`, `ap_crockford_decode()`, `ap_base45_encode()`, `ap_base45_decode()`, `ap_hmac_sha1()`, `ap_hmac_sha512()`, `ap_sha256_stream_create()`, `ap_sha256_stream_update()`, `ap_sha256_stream_finish()`, `ap_sha256_stream_reset()`, `ap_sha256_stream_free()`, `ap_seal_to_device_overhead_bytes()`, `ap_read_private_file()`, `ap_shred_file()`, `ap_client_claim_device_add()`, `ap_client_register_push()`, `ap_client_unregister_push()`, `ap_client_mailbox_fetch()`, `ap_client_mailbox_ack()`, `ap_connection_claim_device_add()`, `ap_connection_register_push()`, `ap_connection_unregister_push()`, `ap_connection_mailbox_fetch()`, `ap_connection_mailbox_ack()`, `ap_device_claim_device_add()`, `ap_device_verify_pairing_qr()`, `ap_device_register_push()`, `ap_device_unregister_push()`, `ap_device_mailbox_fetch()`, `ap_device_mailbox_ack()`, `ap_connect_failure_name()` |
| `include/ithaca/ap/ap_c.h` | Ploche C API ap pro sdilenou knihovnu: automat zarizeni, automat relay, relace mezi zarizenimi, koder logu, otisky a softwarove klice, nad siti dotaz compat, ridici spojeni a relace nad datovou nohou, a fasada zarizeni s profilem na disku. | – | any | `ap_api_version()`, `ap_buffer_free()`, `ap_last_error()`, `ap_last_error_json()`, `ap_error_name()`, `ap_device_keys_generate()`, `ap_device_keys_from_serialized()`, `ap_device_keys_from_callbacks()`, `ap_device_keys_serialize_for_tests()`, `ap_device_keys_describe()`, `ap_device_keys_delete_hardware()`, `ap_device_keys_free()`, `ap_p256_der_to_raw64()`, `ap_service_key_generate()`, `ap_service_public_key()`, `ap_fingerprint()`, `ap_fingerprint_text()`, `ap_pairing_sas()`, `ap_pairing_qr_text()`, `ap_pairing_qr_parse()`, `ap_pairing_qr_verify()`, `ap_device_list_describe()`, `ap_email_hint()`, `ap_event_catalog()`, `ap_client_free()`, `ap_client_receive()`, `ap_client_take_output()`, `ap_client_tick()`, `ap_client_next_wake_ms()`, `ap_client_transport_closed()`, `ap_client_close()`, `ap_client_take_events()`, `ap_client_take_log()`, `ap_client_take_wire_messages()`, `ap_client_state()`, `ap_client_push_random()`, `ap_client_start_registration()`, `ap_client_confirm_registration()`, `ap_client_cancel_registration()`, `ap_client_start_device_add()`, `ap_client_confirm_device_add()`, `ap_client_confirm_pairing_code()`, `ap_client_discard_device_add()`, `ap_client_discard_device_add_at()`, `ap_client_approve_device_add()`, `ap_client_reject_device_add()`, `ap_client_send_hello()`, `ap_session_free()`, `ap_session_receive()`, `ap_session_take_output()`, `ap_session_tick()`, `ap_session_next_wake_ms()`, `ap_session_transport_closed()`, `ap_session_send()`, `ap_session_take_received()`, `ap_session_close()`, `ap_session_take_events()`, `ap_session_take_log()`, `ap_session_state()`, `ap_session_push_random()`, `ap_server_create()`, `ap_server_free()`, `ap_server_receive()`, `ap_server_take_output()`, `ap_server_tick()`, `ap_server_next_wake_ms()`, `ap_server_transport_closed()`, `ap_server_take_commands()`, `ap_server_notify()`, `ap_server_close()`, `ap_server_take_log()`, `ap_server_take_wire_messages()`, `ap_server_state()`, `ap_connection_free()`, `ap_connection_close()`, `ap_connection_wait_events()`, `ap_connection_take_log()`, `ap_connection_state()`, `ap_connection_reconnect_now()`, `ap_connection_start_registration()`, `ap_connection_confirm_registration()`, `ap_connection_cancel_registration()`, `ap_connection_start_device_add()`, `ap_connection_confirm_device_add()`, `ap_connection_confirm_pairing_code()`, `ap_connection_discard_device_add()`, `ap_connection_approve_device_add()`, `ap_connection_reject_device_add()`, `ap_connection_send_hello()`, `ap_session_connection_free()`, `ap_session_connection_send()`, `ap_session_connection_state()`, `ap_session_connection_take_log()`, `ap_session_connection_close()`, `ap_session_connection_wake()`, `ap_client_transport_closed_at()`, `ap_client_close_at()`, `ap_session_transport_closed_at()`, `ap_session_close_at()`, `ap_server_transport_closed_at()`, `ap_server_close_at()`, `ap_session_take_output_limited()`, `ap_client_revoke_device()`, `ap_connection_revoke_device()`, `ap_device_open()`, `ap_device_set_primary_pin()`, `ap_device_set_invisible()`, `ap_device_set_contact_peers()`, `ap_device_delete_hardware_keys()`, `ap_device_free()`, `ap_device_status()`, `ap_device_set_setting()`, `ap_device_connect()`, `ap_device_wait_connected()`, `ap_device_disconnect()`, `ap_device_reconnect_now()`, `ap_device_wait_events()`, `ap_device_register_account()`, `ap_device_complete_registration()`, `ap_device_cancel_registration()`, `ap_device_request_device_add()`, `ap_device_confirm_device_add()`, `ap_device_confirm_pairing_code()`, `ap_device_discard_device_add()`, `ap_device_pending_requests()`, `ap_device_approve_device_add()`, `ap_device_reject_device_add()`, `ap_device_devices()`, `ap_device_rename()`, `ap_device_revoke()`, `ap_device_reset_account()`, `ap_device_forget_service_key()`, `ap_device_invite_cancel()`, `ap_device_invite_fetch()`, `ap_device_invite_done()`, `ap_device_invite_reject()`, `ap_device_invite_status()`, `ap_device_contact_remove()`, `ap_device_reject_incoming()`, `ap_device_pending_incoming()`, `ap_device_sessions()`, `ap_device_session_free()`, `ap_device_session_wait_open()`, `ap_device_session_send()`, `ap_device_session_state()`, `ap_device_session_close()`, `ap_device_session_wake()`, `ap_base32_encode()`, `ap_base32_decode()`, `ap_crockford_encode()`, `ap_crockford_decode()`, `ap_base45_encode()`, `ap_base45_decode()`, `ap_hmac_sha1()`, `ap_hmac_sha512()`, `ap_sha256_stream_create()`, `ap_sha256_stream_update()`, `ap_sha256_stream_finish()`, `ap_sha256_stream_reset()`, `ap_sha256_stream_free()`, `ap_seal_to_device_overhead_bytes()`, `ap_read_private_file()`, `ap_shred_file()`, `ap_client_claim_device_add()`, `ap_client_register_push()`, `ap_client_unregister_push()`, `ap_client_mailbox_fetch()`, `ap_client_mailbox_ack()`, `ap_connection_claim_device_add()`, `ap_connection_register_push()`, `ap_connection_unregister_push()`, `ap_connection_mailbox_fetch()`, `ap_connection_mailbox_ack()`, `ap_device_claim_device_add()`, `ap_device_verify_pairing_qr()`, `ap_device_register_push()`, `ap_device_unregister_push()`, `ap_device_mailbox_fetch()`, `ap_device_mailbox_ack()`, `ap_connect_failure_name()` |
| `include/ithaca/ap/ap_c.h` | Ploche C API ap pro sdilenou knihovnu: automat zarizeni, automat relay, relace mezi zarizenimi, koder logu, otisky a softwarove klice, nad siti dotaz compat, ridici spojeni a relace nad datovou nohou, a fasada zarizeni s profilem na disku. | – | any | `ap_api_version()`, `ap_buffer_free()`, `ap_last_error()`, `ap_last_error_json()`, `ap_error_name()`, `ap_device_keys_generate()`, `ap_device_keys_from_serialized()`, `ap_device_keys_from_callbacks()`, `ap_device_keys_serialize_for_tests()`, `ap_device_keys_describe()`, `ap_device_keys_delete_hardware()`, `ap_device_keys_free()`, `ap_p256_der_to_raw64()`, `ap_service_key_generate()`, `ap_service_public_key()`, `ap_fingerprint()`, `ap_fingerprint_text()`, `ap_pairing_sas()`, `ap_pairing_qr_text()`, `ap_pairing_qr_parse()`, `ap_pairing_qr_verify()`, `ap_device_list_describe()`, `ap_email_hint()`, `ap_event_catalog()`, `ap_client_free()`, `ap_client_receive()`, `ap_client_take_output()`, `ap_client_tick()`, `ap_client_next_wake_ms()`, `ap_client_transport_closed()`, `ap_client_close()`, `ap_client_take_events()`, `ap_client_take_log()`, `ap_client_take_wire_messages()`, `ap_client_state()`, `ap_client_push_random()`, `ap_client_start_registration()`, `ap_client_confirm_registration()`, `ap_client_cancel_registration()`, `ap_client_start_device_add()`, `ap_client_confirm_device_add()`, `ap_client_confirm_pairing_code()`, `ap_client_discard_device_add()`, `ap_client_discard_device_add_at()`, `ap_client_approve_device_add()`, `ap_client_reject_device_add()`, `ap_client_send_hello()`, `ap_session_free()`, `ap_session_receive()`, `ap_session_take_output()`, `ap_session_tick()`, `ap_session_next_wake_ms()`, `ap_session_transport_closed()`, `ap_session_send()`, `ap_session_take_received()`, `ap_session_close()`, `ap_session_take_events()`, `ap_session_take_log()`, `ap_session_state()`, `ap_session_push_random()`, `ap_server_create()`, `ap_server_free()`, `ap_server_receive()`, `ap_server_take_output()`, `ap_server_tick()`, `ap_server_next_wake_ms()`, `ap_server_transport_closed()`, `ap_server_take_commands()`, `ap_server_notify()`, `ap_server_close()`, `ap_server_take_log()`, `ap_server_take_wire_messages()`, `ap_server_state()`, `ap_connection_free()`, `ap_connection_close()`, `ap_connection_wait_events()`, `ap_connection_take_log()`, `ap_connection_state()`, `ap_connection_reconnect_now()`, `ap_connection_start_registration()`, `ap_connection_confirm_registration()`, `ap_connection_cancel_registration()`, `ap_connection_start_device_add()`, `ap_connection_confirm_device_add()`, `ap_connection_confirm_pairing_code()`, `ap_connection_discard_device_add()`, `ap_connection_approve_device_add()`, `ap_connection_reject_device_add()`, `ap_connection_send_hello()`, `ap_session_connection_free()`, `ap_session_connection_send()`, `ap_session_connection_state()`, `ap_session_connection_take_log()`, `ap_session_connection_close()`, `ap_session_connection_wake()`, `ap_client_transport_closed_at()`, `ap_client_close_at()`, `ap_session_transport_closed_at()`, `ap_session_close_at()`, `ap_server_transport_closed_at()`, `ap_server_close_at()`, `ap_session_take_output_limited()`, `ap_client_revoke_device()`, `ap_connection_revoke_device()`, `ap_device_open()`, `ap_device_set_primary_pin()`, `ap_device_set_invisible()`, `ap_device_set_contact_peers()`, `ap_device_delete_hardware_keys()`, `ap_device_free()`, `ap_device_status()`, `ap_device_set_setting()`, `ap_device_connect()`, `ap_device_wait_connected()`, `ap_device_disconnect()`, `ap_device_reconnect_now()`, `ap_device_wait_events()`, `ap_device_register_account()`, `ap_device_complete_registration()`, `ap_device_cancel_registration()`, `ap_device_request_device_add()`, `ap_device_confirm_device_add()`, `ap_device_confirm_pairing_code()`, `ap_device_discard_device_add()`, `ap_device_pending_requests()`, `ap_device_approve_device_add()`, `ap_device_reject_device_add()`, `ap_device_devices()`, `ap_device_rename()`, `ap_device_revoke()`, `ap_device_reset_account()`, `ap_device_forget_service_key()`, `ap_device_invite_cancel()`, `ap_device_invite_fetch()`, `ap_device_invite_done()`, `ap_device_invite_reject()`, `ap_device_invite_status()`, `ap_device_contact_remove()`, `ap_device_reject_incoming()`, `ap_device_pending_incoming()`, `ap_device_sessions()`, `ap_device_session_free()`, `ap_device_session_wait_open()`, `ap_device_session_send()`, `ap_device_session_state()`, `ap_device_session_close()`, `ap_device_session_wake()`, `ap_base32_encode()`, `ap_base32_decode()`, `ap_crockford_encode()`, `ap_crockford_decode()`, `ap_base45_encode()`, `ap_base45_decode()`, `ap_hmac_sha1()`, `ap_hmac_sha512()`, `ap_sha256_stream_create()`, `ap_sha256_stream_update()`, `ap_sha256_stream_finish()`, `ap_sha256_stream_reset()`, `ap_sha256_stream_free()`, `ap_seal_to_device_overhead_bytes()`, `ap_read_private_file()`, `ap_shred_file()`, `ap_client_claim_device_add()`, `ap_client_register_push()`, `ap_client_unregister_push()`, `ap_client_mailbox_fetch()`, `ap_client_mailbox_ack()`, `ap_connection_claim_device_add()`, `ap_connection_register_push()`, `ap_connection_unregister_push()`, `ap_connection_mailbox_fetch()`, `ap_connection_mailbox_ack()`, `ap_device_claim_device_add()`, `ap_device_verify_pairing_qr()`, `ap_device_register_push()`, `ap_device_unregister_push()`, `ap_device_mailbox_fetch()`, `ap_device_mailbox_ack()`, `ap_connect_failure_name()` |
| `include/ithaca/ap/ap_c_extension.h` | Rozsireni C API v jine sdilene knihovne nad stejnymi objekty: prevod chyb a bufferu jako u ap_*, cteni parametru JSON (ObjectReader), zarizeni za ap_device, vazba zavislych objektu (zavrou se pred ap_device_free) a adapter klicu zarizeni nad C zpetnymi volanimi. | core, crypto, ap_device | any | `finishCall()`, `guardedCall()`, `giveBytes()`, `giveText()`, `resetBuffer()`, `hexOf()`, `parseObject()`, `ObjectReader`, `has()`, `text()`, `textOr()`, `number()`, `numberOr()`, `booleanOr()`, `bytes()`, `fixed()`, `object()`, `array()`, `fail()`, `finish()`, `take()`, `copyFixed()`, `DeviceLink`, `deviceOf()`, `linkOf()` |
| `src/ap/c_api/ap_c.cpp` | Implementace plocheho C API: nepruhledne objekty nad ControlClient, ControlServer a DeviceSession, prevod chyb na kody, log do fronty objektu. | crypto, log, ap_codec, ap_events, ap_secure, ap_identity, ap_control | any | `sharedLogger()`, `LogScope`, `errorCategoryName()`, `finish()`, `guarded()`, `give()`, `okStatus()`, `reset()`, `view()`, `fixedArray()`, `logJson()`, `fieldTypeName()`, `CommonConfig`, `readCommon()`, `CallbackDeviceKeys`, `create()`, `sign()`, `agree()`, `deleteStoredKeys()`, `ap_device_keys`, `ap_client`, `ap_server`, `ap_session`, `onClient()`, `onClientAt()`, `onServer()`, `onServerAt()`, `onSession()`, `onSessionAt()`, `sessionStateJson()`, `ap_buffer_free()`, `ap_last_error()`, `ap_last_error_json()`, `ap_error_name()`, `errorCodeName()`, `ap_device_keys_generate()`, `ap_device_keys_from_serialized()`, `ap_device_keys_from_callbacks()`, `ap_device_keys_serialize_for_tests()`, `ap_device_keys_describe()`, `ap_device_keys_delete_hardware()`, `ap_p256_der_to_raw64()`, `ap_service_key_generate()`, `ap_service_public_key()`, `ap_fingerprint()`, `ap_fingerprint_text()`, `PairingParams`, `pairingParams()`, `reader()`, `ap_pairing_sas()`, `ap_pairing_qr_text()`, `ap_pairing_qr_parse()`, `ap_pairing_qr_verify()`, `ap_device_list_describe()`, `ap_event_encode()`, `ap_email_hint()`, `ap_event_catalog()`, `ap_client_receive()`, `ap_client_take_output()`, `ap_client_tick()`, `ap_client_next_wake_ms()`, `ap_client_transport_closed()`, `ap_client_close()`, `ap_client_take_events()`, `ap_client_take_log()`, `ap_client_take_wire_messages()`, `ap_client_state()`, `ap_client_push_random()`, `ap_client_start_registration()`, `ap_client_confirm_registration()`, `ap_client_cancel_registration()`, `ap_client_start_device_add()`, `ap_client_confirm_device_add()`, `ap_client_confirm_pairing_code()`, `ap_client_discard_device_add()`, `ap_client_discard_device_add_at()`, `ap_client_approve_device_add()`, `ap_client_reject_device_add()`, `ap_client_claim_device_add()`, `ap_client_register_push()`, `ap_client_unregister_push()`, `ap_client_mailbox_fetch()`, `ap_client_mailbox_ack()`, `ap_client_send_hello()`, `ap_session_receive()`, `ap_session_take_output()`, `ap_session_tick()`, `ap_session_next_wake_ms()`, `ap_session_transport_closed()`, `ap_session_send()`, `ap_session_take_received()`, `ap_session_close()`, `ap_session_take_events()`, `ap_session_take_log()`, `ap_session_state()`, `ap_session_push_random()`, `ap_server_create()`, `ap_server_receive()`, `ap_server_take_output()`, `ap_server_tick()`, `ap_server_next_wake_ms()`, `ap_server_transport_closed()`, `ap_server_take_commands()`, `ap_server_notify()`, `ap_server_close()`, `ap_server_take_log()`, `ap_server_take_wire_messages()`, `ap_server_state()`, `ap_client_transport_closed_at()`, `ap_client_close_at()`, `ap_client_revoke_device()`, `ap_client_rename_device()`, `ap_session_transport_closed_at()`, `ap_session_close_at()`, `ap_session_take_output_limited()`, `ap_server_transport_closed_at()`, `ap_server_notify_at()`, `ap_server_close_at()` |
| `src/ap/c_api/ap_c_connection.cpp` | C API nad siti: dotaz compat, ridici spojeni (ControlConnection) a relace nad datovou nohou (SessionConnection) jako nepruhledne objekty s frontou udalosti a logu. | ap_transport, ap_connection | any | `ap_connection`, `ap_session_connection`, `readTransportText()`, `c_api::readTransport()`, `clientStateName()`, `linkEventJson()`, `connectionEventJson()`, `c_api::clientEventJson()`, `sessionConnectionEventJson()`, `c_api::sessionEventJson()`, `takeThreadLog()`, `c_api::takeLogJson()`, `onConnection()`, `fixedArray()`, `reader()`, `okStatus()`, `c_api::linkPhaseName()`, `c_api::sessionStateName()`, `c_api::readReconnect()`, `fields()`, `ap_connection_close()`, `ap_connection_wait_events()`, `ap_connection_take_log()`, `ap_connection_state()`, `ap_connection_reconnect_now()`, `ap_connection_start_registration()`, `ap_connection_confirm_registration()`, `ap_connection_cancel_registration()`, `ap_connection_start_device_add()`, `ap_connection_confirm_device_add()`, `ap_connection_confirm_pairing_code()`, `ap_connection_discard_device_add()`, `ap_connection_approve_device_add()`, `ap_connection_reject_device_add()`, `ap_connection_connect()`, `ap_connection_claim_device_add()`, `ap_connection_verify_pairing_qr()`, `ap_connection_register_push()`, `ap_connection_unregister_push()`, `ap_connection_mailbox_fetch()`, `ap_connection_mailbox_ack()`, `ap_connection_send_hello()`, `ap_connection_accept_peer_device_list()`, `ap_session_connection_send()`, `ap_session_connection_state()`, `ap_session_connection_take_log()`, `ap_session_connection_wake()`, `ap_session_connection_close()`, `ap_connection_revoke_device()`, `ap_connection_rename_device()` |
| `src/ap/c_api/ap_c_device.cpp` | C API fasady L6: zarizeni nad profilem na disku (ap_device_*) a jeho relace (ap_device_session_*) jako nepruhledne objekty; stav, seznamy a udalosti jako JSON. | ap_device, ap_identity, ap_secure | any | `onDevice()`, `onSession()`, `fixedArray()`, `putCode()`, `requestJson()`, `incomingJson()`, `Overloaded`, `eventJson()`, `statusJson()`, `sessionInfoJson()`, `giveSession()`, `okStatus()`, `ap_device_open()`, `ap_device_open_with_keys()`, `ap_device_set_primary_pin()`, `ap_device_set_secondary_relay()`, `ap_device_set_invisible()`, `ap_device_set_contact_peers()`, `ap_device_delete_hardware_keys()`, `ap_device_free()`, `ap_device_status()`, `ap_device_set_setting()`, `ap_device_connect()`, `ap_device_wait_connected()`, `ap_device_disconnect()`, `ap_device_reconnect_now()`, `ap_device_wait_events()`, `ap_device_register_account()`, `ap_device_complete_registration()`, `ap_device_cancel_registration()`, `ap_device_request_device_add()`, `ap_device_confirm_device_add()`, `ap_device_confirm_pairing_code()`, `ap_device_discard_device_add()`, `ap_device_pending_requests()`, `ap_device_approve_device_add()`, `ap_device_reject_device_add()`, `ap_device_devices()`, `ap_device_rename()`, `ap_device_revoke()`, `ap_device_reset_account()`, `ap_device_forget_service_key()`, `ap_connect_failure_name()`, `device::connectFailureName()`, `ap_device_claim_device_add()`, `ap_device_verify_pairing_qr()`, `ap_device_register_push()`, `ap_device_unregister_push()`, `ap_device_mailbox_fetch()`, `ap_device_mailbox_ack()`, `ap_device_reject_incoming()`, `ap_device_pending_incoming()`, `ap_device_sessions()`, `ap_device_session_wait_open()`, `ap_device_session_send()`, `ap_device_session_state()`, `ap_device_session_close()`, `ap_device_session_wake()`, `ap_device_invite_cancel()`, `ap_device_invite_fetch()`, `ap_device_invite_done()`, `ap_device_invite_reject()`, `ap_device_invite_status()`, `ap_device_contact_remove()`, `giveBytes()`, `c_api::giveBytes()`, `c_api::makeCallbackDeviceKeys()` |
| `src/ap/c_api/ap_c_primitives.cpp` | C API primitiv pod protokolem: Base32, Crockford, Base45, HMAC-SHA1/512, BLAKE2b, SHA-256 po castech, Argon2id a soukromy soubor. | core, crypto, io | any | `ap_sha256_stream`, `textOf()`, `giveDecoded()`, `ap_base32_encode()`, `ap_base32_decode()`, `ap_crockford_encode()`, `ap_crockford_decode()`, `ap_base45_encode()`, `ap_base45_decode()`, `ap_hmac_sha1()`, `ap_hmac_sha512()`, `ap_sha256_stream_create()`, `ap_sha256_stream_update()`, `ap_sha256_stream_finish()`, `ap_sha256_stream_reset()`, `ap_read_private_file()`, `ap_shred_file()` |
| `src/ap/c_api/c_api_support.h` | Spolecne pomucky zdrojovych souboru C API: zaznam logu a jeho fronty, sdileny logger, prevod chyb a bufferu, cteni konfigurace automatu zarizeni. | core, log, ap_secure, ap_control, ap_connection | any | `LogRecord`, `ThreadLog`, `coreLogger()`, `setThreadLog()`, `takeLogJson()`, `finishCall()`, `guardedCall()`, `giveBytes()`, `giveText()`, `giveJson()`, `resetBuffer()`, `viewOf()`, `readTransport()`, `readReconnect()`, `linkPhaseName()`, `sessionStateName()` |
| `src/ap/c_api/device_handles.h` | Vnitrni: nepruhledne objekty fasady (ap_device, ap_device_session) sdilene zdrojovymi soubory C API. | ap_device | – | `ap_device`, `ap_device_session` |
| `src/ap/c_api/json_values.cpp` | Implementace prevodu hodnot ridiciho spojeni mezi typy C++ a JSON pro C API. | ap_codec | any | `enumFromName()`, `readEnum()`, `readDeviceClass()`, `deviceAddEndName()`, `deviceStatusJson()`, `parseObject()`, `ObjectReader::fail()`, `ObjectReader::has()`, `ObjectReader::take()`, `ObjectReader::text()`, `ObjectReader::textOr()`, `ObjectReader::number()`, `ObjectReader::numberOr()`, `ObjectReader::booleanOr()`, `ObjectReader::bytes()`, `ObjectReader::bytesOr()`, `bytes()`, `ObjectReader::copyFixed()`, `ObjectReader::object()`, `ObjectReader::array()`, `ObjectReader::finish()`, `failed()`, `closeReasonText()`, `closeReasonName()`, `deviceInfoJson()`, `pendingJson()`, `mailboxItemJson()`, `version2EventJson()`, `clientEventJson()`, `sessionEventJson()`, `commandJson()`, `wireMessagesJson()`, `deviceInfoFromJson()`, `reader()`, `pendingFromJson()`, `commandResultFromJson()`, `notificationFromJson()`, `mailboxItemIds()`, `ids()`, `pushPlatformArg()`, `timingFromJson()`, `protocolVersionsFromJson()`, `okStatus()`, `transportCloseReason()`, `invalid()`, `legCloseReason()`, `byeReasonFromName()`, `sessionRequestFromJson()` |
| `src/ap/c_api/json_values.h` | Prevod hodnot ridiciho spojeni (udalosti, prikazy, vysledky, oznameni, konfigurace) mezi typy C++ a JSON pro C API. | core, ap_control | any | `deviceInfoJson()`, `pendingJson()`, `clientEventJson()`, `sessionEventJson()`, `commandJson()`, `wireMessagesJson()`, `closeReasonText()`, `deviceInfoFromJson()`, `pendingFromJson()`, `commandResultFromJson()`, `notificationFromJson()`, `timingFromJson()`, `protocolVersionsFromJson()`, `transportCloseReason()`, `legCloseReason()`, `byeReasonFromName()`, `sessionRequestFromJson()`, `mailboxItemIds()`, `pushPlatformArg()` |
