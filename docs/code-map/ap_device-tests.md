# Mapa kódu – ithaca-lib: `ap_device-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_device_tests["ap_device-tests"]
        n_tests_ap_device_test_device_cpp["<b>test_device.cpp</b><br/>openDevice()<br/>dir()<br/>empty()<br/>dir2()<br/>own_dir()<br/>largest()"]:::c12
        n_tests_ap_device_test_direct_path_cpp["<b>test_direct_path.cpp</b><br/>path()"]:::c12
        n_tests_ap_device_test_route_share_cpp["<b>test_route_share.cpp</b><br/>sample()"]:::c12
        n_tests_ap_device_test_session_cpp["<b>test_session.cpp</b><br/>pattern()<br/>out()<br/>readExactly()<br/>elapsedMs()<br/>caller_keys()<br/>target_keys()<br/>only()"]:::c12
        n_tests_ap_network_test_device_dns_pin_cpp["<b>test_device_dns_pin.cpp</b><br/>FakeDns<br/>resolver()<br/>worldServiceKey()<br/>openDevice()<br/>dir()<br/>Case<br/>manual_dir()<br/>off_dir()"]:::c12
        n_tests_ap_network_test_device_network_cpp["<b>test_device_network.cpp</b><br/>dir()"]:::c12
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_cbor_h["cbor.h"]:::c5
    end
    subgraph n_sg_ap_connection_tests["ap_connection-tests"]
        n_tests_ap_network_network_test_util_h["network_test_util.h"]:::c8
    end
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_device_h["device.h"]:::c11
        n_include_ithaca_ap_device_route_share_h["route_share.h"]:::c11
        n_include_ithaca_ap_device_session_h["session.h"]:::c11
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_device_list_h["device_list.h"]:::c15
    end
    subgraph n_sg_ap_profile["ap_profile"]
        n_include_ithaca_ap_profile_profile_h["profile.h"]:::c19
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
        n_include_ithaca_ap_secure_seal_h["seal.h"]:::c21
        n_include_ithaca_ap_secure_secret_wrap_h["secret_wrap.h"]:::c21
        n_include_ithaca_ap_secure_signatures_h["signatures.h"]:::c21
    end
    subgraph n_sg_ap_testkit["ap_testkit"]
        n_include_ithaca_testkit_session_pair_h["session_pair.h"]:::c23
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c52
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_private_file_h["private_file.h"]:::c69
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c97
    end
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_device_device_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_identity_device_list_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_profile_profile_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_secure_seal_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_io_private_file_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_util_utf8_path_h
    n_tests_ap_device_test_route_share_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_tests_ap_device_test_route_share_cpp --> n_include_ithaca_ap_device_route_share_h
    n_tests_ap_device_test_session_cpp --> n_include_ithaca_ap_device_session_h
    n_tests_ap_device_test_session_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_device_test_session_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_device_test_session_cpp --> n_include_ithaca_testkit_session_pair_h
    n_tests_ap_network_test_device_dns_pin_cpp --> n_include_ithaca_ap_device_device_h
    n_tests_ap_network_test_device_dns_pin_cpp --> n_tests_ap_network_network_test_util_h
    n_tests_ap_network_test_device_network_cpp --> n_include_ithaca_ap_device_device_h
    n_tests_ap_network_test_device_network_cpp --> n_tests_ap_network_network_test_util_h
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
| `tests/ap/device/test_device.cpp` | Test fasady Device bez site: otevreni nad profilem, snimek stavu, nastaveni, zamek profilu mezi dvema objekty, log do souboru profilu, chovani operaci bez spojeni, zapeceteni boxu schranky a klic uctu se zalozenim profilu. | ap_device, ap_profile, ap_identity, ap_secure, crypto, io, util | – | `openDevice()`, `dir()`, `empty()`, `dir2()`, `own_dir()`, `largest()` |
| `tests/ap/device/test_direct_path.cpp` | Zaznam cesty relace: prvni rozhodnuti plati, duvod relay se zapise do logu jednou a pri nedavnem neuspechu rika, kdy pujde zkusit znovu. | – | – | `path()` |
| `tests/ap/device/test_route_share.cpp` | Zprava `route`: kodovani tam a zpet a prisne odmitnuti vseho mimo jeji tvar; odklad vymeny po nezdaru a cekani na probihajici pokus o spojeni. | ap_device, ap_codec | test | `sample()` |
| `tests/ap/device/test_session.cpp` | Test samostatne hlavicky session.h, testkit::sessionPair (relace v pameti, i s klici volajiciho), Session::adopt a probuzeni Session::wake: preruseni cekani, zapamatovani, zadna ztracena data a soubeh bez zavodu. | ap_device, ap_testkit, ap_secure, crypto | – | `pattern()`, `out()`, `readExactly()`, `elapsedMs()`, `caller_keys()`, `target_keys()`, `only()` |
| `tests/ap/network/test_device_dns_pin.cpp` | Sitove testy Device::Options::verify_dns_pin (S19 bod 20, audit H-01) proti testovacimu serveru: pin z DNS TXT, pin_source, primary_pin_mismatch a zadne TOFU pri chybejicim zaznamu. | ap_device, ap_connection-tests | – | `FakeDns`, `resolver()`, `worldServiceKey()`, `openDevice()`, `dir()`, `Case`, `manual_dir()`, `off_dir()` |
| `tests/ap/network/test_device_network.cpp` | Sitove testy fasady Device proti testovacimu serveru TLS + WebSocket: Zero-TOFU pripnuti klice sluzby, GatewayState PinMismatchMitm a cold-start failover na sekundarni relay. | ap_device, ap_connection-tests | – | `dir()` |
