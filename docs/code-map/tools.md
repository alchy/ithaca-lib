# Mapa kódu – ithaca-lib: `tools`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_tools["tools"]
        n_tools_ap_ap_cbor_py["<b>ap_cbor.py</b><br/>CborError<br/>_head()<br/>encode()<br/>_Reader<br/>take()<br/>head()<br/>item()<br/>decode()"]:::c92
        n_tools_ap_ap_cddl_py["<b>ap_cddl.py</b><br/>CddlError<br/>_tokens()<br/>Schema<br/>_peek()<br/>_next()<br/>_expect()<br/>_type()<br/>_type1()<br/>… +5"]:::c92
        n_tools_ap_ap_flows_py["<b>ap_flows.py</b><br/>upper()<br/>log_entry()<br/>Flow<br/>connect()<br/>_message()<br/>request()<br/>result()<br/>error()<br/>… +32"]:::c92
        n_tools_ap_ap_formats_py["<b>ap_formats.py</b><br/>sha256()<br/>p256_private()<br/>p256_public_bytes()<br/>p256_load_public()<br/>ecdsa_sign()<br/>ecdsa_verify()<br/>fingerprint()<br/>fingerprint_display()<br/>… +36"]:::c92
        n_tools_ap_ap_log_catalog_py["<b>ap_log_catalog.py</b><br/>events()<br/>markdown_tables()"]:::c92
        n_tools_ap_ap_noise_py["<b>ap_noise.py</b><br/>x25519_public()<br/>x25519()<br/>hkdf2()<br/>nonce_bytes()<br/>CipherState<br/>encrypt()<br/>decrypt()<br/>rekey()<br/>… +12"]:::c92
        n_tools_ap_ap_primitives_py["<b>ap_primitives.py</b><br/>base32()<br/>crockford()<br/>base45()<br/>argon2id()<br/>build()<br/>stream()<br/>self_tests()"]:::c92
        n_tools_ap_check_app_names_py["<b>check_app_names.py</b><br/>_scan_file()<br/>main()"]:::c92
        n_tools_ap_generate_py["<b>generate.py</b><br/>seed()<br/>p256_seed_key()<br/>hexa()<br/>Device<br/>entry()<br/>info()<br/>describe()<br/>World<br/>… +41"]:::c92
        n_tools_ap_generate_event_catalog_py["<b>generate_event_catalog.py</b><br/>identifier()<br/>literal()<br/>render_header()<br/>render_table()<br/>main()"]:::c92
        n_tools_codemap_py["<b>codemap.py</b><br/>parse_header()<br/>is_excluded()<br/>git_visible_files()<br/>scan_files()<br/>component_of()<br/>first_comment()<br/>parse_file()<br/>resolve_references()<br/>… +21"]:::c92
        n_tools_doc_examples_py["<b>doc_examples.py</b><br/>Block<br/>_directive()<br/>extract()<br/>_split_snippet()<br/>_compile()<br/>check_block()<br/>_wrappers()<br/>_top_level_cuts()<br/>… +1"]:::c92
    end
    subgraph n_sg_tools_tests["tools/tests"]
        n_tools_tests_test_codemap_py["test_codemap.py"]:::c93
        n_tools_tests_test_doc_examples_py["test_doc_examples.py"]:::c93
    end
    subgraph n_sg_wrappers["wrappers"]
        n_orchestrator_run_sh["orchestrator-run.sh"]:::c104
    end
    n_orchestrator_run_sh --> n_tools_codemap_py
    n_tools_ap_ap_cddl_py --> n_tools_ap_ap_cbor_py
    n_tools_ap_ap_flows_py --> n_tools_ap_ap_cbor_py
    n_tools_ap_ap_flows_py --> n_tools_ap_ap_formats_py
    n_tools_ap_ap_flows_py --> n_tools_ap_ap_log_catalog_py
    n_tools_ap_ap_formats_py --> n_tools_ap_ap_cbor_py
    n_tools_ap_generate_py --> n_tools_ap_ap_cbor_py
    n_tools_ap_generate_py --> n_tools_ap_ap_cddl_py
    n_tools_ap_generate_py --> n_tools_ap_ap_flows_py
    n_tools_ap_generate_py --> n_tools_ap_ap_formats_py
    n_tools_ap_generate_py --> n_tools_ap_ap_log_catalog_py
    n_tools_ap_generate_py --> n_tools_ap_ap_noise_py
    n_tools_ap_generate_py --> n_tools_ap_ap_primitives_py
    n_tools_tests_test_codemap_py --> n_tools_codemap_py
    n_tools_tests_test_doc_examples_py --> n_tools_doc_examples_py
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
| `tools/ap/ap_cbor.py` | Deterministicky koder CBOR (RFC 8949, 4.2.1) a prisny dekoder pro zlate vektory ap. | – | – | `CborError`, `_head()`, `encode()`, `_Reader`, `take()`, `head()`, `item()`, `decode()` |
| `tools/ap/ap_cddl.py` | Overi hodnotu proti pravidlu z ap-messages.cddl (podmnozina CDDL, kterou schema pouziva). | – | – | `CddlError`, `_tokens()`, `Schema`, `_peek()`, `_next()`, `_expect()`, `_type()`, `_type1()`, `_type2()`, `_entry()`, `_references()`, `valid()`, `_match()` |
| `tools/ap/ap_flows.py` | Nezavisle sestavi toky ridiciho spojeni (registrace, pridani zarizeni, spojeni): otevrene zpravy kazdeho spojeni a posloupnost logu zarizeni a relay. | – | – | `upper()`, `log_entry()`, `Flow`, `connect()`, `_message()`, `request()`, `result()`, `error()`, `notify()`, `device_sends()`, `device_log()`, `audit()`, `accepted()`, `unchanged()`, `signed()`, `hello()`, `document()`, `Environment`, `sign()`, `world()`, `registration_start()`, `registration_created()`, `flow_registration()`, `flow_registration_expired()`, `flow_registration_cancelled()`, `flow_registration_throttled()`, `pending_message()`, `device_add_start()`, `registered_start()`, `approve()`, `approve_accepted()`, `result_message()`, `complete_device_add()`, `flow_device_add_approved()`, `flow_device_add_rejected()`, `flow_device_add_expired()`, `flow_two_computers()`, `flow_connect()`, `flow_pending_after_outage()`, `build()` |
| `tools/ap/ap_formats.py` | Otisky, podpisy s kontextem, obaleni tajemstvi, seznam zarizeni a zprava logu podle docs/protocols/ap-*.md. | – | – | `sha256()`, `p256_private()`, `p256_public_bytes()`, `p256_load_public()`, `ecdsa_sign()`, `ecdsa_verify()`, `fingerprint()`, `fingerprint_display()`, `fingerprint_short()`, `pairing_code()`, `pairing_commit()`, `pairing_sas_digest()`, `pairing_sas_from_digest()`, `pairing_qr_tag()`, `pairing_qr_text()`, `handshake_signature_input()`, `key_agreement_signature_input()`, `e2e_prologue()`, `frame()`, `auth_frame()`, `verify_auth_frame()`, `_prefixed()`, `wrap_info()`, `_wrap_key()`, `wrap_secret()`, `unwrap_secret()`, `seal_info()`, `seal_to_device()`, `open_from_device()`, `device_entry()`, `list_bytes()`, `list_signature_input()`, `signed_list()`, `_is_uint()`, `_valid_name()`, `_valid_user_id()`, `_valid_realm()`, `parse_list()`, `accept_list()`, `_json_text()`, `_json_value()`, `log_message()`, `relay_line()`, `email_hint()` |
| `tools/ap/ap_log_catalog.py` | Katalog udalosti logu ap (jmeno, uroven, kanal loggeru, pole a typy); zdroj tabulek v ap-log-events.md. | – | – | `events()`, `markdown_tables()` |
| `tools/ap/ap_noise.py` | Noise rev. 34 (NN, NK; 25519, ChaChaPoly, SHA256) psany primo podle specifikace, jen pro vektory. | – | – | `x25519_public()`, `x25519()`, `hkdf2()`, `nonce_bytes()`, `CipherState`, `encrypt()`, `decrypt()`, `rekey()`, `SymmetricState`, `mix_key()`, `mix_hash()`, `encrypt_and_hash()`, `decrypt_and_hash()`, `split()`, `HandshakeState`, `_dh()`, `write_message()`, `read_message()`, `finished()`, `handshake_hash()` |
| `tools/ap/ap_primitives.py` | Z pevnych seminek vyrobi vektory Base32, Crockford, Base45, BLAKE2b, HMAC-SHA1/512, SHA-256 a Argon2id nezavislymi implementacemi Pythonu. | – | – | `base32()`, `crockford()`, `base45()`, `argon2id()`, `build()`, `stream()`, `self_tests()` |
| `tools/ap/check_app_names.py` | Projde src/, include/, python/, docs/ a README.md a skonci chybou, kdyz najde proprietarni jmeno aplikace nebo odkaz na soukromy repozitar. | – | – | `_scan_file()`, `main()` |
| `tools/ap/generate.py` | Z pevnych seminek vyrobi zlate vektory ap (tests/fixtures/ap) a s --check overi ulozene soubory a schema CDDL. | – | – | `seed()`, `p256_seed_key()`, `hexa()`, `Device`, `entry()`, `info()`, `describe()`, `World`, `make_list()`, `build_fingerprints()`, `item()`, `build_pairing_sas()`, `build_key_agreement()`, `transport()`, `run_handshake()`, `build_noise_nk()`, `build_noise_nn()`, `signed()`, `check()`, `build_handshake_signatures()`, `run_public_noise()`, `build_noise_public()`, `build_secret_wrap()`, `opened()`, `build_seal_to_device()`, `readable()`, `raw_map()`, `build_device_list()`, `chain_item()`, `envelope()`, `flip()`, `response()`, `build_message_values()`, `build_version2_values()`, `build_invalid_values()`, `build_messages()`, `log_samples()`, `build_app_events()`, `single()`, `build_log()`, `maximum_message_bytes()`, `build_all()`, `render()`, `log_document_with_tables()`, `read_text()`, `self_tests()`, `cross_checks()`, `valid()`, `main()` |
| `tools/ap/generate_event_catalog.py` | Ze strojove citelneho katalogu tests/fixtures/ap/log-events.json vyrobi vycet EventId a tabulku katalogu pro komponentu ap_events. | – | – | `identifier()`, `literal()`, `render_header()`, `render_table()`, `main()` |
| `tools/codemap.py` | Generator mapy kodu (Mermaid) a lint hlavicek souboru a zavislosti. | – | – | `parse_header()`, `is_excluded()`, `git_visible_files()`, `scan_files()`, `component_of()`, `first_comment()`, `parse_file()`, `resolve_references()`, `node_id()`, `clean()`, `class_defs()`, `render_overview()`, `slug()`, `render_component()`, `analyze()`, `lint()`, `generate()`, `strip_line_comment()`, `cpp_types()`, `scripted_types()`, `python_types()`, `layer_depths()`, `depth()`, `is_external()`, `emit_architecture()`, `read_normalized()`, `stored_title()`, `stale_outputs()`, `main()` |
| `tools/doc_examples.py` | Test prikladu kodu v docs/ (preklad C/C++ bez linkovani, syntaxe Pythonu). | – | – | `Block`, `_directive()`, `extract()`, `_split_snippet()`, `_compile()`, `check_block()`, `_wrappers()`, `_top_level_cuts()`, `main()` |
