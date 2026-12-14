# Mapa kódu – ithaca-lib: `apssh_ssh-tests`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_ssh_tests["apssh_ssh-tests"]
        n_tests_apssh_ssh_example_apssh_ssh_cpp["<b>example_apssh_ssh.cpp</b>"]:::c27
        n_tests_apssh_ssh_ssh_test_util_h["<b>ssh_test_util.h</b><br/>secretOf()<br/>ithaca::crypto::SecretBytes()<br/>patternBytes()<br/>data()<br/>FakeRunner<br/>start()<br/>Running<br/>Target<br/>… +7"]:::c27
        n_tests_apssh_ssh_test_access_control_cpp["<b>test_access_control.cpp</b><br/>deviceId()<br/>text()<br/>access()"]:::c27
        n_tests_apssh_ssh_test_exec_cpp["<b>test_exec.cpp</b><br/>countOf()<br/>link()<br/>KeySwappingStream<br/>receive()<br/>stream()"]:::c27
        n_tests_apssh_ssh_test_server_limits_cpp["<b>test_server_limits.cpp</b><br/>RejectingVerifier<br/>verify()<br/>slow()<br/>results()<br/>link()<br/>hello()<br/>reader()"]:::c27
        n_tests_apssh_ssh_test_shell_cpp["<b>test_shell.cpp</b><br/>User<br/>request()<br/>Shell<br/>link()"]:::c27
    end
    subgraph n_sg_apssh_ssh["apssh_ssh"]
        n_include_ithaca_apssh_ssh_access_control_h["access_control.h"]:::c26
        n_include_ithaca_apssh_ssh_byte_stream_h["byte_stream.h"]:::c26
        n_include_ithaca_apssh_ssh_command_runner_h["command_runner.h"]:::c26
        n_include_ithaca_apssh_ssh_host_key_h["host_key.h"]:::c26
        n_include_ithaca_apssh_ssh_ssh_client_h["ssh_client.h"]:::c26
        n_include_ithaca_apssh_ssh_ssh_server_h["ssh_server.h"]:::c26
    end
    subgraph n_sg_osauth["osauth"]
        n_include_ithaca_osauth_test_password_verifier_h["test_password_verifier.h"]:::c61
    end
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_access_control_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_byte_stream_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_command_runner_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_host_key_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_ssh_client_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_ssh_server_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_osauth_test_password_verifier_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_access_control_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_byte_stream_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_command_runner_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_host_key_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_ssh_client_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_ssh_server_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_osauth_test_password_verifier_h
    n_tests_apssh_ssh_test_access_control_cpp --> n_tests_apssh_ssh_ssh_test_util_h
    n_tests_apssh_ssh_test_exec_cpp --> n_tests_apssh_ssh_ssh_test_util_h
    n_tests_apssh_ssh_test_server_limits_cpp --> n_tests_apssh_ssh_ssh_test_util_h
    n_tests_apssh_ssh_test_shell_cpp --> n_tests_apssh_ssh_ssh_test_util_h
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
| `tests/apssh/ssh/example_apssh_ssh.cpp` | Prekladany priklad ze stranky docs/api/apssh_ssh.md: server a klient SSH nad parem proudu v pameti, heslo overuje testovaci overovac, prikaz vykona shell uctu. | apssh_ssh, osauth | – | – |
| `tests/apssh/ssh/ssh_test_util.h` | Pomucky testu SSH nad proudem: falesny spoustec prikazu, server ve vlakne nad parem proudu v pameti, hesla jako SecretBytes. | apssh_ssh, osauth | – | `secretOf()`, `ithaca::crypto::SecretBytes()`, `patternBytes()`, `data()`, `FakeRunner`, `start()`, `Running`, `Target`, `config()`, `Link`, `Link()`, `finish()`, `waitServer()`, `callerConfig()`, `eventNames()` |
| `tests/apssh/ssh/test_access_control.cpp` | Test povoleni pristupu a pocitani spatnych hesel: blokace po trech pokusech, vyprseni, vyvoz a nacteni stavu (i ucet, ktery neni UTF-8), overovani dvojice jedno po druhem, klic hostitele, par proudu v pameti. | – | – | `deviceId()`, `text()`, `access()` |
| `tests/apssh/ssh/test_exec.cpp` | Test SSH nad proudem v pameti: klic hostitele bez TOFU, heslo jen poprve a pak povoleni, spatna hesla a blokace, exec se stdout / stderr / kodem, zruseni povoleni, log. | – | – | `countOf()`, `link()`, `KeySwappingStream`, `receive()`, `stream()` |
| `tests/apssh/ssh/test_server_limits.cpp` | Test mezi serveru SSH: soubezna spatna hesla teze dvojice nepreskoci limit pokusu, duvod odmitnuti od overovace (zamceny ucet) dojde volajicimu a do logu, otevreny kanal bez prikazu skonci po mezi necinnosti. | – | – | `RejectingVerifier`, `verify()`, `slow()`, `results()`, `link()`, `hello()`, `reader()` |
| `tests/apssh/ssh/test_shell.cpp` | Test interaktivniho shellu pres SSH v pameti: vstup a vystup, navratovy kod, zmena velikosti, odpojeni uzivatelem, odmitnuti. | – | – | `User`, `request()`, `Shell`, `link()` |
