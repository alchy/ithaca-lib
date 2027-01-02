# Mapa kódu – ithaca-lib: `ap_transport-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_transport_tests["ap_transport-tests"]
        n_tests_ap_transport_run_with_test_server_py["<b>run_with_test_server.py</b><br/>main()"]:::c25
        n_tests_ap_transport_test_link_runner_cpp["<b>test_link_runner.cpp</b><br/>RecordingHandler<br/>linkConnectFailed()<br/>linkOpened()<br/>linkMessage()<br/>takeOutput()<br/>tick()<br/>stopRequested()<br/>linkClosed()<br/>… +7"]:::c25
        n_tests_ap_transport_test_noise_datagram_link_cpp["<b>test_noise_datagram_link.cpp</b><br/>openSocket()<br/>makeSessionId()<br/>makeSecret()<br/>too_short()<br/>too_long()<br/>junk()<br/>video()"]:::c25
        n_tests_ap_transport_test_proxy_tunnel_cpp["<b>test_proxy_tunnel.cpp</b><br/>readRequest()<br/>reply()<br/>FakeProxy<br/>FakeProxy()<br/>step()"]:::c25
        n_tests_ap_transport_test_relay_address_cpp["<b>test_relay_address.cpp</b>"]:::c25
        n_tests_ap_transport_test_secure_socket_cpp["<b>test_secure_socket.cpp</b>"]:::c25
        n_tests_ap_transport_test_transport_options_cpp["<b>test_transport_options.cpp</b><br/>testTrust()<br/>file()<br/>pem()<br/>sample()<br/>checkSame()<br/>copied()<br/>moved()"]:::c25
        n_tests_ap_transport_test_udp_link_cpp["<b>test_udp_link.cpp</b><br/>socket()<br/>Lossy<br/>run()<br/>DelayLine<br/>Pair<br/>Pair()<br/>pump()<br/>done()<br/>… +6"]:::c25
        n_tests_ap_transport_test_websocket_codec_cpp["<b>test_websocket_codec.cpp</b><br/>serverFrame()<br/>parseAll()<br/>parser()<br/>checkViolation()<br/>two()<br/>part1()<br/>part2()"]:::c25
        n_tests_ap_transport_tls_test_server_py["<b>tls_test_server.py</b><br/>_service_key()<br/>trace()<br/>frame()<br/>close_frame()<br/>WebSocket<br/>send()<br/>send_binary()<br/>abort()<br/>… +6"]:::c25
    end
    subgraph n_sg_ap_python_tests["ap-python-tests"]
        n_python_tests_ap_api_device_relay_py["device_relay.py"]:::c1
        n_python_tests_ap_api_test_network_py["test_network.py"]:::c1
    end
    subgraph n_sg_ap_transport["ap_transport"]
        n_include_ithaca_ap_transport_link_h["link.h"]:::c24
        n_include_ithaca_ap_transport_link_runner_h["link_runner.h"]:::c24
        n_include_ithaca_ap_transport_memory_link_h["memory_link.h"]:::c24
        n_include_ithaca_ap_transport_noise_datagram_link_h["noise_datagram_link.h"]:::c24
        n_include_ithaca_ap_transport_relay_address_h["relay_address.h"]:::c24
        n_include_ithaca_ap_transport_transport_options_h["transport_options.h"]:::c24
        n_include_ithaca_ap_transport_udp_link_h["udp_link.h"]:::c24
        n_include_ithaca_ap_transport_websocket_codec_h["websocket_codec.h"]:::c24
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_hash_h["hash.h"]:::c52
    end
    subgraph n_sg_net["net"]
        n_include_ithaca_net_punch_h["punch.h"]:::c77
        n_include_ithaca_net_socket_h["socket.h"]:::c77
        n_include_ithaca_net_system_proxy_h["system_proxy.h"]:::c77
    end
    n_python_tests_ap_api_device_relay_py --> n_tests_ap_transport_tls_test_server_py
    n_python_tests_ap_api_test_network_py --> n_tests_ap_transport_tls_test_server_py
    n_tests_ap_transport_run_with_test_server_py --> n_tests_ap_transport_tls_test_server_py
    n_tests_ap_transport_test_link_runner_cpp --> n_include_ithaca_ap_transport_link_runner_h
    n_tests_ap_transport_test_link_runner_cpp --> n_include_ithaca_ap_transport_memory_link_h
    n_tests_ap_transport_test_noise_datagram_link_cpp --> n_include_ithaca_ap_transport_noise_datagram_link_h
    n_tests_ap_transport_test_noise_datagram_link_cpp --> n_include_ithaca_core_result_h
    n_tests_ap_transport_test_noise_datagram_link_cpp --> n_include_ithaca_net_punch_h
    n_tests_ap_transport_test_proxy_tunnel_cpp --> n_include_ithaca_core_result_h
    n_tests_ap_transport_test_proxy_tunnel_cpp --> n_include_ithaca_net_socket_h
    n_tests_ap_transport_test_proxy_tunnel_cpp --> n_include_ithaca_net_system_proxy_h
    n_tests_ap_transport_test_relay_address_cpp --> n_include_ithaca_ap_transport_link_h
    n_tests_ap_transport_test_relay_address_cpp --> n_include_ithaca_ap_transport_relay_address_h
    n_tests_ap_transport_test_secure_socket_cpp --> n_include_ithaca_core_result_h
    n_tests_ap_transport_test_secure_socket_cpp --> n_include_ithaca_net_socket_h
    n_tests_ap_transport_test_transport_options_cpp --> n_include_ithaca_ap_transport_transport_options_h
    n_tests_ap_transport_test_udp_link_cpp --> n_include_ithaca_ap_transport_udp_link_h
    n_tests_ap_transport_test_udp_link_cpp --> n_include_ithaca_core_result_h
    n_tests_ap_transport_test_udp_link_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_ap_transport_test_udp_link_cpp --> n_include_ithaca_net_punch_h
    n_tests_ap_transport_test_websocket_codec_cpp --> n_include_ithaca_ap_transport_link_h
    n_tests_ap_transport_test_websocket_codec_cpp --> n_include_ithaca_ap_transport_websocket_codec_h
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
| `tests/ap/transport/run_with_test_server.py` | Spusti testovaci server TLS + WebSocket a pod nim zadany testovaci program; porty mu preda v promennych prostredi. | – | main | `main()` |
| `tests/ap/transport/test_link_runner.cpp` | Test trubky v pameti a vlakna spojeni LinkRunner bez site: prenos zprav, konec linky, ulohy z jineho vlakna, casovac, opakovani pokusu s rostouci prodlevou, zastaveni. | ap_transport | – | `RecordingHandler`, `linkConnectFailed()`, `linkOpened()`, `linkMessage()`, `takeOutput()`, `tick()`, `stopRequested()`, `linkClosed()`, `retryScheduled()`, `waitForCount()`, `log()`, `note()`, `nextEvent()`, `runner()`, `failover()` |
| `tests/ap/transport/test_noise_datagram_link.cpp` | Testy DatagramCipher a NoiseDatagramLink: 0-RTT HKDF, AEAD, 64paketove anti-replay okno, out-of-order, falsovani, MTU, loopback UDP a kontrola from == peer_. | ap_transport, net, core | test | `openSocket()`, `makeSessionId()`, `makeSecret()`, `too_short()`, `too_long()`, `junk()`, `video()` |
| `tests/ap/transport/test_proxy_tunnel.cpp` | CONNECT proti zkusebni proxy v procesu: tunel, Basic, odmitnuti, prvni kolo NTLM, vadne a mlcici odpovedi. | net, core | test | `readRequest()`, `reply()`, `FakeProxy`, `FakeProxy()`, `step()` |
| `tests/ap/transport/test_relay_address.cpp` | Test adresy relay: rozbor jmena, adresy a portu, hlavicka Host, cesta datove nohy a jmena vyctu podle katalogu logu. | ap_transport | – | – |
| `tests/ap/transport/test_secure_socket.cpp` | Unit testy rozboru DoH A/AAAA JSON odpovedi, rozliseni verejnych DNS jmen a connect_host pres proxy v SecureSocket. | net, core | test | – |
| `tests/ap/transport/test_transport_options.cpp` | TransportOptions: zustava agregatem; kopie, presun a prirazeni zachovaji vsechna pole; wipeProxyPassword vynuluje cely buffer hesla. | ap_transport, crypto | – | `testTrust()`, `file()`, `pem()`, `sample()`, `checkSame()`, `copied()`, `moved()` |
| `tests/ap/transport/test_udp_link.cpp` | Linka po UDP: prenos pres ztraty, prehazeni a duplicity, cizi datagramy, zavreni z obou stran, ticho, mereni propustnosti (loopback, zpozdeni, omezena linka) a ceny znacky datagramu. | ap_transport, net, core, crypto | test | `socket()`, `Lossy`, `run()`, `DelayLine`, `Pair`, `Pair()`, `pump()`, `done()`, `pattern()`, `out()`, `isClosed()`, `pair()`, `junk()`, `echoThroughput()` |
| `tests/ap/transport/test_websocket_codec.cpp` | Test kodeku WebSocketu bez site: klic a Accept podle RFC 6455, stavba maskovanych ramcu, rozbor ramcu serveru vcetne fragmentu a vsech poruseni protokolu, hlavicka HTTP. | ap_transport | – | `serverFrame()`, `parseAll()`, `parser()`, `checkViolation()`, `two()`, `part1()`, `part2()` |
| `tests/ap/transport/tls_test_server.py` | Testovaci server TLS + WebSocket + HTTP na 127.0.0.1 jen ze standardni knihovny Pythonu: protistrana sitovych testu transportu a spojeni ap. | – | any | `_service_key()`, `trace()`, `frame()`, `close_frame()`, `WebSocket`, `send()`, `send_binary()`, `abort()`, `_unmask()`, `Rendezvous`, `TestServer`, `start_in_thread()`, `run()`, `environment()` |
