# Mapa kódu – ithaca-lib: `ap-python-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_python_tests["ap-python-tests"]
        n_python_tests_ap_api_device_relay_py["<b>device_relay.py</b><br/>now_ms()<br/>_Connection<br/>flush()<br/>state()<br/>notify()<br/>DeviceRelay<br/>_offline()<br/>_set_list()<br/>… +11"]:::c1
        n_python_tests_ap_api_flow_relay_py["<b>flow_relay.py</b><br/>load_fixture()<br/>Peer<br/>Connection<br/>last()<br/>TestRelay<br/>seconds()<br/>at()<br/>bytes()<br/>… +20"]:::c1
        n_python_tests_ap_api_pairing_relay_py["<b>pairing_relay.py</b><br/>PairingRelay<br/>open()<br/>request_device_add()<br/>open_and_confirm()<br/>approve()<br/>online_device()<br/>offer()<br/>handle()"]:::c1
        n_python_tests_ap_api_test_api_py["<b>test_api.py</b><br/>UseLibraryTests<br/>test_same_library_again_is_fine_other_library_is_refused()<br/>test_chosen_library_wins_in_a_fresh_process()<br/>ApiSurfaceTests<br/>setUp()<br/>test_header_declares_each_function_once()<br/>test_library_exports_every_declared_function()<br/>test_python_package_uses_exactly_the_declared_functions()<br/>… +22"]:::c1
        n_python_tests_ap_api_test_device_py["<b>test_device.py</b><br/>open_device()<br/>Watch<br/>wait()<br/>wait_until()<br/>receive_exactly()<br/>open_and_approve()<br/>register()<br/>DeviceFlow<br/>… +22"]:::c1
        n_python_tests_ap_api_test_device_add_v4_py["<b>test_device_add_v4.py</b><br/>ended()<br/>Version4FlowTests<br/>setUp()<br/>start()<br/>test_whole_flow_signs_for_the_account_of_the_approver()<br/>test_new_device_refuses_account_forged_by_relay()<br/>test_approver_rejects_signature_for_another_account()<br/>test_device_add_needs_version_4()"]:::c1
        n_python_tests_ap_api_test_flows_py["<b>test_flows.py</b><br/>FlowTests<br/>setUp()<br/>check_flow()<br/>open_registered()<br/>version4()<br/>claim()<br/>start_device_add()<br/>start_registration()<br/>… +22"]:::c1
        n_python_tests_ap_api_test_network_py["<b>test_network.py</b><br/>now_ms()<br/>Backend<br/>_account_of()<br/>_flush()<br/>_handle()<br/>relay()<br/>device_keys()<br/>device_config()<br/>… +15"]:::c1
        n_python_tests_ap_api_test_pairing_mailbox_py["<b>test_pairing_mailbox.py</b><br/>ref_commit()<br/>ref_sas()<br/>ref_qr_text()<br/>ref_parse_qr()<br/>random_keys()<br/>PairingConformanceTests<br/>setUp()<br/>test_golden_vector_cpp_equals_python()<br/>… +13"]:::c1
        n_python_tests_ap_api_test_platform_py["<b>test_platform.py</b><br/>no_session_bus()<br/>unique()<br/>sample_key()<br/>service_fingerprint()<br/>PrivateDirectoryTests<br/>setUp()<br/>test_creates_nested_owner_only_directory_and_is_idempotent()<br/>test_tightens_loose_permissions()<br/>… +24"]:::c1
        n_python_tests_ap_api_test_primitives_py["<b>test_primitives.py</b><br/>EncodingTests<br/>test_base32_rfc4648()<br/>test_base32_is_strict()<br/>test_crockford()<br/>test_base45_rfc9285()<br/>test_matches_python_base64_on_random_bytes()<br/>HashTests<br/>test_hmac_sha1_rfc2202()<br/>… +25"]:::c1
        n_python_tests_ap_api_test_session_py["<b>test_session.py</b><br/>LegPipe<br/>message()<br/>deliver()<br/>Side<br/>collect()<br/>last()<br/>names()<br/>pump()<br/>… +19"]:::c1
    end
    subgraph n_sg_ap_python["ap-python"]
        n_python_ithaca_ap___init___py["__init__.py"]:::c0
        n_python_ithaca_ap__native_py["_native.py"]:::c0
        n_python_ithaca_ap_core_py["core.py"]:::c0
        n_python_ithaca_ap_errors_py["errors.py"]:::c0
        n_python_ithaca_ap_platform_py["platform.py"]:::c0
        n_python_ithaca_ap_primitives_py["primitives.py"]:::c0
        n_python_ithaca_ap_server_py["server.py"]:::c0
    end
    subgraph n_sg_ap_transport_tests["ap_transport-tests"]
        n_tests_ap_transport_tls_test_server_py["tls_test_server.py"]:::c25
    end
    subgraph n_sg_crypto_python["crypto-python"]
        n_python_ithaca_crypto_py["crypto.py"]:::c53
    end
    subgraph n_sg_python_core["python-core"]
        n_python_ithaca___init___py["__init__.py"]:::c85
    end
    n_python_tests_ap_api_device_relay_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_device_relay_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_device_relay_py --> n_python_tests_ap_api_flow_relay_py
    n_python_tests_ap_api_device_relay_py --> n_tests_ap_transport_tls_test_server_py
    n_python_tests_ap_api_flow_relay_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_flow_relay_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_pairing_relay_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_pairing_relay_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_pairing_relay_py --> n_python_tests_ap_api_flow_relay_py
    n_python_tests_ap_api_test_api_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_api_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_api_py --> n_python_ithaca_ap__native_py
    n_python_tests_ap_api_test_api_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_api_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_test_api_py --> n_python_tests_ap_api_flow_relay_py
    n_python_tests_ap_api_test_device_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_device_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_device_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_device_py --> n_python_tests_ap_api_device_relay_py
    n_python_tests_ap_api_test_device_add_v4_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_device_add_v4_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_device_add_v4_py --> n_python_ithaca_ap_primitives_py
    n_python_tests_ap_api_test_device_add_v4_py --> n_python_tests_ap_api_flow_relay_py
    n_python_tests_ap_api_test_device_add_v4_py --> n_python_tests_ap_api_pairing_relay_py
    n_python_tests_ap_api_test_flows_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_flows_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_flows_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_flows_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_test_flows_py --> n_python_tests_ap_api_flow_relay_py
    n_python_tests_ap_api_test_flows_py --> n_python_tests_ap_api_pairing_relay_py
    n_python_tests_ap_api_test_network_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_network_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_network_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_network_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_test_network_py --> n_python_tests_ap_api_flow_relay_py
    n_python_tests_ap_api_test_network_py --> n_tests_ap_transport_tls_test_server_py
    n_python_tests_ap_api_test_pairing_mailbox_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_pairing_mailbox_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_pairing_mailbox_py --> n_python_ithaca_ap_errors_py
    n_python_tests_ap_api_test_pairing_mailbox_py --> n_python_ithaca_ap_primitives_py
    n_python_tests_ap_api_test_pairing_mailbox_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_test_pairing_mailbox_py --> n_python_tests_ap_api_flow_relay_py
    n_python_tests_ap_api_test_pairing_mailbox_py --> n_python_tests_ap_api_pairing_relay_py
    n_python_tests_ap_api_test_platform_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_platform_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_platform_py --> n_python_ithaca_ap_platform_py
    n_python_tests_ap_api_test_primitives_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_primitives_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_primitives_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_primitives_py --> n_python_ithaca_ap_primitives_py
    n_python_tests_ap_api_test_primitives_py --> n_python_ithaca_crypto_py
    n_python_tests_ap_api_test_primitives_py --> n_python_tests_ap_api_flow_relay_py
    n_python_tests_ap_api_test_session_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_session_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_session_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_session_py --> n_python_tests_ap_api_flow_relay_py
    n_python_tests_ap_api_test_session_py --> n_python_tests_ap_api_pairing_relay_py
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
| `python/tests/ap_api/device_relay.py` | Obsluha ridicich spojeni za testovacim serverem TLS + WebSocket: automat relay z ap.server a uloziste v pameti (ucty, registrace, parovani, pritomnost, odvolani) pro testy ap.Device. | ap-python, ap_transport-tests | – | `now_ms()`, `_Connection`, `flush()`, `state()`, `notify()`, `DeviceRelay`, `_offline()`, `_set_list()`, `_account_of_device()`, `_pairing_of_device()`, `_notify_user()`, `_deliver_resets()`, `_members()`, `_online_device()`, `_computers()`, `_tell_status()`, `_list_changed()`, `_handle()`, `start()` |
| `python/tests/ap_api/flow_relay.py` | Male uloziste relay a propojeni ControlClient s ControlServer v pameti pres API Pythonu; zaznam toku ve tvaru control-flows.json. | ap-python | – | `load_fixture()`, `Peer`, `Connection`, `last()`, `TestRelay`, `seconds()`, `at()`, `bytes()`, `add_account()`, `client_account()`, `open()`, `collect()`, `pump()`, `confirm_email()`, `drop()`, `expire_registration()`, `expire_pairing()`, `later()`, `release()`, `snapshot()`, `_set_list()`, `_account_of_device()`, `_pairing_of_device()`, `_notify()`, `_complete()`, `handle()`, `_log_entry()`, `expected_flow()` |
| `python/tests/ap_api/pairing_relay.py` | Podtrida TestRelay z flow_relay: prikazy verze 2 (challenge, reveal, push, offline schranka) a verze 4 (device_add_account, device_add_signed) se stavem sdilenym mezi spojenimi; zlovolny relay umi podvrhnout zapeceteny ucet nebo podpis. | ap-python | – | `PairingRelay`, `open()`, `request_device_add()`, `open_and_confirm()`, `approve()`, `online_device()`, `offer()`, `handle()` |
| `python/tests/ap_api/test_api.py` | Test shody seznamu funkci ap_c.h s balickem ap, volby knihovny (use_library), udalosti logu proti log-events.json, otisku, klicu a prevodu chyb na vyjimky. | python-core, ap-python | – | `UseLibraryTests`, `test_same_library_again_is_fine_other_library_is_refused()`, `test_chosen_library_wins_in_a_fresh_process()`, `ApiSurfaceTests`, `setUp()`, `test_header_declares_each_function_once()`, `test_library_exports_every_declared_function()`, `test_python_package_uses_exactly_the_declared_functions()`, `test_library_exports_nothing_else()`, `test_commands_and_statuses_match_the_core()`, `LogEventTests`, `test_catalog_equals_the_fixture()`, `test_every_event_encodes_to_the_fixture_message()`, `test_email_hint()`, `test_app_catalog_mirror_of_the_protocol_catalog_gives_the_same_bytes()`, `test_missing_text_field_is_empty_and_other_types_are_required()`, `test_wrong_fields_are_errors()`, `HelperTests`, `test_device_keys()`, `test_service_key_and_fingerprints()`, `test_device_list()`, `test_errors_carry_code_name_and_text()`, `test_garbage_from_the_network_closes_the_connection()`, `test_bytes_keys_der_to_raw64_last_error_info_and_hardware_keys()`, `AppEventCatalogTests`, `values()`, `test_golden_messages()`, `test_invalid_values()`, `test_invalid_catalogs()`, `test_closed_catalog()` |
| `python/tests/ap_api/test_device.py` | Test fasady Device proti malemu relay na 127.0.0.1: dva profily na disku, registrace, pridani zarizeni se schvalenim, novy start ze stavu na disku, relace s 1 MiB obema smery, prejmenovani, odvolani, zamek profilu a zmena klice sluzby. | python-core, ap-python | – | `open_device()`, `Watch`, `wait()`, `wait_until()`, `receive_exactly()`, `open_and_approve()`, `register()`, `DeviceFlow`, `setUp()`, `tearDown()`, `profile()`, `device()`, `close()`, `test_whole_flow_of_two_devices()`, `test_rejected_device_add_and_cancelled_registration()`, `test_device_add_ended_detail_tells_user_discard()`, `test_link_loss_ends_device_add_once()`, `test_link_loss_end_not_repeated_by_rejected_hello()`, `test_link_loss_does_not_hide_end_of_other_add()`, `test_registration_gone_after_outage_ends_expired()`, `test_peer_offline_keeps_device_add_waiting_for_code()`, `test_profile_lock_and_missing_profile()`, `test_changed_service_key_is_an_error()`, `test_own_device_name_before_registration()`, `test_settings_and_operations_without_connection()`, `test_seal_to_contact_needs_signed_key_agreement_key()`, `test_context_managers_hardware_keys_group_edges_contacts_and_revocation_cutoff()`, `_registered()`, `test_invite_events_carry_peer_account_on_version_4()`, `test_invite_result_box_and_contact_account_reset_need_version_3()` |
| `python/tests/ap_api/test_device_add_v4.py` | Toky verze 4 pres ap.core.ControlClient a ap.server: nove zarizeni podepise dohodovy klic (ap-ka/2) jen pro ucet s platnym user_sig, schvalujici zarizeni prijme jen podpis pro vlastni ucet a pod verzi 4 pridani zarizeni nejde. | python-core, ap-python | – | `ended()`, `Version4FlowTests`, `setUp()`, `start()`, `test_whole_flow_signs_for_the_account_of_the_approver()`, `test_new_device_refuses_account_forged_by_relay()`, `test_approver_rejects_signature_for_another_account()`, `test_device_add_needs_version_4()` |
| `python/tests/ap_api/test_flows.py` | Test vsech jedenacti toku z control-flows.json (registrace, pridani zarizeni ve verzi 4, spojeni, vypadek): ap.core.ControlClient proti ap.server.ControlServer v pameti, bajty zprav a log proti vektoru. | python-core, ap-python | – | `FlowTests`, `setUp()`, `check_flow()`, `open_registered()`, `version4()`, `claim()`, `start_device_add()`, `start_registration()`, `test_every_flow_of_the_fixture_has_a_test()`, `test_registration()`, `test_registration_reset()`, `test_registration_expired()`, `test_registration_cancelled()`, `test_registration_throttled()`, `test_device_add_rejected()`, `test_device_add_expired()`, `test_device_add_two_computers_stale_list()`, `test_pending_after_outage()`, `registration()`, `test_device_add_approved()`, `test_connect()`, `test_operation_never_ends_without_the_result_of_the_relay()`, `test_own_device_name_before_registration()`, `test_log_time_is_the_time_of_the_call()`, `test_calls_with_their_own_time()`, `test_rename_and_revoke_a_device()`, `test_device_list_change_waits_for_the_relay()`, `test_device_list_change_without_verdict()`, `test_offer_notification_returns_whether_it_was_sent()`, `test_discard_device_add_with_the_time_of_the_call()` |
| `python/tests/ap_api/test_network.py` | Test funkci nad siti: compat, ap.core.Connection proti automatu relay za testovacim serverem TLS + WebSocket na 127.0.0.1, relace dvou zarizeni pres datovou nohu, asyncio, overeni certifikatu. | python-core, ap-python, ap_transport-tests | – | `now_ms()`, `Backend`, `_account_of()`, `_flush()`, `_handle()`, `relay()`, `device_keys()`, `device_config()`, `wait_event()`, `collect()`, `has_event()`, `CompatTests`, `test_compat_returns_the_service_key()`, `test_certificate_is_verified()`, `test_errors()`, `ConnectionTests`, `test_hello_registration_and_close()`, `test_configuration_errors()`, `test_unreachable_relay_retries_and_closes_at_once()`, `test_asyncio_wait()`, `SessionTests`, `test_two_devices_exchange_data_over_the_leg()`, `test_leg_close_codes()` |
| `python/tests/ap_api/test_pairing_mailbox.py` | Konformita C++ = Python pro zavazek, kratky kod (SAS) a QR (zlaty vektor pairing-sas.json, QR vytvoreny v C++ overeny nezavislou referenci v Pythonu a naopak) a toky verze 2 (parovani se zavazkem, offline schranka, push, peer_offline) pres ap.core a ap.server. | ap-python | – | `ref_commit()`, `ref_sas()`, `ref_qr_text()`, `ref_parse_qr()`, `random_keys()`, `PairingConformanceTests`, `setUp()`, `test_golden_vector_cpp_equals_python()`, `test_qr_made_in_cpp_is_verified_in_python_and_back()`, `test_sas_matches_reference_on_random_inputs()`, `test_strict_qr_parsing()`, `test_errors_and_connect_failure_names()`, `Version2FlowTests`, `open_registered()`, `test_pairing_with_qr_and_short_code()`, `test_pairing_short_code_needs_confirm_pairing_sas()`, `test_approve_retry_keeps_sas_confirmation_until_connection_ends()`, `test_sas_confirmation_does_not_survive_lost_connection()`, `test_require_pairing_commitment_rejects_v1_request()`, `test_mailbox_and_push()`, `test_version_1_peer()` |
| `python/tests/ap_api/test_platform.py` | Konformni test ithaca.ap.platform a novych voleb ap.Device (verify_dns_pin, key_store) proti stejnym vektorum jako testy C++ (tests/ap/connection/test_dns_pin.cpp, tests/crypto_platform, tests/io). | python-core, ap-python | – | `no_session_bus()`, `unique()`, `sample_key()`, `service_fingerprint()`, `PrivateDirectoryTests`, `setUp()`, `test_creates_nested_owner_only_directory_and_is_idempotent()`, `test_tightens_loose_permissions()`, `test_symlink_and_file_are_refused()`, `test_empty_and_missing_paths()`, `SecretStoreTests`, `test_backend_name_matches_platform()`, `test_invalid_arguments_on_every_platform()`, `test_unsupported_creates_nothing()`, `test_create_load_store_delete()`, `PlatformDeviceKeysTests`, `test_invalid_options()`, `test_unsupported_never_falls_back_to_software_keys()`, `test_open_reopen_delete()`, `test_device_key_store_option()`, `LinuxFileTests`, `test_backend_name()`, `test_device_keys_fall_back_to_file_with_reason()`, `test_allow_software_file_false_refuses_file_fallback()`, `test_secret_in_private_file()`, `DnsPinTests`, `test_txt_record_forms()`, `test_foreign_and_broken_records()`, `test_public_hostnames()`, `test_doh_responses()`, `test_lookup_skips_local_names_without_network()`, `test_device_verify_dns_pin_refuses_tofu()` |
| `python/tests/ap_api/test_primitives.py` | Test ithaca.ap.primitives: Base32 (RFC 4648), Crockford, Base45 (RFC 9285), HMAC-SHA1 (RFC 2202), HMAC-SHA512 (RFC 4231), BLAKE2b (RFC 7693), SHA-256 po castech, Argon2id (RFC 9106), zapeceteni pro zarizeni a soukromy soubor; vysledky knihovny porovna s base64, hashlib a hmac Pythonu. | python-core, ap-python, crypto-python | – | `EncodingTests`, `test_base32_rfc4648()`, `test_base32_is_strict()`, `test_crockford()`, `test_base45_rfc9285()`, `test_matches_python_base64_on_random_bytes()`, `HashTests`, `test_hmac_sha1_rfc2202()`, `test_hmac_sha512_rfc4231()`, `test_blake2b_rfc7693()`, `test_hashes_match_python()`, `test_argon2id_rfc9106()`, `GoldenVectorTests`, `test_primitives_json()`, `test_seal_to_device_json()`, `test_verify_key_agreement_signature_before_seal()`, `test_key_agreement_signature_account_json()`, `test_add_account_signature_json()`, `test_seal_round_trip_sizes()`, `PrivateFileTests`, `test_read_and_shred()`, `SameDeviceNameTests`, `test_vectors_match_cpp()`, `test_text_only()`, `Pbkdf2Tests`, `test_matches_hashlib()`, `test_invalid_arguments()`, `NewCryptoAndTextPrimitivesTests`, `test_crockford_strict_ci_and_bit_stream()`, `test_sha256_and_hmac_sha256()`, `test_utf8_and_sanitize_filename()`, `test_aead_pages_and_chunks()`, `test_ithaca_crypto_facade_and_numpy_free_imports()` |
| `python/tests/ap_api/test_session.py` | Test relace mezi zarizenimi: cely retez registrace -> pridani zarizeni -> connect -> incoming_session -> dve ap.core.DeviceSession pres hloupou rouru -> vymena dat; zaporne pripady. | python-core, ap-python | – | `LegPipe`, `message()`, `deliver()`, `Side`, `collect()`, `last()`, `names()`, `pump()`, `pattern()`, `SessionTests`, `setUp()`, `account()`, `config()`, `direct()`, `test_registration_device_add_connect_and_data_over_two_sessions()`, `test_newer_list_arrives_inside_the_envelope_and_goes_to_the_control_automaton()`, `test_device_outside_the_list_is_refused()`, `test_session_with_itself_and_bad_configuration()`, `test_changed_byte()`, `test_changed_byte_during_the_handshake()`, `test_replayed_frame()`, `test_wrong_token()`, `test_time_limit()`, `test_truncation_is_not_a_clean_close()`, `test_output_in_pieces_for_the_leg()`, `test_close_and_transport_end_with_the_time_of_the_call()`, `test_open_session_needs_the_right_event_and_a_registered_device()` |
