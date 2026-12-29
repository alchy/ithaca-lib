# Mapa kódu – ithaca-lib: `ap_events`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_events["ap_events"]
        n_include_ithaca_ap_events_event_h["<b>event.h</b><br/>FieldInfo<br/>EventInfo<br/>eventInfo()<br/>findEvent()<br/>eventField()<br/>Field<br/>text()<br/>integer()<br/>… +9"]:::c13
        n_include_ithaca_ap_events_event_id_h["<b>event_id.h</b><br/>EventId"]:::c13
        n_src_ap_events_event_cpp["<b>event.cpp</b><br/>EnumRow<br/>FieldRow<br/>EventRow<br/>InfoTable<br/>InfoTable()<br/>eventRow()<br/>appendJsonText()<br/>fieldInfoOf()<br/>… +17"]:::c13
    end
    subgraph n_sg_ap_c["ap_c"]
        n_src_ap_c_api_ap_c_cpp["ap_c.cpp"]:::c3
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_text_h["text.h"]:::c5
    end
    subgraph n_sg_ap_connection["ap_connection"]
        n_include_ithaca_ap_connection_control_connection_h["control_connection.h"]:::c7
        n_include_ithaca_ap_connection_session_connection_h["session_connection.h"]:::c7
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_control_client_h["control_client.h"]:::c9
        n_include_ithaca_ap_control_control_server_h["control_server.h"]:::c9
        n_src_ap_control_device_session_cpp["device_session.cpp"]:::c9
        n_src_ap_control_helpers_h["helpers.h"]:::c9
    end
    subgraph n_sg_ap_events_tests["ap_events-tests"]
        n_tests_ap_events_example_ap_events_cpp["example_ap_events.cpp"]:::c14
        n_tests_ap_events_test_catalog_cpp["test_catalog.cpp"]:::c14
        n_tests_ap_events_test_encode_cpp["test_encode.cpp"]:::c14
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_src_ap_identity_device_list_cpp["device_list.cpp"]:::c15
        n_src_ap_identity_device_list_keeper_cpp["device_list_keeper.cpp"]:::c15
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_src_ap_secure_device_channel_cpp["device_channel.cpp"]:::c21
        n_src_ap_secure_relay_channel_cpp["relay_channel.cpp"]:::c21
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c71
    end
    n_include_ithaca_ap_connection_control_connection_h --> n_include_ithaca_ap_events_event_h
    n_include_ithaca_ap_connection_session_connection_h --> n_include_ithaca_ap_events_event_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_events_event_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_ap_events_event_h
    n_include_ithaca_ap_events_event_h --> n_include_ithaca_ap_events_event_id_h
    n_include_ithaca_ap_events_event_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_events_event_h --> n_include_ithaca_log_log_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_control_device_session_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_control_helpers_h --> n_include_ithaca_ap_events_event_h
    n_src_ap_events_event_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_events_event_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_identity_device_list_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_identity_device_list_keeper_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_secure_device_channel_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_secure_relay_channel_cpp --> n_include_ithaca_ap_events_event_h
    n_tests_ap_events_example_ap_events_cpp --> n_include_ithaca_ap_events_event_h
    n_tests_ap_events_test_catalog_cpp --> n_include_ithaca_ap_events_event_h
    n_tests_ap_events_test_encode_cpp --> n_include_ithaca_ap_events_event_h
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
| `include/ithaca/ap/events/event.h` | Deterministicky log udalosti protokolu ap: katalog, koder zpravy {"event":...} a zapis do ithaca::log; tentyz koder pro katalog aplikace (EventCatalog). | core, log | any | `FieldInfo`, `EventInfo`, `eventInfo()`, `findEvent()`, `eventField()`, `Field`, `text()`, `integer()`, `boolean()`, `bytes()`, `encodeEvent()`, `writeEvent()`, `EventSpec`, `EventCatalog`, `validateCatalog()`, `emailHint()`, `relayLine()` |
| `include/ithaca/ap/events/event_id.h` | Vycet udalosti logu ap (EventId) v poradi katalogu docs/protocols/ap-log-events.md. | – | any | `EventId` |
| `src/ap/events/event.cpp` | Implementace koderu udalosti logu ap nad generovanou tabulkou katalogu a nad katalogem aplikace. | ap_codec | any | `EnumRow`, `FieldRow`, `EventRow`, `InfoTable`, `InfoTable()`, `eventRow()`, `appendJsonText()`, `fieldInfoOf()`, `fieldError()`, `appendFieldValue()`, `eventInfo()`, `findEvent()`, `eventField()`, `Field::text()`, `Field::integer()`, `Field::boolean()`, `Field::bytes()`, `encodeWith()`, `encodeEvent()`, `writeEvent()`, `okStatus()`, `knownFieldType()`, `validateCatalog()`, `emailHint()`, `relayLine()` |
