# Mapa kódu – ithaca-lib: `ap_device`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_device_h["<b>device.h</b><br/>ConnectionChanged<br/>Connected<br/>RegistrationStarted<br/>RegistrationEmailConfirmed<br/>RegistrationCompleted<br/>RegistrationEnded<br/>DeviceAddStarted<br/>PairingCodeReady<br/>… +68"]:::c11
        n_include_ithaca_ap_device_device_h["<b>device.h</b><br/>ConnectionChanged<br/>Connected<br/>RegistrationStarted<br/>RegistrationEmailConfirmed<br/>RegistrationCompleted<br/>RegistrationEnded<br/>DeviceAddStarted<br/>PairingCodeReady<br/>… +68"]:::c11
        n_include_ithaca_ap_device_device_h["<b>device.h</b><br/>ConnectionChanged<br/>Connected<br/>RegistrationStarted<br/>RegistrationEmailConfirmed<br/>RegistrationCompleted<br/>RegistrationEnded<br/>DeviceAddStarted<br/>PairingCodeReady<br/>… +68"]:::c11
        n_include_ithaca_ap_device_punch_h["<b>punch.h</b><br/>PunchReport<br/>punchDevice()"]:::c11
        n_include_ithaca_ap_device_route_share_h["<b>route_share.h</b><br/>RouteReport<br/>DirectRoute<br/>encodeRouteReport()<br/>decodeRouteReport()<br/>RouteShare<br/>Options<br/>Known<br/>start()"]:::c11
        n_include_ithaca_ap_device_session_h["<b>session.h</b><br/>SessionInfo<br/>Session<br/>Received<br/>waitOpen()<br/>send()<br/>receive()<br/>wake()<br/>state()<br/>… +6"]:::c11
        n_src_ap_device_candidates_h["<b>candidates.h</b><br/>Candidates<br/>gatherCandidates()<br/>encodeCandidates()<br/>decodeCandidates()"]:::c11
        n_src_ap_device_device_cpp["<b>device.cpp</b><br/>Overloaded<br/>deadlineAfter()<br/>remainingMs()<br/>safetyCodeOf()<br/>listOf()<br/>severityOf()<br/>okStatus()<br/>optionalPrimaryAddress()<br/>… +103"]:::c11
        n_src_ap_device_device_cpp["<b>device.cpp</b><br/>Overloaded<br/>deadlineAfter()<br/>remainingMs()<br/>safetyCodeOf()<br/>listOf()<br/>severityOf()<br/>okStatus()<br/>optionalPrimaryAddress()<br/>… +103"]:::c11
        n_src_ap_device_device_cpp["<b>device.cpp</b><br/>Overloaded<br/>deadlineAfter()<br/>remainingMs()<br/>safetyCodeOf()<br/>listOf()<br/>severityOf()<br/>okStatus()<br/>optionalPrimaryAddress()<br/>… +103"]:::c11
        n_src_ap_device_direct_cpp["<b>direct.cpp</b><br/>Message<br/>encode()<br/>codec::encodeCbor()<br/>decode()<br/>sendMessage()<br/>Reader<br/>step()<br/>waitOpen()<br/>… +15"]:::c11
        n_src_ap_device_direct_h["<b>direct.h</b><br/>SessionPath<br/>set()<br/>decide()<br/>get()<br/>reason()<br/>detail()<br/>DirectFailure<br/>DirectPaths<br/>… +8"]:::c11
        n_src_ap_device_frame_h["<b>frame.h</b><br/>sendFrame()<br/>makeError()"]:::c11
        n_src_ap_device_punch_cpp["<b>punch.cpp</b><br/>Offer<br/>encode()<br/>codec::encodeCbor()<br/>decode()<br/>gather()<br/>punchDevice()<br/>answerPunch()"]:::c11
        n_src_ap_device_route_share_cpp["<b>route_share.cpp</b><br/>unixNow()<br/>endpointHost()<br/>readReport()<br/>decodeRouteReport()<br/>encodeRouteReport()<br/>codec::encodeCbor()<br/>RouteShare<br/>Worker<br/>… +17"]:::c11
    end
    subgraph n_sg_ap_c["ap_c"]
        n_include_ithaca_ap_ap_c_extension_h["ap_c_extension.h"]:::c3
        n_src_ap_c_api_ap_c_device_cpp["ap_c_device.cpp"]:::c3
        n_src_ap_c_api_device_handles_h["device_handles.h"]:::c3
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_cbor_h["cbor.h"]:::c5
    end
    subgraph n_sg_ap_connection["ap_connection"]
        n_include_ithaca_ap_connection_compat_h["compat.h"]:::c7
        n_include_ithaca_ap_connection_control_connection_h["control_connection.h"]:::c7
        n_include_ithaca_ap_connection_dns_pin_h["dns_pin.h"]:::c7
        n_include_ithaca_ap_connection_session_connection_h["session_connection.h"]:::c7
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_control_client_h["control_client.h"]:::c9
        n_include_ithaca_ap_control_messages_h["messages.h"]:::c9
    end
    subgraph n_sg_ap_device_tests["ap_device-tests"]
        n_tests_ap_device_test_device_cpp["test_device.cpp"]:::c12
        n_tests_ap_device_test_route_share_cpp["test_route_share.cpp"]:::c12
        n_tests_ap_device_test_session_cpp["test_session.cpp"]:::c12
        n_tests_ap_network_test_device_dns_pin_cpp["test_device_dns_pin.cpp"]:::c12
        n_tests_ap_network_test_device_network_cpp["test_device_network.cpp"]:::c12
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_device_list_h["device_list.h"]:::c15
    end
    subgraph n_sg_ap_profile["ap_profile"]
        n_include_ithaca_ap_profile_profile_h["profile.h"]:::c19
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
        n_include_ithaca_ap_secure_seal_h["seal.h"]:::c21
        n_include_ithaca_ap_secure_signatures_h["signatures.h"]:::c21
        n_include_ithaca_ap_secure_types_h["types.h"]:::c21
    end
    subgraph n_sg_ap_testkit["ap_testkit"]
        n_include_ithaca_testkit_session_pair_h["session_pair.h"]:::c23
    end
    subgraph n_sg_ap_transport["ap_transport"]
        n_include_ithaca_ap_transport_link_h["link.h"]:::c24
        n_include_ithaca_ap_transport_link_runner_h["link_runner.h"]:::c24
        n_include_ithaca_ap_transport_relay_address_h["relay_address.h"]:::c24
        n_include_ithaca_ap_transport_transport_options_h["transport_options.h"]:::c24
        n_include_ithaca_ap_transport_udp_link_h["udp_link.h"]:::c24
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_random_h["random.h"]:::c52
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c52
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_app_log_h["app_log.h"]:::c70
        n_include_ithaca_log_log_h["log.h"]:::c70
    end
    subgraph n_sg_net["net"]
        n_include_ithaca_net_punch_h["punch.h"]:::c76
        n_include_ithaca_net_route_h["route.h"]:::c76
        n_include_ithaca_net_system_proxy_h["system_proxy.h"]:::c76
    end
    n_include_ithaca_ap_ap_c_extension_h --> n_include_ithaca_ap_device_device_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_connection_control_connection_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_connection_dns_pin_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_connection_session_connection_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_control_control_client_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_device_session_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_profile_profile_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_transport_link_runner_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_transport_transport_options_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_device_punch_h --> n_include_ithaca_ap_device_device_h
    n_include_ithaca_ap_device_punch_h --> n_include_ithaca_net_punch_h
    n_include_ithaca_ap_device_route_share_h --> n_include_ithaca_ap_device_device_h
    n_include_ithaca_ap_device_route_share_h --> n_include_ithaca_net_route_h
    n_include_ithaca_ap_device_session_h --> n_include_ithaca_ap_connection_session_connection_h
    n_include_ithaca_ap_device_session_h --> n_include_ithaca_ap_control_messages_h
    n_include_ithaca_ap_device_session_h --> n_include_ithaca_core_result_h
    n_include_ithaca_testkit_session_pair_h --> n_include_ithaca_ap_device_session_h
    n_src_ap_c_api_ap_c_device_cpp --> n_include_ithaca_ap_device_device_h
    n_src_ap_c_api_device_handles_h --> n_include_ithaca_ap_device_device_h
    n_src_ap_device_candidates_h --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_device_candidates_h --> n_include_ithaca_ap_transport_relay_address_h
    n_src_ap_device_candidates_h --> n_include_ithaca_core_result_h
    n_src_ap_device_candidates_h --> n_include_ithaca_net_punch_h
    n_src_ap_device_candidates_h --> n_include_ithaca_net_system_proxy_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_connection_compat_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_device_device_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_device_punch_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_device_route_share_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_secure_seal_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_transport_link_runner_h
    n_src_ap_device_device_cpp --> n_include_ithaca_log_app_log_h
    n_src_ap_device_device_cpp --> n_include_ithaca_net_system_proxy_h
    n_src_ap_device_device_cpp --> n_src_ap_device_direct_h
    n_src_ap_device_direct_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_device_direct_cpp --> n_include_ithaca_core_result_h
    n_src_ap_device_direct_cpp --> n_include_ithaca_crypto_random_h
    n_src_ap_device_direct_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_device_direct_cpp --> n_src_ap_device_candidates_h
    n_src_ap_device_direct_cpp --> n_src_ap_device_direct_h
    n_src_ap_device_direct_h --> n_include_ithaca_ap_connection_control_connection_h
    n_src_ap_device_direct_h --> n_include_ithaca_ap_transport_link_h
    n_src_ap_device_direct_h --> n_include_ithaca_ap_transport_udp_link_h
    n_src_ap_device_direct_h --> n_include_ithaca_core_result_h
    n_src_ap_device_frame_h --> n_include_ithaca_ap_device_device_h
    n_src_ap_device_frame_h --> n_include_ithaca_core_result_h
    n_src_ap_device_punch_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_device_punch_cpp --> n_include_ithaca_ap_device_punch_h
    n_src_ap_device_punch_cpp --> n_include_ithaca_ap_transport_relay_address_h
    n_src_ap_device_punch_cpp --> n_include_ithaca_core_result_h
    n_src_ap_device_punch_cpp --> n_include_ithaca_crypto_random_h
    n_src_ap_device_punch_cpp --> n_include_ithaca_net_punch_h
    n_src_ap_device_punch_cpp --> n_src_ap_device_candidates_h
    n_src_ap_device_punch_cpp --> n_src_ap_device_frame_h
    n_src_ap_device_route_share_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_device_route_share_cpp --> n_include_ithaca_ap_device_route_share_h
    n_src_ap_device_route_share_cpp --> n_include_ithaca_ap_transport_relay_address_h
    n_src_ap_device_route_share_cpp --> n_include_ithaca_core_result_h
    n_src_ap_device_route_share_cpp --> n_include_ithaca_net_route_h
    n_src_ap_device_route_share_cpp --> n_src_ap_device_frame_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_device_device_h
    n_tests_ap_device_test_route_share_cpp --> n_include_ithaca_ap_device_route_share_h
    n_tests_ap_device_test_session_cpp --> n_include_ithaca_ap_device_session_h
    n_tests_ap_network_test_device_dns_pin_cpp --> n_include_ithaca_ap_device_device_h
    n_tests_ap_network_test_device_network_cpp --> n_include_ithaca_ap_device_device_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/ap/device/device.h` | Fasada L6: Device - jedno zarizeni nad profilem na disku, ridicim spojenim a relacemi; registrace, pridani zarizeni, seznam zarizeni, spojeni a prichozi relace, udalosti frontou, vse se samo uklada do profilu. | core, log, crypto, ap_secure, ap_control, ap_transport, ap_connection, ap_profile | any | `ConnectionChanged`, `Connected`, `RegistrationStarted`, `RegistrationEmailConfirmed`, `RegistrationCompleted`, `RegistrationEnded`, `DeviceAddStarted`, `PairingCodeReady`, `DeviceAddCompleted`, `DeviceAddEnded`, `DeviceAddRequested`, `DeviceAddResolved`, `DevicesChanged`, `IncomingSession`, `OperationFailed`, `StorageFailed`, `eventName()`, `ConnectFailure`, `connectFailureName()`, `PendingOperation`, `pendingOperationName()`, `GatewayState`, `gatewayStateName()`, `DeviceStatus`, `DeviceRecord`, `PeerTraffic`, `DirectPathInfo`, `Device`, `Options`, `open()`, `setProxyPassword()`, `setContactPeers()`, `contactPeers()`, `setSecondaryRelay()`, `secondaryRelay()`, `setPrimaryServiceKeyPin()`, `primaryServiceKeyPin()`, `setInvisible()`, `invisible()`, `setRevocationCallback()`, `deleteHardwareKeys()`, `status()`, `logger()`, `setSetting()`, `connect()`, `waitConnected()`, `disconnect()`, `reconnectNow()`, `waitEvents()`, `pendingRequests()`, `claimDeviceAdd()`, `verifyPairingQr()`, `openFromDevice()`, `devices()`, `rename()`, `revoke()`, `resetAccount()`, `forgetServiceKey()`, `createInvite()`, `cancelInvite()`, `fetchInvite()`, `acceptInvite()`, `completeInvite()`, `rejectInvite()`, `queryInviteStatus()`, `removeContact()`, `connectTo()`, `acceptIncoming()`, `rejectIncoming()`, `pendingIncoming()`, `sessions()`, `traffic()`, `directPath()`, `directPaths()`, `disconnectInternal()`, `Device()` |
| `include/ithaca/ap/device/device.h` | Fasada L6: Device - jedno zarizeni nad profilem na disku, ridicim spojenim a relacemi; registrace, pridani zarizeni, seznam zarizeni, spojeni a prichozi relace, udalosti frontou, vse se samo uklada do profilu. | core, log, crypto, ap_secure, ap_control, ap_transport, ap_connection, ap_profile | any | `ConnectionChanged`, `Connected`, `RegistrationStarted`, `RegistrationEmailConfirmed`, `RegistrationCompleted`, `RegistrationEnded`, `DeviceAddStarted`, `PairingCodeReady`, `DeviceAddCompleted`, `DeviceAddEnded`, `DeviceAddRequested`, `DeviceAddResolved`, `DevicesChanged`, `IncomingSession`, `OperationFailed`, `StorageFailed`, `eventName()`, `ConnectFailure`, `connectFailureName()`, `PendingOperation`, `pendingOperationName()`, `GatewayState`, `gatewayStateName()`, `DeviceStatus`, `DeviceRecord`, `PeerTraffic`, `DirectPathInfo`, `Device`, `Options`, `open()`, `setProxyPassword()`, `setContactPeers()`, `contactPeers()`, `setSecondaryRelay()`, `secondaryRelay()`, `setPrimaryServiceKeyPin()`, `primaryServiceKeyPin()`, `setInvisible()`, `invisible()`, `setRevocationCallback()`, `deleteHardwareKeys()`, `status()`, `logger()`, `setSetting()`, `connect()`, `waitConnected()`, `disconnect()`, `reconnectNow()`, `waitEvents()`, `pendingRequests()`, `claimDeviceAdd()`, `verifyPairingQr()`, `openFromDevice()`, `devices()`, `rename()`, `revoke()`, `resetAccount()`, `forgetServiceKey()`, `createInvite()`, `cancelInvite()`, `fetchInvite()`, `acceptInvite()`, `completeInvite()`, `rejectInvite()`, `queryInviteStatus()`, `removeContact()`, `connectTo()`, `acceptIncoming()`, `rejectIncoming()`, `pendingIncoming()`, `sessions()`, `traffic()`, `directPath()`, `directPaths()`, `disconnectInternal()`, `Device()` |
| `include/ithaca/ap/device/device.h` | Fasada L6: Device - jedno zarizeni nad profilem na disku, ridicim spojenim a relacemi; registrace, pridani zarizeni, seznam zarizeni, spojeni a prichozi relace, udalosti frontou, vse se samo uklada do profilu. | core, log, crypto, ap_secure, ap_control, ap_transport, ap_connection, ap_profile | any | `ConnectionChanged`, `Connected`, `RegistrationStarted`, `RegistrationEmailConfirmed`, `RegistrationCompleted`, `RegistrationEnded`, `DeviceAddStarted`, `PairingCodeReady`, `DeviceAddCompleted`, `DeviceAddEnded`, `DeviceAddRequested`, `DeviceAddResolved`, `DevicesChanged`, `IncomingSession`, `OperationFailed`, `StorageFailed`, `eventName()`, `ConnectFailure`, `connectFailureName()`, `PendingOperation`, `pendingOperationName()`, `GatewayState`, `gatewayStateName()`, `DeviceStatus`, `DeviceRecord`, `PeerTraffic`, `DirectPathInfo`, `Device`, `Options`, `open()`, `setProxyPassword()`, `setContactPeers()`, `contactPeers()`, `setSecondaryRelay()`, `secondaryRelay()`, `setPrimaryServiceKeyPin()`, `primaryServiceKeyPin()`, `setInvisible()`, `invisible()`, `setRevocationCallback()`, `deleteHardwareKeys()`, `status()`, `logger()`, `setSetting()`, `connect()`, `waitConnected()`, `disconnect()`, `reconnectNow()`, `waitEvents()`, `pendingRequests()`, `claimDeviceAdd()`, `verifyPairingQr()`, `openFromDevice()`, `devices()`, `rename()`, `revoke()`, `resetAccount()`, `forgetServiceKey()`, `createInvite()`, `cancelInvite()`, `fetchInvite()`, `acceptInvite()`, `completeInvite()`, `rejectInvite()`, `queryInviteStatus()`, `removeContact()`, `connectTo()`, `acceptIncoming()`, `rejectIncoming()`, `pendingIncoming()`, `sessions()`, `traffic()`, `directPath()`, `directPaths()`, `disconnectInternal()`, `Device()` |
| `include/ithaca/ap/device/punch.h` | Zkouska prime cesty mezi dvema pocitaci uctu: vymena adres sifrovanou relaci a oslovovani UDP. | net | any | `PunchReport`, `punchDevice()` |
| `include/ithaca/ap/device/route_share.h` | Cesty zarizeni (k relay i prima cesta P2P): pravidelne mereni vlastni cesty, vymena s ostatnimi pocitaci uctu (aplikace `route`) a sjednoceny stav prime cesty. | net | any | `RouteReport`, `DirectRoute`, `encodeRouteReport()`, `decodeRouteReport()`, `RouteShare`, `Options`, `Known`, `start()` |
| `include/ithaca/ap/device/session.h` | Relace mezi dvema zarizenimi pro aplikace: Session (sifrovany proud bajtu, cekani s probuzenim z jineho vlakna) a SessionInfo; samostatna hlavicka pro kod, ktery relaci jen pouziva a Device nepotrebuje. | core, ap_control, ap_connection | any | `SessionInfo`, `Session`, `Received`, `waitOpen()`, `send()`, `receive()`, `wake()`, `state()`, `sendBacklogBytes()`, `path()`, `pathReason()`, `pathDetail()`, `close()`, `absorb()` |
| `src/ap/device/candidates.h` | Adresy pro primou cestu: sber (mistni a podle STUN vlastniho relay) a jejich kodek. | core, net, ap_codec, ap_transport | any | `Candidates`, `gatherCandidates()`, `encodeCandidates()`, `decodeCandidates()` |
| `src/ap/device/device.cpp` | Fasada L6: Device a Session - vlakno sluzby nad ridicim spojenim, ukladani uctu a seznamu do profilu, fronta udalosti, relace. | log, ap_secure, ap_identity, ap_transport, ap_connection, net | any | `Overloaded`, `deadlineAfter()`, `remainingMs()`, `safetyCodeOf()`, `listOf()`, `severityOf()`, `okStatus()`, `optionalPrimaryAddress()`, `eventName()`, `connectFailureName()`, `gatewayStateName()`, `pendingOperationName()`, `ConnectWaiter`, `IncomingEntry`, `DeviceCore`, `ProxyUse`, `RevocationWork`, `isOwnDevice()`, `findContactPeer()`, `isContactApplication()`, `push()`, `failConnects()`, `purgeIncoming()`, `nameOf()`, `serve()`, `handle()`, `handleClient()`, `storeListLocked()`, `collectAccountLostLocked()`, `peerDeviceList()`, `current()`, `DeviceCore::serve()`, `lock()`, `DeviceCore::handle()`, `DeviceCore::collectAccountLostLocked()`, `DeviceCore::storeListLocked()`, `DeviceCore::handleClient()`, `DeviceCore::peerDeviceList()`, `core_()`, `session()`, `Session::absorb()`, `Session::waitOpen()`, `makeError()`, `Session::receive()`, `Session::sendBacklogBytes()`, `Device::open()`, `Device::status()`, `Device::setProxyPassword()`, `Device::setContactPeers()`, `Device::contactPeers()`, `Device::setSecondaryRelay()`, `Device::secondaryRelay()`, `Device::setPrimaryServiceKeyPin()`, `Device::primaryServiceKeyPin()`, `Device::setInvisible()`, `Device::invisible()`, `Device::setRevocationCallback()`, `Device::deleteHardwareKeys()`, `Device::setSetting()`, `Device::connect()`, `Device::waitConnected()`, `Device::disconnectInternal()`, `Device::disconnect()`, `Device::reconnectNow()`, `Device::waitEvents()`, `operate()`, `Device::registerAccount()`, `Device::completeRegistration()`, `Device::cancelRegistration()`, `Device::requestDeviceAdd()`, `Device::confirmDeviceAdd()`, `Device::confirmPairingCode()`, `Device::discardDeviceAdd()`, `Device::pendingRequests()`, `Device::approveDeviceAdd()`, `Device::claimDeviceAdd()`, `Device::verifyPairingQr()`, `Device::registerPush()`, `Device::unregisterPush()`, `Device::putMailbox()`, `Device::fetchMailbox()`, `Device::ackMailbox()`, `Device::rejectDeviceAdd()`, `secure::sealToDevice()`, `Device::openFromDevice()`, `secure::openFromDevice()`, `Device::devices()`, `Device::rename()`, `Device::revoke()`, `Device::resetAccount()`, `Device::createInvite()`, `Device::cancelInvite()`, `Device::fetchInvite()`, `Device::acceptInvite()`, `Device::completeInvite()`, `Device::rejectInvite()`, `Device::queryInviteStatus()`, `Device::removeContact()`, `Device::syncGroupEdges()`, `Device::forgetServiceKey()`, `mayGoDirect()`, `decideWithoutDirect()`, `connectTo()`, `Device::acceptIncoming()`, `Device::rejectIncoming()`, `Device::pendingIncoming()`, `Device::traffic()`, `Device::sessions()`, `directPathLocked()`, `Device::directPath()`, `Device::directPaths()` |
| `src/ap/device/device.cpp` | Fasada L6: Device a Session - vlakno sluzby nad ridicim spojenim, ukladani uctu a seznamu do profilu, fronta udalosti, relace. | log, ap_secure, ap_identity, ap_transport, ap_connection, net | any | `Overloaded`, `deadlineAfter()`, `remainingMs()`, `safetyCodeOf()`, `listOf()`, `severityOf()`, `okStatus()`, `optionalPrimaryAddress()`, `eventName()`, `connectFailureName()`, `gatewayStateName()`, `pendingOperationName()`, `ConnectWaiter`, `IncomingEntry`, `DeviceCore`, `ProxyUse`, `RevocationWork`, `isOwnDevice()`, `findContactPeer()`, `isContactApplication()`, `push()`, `failConnects()`, `purgeIncoming()`, `nameOf()`, `serve()`, `handle()`, `handleClient()`, `storeListLocked()`, `collectAccountLostLocked()`, `peerDeviceList()`, `current()`, `DeviceCore::serve()`, `lock()`, `DeviceCore::handle()`, `DeviceCore::collectAccountLostLocked()`, `DeviceCore::storeListLocked()`, `DeviceCore::handleClient()`, `DeviceCore::peerDeviceList()`, `core_()`, `session()`, `Session::absorb()`, `Session::waitOpen()`, `makeError()`, `Session::receive()`, `Session::sendBacklogBytes()`, `Device::open()`, `Device::status()`, `Device::setProxyPassword()`, `Device::setContactPeers()`, `Device::contactPeers()`, `Device::setSecondaryRelay()`, `Device::secondaryRelay()`, `Device::setPrimaryServiceKeyPin()`, `Device::primaryServiceKeyPin()`, `Device::setInvisible()`, `Device::invisible()`, `Device::setRevocationCallback()`, `Device::deleteHardwareKeys()`, `Device::setSetting()`, `Device::connect()`, `Device::waitConnected()`, `Device::disconnectInternal()`, `Device::disconnect()`, `Device::reconnectNow()`, `Device::waitEvents()`, `operate()`, `Device::registerAccount()`, `Device::completeRegistration()`, `Device::cancelRegistration()`, `Device::requestDeviceAdd()`, `Device::confirmDeviceAdd()`, `Device::confirmPairingCode()`, `Device::discardDeviceAdd()`, `Device::pendingRequests()`, `Device::approveDeviceAdd()`, `Device::claimDeviceAdd()`, `Device::verifyPairingQr()`, `Device::registerPush()`, `Device::unregisterPush()`, `Device::putMailbox()`, `Device::fetchMailbox()`, `Device::ackMailbox()`, `Device::rejectDeviceAdd()`, `secure::sealToDevice()`, `Device::openFromDevice()`, `secure::openFromDevice()`, `Device::devices()`, `Device::rename()`, `Device::revoke()`, `Device::resetAccount()`, `Device::createInvite()`, `Device::cancelInvite()`, `Device::fetchInvite()`, `Device::acceptInvite()`, `Device::completeInvite()`, `Device::rejectInvite()`, `Device::queryInviteStatus()`, `Device::removeContact()`, `Device::syncGroupEdges()`, `Device::forgetServiceKey()`, `mayGoDirect()`, `decideWithoutDirect()`, `connectTo()`, `Device::acceptIncoming()`, `Device::rejectIncoming()`, `Device::pendingIncoming()`, `Device::traffic()`, `Device::sessions()`, `directPathLocked()`, `Device::directPath()`, `Device::directPaths()` |
| `src/ap/device/device.cpp` | Fasada L6: Device a Session - vlakno sluzby nad ridicim spojenim, ukladani uctu a seznamu do profilu, fronta udalosti, relace. | log, ap_secure, ap_identity, ap_transport, ap_connection, net | any | `Overloaded`, `deadlineAfter()`, `remainingMs()`, `safetyCodeOf()`, `listOf()`, `severityOf()`, `okStatus()`, `optionalPrimaryAddress()`, `eventName()`, `connectFailureName()`, `gatewayStateName()`, `pendingOperationName()`, `ConnectWaiter`, `IncomingEntry`, `DeviceCore`, `ProxyUse`, `RevocationWork`, `isOwnDevice()`, `findContactPeer()`, `isContactApplication()`, `push()`, `failConnects()`, `purgeIncoming()`, `nameOf()`, `serve()`, `handle()`, `handleClient()`, `storeListLocked()`, `collectAccountLostLocked()`, `peerDeviceList()`, `current()`, `DeviceCore::serve()`, `lock()`, `DeviceCore::handle()`, `DeviceCore::collectAccountLostLocked()`, `DeviceCore::storeListLocked()`, `DeviceCore::handleClient()`, `DeviceCore::peerDeviceList()`, `core_()`, `session()`, `Session::absorb()`, `Session::waitOpen()`, `makeError()`, `Session::receive()`, `Session::sendBacklogBytes()`, `Device::open()`, `Device::status()`, `Device::setProxyPassword()`, `Device::setContactPeers()`, `Device::contactPeers()`, `Device::setSecondaryRelay()`, `Device::secondaryRelay()`, `Device::setPrimaryServiceKeyPin()`, `Device::primaryServiceKeyPin()`, `Device::setInvisible()`, `Device::invisible()`, `Device::setRevocationCallback()`, `Device::deleteHardwareKeys()`, `Device::setSetting()`, `Device::connect()`, `Device::waitConnected()`, `Device::disconnectInternal()`, `Device::disconnect()`, `Device::reconnectNow()`, `Device::waitEvents()`, `operate()`, `Device::registerAccount()`, `Device::completeRegistration()`, `Device::cancelRegistration()`, `Device::requestDeviceAdd()`, `Device::confirmDeviceAdd()`, `Device::confirmPairingCode()`, `Device::discardDeviceAdd()`, `Device::pendingRequests()`, `Device::approveDeviceAdd()`, `Device::claimDeviceAdd()`, `Device::verifyPairingQr()`, `Device::registerPush()`, `Device::unregisterPush()`, `Device::putMailbox()`, `Device::fetchMailbox()`, `Device::ackMailbox()`, `Device::rejectDeviceAdd()`, `secure::sealToDevice()`, `Device::openFromDevice()`, `secure::openFromDevice()`, `Device::devices()`, `Device::rename()`, `Device::revoke()`, `Device::resetAccount()`, `Device::createInvite()`, `Device::cancelInvite()`, `Device::fetchInvite()`, `Device::acceptInvite()`, `Device::completeInvite()`, `Device::rejectInvite()`, `Device::queryInviteStatus()`, `Device::removeContact()`, `Device::syncGroupEdges()`, `Device::forgetServiceKey()`, `mayGoDirect()`, `decideWithoutDirect()`, `connectTo()`, `Device::acceptIncoming()`, `Device::rejectIncoming()`, `Device::pendingIncoming()`, `Device::traffic()`, `Device::sessions()`, `directPathLocked()`, `Device::directPath()`, `Device::directPaths()` |
| `src/ap/device/direct.cpp` | Implementace dojednani prime cesty: zpravy offer / answer, vlakno volaneho a linka, ktera vybere cestu. | core, crypto, ap_codec | any | `Message`, `encode()`, `codec::encodeCbor()`, `decode()`, `sendMessage()`, `Reader`, `step()`, `waitOpen()`, `read()`, `DirectPaths::stop()`, `lock()`, `DirectPaths::reject()`, `DirectPaths::claim()`, `std::move()`, `EitherLink`, `send()`, `poll()`, `close()`, `wake()`, `setReceiving()`, `pendingBytes()`, `choose()`, `directOpener()` |
| `src/ap/device/direct.h` | Dojednani prime cesty pro jednu relaci a volba mezi ni a nohou relay (docs/ap/direct.md). | core, ap_connection, ap_transport | any | `SessionPath`, `set()`, `decide()`, `get()`, `reason()`, `detail()`, `DirectFailure`, `DirectPaths`, `reject()`, `claim()`, `stop()`, `resume()`, `Prepared`, `Worker`, `Failed`, `directOpener()` |
| `src/ap/device/frame.h` | Jedna zprava v relaci mezi zarizenimi: delka (2 B, big-endian) a obsah. | core | any | `sendFrame()`, `makeError()` |
| `src/ap/device/punch.cpp` | Zkouska prime cesty: kodek zpravy `punch`, sber adres a obe strany vymeny. | core, net, crypto, ap_codec, ap_transport | any | `Offer`, `encode()`, `codec::encodeCbor()`, `decode()`, `gather()`, `punchDevice()`, `answerPunch()` |
| `src/ap/device/route_share.cpp` | Mereni a vymena cest: kodek zpravy `route`, vlakno casovace a obsluha prichozich relaci. | core, net, ap_codec, ap_transport | any | `unixNow()`, `endpointHost()`, `readReport()`, `decodeRouteReport()`, `encodeRouteReport()`, `codec::encodeCbor()`, `RouteShare`, `Worker`, `MeasuredDirect`, `changed()`, `current()`, `keep()`, `measure()`, `measureDirect()`, `exchange()`, `answer()`, `resolveNames()`, `run()`, `RouteShare::start()`, `RouteShare::stop()`, `RouteShare::serve()`, `session()`, `RouteShare::routes()`, `lock()`, `RouteShare::name()` |
