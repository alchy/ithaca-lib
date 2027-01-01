# Mapa kódu – ithaca-lib: `net`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_net["net"]
        n_include_ithaca_net_punch_h["<b>punch.h</b><br/>Endpoint<br/>isAllowedPeerCandidate()<br/>PunchOptions<br/>PunchResult<br/>UdpProbe<br/>localPort()<br/>localCandidates()<br/>stunMapped()<br/>… +3"]:::c77
        n_include_ithaca_net_route_h["<b>route.h</b><br/>RouteHop<br/>Route<br/>RouteOptions<br/>traceRoute()<br/>addressText()<br/>reverseName()"]:::c77
        n_include_ithaca_net_socket_h["<b>socket.h</b><br/>IoStatus<br/>IoResult<br/>Waker<br/>create()<br/>wake()<br/>reset()<br/>wait()<br/>WaitResult<br/>… +14"]:::c77
        n_include_ithaca_net_system_proxy_h["<b>system_proxy.h</b><br/>ProxyStep<br/>isProxyHostValid()<br/>isLoopbackHost()<br/>parseProxySetting()<br/>parseProxyList()<br/>proxyBypassed()<br/>environmentProxy()<br/>forgetProxies()"]:::c77
        n_src_net_punch_cpp["<b>punch.cpp</b><br/>startNetwork()<br/>clearSocketError()<br/>toSystem()<br/>fromSystem()<br/>sendTo()<br/>receiveFrom()<br/>constantTimeEqualBytes()<br/>fillSystemRandom()<br/>… +11"]:::c77
        n_src_net_route_cpp["<b>route.cpp</b><br/>Target<br/>Reply<br/>startNetwork()<br/>bytesOf()<br/>resolve()<br/>Prober<br/>probe()<br/>classify()<br/>… +9"]:::c77
        n_src_net_socket_cpp["<b>socket.cpp</b><br/>platformReady()<br/>pinModule()<br/>setNonBlocking()<br/>openSocket()<br/>WSASocketW()<br/>acceptRetry()<br/>handleOf()<br/>errorNumberText()<br/>… +28"]:::c77
        n_src_net_system_proxy_cpp["<b>system_proxy.cpp</b><br/>lower()<br/>result()<br/>trim()<br/>split()<br/>splitHostPort()<br/>ProxyStep::text()<br/>isProxyHostValid()<br/>isLoopbackHost()<br/>… +17"]:::c77
    end
    subgraph n_sg_ap_connection_tests["ap_connection-tests"]
        n_tests_ap_network_test_connections_cpp["test_connections.cpp"]:::c8
        n_tests_ap_network_test_websocket_link_cpp["test_websocket_link.cpp"]:::c8
    end
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_punch_h["punch.h"]:::c11
        n_include_ithaca_ap_device_route_share_h["route_share.h"]:::c11
        n_src_ap_device_candidates_h["candidates.h"]:::c11
        n_src_ap_device_device_cpp["device.cpp"]:::c11
        n_src_ap_device_punch_cpp["punch.cpp"]:::c11
        n_src_ap_device_route_share_cpp["route_share.cpp"]:::c11
    end
    subgraph n_sg_ap_local_ui_tests["ap_local_ui-tests"]
        n_tests_ap_local_ui_test_http_server_cpp["test_http_server.cpp"]:::c17
    end
    subgraph n_sg_ap_local_web["ap_local_web"]
        n_src_ap_local_ui_http_server_cpp["http_server.cpp"]:::c18
    end
    subgraph n_sg_ap_transport["ap_transport"]
        n_include_ithaca_ap_transport_noise_datagram_link_h["noise_datagram_link.h"]:::c24
        n_include_ithaca_ap_transport_udp_link_h["udp_link.h"]:::c24
        n_src_ap_transport_link_runner_cpp["link_runner.cpp"]:::c24
        n_src_ap_transport_noise_datagram_link_cpp["noise_datagram_link.cpp"]:::c24
        n_src_ap_transport_proxy_tunnel_cpp["proxy_tunnel.cpp"]:::c24
        n_src_ap_transport_proxy_tunnel_h["proxy_tunnel.h"]:::c24
        n_src_ap_transport_secure_socket_cpp["secure_socket.cpp"]:::c24
        n_src_ap_transport_secure_socket_h["secure_socket.h"]:::c24
        n_src_ap_transport_udp_link_cpp["udp_link.cpp"]:::c24
        n_src_ap_transport_websocket_link_cpp["websocket_link.cpp"]:::c24
    end
    subgraph n_sg_ap_transport_tests["ap_transport-tests"]
        n_tests_ap_transport_test_noise_datagram_link_cpp["test_noise_datagram_link.cpp"]:::c25
        n_tests_ap_transport_test_proxy_tunnel_cpp["test_proxy_tunnel.cpp"]:::c25
        n_tests_ap_transport_test_secure_socket_cpp["test_secure_socket.cpp"]:::c25
        n_tests_ap_transport_test_udp_link_cpp["test_udp_link.cpp"]:::c25
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_net_tests["net-tests"]
        n_tests_net_example_net_cpp["example_net.cpp"]:::c78
        n_tests_net_test_listen_error_cpp["test_listen_error.cpp"]:::c78
        n_tests_net_test_punch_cpp["test_punch.cpp"]:::c78
        n_tests_net_test_route_cpp["test_route.cpp"]:::c78
        n_tests_net_test_socket_cpp["test_socket.cpp"]:::c78
        n_tests_net_test_system_proxy_cpp["test_system_proxy.cpp"]:::c78
    end
    n_include_ithaca_ap_device_punch_h --> n_include_ithaca_net_punch_h
    n_include_ithaca_ap_device_route_share_h --> n_include_ithaca_net_route_h
    n_include_ithaca_ap_transport_noise_datagram_link_h --> n_include_ithaca_net_punch_h
    n_include_ithaca_ap_transport_udp_link_h --> n_include_ithaca_net_punch_h
    n_include_ithaca_net_punch_h --> n_include_ithaca_core_result_h
    n_include_ithaca_net_route_h --> n_include_ithaca_core_result_h
    n_include_ithaca_net_socket_h --> n_include_ithaca_core_result_h
    n_include_ithaca_net_system_proxy_h --> n_include_ithaca_core_result_h
    n_include_ithaca_net_system_proxy_h --> n_include_ithaca_net_socket_h
    n_src_ap_device_candidates_h --> n_include_ithaca_net_punch_h
    n_src_ap_device_candidates_h --> n_include_ithaca_net_system_proxy_h
    n_src_ap_device_device_cpp --> n_include_ithaca_net_system_proxy_h
    n_src_ap_device_punch_cpp --> n_include_ithaca_net_punch_h
    n_src_ap_device_route_share_cpp --> n_include_ithaca_net_route_h
    n_src_ap_local_ui_http_server_cpp --> n_include_ithaca_net_socket_h
    n_src_ap_transport_link_runner_cpp --> n_include_ithaca_net_socket_h
    n_src_ap_transport_noise_datagram_link_cpp --> n_include_ithaca_net_socket_h
    n_src_ap_transport_proxy_tunnel_cpp --> n_include_ithaca_net_socket_h
    n_src_ap_transport_proxy_tunnel_cpp --> n_include_ithaca_net_system_proxy_h
    n_src_ap_transport_proxy_tunnel_h --> n_include_ithaca_net_socket_h
    n_src_ap_transport_proxy_tunnel_h --> n_include_ithaca_net_system_proxy_h
    n_src_ap_transport_secure_socket_cpp --> n_include_ithaca_net_system_proxy_h
    n_src_ap_transport_secure_socket_h --> n_include_ithaca_net_socket_h
    n_src_ap_transport_udp_link_cpp --> n_include_ithaca_net_socket_h
    n_src_ap_transport_websocket_link_cpp --> n_include_ithaca_net_socket_h
    n_src_net_punch_cpp --> n_include_ithaca_core_result_h
    n_src_net_punch_cpp --> n_include_ithaca_net_punch_h
    n_src_net_punch_cpp --> n_include_ithaca_net_socket_h
    n_src_net_route_cpp --> n_include_ithaca_core_result_h
    n_src_net_route_cpp --> n_include_ithaca_net_route_h
    n_src_net_socket_cpp --> n_include_ithaca_net_socket_h
    n_src_net_system_proxy_cpp --> n_include_ithaca_core_result_h
    n_src_net_system_proxy_cpp --> n_include_ithaca_net_socket_h
    n_src_net_system_proxy_cpp --> n_include_ithaca_net_system_proxy_h
    n_tests_ap_local_ui_test_http_server_cpp --> n_include_ithaca_net_socket_h
    n_tests_ap_network_test_connections_cpp --> n_include_ithaca_net_punch_h
    n_tests_ap_network_test_websocket_link_cpp --> n_include_ithaca_net_socket_h
    n_tests_ap_transport_test_noise_datagram_link_cpp --> n_include_ithaca_net_punch_h
    n_tests_ap_transport_test_proxy_tunnel_cpp --> n_include_ithaca_net_socket_h
    n_tests_ap_transport_test_proxy_tunnel_cpp --> n_include_ithaca_net_system_proxy_h
    n_tests_ap_transport_test_secure_socket_cpp --> n_include_ithaca_net_socket_h
    n_tests_ap_transport_test_udp_link_cpp --> n_include_ithaca_net_punch_h
    n_tests_net_example_net_cpp --> n_include_ithaca_net_socket_h
    n_tests_net_test_listen_error_cpp --> n_include_ithaca_net_socket_h
    n_tests_net_test_punch_cpp --> n_include_ithaca_net_punch_h
    n_tests_net_test_route_cpp --> n_include_ithaca_net_route_h
    n_tests_net_test_socket_cpp --> n_include_ithaca_net_socket_h
    n_tests_net_test_system_proxy_cpp --> n_include_ithaca_net_system_proxy_h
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
| `include/ithaca/net/punch.h` | Zkouska prime cesty UDP: mistni adresy, vnejsi adresa (STUN) a vzajemne oslovovani s overenim. | core | any | `Endpoint`, `isAllowedPeerCandidate()`, `PunchOptions`, `PunchResult`, `UdpProbe`, `localPort()`, `localCandidates()`, `stunMapped()`, `punch()`, `sendDatagram()`, `receiveDatagram()` |
| `include/ithaca/net/route.h` | Mereni cesty k pocitaci (skoky po routerech, jako tracert) bez prav spravce a jmeno k adrese. | core | any | `RouteHop`, `Route`, `RouteOptions`, `traceRoute()`, `addressText()`, `reverseName()` |
| `include/ithaca/net/socket.h` | Sokety TCP nad Winsock a BSD sokety: spojeni podle jmena s casovou mezi, neblokujici cteni a zapis, cekani s budikem, naslouchani, par spojenych soketu. | core | any | `IoStatus`, `IoResult`, `Waker`, `create()`, `wake()`, `reset()`, `wait()`, `WaitResult`, `ConnectOptions`, `TcpSocket`, `pair()`, `send()`, `receive()`, `shutdownSend()`, `close()`, `release()`, `ListenError`, `listenErrorFromSystem()`, `ListenOptions`, `TcpListener`, `listen()`, `accept()` |
| `include/ithaca/net/system_proxy.h` | Volba HTTP proxy pro cil host:port: nastaveni programu, promenne prostredi, nastaveni Windows (rucni, PAC, WPAD). | core | any | `ProxyStep`, `isProxyHostValid()`, `isLoopbackHost()`, `parseProxySetting()`, `parseProxyList()`, `proxyBypassed()`, `environmentProxy()`, `forgetProxies()` |
| `src/net/punch.cpp` | Zkouska prime cesty UDP: soket IPv4, dotaz STUN a vymena zkusebnich paketu. | core | any | `startNetwork()`, `clearSocketError()`, `toSystem()`, `fromSystem()`, `sendTo()`, `receiveFrom()`, `constantTimeEqualBytes()`, `fillSystemRandom()`, `isAllowedPeerCandidate()`, `Endpoint::text()`, `UdpProbe::close()`, `UdpProbe::open()`, `UdpProbe::localCandidates()`, `UdpProbe::stunMapped()`, `makeError()`, `UdpProbe::punch()`, `UdpProbe::sendDatagram()`, `UdpProbe::receiveDatagram()`, `receiveWithDeadline()` |
| `src/net/route.cpp` | Mereni cesty: spolecna smycka po skocich a jeden pokus pro Windows (IcmpSendEcho), Linux (IP_RECVERR) a macOS (SOCK_DGRAM ICMP). | core | any | `Target`, `Reply`, `startNetwork()`, `bytesOf()`, `resolve()`, `Prober`, `probe()`, `classify()`, `Prober()`, `wait()`, `icmpChecksum()`, `isLoopback()`, `traceRoute()`, `makeError()`, `prober()`, `addressText()`, `reverseName()` |
| `src/net/socket.cpp` | Implementace soketu TCP, budiku a naslouchani nad Winsock (Windows) a BSD sokety (Linux, macOS). | – | any | `platformReady()`, `pinModule()`, `setNonBlocking()`, `openSocket()`, `WSASocketW()`, `acceptRetry()`, `handleOf()`, `errorNumberText()`, `setOption()`, `prepareSocket()`, `addressText()`, `remainingMs()`, `waitOn()`, `AddressList`, `ResolveState`, `lock()`, `Attempt`, `connectOne()`, `Waker::create()`, `waker()`, `Waker::wake()`, `Waker::reset()`, `Waker::wait()`, `TcpSocket::connect()`, `makeError()`, `TcpSocket::send()`, `TcpSocket::receive()`, `TcpSocket::wait()`, `TcpSocket::shutdownSend()`, `TcpSocket::release()`, `TcpSocket::pair()`, `TcpSocket::close()`, `TcpListener::listen()`, `listenErrorFromSystem()`, `TcpListener::accept()`, `TcpListener::close()` |
| `src/net/system_proxy.cpp` | Volba HTTP proxy: rozbor seznamu a vyjimek, promenne prostredi, WinHTTP, pamet vysledku. | core | any | `lower()`, `result()`, `trim()`, `split()`, `splitHostPort()`, `ProxyStep::text()`, `isProxyHostValid()`, `isLoopbackHost()`, `parseProxySetting()`, `parseProxyList()`, `wildcard()`, `proxyBypassed()`, `environmentProxy()`, `Found`, `narrow()`, `widen()`, `freeGlobal()`, `fromScript()`, `fromSystem()`, `Lookup`, `Cache`, `cache()`, `pinModule()`, `lock()`, `forgetProxies()` |
