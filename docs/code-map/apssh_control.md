# Mapa kódu – ithaca-lib: `apssh_control`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_control["apssh_control"]
        n_include_ithaca_apssh_control_common_h["<b>common.h</b><br/>CloseReason<br/>closeReasonName()<br/>ControlTiming<br/>WireMessage"]:::c12
        n_include_ithaca_apssh_control_control_client_h["<b>control_client.h</b><br/>ClientAccount<br/>HelloCompleted<br/>OperationFailed<br/>RegistrationCreated<br/>RegistrationEmailConfirmed<br/>RegistrationExpired<br/>RegistrationCancelled<br/>RegistrationCompleted<br/>… +74"]:::c12
        n_include_ithaca_apssh_control_control_server_h["<b>control_server.h</b><br/>LookupDevice<br/>StoreDeviceList<br/>SessionReady<br/>StartRegistration<br/>VerifyRegistrationCode<br/>CreateAccount<br/>CancelRegistration<br/>StartDeviceAdd<br/>… +53"]:::c12
        n_include_ithaca_apssh_control_device_session_h["<b>device_session.h</b><br/>sessionRoleName()<br/>SessionOpened<br/>SessionFailed<br/>SessionClosed<br/>SessionDeviceListChanged<br/>sessionEventName()<br/>DeviceSession<br/>Config<br/>… +17"]:::c12
        n_include_ithaca_apssh_control_messages_h["<b>messages.h</b><br/>MessageType<br/>messageTypeName()<br/>isRequestType()<br/>messageTypeFromName()<br/>ProtocolError<br/>protocolErrorName()<br/>protocolErrorFromName()<br/>ErrorInfo<br/>… +51"]:::c12
        n_src_apssh_control_common_cpp["<b>common.cpp</b><br/>closeReasonName()"]:::c12
        n_src_apssh_control_control_client_cpp["<b>control_client.cpp</b><br/>userKeyField()<br/>clientEventName()<br/>ControlClient::create()<br/>client()<br/>ControlClient::log()<br/>ControlClient::collectOutput()<br/>ControlClient::sendPlain()<br/>ControlClient::sendRequest()<br/>… +54"]:::c12
        n_src_apssh_control_control_server_cpp["<b>control_server.cpp</b><br/>errorOf()<br/>statusIn()<br/>std::find()<br/>retryOf()<br/>validAuditLimit()<br/>commandName()<br/>commandStatusName()<br/>commandStatusFromName()<br/>… +32"]:::c12
        n_src_apssh_control_device_session_cpp["<b>device_session.cpp</b><br/>sessionEventName()<br/>DeviceSession::create()<br/>session()<br/>DeviceSession::collect()<br/>DeviceSession::finishOpen()<br/>DeviceSession::afterChannel()<br/>DeviceSession::receive()<br/>DeviceSession::takeOutput()<br/>… +6"]:::c12
        n_src_apssh_control_helpers_h["<b>helpers.h</b><br/>byeCloseReason()<br/>findDevice()"]:::c12
        n_src_apssh_control_messages_cpp["<b>messages.cpp</b><br/>TypeName<br/>enumFromName()<br/>allDigits()<br/>validSizedText()<br/>copyBytes()<br/>Fields<br/>take()<br/>text()<br/>… +56"]:::c12
    end
    subgraph n_sg_apssh_c["apssh_c"]
        n_src_apssh_c_api_apssh_c_cpp["apssh_c.cpp"]:::c4
        n_src_apssh_c_api_c_api_support_h["c_api_support.h"]:::c4
        n_src_apssh_c_api_json_values_h["json_values.h"]:::c4
    end
    subgraph n_sg_apssh_codec["apssh_codec"]
        n_include_ithaca_apssh_codec_cbor_h["cbor.h"]:::c8
        n_include_ithaca_apssh_codec_text_h["text.h"]:::c8
    end
    subgraph n_sg_apssh_connection["apssh_connection"]
        n_include_ithaca_apssh_connection_control_connection_h["control_connection.h"]:::c10
        n_include_ithaca_apssh_connection_link_events_h["link_events.h"]:::c10
        n_include_ithaca_apssh_connection_session_connection_h["session_connection.h"]:::c10
    end
    subgraph n_sg_apssh_connection_tests["apssh_connection-tests"]
        n_tests_apssh_connection_test_state_order_cpp["test_state_order.cpp"]:::c11
        n_tests_apssh_network_test_connections_cpp["test_connections.cpp"]:::c11
    end
    subgraph n_sg_apssh_control_tests["apssh_control-tests"]
        n_tests_apssh_control_control_test_relay_h["control_test_relay.h"]:::c13
        n_tests_apssh_control_example_apssh_control_cpp["example_apssh_control.cpp"]:::c13
        n_tests_apssh_control_test_device_session_cpp["test_device_session.cpp"]:::c13
        n_tests_apssh_control_test_messages_cpp["test_messages.cpp"]:::c13
        n_tests_apssh_control_test_server_cpp["test_server.cpp"]:::c13
    end
    subgraph n_sg_apssh_device["apssh_device"]
        n_include_ithaca_apssh_device_device_h["device.h"]:::c14
    end
    subgraph n_sg_apssh_events["apssh_events"]
        n_include_ithaca_apssh_events_event_h["event.h"]:::c16
    end
    subgraph n_sg_apssh_identity["apssh_identity"]
        n_include_ithaca_apssh_identity_device_list_h["device_list.h"]:::c18
        n_include_ithaca_apssh_identity_device_list_keeper_h["device_list_keeper.h"]:::c18
    end
    subgraph n_sg_apssh_local_ui["apssh_local_ui"]
        n_src_apssh_local_ui_local_service_cpp["local_service.cpp"]:::c20
    end
    subgraph n_sg_apssh_profile["apssh_profile"]
        n_include_ithaca_apssh_profile_profile_h["profile.h"]:::c22
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_auth_frame_h["auth_frame.h"]:::c24
        n_include_ithaca_apssh_secure_device_channel_h["device_channel.h"]:::c24
        n_include_ithaca_apssh_secure_fingerprint_h["fingerprint.h"]:::c24
        n_include_ithaca_apssh_secure_random_source_h["random_source.h"]:::c24
        n_include_ithaca_apssh_secure_relay_channel_h["relay_channel.h"]:::c24
        n_include_ithaca_apssh_secure_secret_wrap_h["secret_wrap.h"]:::c24
        n_include_ithaca_apssh_secure_signatures_h["signatures.h"]:::c24
        n_include_ithaca_apssh_secure_types_h["types.h"]:::c24
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c39
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_device_keys_h["device_keys.h"]:::c41
        n_include_ithaca_crypto_hash_h["hash.h"]:::c41
        n_include_ithaca_crypto_p256_h["p256.h"]:::c41
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c41
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c41
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c50
    end
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_control_control_client_h
    n_include_ithaca_apssh_connection_link_events_h --> n_include_ithaca_apssh_control_common_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_apssh_control_device_session_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_apssh_control_common_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_apssh_control_device_session_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_apssh_control_messages_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_apssh_events_event_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_apssh_identity_device_list_keeper_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_apssh_secure_random_source_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_apssh_secure_relay_channel_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_log_log_h
    n_include_ithaca_apssh_control_control_server_h --> n_include_ithaca_apssh_control_common_h
    n_include_ithaca_apssh_control_control_server_h --> n_include_ithaca_apssh_control_messages_h
    n_include_ithaca_apssh_control_control_server_h --> n_include_ithaca_apssh_events_event_h
    n_include_ithaca_apssh_control_control_server_h --> n_include_ithaca_apssh_secure_random_source_h
    n_include_ithaca_apssh_control_control_server_h --> n_include_ithaca_apssh_secure_relay_channel_h
    n_include_ithaca_apssh_control_control_server_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_control_control_server_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_apssh_control_control_server_h --> n_include_ithaca_log_log_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_apssh_control_common_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_apssh_control_messages_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_apssh_identity_device_list_keeper_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_apssh_secure_device_channel_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_apssh_secure_random_source_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_apssh_secure_types_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_log_log_h
    n_include_ithaca_apssh_control_messages_h --> n_include_ithaca_apssh_codec_cbor_h
    n_include_ithaca_apssh_control_messages_h --> n_include_ithaca_apssh_identity_device_list_h
    n_include_ithaca_apssh_control_messages_h --> n_include_ithaca_apssh_secure_types_h
    n_include_ithaca_apssh_control_messages_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_control_messages_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_apssh_device_device_h --> n_include_ithaca_apssh_control_control_client_h
    n_include_ithaca_apssh_profile_profile_h --> n_include_ithaca_apssh_control_control_client_h
    n_include_ithaca_apssh_profile_profile_h --> n_include_ithaca_apssh_control_messages_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_control_control_client_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_control_control_server_h
    n_src_apssh_c_api_c_api_support_h --> n_include_ithaca_apssh_control_control_client_h
    n_src_apssh_c_api_json_values_h --> n_include_ithaca_apssh_control_control_client_h
    n_src_apssh_c_api_json_values_h --> n_include_ithaca_apssh_control_control_server_h
    n_src_apssh_control_common_cpp --> n_include_ithaca_apssh_control_common_h
    n_src_apssh_control_control_client_cpp --> n_include_ithaca_apssh_control_control_client_h
    n_src_apssh_control_control_client_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_src_apssh_control_control_client_cpp --> n_include_ithaca_apssh_secure_secret_wrap_h
    n_src_apssh_control_control_client_cpp --> n_include_ithaca_apssh_secure_signatures_h
    n_src_apssh_control_control_client_cpp --> n_src_apssh_control_helpers_h
    n_src_apssh_control_control_server_cpp --> n_include_ithaca_apssh_control_control_server_h
    n_src_apssh_control_control_server_cpp --> n_include_ithaca_apssh_secure_auth_frame_h
    n_src_apssh_control_control_server_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_src_apssh_control_control_server_cpp --> n_include_ithaca_apssh_secure_signatures_h
    n_src_apssh_control_control_server_cpp --> n_src_apssh_control_helpers_h
    n_src_apssh_control_device_session_cpp --> n_include_ithaca_apssh_control_device_session_h
    n_src_apssh_control_device_session_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_control_helpers_h --> n_include_ithaca_apssh_control_common_h
    n_src_apssh_control_helpers_h --> n_include_ithaca_apssh_control_messages_h
    n_src_apssh_control_helpers_h --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_control_helpers_h --> n_include_ithaca_apssh_identity_device_list_h
    n_src_apssh_control_messages_cpp --> n_include_ithaca_apssh_codec_text_h
    n_src_apssh_control_messages_cpp --> n_include_ithaca_apssh_control_messages_h
    n_src_apssh_control_messages_cpp --> n_include_ithaca_apssh_secure_auth_frame_h
    n_src_apssh_control_messages_cpp --> n_include_ithaca_apssh_secure_secret_wrap_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_control_common_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_control_messages_h
    n_tests_apssh_connection_test_state_order_cpp --> n_include_ithaca_apssh_control_control_server_h
    n_tests_apssh_control_control_test_relay_h --> n_include_ithaca_apssh_control_control_client_h
    n_tests_apssh_control_control_test_relay_h --> n_include_ithaca_apssh_control_control_server_h
    n_tests_apssh_control_example_apssh_control_cpp --> n_include_ithaca_apssh_control_control_client_h
    n_tests_apssh_control_example_apssh_control_cpp --> n_include_ithaca_apssh_control_control_server_h
    n_tests_apssh_control_test_device_session_cpp --> n_include_ithaca_apssh_control_device_session_h
    n_tests_apssh_control_test_messages_cpp --> n_include_ithaca_apssh_control_messages_h
    n_tests_apssh_control_test_server_cpp --> n_include_ithaca_apssh_control_control_server_h
    n_tests_apssh_network_test_connections_cpp --> n_include_ithaca_apssh_control_control_server_h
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
| `include/ithaca/apssh/control/common.h` | Spolecne typy automatu ridiciho spojeni: duvod konce spojeni, casove meze a zaznam zpravy pro testy. | – | any | `CloseReason`, `closeReasonName()`, `ControlTiming`, `WireMessage` |
| `include/ithaca/apssh/control/control_client.h` | ControlClient: stavovy automat ridiciho spojeni na strane zarizeni (hello, registrace, pridani zarizeni, spojeni) bez I/O. | core, crypto, log, apssh_events, apssh_secure, apssh_identity | any | `ClientAccount`, `HelloCompleted`, `OperationFailed`, `RegistrationCreated`, `RegistrationEmailConfirmed`, `RegistrationExpired`, `RegistrationCancelled`, `RegistrationCompleted`, `DeviceAddCreated`, `DeviceAddCodeReady`, `DeviceAddCompleted`, `DeviceAddEnded`, `DeviceAddRequested`, `DeviceAddDecided`, `DeviceAddResolvedElsewhere`, `DeviceListChanged`, `DevicesStatusReceived`, `ConnectAccepted`, `IncomingSessionReceived`, `ConnectionClosed`, `clientEventName()`, `ControlClient`, `Config`, `State`, `create()`, `receive()`, `takeOutput()`, `tick()`, `nextWakeMs()`, `transportClosed()`, `close()`, `takeEvents()`, `takeWireMessages()`, `deviceId()`, `startRegistration()`, `confirmRegistration()`, `cancelRegistration()`, `startDeviceAdd()`, `confirmDeviceAdd()`, `confirmPairingCode()`, `discardDeviceAdd()`, `approveDeviceAdd()`, `rejectDeviceAdd()`, `connect()`, `sessionConfig()`, `openSession()`, `acceptPeerDeviceList()`, `sendHello()`, `revokeDevice()`, `renameDevice()`, `OutstandingRequest`, `Approval`, `emit()`, `log()`, `requireReady()`, `sendRequest()`, `sendPlain()`, `collectOutput()`, `sendErrorReply()`, `rejectMessage()`, `finish()`, `makeHello()`, `doSendHello()`, `handleMessage()`, `handleResponse()`, `handleResult()`, `handleError()`, `handleNotification()`, `handleHelloResult()`, `handleDeviceAddResult()`, `handleDeviceAddPending()`, `handleListUpdate()`, `sendAccountInit()`, `completeRegistration()`, `pairingCodeKnown()`, `tryCompleteDeviceAdd()`, `discardResult()`, `endDeviceAdd()`, `signAndSendApproval()`, `userPrivateKey()`, `publishList()`, `adoptList()` |
| `include/ithaca/apssh/control/control_server.h` | ControlServer: stavovy automat jednoho ridiciho spojeni na strane relay - stavy, povolene zpravy, validace, typovane prikazy pro uloziste a politiku relay. | core, crypto, log, apssh_events, apssh_secure | any | `LookupDevice`, `StoreDeviceList`, `SessionReady`, `StartRegistration`, `VerifyRegistrationCode`, `CreateAccount`, `CancelRegistration`, `StartDeviceAdd`, `VerifyDeviceAddCode`, `ApproveDeviceAdd`, `RejectDeviceAdd`, `OpenSession`, `CloseTransport`, `ServerCommand`, `commandName()`, `CommandStatus`, `commandStatusName()`, `commandStatusFromName()`, `ServerAccount`, `CommandResult`, `ControlServer`, `Config`, `create()`, `receive()`, `takeOutput()`, `tick()`, `nextWakeMs()`, `transportClosed()`, `takeCommands()`, `complete()`, `notify()`, `offerNotification()`, `close()`, `takeWireMessages()`, `isAuthenticated()`, `deviceId()`, `deviceSigningKey()`, `HelloWork`, `Active`, `OperationState`, `KnownPairing`, `HeldList`, `collectOutput()`, `sendPlain()`, `issue()`, `replyResult()`, `replyError()`, `finishConnection()`, `writeEvent()`, `handleMessage()`, `drainQueue()`, `startRequest()`, `startHello()`, `startApprove()`, `startReject()`, `decisionPairing()`, `completeLookup()`, `continueHello()`, `completeCommand()`, `parseHeld()`, `notificationFits()` |
| `include/ithaca/apssh/control/device_session.h` | DeviceSession: relace mezi dvema zarizenimi nad datovou nohou (token nohy, apssh obal, proud sifrovanych dat, radne zavreni) bez I/O. | core, crypto, log, apssh_secure, apssh_identity | any | `sessionRoleName()`, `SessionOpened`, `SessionFailed`, `SessionClosed`, `SessionDeviceListChanged`, `sessionEventName()`, `DeviceSession`, `Config`, `State`, `create()`, `receive()`, `takeOutput()`, `tick()`, `nextWakeMs()`, `transportClosed()`, `send()`, `takeReceived()`, `close()`, `takeEvents()`, `deviceId()`, `peerDeviceId()`, `emit()`, `collect()`, `afterChannel()`, `finishOpen()` |
| `include/ithaca/apssh/control/messages.h` | Typovane ridici zpravy protokolu apssh (pozadavky, vysledky, chyby, oznameni) a jejich prisny kodek nad deterministickym CBOR. | core, crypto, apssh_codec, apssh_secure, apssh_identity | any | `MessageType`, `messageTypeName()`, `isRequestType()`, `messageTypeFromName()`, `ProtocolError`, `protocolErrorName()`, `protocolErrorFromName()`, `ErrorInfo`, `byeReasonName()`, `deviceRoleName()`, `deviceStateName()`, `pendingKindName()`, `pendingStateName()`, `deviceAddOutcomeName()`, `DeviceInfo`, `Pending`, `Hello`, `Register`, `RegisterConfirm`, `AccountInit`, `RegisterCancel`, `DeviceAddRequest`, `DeviceAddConfirm`, `DeviceAddApprove`, `DeviceAddReject`, `Connect`, `Ping`, `Request`, `requestType()`, `EmptyResult`, `HelloResult`, `RegisterResult`, `RegisterConfirmResult`, `DeviceAddRequestResult`, `DeviceAddConfirmResult`, `ConnectResult`, `RegisterEmailConfirmed`, `RegisterExpired`, `DeviceAddPending`, `DeviceAddResult`, `DeviceAddResolved`, `IncomingSession`, `DeviceListUpdate`, `RecentAddress`, `DeviceStatus`, `DevicesStatus`, `Bye`, `notificationType()`, `encodeRequest()`, `encodeResult()`, `encodeError()`, `encodeNotification()`, `DecodeFailure`, `Response`, `DecodedMessage`, `decodeMessage()`, `decodeResult()`, `validDeviceInfo()`, `lowercaseEmail()` |
| `src/apssh/control/common.cpp` | Jmena duvodu konce ridiciho spojeni podle katalogu logu. | – | any | `closeReasonName()` |
| `src/apssh/control/control_client.cpp` | Implementace ControlClient: hello a pending, parovani odpovedi, registrace, pridani zarizeni z obou stran, spojeni, keepalive. | apssh_secure | any | `userKeyField()`, `clientEventName()`, `ControlClient::create()`, `client()`, `ControlClient::log()`, `ControlClient::collectOutput()`, `ControlClient::sendPlain()`, `ControlClient::sendRequest()`, `ControlClient::sendErrorReply()`, `ControlClient::rejectMessage()`, `ControlClient::finish()`, `ControlClient::requireReady()`, `okStatus()`, `ControlClient::makeHello()`, `ControlClient::doSendHello()`, `ControlClient::sendHello()`, `doSendHello()`, `ControlClient::publishList()`, `ControlClient::revokeDevice()`, `ControlClient::renameDevice()`, `publishList()`, `ControlClient::receive()`, `ControlClient::tick()`, `ControlClient::nextWakeMs()`, `std::min()`, `ControlClient::transportClosed()`, `ControlClient::close()`, `ControlClient::handleMessage()`, `ControlClient::handleResponse()`, `ControlClient::handleResult()`, `ControlClient::handleError()`, `ControlClient::handleHelloResult()`, `ControlClient::handleNotification()`, `ControlClient::adoptList()`, `ControlClient::handleListUpdate()`, `ControlClient::acceptPeerDeviceList()`, `ControlClient::sessionConfig()`, `ControlClient::openSession()`, `DeviceSession::create()`, `ControlClient::startRegistration()`, `ControlClient::confirmRegistration()`, `ControlClient::cancelRegistration()`, `ControlClient::sendAccountInit()`, `ControlClient::completeRegistration()`, `ControlClient::startDeviceAdd()`, `ControlClient::confirmDeviceAdd()`, `ControlClient::pairingCodeKnown()`, `ControlClient::confirmPairingCode()`, `ControlClient::discardDeviceAdd()`, `discardDeviceAdd()`, `ControlClient::endDeviceAdd()`, `ControlClient::discardResult()`, `ControlClient::handleDeviceAddResult()`, `ControlClient::tryCompleteDeviceAdd()`, `ControlClient::handleDeviceAddPending()`, `ControlClient::userPrivateKey()`, `secure::unwrapUserKey()`, `ControlClient::signAndSendApproval()`, `ControlClient::approveDeviceAdd()`, `signAndSendApproval()`, `ControlClient::rejectDeviceAdd()`, `ControlClient::connect()` |
| `src/apssh/control/control_server.cpp` | Implementace ControlServer: stavy spojeni, povolene zpravy, kontroly, prikazy pro relay a jejich vysledky, audit, keepalive a meze. | apssh_secure | any | `errorOf()`, `statusIn()`, `std::find()`, `retryOf()`, `validAuditLimit()`, `commandName()`, `commandStatusName()`, `commandStatusFromName()`, `ControlServer::create()`, `server()`, `ControlServer::collectOutput()`, `ControlServer::sendPlain()`, `ControlServer::issue()`, `ControlServer::replyResult()`, `ControlServer::replyError()`, `ControlServer::writeEvent()`, `ControlServer::parseHeld()`, `ControlServer::finishConnection()`, `ControlServer::receive()`, `ControlServer::tick()`, `ControlServer::nextWakeMs()`, `ControlServer::transportClosed()`, `ControlServer::close()`, `ControlServer::notify()`, `notify()`, `ControlServer::offerNotification()`, `offerNotification()`, `ControlServer::handleMessage()`, `ControlServer::drainQueue()`, `ControlServer::startRequest()`, `ControlServer::startHello()`, `ControlServer::startApprove()`, `ControlServer::startReject()`, `ControlServer::complete()`, `okStatus()`, `ControlServer::completeLookup()`, `ControlServer::continueHello()`, `ControlServer::completeCommand()`, `badCall()`, `ControlServer::notificationFits()` |
| `src/apssh/control/device_session.cpp` | Implementace DeviceSession: token nohy, apssh obal nad DeviceChannel, udalosti relace, radne zavreni a log e2e_closed. | apssh_events | any | `sessionEventName()`, `DeviceSession::create()`, `session()`, `DeviceSession::collect()`, `DeviceSession::finishOpen()`, `DeviceSession::afterChannel()`, `DeviceSession::receive()`, `DeviceSession::takeOutput()`, `part()`, `DeviceSession::tick()`, `DeviceSession::nextWakeMs()`, `DeviceSession::transportClosed()`, `DeviceSession::send()`, `DeviceSession::close()` |
| `src/apssh/control/helpers.h` | Vnitrni: pomocne funkce spolecne klientu i serveru ridiciho spojeni (duvod konce z `bye`, hledani zarizeni v seznamu, prazdne ID do logu). | apssh_events, apssh_identity | any | `byeCloseReason()`, `findDevice()` |
| `src/apssh/control/messages.cpp` | Implementace kodeku ridicich zprav: prevod typovanych zprav na deterministicke CBOR a prisne dekodovani podle schematu. | apssh_codec, apssh_secure | any | `TypeName`, `enumFromName()`, `allDigits()`, `validSizedText()`, `copyBytes()`, `Fields`, `take()`, `text()`, `enumeration()`, `bytes()`, `number()`, `boolean()`, `deviceClass()`, `signedList()`, `wrappedUserKey()`, `protocolVersions()`, `CborValue::bytes()`, `signedListValue()`, `deviceInfoValue()`, `readDeviceInfo()`, `fields()`, `pendingValue()`, `readPending()`, `requestValue()`, `Visitor`, `readRequestBody()`, `resultValue()`, `readResult()`, `requestTypeOfResult()`, `errorHasRetry()`, `readError()`, `notificationValue()`, `readDevicesStatus()`, `readNotification()`, `outsideSchema()`, `makeError()`, `finish()`, `messageTypeName()`, `messageTypeFromName()`, `protocolErrorName()`, `protocolErrorFromName()`, `deviceStateName()`, `pendingKindName()`, `pendingStateName()`, `deviceAddOutcomeName()`, `notificationType()`, `validRealm()`, `validEmail()`, `validUserId()`, `std::all_of()`, `validDeviceName()`, `validApplication()`, `validVersionText()`, `validClientAddress()`, `validLegNode()`, `validDeviceInfo()`, `lowercaseEmail()`, `out()`, `encodeRequest()`, `encodeResult()`, `encodeError()`, `encodeNotification()`, `decodeMessage()`, `decodeResult()` |
