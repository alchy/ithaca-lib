# Mapa kódu – ithaca-lib: `ap_control-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_control_tests["ap_control-tests"]
        n_tests_ap_control_control_client_test_access_h["<b>control_client_test_access.h</b><br/>ControlClientTestAccess<br/>challenged()<br/>notification()<br/>send()"]:::c10
        n_tests_ap_control_control_test_relay_h["<b>control_test_relay.h</b><br/>roleOf()<br/>Peer<br/>Connection<br/>last()<br/>count()<br/>StoredAccount<br/>StoredRegistration<br/>StoredPairing<br/>… +25"]:::c10
        n_tests_ap_control_example_ap_control_cpp["<b>example_ap_control.cpp</b><br/>TinyRelay<br/>answer()<br/>pump()"]:::c10
        n_tests_ap_control_test_client_cpp["<b>test_client.cpp</b><br/>Scenario<br/>registered()<br/>logged()<br/>audited()<br/>RawRelay<br/>flush()<br/>send()<br/>received()<br/>… +2"]:::c10
        n_tests_ap_control_test_device_session_cpp["<b>test_device_session.cpp</b><br/>LegPipe<br/>message()<br/>deliver()<br/>legCloseReason()<br/>Side<br/>last()<br/>names()<br/>logged()<br/>… +13"]:::c10
        n_tests_ap_control_test_flows_cpp["<b>test_flows.cpp</b><br/>Scenario<br/>startRegistration()<br/>openRegistered()<br/>version4()<br/>startDeviceAdd()<br/>claim()<br/>registration()"]:::c10
        n_tests_ap_control_test_flows_invite_account_cpp["<b>test_flows_invite_account.cpp</b><br/>Scenario<br/>pc()<br/>fetchResult()<br/>decodeResult()<br/>fetchBody()<br/>s()"]:::c10
        n_tests_ap_control_test_flows_v2_cpp["<b>test_flows_v2.cpp</b><br/>logged()<br/>nonceOf()<br/>sentChallenges()<br/>allZero()<br/>Scenario<br/>Scenario()<br/>allVersions()<br/>openRegistered()<br/>… +4"]:::c10
        n_tests_ap_control_test_flows_v3_cpp["<b>test_flows_v3.cpp</b><br/>Scenario<br/>pc()<br/>s()<br/>box()<br/>too_big()"]:::c10
        n_tests_ap_control_test_flows_v4_cpp["<b>test_flows_v4.cpp</b><br/>logged()<br/>sent()<br/>commandIssued()<br/>std::find()<br/>failures()<br/>AccountBox<br/>Scenario<br/>pairUntilSas()<br/>… +8"]:::c10
        n_tests_ap_control_test_messages_cpp["<b>test_messages.cpp</b><br/>requestOfResult()<br/>max_box()<br/>oversized_box()"]:::c10
        n_tests_ap_control_test_messages_v2_cpp["<b>test_messages_v2.cpp</b><br/>roundtripRequest()<br/>roundtripResult()<br/>roundtripNotification()<br/>filled()<br/>max_box()"]:::c10
        n_tests_ap_control_test_messages_v3_cpp["<b>test_messages_v3.cpp</b><br/>handleOf()<br/>statusResult()<br/>decodeResult()<br/>box()"]:::c10
        n_tests_ap_control_test_server_cpp["<b>test_server.cpp</b><br/>RawDevice<br/>flush()<br/>sendRaw()<br/>send()<br/>received()<br/>expectError()<br/>expectResult()<br/>command()<br/>… +9"]:::c10
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_cbor_h["cbor.h"]:::c5
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_control_client_h["control_client.h"]:::c9
        n_include_ithaca_ap_control_control_server_h["control_server.h"]:::c9
        n_include_ithaca_ap_control_device_session_h["device_session.h"]:::c9
        n_include_ithaca_ap_control_messages_h["messages.h"]:::c9
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_device_list_h["device_list.h"]:::c15
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
        n_include_ithaca_ap_secure_pairing_h["pairing.h"]:::c21
        n_include_ithaca_ap_secure_relay_channel_h["relay_channel.h"]:::c21
        n_include_ithaca_ap_secure_seal_h["seal.h"]:::c21
        n_include_ithaca_ap_secure_secret_wrap_h["secret_wrap.h"]:::c21
        n_include_ithaca_ap_secure_signatures_h["signatures.h"]:::c21
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_p256_h["p256.h"]:::c52
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c52
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c52
    end
    n_tests_ap_control_control_client_test_access_h --> n_include_ithaca_ap_control_control_client_h
    n_tests_ap_control_control_client_test_access_h --> n_include_ithaca_ap_secure_pairing_h
    n_tests_ap_control_control_test_relay_h --> n_include_ithaca_ap_control_control_client_h
    n_tests_ap_control_control_test_relay_h --> n_include_ithaca_ap_control_control_server_h
    n_tests_ap_control_control_test_relay_h --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_control_control_test_relay_h --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_control_example_ap_control_cpp --> n_include_ithaca_ap_control_control_client_h
    n_tests_ap_control_example_ap_control_cpp --> n_include_ithaca_ap_control_control_server_h
    n_tests_ap_control_example_ap_control_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_control_example_ap_control_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_ap_control_test_client_cpp --> n_include_ithaca_ap_secure_relay_channel_h
    n_tests_ap_control_test_client_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_control_test_client_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_control_test_client_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_control_test_client_cpp --> n_tests_ap_control_control_test_relay_h
    n_tests_ap_control_test_device_session_cpp --> n_include_ithaca_ap_control_device_session_h
    n_tests_ap_control_test_device_session_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_control_test_device_session_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_control_test_device_session_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_control_test_device_session_cpp --> n_tests_ap_control_control_test_relay_h
    n_tests_ap_control_test_flows_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_control_test_flows_cpp --> n_tests_ap_control_control_test_relay_h
    n_tests_ap_control_test_flows_invite_account_cpp --> n_tests_ap_control_control_client_test_access_h
    n_tests_ap_control_test_flows_invite_account_cpp --> n_tests_ap_control_control_test_relay_h
    n_tests_ap_control_test_flows_v2_cpp --> n_include_ithaca_ap_secure_pairing_h
    n_tests_ap_control_test_flows_v2_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_control_test_flows_v2_cpp --> n_tests_ap_control_control_client_test_access_h
    n_tests_ap_control_test_flows_v2_cpp --> n_tests_ap_control_control_test_relay_h
    n_tests_ap_control_test_flows_v3_cpp --> n_tests_ap_control_control_client_test_access_h
    n_tests_ap_control_test_flows_v3_cpp --> n_tests_ap_control_control_test_relay_h
    n_tests_ap_control_test_flows_v4_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_tests_ap_control_test_flows_v4_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_control_test_flows_v4_cpp --> n_include_ithaca_ap_secure_pairing_h
    n_tests_ap_control_test_flows_v4_cpp --> n_include_ithaca_ap_secure_seal_h
    n_tests_ap_control_test_flows_v4_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_control_test_flows_v4_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_control_test_flows_v4_cpp --> n_tests_ap_control_control_client_test_access_h
    n_tests_ap_control_test_flows_v4_cpp --> n_tests_ap_control_control_test_relay_h
    n_tests_ap_control_test_messages_cpp --> n_include_ithaca_ap_control_messages_h
    n_tests_ap_control_test_messages_v2_cpp --> n_include_ithaca_ap_control_messages_h
    n_tests_ap_control_test_messages_v3_cpp --> n_include_ithaca_ap_control_messages_h
    n_tests_ap_control_test_server_cpp --> n_include_ithaca_ap_control_control_server_h
    n_tests_ap_control_test_server_cpp --> n_include_ithaca_ap_secure_pairing_h
    n_tests_ap_control_test_server_cpp --> n_include_ithaca_ap_secure_relay_channel_h
    n_tests_ap_control_test_server_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_control_test_server_cpp --> n_include_ithaca_ap_secure_signatures_h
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
| `tests/ap/control/control_client_test_access.h` | Jedina definice pristupu testu k ControlClient (friend): stav parovani, kanal, obsluha challenge, libovolny pozadavek na drat, oznameni a vysledky primo do klienta (relay, ktery pravidla nedodrzi). Sdilena vsemi testy, at nevznikne vic ruznych definic tehoz typu (ODR). | ap_control, ap_secure | – | `ControlClientTestAccess`, `challenged()`, `notification()`, `send()` |
| `tests/ap/control/control_test_relay.h` | Testovaci relay v pameti: male uloziste uctu, registraci a parovani, ktere vyrizuje prikazy ControlServer a propojuje je s ControlClient bez site. | ap_control, ap_identity, ap_secure | – | `roleOf()`, `Peer`, `Connection`, `last()`, `count()`, `StoredAccount`, `StoredRegistration`, `StoredPairing`, `StoredMailboxItem`, `TestRelay`, `TestRelay()`, `addAccount()`, `clientAccount()`, `pump()`, `drop()`, `confirmEmail()`, `setRegistrationState()`, `expireRegistration()`, `expirePairing()`, `release()`, `notifyAccount()`, `snapshot()`, `logJson()`, `collect()`, `setList()`, `accountOfDevice()`, `pairingOfDevice()`, `later()`, `complete()`, `handle()`, `handleVersion4()`, `handleVersion2()`, `checkFlow()` |
| `tests/ap/control/example_ap_control.cpp` | Prekladany priklad ze stranky docs/api/ap_control.md: hello a zacatek registrace mezi ControlClient a ControlServer s relay, ktery odpovida na prikazy. | ap_control, crypto | – | `TinyRelay`, `answer()`, `pump()` |
| `tests/ap/control/test_client.cpp` | Test ControlClient: stavy operaci, navazani na pending po vypadku, odmitnuti vadnych zadosti a zprav, keepalive a konce spojeni. | crypto, ap_secure | – | `Scenario`, `registered()`, `logged()`, `audited()`, `RawRelay`, `flush()`, `send()`, `received()`, `answerHello()`, `closed()` |
| `tests/ap/control/test_device_session.cpp` | Test relace mezi zarizenimi (DeviceSession): dve relace proti sobe v pameti pres hloupou rouru, prenos 1 MiB, radne zavreni a utnuti, zaporne pripady a zalozeni z ControlClient. | crypto, ap_secure, ap_identity, ap_control | – | `LegPipe`, `message()`, `deliver()`, `legCloseReason()`, `Side`, `last()`, `names()`, `logged()`, `collect()`, `World`, `setDevice()`, `setKeys()`, `entry()`, `nextList()`, `config()`, `create()`, `open()`, `pump()`, `pattern()`, `data()`, `pipe()` |
| `tests/ap/control/test_flows.cpp` | Test toku ridiciho spojeni: ControlClient proti ControlServer v pameti; bajty zprav a posloupnost logu se porovnavaji s control-flows.json. | ap_secure | – | `Scenario`, `startRegistration()`, `openRegistered()`, `version4()`, `startDeviceAdd()`, `claim()`, `registration()` |
| `tests/ap/control/test_flows_invite_account.cpp` | Test uctu protejsku pozvanky (verze 4): pole peer_user_id ve vysledku invite_fetch a v oznameni invite_request - kodek, povinnost na relay a v klientovi verze 4, vynechani a ignorovani pod verzi 4. | – | – | `Scenario`, `pc()`, `fetchResult()`, `decodeResult()`, `fetchBody()`, `s()` |
| `tests/ap/control/test_flows_v2.cpp` | Test toku verze 2: parovani se zavazkem (QR, kratky kod, neshoda zavazku, jedine otevreni), offline schranka a push, a vyjednani verze s protejskem verze 1. | ap_secure | – | `logged()`, `nonceOf()`, `sentChallenges()`, `allZero()`, `Scenario`, `Scenario()`, `allVersions()`, `openRegistered()`, `startDeviceAdd()`, `box()`, `big()`, `lastIndex()` |
| `tests/ap/control/test_flows_v3.cpp` | Test toku verze 3 mezi ControlClient a ControlServer: box vysledku pozvanky (invite_done -> invite_status / invite_result) a oznameni contact_account_reset; spojeni verze 2 nedostane ani jedno. | – | – | `Scenario`, `pc()`, `s()`, `box()`, `too_big()` |
| `tests/ap/control/test_flows_v4.cpp` | Test toku verze 4: pridani zarizeni vazane na ucet. Zlovolny relay (podvrzeny nebo prehrany zapeceteny ucet, cizi realm, neplatny podpis dohodoveho klice, cizi seznam a obal), pravidla automatu relay pro device_add_account a device_add_signed a jedna chyba pro stary i neplatny podpis. | ap_codec, ap_identity, ap_secure | – | `logged()`, `sent()`, `commandIssued()`, `std::find()`, `failures()`, `AccountBox`, `Scenario`, `pairUntilSas()`, `approve()`, `honestBox()`, `seal()`, `checkAccountRefused()`, `listFor()`, `deliverResult()`, `checkDiscarded()`, `id()` |
| `tests/ap/control/test_messages.cpp` | Test kodeku ridicich zprav: kazdy priklad z messages.json se dekoduje a zakoduje zpet na stejne bajty; vadne priklady a meze se odmitnou. | ap_control | – | `requestOfResult()`, `max_box()`, `oversized_box()` |
| `tests/ap/control/test_messages_v2.cpp` | Test kodeku zprav verze 2: parovani se zavazkem (commit, challenge, reveal, claimed), offline schranka a push, nove chyby; puvodni typy si drzi jmena i hodnoty. | ap_control | – | `roundtripRequest()`, `roundtripResult()`, `roundtripNotification()`, `filled()`, `max_box()` |
| `tests/ap/control/test_messages_v3.cpp` | Test kodeku zprav verze 3: box vysledku pozvanky (invite_done, invite_result, vysledek invite_status) a oznameni contact_account_reset; puvodni typy si drzi jmena i hodnoty a zprava bez boxu se koduje stejne jako ve verzi 2. | ap_control | – | `handleOf()`, `statusResult()`, `decodeResult()`, `box()` |
| `tests/ap/control/test_server.cpp` | Test ControlServer proti rucnimu zarizeni: ktera zprava je kdy dovolena, kroky brany, kontrola vysledku prikazu, casovace, fronta a vadne zpravy. | ap_control, ap_secure | – | `RawDevice`, `flush()`, `sendRaw()`, `send()`, `received()`, `expectError()`, `expectResult()`, `command()`, `helloMessage()`, `helloUnregistered()`, `helloRegistered()`, `logged()`, `pendingFor()`, `registerMessage()`, `device()`, `key()`, `result_box()` |
