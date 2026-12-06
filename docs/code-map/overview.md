# Mapa kódu – ithaca-lib: přehled komponent

Šipka vede od komponenty, která používá, ke komponentě, kterou používá; číslo je počet vazeb mezi soubory.

```mermaid
flowchart LR
    n_orchestrator["<b>orchestrator</b><br/>3 souboru"]:::c0
    n_orchestrator_gui["<b>orchestrator/gui</b><br/>1 souboru"]:::c1
    n_orchestrator_tests["<b>orchestrator/tests</b><br/>1 souboru"]:::c2
    n_tools["<b>tools</b><br/>1 souboru"]:::c3
    n_tools_tests["<b>tools/tests</b><br/>1 souboru"]:::c4
    n_wrappers["<b>wrappers</b><br/>1 souboru"]:::c5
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Komponenta | Souborů | Mapa |
|---|---|---|
| `orchestrator` | 3 | [orchestrator.md](orchestrator.md) |
| `orchestrator/gui` | 1 | [orchestrator-gui.md](orchestrator-gui.md) |
| `orchestrator/tests` | 1 | [orchestrator-tests.md](orchestrator-tests.md) |
| `tools` | 1 | [tools.md](tools.md) |
| `tools/tests` | 1 | [tools-tests.md](tools-tests.md) |
| `wrappers` | 1 | [wrappers.md](wrappers.md) |
