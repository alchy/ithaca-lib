# Mapa kódu – ithaca-lib: `apssh-python-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_python_tests["apssh-python-tests"]
        n_python_tests_apssh_api_flow_relay_py["<b>flow_relay.py</b><br/>load_fixture()<br/>Peer<br/>Connection<br/>last()<br/>TestRelay<br/>seconds()<br/>at()<br/>bytes()<br/>… +15"]:::c1
        n_python_tests_apssh_api_test_api_py["<b>test_api.py</b><br/>ApiSurfaceTests<br/>setUp()<br/>test_header_declares_each_function_once()<br/>test_library_exports_every_declared_function()<br/>test_python_package_uses_exactly_the_declared_functions()<br/>test_library_exports_nothing_else()<br/>test_commands_and_statuses_match_the_core()<br/>LogEventTests<br/>… +10"]:::c1
        n_python_tests_apssh_api_test_flows_py["<b>test_flows.py</b><br/>FlowTests<br/>setUp()<br/>check_flow()<br/>open_registered()<br/>start_device_add()<br/>test_registration()<br/>test_device_add_approved()<br/>test_connect()<br/>… +1"]:::c1
    end
    subgraph n_sg_apssh_python["apssh-python"]
        n_python_apssh___init___py["__init__.py"]:::c0
        n_python_apssh_core_py["core.py"]:::c0
        n_python_apssh_server_py["server.py"]:::c0
    end
    n_python_tests_apssh_api_flow_relay_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_flow_relay_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_test_api_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_api_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_test_api_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_test_api_py --> n_python_tests_apssh_api_flow_relay_py
    n_python_tests_apssh_api_test_flows_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_flows_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_test_flows_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_test_flows_py --> n_python_tests_apssh_api_flow_relay_py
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `python/tests/apssh_api/flow_relay.py` | Male uloziste relay a propojeni ControlClient s ControlServer v pameti pres API Pythonu; zaznam toku ve tvaru control-flows.json. | apssh-python | – | `load_fixture()`, `Peer`, `Connection`, `last()`, `TestRelay`, `seconds()`, `at()`, `bytes()`, `add_account()`, `client_account()`, `open()`, `collect()`, `pump()`, `confirm_email()`, `snapshot()`, `_set_list()`, `_account_of_device()`, `_pairing_of_device()`, `_notify()`, `_complete()`, `handle()`, `_log_entry()`, `expected_flow()` |
| `python/tests/apssh_api/test_api.py` | Test shody seznamu funkci apssh_c.h s balickem apssh, udalosti logu proti log-events.json, otisku, klicu a prevodu chyb na vyjimky. | apssh-python | – | `ApiSurfaceTests`, `setUp()`, `test_header_declares_each_function_once()`, `test_library_exports_every_declared_function()`, `test_python_package_uses_exactly_the_declared_functions()`, `test_library_exports_nothing_else()`, `test_commands_and_statuses_match_the_core()`, `LogEventTests`, `test_catalog_equals_the_fixture()`, `test_every_event_encodes_to_the_fixture_message()`, `test_email_hint()`, `test_wrong_fields_are_errors()`, `HelperTests`, `test_device_keys()`, `test_service_key_and_fingerprints()`, `test_device_list()`, `test_errors_carry_code_name_and_text()`, `test_garbage_from_the_network_closes_the_connection()` |
| `python/tests/apssh_api/test_flows.py` | Test registrace, pridani zarizeni a spojeni: apssh.core.ControlClient proti apssh.server.ControlServer v pameti, bajty zprav a log proti control-flows.json. | apssh-python | – | `FlowTests`, `setUp()`, `check_flow()`, `open_registered()`, `start_device_add()`, `test_registration()`, `test_device_add_approved()`, `test_connect()`, `test_operation_never_ends_without_the_result_of_the_relay()` |
