# Mapa kódu – ithaca-lib: `ap-python`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_python["ap-python"]
        n_python_ithaca___init___py["<b>__init__.py</b>"]:::c0
        n_python_ithaca_ap___init___py["<b>__init__.py</b><br/>use_library()"]:::c0
        n_python_ithaca_ap__native_py["<b>_native.py</b><br/>library_file_name()<br/>header_path()<br/>library_path()<br/>declarations()<br/>function_names()<br/>_load()<br/>last_error()<br/>last_error_info()<br/>… +11"]:::c0
        n_python_ithaca_ap_core_py["<b>core.py</b><br/>_Handle<br/>pointer()<br/>free()<br/>_HardwareBinding<br/>_cb_signing_public_key()<br/>_cb_agreement_public_key()<br/>_cb_sign()<br/>_cb_agree()<br/>… +80"]:::c0
        n_python_ithaca_ap_device_py["<b>device.py</b><br/>Session<br/>wait_open()<br/>send()<br/>receive()<br/>state()<br/>close()<br/>wake()<br/>Device<br/>… +54"]:::c0
        n_python_ithaca_ap_device_py["<b>device.py</b><br/>Session<br/>wait_open()<br/>send()<br/>receive()<br/>state()<br/>close()<br/>wake()<br/>Device<br/>… +54"]:::c0
        n_python_ithaca_ap_device_py["<b>device.py</b><br/>Session<br/>wait_open()<br/>send()<br/>receive()<br/>state()<br/>close()<br/>wake()<br/>Device<br/>… +54"]:::c0
        n_python_ithaca_ap_errors_py["<b>errors.py</b><br/>ApError<br/>detail()<br/>InvalidArgumentError<br/>NotFoundError<br/>PeerOfflineError<br/>FormatError<br/>VerificationFailedError<br/>InternalError<br/>… +1"]:::c0
        n_python_ithaca_ap_platform_py["<b>platform.py</b><br/>_path()<br/>ensure_private_directory()<br/>is_private_directory()<br/>secret_backend()<br/>load_or_create_secret()<br/>store_secret()<br/>load_secret()<br/>delete_secret()<br/>… +8"]:::c0
        n_python_ithaca_ap_primitives_py["<b>primitives.py</b><br/>_text_argument()<br/>base32_encode()<br/>base32_decode()<br/>crockford_encode()<br/>crockford_decode()<br/>base45_encode()<br/>base45_decode()<br/>hmac_sha1()<br/>… +14"]:::c0
        n_python_ithaca_ap_server_py["<b>server.py</b><br/>Command<br/>result()<br/>ControlServer<br/>receive()<br/>take_output()<br/>tick()<br/>next_wake_ms()<br/>transport_closed()<br/>… +12"]:::c0
    end
    subgraph n_sg_ap_python_tests["ap-python-tests"]
        n_python_tests_ap_api_device_relay_py["device_relay.py"]:::c1
        n_python_tests_ap_api_flow_relay_py["flow_relay.py"]:::c1
        n_python_tests_ap_api_test_api_py["test_api.py"]:::c1
        n_python_tests_ap_api_test_device_py["test_device.py"]:::c1
        n_python_tests_ap_api_test_flows_py["test_flows.py"]:::c1
        n_python_tests_ap_api_test_network_py["test_network.py"]:::c1
        n_python_tests_ap_api_test_pairing_mailbox_py["test_pairing_mailbox.py"]:::c1
        n_python_tests_ap_api_test_platform_py["test_platform.py"]:::c1
        n_python_tests_ap_api_test_primitives_py["test_primitives.py"]:::c1
        n_python_tests_ap_api_test_session_py["test_session.py"]:::c1
    end
    n_python_ithaca_ap___init___py --> n_python_ithaca___init___py
    n_python_ithaca_ap___init___py --> n_python_ithaca_ap_core_py
    n_python_ithaca_ap_device_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_device_relay_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_device_relay_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_flow_relay_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_flow_relay_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_test_api_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_api_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_api_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_api_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_test_device_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_device_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_flows_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_flows_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_flows_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_test_network_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_network_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_network_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_test_pairing_mailbox_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_pairing_mailbox_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_pairing_mailbox_py --> n_python_ithaca_ap_errors_py
    n_python_tests_ap_api_test_pairing_mailbox_py --> n_python_ithaca_ap_server_py
    n_python_tests_ap_api_test_platform_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_platform_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_primitives_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_primitives_py --> n_python_ithaca_ap___init___py
    n_python_tests_ap_api_test_primitives_py --> n_python_ithaca_ap_core_py
    n_python_tests_ap_api_test_session_py --> n_python_ithaca___init___py
    n_python_tests_ap_api_test_session_py --> n_python_ithaca_ap_core_py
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `python/ithaca/__init__.py` | Koren balicku `ithaca`; protokol ap je `ithaca.ap` (`from ithaca import ap`). | – | – | – |
| `python/ithaca/ap/__init__.py` | Verejne rozhrani balicku ap: fasada Device, moduly core (automaty, spojeni, pomocne funkce) a server (relay) a vyjimky. | – | – | `use_library()` |
| `python/ithaca/ap/_native.py` | Najde hlavicku ap_c.h a sdilenou knihovnu ap, nacte ji pres cffi (rezim ABI) a prevadi buffery, JSON a kody chyb. | – | – | `library_file_name()`, `header_path()`, `library_path()`, `declarations()`, `function_names()`, `_load()`, `last_error()`, `last_error_info()`, `check()`, `take()`, `call_bytes()`, `call_text()`, `call_json()`, `text()`, `data()`, `Record`, `decode()`, `encode()`, `json_argument()` |
| `python/ithaca/ap/core.py` | Tridy DeviceKeys, ControlClient a DeviceSession (bez site), Connection a SessionConnection (nad siti), funkce compat a pomocne funkce (otisky, parovaci kod, seznam zarizeni, udalosti logu) nad C API. | – | – | `_Handle`, `pointer()`, `free()`, `_HardwareBinding`, `_cb_signing_public_key()`, `_cb_agreement_public_key()`, `_cb_sign()`, `_cb_agree()`, `_cb_key_store_name()`, `_cb_destroy()`, `_cb_delete_keys()`, `HardwareKeys`, `_make_c_callbacks()`, `_release_hardware_binding()`, `DeviceKeys`, `generate()`, `from_serialized()`, `from_callbacks()`, `serialize_for_tests()`, `describe()`, `delete_hardware()`, `p256_der_to_raw64()`, `generate_service_key()`, `service_public_key()`, `fingerprint()`, `fingerprint_text()`, `pairing_code()`, `pairing_commit()`, `verify_pairing_commit()`, `pairing_sas()`, `_qr_params()`, `pairing_qr_text()`, `parse_pairing_qr()`, `verify_pairing_qr()`, `connect_failure_name()`, `describe_device_list()`, `encode_event()`, `AppEventCatalog`, `encode()`, `relay_line()`, `email_hint()`, `event_catalog()`, `ControlClient`, `receive()`, `take_output()`, `tick()`, `next_wake_ms()`, `transport_closed()`, `close()`, `take_events()`, `take_log()`, `take_wire_messages()`, `state()`, `push_random()`, `start_registration()`, `confirm_registration()`, `cancel_registration()`, `start_device_add()`, `confirm_device_add()`, `confirm_pairing_code()`, `discard_device_add()`, `approve_device_add()`, `reject_device_add()`, `connect()`, `send_hello()`, `open_session()`, `revoke_device()`, `rename_device()`, `accept_peer_device_list()`, `claim_device_add()`, `verify_pairing_qr()`, `register_push()`, `unregister_push()`, `mailbox_put()`, `mailbox_fetch()`, `mailbox_ack()`, `DeviceSession`, `_adopt()`, `send()`, `take_received()`, `compat()`, `_optional_json()`, `Connection`, `wait_events()`, `reconnect_now()`, `SessionConnection`, `wait()`, `wake()` |
| `python/ithaca/ap/device.py` | Tridy Device (profil na disku, spojeni s relay, registrace, pridani zarizeni, seznam zarizeni, relace) a Session nad funkcemi ap_device_* C API. | – | – | `Session`, `wait_open()`, `send()`, `receive()`, `state()`, `close()`, `wake()`, `Device`, `set_primary_pin()`, `set_secondary_relay()`, `set_invisible()`, `set_contact_peers()`, `delete_hardware_keys()`, `p256_der_to_raw64()`, `last_error_info()`, `gateway_state()`, `invisible()`, `status()`, `set_setting()`, `connect()`, `wait_connected()`, `disconnect()`, `reconnect_now()`, `wait_events()`, `register_account()`, `complete_registration()`, `cancel_registration()`, `request_device_add()`, `confirm_device_add()`, `confirm_pairing_code()`, `discard_device_add()`, `pending_requests()`, `approve_device_add()`, `reject_device_add()`, `claim_device_add()`, `verify_pairing_qr()`, `register_push()`, `unregister_push()`, `mailbox_put()`, `seal_to_device()`, `open_from_device()`, `mailbox_fetch()`, `mailbox_ack()`, `devices()`, `rename()`, `revoke()`, `reset_account()`, `forget_service_key()`, `invite_create()`, `invite_cancel()`, `invite_fetch()`, `invite_accept()`, `invite_done()`, `invite_reject()`, `invite_status()`, `contact_remove()`, `group_edges_sync()`, `connect_to()`, `accept_incoming()`, `reject_incoming()`, `pending_incoming()`, `sessions()` |
| `python/ithaca/ap/device.py` | Tridy Device (profil na disku, spojeni s relay, registrace, pridani zarizeni, seznam zarizeni, relace) a Session nad funkcemi ap_device_* C API. | – | – | `Session`, `wait_open()`, `send()`, `receive()`, `state()`, `close()`, `wake()`, `Device`, `set_primary_pin()`, `set_secondary_relay()`, `set_invisible()`, `set_contact_peers()`, `delete_hardware_keys()`, `p256_der_to_raw64()`, `last_error_info()`, `gateway_state()`, `invisible()`, `status()`, `set_setting()`, `connect()`, `wait_connected()`, `disconnect()`, `reconnect_now()`, `wait_events()`, `register_account()`, `complete_registration()`, `cancel_registration()`, `request_device_add()`, `confirm_device_add()`, `confirm_pairing_code()`, `discard_device_add()`, `pending_requests()`, `approve_device_add()`, `reject_device_add()`, `claim_device_add()`, `verify_pairing_qr()`, `register_push()`, `unregister_push()`, `mailbox_put()`, `seal_to_device()`, `open_from_device()`, `mailbox_fetch()`, `mailbox_ack()`, `devices()`, `rename()`, `revoke()`, `reset_account()`, `forget_service_key()`, `invite_create()`, `invite_cancel()`, `invite_fetch()`, `invite_accept()`, `invite_done()`, `invite_reject()`, `invite_status()`, `contact_remove()`, `group_edges_sync()`, `connect_to()`, `accept_incoming()`, `reject_incoming()`, `pending_incoming()`, `sessions()` |
| `python/ithaca/ap/device.py` | Tridy Device (profil na disku, spojeni s relay, registrace, pridani zarizeni, seznam zarizeni, relace) a Session nad funkcemi ap_device_* C API. | – | – | `Session`, `wait_open()`, `send()`, `receive()`, `state()`, `close()`, `wake()`, `Device`, `set_primary_pin()`, `set_secondary_relay()`, `set_invisible()`, `set_contact_peers()`, `delete_hardware_keys()`, `p256_der_to_raw64()`, `last_error_info()`, `gateway_state()`, `invisible()`, `status()`, `set_setting()`, `connect()`, `wait_connected()`, `disconnect()`, `reconnect_now()`, `wait_events()`, `register_account()`, `complete_registration()`, `cancel_registration()`, `request_device_add()`, `confirm_device_add()`, `confirm_pairing_code()`, `discard_device_add()`, `pending_requests()`, `approve_device_add()`, `reject_device_add()`, `claim_device_add()`, `verify_pairing_qr()`, `register_push()`, `unregister_push()`, `mailbox_put()`, `seal_to_device()`, `open_from_device()`, `mailbox_fetch()`, `mailbox_ack()`, `devices()`, `rename()`, `revoke()`, `reset_account()`, `forget_service_key()`, `invite_create()`, `invite_cancel()`, `invite_fetch()`, `invite_accept()`, `invite_done()`, `invite_reject()`, `invite_status()`, `contact_remove()`, `group_edges_sync()`, `connect_to()`, `accept_incoming()`, `reject_incoming()`, `pending_incoming()`, `sessions()` |
| `python/ithaca/ap/errors.py` | Vyjimka ApError a jeji podtridy podle kodu chyby C API (stejne kody jako ithaca::ErrorCode). | – | – | `ApError`, `detail()`, `InvalidArgumentError`, `NotFoundError`, `PeerOfflineError`, `FormatError`, `VerificationFailedError`, `InternalError`, `LibraryNotFoundError` |
| `python/ithaca/ap/platform.py` | Funkce a trida PlatformDeviceKeys nad ap_c.h: tajemstvi v ulozisti OS, klice zarizeni v cipu nebo klicence, slozka jen pro uzivatele a rozbor / dotaz zaznamu DNS TXT `_ap.<domena>`. | – | – | `_path()`, `ensure_private_directory()`, `is_private_directory()`, `secret_backend()`, `load_or_create_secret()`, `store_secret()`, `load_secret()`, `delete_secret()`, `_key_options()`, `PlatformDeviceKeys`, `open()`, `delete()`, `parse_dns_txt_pin()`, `is_public_dns_hostname()`, `parse_doh_pin_response()`, `lookup_dns_pin()` |
| `python/ithaca/ap/primitives.py` | Funkce base32/crockford/base45, hmac_sha1/hmac_sha512, blake2b, Sha256Stream, argon2id, seal_to_device/open_from_device a read_private_file/shred_file nad C API. | – | – | `_text_argument()`, `base32_encode()`, `base32_decode()`, `crockford_encode()`, `crockford_decode()`, `base45_encode()`, `base45_decode()`, `hmac_sha1()`, `hmac_sha512()`, `blake2b()`, `Sha256Stream`, `_stream()`, `update()`, `finish()`, `reset()`, `close()`, `argon2id()`, `seal_to_device()`, `verify_key_agreement_signature()`, `open_from_device()`, `read_private_file()`, `shred_file()` |
| `python/ithaca/ap/server.py` | Trida ControlServer (prikazy pro relay a jejich vysledky), typy Command a result() a tovarna create_relay_core nad C API. | – | – | `Command`, `result()`, `ControlServer`, `receive()`, `take_output()`, `tick()`, `next_wake_ms()`, `transport_closed()`, `take_commands()`, `complete()`, `notify()`, `offer_notification()`, `close()`, `take_log()`, `take_wire_messages()`, `state()`, `RelayCore`, `service_public_key()`, `create_connection()`, `create_relay_core()` |
