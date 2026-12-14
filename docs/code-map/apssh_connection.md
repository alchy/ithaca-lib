# Mapa kódu – ithaca-lib: `apssh_connection`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_connection["apssh_connection"]
        n_include_ithaca_apssh_connection_compat_h["<b>compat.h</b><br/>Compat"]:::c10
        n_include_ithaca_apssh_connection_control_connection_h["<b>control_connection.h</b><br/>controlConnectionEventName()<br/>ControlConnection<br/>Config<br/>State<br/>open()<br/>waitEvents()<br/>state()<br/>startRegistration()<br/>… +38"]:::c10
        n_include_ithaca_apssh_connection_link_events_h["<b>link_events.h</b><br/>LinkConnecting<br/>LinkOpened<br/>LinkConnectFailed<br/>LinkDisconnected<br/>RetryScheduled"]:::c10
        n_include_ithaca_apssh_connection_session_connection_h["<b>session_connection.h</b><br/>sessionConnectionEventName()<br/>SessionConnection<br/>Config<br/>State<br/>Batch<br/>open()<br/>wait()<br/>send()<br/>… +20"]:::c10
        n_src_apssh_connection_compat_cpp["<b>compat.cpp</b><br/>validVersion()<br/>decodeBase64()"]:::c10
        n_src_apssh_connection_control_connection_cpp["<b>control_connection.cpp</b><br/>reasonOf()<br/>Overloaded<br/>controlConnectionEventName()<br/>ControlConnection::open()<br/>connection()<br/>ControlConnection::close()<br/>ControlConnection::reconnectNow()<br/>ControlConnection::waitEvents()<br/>… +38"]:::c10
        n_src_apssh_connection_session_connection_cpp["<b>session_connection.cpp</b><br/>reasonOf()<br/>Overloaded<br/>sessionConnectionEventName()<br/>SessionConnection::open()<br/>connection()<br/>SessionConnection::close()<br/>SessionConnection::wait()<br/>SessionConnection::state()<br/>… +18"]:::c10
    end
    subgraph n_sg_apssh_c["apssh_c"]
        n_src_apssh_c_api_apssh_c_connection_cpp["apssh_c_connection.cpp"]:::c4
        n_src_apssh_c_api_c_api_support_h["c_api_support.h"]:::c4
    end
    subgraph n_sg_apssh_connection_tests["apssh_connection-tests"]
        n_tests_apssh_connection_test_state_order_cpp["test_state_order.cpp"]:::c11
        n_tests_apssh_network_test_connections_cpp["test_connections.cpp"]:::c11
        n_tests_apssh_network_test_websocket_link_cpp["test_websocket_link.cpp"]:::c11
    end
    subgraph n_sg_apssh_control["apssh_control"]
        n_include_ithaca_apssh_control_common_h["common.h"]:::c12
        n_include_ithaca_apssh_control_control_client_h["control_client.h"]:::c12
        n_include_ithaca_apssh_control_device_session_h["device_session.h"]:::c12
    end
    subgraph n_sg_apssh_device["apssh_device"]
        n_include_ithaca_apssh_device_device_h["device.h"]:::c14
        n_src_apssh_device_device_cpp["device.cpp"]:::c14
        n_src_apssh_device_direct_h["direct.h"]:::c14
    end
    subgraph n_sg_apssh_events["apssh_events"]
        n_include_ithaca_apssh_events_event_h["event.h"]:::c16
    end
    subgraph n_sg_apssh_transport["apssh_transport"]
        n_include_ithaca_apssh_transport_http_client_h["http_client.h"]:::c28
        n_include_ithaca_apssh_transport_link_h["link.h"]:::c28
        n_include_ithaca_apssh_transport_link_runner_h["link_runner.h"]:::c28
        n_include_ithaca_apssh_transport_relay_address_h["relay_address.h"]:::c28
        n_include_ithaca_apssh_transport_transport_options_h["transport_options.h"]:::c28
        n_include_ithaca_apssh_transport_websocket_link_h["websocket_link.h"]:::c28
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c39
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c41
    end
    subgraph n_sg_examples["examples"]
        n_examples_apssh_probe_main_cpp["main.cpp"]:::c43
    end
    n_examples_apssh_probe_main_cpp --> n_include_ithaca_apssh_connection_compat_h
    n_examples_apssh_probe_main_cpp --> n_include_ithaca_apssh_connection_control_connection_h
    n_include_ithaca_apssh_connection_compat_h --> n_include_ithaca_apssh_transport_link_h
    n_include_ithaca_apssh_connection_compat_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_include_ithaca_apssh_connection_compat_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_include_ithaca_apssh_connection_compat_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_connection_compat_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_connection_link_events_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_connection_session_connection_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_control_control_client_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_events_event_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_transport_link_runner_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_connection_link_events_h --> n_include_ithaca_apssh_control_common_h
    n_include_ithaca_apssh_connection_link_events_h --> n_include_ithaca_apssh_transport_link_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_apssh_connection_link_events_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_apssh_control_device_session_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_apssh_events_event_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_apssh_transport_link_runner_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_apssh_transport_relay_address_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_apssh_transport_transport_options_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_device_device_h --> n_include_ithaca_apssh_connection_control_connection_h
    n_include_ithaca_apssh_device_device_h --> n_include_ithaca_apssh_connection_session_connection_h
    n_src_apssh_c_api_apssh_c_connection_cpp --> n_include_ithaca_apssh_connection_compat_h
    n_src_apssh_c_api_apssh_c_connection_cpp --> n_include_ithaca_apssh_connection_control_connection_h
    n_src_apssh_c_api_apssh_c_connection_cpp --> n_include_ithaca_apssh_connection_session_connection_h
    n_src_apssh_c_api_c_api_support_h --> n_include_ithaca_apssh_connection_control_connection_h
    n_src_apssh_connection_compat_cpp --> n_include_ithaca_apssh_connection_compat_h
    n_src_apssh_connection_compat_cpp --> n_include_ithaca_apssh_transport_http_client_h
    n_src_apssh_connection_control_connection_cpp --> n_include_ithaca_apssh_connection_control_connection_h
    n_src_apssh_connection_control_connection_cpp --> n_include_ithaca_apssh_transport_websocket_link_h
    n_src_apssh_connection_session_connection_cpp --> n_include_ithaca_apssh_connection_session_connection_h
    n_src_apssh_connection_session_connection_cpp --> n_include_ithaca_apssh_transport_websocket_link_h
    n_src_apssh_device_device_cpp --> n_include_ithaca_apssh_connection_compat_h
    n_src_apssh_device_direct_h --> n_include_ithaca_apssh_connection_control_connection_h
    n_tests_apssh_connection_test_state_order_cpp --> n_include_ithaca_apssh_connection_control_connection_h
    n_tests_apssh_connection_test_state_order_cpp --> n_include_ithaca_apssh_connection_session_connection_h
    n_tests_apssh_network_test_connections_cpp --> n_include_ithaca_apssh_connection_control_connection_h
    n_tests_apssh_network_test_connections_cpp --> n_include_ithaca_apssh_connection_session_connection_h
    n_tests_apssh_network_test_websocket_link_cpp --> n_include_ithaca_apssh_connection_compat_h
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
| `include/ithaca/apssh/connection/compat.h` | Dotaz na verejne API relay `GET /apssh/v1/compat`: kompatibilita verzi a verejny klic sluzby pro obal relay. | core, crypto, apssh_transport | any | `Compat` |
| `include/ithaca/apssh/connection/control_connection.h` | ControlConnection: ridici spojeni zarizeni nad skutecnou linkou - automat ControlClient obsluhovany vlaknem spojeni, udalosti frontou, opakovani pokusu. | core, apssh_control, apssh_events, apssh_transport | any | `controlConnectionEventName()`, `ControlConnection`, `Config`, `State`, `open()`, `waitEvents()`, `state()`, `startRegistration()`, `confirmRegistration()`, `cancelRegistration()`, `startDeviceAdd()`, `confirmDeviceAdd()`, `confirmPairingCode()`, `discardDeviceAdd()`, `approveDeviceAdd()`, `rejectDeviceAdd()`, `connect()`, `sendHello()`, `acceptPeerDeviceList()`, `revokeDevice()`, `renameDevice()`, `sessionConfig()`, `reconnectNow()`, `close()`, `ControlConnection()`, `linkConnecting()`, `linkConnectFailed()`, `linkOpened()`, `linkMessage()`, `takeOutput()`, `nextWakeMs()`, `tick()`, `finished()`, `stopRequested()`, `linkClosed()`, `wasEstablished()`, `wantsReconnect()`, `retryScheduled()`, `runnerStopped()`, `call()`, `sessionConfigFrom()`, `collect()`, `push()`, `publish()`, `refreshStateLocked()`, `logEvent()` |
| `include/ithaca/apssh/connection/link_events.h` | Udalosti o stavu linky spolecne ridicimu spojeni i relaci: pokus o spojeni, otevreni, selhani, konec, dalsi pokus, konec vlakna. | apssh_transport, apssh_control | any | `LinkConnecting`, `LinkOpened`, `LinkConnectFailed`, `LinkDisconnected`, `RetryScheduled` |
| `include/ithaca/apssh/connection/session_connection.h` | SessionConnection: relace mezi dvema zarizenimi nad skutecnou datovou nohou - automat DeviceSession obsluhovany vlastnim vlaknem, data a udalosti frontou, zpetny tlak. | core, apssh_control, apssh_events, apssh_transport | any | `sessionConnectionEventName()`, `SessionConnection`, `Config`, `State`, `Batch`, `open()`, `wait()`, `send()`, `state()`, `close()`, `SessionConnection()`, `linkConnecting()`, `linkConnectFailed()`, `linkOpened()`, `linkMessage()`, `takeOutput()`, `nextWakeMs()`, `tick()`, `finished()`, `stopRequested()`, `linkClosed()`, `runnerStopped()`, `acceptsInput()`, `outputBacklog()`, `collect()`, `push()`, `sendChunk()`, `logEvent()` |
| `src/apssh/connection/compat.cpp` | Implementace dotazu compat: GET pres transport, kontrola stavu a rozbor odpovedi JSON. | apssh_transport | any | `validVersion()`, `decodeBase64()` |
| `src/apssh/connection/control_connection.cpp` | Implementace ridiciho spojeni: handler vlakna spojeni nad automatem ControlClient, fronta udalosti, sledovani uctu mezi spojenimi, log transportu. | apssh_transport | any | `reasonOf()`, `Overloaded`, `controlConnectionEventName()`, `ControlConnection::open()`, `connection()`, `ControlConnection::close()`, `ControlConnection::reconnectNow()`, `ControlConnection::waitEvents()`, `lock()`, `ControlConnection::state()`, `ControlConnection::push()`, `ControlConnection::publish()`, `ControlConnection::refreshStateLocked()`, `ControlConnection::logEvent()`, `ControlConnection::collect()`, `ControlConnection::linkConnecting()`, `ControlConnection::linkConnectFailed()`, `ControlConnection::linkOpened()`, `okStatus()`, `ControlConnection::linkMessage()`, `ControlConnection::takeOutput()`, `ControlConnection::tick()`, `ControlConnection::stopRequested()`, `ControlConnection::linkClosed()`, `ControlConnection::retryScheduled()`, `ControlConnection::runnerStopped()`, `ControlConnection::call()`, `ControlConnection::startRegistration()`, `ControlConnection::confirmRegistration()`, `ControlConnection::cancelRegistration()`, `ControlConnection::startDeviceAdd()`, `ControlConnection::confirmDeviceAdd()`, `ControlConnection::confirmPairingCode()`, `ControlConnection::discardDeviceAdd()`, `ControlConnection::approveDeviceAdd()`, `ControlConnection::rejectDeviceAdd()`, `ControlConnection::connect()`, `ControlConnection::sendHello()`, `ControlConnection::acceptPeerDeviceList()`, `ControlConnection::revokeDevice()`, `ControlConnection::renameDevice()`, `call()`, `ControlConnection::sessionConfigFrom()`, `ControlConnection::sessionConfig()`, `sessionConfigFrom()`, `SessionConnection::open()` |
| `src/apssh/connection/session_connection.cpp` | Implementace relace nad datovou nohou: handler vlakna spojeni nad automatem DeviceSession, fronty dat a udalosti, zpetny tlak, log transportu. | apssh_transport | any | `reasonOf()`, `Overloaded`, `sessionConnectionEventName()`, `SessionConnection::open()`, `connection()`, `SessionConnection::close()`, `SessionConnection::wait()`, `SessionConnection::state()`, `lock()`, `SessionConnection::send()`, `okStatus()`, `SessionConnection::sendChunk()`, `SessionConnection::push()`, `SessionConnection::logEvent()`, `SessionConnection::collect()`, `SessionConnection::linkConnecting()`, `SessionConnection::linkConnectFailed()`, `SessionConnection::linkOpened()`, `SessionConnection::linkMessage()`, `SessionConnection::takeOutput()`, `SessionConnection::tick()`, `SessionConnection::stopRequested()`, `SessionConnection::linkClosed()`, `SessionConnection::runnerStopped()`, `SessionConnection::acceptsInput()`, `SessionConnection::outputBacklog()` |
