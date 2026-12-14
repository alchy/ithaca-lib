# Mapa kódu – ithaca-lib: `apssh_control-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_control_tests["apssh_control-tests"]
        n_tests_apssh_control_control_test_relay_h["<b>control_test_relay.h</b><br/>roleOf()<br/>Peer<br/>Connection<br/>last()<br/>count()<br/>StoredAccount<br/>StoredRegistration<br/>StoredPairing<br/>… +22"]:::c13
        n_tests_apssh_control_example_apssh_control_cpp["<b>example_apssh_control.cpp</b><br/>TinyRelay<br/>answer()<br/>pump()"]:::c13
        n_tests_apssh_control_test_client_cpp["<b>test_client.cpp</b><br/>Scenario<br/>registered()<br/>logged()<br/>audited()<br/>RawRelay<br/>RawRelay()<br/>flush()<br/>send()<br/>… +3"]:::c13
        n_tests_apssh_control_test_device_session_cpp["<b>test_device_session.cpp</b><br/>LegPipe<br/>message()<br/>deliver()<br/>legCloseReason()<br/>Side<br/>last()<br/>names()<br/>logged()<br/>… +13"]:::c13
        n_tests_apssh_control_test_flows_cpp["<b>test_flows.cpp</b><br/>Scenario<br/>startRegistration()<br/>openRegistered()<br/>startDeviceAdd()<br/>registration()"]:::c13
        n_tests_apssh_control_test_messages_cpp["<b>test_messages.cpp</b><br/>requestOfResult()"]:::c13
        n_tests_apssh_control_test_server_cpp["<b>test_server.cpp</b><br/>RawDevice<br/>flush()<br/>sendRaw()<br/>send()<br/>received()<br/>expectError()<br/>expectResult()<br/>command()<br/>… +8"]:::c13
    end
    subgraph n_sg_apssh_control["apssh_control"]
        n_include_ithaca_apssh_control_control_client_h["control_client.h"]:::c12
        n_include_ithaca_apssh_control_control_server_h["control_server.h"]:::c12
        n_include_ithaca_apssh_control_device_session_h["device_session.h"]:::c12
        n_include_ithaca_apssh_control_messages_h["messages.h"]:::c12
    end
    subgraph n_sg_apssh_identity["apssh_identity"]
        n_include_ithaca_apssh_identity_device_list_h["device_list.h"]:::c18
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_fingerprint_h["fingerprint.h"]:::c24
        n_include_ithaca_apssh_secure_relay_channel_h["relay_channel.h"]:::c24
        n_include_ithaca_apssh_secure_secret_wrap_h["secret_wrap.h"]:::c24
        n_include_ithaca_apssh_secure_signatures_h["signatures.h"]:::c24
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_p256_h["p256.h"]:::c41
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c41
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c41
    end
    n_tests_apssh_control_control_test_relay_h --> n_include_ithaca_apssh_control_control_client_h
    n_tests_apssh_control_control_test_relay_h --> n_include_ithaca_apssh_control_control_server_h
    n_tests_apssh_control_control_test_relay_h --> n_include_ithaca_apssh_identity_device_list_h
    n_tests_apssh_control_control_test_relay_h --> n_include_ithaca_apssh_secure_fingerprint_h
    n_tests_apssh_control_example_apssh_control_cpp --> n_include_ithaca_apssh_control_control_client_h
    n_tests_apssh_control_example_apssh_control_cpp --> n_include_ithaca_apssh_control_control_server_h
    n_tests_apssh_control_example_apssh_control_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_apssh_control_example_apssh_control_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_apssh_control_test_client_cpp --> n_include_ithaca_apssh_secure_relay_channel_h
    n_tests_apssh_control_test_client_cpp --> n_include_ithaca_apssh_secure_secret_wrap_h
    n_tests_apssh_control_test_client_cpp --> n_include_ithaca_apssh_secure_signatures_h
    n_tests_apssh_control_test_client_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_apssh_control_test_client_cpp --> n_tests_apssh_control_control_test_relay_h
    n_tests_apssh_control_test_device_session_cpp --> n_include_ithaca_apssh_control_device_session_h
    n_tests_apssh_control_test_device_session_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_tests_apssh_control_test_device_session_cpp --> n_include_ithaca_apssh_secure_signatures_h
    n_tests_apssh_control_test_device_session_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_apssh_control_test_device_session_cpp --> n_tests_apssh_control_control_test_relay_h
    n_tests_apssh_control_test_flows_cpp --> n_include_ithaca_apssh_secure_secret_wrap_h
    n_tests_apssh_control_test_flows_cpp --> n_tests_apssh_control_control_test_relay_h
    n_tests_apssh_control_test_messages_cpp --> n_include_ithaca_apssh_control_messages_h
    n_tests_apssh_control_test_server_cpp --> n_include_ithaca_apssh_control_control_server_h
    n_tests_apssh_control_test_server_cpp --> n_include_ithaca_apssh_secure_relay_channel_h
    n_tests_apssh_control_test_server_cpp --> n_include_ithaca_apssh_secure_signatures_h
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
| `tests/apssh/control/control_test_relay.h` | Testovaci relay v pameti: male uloziste uctu, registraci a parovani, ktere vyrizuje prikazy ControlServer a propojuje je s ControlClient bez site. | apssh_control, apssh_identity, apssh_secure | – | `roleOf()`, `Peer`, `Connection`, `last()`, `count()`, `StoredAccount`, `StoredRegistration`, `StoredPairing`, `TestRelay`, `TestRelay()`, `addAccount()`, `clientAccount()`, `pump()`, `drop()`, `confirmEmail()`, `setRegistrationState()`, `expireRegistration()`, `expirePairing()`, `release()`, `notifyAccount()`, `snapshot()`, `logJson()`, `collect()`, `setList()`, `accountOfDevice()`, `pairingOfDevice()`, `later()`, `complete()`, `handle()`, `checkFlow()` |
| `tests/apssh/control/example_apssh_control.cpp` | Prekladany priklad ze stranky docs/api/apssh_control.md: hello a zacatek registrace mezi ControlClient a ControlServer s relay, ktery odpovida na prikazy. | apssh_control, crypto | – | `TinyRelay`, `answer()`, `pump()` |
| `tests/apssh/control/test_client.cpp` | Test ControlClient: stavy operaci, navazani na pending po vypadku, odmitnuti vadnych zadosti a zprav, keepalive a konce spojeni. | crypto, apssh_secure | – | `Scenario`, `registered()`, `logged()`, `audited()`, `RawRelay`, `RawRelay()`, `flush()`, `send()`, `received()`, `answerHello()`, `closed()` |
| `tests/apssh/control/test_device_session.cpp` | Test relace mezi zarizenimi (DeviceSession): dve relace proti sobe v pameti pres hloupou rouru, prenos 1 MiB, radne zavreni a utnuti, zaporne pripady a zalozeni z ControlClient. | crypto, apssh_secure, apssh_identity, apssh_control | – | `LegPipe`, `message()`, `deliver()`, `legCloseReason()`, `Side`, `last()`, `names()`, `logged()`, `collect()`, `World`, `setDevice()`, `setKeys()`, `entry()`, `nextList()`, `config()`, `create()`, `open()`, `pump()`, `pattern()`, `data()`, `pipe()` |
| `tests/apssh/control/test_flows.cpp` | Test toku ridiciho spojeni: ControlClient proti ControlServer v pameti; bajty zprav a posloupnost logu se porovnavaji s control-flows.json. | apssh_secure | – | `Scenario`, `startRegistration()`, `openRegistered()`, `startDeviceAdd()`, `registration()` |
| `tests/apssh/control/test_messages.cpp` | Test kodeku ridicich zprav: kazdy priklad z messages.json se dekoduje a zakoduje zpet na stejne bajty; vadne priklady a meze se odmitnou. | apssh_control | – | `requestOfResult()` |
| `tests/apssh/control/test_server.cpp` | Test ControlServer proti rucnimu zarizeni: ktera zprava je kdy dovolena, kroky brany, kontrola vysledku prikazu, casovace, fronta a vadne zpravy. | apssh_control, apssh_secure | – | `RawDevice`, `flush()`, `sendRaw()`, `send()`, `received()`, `expectError()`, `expectResult()`, `command()`, `helloMessage()`, `helloUnregistered()`, `helloRegistered()`, `logged()`, `pendingFor()`, `registerMessage()`, `device()`, `key()` |
