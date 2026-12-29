# Mapa kódu – ithaca-lib: `ap_control`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_common_h["<b>common.h</b><br/>CloseReason<br/>closeReasonName()<br/>ControlTiming<br/>WireMessage"]:::c9
        n_include_ithaca_ap_control_control_client_h["<b>control_client.h</b><br/>ClientAccount<br/>HelloCompleted<br/>OperationFailed<br/>RegistrationCreated<br/>RegistrationEmailConfirmed<br/>RegistrationExpired<br/>RegistrationCancelled<br/>RegistrationCompleted<br/>… +132"]:::c9
        n_include_ithaca_ap_control_control_server_h["<b>control_server.h</b><br/>LookupDevice<br/>StoreDeviceList<br/>SessionReady<br/>StartRegistration<br/>VerifyRegistrationCode<br/>CreateAccount<br/>CancelRegistration<br/>StartDeviceAdd<br/>… +76"]:::c9
        n_include_ithaca_ap_control_device_session_h["<b>device_session.h</b><br/>sessionRoleName()<br/>SessionOpened<br/>SessionFailed<br/>SessionClosed<br/>SessionDeviceListChanged<br/>sessionEventName()<br/>DeviceSession<br/>Config<br/>… +17"]:::c9
        n_include_ithaca_ap_control_messages_h["<b>messages.h</b><br/>MessageType<br/>isVersion2Type()<br/>isVersion3Type()<br/>isVersion4Type()<br/>messageTypeName()<br/>isRequestType()<br/>messageTypeFromName()<br/>ProtocolError<br/>… +94"]:::c9
        n_src_ap_control_common_cpp["<b>common.cpp</b><br/>closeReasonName()"]:::c9
        n_src_ap_control_control_client_cpp["<b>control_client.cpp</b><br/>handleFromBytes()<br/>userKeyField()<br/>addAccountAssociatedData()<br/>data()<br/>AddAccountPayload<br/>encodeAddAccountPayload()<br/>codec::encodeCbor()<br/>decodeAddAccountPayload()<br/>… +96"]:::c9
        n_src_ap_control_control_server_cpp["<b>control_server.cpp</b><br/>errorOf()<br/>statusIn()<br/>std::find()<br/>retryOf()<br/>validAuditLimit()<br/>commandName()<br/>commandStatusName()<br/>commandStatusFromName()<br/>… +36"]:::c9
        n_src_ap_control_device_session_cpp["<b>device_session.cpp</b><br/>ContactPeerPort<br/>isMember()<br/>sessionEventName()<br/>DeviceSession::create()<br/>session()<br/>DeviceSession::collect()<br/>DeviceSession::finishOpen()<br/>DeviceSession::afterChannel()<br/>… +8"]:::c9
        n_src_ap_control_helpers_h["<b>helpers.h</b><br/>byeCloseReason()<br/>findDevice()"]:::c9
        n_src_ap_control_messages_cpp["<b>messages.cpp</b><br/>TypeName<br/>enumFromName()<br/>allDigits()<br/>validSizedText()<br/>copyBytes()<br/>Fields<br/>take()<br/>text()<br/>… +75"]:::c9
    end
    subgraph n_sg_ap_c["ap_c"]
        n_src_ap_c_api_ap_c_cpp["ap_c.cpp"]:::c3
        n_src_ap_c_api_c_api_support_h["c_api_support.h"]:::c3
        n_src_ap_c_api_json_values_h["json_values.h"]:::c3
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_cbor_h["cbor.h"]:::c5
        n_include_ithaca_ap_codec_text_h["text.h"]:::c5
    end
    subgraph n_sg_ap_connection["ap_connection"]
        n_include_ithaca_ap_connection_control_connection_h["control_connection.h"]:::c7
        n_include_ithaca_ap_connection_link_events_h["link_events.h"]:::c7
        n_include_ithaca_ap_connection_session_connection_h["session_connection.h"]:::c7
    end
    subgraph n_sg_ap_connection_tests["ap_connection-tests"]
        n_tests_ap_connection_test_own_name_cpp["test_own_name.cpp"]:::c8
        n_tests_ap_connection_test_state_order_cpp["test_state_order.cpp"]:::c8
        n_tests_ap_network_test_connections_cpp["test_connections.cpp"]:::c8
    end
    subgraph n_sg_ap_control_tests["ap_control-tests"]
        n_tests_ap_control_control_client_test_access_h["control_client_test_access.h"]:::c10
        n_tests_ap_control_control_test_relay_h["control_test_relay.h"]:::c10
        n_tests_ap_control_example_ap_control_cpp["example_ap_control.cpp"]:::c10
        n_tests_ap_control_test_device_session_cpp["test_device_session.cpp"]:::c10
        n_tests_ap_control_test_messages_cpp["test_messages.cpp"]:::c10
        n_tests_ap_control_test_messages_v2_cpp["test_messages_v2.cpp"]:::c10
        n_tests_ap_control_test_messages_v3_cpp["test_messages_v3.cpp"]:::c10
        n_tests_ap_control_test_server_cpp["test_server.cpp"]:::c10
    end
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_device_h["device.h"]:::c11
        n_include_ithaca_ap_device_session_h["session.h"]:::c11
    end
    subgraph n_sg_ap_events["ap_events"]
        n_include_ithaca_ap_events_event_h["event.h"]:::c13
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_device_list_h["device_list.h"]:::c15
        n_include_ithaca_ap_identity_device_list_keeper_h["device_list_keeper.h"]:::c15
    end
    subgraph n_sg_ap_profile["ap_profile"]
        n_include_ithaca_ap_profile_profile_h["profile.h"]:::c19
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_auth_frame_h["auth_frame.h"]:::c21
        n_include_ithaca_ap_secure_device_channel_h["device_channel.h"]:::c21
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
        n_include_ithaca_ap_secure_pairing_h["pairing.h"]:::c21
        n_include_ithaca_ap_secure_random_source_h["random_source.h"]:::c21
        n_include_ithaca_ap_secure_relay_channel_h["relay_channel.h"]:::c21
        n_include_ithaca_ap_secure_seal_h["seal.h"]:::c21
        n_include_ithaca_ap_secure_secret_wrap_h["secret_wrap.h"]:::c21
        n_include_ithaca_ap_secure_signatures_h["signatures.h"]:::c21
        n_include_ithaca_ap_secure_types_h["types.h"]:::c21
    end
    subgraph n_sg_ap_testkit["ap_testkit"]
        n_src_ap_testkit_session_pair_cpp["session_pair.cpp"]:::c23
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_device_keys_h["device_keys.h"]:::c52
        n_include_ithaca_crypto_hash_h["hash.h"]:::c52
        n_include_ithaca_crypto_p256_h["p256.h"]:::c52
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c52
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c52
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c71
    end
    n_include_ithaca_ap_connection_control_connection_h --> n_include_ithaca_ap_control_control_client_h
    n_include_ithaca_ap_connection_link_events_h --> n_include_ithaca_ap_control_common_h
    n_include_ithaca_ap_connection_session_connection_h --> n_include_ithaca_ap_control_device_session_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_control_common_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_control_device_session_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_control_messages_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_events_event_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_identity_device_list_keeper_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_secure_pairing_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_secure_random_source_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_secure_relay_channel_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_ap_control_common_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_ap_control_messages_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_ap_events_event_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_ap_secure_pairing_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_ap_secure_random_source_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_ap_secure_relay_channel_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_ap_control_common_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_ap_control_messages_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_ap_identity_device_list_keeper_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_ap_secure_device_channel_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_ap_secure_random_source_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_ap_codec_cbor_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_ap_identity_device_list_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_ap_secure_pairing_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_control_control_client_h
    n_include_ithaca_ap_device_session_h --> n_include_ithaca_ap_control_messages_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_ap_control_control_client_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_ap_control_messages_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_control_control_client_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_control_control_server_h
    n_src_ap_c_api_c_api_support_h --> n_include_ithaca_ap_control_control_client_h
    n_src_ap_c_api_json_values_h --> n_include_ithaca_ap_control_control_client_h
    n_src_ap_c_api_json_values_h --> n_include_ithaca_ap_control_control_server_h
    n_src_ap_control_common_cpp --> n_include_ithaca_ap_control_common_h
    n_src_ap_control_control_client_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_control_control_client_cpp --> n_include_ithaca_ap_control_control_client_h
    n_src_ap_control_control_client_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_control_control_client_cpp --> n_include_ithaca_ap_secure_seal_h
    n_src_ap_control_control_client_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_src_ap_control_control_client_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_control_control_client_cpp --> n_src_ap_control_helpers_h
    n_src_ap_control_control_server_cpp --> n_include_ithaca_ap_control_control_server_h
    n_src_ap_control_control_server_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_src_ap_control_control_server_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_control_control_server_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_control_control_server_cpp --> n_src_ap_control_helpers_h
    n_src_ap_control_device_session_cpp --> n_include_ithaca_ap_control_device_session_h
    n_src_ap_control_device_session_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_control_device_session_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_control_helpers_h --> n_include_ithaca_ap_control_common_h
    n_src_ap_control_helpers_h --> n_include_ithaca_ap_control_messages_h
    n_src_ap_control_helpers_h --> n_include_ithaca_ap_events_event_h
    n_src_ap_control_helpers_h --> n_include_ithaca_ap_identity_device_list_h
    n_src_ap_control_messages_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_control_messages_cpp --> n_include_ithaca_ap_control_messages_h
    n_src_ap_control_messages_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_src_ap_control_messages_cpp --> n_include_ithaca_ap_secure_seal_h
    n_src_ap_control_messages_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_src_ap_testkit_session_pair_cpp --> n_include_ithaca_ap_control_device_session_h
    n_tests_ap_connection_test_own_name_cpp --> n_include_ithaca_ap_control_control_server_h
    n_tests_ap_connection_test_state_order_cpp --> n_include_ithaca_ap_control_control_server_h
    n_tests_ap_control_control_client_test_access_h --> n_include_ithaca_ap_control_control_client_h
    n_tests_ap_control_control_test_relay_h --> n_include_ithaca_ap_control_control_client_h
    n_tests_ap_control_control_test_relay_h --> n_include_ithaca_ap_control_control_server_h
    n_tests_ap_control_example_ap_control_cpp --> n_include_ithaca_ap_control_control_client_h
    n_tests_ap_control_example_ap_control_cpp --> n_include_ithaca_ap_control_control_server_h
    n_tests_ap_control_test_device_session_cpp --> n_include_ithaca_ap_control_device_session_h
    n_tests_ap_control_test_messages_cpp --> n_include_ithaca_ap_control_messages_h
    n_tests_ap_control_test_messages_v2_cpp --> n_include_ithaca_ap_control_messages_h
    n_tests_ap_control_test_messages_v3_cpp --> n_include_ithaca_ap_control_messages_h
    n_tests_ap_control_test_server_cpp --> n_include_ithaca_ap_control_control_server_h
    n_tests_ap_network_test_connections_cpp --> n_include_ithaca_ap_control_control_server_h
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
| `include/ithaca/ap/control/common.h` | Spolecne typy automatu ridiciho spojeni: duvod konce spojeni, casove meze a zaznam zpravy pro testy. | – | any | `CloseReason`, `closeReasonName()`, `ControlTiming`, `WireMessage` |
| `include/ithaca/ap/control/control_client.h` | ControlClient: stavovy automat ridiciho spojeni na strane zarizeni (hello, registrace, pridani zarizeni, spojeni) bez I/O. | core, crypto, log, ap_events, ap_secure, ap_identity | any | `ClientAccount`, `HelloCompleted`, `OperationFailed`, `RegistrationCreated`, `RegistrationEmailConfirmed`, `RegistrationExpired`, `RegistrationCancelled`, `RegistrationCompleted`, `DeviceAddCreated`, `DeviceAddCodeReady`, `DeviceAddCompleted`, `DeviceAddEnded`, `DeviceAddRequested`, `DeviceAddDecided`, `DeviceAddResolvedElsewhere`, `DeviceListChanged`, `DevicesStatusReceived`, `ConnectAccepted`, `IncomingSessionReceived`, `ConnectionClosed`, `InviteCreated`, `InviteCancelCompleted`, `InviteFetched`, `InviteAccepted`, `InviteCompleted`, `InviteRejected`, `InviteStatusReceived`, `InviteRequestReceived`, `InviteResultReceived`, `InviteCancelledReceived`, `ContactRemoved`, `GroupEdgesSynced`, `PairingSasReady`, `PairingCommitMismatch`, `DeviceAddClaimedElsewhere`, `PairingSignatureInvalid`, `PushRegistered`, `MailboxStored`, `MailboxFetched`, `MailboxAcked`, `MailboxAvailableReceived`, `ContactAccountResetReceived`, `clientEventName()`, `ContactPeer`, `ControlClient`, `Config`, `State`, `create()`, `receive()`, `takeOutput()`, `tick()`, `nextWakeMs()`, `transportClosed()`, `close()`, `takeEvents()`, `takeWireMessages()`, `handshakeFailure()`, `deviceId()`, `startRegistration()`, `confirmRegistration()`, `cancelRegistration()`, `startDeviceAdd()`, `confirmDeviceAdd()`, `confirmPairingCode()`, `discardDeviceAdd()`, `approveDeviceAdd()`, `rejectDeviceAdd()`, `claimDeviceAdd()`, `confirmPairingSas()`, `verifyPairingQr()`, `registerPush()`, `setContactPeers()`, `connect()`, `createInvite()`, `cancelInvite()`, `fetchInvite()`, `acceptInvite()`, `completeInvite()`, `rejectInvite()`, `queryInviteStatus()`, `removeContact()`, `sessionConfig()`, `openSession()`, `acceptPeerDeviceList()`, `sendHello()`, `setOwnDeviceName()`, `revokeDevice()`, `renameDevice()`, `OutstandingRequest`, `Approval`, `emit()`, `log()`, `requireReady()`, `sendRequest()`, `sendPlain()`, `collectOutput()`, `sendErrorReply()`, `rejectMessage()`, `finish()`, `makeHello()`, `doSendHello()`, `handleMessage()`, `handleResponse()`, `handleResult()`, `handleError()`, `handleNotification()`, `handleHelloResult()`, `handleDeviceAddResult()`, `handleDeviceAddPending()`, `handleListUpdate()`, `sendAccountInit()`, `completeRegistration()`, `confirmReplyCurrent()`, `addRequestReplyCurrent()`, `endDeviceAddOnClose()`, `pairingCodeKnown()`, `tryCompleteDeviceAdd()`, `revealIfChallenged()`, `handleChallenged()`, `handleRevealed()`, `handleAccountDelivered()`, `handleSignature()`, `sendAccount()`, `requireVersion2()`, `fillRandom()`, `discardResult()`, `endDeviceAdd()`, `clearPairingSecrets()`, `finishApproval()`, `refusePending()`, `signAndSendApproval()`, `userPrivateKey()`, `publishList()`, `adoptList()`, `resolvePendingList()`, `dropPendingList()`, `failPendingList()`, `findContactPeer()`, `isContactApplication()`, `PendingList` |
| `include/ithaca/ap/control/control_server.h` | ControlServer: stavovy automat jednoho ridiciho spojeni na strane relay - stavy, povolene zpravy, validace, typovane prikazy pro uloziste a politiku relay. | core, crypto, log, ap_events, ap_secure | any | `LookupDevice`, `StoreDeviceList`, `SessionReady`, `StartRegistration`, `VerifyRegistrationCode`, `CreateAccount`, `CancelRegistration`, `StartDeviceAdd`, `VerifyDeviceAddCode`, `ApproveDeviceAdd`, `RejectDeviceAdd`, `OpenSession`, `CloseTransport`, `InviteCreateCmd`, `InviteCancelCmd`, `InviteFetchCmd`, `InviteAcceptCmd`, `InviteDoneCmd`, `InviteRejectCmd`, `InviteStatusCmd`, `ContactRemoveCmd`, `GroupEdgesSyncCmd`, `DeviceAddChallengeCmd`, `DeviceAddRevealCmd`, `DeviceAddAccountCmd`, `DeviceAddSignedCmd`, `PushRegisterCmd`, `PushUnregisterCmd`, `MailboxPutCmd`, `MailboxFetchCmd`, `MailboxAckCmd`, `ServerCommand`, `commandName()`, `CommandStatus`, `commandStatusName()`, `commandStatusFromName()`, `ServerAccount`, `RealmPolicy`, `CommandResult`, `ControlServer`, `Config`, `create()`, `receive()`, `takeOutput()`, `tick()`, `nextWakeMs()`, `transportClosed()`, `takeCommands()`, `complete()`, `notify()`, `offerNotification()`, `close()`, `takeWireMessages()`, `isAuthenticated()`, `deviceId()`, `deviceSigningKey()`, `HelloWork`, `Active`, `OperationState`, `KnownPairing`, `HeldList`, `collectOutput()`, `sendPlain()`, `issue()`, `replyResult()`, `replyError()`, `finishConnection()`, `writeEvent()`, `handleMessage()`, `drainQueue()`, `startRequest()`, `startHello()`, `startApprove()`, `startReject()`, `startVersion2()`, `startVersion4()`, `completeVersion4()`, `completeVersion2()`, `decisionPairing()`, `completeLookup()`, `continueHello()`, `completeCommand()`, `parseHeld()`, `notificationFits()` |
| `include/ithaca/ap/control/device_session.h` | DeviceSession: relace mezi dvema zarizenimi nad datovou nohou (token nohy, ap obal, proud sifrovanych dat, radne zavreni) bez I/O. | core, crypto, log, ap_secure, ap_identity | any | `sessionRoleName()`, `SessionOpened`, `SessionFailed`, `SessionClosed`, `SessionDeviceListChanged`, `sessionEventName()`, `DeviceSession`, `Config`, `State`, `create()`, `receive()`, `takeOutput()`, `tick()`, `nextWakeMs()`, `transportClosed()`, `send()`, `takeReceived()`, `close()`, `takeEvents()`, `deviceId()`, `peerDeviceId()`, `emit()`, `collect()`, `afterChannel()`, `finishOpen()` |
| `include/ithaca/ap/control/messages.h` | Typovane ridici zpravy protokolu ap (pozadavky, vysledky, chyby, oznameni) a jejich prisny kodek nad deterministickym CBOR. | core, crypto, ap_codec, ap_secure, ap_identity | any | `MessageType`, `isVersion2Type()`, `isVersion3Type()`, `isVersion4Type()`, `messageTypeName()`, `isRequestType()`, `messageTypeFromName()`, `ProtocolError`, `protocolErrorName()`, `protocolErrorFromName()`, `ErrorInfo`, `byeReasonName()`, `deviceRoleName()`, `deviceStateName()`, `pendingKindName()`, `pendingStateName()`, `deviceAddOutcomeName()`, `inviteOutcomeName()`, `inviteOutcomeFromName()`, `pushPlatformName()`, `pushPlatformFromName()`, `DeviceInfo`, `Pending`, `Hello`, `Register`, `RegisterConfirm`, `AccountInit`, `RegisterCancel`, `DeviceAddRequest`, `DeviceAddConfirm`, `DeviceAddApprove`, `DeviceAddReject`, `Connect`, `Ping`, `InviteCreate`, `InviteCancel`, `InviteFetch`, `InviteAccept`, `InviteDone`, `InviteReject`, `InviteStatus`, `ContactRemove`, `GroupEdgesSync`, `DeviceAddChallenge`, `DeviceAddReveal`, `DeviceAddAccount`, `DeviceAddSigned`, `PushRegister`, `PushUnregister`, `MailboxPut`, `MailboxFetch`, `MailboxAck`, `Request`, `requestType()`, `EmptyResult`, `HelloResult`, `RegisterResult`, `RegisterConfirmResult`, `DeviceAddRequestResult`, `DeviceAddConfirmResult`, `ConnectResult`, `InviteCreateResult`, `InviteFetchResult`, `InviteAcceptResult`, `InviteStatusResult`, `GroupEdgesSyncResult`, `MailboxPutResult`, `MailboxItem`, `MailboxFetchResult`, `RegisterEmailConfirmed`, `RegisterExpired`, `DeviceAddPending`, `DeviceAddResult`, `DeviceAddResolved`, `IncomingSession`, `DeviceListUpdate`, `RecentAddress`, `DeviceStatus`, `DevicesStatus`, `Bye`, `InviteRequest`, `InviteResult`, `InviteCancelled`, `DeviceAddChallenged`, `DeviceAddRevealed`, `DeviceAddClaimed`, `DeviceAddAccountDelivered`, `DeviceAddSignature`, `MailboxAvailable`, `ContactAccountReset`, `notificationType()`, `encodeRequest()`, `encodeResult()`, `encodeError()`, `encodeNotification()`, `DecodeFailure`, `Response`, `DecodedMessage`, `decodeMessage()`, `decodeResult()`, `validDeviceInfo()`, `lowercaseEmail()` |
| `src/ap/control/common.cpp` | Jmena duvodu konce ridiciho spojeni podle katalogu logu. | – | any | `closeReasonName()` |
| `src/ap/control/control_client.cpp` | Implementace ControlClient: hello a pending, parovani odpovedi, registrace, pridani zarizeni z obou stran, spojeni, keepalive. | ap_secure, ap_codec | any | `handleFromBytes()`, `userKeyField()`, `addAccountAssociatedData()`, `data()`, `AddAccountPayload`, `encodeAddAccountPayload()`, `codec::encodeCbor()`, `decodeAddAccountPayload()`, `clientEventName()`, `ControlClient::create()`, `client()`, `ControlClient::handshakeFailure()`, `ControlClient::log()`, `ControlClient::collectOutput()`, `ControlClient::sendPlain()`, `ControlClient::sendRequest()`, `ControlClient::sendErrorReply()`, `ControlClient::rejectMessage()`, `ControlClient::finish()`, `ControlClient::requireVersion2()`, `okStatus()`, `ControlClient::fillRandom()`, `ControlClient::requireReady()`, `ControlClient::makeHello()`, `ControlClient::doSendHello()`, `ControlClient::sendHello()`, `doSendHello()`, `ControlClient::setOwnDeviceName()`, `ControlClient::publishList()`, `ControlClient::resolvePendingList()`, `ControlClient::dropPendingList()`, `ControlClient::failPendingList()`, `ControlClient::revokeDevice()`, `ControlClient::renameDevice()`, `ControlClient::receive()`, `ControlClient::tick()`, `ControlClient::nextWakeMs()`, `ControlClient::transportClosed()`, `ControlClient::close()`, `ControlClient::handleMessage()`, `ControlClient::handleResponse()`, `ControlClient::handleResult()`, `ControlClient::handleError()`, `ControlClient::handleHelloResult()`, `ControlClient::handleNotification()`, `ControlClient::adoptList()`, `ControlClient::handleListUpdate()`, `ControlClient::acceptPeerDeviceList()`, `ControlClient::sessionConfig()`, `ControlClient::openSession()`, `DeviceSession::create()`, `ControlClient::startRegistration()`, `ControlClient::confirmRegistration()`, `ControlClient::cancelRegistration()`, `ControlClient::sendAccountInit()`, `ControlClient::completeRegistration()`, `ControlClient::startDeviceAdd()`, `ControlClient::confirmDeviceAdd()`, `ControlClient::addRequestReplyCurrent()`, `ControlClient::endDeviceAddOnClose()`, `ControlClient::confirmReplyCurrent()`, `ControlClient::pairingCodeKnown()`, `ControlClient::revealIfChallenged()`, `ControlClient::handleChallenged()`, `ControlClient::handleRevealed()`, `ControlClient::confirmPairingCode()`, `ControlClient::discardDeviceAdd()`, `discardDeviceAdd()`, `ControlClient::clearPairingSecrets()`, `ControlClient::endDeviceAdd()`, `ControlClient::discardResult()`, `ControlClient::handleDeviceAddResult()`, `ControlClient::tryCompleteDeviceAdd()`, `samePairingKeys()`, `ControlClient::finishApproval()`, `ControlClient::handleDeviceAddPending()`, `ControlClient::userPrivateKey()`, `secure::unwrapUserKey()`, `ControlClient::signAndSendApproval()`, `ControlClient::approveDeviceAdd()`, `ControlClient::sendAccount()`, `ControlClient::handleSignature()`, `ControlClient::handleAccountDelivered()`, `ControlClient::claimDeviceAdd()`, `ControlClient::verifyPairingQr()`, `ControlClient::confirmPairingSas()`, `ControlClient::registerPush()`, `ControlClient::unregisterPush()`, `ControlClient::putMailbox()`, `ControlClient::fetchMailbox()`, `ControlClient::ackMailbox()`, `ControlClient::rejectDeviceAdd()`, `ControlClient::findContactPeer()`, `ControlClient::isContactApplication()`, `ControlClient::connect()`, `ControlClient::createInvite()`, `ControlClient::cancelInvite()`, `ControlClient::fetchInvite()`, `ControlClient::acceptInvite()`, `ControlClient::completeInvite()`, `ControlClient::rejectInvite()`, `ControlClient::queryInviteStatus()`, `ControlClient::removeContact()`, `id()` |
| `src/ap/control/control_server.cpp` | Implementace ControlServer: stavy spojeni, povolene zpravy, kontroly, prikazy pro relay a jejich vysledky, audit, keepalive a meze. | ap_secure | any | `errorOf()`, `statusIn()`, `std::find()`, `retryOf()`, `validAuditLimit()`, `commandName()`, `commandStatusName()`, `commandStatusFromName()`, `ControlServer::create()`, `server()`, `ControlServer::collectOutput()`, `ControlServer::sendPlain()`, `ControlServer::issue()`, `ControlServer::replyResult()`, `ControlServer::replyError()`, `ControlServer::writeEvent()`, `ControlServer::parseHeld()`, `ControlServer::finishConnection()`, `ControlServer::receive()`, `ControlServer::tick()`, `ControlServer::nextWakeMs()`, `ControlServer::transportClosed()`, `ControlServer::close()`, `ControlServer::notify()`, `notify()`, `ControlServer::offerNotification()`, `offerNotification()`, `ControlServer::handleMessage()`, `ControlServer::drainQueue()`, `ControlServer::startRequest()`, `ControlServer::startHello()`, `ControlServer::startApprove()`, `ControlServer::startReject()`, `ControlServer::complete()`, `okStatus()`, `ControlServer::completeLookup()`, `ControlServer::continueHello()`, `ControlServer::completeCommand()`, `badCall()`, `ControlServer::startVersion2()`, `ControlServer::completeVersion2()`, `ControlServer::startVersion4()`, `ControlServer::completeVersion4()`, `ControlServer::notificationFits()` |
| `src/ap/control/device_session.cpp` | Implementace DeviceSession: token nohy, ap obal nad DeviceChannel, udalosti relace, radne zavreni a log e2e_closed. | crypto, ap_events | any | `ContactPeerPort`, `isMember()`, `sessionEventName()`, `DeviceSession::create()`, `session()`, `DeviceSession::collect()`, `DeviceSession::finishOpen()`, `DeviceSession::afterChannel()`, `DeviceSession::receive()`, `DeviceSession::takeOutput()`, `part()`, `DeviceSession::tick()`, `DeviceSession::nextWakeMs()`, `DeviceSession::transportClosed()`, `DeviceSession::send()`, `DeviceSession::close()` |
| `src/ap/control/helpers.h` | Vnitrni: pomocne funkce spolecne klientu i serveru ridiciho spojeni (duvod konce z `bye`, hledani zarizeni v seznamu, prazdne ID do logu). | ap_events, ap_identity | any | `byeCloseReason()`, `findDevice()` |
| `src/ap/control/messages.cpp` | Implementace kodeku ridicich zprav: prevod typovanych zprav na deterministicke CBOR a prisne dekodovani podle schematu. | ap_codec, ap_secure | any | `TypeName`, `enumFromName()`, `allDigits()`, `validSizedText()`, `copyBytes()`, `Fields`, `take()`, `text()`, `enumeration()`, `bytes()`, `number()`, `boolean()`, `deviceClass()`, `signedList()`, `wrappedUserKey()`, `inviteBox()`, `optionalUserId()`, `optionalResultBox()`, `sealedAccount()`, `mailboxBox()`, `optionalBytes()`, `itemIds()`, `protocolVersions()`, `CborValue::bytes()`, `signedListValue()`, `deviceInfoValue()`, `readDeviceInfo()`, `fields()`, `pendingValue()`, `readPending()`, `requestValue()`, `Visitor`, `readRequestBody()`, `mailboxItemValue()`, `readMailboxItems()`, `resultValue()`, `readResult()`, `requestTypeOfResult()`, `errorHasRetry()`, `readError()`, `notificationValue()`, `readDevicesStatus()`, `readNotification()`, `outsideSchema()`, `makeError()`, `finish()`, `messageTypeName()`, `isRequestType()`, `std::find()`, `isVersion2Type()`, `isVersion3Type()`, `isVersion4Type()`, `messageTypeFromName()`, `protocolErrorName()`, `protocolErrorFromName()`, `deviceStateName()`, `pendingKindName()`, `pendingStateName()`, `deviceAddOutcomeName()`, `inviteOutcomeName()`, `inviteOutcomeFromName()`, `pushPlatformName()`, `pushPlatformFromName()`, `validRealm()`, `validEmail()`, `validUserId()`, `std::all_of()`, `validDeviceName()`, `validApplication()`, `validVersionText()`, `validClientAddress()`, `validLegNode()`, `validGroupId()`, `validPushToken()`, `validDeviceInfo()`, `lowercaseEmail()`, `out()`, `encodeRequest()`, `encodeResult()`, `encodeError()`, `encodeNotification()`, `decodeMessage()`, `decodeResult()` |
