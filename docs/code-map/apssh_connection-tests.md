# Mapa kódu – ithaca-lib: `apssh_connection-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_connection_tests["apssh_connection-tests"]
        n_tests_apssh_connection_test_state_order_cpp["<b>test_state_order.cpp</b><br/>onceOpener()<br/>World<br/>info()"]:::c11
        n_tests_apssh_network_network_test_util_h["<b>network_test_util.h</b><br/>environment()<br/>port()<br/>server()<br/>readFile()<br/>file()<br/>Bytes()<br/>testTrust()<br/>testOptions()<br/>… +3"]:::c11
        n_tests_apssh_network_test_connections_cpp["<b>test_connections.cpp</b><br/>BackendRelay<br/>BackendRelay()<br/>addSlot()<br/>dropAll()<br/>byeAll()<br/>online()<br/>failures()<br/>Slot<br/>… +18"]:::c11
        n_tests_apssh_network_test_websocket_link_cpp["<b>test_websocket_link.cpp</b><br/>transport::openWebSocketLink()<br/>std::move()<br/>checkClosed()"]:::c11
    end
    subgraph n_sg_apssh_connection["apssh_connection"]
        n_include_ithaca_apssh_connection_compat_h["compat.h"]:::c10
        n_include_ithaca_apssh_connection_control_connection_h["control_connection.h"]:::c10
        n_include_ithaca_apssh_connection_session_connection_h["session_connection.h"]:::c10
    end
    subgraph n_sg_apssh_control["apssh_control"]
        n_include_ithaca_apssh_control_control_server_h["control_server.h"]:::c12
    end
    subgraph n_sg_apssh_transport["apssh_transport"]
        n_include_ithaca_apssh_transport_http_client_h["http_client.h"]:::c28
        n_include_ithaca_apssh_transport_link_h["link.h"]:::c28
        n_include_ithaca_apssh_transport_link_runner_h["link_runner.h"]:::c28
        n_include_ithaca_apssh_transport_memory_link_h["memory_link.h"]:::c28
        n_include_ithaca_apssh_transport_relay_address_h["relay_address.h"]:::c28
        n_include_ithaca_apssh_transport_transport_options_h["transport_options.h"]:::c28
        n_include_ithaca_apssh_transport_websocket_link_h["websocket_link.h"]:::c28
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_tls_h["tls.h"]:::c41
    end
    subgraph n_sg_net["net"]
        n_include_ithaca_net_socket_h["socket.h"]:::c56
    end
    n_tests_apssh_connection_test_state_order_cpp --> n_include_ithaca_apssh_connection_control_connection_h
    n_tests_apssh_connection_test_state_order_cpp --> n_include_ithaca_apssh_connection_session_connection_h
    n_tests_apssh_connection_test_state_order_cpp --> n_include_ithaca_apssh_control_control_server_h
    n_tests_apssh_connection_test_state_order_cpp --> n_include_ithaca_apssh_transport_link_runner_h
    n_tests_apssh_connection_test_state_order_cpp --> n_include_ithaca_apssh_transport_memory_link_h
    n_tests_apssh_network_network_test_util_h --> n_include_ithaca_apssh_transport_link_h
    n_tests_apssh_network_network_test_util_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_tests_apssh_network_network_test_util_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_tests_apssh_network_network_test_util_h --> n_include_ithaca_crypto_tls_h
    n_tests_apssh_network_test_connections_cpp --> n_include_ithaca_apssh_connection_control_connection_h
    n_tests_apssh_network_test_connections_cpp --> n_include_ithaca_apssh_connection_session_connection_h
    n_tests_apssh_network_test_connections_cpp --> n_include_ithaca_apssh_control_control_server_h
    n_tests_apssh_network_test_connections_cpp --> n_include_ithaca_apssh_transport_link_runner_h
    n_tests_apssh_network_test_connections_cpp --> n_include_ithaca_apssh_transport_websocket_link_h
    n_tests_apssh_network_test_connections_cpp --> n_tests_apssh_network_network_test_util_h
    n_tests_apssh_network_test_websocket_link_cpp --> n_include_ithaca_apssh_connection_compat_h
    n_tests_apssh_network_test_websocket_link_cpp --> n_include_ithaca_apssh_transport_http_client_h
    n_tests_apssh_network_test_websocket_link_cpp --> n_include_ithaca_apssh_transport_websocket_link_h
    n_tests_apssh_network_test_websocket_link_cpp --> n_include_ithaca_net_socket_h
    n_tests_apssh_network_test_websocket_link_cpp --> n_tests_apssh_network_network_test_util_h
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
| `tests/apssh/connection/test_state_order.cpp` | Test zaruky "stav drive nez udalost": po precteni udalosti ControlConnection i SessionConnection uz state() nese zmenu, kterou udalost hlasi - nad trubkou v pameti, protistranu krok po kroku vede vlakno testu. | apssh_control, apssh_transport, apssh_connection | – | `onceOpener()`, `World`, `info()` |
| `tests/apssh/network/network_test_util.h` | Pomocnici sitovych testu apssh: porty testovaciho serveru z promennych prostredi, duvera v testovaci korenovy certifikat, volby transportu, cekani na zpravu linky. | crypto, apssh_transport | – | `environment()`, `port()`, `server()`, `readFile()`, `file()`, `Bytes()`, `testTrust()`, `testOptions()`, `pattern()`, `data()`, `nextEvent()` |
| `tests/apssh/network/test_connections.cpp` | Sitovy test ridiciho spojeni a relace: ControlConnection proti ControlServer knihovny za testovacim serverem TLS + WebSocket, vypadek a nove spojeni, konec bez opakovani, relace dvou zarizeni pres hloupou datovou nohu, kody 4001 a 4002. | apssh_control, apssh_transport, apssh_connection | – | `BackendRelay`, `BackendRelay()`, `addSlot()`, `dropAll()`, `byeAll()`, `online()`, `failures()`, `Slot`, `call()`, `fail()`, `run()`, `handle()`, `Device`, `logged()`, `World`, `device()`, `config()`, `pick()`, `constexpr()`, `waitFor()`, `namesOf()`, `SessionLog`, `find()`, `names()`, `collectUntil()`, `relay()` |
| `tests/apssh/network/test_websocket_link.cpp` | Sitovy test klienta WebSocketu pres TLS proti testovacimu serveru na 127.0.0.1: prenos, fragmenty, ping/pong, kody zavreni, overeni certifikatu, casove meze, odpovedi HTTP, klient HTTP a compat. | net, apssh_transport, apssh_connection | – | `transport::openWebSocketLink()`, `std::move()`, `checkClosed()` |
