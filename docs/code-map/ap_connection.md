# Mapa kódu – ithaca-lib: `ap_connection`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_connection["ap_connection"]
        n_include_ithaca_ap_connection_compat_h["<b>compat.h</b><br/>Compat"]:::c7
        n_include_ithaca_ap_connection_control_connection_h["<b>control_connection.h</b><br/>controlConnectionEventName()<br/>ControlConnection<br/>Config<br/>State<br/>open()<br/>waitEvents()<br/>state()<br/>startRegistration()<br/>… +58"]:::c7
        n_include_ithaca_ap_connection_dns_pin_h["<b>dns_pin.h</b><br/>DnsTxtPinRecord<br/>parseDnsTxtPinRecord()<br/>isPublicDnsHostname()<br/>DnsPinStatus<br/>dnsPinStatusName()<br/>DnsPinLookup<br/>parseDohPinResponse()"]:::c7
        n_include_ithaca_ap_connection_link_events_h["<b>link_events.h</b><br/>LinkConnecting<br/>LinkOpened<br/>LinkConnectFailed<br/>LinkDisconnected<br/>RetryScheduled"]:::c7
        n_include_ithaca_ap_connection_session_connection_h["<b>session_connection.h</b><br/>sessionConnectionEventName()<br/>SessionConnection<br/>Config<br/>State<br/>Batch<br/>open()<br/>wait()<br/>wake()<br/>… +21"]:::c7
        n_src_ap_connection_compat_cpp["<b>compat.cpp</b><br/>validVersion()<br/>decodeBase64()"]:::c7
        n_src_ap_connection_control_connection_cpp["<b>control_connection.cpp</b><br/>reasonOf()<br/>Overloaded<br/>controlConnectionEventName()<br/>ControlConnection::open()<br/>connection()<br/>ControlConnection::close()<br/>ControlConnection::reconnectNow()<br/>ControlConnection::waitEvents()<br/>… +59"]:::c7
        n_src_ap_connection_dns_pin_cpp["<b>dns_pin.cpp</b><br/>isAsciiSpace()<br/>isAsciiDigit()<br/>isAsciiHex()<br/>toAsciiLowerChar()<br/>toAsciiLower()<br/>trimAscii()<br/>equalsIgnoreCase()<br/>looksLikeAp1Prefix()<br/>… +12"]:::c7
        n_src_ap_connection_dns_pin_internal_h["<b>dns_pin_internal.h</b><br/>DohEndpoint"]:::c7
        n_src_ap_connection_session_connection_cpp["<b>session_connection.cpp</b><br/>reasonOf()<br/>Overloaded<br/>sessionConnectionEventName()<br/>SessionConnection::open()<br/>connection()<br/>SessionConnection::close()<br/>SessionConnection::wait()<br/>SessionConnection::wake()<br/>… +19"]:::c7
    end
    subgraph n_sg_ap_c["ap_c"]
        n_src_ap_c_api_ap_c_connection_cpp["ap_c_connection.cpp"]:::c3
        n_src_ap_c_api_ap_c_device_cpp["ap_c_device.cpp"]:::c3
        n_src_ap_c_api_ap_c_platform_cpp["ap_c_platform.cpp"]:::c3
        n_src_ap_c_api_c_api_support_h["c_api_support.h"]:::c3
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_text_h["text.h"]:::c5
    end
    subgraph n_sg_ap_connection_tests["ap_connection-tests"]
        n_tests_ap_connection_test_dns_pin_cpp["test_dns_pin.cpp"]:::c8
        n_tests_ap_connection_test_own_name_cpp["test_own_name.cpp"]:::c8
        n_tests_ap_connection_test_state_order_cpp["test_state_order.cpp"]:::c8
        n_tests_ap_network_test_connections_cpp["test_connections.cpp"]:::c8
        n_tests_ap_network_test_dns_pin_doh_cpp["test_dns_pin_doh.cpp"]:::c8
        n_tests_ap_network_test_websocket_link_cpp["test_websocket_link.cpp"]:::c8
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_common_h["common.h"]:::c9
        n_include_ithaca_ap_control_control_client_h["control_client.h"]:::c9
        n_include_ithaca_ap_control_device_session_h["device_session.h"]:::c9
    end
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_device_h["device.h"]:::c11
        n_include_ithaca_ap_device_session_h["session.h"]:::c11
        n_src_ap_device_device_cpp["device.cpp"]:::c11
        n_src_ap_device_direct_h["direct.h"]:::c11
    end
    subgraph n_sg_ap_events["ap_events"]
        n_include_ithaca_ap_events_event_h["event.h"]:::c13
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
        n_include_ithaca_ap_secure_types_h["types.h"]:::c21
    end
    subgraph n_sg_ap_testkit["ap_testkit"]
        n_src_ap_testkit_session_pair_cpp["session_pair.cpp"]:::c23
    end
    subgraph n_sg_ap_transport["ap_transport"]
        n_include_ithaca_ap_transport_http_client_h["http_client.h"]:::c24
        n_include_ithaca_ap_transport_link_h["link.h"]:::c24
        n_include_ithaca_ap_transport_link_runner_h["link_runner.h"]:::c24
        n_include_ithaca_ap_transport_relay_address_h["relay_address.h"]:::c24
        n_include_ithaca_ap_transport_transport_options_h["transport_options.h"]:::c24
        n_include_ithaca_ap_transport_websocket_link_h["websocket_link.h"]:::c24
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c52
        n_include_ithaca_crypto_tls_h["tls.h"]:::c52
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c52
    end
    subgraph n_sg_examples["examples"]
        n_examples_ap_probe_main_cpp["main.cpp"]:::c57
    end
    n_examples_ap_probe_main_cpp --> n_include_ithaca_ap_connection_compat_h
    n_examples_ap_probe_main_cpp --> n_include_ithaca_ap_connection_control_connection_h
    n_include_ithaca_ap_connection_compat_h --> n_include_ithaca_ap_transport_link_h
    n_include_ithaca_ap_connection_compat_h --> n_include_ithaca_ap_transport_relay_address_h
    n_include_ithaca_ap_connection_compat_h --> n_include_ithaca_ap_transport_transport_options_h
    n_include_ithaca_ap_connection_compat_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_connection_compat_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_connection_control_connection_h --> n_include_ithaca_ap_connection_link_events_h
    n_include_ithaca_ap_connection_control_connection_h --> n_include_ithaca_ap_connection_session_connection_h
    n_include_ithaca_ap_connection_control_connection_h --> n_include_ithaca_ap_control_control_client_h
    n_include_ithaca_ap_connection_control_connection_h --> n_include_ithaca_ap_events_event_h
    n_include_ithaca_ap_connection_control_connection_h --> n_include_ithaca_ap_transport_link_runner_h
    n_include_ithaca_ap_connection_control_connection_h --> n_include_ithaca_ap_transport_relay_address_h
    n_include_ithaca_ap_connection_control_connection_h --> n_include_ithaca_ap_transport_transport_options_h
    n_include_ithaca_ap_connection_control_connection_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_connection_dns_pin_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_connection_dns_pin_h --> n_include_ithaca_ap_transport_transport_options_h
    n_include_ithaca_ap_connection_dns_pin_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_connection_dns_pin_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_connection_link_events_h --> n_include_ithaca_ap_control_common_h
    n_include_ithaca_ap_connection_link_events_h --> n_include_ithaca_ap_transport_link_h
    n_include_ithaca_ap_connection_session_connection_h --> n_include_ithaca_ap_connection_link_events_h
    n_include_ithaca_ap_connection_session_connection_h --> n_include_ithaca_ap_control_device_session_h
    n_include_ithaca_ap_connection_session_connection_h --> n_include_ithaca_ap_events_event_h
    n_include_ithaca_ap_connection_session_connection_h --> n_include_ithaca_ap_transport_link_runner_h
    n_include_ithaca_ap_connection_session_connection_h --> n_include_ithaca_ap_transport_relay_address_h
    n_include_ithaca_ap_connection_session_connection_h --> n_include_ithaca_ap_transport_transport_options_h
    n_include_ithaca_ap_connection_session_connection_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_connection_control_connection_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_connection_dns_pin_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_connection_session_connection_h
    n_include_ithaca_ap_device_session_h --> n_include_ithaca_ap_connection_session_connection_h
    n_src_ap_c_api_ap_c_connection_cpp --> n_include_ithaca_ap_connection_compat_h
    n_src_ap_c_api_ap_c_connection_cpp --> n_include_ithaca_ap_connection_control_connection_h
    n_src_ap_c_api_ap_c_connection_cpp --> n_include_ithaca_ap_connection_session_connection_h
    n_src_ap_c_api_ap_c_device_cpp --> n_include_ithaca_ap_connection_dns_pin_h
    n_src_ap_c_api_ap_c_platform_cpp --> n_include_ithaca_ap_connection_dns_pin_h
    n_src_ap_c_api_c_api_support_h --> n_include_ithaca_ap_connection_control_connection_h
    n_src_ap_connection_compat_cpp --> n_include_ithaca_ap_connection_compat_h
    n_src_ap_connection_compat_cpp --> n_include_ithaca_ap_transport_http_client_h
    n_src_ap_connection_control_connection_cpp --> n_include_ithaca_ap_connection_control_connection_h
    n_src_ap_connection_control_connection_cpp --> n_include_ithaca_ap_transport_websocket_link_h
    n_src_ap_connection_dns_pin_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_connection_dns_pin_cpp --> n_include_ithaca_ap_connection_dns_pin_h
    n_src_ap_connection_dns_pin_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_connection_dns_pin_cpp --> n_include_ithaca_ap_transport_http_client_h
    n_src_ap_connection_dns_pin_cpp --> n_include_ithaca_ap_transport_relay_address_h
    n_src_ap_connection_dns_pin_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_connection_dns_pin_cpp --> n_include_ithaca_crypto_tls_h
    n_src_ap_connection_dns_pin_cpp --> n_src_ap_connection_dns_pin_internal_h
    n_src_ap_connection_dns_pin_internal_h --> n_include_ithaca_ap_connection_dns_pin_h
    n_src_ap_connection_dns_pin_internal_h --> n_include_ithaca_ap_transport_relay_address_h
    n_src_ap_connection_dns_pin_internal_h --> n_include_ithaca_ap_transport_transport_options_h
    n_src_ap_connection_session_connection_cpp --> n_include_ithaca_ap_connection_session_connection_h
    n_src_ap_connection_session_connection_cpp --> n_include_ithaca_ap_transport_websocket_link_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_connection_compat_h
    n_src_ap_device_direct_h --> n_include_ithaca_ap_connection_control_connection_h
    n_src_ap_testkit_session_pair_cpp --> n_include_ithaca_ap_connection_session_connection_h
    n_tests_ap_connection_test_dns_pin_cpp --> n_include_ithaca_ap_connection_dns_pin_h
    n_tests_ap_connection_test_own_name_cpp --> n_include_ithaca_ap_connection_control_connection_h
    n_tests_ap_connection_test_state_order_cpp --> n_include_ithaca_ap_connection_control_connection_h
    n_tests_ap_connection_test_state_order_cpp --> n_include_ithaca_ap_connection_session_connection_h
    n_tests_ap_network_test_connections_cpp --> n_include_ithaca_ap_connection_control_connection_h
    n_tests_ap_network_test_connections_cpp --> n_include_ithaca_ap_connection_session_connection_h
    n_tests_ap_network_test_dns_pin_doh_cpp --> n_include_ithaca_ap_connection_dns_pin_h
    n_tests_ap_network_test_dns_pin_doh_cpp --> n_src_ap_connection_dns_pin_internal_h
    n_tests_ap_network_test_websocket_link_cpp --> n_include_ithaca_ap_connection_compat_h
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
| `include/ithaca/ap/connection/compat.h` | Dotaz na verejne API relay `GET /ap/v1/compat`: kompatibilita verzi a verejny klic sluzby pro obal relay. | core, crypto, ap_transport | any | `Compat` |
| `include/ithaca/ap/connection/control_connection.h` | ControlConnection: ridici spojeni zarizeni nad skutecnou linkou - automat ControlClient obsluhovany vlaknem spojeni, udalosti frontou, opakovani pokusu. | core, ap_control, ap_events, ap_transport | any | `controlConnectionEventName()`, `ControlConnection`, `Config`, `State`, `open()`, `waitEvents()`, `state()`, `startRegistration()`, `confirmRegistration()`, `cancelRegistration()`, `startDeviceAdd()`, `confirmDeviceAdd()`, `confirmPairingCode()`, `discardDeviceAdd()`, `approveDeviceAdd()`, `rejectDeviceAdd()`, `connect()`, `setContactPeers()`, `sendHello()`, `setOwnDeviceName()`, `acceptPeerDeviceList()`, `revokeDevice()`, `renameDevice()`, `createInvite()`, `cancelInvite()`, `fetchInvite()`, `acceptInvite()`, `completeInvite()`, `rejectInvite()`, `queryInviteStatus()`, `claimDeviceAdd()`, `verifyPairingQr()`, `confirmPairingSas()`, `registerPush()`, `unregisterPush()`, `putMailbox()`, `fetchMailbox()`, `ackMailbox()`, `removeContact()`, `sessionConfig()`, `reconnectNow()`, `close()`, `ControlConnection()`, `linkConnecting()`, `linkConnectFailed()`, `linkOpened()`, `linkMessage()`, `takeOutput()`, `nextWakeMs()`, `tick()`, `finished()`, `stopRequested()`, `linkClosed()`, `wasEstablished()`, `wantsReconnect()`, `retryScheduled()`, `runnerStopped()`, `relayRoleChanged()`, `call()`, `sessionConfigFrom()`, `activeRelay()`, `collect()`, `push()`, `publish()`, `refreshStateLocked()`, `logEvent()` |
| `include/ithaca/ap/connection/dns_pin.h` | Zero-TOFU pin klice relay z DNS TXT `_ap.<domena>` (v=ap1; key=<64 hex>; fp=<64 hex>) pres sifrovane DNS-over-HTTPS. | core, crypto, ap_secure, ap_transport | worker (lookupDnsServiceKeyPin blokuje az 2 x 5 s - ne z GUI; rozbor je bez I/O) | `DnsTxtPinRecord`, `parseDnsTxtPinRecord()`, `isPublicDnsHostname()`, `DnsPinStatus`, `dnsPinStatusName()`, `DnsPinLookup`, `parseDohPinResponse()` |
| `include/ithaca/ap/connection/link_events.h` | Udalosti o stavu linky spolecne ridicimu spojeni i relaci: pokus o spojeni, otevreni, selhani, konec, dalsi pokus, konec vlakna. | ap_transport, ap_control | any | `LinkConnecting`, `LinkOpened`, `LinkConnectFailed`, `LinkDisconnected`, `RetryScheduled` |
| `include/ithaca/ap/connection/session_connection.h` | SessionConnection: relace mezi dvema zarizenimi nad skutecnou datovou nohou - automat DeviceSession obsluhovany vlastnim vlaknem, data a udalosti frontou, zpetny tlak. | core, ap_control, ap_events, ap_transport | any | `sessionConnectionEventName()`, `SessionConnection`, `Config`, `State`, `Batch`, `open()`, `wait()`, `wake()`, `send()`, `state()`, `close()`, `SessionConnection()`, `linkConnecting()`, `linkConnectFailed()`, `linkOpened()`, `linkMessage()`, `takeOutput()`, `nextWakeMs()`, `tick()`, `finished()`, `stopRequested()`, `linkClosed()`, `runnerStopped()`, `acceptsInput()`, `outputBacklog()`, `collect()`, `push()`, `sendChunk()`, `logEvent()` |
| `src/ap/connection/compat.cpp` | Implementace dotazu compat: GET pres transport, kontrola stavu a rozbor odpovedi JSON. | ap_transport | any | `validVersion()`, `decodeBase64()` |
| `src/ap/connection/control_connection.cpp` | Implementace ridiciho spojeni: handler vlakna spojeni nad automatem ControlClient, fronta udalosti, sledovani uctu mezi spojenimi, log transportu. | ap_transport | any | `reasonOf()`, `Overloaded`, `controlConnectionEventName()`, `ControlConnection::open()`, `connection()`, `ControlConnection::close()`, `ControlConnection::reconnectNow()`, `ControlConnection::waitEvents()`, `lock()`, `ControlConnection::state()`, `ControlConnection::push()`, `ControlConnection::publish()`, `ControlConnection::refreshStateLocked()`, `ControlConnection::logEvent()`, `ControlConnection::collect()`, `ControlConnection::activeRelay()`, `ControlConnection::relayRoleChanged()`, `ControlConnection::linkConnecting()`, `ControlConnection::linkConnectFailed()`, `ControlConnection::linkOpened()`, `okStatus()`, `ControlConnection::linkMessage()`, `ControlConnection::takeOutput()`, `ControlConnection::tick()`, `ControlConnection::stopRequested()`, `ControlConnection::linkClosed()`, `ControlConnection::retryScheduled()`, `ControlConnection::runnerStopped()`, `ControlConnection::call()`, `ControlConnection::setOwnDeviceName()`, `value()`, `ControlConnection::startRegistration()`, `ControlConnection::confirmRegistration()`, `ControlConnection::cancelRegistration()`, `ControlConnection::startDeviceAdd()`, `ControlConnection::confirmDeviceAdd()`, `ControlConnection::confirmPairingCode()`, `ControlConnection::discardDeviceAdd()`, `ControlConnection::approveDeviceAdd()`, `ControlConnection::rejectDeviceAdd()`, `ControlConnection::connect()`, `ControlConnection::setContactPeers()`, `ControlConnection::sendHello()`, `ControlConnection::acceptPeerDeviceList()`, `ControlConnection::revokeDevice()`, `ControlConnection::renameDevice()`, `ControlConnection::createInvite()`, `ControlConnection::cancelInvite()`, `ControlConnection::fetchInvite()`, `ControlConnection::acceptInvite()`, `ControlConnection::completeInvite()`, `ControlConnection::rejectInvite()`, `ControlConnection::queryInviteStatus()`, `ControlConnection::claimDeviceAdd()`, `ControlConnection::verifyPairingQr()`, `ControlConnection::confirmPairingSas()`, `ControlConnection::registerPush()`, `ControlConnection::unregisterPush()`, `ControlConnection::putMailbox()`, `call()`, `ControlConnection::fetchMailbox()`, `ControlConnection::ackMailbox()`, `ControlConnection::removeContact()`, `ControlConnection::sessionConfigFrom()`, `ControlConnection::sessionConfig()`, `sessionConfigFrom()`, `SessionConnection::open()` |
| `src/ap/connection/dns_pin.cpp` | Rozbor DNS TXT zaznamu v=ap1, rozliseni verejnych DNS jmen a HTTPS DoH dotaz na `_ap.<host>` (Cloudflare, pri nedostupnosti Google). | crypto, ap_codec, ap_secure, ap_transport | worker (lookup blokuje na siti; rozbor sam je bez I/O) | `isAsciiSpace()`, `isAsciiDigit()`, `isAsciiHex()`, `toAsciiLowerChar()`, `toAsciiLower()`, `trimAscii()`, `equalsIgnoreCase()`, `looksLikeAp1Prefix()`, `unquoteTxtSegments()`, `isValidTagChars()`, `std::all_of()`, `isPrintableAscii()`, `normalizeHostLower()`, `dnsPinStatusName()`, `parseDnsTxtPinRecord()`, `isPublicDnsHostname()`, `parseDohPinResponse()`, `pending()`, `lookupDnsServiceKeyPin()`, `detail::lookupDnsPinVia()` |
| `src/ap/connection/dns_pin_internal.h` | Vnitrni cast dotazu DoH na pin DNS TXT: seznam resolveru jako parametr (testy ho miri na testovaci server). | ap_transport | worker | `DohEndpoint` |
| `src/ap/connection/session_connection.cpp` | Implementace relace nad datovou nohou: handler vlakna spojeni nad automatem DeviceSession, fronty dat a udalosti, zpetny tlak, log transportu. | ap_transport | any | `reasonOf()`, `Overloaded`, `sessionConnectionEventName()`, `SessionConnection::open()`, `connection()`, `SessionConnection::close()`, `SessionConnection::wait()`, `SessionConnection::wake()`, `SessionConnection::state()`, `lock()`, `SessionConnection::send()`, `okStatus()`, `SessionConnection::sendChunk()`, `SessionConnection::push()`, `SessionConnection::logEvent()`, `SessionConnection::collect()`, `SessionConnection::linkConnecting()`, `SessionConnection::linkConnectFailed()`, `SessionConnection::linkOpened()`, `SessionConnection::linkMessage()`, `SessionConnection::takeOutput()`, `SessionConnection::tick()`, `SessionConnection::stopRequested()`, `SessionConnection::linkClosed()`, `SessionConnection::runnerStopped()`, `SessionConnection::acceptsInput()`, `SessionConnection::outputBacklog()` |
