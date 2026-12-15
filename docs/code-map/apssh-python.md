# Mapa kódu – ithaca-lib: `apssh-python`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_python["apssh-python"]
        n_python_apssh___init___py["<b>__init__.py</b>"]:::c0
        n_python_apssh__native_py["<b>_native.py</b><br/>library_file_name()<br/>header_path()<br/>library_path()<br/>declarations()<br/>function_names()<br/>_load()<br/>last_error()<br/>check()<br/>… +10"]:::c0
        n_python_apssh_chat_py["<b>chat.py</b><br/>ChatService<br/>free()<br/>start()<br/>close()<br/>settings()<br/>set_enabled()<br/>set_visibility()<br/>set_presence()<br/>… +20"]:::c0
        n_python_apssh_core_py["<b>core.py</b><br/>_Handle<br/>pointer()<br/>free()<br/>DeviceKeys<br/>generate()<br/>from_serialized()<br/>serialize_for_tests()<br/>describe()<br/>… +48"]:::c0
        n_python_apssh_device_py["<b>device.py</b><br/>access_available()<br/>Session<br/>wait_open()<br/>send()<br/>receive()<br/>state()<br/>close()<br/>Device<br/>… +36"]:::c0
        n_python_apssh_errors_py["<b>errors.py</b><br/>ApsshError<br/>detail()<br/>InvalidArgumentError<br/>FormatError<br/>VerificationFailedError<br/>InternalError<br/>LibraryNotFoundError"]:::c0
        n_python_apssh_server_py["<b>server.py</b><br/>Command<br/>result()<br/>ControlServer<br/>receive()<br/>take_output()<br/>tick()<br/>next_wake_ms()<br/>transport_closed()<br/>… +12"]:::c0
    end
    subgraph n_sg_apssh_python_tests["apssh-python-tests"]
        n_python_tests_apssh_api_device_relay_py["device_relay.py"]:::c1
        n_python_tests_apssh_api_flow_relay_py["flow_relay.py"]:::c1
        n_python_tests_apssh_api_test_access_py["test_access.py"]:::c1
        n_python_tests_apssh_api_test_api_py["test_api.py"]:::c1
        n_python_tests_apssh_api_test_chat_py["test_chat.py"]:::c1
        n_python_tests_apssh_api_test_device_py["test_device.py"]:::c1
        n_python_tests_apssh_api_test_flows_py["test_flows.py"]:::c1
        n_python_tests_apssh_api_test_gui_py["test_gui.py"]:::c1
        n_python_tests_apssh_api_test_network_py["test_network.py"]:::c1
        n_python_tests_apssh_api_test_session_py["test_session.py"]:::c1
    end
    n_python_apssh___init___py --> n_python_apssh_core_py
    n_python_apssh_device_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_device_relay_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_device_relay_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_flow_relay_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_flow_relay_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_test_access_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_api_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_api_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_test_api_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_test_chat_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_device_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_flows_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_flows_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_test_flows_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_test_gui_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_network_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_network_py --> n_python_apssh_core_py
    n_python_tests_apssh_api_test_network_py --> n_python_apssh_server_py
    n_python_tests_apssh_api_test_session_py --> n_python_apssh___init___py
    n_python_tests_apssh_api_test_session_py --> n_python_apssh_core_py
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
| `python/apssh/__init__.py` | Verejne rozhrani balicku apssh: fasada Device, sluzba vzdaleneho pristupu AccessService, chat ChatService, moduly core (automaty, spojeni, pomocne funkce) a server (relay) a vyjimky. | – | – | – |
| `python/apssh/_native.py` | Najde hlavicku apssh_c.h a sdilenou knihovnu apssh, nacte ji pres cffi (rezim ABI) a prevadi buffery, JSON a kody chyb. | – | – | `library_file_name()`, `header_path()`, `library_path()`, `declarations()`, `function_names()`, `_load()`, `last_error()`, `check()`, `take()`, `call_bytes()`, `call_text()`, `call_json()`, `text()`, `data()`, `Record`, `decode()`, `encode()`, `json_argument()` |
| `python/apssh/chat.py` | Trida ChatService (relace "chat", historie, pritomnost, udalosti a hacky v Pythonu), run_chat a pomocne funkce ramcu nad funkcemi apssh_chat_* C API. | – | – | `ChatService`, `free()`, `start()`, `close()`, `settings()`, `set_enabled()`, `set_visibility()`, `set_presence()`, `accept()`, `wake()`, `handle_device_event()`, `conversations()`, `history()`, `send()`, `mark_read()`, `delete_conversation()`, `set_typing()`, `peers()`, `wait_events()`, `on()`, `start_hooks()`, `stop_hooks()`, `_dispatch()`, `run_chat()`, `conversation_id_self()`, `conversation_id_device()`, `encode_frame()`, `decode_frame()` |
| `python/apssh/core.py` | Tridy DeviceKeys, ControlClient a DeviceSession (bez site), Connection a SessionConnection (nad siti), funkce compat a pomocne funkce (otisky, parovaci kod, seznam zarizeni, udalosti logu) nad C API. | – | – | `_Handle`, `pointer()`, `free()`, `DeviceKeys`, `generate()`, `from_serialized()`, `serialize_for_tests()`, `describe()`, `generate_service_key()`, `service_public_key()`, `fingerprint()`, `fingerprint_text()`, `pairing_code()`, `describe_device_list()`, `encode_event()`, `relay_line()`, `email_hint()`, `event_catalog()`, `ControlClient`, `receive()`, `take_output()`, `tick()`, `next_wake_ms()`, `transport_closed()`, `close()`, `take_events()`, `take_log()`, `take_wire_messages()`, `state()`, `push_random()`, `start_registration()`, `confirm_registration()`, `cancel_registration()`, `start_device_add()`, `confirm_device_add()`, `confirm_pairing_code()`, `discard_device_add()`, `approve_device_add()`, `reject_device_add()`, `connect()`, `send_hello()`, `open_session()`, `revoke_device()`, `rename_device()`, `accept_peer_device_list()`, `DeviceSession`, `_adopt()`, `send()`, `take_received()`, `compat()`, `_optional_json()`, `Connection`, `wait_events()`, `reconnect_now()`, `SessionConnection`, `wait()` |
| `python/apssh/device.py` | Tridy Device (profil na disku, spojeni s relay, registrace, pridani zarizeni, seznam zarizeni, relace, prikaz na jinem zarizeni), Session a AccessService (cil vzdalenych prikazu) nad funkcemi apssh_device_* a apssh_access_* C API. | – | – | `access_available()`, `Session`, `wait_open()`, `send()`, `receive()`, `state()`, `close()`, `Device`, `status()`, `set_setting()`, `connect()`, `wait_connected()`, `disconnect()`, `reconnect_now()`, `wait_events()`, `register_account()`, `complete_registration()`, `cancel_registration()`, `request_device_add()`, `confirm_device_add()`, `confirm_pairing_code()`, `discard_device_add()`, `pending_requests()`, `approve_device_add()`, `reject_device_add()`, `devices()`, `rename()`, `revoke()`, `reset_account()`, `forget_service_key()`, `connect_to()`, `accept_incoming()`, `reject_incoming()`, `pending_incoming()`, `sessions()`, `exec()`, `end_access()`, `AccessService`, `for_tests()`, `info()`, `set_allow_exec()`, `accept()`, `grants()`, `revoke_all()` |
| `python/apssh/errors.py` | Vyjimka ApsshError a jeji podtridy podle kodu chyby C API (stejne kody jako ithaca::ErrorCode). | – | – | `ApsshError`, `detail()`, `InvalidArgumentError`, `FormatError`, `VerificationFailedError`, `InternalError`, `LibraryNotFoundError` |
| `python/apssh/server.py` | Trida ControlServer (prikazy pro relay a jejich vysledky), typy Command a result() a tovarna create_relay_core nad C API. | – | – | `Command`, `result()`, `ControlServer`, `receive()`, `take_output()`, `tick()`, `next_wake_ms()`, `transport_closed()`, `take_commands()`, `complete()`, `notify()`, `offer_notification()`, `close()`, `take_log()`, `take_wire_messages()`, `state()`, `RelayCore`, `service_public_key()`, `create_connection()`, `create_relay_core()` |
