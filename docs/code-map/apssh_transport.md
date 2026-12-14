# Mapa kódu – ithaca-lib: `apssh_transport`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_transport["apssh_transport"]
        n_include_ithaca_apssh_transport_http_client_h["<b>http_client.h</b><br/>HttpResponse"]:::c28
        n_include_ithaca_apssh_transport_link_h["<b>link.h</b><br/>ConnectFailure<br/>connectFailureName()<br/>LinkCloseCause<br/>linkCloseCauseName()<br/>LinkClosed<br/>LinkEvent<br/>Kind<br/>Link<br/>… +8"]:::c28
        n_include_ithaca_apssh_transport_link_runner_h["<b>link_runner.h</b><br/>systemNowMs()<br/>ReconnectPolicy<br/>LinkHandler<br/>linkConnecting()<br/>linkConnectFailed()<br/>linkOpened()<br/>linkMessage()<br/>takeOutput()<br/>… +21"]:::c28
        n_include_ithaca_apssh_transport_memory_link_h["<b>memory_link.h</b><br/>createMemoryLinkPair()"]:::c28
        n_include_ithaca_apssh_transport_relay_address_h["<b>relay_address.h</b><br/>RelayAddress<br/>parse()<br/>hostHeader()<br/>display()<br/>legPath()"]:::c28
        n_include_ithaca_apssh_transport_transport_options_h["<b>transport_options.h</b><br/>TransportOptions"]:::c28
        n_include_ithaca_apssh_transport_udp_link_h["<b>udp_link.h</b><br/>UdpLinkOptions<br/>UdpLink<br/>ready()<br/>dropNextMessage()<br/>createUdpLink()"]:::c28
        n_include_ithaca_apssh_transport_websocket_codec_h["<b>websocket_codec.h</b><br/>webSocketKey()<br/>webSocketAccept()<br/>webSocketClosePayload()<br/>WebSocketEvent<br/>Kind<br/>WebSocketParser<br/>feed()<br/>next()<br/>… +7"]:::c28
        n_include_ithaca_apssh_transport_websocket_link_h["<b>websocket_link.h</b><br/>webSocketOpener()"]:::c28
        n_src_apssh_transport_http_client_cpp["<b>http_client.cpp</b><br/>decodeChunked()"]:::c28
        n_src_apssh_transport_link_runner_cpp["<b>link_runner.cpp</b><br/>randomUnit()<br/>systemNowMs()<br/>LinkRunner::start()<br/>lock()<br/>okStatus()<br/>LinkRunner::post()<br/>LinkRunner::wake()<br/>LinkRunner::requestStop()<br/>… +6"]:::c28
        n_src_apssh_transport_memory_link_cpp["<b>memory_link.cpp</b><br/>Pipe<br/>End<br/>MemoryLink<br/>send()<br/>poll()<br/>close()<br/>wake()<br/>setReceiving()<br/>… +1"]:::c28
        n_src_apssh_transport_proxy_auth_cpp["<b>proxy_auth.cpp</b><br/>SspiAuth<br/>start()<br/>next()<br/>createSystemProxyAuth()"]:::c28
        n_src_apssh_transport_proxy_auth_h["<b>proxy_auth.h</b><br/>ProxyAuth<br/>next()<br/>createSystemProxyAuth()"]:::c28
        n_src_apssh_transport_proxy_tunnel_cpp["<b>proxy_tunnel.cpp</b><br/>left()<br/>encode()<br/>decode()<br/>lower()<br/>result()<br/>Head<br/>parseHead()<br/>offered()<br/>… +7"]:::c28
        n_src_apssh_transport_proxy_tunnel_h["<b>proxy_tunnel.h</b><br/>TunnelTarget"]:::c28
        n_src_apssh_transport_relay_address_cpp["<b>relay_address.cpp</b><br/>invalidAddress()<br/>makeError()<br/>hostCharacter()<br/>parsePort()<br/>connectFailureName()<br/>linkCloseCauseName()<br/>RelayAddress::parse()<br/>RelayAddress::hostHeader()<br/>… +2"]:::c28
        n_src_apssh_transport_secure_socket_cpp["<b>secure_socket.cpp</b><br/>millisecondsUntil()<br/>userAgentOf()<br/>std::string()<br/>streamResult()<br/>waitFor()<br/>okStatus()<br/>secure()<br/>SecureSocket::writeAll()<br/>… +3"]:::c28
        n_src_apssh_transport_secure_socket_h["<b>secure_socket.h</b><br/>millisecondsUntil()<br/>userAgentOf()<br/>SecureSocket<br/>OpenResult<br/>wait()<br/>writeAll()<br/>readSome()<br/>shutdown()<br/>… +3"]:::c28
        n_src_apssh_transport_udp_link_cpp["<b>udp_link.cpp</b><br/>UdpLinkImpl<br/>derive()<br/>send()<br/>poll()<br/>close()<br/>now()<br/>output()<br/>transmit()<br/>… +8"]:::c28
        n_src_apssh_transport_websocket_codec_cpp["<b>websocket_codec.cpp</b><br/>base64()<br/>sha1()<br/>message()<br/>lowered()<br/>out()<br/>trimmed()<br/>validCloseCode()<br/>printable()<br/>… +12"]:::c28
        n_src_apssh_transport_websocket_link_cpp["<b>websocket_link.cpp</b><br/>WebSocketLink<br/>send()<br/>poll()<br/>close()<br/>appendFrame()<br/>flush()<br/>readAvailable()<br/>drainParser()<br/>… +6"]:::c28
    end
    subgraph n_sg_apssh_c["apssh_c"]
        n_src_apssh_c_api_apssh_c_connection_cpp["apssh_c_connection.cpp"]:::c4
    end
    subgraph n_sg_apssh_connection["apssh_connection"]
        n_include_ithaca_apssh_connection_compat_h["compat.h"]:::c10
        n_include_ithaca_apssh_connection_control_connection_h["control_connection.h"]:::c10
        n_include_ithaca_apssh_connection_link_events_h["link_events.h"]:::c10
        n_include_ithaca_apssh_connection_session_connection_h["session_connection.h"]:::c10
        n_src_apssh_connection_compat_cpp["compat.cpp"]:::c10
        n_src_apssh_connection_control_connection_cpp["control_connection.cpp"]:::c10
        n_src_apssh_connection_session_connection_cpp["session_connection.cpp"]:::c10
    end
    subgraph n_sg_apssh_connection_tests["apssh_connection-tests"]
        n_tests_apssh_connection_test_state_order_cpp["test_state_order.cpp"]:::c11
        n_tests_apssh_network_network_test_util_h["network_test_util.h"]:::c11
        n_tests_apssh_network_test_connections_cpp["test_connections.cpp"]:::c11
        n_tests_apssh_network_test_websocket_link_cpp["test_websocket_link.cpp"]:::c11
    end
    subgraph n_sg_apssh_device["apssh_device"]
        n_include_ithaca_apssh_device_device_h["device.h"]:::c14
        n_src_apssh_device_candidates_h["candidates.h"]:::c14
        n_src_apssh_device_device_cpp["device.cpp"]:::c14
        n_src_apssh_device_direct_h["direct.h"]:::c14
        n_src_apssh_device_punch_cpp["punch.cpp"]:::c14
        n_src_apssh_device_route_share_cpp["route_share.cpp"]:::c14
    end
    subgraph n_sg_apssh_profile["apssh_profile"]
        n_include_ithaca_apssh_profile_profile_h["profile.h"]:::c22
    end
    subgraph n_sg_apssh_transport_tests["apssh_transport-tests"]
        n_tests_apssh_transport_test_link_runner_cpp["test_link_runner.cpp"]:::c29
        n_tests_apssh_transport_test_relay_address_cpp["test_relay_address.cpp"]:::c29
        n_tests_apssh_transport_test_udp_link_cpp["test_udp_link.cpp"]:::c29
        n_tests_apssh_transport_test_websocket_codec_cpp["test_websocket_codec.cpp"]:::c29
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c39
        n_include_ithaca_core_version_h["version.h"]:::c39
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_hash_h["hash.h"]:::c41
        n_include_ithaca_crypto_random_h["random.h"]:::c41
        n_include_ithaca_crypto_tls_h["tls.h"]:::c41
    end
    subgraph n_sg_examples["examples"]
        n_examples_apssh_probe_main_cpp["main.cpp"]:::c43
        n_examples_apssh_main_cpp["main.cpp"]:::c43
    end
    subgraph n_sg_net["net"]
        n_include_ithaca_net_punch_h["punch.h"]:::c56
        n_include_ithaca_net_socket_h["socket.h"]:::c56
        n_include_ithaca_net_system_proxy_h["system_proxy.h"]:::c56
    end
    n_examples_apssh_probe_main_cpp --> n_include_ithaca_apssh_transport_relay_address_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_transport_relay_address_h
    n_include_ithaca_apssh_connection_compat_h --> n_include_ithaca_apssh_transport_link_h
    n_include_ithaca_apssh_connection_compat_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_include_ithaca_apssh_connection_compat_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_transport_link_runner_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_include_ithaca_apssh_connection_link_events_h --> n_include_ithaca_apssh_transport_link_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_apssh_transport_link_runner_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_include_ithaca_apssh_device_device_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_include_ithaca_apssh_profile_profile_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_include_ithaca_apssh_transport_http_client_h --> n_include_ithaca_apssh_transport_link_h
    n_include_ithaca_apssh_transport_http_client_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_include_ithaca_apssh_transport_http_client_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_include_ithaca_apssh_transport_http_client_h --> n_include_ithaca_apssh_transport_websocket_codec_h
    n_include_ithaca_apssh_transport_http_client_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_link_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_link_runner_h --> n_include_ithaca_apssh_transport_link_h
    n_include_ithaca_apssh_transport_link_runner_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_memory_link_h --> n_include_ithaca_apssh_transport_link_h
    n_include_ithaca_apssh_transport_relay_address_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_transport_options_h --> n_include_ithaca_crypto_tls_h
    n_include_ithaca_apssh_transport_udp_link_h --> n_include_ithaca_apssh_transport_link_h
    n_include_ithaca_apssh_transport_udp_link_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_udp_link_h --> n_include_ithaca_net_punch_h
    n_include_ithaca_apssh_transport_websocket_codec_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_websocket_link_h --> n_include_ithaca_apssh_transport_link_h
    n_include_ithaca_apssh_transport_websocket_link_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_include_ithaca_apssh_transport_websocket_link_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_src_apssh_c_api_apssh_c_connection_cpp --> n_include_ithaca_apssh_transport_relay_address_h
    n_src_apssh_connection_compat_cpp --> n_include_ithaca_apssh_transport_http_client_h
    n_src_apssh_connection_control_connection_cpp --> n_include_ithaca_apssh_transport_websocket_link_h
    n_src_apssh_connection_session_connection_cpp --> n_include_ithaca_apssh_transport_websocket_link_h
    n_src_apssh_device_candidates_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_src_apssh_device_device_cpp --> n_include_ithaca_apssh_transport_link_runner_h
    n_src_apssh_device_direct_h --> n_include_ithaca_apssh_transport_link_h
    n_src_apssh_device_direct_h --> n_include_ithaca_apssh_transport_udp_link_h
    n_src_apssh_device_punch_cpp --> n_include_ithaca_apssh_transport_relay_address_h
    n_src_apssh_device_route_share_cpp --> n_include_ithaca_apssh_transport_relay_address_h
    n_src_apssh_transport_http_client_cpp --> n_include_ithaca_apssh_transport_http_client_h
    n_src_apssh_transport_http_client_cpp --> n_src_apssh_transport_secure_socket_h
    n_src_apssh_transport_link_runner_cpp --> n_include_ithaca_apssh_transport_link_runner_h
    n_src_apssh_transport_link_runner_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_transport_link_runner_cpp --> n_include_ithaca_net_socket_h
    n_src_apssh_transport_memory_link_cpp --> n_include_ithaca_apssh_transport_memory_link_h
    n_src_apssh_transport_proxy_auth_cpp --> n_include_ithaca_core_result_h
    n_src_apssh_transport_proxy_auth_cpp --> n_src_apssh_transport_proxy_auth_h
    n_src_apssh_transport_proxy_auth_h --> n_include_ithaca_core_result_h
    n_src_apssh_transport_proxy_tunnel_cpp --> n_include_ithaca_core_result_h
    n_src_apssh_transport_proxy_tunnel_cpp --> n_include_ithaca_net_socket_h
    n_src_apssh_transport_proxy_tunnel_cpp --> n_include_ithaca_net_system_proxy_h
    n_src_apssh_transport_proxy_tunnel_cpp --> n_src_apssh_transport_proxy_auth_h
    n_src_apssh_transport_proxy_tunnel_cpp --> n_src_apssh_transport_proxy_tunnel_h
    n_src_apssh_transport_proxy_tunnel_h --> n_include_ithaca_core_result_h
    n_src_apssh_transport_proxy_tunnel_h --> n_include_ithaca_net_socket_h
    n_src_apssh_transport_proxy_tunnel_h --> n_include_ithaca_net_system_proxy_h
    n_src_apssh_transport_relay_address_cpp --> n_include_ithaca_apssh_transport_link_h
    n_src_apssh_transport_relay_address_cpp --> n_include_ithaca_apssh_transport_relay_address_h
    n_src_apssh_transport_secure_socket_cpp --> n_include_ithaca_core_version_h
    n_src_apssh_transport_secure_socket_cpp --> n_include_ithaca_net_system_proxy_h
    n_src_apssh_transport_secure_socket_cpp --> n_src_apssh_transport_proxy_tunnel_h
    n_src_apssh_transport_secure_socket_cpp --> n_src_apssh_transport_secure_socket_h
    n_src_apssh_transport_secure_socket_h --> n_include_ithaca_apssh_transport_link_h
    n_src_apssh_transport_secure_socket_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_src_apssh_transport_secure_socket_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_src_apssh_transport_secure_socket_h --> n_include_ithaca_crypto_tls_h
    n_src_apssh_transport_secure_socket_h --> n_include_ithaca_net_socket_h
    n_src_apssh_transport_udp_link_cpp --> n_include_ithaca_apssh_transport_udp_link_h
    n_src_apssh_transport_udp_link_cpp --> n_include_ithaca_core_result_h
    n_src_apssh_transport_udp_link_cpp --> n_include_ithaca_crypto_hash_h
    n_src_apssh_transport_udp_link_cpp --> n_include_ithaca_net_socket_h
    n_src_apssh_transport_websocket_codec_cpp --> n_include_ithaca_apssh_transport_websocket_codec_h
    n_src_apssh_transport_websocket_link_cpp --> n_include_ithaca_apssh_transport_websocket_codec_h
    n_src_apssh_transport_websocket_link_cpp --> n_include_ithaca_apssh_transport_websocket_link_h
    n_src_apssh_transport_websocket_link_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_transport_websocket_link_cpp --> n_include_ithaca_net_socket_h
    n_src_apssh_transport_websocket_link_cpp --> n_src_apssh_transport_secure_socket_h
    n_tests_apssh_connection_test_state_order_cpp --> n_include_ithaca_apssh_transport_link_runner_h
    n_tests_apssh_connection_test_state_order_cpp --> n_include_ithaca_apssh_transport_memory_link_h
    n_tests_apssh_network_network_test_util_h --> n_include_ithaca_apssh_transport_link_h
    n_tests_apssh_network_network_test_util_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_tests_apssh_network_network_test_util_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_tests_apssh_network_test_connections_cpp --> n_include_ithaca_apssh_transport_link_runner_h
    n_tests_apssh_network_test_connections_cpp --> n_include_ithaca_apssh_transport_websocket_link_h
    n_tests_apssh_network_test_websocket_link_cpp --> n_include_ithaca_apssh_transport_http_client_h
    n_tests_apssh_network_test_websocket_link_cpp --> n_include_ithaca_apssh_transport_websocket_link_h
    n_tests_apssh_transport_test_link_runner_cpp --> n_include_ithaca_apssh_transport_link_runner_h
    n_tests_apssh_transport_test_link_runner_cpp --> n_include_ithaca_apssh_transport_memory_link_h
    n_tests_apssh_transport_test_relay_address_cpp --> n_include_ithaca_apssh_transport_link_h
    n_tests_apssh_transport_test_relay_address_cpp --> n_include_ithaca_apssh_transport_relay_address_h
    n_tests_apssh_transport_test_udp_link_cpp --> n_include_ithaca_apssh_transport_udp_link_h
    n_tests_apssh_transport_test_websocket_codec_cpp --> n_include_ithaca_apssh_transport_link_h
    n_tests_apssh_transport_test_websocket_codec_cpp --> n_include_ithaca_apssh_transport_websocket_codec_h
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
| `include/ithaca/apssh/transport/http_client.h` | Maly klient HTTP/1.1 pres TLS: jedno GET na relay s casovou mezi a mezi velikosti tela (verejne API relay, napr. compat). | core | any | `HttpResponse` |
| `include/ithaca/apssh/transport/link.h` | Port Link: spolehliva trubka binarnich zprav k protejsku (posli, pockej na udalost, zavri s kodem) a typy jejich udalosti. | core | any | `ConnectFailure`, `connectFailureName()`, `LinkCloseCause`, `linkCloseCauseName()`, `LinkClosed`, `LinkEvent`, `Kind`, `Link`, `send()`, `poll()`, `close()`, `wake()`, `setReceiving()`, `pendingBytes()`, `description()`, `LinkOpenResult` |
| `include/ithaca/apssh/transport/link_runner.h` | LinkRunner: vlakno jednoho spojeni - otevira linku, preleva bajty mezi ni a automatem bez I/O, vola casovace, opakuje pokusy s rostouci prodlevou. | core | any | `systemNowMs()`, `ReconnectPolicy`, `LinkHandler`, `linkConnecting()`, `linkConnectFailed()`, `linkOpened()`, `linkMessage()`, `takeOutput()`, `nextWakeMs()`, `tick()`, `finished()`, `stopRequested()`, `linkClosed()`, `wasEstablished()`, `wantsReconnect()`, `retryScheduled()`, `runnerStopped()`, `LinkRunner`, `start()`, `post()`, `wake()`, `requestStop()`, `join()`, `reconnectNow()`, `isRunnerThread()`, `run()`, `serve()`, `runTasks()`, `waitForRetry()` |
| `include/ithaca/apssh/transport/memory_link.h` | Adapter portu Link v pameti: dvojice spojenych koncu pro testy celeho spojeni v procesu bez site. | – | any | `createMemoryLinkPair()` |
| `include/ithaca/apssh/transport/relay_address.h` | Adresa relay (jmeno nebo adresa IP a port) a cesty sluzby, ktere si zarizeni sklada samo. | core | any | `RelayAddress`, `parse()`, `hostHeader()`, `display()`, `legPath()` |
| `include/ithaca/apssh/transport/transport_options.h` | Volby spojeni k relay spolecne pro WebSocket i HTTP: duvera TLS, casove meze, meze velikosti, keepalive. | crypto | any | `TransportOptions` |
| `include/ithaca/apssh/transport/udp_link.h` | Link po prime ceste UDP: nalezeni cesty, KCP pro spolehlivost, kazdy datagram se znackou HMAC. | core, net | any | `UdpLinkOptions`, `UdpLink`, `ready()`, `dropNextMessage()`, `createUdpLink()` |
| `include/ithaca/apssh/transport/websocket_codec.h` | Kodek WebSocketu (RFC 6455) pro klienta bez I/O: klic a odpoved handshaku, skladani maskovanych ramcu, prisny rozbor prijatych ramcu. | core | any | `webSocketKey()`, `webSocketAccept()`, `webSocketClosePayload()`, `WebSocketEvent`, `Kind`, `WebSocketParser`, `feed()`, `next()`, `violation()`, `HttpHead`, `header()`, `has()`, `parseHttpHead()`, `httpListHasToken()`, `checkWebSocketResponse()` |
| `include/ithaca/apssh/transport/websocket_link.h` | Adapter portu Link: klient WebSocketu (RFC 6455) pres TLS k relay - vlastni zasobnik nad sokety, bez proxy. | – | any | `webSocketOpener()` |
| `src/apssh/transport/http_client.cpp` | Implementace GET pres TLS: zadost, hlavicka odpovedi, telo podle Content-Length, po castech nebo do konce spojeni. | – | any | `decodeChunked()` |
| `src/apssh/transport/link_runner.cpp` | Implementace vlakna spojeni: smycka nad linkou a handlerem, fronta uloh, opakovani pokusu s rostouci prodlevou. | net, crypto | any | `randomUnit()`, `systemNowMs()`, `LinkRunner::start()`, `lock()`, `okStatus()`, `LinkRunner::post()`, `LinkRunner::wake()`, `LinkRunner::requestStop()`, `LinkRunner::join()`, `LinkRunner::reconnectNow()`, `LinkRunner::runTasks()`, `LinkRunner::waitForRetry()`, `LinkRunner::run()`, `LinkRunner::serve()` |
| `src/apssh/transport/memory_link.cpp` | Implementace trubky v pameti: dve fronty zprav pod jednim zamkem, cekani na podminkove promenne. | – | any | `Pipe`, `End`, `MemoryLink`, `send()`, `poll()`, `close()`, `wake()`, `setReceiving()`, `createMemoryLinkPair()` |
| `src/apssh/transport/proxy_auth.cpp` | Negotiate / NTLM pres SSPI s uctem prihlaseneho uzivatele Windows; bez delegovani. | core | any | `SspiAuth`, `start()`, `next()`, `createSystemProxyAuth()` |
| `src/apssh/transport/proxy_auth.h` | Jedno ověření u proxy uctem prihlaseneho uzivatele (Negotiate, NTLM) po kolech. | core | any | `ProxyAuth`, `next()`, `createSystemProxyAuth()` |
| `src/apssh/transport/proxy_tunnel.cpp` | CONNECT pres HTTP proxy: zadost, cteni hlavicek s mezi, dopiti tela 407 a overovaci kola. | core, net | any | `left()`, `encode()`, `decode()`, `lower()`, `result()`, `Head`, `parseHead()`, `offered()`, `Stream`, `send()`, `more()`, `wait()`, `drain()`, `skip()`, `denied()` |
| `src/apssh/transport/proxy_tunnel.h` | Tunel pres HTTP proxy: CONNECT a overeni po 407 (Basic, Negotiate, NTLM). | core, net | any | `TunnelTarget` |
| `src/apssh/transport/relay_address.cpp` | Rozbor adresy relay, hlavicka Host, cesta datove nohy a jmena vyctu transportu. | – | any | `invalidAddress()`, `makeError()`, `hostCharacter()`, `parsePort()`, `connectFailureName()`, `linkCloseCauseName()`, `RelayAddress::parse()`, `RelayAddress::hostHeader()`, `RelayAddress::display()`, `legPath()` |
| `src/apssh/transport/secure_socket.cpp` | Implementace SecureSocket: spojeni TCP, handshake TLS s mezi, prevod chyb na duvod selhani spojeni. | core, net | any | `millisecondsUntil()`, `userAgentOf()`, `std::string()`, `streamResult()`, `waitFor()`, `okStatus()`, `secure()`, `SecureSocket::writeAll()`, `SecureSocket::readSome()`, `SecureSocket::shutdown()`, `SecureSocket::description()` |
| `src/apssh/transport/secure_socket.h` | Soket TCP s klientem TLS: otevreni s casovou mezi a rozlisenim duvodu selhani, neblokujici cteni a zapis, pomocne blokujici operace. | net, crypto | any | `millisecondsUntil()`, `userAgentOf()`, `SecureSocket`, `OpenResult`, `wait()`, `writeAll()`, `readSome()`, `shutdown()`, `description()`, `send()`, `receive()` |
| `src/apssh/transport/udp_link.cpp` | Implementace linky po UDP: hledani cesty, obal datagramu, smycka KCP, zpetny tlak, udrzovani a zavreni. | core, crypto, net | any | `UdpLinkImpl`, `derive()`, `send()`, `poll()`, `close()`, `now()`, `output()`, `transmit()`, `sendPacket()`, `sendClose()`, `accept()`, `path()`, `probe()`, `deliver()`, `finish()`, `createUdpLink()` |
| `src/apssh/transport/websocket_codec.cpp` | Implementace kodeku WebSocketu: base64 a SHA-1 pro handshake, maskovani a rozbor ramcu, hlavicka HTTP. | – | any | `base64()`, `sha1()`, `message()`, `lowered()`, `out()`, `trimmed()`, `validCloseCode()`, `printable()`, `webSocketAccept()`, `webSocketClosePayload()`, `WebSocketParser::feed()`, `WebSocketParser::violation()`, `WebSocketParser::next()`, `sameHeaderName()`, `HttpHead::header()`, `HttpHead::has()`, `parseHttpHead()`, `httpListHasToken()`, `checkWebSocketResponse()`, `okStatus()` |
| `src/apssh/transport/websocket_link.cpp` | Implementace klienta WebSocketu nad SecureSocket: handshake HTTP, odesilani maskovanych ramcu, prijem, ping/pong, zavirani s kody, keepalive. | net, crypto | any | `WebSocketLink`, `send()`, `poll()`, `close()`, `appendFrame()`, `flush()`, `readAvailable()`, `drainParser()`, `checkTimers()`, `nextTimerMs()`, `finish()`, `closedEvent()`, `failed()`, `webSocketOpener()` |
