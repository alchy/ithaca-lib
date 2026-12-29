# Mapa kódu – ithaca-lib: `ap_connection-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_connection_tests["ap_connection-tests"]
        n_tests_ap_connection_test_dns_pin_cpp["<b>test_dns_pin.cpp</b><br/>sampleKey()<br/>readTlsFixture()<br/>file()<br/>zero_hex()"]:::c8
        n_tests_ap_connection_test_own_name_cpp["<b>test_own_name.cpp</b><br/>queueOpener()<br/>MemoryRelay<br/>step()<br/>helloThrough()<br/>infoOf()<br/>waitUntil()<br/>relay_a()<br/>relay_b()"]:::c8
        n_tests_ap_connection_test_state_order_cpp["<b>test_state_order.cpp</b><br/>onceOpener()<br/>World<br/>info()"]:::c8
        n_tests_ap_network_network_test_util_h["<b>network_test_util.h</b><br/>environment()<br/>port()<br/>server()<br/>readFile()<br/>file()<br/>Bytes()<br/>testTrust()<br/>testOptions()<br/>… +3"]:::c8
        n_tests_ap_network_test_connections_cpp["<b>test_connections.cpp</b><br/>BackendRelay<br/>BackendRelay()<br/>addSlot()<br/>dropAll()<br/>byeAll()<br/>online()<br/>failures()<br/>Slot<br/>… +18"]:::c8
        n_tests_ap_network_test_dns_pin_doh_cpp["<b>test_dns_pin_doh.cpp</b>"]:::c8
        n_tests_ap_network_test_websocket_link_cpp["<b>test_websocket_link.cpp</b><br/>transport::openWebSocketLink()<br/>std::move()<br/>checkClosed()"]:::c8
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_text_h["text.h"]:::c5
    end
    subgraph n_sg_ap_connection["ap_connection"]
        n_include_ithaca_ap_connection_compat_h["compat.h"]:::c7
        n_include_ithaca_ap_connection_control_connection_h["control_connection.h"]:::c7
        n_include_ithaca_ap_connection_dns_pin_h["dns_pin.h"]:::c7
        n_include_ithaca_ap_connection_session_connection_h["session_connection.h"]:::c7
        n_src_ap_connection_dns_pin_internal_h["dns_pin_internal.h"]:::c7
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_control_server_h["control_server.h"]:::c9
    end
    subgraph n_sg_ap_device_tests["ap_device-tests"]
        n_tests_ap_network_test_device_dns_pin_cpp["test_device_dns_pin.cpp"]:::c12
        n_tests_ap_network_test_device_network_cpp["test_device_network.cpp"]:::c12
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
    end
    subgraph n_sg_ap_transport["ap_transport"]
        n_include_ithaca_ap_transport_http_client_h["http_client.h"]:::c24
        n_include_ithaca_ap_transport_link_h["link.h"]:::c24
        n_include_ithaca_ap_transport_link_runner_h["link_runner.h"]:::c24
        n_include_ithaca_ap_transport_memory_link_h["memory_link.h"]:::c24
        n_include_ithaca_ap_transport_relay_address_h["relay_address.h"]:::c24
        n_include_ithaca_ap_transport_transport_options_h["transport_options.h"]:::c24
        n_include_ithaca_ap_transport_udp_link_h["udp_link.h"]:::c24
        n_include_ithaca_ap_transport_websocket_link_h["websocket_link.h"]:::c24
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_tls_h["tls.h"]:::c52
    end
    subgraph n_sg_net["net"]
        n_include_ithaca_net_punch_h["punch.h"]:::c77
        n_include_ithaca_net_socket_h["socket.h"]:::c77
    end
    n_tests_ap_connection_test_dns_pin_cpp --> n_include_ithaca_ap_codec_text_h
    n_tests_ap_connection_test_dns_pin_cpp --> n_include_ithaca_ap_connection_dns_pin_h
    n_tests_ap_connection_test_dns_pin_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_connection_test_dns_pin_cpp --> n_include_ithaca_ap_transport_transport_options_h
    n_tests_ap_connection_test_dns_pin_cpp --> n_include_ithaca_crypto_tls_h
    n_tests_ap_connection_test_own_name_cpp --> n_include_ithaca_ap_connection_control_connection_h
    n_tests_ap_connection_test_own_name_cpp --> n_include_ithaca_ap_control_control_server_h
    n_tests_ap_connection_test_own_name_cpp --> n_include_ithaca_ap_transport_link_runner_h
    n_tests_ap_connection_test_own_name_cpp --> n_include_ithaca_ap_transport_memory_link_h
    n_tests_ap_connection_test_state_order_cpp --> n_include_ithaca_ap_connection_control_connection_h
    n_tests_ap_connection_test_state_order_cpp --> n_include_ithaca_ap_connection_session_connection_h
    n_tests_ap_connection_test_state_order_cpp --> n_include_ithaca_ap_control_control_server_h
    n_tests_ap_connection_test_state_order_cpp --> n_include_ithaca_ap_transport_link_runner_h
    n_tests_ap_connection_test_state_order_cpp --> n_include_ithaca_ap_transport_memory_link_h
    n_tests_ap_network_network_test_util_h --> n_include_ithaca_ap_transport_link_h
    n_tests_ap_network_network_test_util_h --> n_include_ithaca_ap_transport_relay_address_h
    n_tests_ap_network_network_test_util_h --> n_include_ithaca_ap_transport_transport_options_h
    n_tests_ap_network_network_test_util_h --> n_include_ithaca_crypto_tls_h
    n_tests_ap_network_test_connections_cpp --> n_include_ithaca_ap_connection_control_connection_h
    n_tests_ap_network_test_connections_cpp --> n_include_ithaca_ap_connection_session_connection_h
    n_tests_ap_network_test_connections_cpp --> n_include_ithaca_ap_control_control_server_h
    n_tests_ap_network_test_connections_cpp --> n_include_ithaca_ap_transport_link_runner_h
    n_tests_ap_network_test_connections_cpp --> n_include_ithaca_ap_transport_udp_link_h
    n_tests_ap_network_test_connections_cpp --> n_include_ithaca_ap_transport_websocket_link_h
    n_tests_ap_network_test_connections_cpp --> n_include_ithaca_net_punch_h
    n_tests_ap_network_test_connections_cpp --> n_tests_ap_network_network_test_util_h
    n_tests_ap_network_test_device_dns_pin_cpp --> n_tests_ap_network_network_test_util_h
    n_tests_ap_network_test_device_network_cpp --> n_tests_ap_network_network_test_util_h
    n_tests_ap_network_test_dns_pin_doh_cpp --> n_include_ithaca_ap_connection_dns_pin_h
    n_tests_ap_network_test_dns_pin_doh_cpp --> n_src_ap_connection_dns_pin_internal_h
    n_tests_ap_network_test_dns_pin_doh_cpp --> n_tests_ap_network_network_test_util_h
    n_tests_ap_network_test_websocket_link_cpp --> n_include_ithaca_ap_connection_compat_h
    n_tests_ap_network_test_websocket_link_cpp --> n_include_ithaca_ap_transport_http_client_h
    n_tests_ap_network_test_websocket_link_cpp --> n_include_ithaca_ap_transport_websocket_link_h
    n_tests_ap_network_test_websocket_link_cpp --> n_include_ithaca_net_socket_h
    n_tests_ap_network_test_websocket_link_cpp --> n_tests_ap_network_network_test_util_h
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
| `tests/ap/connection/test_dns_pin.cpp` | Unit testy modulu dns_pin: rozbor DNS TXT v=ap1 (uvozovky, vice segmentu, SPF, nulovy klic, podvrzeny fp), isPublicDnsHostname, DoH JSON odpovedi a SkippedLocal. | crypto, ap_codec, ap_secure, ap_transport, ap_connection | – | `sampleKey()`, `readTlsFixture()`, `file()`, `zero_hex()` |
| `tests/ap/connection/test_own_name.cpp` | Test ControlConnection::setOwnDeviceName: jmeno zadane, kdyz automat neexistuje (ceka se na dalsi pokus o spojeni), overi format a ucet a ponese ho prvni hello dalsiho spojeni - nad trubkou v pameti. | ap_control, ap_transport, ap_connection | – | `queueOpener()`, `MemoryRelay`, `step()`, `helloThrough()`, `infoOf()`, `waitUntil()`, `relay_a()`, `relay_b()` |
| `tests/ap/connection/test_state_order.cpp` | Test zaruky "stav drive nez udalost": po precteni udalosti ControlConnection i SessionConnection uz state() nese zmenu, kterou udalost hlasi - nad trubkou v pameti, protistranu krok po kroku vede vlakno testu. | ap_control, ap_transport, ap_connection | – | `onceOpener()`, `World`, `info()` |
| `tests/ap/network/network_test_util.h` | Pomocnici sitovych testu ap: porty testovaciho serveru z promennych prostredi, duvera v testovaci korenovy certifikat, volby transportu, cekani na zpravu linky. | crypto, ap_transport | – | `environment()`, `port()`, `server()`, `readFile()`, `file()`, `Bytes()`, `testTrust()`, `testOptions()`, `pattern()`, `data()`, `nextEvent()` |
| `tests/ap/network/test_connections.cpp` | Sitovy test ridiciho spojeni a relace: ControlConnection proti ControlServer knihovny za testovacim serverem TLS + WebSocket, vypadek a nove spojeni, konec bez opakovani, relace dvou zarizeni pres hloupou datovou nohu, kody 4001 a 4002, propustnost relace nad primou linkou UDP. | ap_control, ap_transport, ap_connection, net | – | `BackendRelay`, `BackendRelay()`, `addSlot()`, `dropAll()`, `byeAll()`, `online()`, `failures()`, `Slot`, `call()`, `fail()`, `run()`, `handle()`, `Device`, `logged()`, `World`, `device()`, `config()`, `pick()`, `constexpr()`, `waitFor()`, `namesOf()`, `SessionLog`, `find()`, `names()`, `collectUntil()`, `relay()` |
| `tests/ap/network/test_dns_pin_doh.cpp` | Sitovy test dotazu DoH na pin DNS TXT proti testovacimu serveru: posila se Accept application/dns-json (Cloudflare jiny odmita), duvod selhani prvniho resolveru zustane v detailu. | ap_connection | – | – |
| `tests/ap/network/test_websocket_link.cpp` | Sitovy test klienta WebSocketu pres TLS proti testovacimu serveru na 127.0.0.1: prenos, fragmenty, ping/pong, kody zavreni, overeni certifikatu, casove meze, odpovedi HTTP, klient HTTP a compat. | net, ap_transport, ap_connection | – | `transport::openWebSocketLink()`, `std::move()`, `checkClosed()` |
