# Mapa kódu – ithaca-lib: `apssh_c`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_c["apssh_c"]
        n_include_ithaca_apssh_apssh_c_h["<b>apssh_c.h</b><br/>apssh_api_version()<br/>apssh_buffer_free()<br/>apssh_last_error()<br/>apssh_error_name()<br/>apssh_device_keys_generate()<br/>apssh_device_keys_from_serialized()<br/>apssh_device_keys_serialize_for_tests()<br/>apssh_device_keys_describe()<br/>… +147"]:::c4
        n_src_apssh_c_api_apssh_c_cpp["<b>apssh_c.cpp</b><br/>sharedLogger()<br/>LogScope<br/>finish()<br/>guarded()<br/>give()<br/>okStatus()<br/>reset()<br/>fixedArray()<br/>… +87"]:::c4
        n_src_apssh_c_api_apssh_c_access_cpp["<b>apssh_c_access.cpp</b><br/>apssh_access_service<br/>onService()<br/>fixedArray()<br/>okStatus()<br/>apssh_access_service_free()<br/>apssh_access_service_info()<br/>apssh_access_service_set_allow_exec()<br/>apssh_access_service_accept()<br/>… +6"]:::c4
        n_src_apssh_c_api_apssh_c_chat_cpp["<b>apssh_c_chat.cpp</b><br/>fixedArray()<br/>onChat()<br/>messageJson()<br/>idList()<br/>Overloaded<br/>eventJson()<br/>frameJson()<br/>frameFromJson()<br/>… +22"]:::c4
        n_src_apssh_c_api_apssh_c_connection_cpp["<b>apssh_c_connection.cpp</b><br/>apssh_connection<br/>apssh_session_connection<br/>readTransportText()<br/>c_api::readTransport()<br/>clientStateName()<br/>linkEventJson()<br/>connectionEventJson()<br/>c_api::clientEventJson()<br/>… +35"]:::c4
        n_src_apssh_c_api_apssh_c_device_cpp["<b>apssh_c_device.cpp</b><br/>onDevice()<br/>onSession()<br/>fixedArray()<br/>putCode()<br/>requestJson()<br/>incomingJson()<br/>Overloaded<br/>eventJson()<br/>… +35"]:::c4
        n_src_apssh_c_api_c_api_support_h["<b>c_api_support.h</b><br/>LogRecord<br/>ThreadLog<br/>coreLogger()<br/>setThreadLog()<br/>takeLogJson()<br/>finishCall()<br/>guardedCall()<br/>giveBytes()<br/>… +8"]:::c4
        n_src_apssh_c_api_device_handles_h["<b>device_handles.h</b><br/>apssh_device_link<br/>apssh_device<br/>apssh_device_session<br/>apssh_chat"]:::c4
        n_src_apssh_c_api_json_values_cpp["<b>json_values.cpp</b><br/>enumFromName()<br/>readEnum()<br/>readDeviceClass()<br/>deviceAddEndName()<br/>deviceStatusJson()<br/>parseObject()<br/>ObjectReader::fail()<br/>ObjectReader::has()<br/>… +35"]:::c4
        n_src_apssh_c_api_json_values_h["<b>json_values.h</b><br/>hexOf()<br/>parseObject()<br/>ObjectReader<br/>has()<br/>text()<br/>textOr()<br/>number()<br/>numberOr()<br/>… +26"]:::c4
    end
    subgraph n_sg_apssh_access["apssh_access"]
        n_include_ithaca_apssh_access_remote_access_h["remote_access.h"]:::c3
    end
    subgraph n_sg_apssh_c_tests["apssh_c-tests"]
        n_tests_apssh_c_api_header_check_c["header_check.c"]:::c5
        n_tests_apssh_c_api_test_apssh_c_cpp["test_apssh_c.cpp"]:::c5
    end
    subgraph n_sg_apssh_chat["apssh_chat"]
        n_include_ithaca_apssh_chat_chat_frames_h["chat_frames.h"]:::c6
        n_include_ithaca_apssh_chat_chat_service_h["chat_service.h"]:::c6
    end
    subgraph n_sg_apssh_codec["apssh_codec"]
        n_include_ithaca_apssh_codec_text_h["text.h"]:::c8
    end
    subgraph n_sg_apssh_connection["apssh_connection"]
        n_include_ithaca_apssh_connection_compat_h["compat.h"]:::c10
        n_include_ithaca_apssh_connection_control_connection_h["control_connection.h"]:::c10
        n_include_ithaca_apssh_connection_session_connection_h["session_connection.h"]:::c10
    end
    subgraph n_sg_apssh_control["apssh_control"]
        n_include_ithaca_apssh_control_control_client_h["control_client.h"]:::c12
        n_include_ithaca_apssh_control_control_server_h["control_server.h"]:::c12
    end
    subgraph n_sg_apssh_device["apssh_device"]
        n_include_ithaca_apssh_device_device_h["device.h"]:::c14
    end
    subgraph n_sg_apssh_events["apssh_events"]
        n_include_ithaca_apssh_events_event_h["event.h"]:::c16
    end
    subgraph n_sg_apssh_identity["apssh_identity"]
        n_include_ithaca_apssh_identity_device_list_h["device_list.h"]:::c18
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_fingerprint_h["fingerprint.h"]:::c24
        n_include_ithaca_apssh_secure_random_source_h["random_source.h"]:::c24
        n_include_ithaca_apssh_secure_signatures_h["signatures.h"]:::c24
    end
    subgraph n_sg_apssh_transport["apssh_transport"]
        n_include_ithaca_apssh_transport_relay_address_h["relay_address.h"]:::c28
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c39
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c41
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c41
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c50
    end
    subgraph n_sg_osauth["osauth"]
        n_include_ithaca_osauth_test_password_verifier_h["test_password_verifier.h"]:::c61
    end
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_apssh_c_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_codec_text_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_control_control_client_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_control_control_server_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_secure_random_source_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_secure_signatures_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_crypto_x25519_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_log_log_h
    n_src_apssh_c_api_apssh_c_cpp --> n_src_apssh_c_api_c_api_support_h
    n_src_apssh_c_api_apssh_c_cpp --> n_src_apssh_c_api_json_values_h
    n_src_apssh_c_api_apssh_c_access_cpp --> n_include_ithaca_apssh_access_remote_access_h
    n_src_apssh_c_api_apssh_c_access_cpp --> n_include_ithaca_apssh_apssh_c_h
    n_src_apssh_c_api_apssh_c_access_cpp --> n_include_ithaca_osauth_test_password_verifier_h
    n_src_apssh_c_api_apssh_c_access_cpp --> n_src_apssh_c_api_c_api_support_h
    n_src_apssh_c_api_apssh_c_access_cpp --> n_src_apssh_c_api_device_handles_h
    n_src_apssh_c_api_apssh_c_access_cpp --> n_src_apssh_c_api_json_values_h
    n_src_apssh_c_api_apssh_c_chat_cpp --> n_include_ithaca_apssh_apssh_c_h
    n_src_apssh_c_api_apssh_c_chat_cpp --> n_include_ithaca_apssh_chat_chat_frames_h
    n_src_apssh_c_api_apssh_c_chat_cpp --> n_include_ithaca_apssh_chat_chat_service_h
    n_src_apssh_c_api_apssh_c_chat_cpp --> n_include_ithaca_apssh_codec_text_h
    n_src_apssh_c_api_apssh_c_chat_cpp --> n_include_ithaca_apssh_device_device_h
    n_src_apssh_c_api_apssh_c_chat_cpp --> n_src_apssh_c_api_c_api_support_h
    n_src_apssh_c_api_apssh_c_chat_cpp --> n_src_apssh_c_api_device_handles_h
    n_src_apssh_c_api_apssh_c_chat_cpp --> n_src_apssh_c_api_json_values_h
    n_src_apssh_c_api_apssh_c_connection_cpp --> n_include_ithaca_apssh_apssh_c_h
    n_src_apssh_c_api_apssh_c_connection_cpp --> n_include_ithaca_apssh_connection_compat_h
    n_src_apssh_c_api_apssh_c_connection_cpp --> n_include_ithaca_apssh_connection_control_connection_h
    n_src_apssh_c_api_apssh_c_connection_cpp --> n_include_ithaca_apssh_connection_session_connection_h
    n_src_apssh_c_api_apssh_c_connection_cpp --> n_include_ithaca_apssh_transport_relay_address_h
    n_src_apssh_c_api_apssh_c_connection_cpp --> n_src_apssh_c_api_c_api_support_h
    n_src_apssh_c_api_apssh_c_connection_cpp --> n_src_apssh_c_api_json_values_h
    n_src_apssh_c_api_apssh_c_device_cpp --> n_include_ithaca_apssh_apssh_c_h
    n_src_apssh_c_api_apssh_c_device_cpp --> n_include_ithaca_apssh_device_device_h
    n_src_apssh_c_api_apssh_c_device_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_src_apssh_c_api_apssh_c_device_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_src_apssh_c_api_apssh_c_device_cpp --> n_src_apssh_c_api_c_api_support_h
    n_src_apssh_c_api_apssh_c_device_cpp --> n_src_apssh_c_api_device_handles_h
    n_src_apssh_c_api_apssh_c_device_cpp --> n_src_apssh_c_api_json_values_h
    n_src_apssh_c_api_c_api_support_h --> n_include_ithaca_apssh_apssh_c_h
    n_src_apssh_c_api_c_api_support_h --> n_include_ithaca_apssh_connection_control_connection_h
    n_src_apssh_c_api_c_api_support_h --> n_include_ithaca_apssh_control_control_client_h
    n_src_apssh_c_api_c_api_support_h --> n_include_ithaca_apssh_secure_random_source_h
    n_src_apssh_c_api_c_api_support_h --> n_include_ithaca_core_result_h
    n_src_apssh_c_api_c_api_support_h --> n_include_ithaca_log_log_h
    n_src_apssh_c_api_c_api_support_h --> n_src_apssh_c_api_json_values_h
    n_src_apssh_c_api_device_handles_h --> n_include_ithaca_apssh_apssh_c_h
    n_src_apssh_c_api_device_handles_h --> n_include_ithaca_apssh_chat_chat_service_h
    n_src_apssh_c_api_device_handles_h --> n_include_ithaca_apssh_device_device_h
    n_src_apssh_c_api_json_values_cpp --> n_include_ithaca_apssh_codec_text_h
    n_src_apssh_c_api_json_values_cpp --> n_src_apssh_c_api_json_values_h
    n_src_apssh_c_api_json_values_h --> n_include_ithaca_apssh_control_control_client_h
    n_src_apssh_c_api_json_values_h --> n_include_ithaca_apssh_control_control_server_h
    n_src_apssh_c_api_json_values_h --> n_include_ithaca_core_result_h
    n_tests_apssh_c_api_header_check_c --> n_include_ithaca_apssh_apssh_c_h
    n_tests_apssh_c_api_test_apssh_c_cpp --> n_include_ithaca_apssh_apssh_c_h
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
| `include/ithaca/apssh/apssh_c.h` | Ploche C API apssh pro sdilenou knihovnu: automat zarizeni, automat relay, relace mezi zarizenimi, koder logu, otisky a softwarove klice, nad siti dotaz compat, ridici spojeni a relace nad datovou nohou, a fasada zarizeni s profilem na disku. | – | any | `apssh_api_version()`, `apssh_buffer_free()`, `apssh_last_error()`, `apssh_error_name()`, `apssh_device_keys_generate()`, `apssh_device_keys_from_serialized()`, `apssh_device_keys_serialize_for_tests()`, `apssh_device_keys_describe()`, `apssh_device_keys_free()`, `apssh_service_key_generate()`, `apssh_service_public_key()`, `apssh_fingerprint()`, `apssh_fingerprint_text()`, `apssh_device_list_describe()`, `apssh_email_hint()`, `apssh_event_catalog()`, `apssh_client_free()`, `apssh_client_receive()`, `apssh_client_take_output()`, `apssh_client_tick()`, `apssh_client_next_wake_ms()`, `apssh_client_transport_closed()`, `apssh_client_close()`, `apssh_client_take_events()`, `apssh_client_take_log()`, `apssh_client_take_wire_messages()`, `apssh_client_state()`, `apssh_client_push_random()`, `apssh_client_start_registration()`, `apssh_client_confirm_registration()`, `apssh_client_cancel_registration()`, `apssh_client_start_device_add()`, `apssh_client_confirm_device_add()`, `apssh_client_confirm_pairing_code()`, `apssh_client_discard_device_add()`, `apssh_client_discard_device_add_at()`, `apssh_client_approve_device_add()`, `apssh_client_reject_device_add()`, `apssh_client_send_hello()`, `apssh_session_free()`, `apssh_session_receive()`, `apssh_session_take_output()`, `apssh_session_tick()`, `apssh_session_next_wake_ms()`, `apssh_session_transport_closed()`, `apssh_session_send()`, `apssh_session_take_received()`, `apssh_session_close()`, `apssh_session_take_events()`, `apssh_session_take_log()`, `apssh_session_state()`, `apssh_session_push_random()`, `apssh_server_create()`, `apssh_server_free()`, `apssh_server_receive()`, `apssh_server_take_output()`, `apssh_server_tick()`, `apssh_server_next_wake_ms()`, `apssh_server_transport_closed()`, `apssh_server_take_commands()`, `apssh_server_notify()`, `apssh_server_close()`, `apssh_server_take_log()`, `apssh_server_take_wire_messages()`, `apssh_server_state()`, `apssh_connection_free()`, `apssh_connection_close()`, `apssh_connection_wait_events()`, `apssh_connection_take_log()`, `apssh_connection_state()`, `apssh_connection_reconnect_now()`, `apssh_connection_start_registration()`, `apssh_connection_confirm_registration()`, `apssh_connection_cancel_registration()`, `apssh_connection_start_device_add()`, `apssh_connection_confirm_device_add()`, `apssh_connection_confirm_pairing_code()`, `apssh_connection_discard_device_add()`, `apssh_connection_approve_device_add()`, `apssh_connection_reject_device_add()`, `apssh_connection_send_hello()`, `apssh_session_connection_free()`, `apssh_session_connection_send()`, `apssh_session_connection_state()`, `apssh_session_connection_take_log()`, `apssh_session_connection_close()`, `apssh_client_transport_closed_at()`, `apssh_client_close_at()`, `apssh_session_transport_closed_at()`, `apssh_session_close_at()`, `apssh_server_transport_closed_at()`, `apssh_server_close_at()`, `apssh_session_take_output_limited()`, `apssh_client_revoke_device()`, `apssh_connection_revoke_device()`, `apssh_device_open()`, `apssh_device_free()`, `apssh_device_status()`, `apssh_device_set_setting()`, `apssh_device_connect()`, `apssh_device_wait_connected()`, `apssh_device_disconnect()`, `apssh_device_reconnect_now()`, `apssh_device_wait_events()`, `apssh_device_register_account()`, `apssh_device_complete_registration()`, `apssh_device_cancel_registration()`, `apssh_device_request_device_add()`, `apssh_device_confirm_device_add()`, `apssh_device_confirm_pairing_code()`, `apssh_device_discard_device_add()`, `apssh_device_pending_requests()`, `apssh_device_approve_device_add()`, `apssh_device_reject_device_add()`, `apssh_device_devices()`, `apssh_device_rename()`, `apssh_device_revoke()`, `apssh_device_reset_account()`, `apssh_device_forget_service_key()`, `apssh_device_reject_incoming()`, `apssh_device_pending_incoming()`, `apssh_device_sessions()`, `apssh_device_session_free()`, `apssh_device_session_wait_open()`, `apssh_device_session_send()`, `apssh_device_session_state()`, `apssh_device_session_close()`, `apssh_access_available()`, `apssh_access_service_free()`, `apssh_access_service_info()`, `apssh_access_service_set_allow_exec()`, `apssh_access_service_accept()`, `apssh_access_service_grants()`, `apssh_access_service_revoke()`, `apssh_access_service_revoke_all()`, `apssh_device_end_access()`, `apssh_chat_open()`, `apssh_chat_free()`, `apssh_chat_start()`, `apssh_chat_close()`, `apssh_chat_settings()`, `apssh_chat_set_enabled()`, `apssh_chat_set_visibility()`, `apssh_chat_set_presence()`, `apssh_chat_accept()`, `apssh_chat_wake()`, `apssh_chat_handle_device_event()`, `apssh_chat_conversations()`, `apssh_chat_mark_read()`, `apssh_chat_delete_conversation()`, `apssh_chat_set_typing()`, `apssh_chat_peers()`, `apssh_chat_wait_events()`, `apssh_chat_frame_encode()`, `apssh_chat_frame_decode()` |
| `src/apssh/c_api/apssh_c.cpp` | Implementace plocheho C API: nepruhledne objekty nad ControlClient, ControlServer a DeviceSession, prevod chyb na kody, log do fronty objektu. | crypto, log, apssh_codec, apssh_events, apssh_secure, apssh_identity, apssh_control | any | `sharedLogger()`, `LogScope`, `finish()`, `guarded()`, `give()`, `okStatus()`, `reset()`, `fixedArray()`, `logJson()`, `fieldTypeName()`, `CommonConfig`, `readCommon()`, `apssh_device_keys`, `apssh_client`, `apssh_server`, `apssh_session`, `onClient()`, `onClientAt()`, `onServer()`, `onServerAt()`, `onSession()`, `onSessionAt()`, `sessionStateJson()`, `apssh_buffer_free()`, `apssh_last_error()`, `apssh_error_name()`, `errorCodeName()`, `apssh_device_keys_generate()`, `apssh_device_keys_from_serialized()`, `apssh_device_keys_serialize_for_tests()`, `apssh_device_keys_describe()`, `apssh_service_key_generate()`, `apssh_service_public_key()`, `apssh_fingerprint()`, `apssh_fingerprint_text()`, `apssh_device_list_describe()`, `apssh_event_encode()`, `apssh_email_hint()`, `apssh_event_catalog()`, `apssh_client_receive()`, `apssh_client_take_output()`, `apssh_client_tick()`, `apssh_client_next_wake_ms()`, `apssh_client_transport_closed()`, `apssh_client_close()`, `apssh_client_take_events()`, `apssh_client_take_log()`, `apssh_client_take_wire_messages()`, `apssh_client_state()`, `apssh_client_push_random()`, `apssh_client_start_registration()`, `apssh_client_confirm_registration()`, `apssh_client_cancel_registration()`, `apssh_client_start_device_add()`, `apssh_client_confirm_device_add()`, `apssh_client_confirm_pairing_code()`, `apssh_client_discard_device_add()`, `apssh_client_discard_device_add_at()`, `apssh_client_approve_device_add()`, `apssh_client_reject_device_add()`, `apssh_client_send_hello()`, `apssh_session_receive()`, `apssh_session_take_output()`, `apssh_session_tick()`, `apssh_session_next_wake_ms()`, `apssh_session_transport_closed()`, `apssh_session_send()`, `apssh_session_take_received()`, `apssh_session_close()`, `apssh_session_take_events()`, `apssh_session_take_log()`, `apssh_session_state()`, `apssh_session_push_random()`, `apssh_server_create()`, `apssh_server_receive()`, `apssh_server_take_output()`, `apssh_server_tick()`, `apssh_server_next_wake_ms()`, `apssh_server_transport_closed()`, `apssh_server_take_commands()`, `apssh_server_notify()`, `apssh_server_close()`, `apssh_server_take_log()`, `apssh_server_take_wire_messages()`, `apssh_server_state()`, `apssh_client_transport_closed_at()`, `apssh_client_close_at()`, `apssh_client_revoke_device()`, `apssh_client_rename_device()`, `apssh_session_transport_closed_at()`, `apssh_session_close_at()`, `apssh_session_take_output_limited()`, `apssh_server_transport_closed_at()`, `apssh_server_notify_at()`, `apssh_server_close_at()` |
| `src/apssh/c_api/apssh_c_access.cpp` | C API vzdaleneho pristupu (od 1.4.0): sluzba cile (apssh_access_service_*) a prikaz na jinem zarizeni (apssh_device_exec); bez SSH v sestaveni vse vraci APSSH_UNSUPPORTED. | apssh_access, osauth | any | `apssh_access_service`, `onService()`, `fixedArray()`, `okStatus()`, `apssh_access_service_free()`, `apssh_access_service_info()`, `apssh_access_service_set_allow_exec()`, `apssh_access_service_accept()`, `apssh_access_service_grants()`, `apssh_access_service_revoke()`, `apssh_access_service_revoke_all()`, `apssh_device_end_access()`, `unsupported()`, `apssh_access_service_open()` |
| `src/apssh/c_api/apssh_c_chat.cpp` | C API chatu (od 1.5.0): sluzba apssh_chat_* nad apssh_device, prevod zprav, udalosti a ramcu mezi C++ a JSON, id konverzaci. | apssh_chat, apssh_device, apssh_codec | any | `fixedArray()`, `onChat()`, `messageJson()`, `idList()`, `Overloaded`, `eventJson()`, `frameJson()`, `frameFromJson()`, `reader()`, `deviceEventFromJson()`, `apssh_chat_open()`, `apssh_chat_free()`, `apssh_chat_start()`, `apssh_chat_close()`, `apssh_chat_settings()`, `apssh_chat_set_enabled()`, `apssh_chat_set_visibility()`, `apssh_chat_set_presence()`, `apssh_chat_accept()`, `apssh_chat_wake()`, `apssh_chat_handle_device_event()`, `apssh_chat_conversations()`, `apssh_chat_send()`, `apssh_chat_mark_read()`, `apssh_chat_delete_conversation()`, `apssh_chat_set_typing()`, `apssh_chat_peers()`, `apssh_chat_wait_events()`, `apssh_chat_frame_encode()`, `apssh_chat_frame_decode()` |
| `src/apssh/c_api/apssh_c_connection.cpp` | C API nad siti: dotaz compat, ridici spojeni (ControlConnection) a relace nad datovou nohou (SessionConnection) jako nepruhledne objekty s frontou udalosti a logu. | apssh_transport, apssh_connection | any | `apssh_connection`, `apssh_session_connection`, `readTransportText()`, `c_api::readTransport()`, `clientStateName()`, `linkEventJson()`, `connectionEventJson()`, `c_api::clientEventJson()`, `sessionConnectionEventJson()`, `c_api::sessionEventJson()`, `takeThreadLog()`, `c_api::takeLogJson()`, `onConnection()`, `fixedArray()`, `reader()`, `okStatus()`, `c_api::linkPhaseName()`, `c_api::sessionStateName()`, `c_api::readReconnect()`, `fields()`, `apssh_connection_close()`, `apssh_connection_wait_events()`, `apssh_connection_take_log()`, `apssh_connection_state()`, `apssh_connection_reconnect_now()`, `apssh_connection_start_registration()`, `apssh_connection_confirm_registration()`, `apssh_connection_cancel_registration()`, `apssh_connection_start_device_add()`, `apssh_connection_confirm_device_add()`, `apssh_connection_confirm_pairing_code()`, `apssh_connection_discard_device_add()`, `apssh_connection_approve_device_add()`, `apssh_connection_reject_device_add()`, `apssh_connection_connect()`, `apssh_connection_send_hello()`, `apssh_connection_accept_peer_device_list()`, `apssh_session_connection_send()`, `apssh_session_connection_state()`, `apssh_session_connection_take_log()`, `apssh_session_connection_close()`, `apssh_connection_revoke_device()`, `apssh_connection_rename_device()` |
| `src/apssh/c_api/apssh_c_device.cpp` | C API fasady L6: zarizeni nad profilem na disku (apssh_device_*) a jeho relace (apssh_device_session_*) jako nepruhledne objekty; stav, seznamy a udalosti jako JSON. | apssh_device, apssh_identity, apssh_secure | any | `onDevice()`, `onSession()`, `fixedArray()`, `putCode()`, `requestJson()`, `incomingJson()`, `Overloaded`, `eventJson()`, `statusJson()`, `sessionInfoJson()`, `giveSession()`, `okStatus()`, `apssh_device_open()`, `apssh_device_free()`, `apssh_device_status()`, `apssh_device_set_setting()`, `apssh_device_connect()`, `apssh_device_wait_connected()`, `apssh_device_disconnect()`, `apssh_device_reconnect_now()`, `apssh_device_wait_events()`, `apssh_device_register_account()`, `apssh_device_complete_registration()`, `apssh_device_cancel_registration()`, `apssh_device_request_device_add()`, `apssh_device_confirm_device_add()`, `apssh_device_confirm_pairing_code()`, `apssh_device_discard_device_add()`, `apssh_device_pending_requests()`, `apssh_device_approve_device_add()`, `apssh_device_reject_device_add()`, `apssh_device_devices()`, `apssh_device_rename()`, `apssh_device_revoke()`, `apssh_device_reset_account()`, `apssh_device_forget_service_key()`, `apssh_device_reject_incoming()`, `apssh_device_pending_incoming()`, `apssh_device_sessions()`, `apssh_device_session_wait_open()`, `apssh_device_session_send()`, `apssh_device_session_state()`, `apssh_device_session_close()` |
| `src/apssh/c_api/c_api_support.h` | Spolecne pomucky zdrojovych souboru C API: zaznam logu a jeho fronty, sdileny logger, prevod chyb a bufferu, cteni konfigurace automatu zarizeni. | core, log, apssh_secure, apssh_control, apssh_connection | any | `LogRecord`, `ThreadLog`, `coreLogger()`, `setThreadLog()`, `takeLogJson()`, `finishCall()`, `guardedCall()`, `giveBytes()`, `giveText()`, `giveJson()`, `resetBuffer()`, `viewOf()`, `readTransport()`, `readReconnect()`, `linkPhaseName()`, `sessionStateName()` |
| `src/apssh/c_api/device_handles.h` | Vnitrni: nepruhledne objekty fasady (apssh_device, apssh_device_session, apssh_chat) sdilene zdrojovymi soubory C API. | apssh_device, apssh_chat | – | `apssh_device_link`, `apssh_device`, `apssh_device_session`, `apssh_chat` |
| `src/apssh/c_api/json_values.cpp` | Implementace prevodu hodnot ridiciho spojeni mezi typy C++ a JSON pro C API. | apssh_codec | any | `enumFromName()`, `readEnum()`, `readDeviceClass()`, `deviceAddEndName()`, `deviceStatusJson()`, `parseObject()`, `ObjectReader::fail()`, `ObjectReader::has()`, `ObjectReader::take()`, `ObjectReader::text()`, `ObjectReader::textOr()`, `ObjectReader::number()`, `ObjectReader::numberOr()`, `ObjectReader::booleanOr()`, `ObjectReader::bytes()`, `ObjectReader::bytesOr()`, `bytes()`, `ObjectReader::copyFixed()`, `ObjectReader::object()`, `ObjectReader::array()`, `ObjectReader::finish()`, `failed()`, `closeReasonText()`, `closeReasonName()`, `deviceInfoJson()`, `pendingJson()`, `clientEventJson()`, `sessionEventJson()`, `commandJson()`, `wireMessagesJson()`, `deviceInfoFromJson()`, `reader()`, `pendingFromJson()`, `commandResultFromJson()`, `notificationFromJson()`, `timingFromJson()`, `protocolVersionsFromJson()`, `okStatus()`, `transportCloseReason()`, `invalid()`, `legCloseReason()`, `byeReasonFromName()`, `sessionRequestFromJson()` |
| `src/apssh/c_api/json_values.h` | Prevod hodnot ridiciho spojeni (udalosti, prikazy, vysledky, oznameni, konfigurace) mezi typy C++ a JSON pro C API. | core, apssh_control | any | `hexOf()`, `parseObject()`, `ObjectReader`, `has()`, `text()`, `textOr()`, `number()`, `numberOr()`, `booleanOr()`, `bytes()`, `fixed()`, `object()`, `array()`, `fail()`, `finish()`, `take()`, `copyFixed()`, `deviceInfoJson()`, `pendingJson()`, `clientEventJson()`, `sessionEventJson()`, `commandJson()`, `wireMessagesJson()`, `closeReasonText()`, `deviceInfoFromJson()`, `pendingFromJson()`, `commandResultFromJson()`, `notificationFromJson()`, `timingFromJson()`, `protocolVersionsFromJson()`, `transportCloseReason()`, `legCloseReason()`, `byeReasonFromName()`, `sessionRequestFromJson()` |
