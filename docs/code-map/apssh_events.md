# Mapa kódu – ithaca-lib: `apssh_events`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_events["apssh_events"]
        n_include_ithaca_apssh_events_event_h["<b>event.h</b><br/>FieldInfo<br/>EventInfo<br/>eventInfo()<br/>findEvent()<br/>eventField()<br/>Field<br/>text()<br/>integer()<br/>… +6"]:::c16
        n_include_ithaca_apssh_events_event_id_h["<b>event_id.h</b><br/>EventId"]:::c16
        n_src_apssh_events_event_cpp["<b>event.cpp</b><br/>EnumRow<br/>FieldRow<br/>EventRow<br/>InfoTable<br/>InfoTable()<br/>eventRow()<br/>appendJsonText()<br/>fieldError()<br/>… +13"]:::c16
    end
    subgraph n_sg_apssh_access["apssh_access"]
        n_src_apssh_access_remote_access_cpp["remote_access.cpp"]:::c3
    end
    subgraph n_sg_apssh_c["apssh_c"]
        n_src_apssh_c_api_apssh_c_cpp["apssh_c.cpp"]:::c4
    end
    subgraph n_sg_apssh_chat["apssh_chat"]
        n_src_apssh_chat_chat_service_cpp["chat_service.cpp"]:::c6
    end
    subgraph n_sg_apssh_codec["apssh_codec"]
        n_include_ithaca_apssh_codec_text_h["text.h"]:::c8
    end
    subgraph n_sg_apssh_connection["apssh_connection"]
        n_include_ithaca_apssh_connection_control_connection_h["control_connection.h"]:::c10
        n_include_ithaca_apssh_connection_session_connection_h["session_connection.h"]:::c10
    end
    subgraph n_sg_apssh_control["apssh_control"]
        n_include_ithaca_apssh_control_control_client_h["control_client.h"]:::c12
        n_include_ithaca_apssh_control_control_server_h["control_server.h"]:::c12
        n_src_apssh_control_device_session_cpp["device_session.cpp"]:::c12
        n_src_apssh_control_helpers_h["helpers.h"]:::c12
    end
    subgraph n_sg_apssh_events_tests["apssh_events-tests"]
        n_tests_apssh_events_example_apssh_events_cpp["example_apssh_events.cpp"]:::c17
        n_tests_apssh_events_test_catalog_cpp["test_catalog.cpp"]:::c17
        n_tests_apssh_events_test_encode_cpp["test_encode.cpp"]:::c17
    end
    subgraph n_sg_apssh_identity["apssh_identity"]
        n_src_apssh_identity_device_list_cpp["device_list.cpp"]:::c18
        n_src_apssh_identity_device_list_keeper_cpp["device_list_keeper.cpp"]:::c18
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_src_apssh_secure_device_channel_cpp["device_channel.cpp"]:::c24
        n_src_apssh_secure_relay_channel_cpp["relay_channel.cpp"]:::c24
    end
    subgraph n_sg_apssh_ssh["apssh_ssh"]
        n_src_apssh_ssh_ssh_client_cpp["ssh_client.cpp"]:::c26
        n_src_apssh_ssh_ssh_server_cpp["ssh_server.cpp"]:::c26
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c39
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c50
    end
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_apssh_events_event_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_apssh_events_event_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_apssh_events_event_h
    n_include_ithaca_apssh_control_control_server_h --> n_include_ithaca_apssh_events_event_h
    n_include_ithaca_apssh_events_event_h --> n_include_ithaca_apssh_events_event_id_h
    n_include_ithaca_apssh_events_event_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_events_event_h --> n_include_ithaca_log_log_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_chat_chat_service_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_control_device_session_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_control_helpers_h --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_events_event_cpp --> n_include_ithaca_apssh_codec_text_h
    n_src_apssh_events_event_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_identity_device_list_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_identity_device_list_keeper_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_secure_device_channel_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_secure_relay_channel_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_ssh_ssh_client_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_ssh_ssh_server_cpp --> n_include_ithaca_apssh_events_event_h
    n_tests_apssh_events_example_apssh_events_cpp --> n_include_ithaca_apssh_events_event_h
    n_tests_apssh_events_test_catalog_cpp --> n_include_ithaca_apssh_events_event_h
    n_tests_apssh_events_test_encode_cpp --> n_include_ithaca_apssh_events_event_h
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
| `include/ithaca/apssh/events/event.h` | Deterministicky log udalosti protokolu apssh: katalog, koder zpravy {"event":...} a zapis do ithaca::log. | core, log | any | `FieldInfo`, `EventInfo`, `eventInfo()`, `findEvent()`, `eventField()`, `Field`, `text()`, `integer()`, `boolean()`, `bytes()`, `encodeEvent()`, `writeEvent()`, `emailHint()`, `relayLine()` |
| `include/ithaca/apssh/events/event_id.h` | Vycet udalosti logu apssh (EventId) v poradi katalogu docs/protocols/apssh-log-events.md. | – | any | `EventId` |
| `src/apssh/events/event.cpp` | Implementace koderu udalosti logu apssh nad generovanou tabulkou katalogu. | apssh_codec | any | `EnumRow`, `FieldRow`, `EventRow`, `InfoTable`, `InfoTable()`, `eventRow()`, `appendJsonText()`, `fieldError()`, `appendFieldValue()`, `eventInfo()`, `findEvent()`, `eventField()`, `Field::text()`, `Field::integer()`, `Field::boolean()`, `Field::bytes()`, `encodeEvent()`, `writeEvent()`, `okStatus()`, `emailHint()`, `relayLine()` |
