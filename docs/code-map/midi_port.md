# Mapa kódu – ithaca-lib: `midi_port`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_midi_port["midi_port"]
        n_include_ithaca_midi_fake_midi_h["<b>fake_midi.h</b><br/>FakeMidiBackend<br/>send()<br/>sendMessage()<br/>ports()<br/>open()<br/>openVirtual()<br/>close()"]:::c75
        n_include_ithaca_midi_midi_backend_h["<b>midi_backend.h</b><br/>IMidiSink<br/>onMidi()<br/>IMidiBackend<br/>ports()<br/>open()<br/>openVirtual()<br/>close()<br/>isOpen()<br/>… +1"]:::c75
        n_include_ithaca_midi_midi_event_h["<b>midi_event.h</b><br/>Event<br/>Type"]:::c75
        n_include_ithaca_midi_midi_parse_h["<b>midi_parse.h</b><br/>parse()<br/>maskAccepts()<br/>channelMask()<br/>pitchBendValue()"]:::c75
        n_include_ithaca_midi_midi_queue_h["<b>midi_queue.h</b><br/>Queue<br/>push()<br/>pop()<br/>Cell"]:::c75
        n_include_ithaca_midi_port_names_h["<b>port_names.h</b><br/>uniqueNames()<br/>findPort()"]:::c75
    end
    subgraph n_sg_midi["midi"]
        n_include_ithaca_midi_midi_factory_h["midi_factory.h"]:::c73
        n_src_midi_hw_midi_input_cpp["hw_midi_input.cpp"]:::c73
    end
    subgraph n_sg_midi_tests["midi-tests"]
        n_tests_midi_test_adapter_cpp["test_adapter.cpp"]:::c74
        n_tests_midi_test_device_cpp["test_device.cpp"]:::c74
    end
    subgraph n_sg_midi_port_tests["midi_port-tests"]
        n_tests_midi_test_channel_cpp["test_channel.cpp"]:::c76
        n_tests_midi_test_fake_cpp["test_fake.cpp"]:::c76
        n_tests_midi_test_queue_cpp["test_queue.cpp"]:::c76
    end
    n_include_ithaca_midi_fake_midi_h --> n_include_ithaca_midi_midi_backend_h
    n_include_ithaca_midi_fake_midi_h --> n_include_ithaca_midi_port_names_h
    n_include_ithaca_midi_midi_factory_h --> n_include_ithaca_midi_midi_backend_h
    n_include_ithaca_midi_midi_parse_h --> n_include_ithaca_midi_midi_event_h
    n_include_ithaca_midi_midi_queue_h --> n_include_ithaca_midi_midi_event_h
    n_src_midi_hw_midi_input_cpp --> n_include_ithaca_midi_midi_backend_h
    n_src_midi_hw_midi_input_cpp --> n_include_ithaca_midi_port_names_h
    n_tests_midi_test_adapter_cpp --> n_include_ithaca_midi_midi_backend_h
    n_tests_midi_test_channel_cpp --> n_include_ithaca_midi_midi_event_h
    n_tests_midi_test_channel_cpp --> n_include_ithaca_midi_midi_parse_h
    n_tests_midi_test_channel_cpp --> n_include_ithaca_midi_port_names_h
    n_tests_midi_test_device_cpp --> n_include_ithaca_midi_midi_backend_h
    n_tests_midi_test_device_cpp --> n_include_ithaca_midi_midi_event_h
    n_tests_midi_test_device_cpp --> n_include_ithaca_midi_midi_parse_h
    n_tests_midi_test_device_cpp --> n_include_ithaca_midi_midi_queue_h
    n_tests_midi_test_device_cpp --> n_include_ithaca_midi_port_names_h
    n_tests_midi_test_fake_cpp --> n_include_ithaca_midi_fake_midi_h
    n_tests_midi_test_fake_cpp --> n_include_ithaca_midi_midi_backend_h
    n_tests_midi_test_fake_cpp --> n_include_ithaca_midi_midi_event_h
    n_tests_midi_test_fake_cpp --> n_include_ithaca_midi_midi_parse_h
    n_tests_midi_test_fake_cpp --> n_include_ithaca_midi_midi_queue_h
    n_tests_midi_test_queue_cpp --> n_include_ithaca_midi_midi_event_h
    n_tests_midi_test_queue_cpp --> n_include_ithaca_midi_midi_queue_h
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
| `include/ithaca/midi/fake_midi.h` | Falesny MIDI vstup v pameti pro testy knihovny i aplikaci (bez ovladace). | – | any | `FakeMidiBackend`, `send()`, `sendMessage()`, `ports()`, `open()`, `openVirtual()`, `close()` |
| `include/ithaca/midi/midi_backend.h` | Port MIDI vstupu: rozhrani, za kterym je ovladac (adapter RtMidi) nebo test. | – | any | `IMidiSink`, `onMidi()`, `IMidiBackend`, `ports()`, `open()`, `openVirtual()`, `close()`, `isOpen()`, `portName()` |
| `include/ithaca/midi/midi_event.h` | Udalost MIDI pro hraci enginy: jedina mena mezi zdroji MIDI a prijemci. | – | any | `Event`, `Type` |
| `include/ithaca/midi/midi_parse.h` | Rozbor syrove MIDI zpravy na midi::Event a kanalova maska. | – | any | `parse()`, `maskAccepts()`, `channelMask()`, `pitchBendValue()` |
| `include/ithaca/midi/midi_queue.h` | Bezzamkova fronta udalosti MIDI: vice zapisovatelu, jediny ctenar (zvukove vlakno). | – | any | `Queue`, `push()`, `pop()`, `Cell` |
| `include/ithaca/midi/port_names.h` | Jmena MIDI portu: zjednoznacneni duplicit a hledani presnou shodou. | – | any | `uniqueNames()`, `findPort()` |
