# Mapa kódu – ithaca-lib: přehled komponent

Šipka vede od komponenty, která používá, ke komponentě, kterou používá; číslo je počet vazeb mezi soubory.

```mermaid
flowchart LR
    n_audio["<b>audio</b><br/>6 souboru"]:::c0
    n_audio_tests["<b>audio-tests</b><br/>3 souboru"]:::c1
    n_audio_port["<b>audio_port</b><br/>3 souboru"]:::c2
    n_audio_port_tests["<b>audio_port-tests</b><br/>1 souboru"]:::c3
    n_core["<b>core</b><br/>2 souboru"]:::c4
    n_core_tests["<b>core-tests</b><br/>1 souboru"]:::c5
    n_midi["<b>midi</b><br/>5 souboru"]:::c6
    n_midi_tests["<b>midi-tests</b><br/>3 souboru"]:::c7
    n_midi_port["<b>midi_port</b><br/>6 souboru"]:::c8
    n_midi_port_tests["<b>midi_port-tests</b><br/>3 souboru"]:::c9
    n_orchestrator["<b>orchestrator</b><br/>3 souboru"]:::c10
    n_orchestrator_gui["<b>orchestrator/gui</b><br/>1 souboru"]:::c11
    n_orchestrator_tests["<b>orchestrator/tests</b><br/>1 souboru"]:::c12
    n_testkit["<b>testkit</b><br/>1 souboru"]:::c13
    n_third_party_tests["<b>third_party-tests</b><br/>7 souboru"]:::c14
    n_tools["<b>tools</b><br/>1 souboru"]:::c15
    n_tools_tests["<b>tools/tests</b><br/>1 souboru"]:::c16
    n_wrappers["<b>wrappers</b><br/>2 souboru"]:::c17
    n_audio -->|4| n_audio_port
    n_audio_tests -->|5| n_audio
    n_audio_tests -->|3| n_audio_port
    n_audio_port_tests -->|3| n_audio_port
    n_core_tests -->|1| n_core
    n_midi -->|3| n_midi_port
    n_midi_tests -->|4| n_midi
    n_midi_tests -->|6| n_midi_port
    n_midi_port_tests -->|10| n_midi_port
    n_orchestrator_tests -->|1| n_orchestrator
    n_tools_tests -->|1| n_tools
    n_wrappers -->|1| n_orchestrator
    n_wrappers -->|1| n_tools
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Komponenta | Souborů | Mapa |
|---|---|---|
| `audio` | 6 | [audio.md](audio.md) |
| `audio-tests` | 3 | [audio-tests.md](audio-tests.md) |
| `audio_port` | 3 | [audio_port.md](audio_port.md) |
| `audio_port-tests` | 1 | [audio_port-tests.md](audio_port-tests.md) |
| `core` | 2 | [core.md](core.md) |
| `core-tests` | 1 | [core-tests.md](core-tests.md) |
| `midi` | 5 | [midi.md](midi.md) |
| `midi-tests` | 3 | [midi-tests.md](midi-tests.md) |
| `midi_port` | 6 | [midi_port.md](midi_port.md) |
| `midi_port-tests` | 3 | [midi_port-tests.md](midi_port-tests.md) |
| `orchestrator` | 3 | [orchestrator.md](orchestrator.md) |
| `orchestrator/gui` | 1 | [orchestrator-gui.md](orchestrator-gui.md) |
| `orchestrator/tests` | 1 | [orchestrator-tests.md](orchestrator-tests.md) |
| `testkit` | 1 | [testkit.md](testkit.md) |
| `third_party-tests` | 7 | [third_party-tests.md](third_party-tests.md) |
| `tools` | 1 | [tools.md](tools.md) |
| `tools/tests` | 1 | [tools-tests.md](tools-tests.md) |
| `wrappers` | 2 | [wrappers.md](wrappers.md) |
