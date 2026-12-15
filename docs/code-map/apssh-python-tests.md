# Mapa kódu – ithaca-lib: `apssh-python-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_python_tests["apssh-python-tests"]
        n_python_tests_apssh_api_device_relay_py["<b>device_relay.py</b><br/>now_ms()<br/>_Connection<br/>flush()<br/>state()<br/>notify()<br/>DeviceRelay<br/>_offline()<br/>_set_list()<br/>… +8"]:::c1
        n_python_tests_apssh_api_flow_relay_py["<b>flow_relay.py</b><br/>load_fixture()<br/>Peer<br/>Connection<br/>last()<br/>TestRelay<br/>seconds()<br/>at()<br/>bytes()<br/>… +20"]:::c1
        n_python_tests_apssh_api_test_access_py["<b>test_access.py</b><br/>Acceptor<br/>run()<br/>close()<br/>AccessFlow<br/>setUp()<br/>tearDown()<br/>profile()<br/>open()<br/>… +11"]:::c1
        n_python_tests_apssh_api_test_api_py["<b>test_api.py</b><br/>ApiSurfaceTests<br/>setUp()<br/>test_header_declares_each_function_once()<br/>test_library_exports_every_declared_function()<br/>test_python_package_uses_exactly_the_declared_functions()<br/>test_library_exports_nothing_else()<br/>test_commands_and_statuses_match_the_core()<br/>LogEventTests<br/>… +11"]:::c1
        n_python_tests_apssh_api_test_chat_py["<b>test_chat.py</b><br/>Node<br/>start()<br/>halt()<br/>seen()<br/>wait()<br/>ChatFlow<br/>setUp()<br/>tearDown()<br/>… +17"]:::c1
        n_python_tests_apssh_api_test_device_py["<b>test_device.py</b><br/>open_device()<br/>Watch<br/>wait()<br/>wait_until()<br/>receive_exactly()<br/>register()<br/>DeviceFlow<br/>setUp()<br/>… +14"]:::c1
        n_python_tests_apssh_api_test_flows_py["<b>test_flows.py</b><br/>FlowTests<br/>setUp()<br/>check_flow()<br/>open_registered()<br/>start_device_add()<br/>start_registration()<br/>test_every_flow_of_the_fixture_has_a_test()<br/>test_registration()<br/>… +17"]:::c1
        n_python_tests_apssh_api_test_gui_py["<b>test_gui.py</b><br/>wait_until()<br/>Gui<br/>request()<br/>state()<br/>act()<br/>output()<br/>interrupt()<br/>kill()<br/>… +14"]:::c1
        n_python_tests_apssh_api_test_network_py["<b>test_network.py</b><br/>now_ms()<br/>Backend<br/>_account_of()<br/>_flush()<br/>_handle()<br/>relay()<br/>device_keys()<br/>device_config()<br/>… +15"]:::c1
        n_python_tests_apssh_api_test_session_py["<b>test_session.py</b><br/>LegPipe<br/>message()<br/>deliver()<br/>Side<br/>collect()<br/>last()<br/>names()<br/>pump()<br/>… +19"]:::c1
    end
    subgraph n_sg_apssh_python["apssh-python"]
        n_python_apssh___init___py["__init__.py"]:::c0
        n_python_apssh_core_py["core.py"]:::c0
        n_python_apssh_server_py["server.py"]:::c0
    end
    subgraph n_sg_apssh_transport_tests["apssh_transport-tests"]
        n_tests_apssh_transport_tls_test_server_py["tls_test_server.py"]:::c29
    end
    n_python_tests_apssh_api_device_relay_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_device_relay_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_device_relay_py --> n_python_tests_apssh_api_flow_relay_py
    n_python_tests_apssh_api_device_relay_py --> n_tests_apssh_transport_tls_test_server_py
    n_python_tests_apssh_api_flow_relay_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_flow_relay_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_test_access_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_access_py --> n_python_tests_apssh_api_device_relay_py
    n_python_tests_apssh_api_test_access_py --> n_python_tests_apssh_api_test_device_py
    n_python_tests_apssh_api_test_api_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_api_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_test_api_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_test_api_py --> n_python_tests_apssh_api_flow_relay_py
    n_python_tests_apssh_api_test_chat_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_chat_py --> n_python_tests_apssh_api_device_relay_py
    n_python_tests_apssh_api_test_chat_py --> n_python_tests_apssh_api_test_device_py
    n_python_tests_apssh_api_test_device_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_device_py --> n_python_tests_apssh_api_device_relay_py
    n_python_tests_apssh_api_test_flows_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_flows_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_test_flows_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_test_flows_py --> n_python_tests_apssh_api_flow_relay_py
    n_python_tests_apssh_api_test_gui_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_gui_py --> n_python_tests_apssh_api_device_relay_py
    n_python_tests_apssh_api_test_network_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_network_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_test_network_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_test_network_py --> n_python_tests_apssh_api_flow_relay_py
    n_python_tests_apssh_api_test_network_py --> n_tests_apssh_transport_tls_test_server_py
    n_python_tests_apssh_api_test_session_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_session_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_test_session_py --> n_python_tests_apssh_api_flow_relay_py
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
| `python/tests/apssh_api/device_relay.py` | Obsluha ridicich spojeni za testovacim serverem TLS + WebSocket: automat relay z apssh.server a uloziste v pameti (ucty, registrace, parovani, pritomnost, odvolani) pro testy apssh.Device a programu apssh. | apssh-python, apssh_transport-tests | – | `now_ms()`, `_Connection`, `flush()`, `state()`, `notify()`, `DeviceRelay`, `_offline()`, `_set_list()`, `_account_of_device()`, `_pairing_of_device()`, `_members()`, `_computers()`, `_tell_status()`, `_list_changed()`, `_handle()`, `start()` |
| `python/tests/apssh_api/flow_relay.py` | Male uloziste relay a propojeni ControlClient s ControlServer v pameti pres API Pythonu; zaznam toku ve tvaru control-flows.json. | apssh-python | – | `load_fixture()`, `Peer`, `Connection`, `last()`, `TestRelay`, `seconds()`, `at()`, `bytes()`, `add_account()`, `client_account()`, `open()`, `collect()`, `pump()`, `confirm_email()`, `drop()`, `expire_registration()`, `expire_pairing()`, `later()`, `release()`, `snapshot()`, `_set_list()`, `_account_of_device()`, `_pairing_of_device()`, `_notify()`, `_complete()`, `handle()`, `_log_entry()`, `expected_flow()` |
| `python/tests/apssh_api/test_access.py` | Test vzdaleneho pristupu proti malemu relay na 127.0.0.1: heslo jen poprve a pak povoleni, spatna hesla a blokace, ktera prezije restart sluzby, vychozi zakaz, zruseni a odvolani povoleni, program apssh exec a listen --allow-exec. | apssh-python | – | `Acceptor`, `run()`, `close()`, `AccessFlow`, `setUp()`, `tearDown()`, `profile()`, `open()`, `pair()`, `serve()`, `reason()`, `test_password_only_the_first_time_then_grant_end_and_revoke()`, `test_three_bad_passwords_block_and_the_block_survives_a_restart()`, `test_remote_commands_are_denied_by_default()`, `program()`, `finish()`, `test_program_exec_against_a_target_with_the_test_verifier()`, `test_program_shell_against_a_target_with_the_test_verifier()`, `test_program_listen_denies_by_default_and_asks_for_the_password_when_allowed()` |
| `python/tests/apssh_api/test_api.py` | Test shody seznamu funkci apssh_c.h s balickem apssh, udalosti logu proti log-events.json, otisku, klicu a prevodu chyb na vyjimky. | apssh-python | – | `ApiSurfaceTests`, `setUp()`, `test_header_declares_each_function_once()`, `test_library_exports_every_declared_function()`, `test_python_package_uses_exactly_the_declared_functions()`, `test_library_exports_nothing_else()`, `test_commands_and_statuses_match_the_core()`, `LogEventTests`, `test_catalog_equals_the_fixture()`, `test_every_event_encodes_to_the_fixture_message()`, `test_email_hint()`, `test_missing_text_field_is_empty_and_other_types_are_required()`, `test_wrong_fields_are_errors()`, `HelperTests`, `test_device_keys()`, `test_service_key_and_fingerprints()`, `test_device_list()`, `test_errors_carry_code_name_and_text()`, `test_garbage_from_the_network_closes_the_connection()` |
| `python/tests/apssh_api/test_chat.py` | Test chatu: ziva zprava a doruceni, fronta pro offline zarizeni, Poznamky pres treti zarizeni, vypnuty a nikdy nezapnuty chat, restart a smazane uloziste, log bez obsahu, pritomnost, pise, hacky, asyncio a ramce proti zlatym vektorum. | apssh-python | – | `Node`, `start()`, `halt()`, `seen()`, `wait()`, `ChatFlow`, `setUp()`, `tearDown()`, `profile()`, `open()`, `node()`, `account()`, `pair_id()`, `log_text()`, `test_live_message_offline_queue_restart_and_clean_log()`, `test_deleted_store_gets_its_messages_back_with_a_new_stream()`, `test_notes_reach_a_third_device_through_another()`, `test_disabled_and_never_enabled_chat()`, `test_presence_typing_hooks_and_asyncio()`, `test_delete_conversation_frees_it_and_peers_fill_it_again()`, `test_second_service_on_one_profile_is_busy()`, `test_device_free_closes_the_chat_waiting_in_another_thread()`, `test_one_device_does_not_take_all_session_slots()`, `ChatFrames`, `test_frames_match_the_golden_vectors()` |
| `python/tests/apssh_api/test_device.py` | Test fasady Device a radkoveho programu apssh proti malemu relay na 127.0.0.1: dva profily na disku, registrace, pridani zarizeni se schvalenim, novy start ze stavu na disku, relace s 1 MiB obema smery, prejmenovani, odvolani, zamek profilu a zmena klice sluzby. | apssh-python | – | `open_device()`, `Watch`, `wait()`, `wait_until()`, `receive_exactly()`, `register()`, `DeviceFlow`, `setUp()`, `tearDown()`, `profile()`, `device()`, `close()`, `test_whole_flow_of_two_devices()`, `test_rejected_device_add_and_cancelled_registration()`, `test_profile_lock_and_missing_profile()`, `test_changed_service_key_is_an_error()`, `test_settings_and_operations_without_connection()`, `ProgramFlow`, `start()`, `finish()`, `run_program()`, `test_whole_flow_with_the_program()` |
| `python/tests/apssh_api/test_flows.py` | Test vsech jedenacti toku z control-flows.json (registrace, pridani zarizeni, spojeni, vypadek): apssh.core.ControlClient proti apssh.server.ControlServer v pameti, bajty zprav a log proti vektoru. | apssh-python | – | `FlowTests`, `setUp()`, `check_flow()`, `open_registered()`, `start_device_add()`, `start_registration()`, `test_every_flow_of_the_fixture_has_a_test()`, `test_registration()`, `test_registration_reset()`, `test_registration_expired()`, `test_registration_cancelled()`, `test_registration_throttled()`, `test_device_add_rejected()`, `test_device_add_expired()`, `test_device_add_two_computers_stale_list()`, `test_pending_after_outage()`, `registration()`, `test_device_add_approved()`, `test_connect()`, `test_operation_never_ends_without_the_result_of_the_relay()`, `test_log_time_is_the_time_of_the_call()`, `test_calls_with_their_own_time()`, `test_rename_and_revoke_a_device()`, `test_offer_notification_returns_whether_it_was_sent()`, `test_discard_device_add_with_the_time_of_the_call()` |
| `python/tests/apssh_api/test_gui.py` | Test weboveho rozhrani apssh gui: odkaz s tokenem, registrace, pridani zarizeni se schvalenim, zkouska spojeni s prijetim a odmitnutim, prikaz na jinem zarizeni s testovacim overovacem (APSSH_TEST_ACCESS_PASSWORD), zamek profilu, radny konec po Ctrl+C a zadne tajemstvi v logu, vystupu ani odpovedich. | apssh-python | – | `wait_until()`, `Gui`, `request()`, `state()`, `act()`, `output()`, `interrupt()`, `kill()`, `GuiFlow`, `setUp()`, `tearDown()`, `profile()`, `gui()`, `test_page_security_lock_and_clean_end()`, `test_register_add_test_and_exec_through_the_api()`, `BasicProxy`, `accept()`, `serve()`, `pipe()`, `close()`, `GuiThroughProxy`, `test_everything_goes_through_the_proxy()` |
| `python/tests/apssh_api/test_network.py` | Test funkci nad siti: compat, apssh.core.Connection proti automatu relay za testovacim serverem TLS + WebSocket na 127.0.0.1, relace dvou zarizeni pres datovou nohu, asyncio, overeni certifikatu. | apssh-python, apssh_transport-tests | – | `now_ms()`, `Backend`, `_account_of()`, `_flush()`, `_handle()`, `relay()`, `device_keys()`, `device_config()`, `wait_event()`, `collect()`, `has_event()`, `CompatTests`, `test_compat_returns_the_service_key()`, `test_certificate_is_verified()`, `test_errors()`, `ConnectionTests`, `test_hello_registration_and_close()`, `test_configuration_errors()`, `test_unreachable_relay_retries_and_closes_at_once()`, `test_asyncio_wait()`, `SessionTests`, `test_two_devices_exchange_data_over_the_leg()`, `test_leg_close_codes()` |
| `python/tests/apssh_api/test_session.py` | Test relace mezi zarizenimi: cely retez registrace -> pridani zarizeni -> connect -> incoming_session -> dve apssh.core.DeviceSession pres hloupou rouru -> vymena dat; zaporne pripady. | apssh-python | – | `LegPipe`, `message()`, `deliver()`, `Side`, `collect()`, `last()`, `names()`, `pump()`, `pattern()`, `SessionTests`, `setUp()`, `account()`, `config()`, `direct()`, `test_registration_device_add_connect_and_data_over_two_sessions()`, `test_newer_list_arrives_inside_the_envelope_and_goes_to_the_control_automaton()`, `test_device_outside_the_list_is_refused()`, `test_session_with_itself_and_bad_configuration()`, `test_changed_byte()`, `test_changed_byte_during_the_handshake()`, `test_replayed_frame()`, `test_wrong_token()`, `test_time_limit()`, `test_truncation_is_not_a_clean_close()`, `test_output_in_pieces_for_the_leg()`, `test_close_and_transport_end_with_the_time_of_the_call()`, `test_open_session_needs_the_right_event_and_a_registered_device()` |
