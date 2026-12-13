# Mapa kódu – ithaca-lib: `apssh_c`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_c["apssh_c"]
        n_include_ithaca_apssh_apssh_c_h["<b>apssh_c.h</b><br/>apssh_api_version()<br/>apssh_buffer_free()<br/>apssh_last_error()<br/>apssh_error_name()<br/>apssh_device_keys_generate()<br/>apssh_device_keys_from_serialized()<br/>apssh_device_keys_serialize_for_tests()<br/>apssh_device_keys_describe()<br/>… +57"]:::c3
        n_src_apssh_c_api_apssh_c_cpp["<b>apssh_c.cpp</b><br/>LogRecord<br/>sharedLogger()<br/>LogScope<br/>finish()<br/>guarded()<br/>give()<br/>okStatus()<br/>reset()<br/>… +78"]:::c3
        n_src_apssh_c_api_json_values_cpp["<b>json_values.cpp</b><br/>enumFromName()<br/>readEnum()<br/>readDeviceClass()<br/>deviceAddEndName()<br/>deviceStatusJson()<br/>parseObject()<br/>ObjectReader::fail()<br/>ObjectReader::has()<br/>… +34"]:::c3
        n_src_apssh_c_api_json_values_h["<b>json_values.h</b><br/>hexOf()<br/>parseObject()<br/>ObjectReader<br/>has()<br/>text()<br/>textOr()<br/>number()<br/>numberOr()<br/>… +25"]:::c3
    end
    subgraph n_sg_apssh_c_tests["apssh_c-tests"]
        n_tests_apssh_c_api_header_check_c["header_check.c"]:::c4
        n_tests_apssh_c_api_test_apssh_c_cpp["test_apssh_c.cpp"]:::c4
    end
    subgraph n_sg_apssh_codec["apssh_codec"]
        n_include_ithaca_apssh_codec_text_h["text.h"]:::c5
    end
    subgraph n_sg_apssh_control["apssh_control"]
        n_include_ithaca_apssh_control_control_client_h["control_client.h"]:::c7
        n_include_ithaca_apssh_control_control_server_h["control_server.h"]:::c7
    end
    subgraph n_sg_apssh_events["apssh_events"]
        n_include_ithaca_apssh_events_event_h["event.h"]:::c9
    end
    subgraph n_sg_apssh_identity["apssh_identity"]
        n_include_ithaca_apssh_identity_device_list_h["device_list.h"]:::c11
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_fingerprint_h["fingerprint.h"]:::c13
        n_include_ithaca_apssh_secure_random_source_h["random_source.h"]:::c13
        n_include_ithaca_apssh_secure_signatures_h["signatures.h"]:::c13
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c24
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c26
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c26
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c35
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
    n_src_apssh_c_api_apssh_c_cpp --> n_src_apssh_c_api_json_values_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/apssh/apssh_c.h` | Ploche C API jadra apssh pro sdilenou knihovnu: automat zarizeni, automat relay, relace mezi zarizenimi, koder logu, otisky a softwarove klice. | – | any | `apssh_api_version()`, `apssh_buffer_free()`, `apssh_last_error()`, `apssh_error_name()`, `apssh_device_keys_generate()`, `apssh_device_keys_from_serialized()`, `apssh_device_keys_serialize_for_tests()`, `apssh_device_keys_describe()`, `apssh_device_keys_free()`, `apssh_service_key_generate()`, `apssh_service_public_key()`, `apssh_fingerprint()`, `apssh_fingerprint_text()`, `apssh_device_list_describe()`, `apssh_email_hint()`, `apssh_event_catalog()`, `apssh_client_free()`, `apssh_client_receive()`, `apssh_client_take_output()`, `apssh_client_tick()`, `apssh_client_next_wake_ms()`, `apssh_client_transport_closed()`, `apssh_client_close()`, `apssh_client_take_events()`, `apssh_client_take_log()`, `apssh_client_take_wire_messages()`, `apssh_client_state()`, `apssh_client_push_random()`, `apssh_client_start_registration()`, `apssh_client_confirm_registration()`, `apssh_client_cancel_registration()`, `apssh_client_start_device_add()`, `apssh_client_confirm_device_add()`, `apssh_client_confirm_pairing_code()`, `apssh_client_discard_device_add()`, `apssh_client_discard_device_add_at()`, `apssh_client_approve_device_add()`, `apssh_client_reject_device_add()`, `apssh_client_send_hello()`, `apssh_session_free()`, `apssh_session_receive()`, `apssh_session_take_output()`, `apssh_session_tick()`, `apssh_session_next_wake_ms()`, `apssh_session_transport_closed()`, `apssh_session_send()`, `apssh_session_take_received()`, `apssh_session_close()`, `apssh_session_take_events()`, `apssh_session_take_log()`, `apssh_session_state()`, `apssh_session_push_random()`, `apssh_server_create()`, `apssh_server_free()`, `apssh_server_receive()`, `apssh_server_take_output()`, `apssh_server_tick()`, `apssh_server_next_wake_ms()`, `apssh_server_transport_closed()`, `apssh_server_take_commands()`, `apssh_server_notify()`, `apssh_server_close()`, `apssh_server_take_log()`, `apssh_server_take_wire_messages()`, `apssh_server_state()` |
| `src/apssh/c_api/apssh_c.cpp` | Implementace plocheho C API: nepruhledne objekty nad ControlClient, ControlServer a DeviceSession, prevod chyb na kody, log do fronty objektu. | crypto, log, apssh_codec, apssh_events, apssh_secure, apssh_identity, apssh_control | any | `LogRecord`, `sharedLogger()`, `LogScope`, `finish()`, `guarded()`, `give()`, `okStatus()`, `reset()`, `fixedArray()`, `logJson()`, `fieldTypeName()`, `CommonConfig`, `readCommon()`, `apssh_device_keys`, `apssh_client`, `apssh_server`, `apssh_session`, `onClient()`, `onClientAt()`, `onServer()`, `onServerAt()`, `onSession()`, `onSessionAt()`, `sessionStateJson()`, `apssh_buffer_free()`, `apssh_last_error()`, `apssh_error_name()`, `errorCodeName()`, `apssh_device_keys_generate()`, `apssh_device_keys_from_serialized()`, `apssh_device_keys_serialize_for_tests()`, `apssh_device_keys_describe()`, `apssh_service_key_generate()`, `apssh_service_public_key()`, `apssh_fingerprint()`, `apssh_fingerprint_text()`, `apssh_device_list_describe()`, `apssh_event_encode()`, `apssh_email_hint()`, `apssh_event_catalog()`, `apssh_client_receive()`, `apssh_client_take_output()`, `apssh_client_tick()`, `apssh_client_next_wake_ms()`, `apssh_client_transport_closed()`, `apssh_client_close()`, `apssh_client_take_events()`, `apssh_client_take_log()`, `apssh_client_take_wire_messages()`, `apssh_client_state()`, `apssh_client_push_random()`, `apssh_client_start_registration()`, `apssh_client_confirm_registration()`, `apssh_client_cancel_registration()`, `apssh_client_start_device_add()`, `apssh_client_confirm_device_add()`, `apssh_client_confirm_pairing_code()`, `apssh_client_discard_device_add()`, `apssh_client_discard_device_add_at()`, `apssh_client_approve_device_add()`, `apssh_client_reject_device_add()`, `apssh_client_send_hello()`, `apssh_session_receive()`, `apssh_session_take_output()`, `apssh_session_tick()`, `apssh_session_next_wake_ms()`, `apssh_session_transport_closed()`, `apssh_session_send()`, `apssh_session_take_received()`, `apssh_session_close()`, `apssh_session_take_events()`, `apssh_session_take_log()`, `apssh_session_state()`, `apssh_session_push_random()`, `apssh_server_create()`, `apssh_server_receive()`, `apssh_server_take_output()`, `apssh_server_tick()`, `apssh_server_next_wake_ms()`, `apssh_server_transport_closed()`, `apssh_server_take_commands()`, `apssh_server_notify()`, `apssh_server_close()`, `apssh_server_take_log()`, `apssh_server_take_wire_messages()`, `apssh_server_state()` |
| `src/apssh/c_api/json_values.cpp` | Implementace prevodu hodnot ridiciho spojeni mezi typy C++ a JSON pro C API. | apssh_codec | any | `enumFromName()`, `readEnum()`, `readDeviceClass()`, `deviceAddEndName()`, `deviceStatusJson()`, `parseObject()`, `ObjectReader::fail()`, `ObjectReader::has()`, `ObjectReader::take()`, `ObjectReader::text()`, `ObjectReader::textOr()`, `ObjectReader::number()`, `ObjectReader::numberOr()`, `ObjectReader::booleanOr()`, `ObjectReader::bytes()`, `ObjectReader::bytesOr()`, `bytes()`, `ObjectReader::copyFixed()`, `ObjectReader::object()`, `ObjectReader::array()`, `ObjectReader::finish()`, `failed()`, `closeReasonText()`, `closeReasonName()`, `deviceInfoJson()`, `pendingJson()`, `clientEventJson()`, `sessionEventJson()`, `commandJson()`, `wireMessagesJson()`, `deviceInfoFromJson()`, `reader()`, `pendingFromJson()`, `commandResultFromJson()`, `notificationFromJson()`, `timingFromJson()`, `protocolVersionsFromJson()`, `okStatus()`, `transportCloseReason()`, `invalid()`, `legCloseReason()`, `byeReasonFromName()` |
| `src/apssh/c_api/json_values.h` | Prevod hodnot ridiciho spojeni (udalosti, prikazy, vysledky, oznameni, konfigurace) mezi typy C++ a JSON pro C API. | core, apssh_control | any | `hexOf()`, `parseObject()`, `ObjectReader`, `has()`, `text()`, `textOr()`, `number()`, `numberOr()`, `booleanOr()`, `bytes()`, `fixed()`, `object()`, `array()`, `fail()`, `finish()`, `take()`, `copyFixed()`, `deviceInfoJson()`, `pendingJson()`, `clientEventJson()`, `sessionEventJson()`, `commandJson()`, `wireMessagesJson()`, `closeReasonText()`, `deviceInfoFromJson()`, `pendingFromJson()`, `commandResultFromJson()`, `notificationFromJson()`, `timingFromJson()`, `protocolVersionsFromJson()`, `transportCloseReason()`, `legCloseReason()`, `byeReasonFromName()` |
