# Mapa kódu – ithaca-lib: `osauth`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_osauth["osauth"]
        n_include_ithaca_osauth_password_verifier_h["<b>password_verifier.h</b><br/>Account<br/>qualifiedName()<br/>currentAccount()<br/>Verdict<br/>verdictName()<br/>VerifyResult<br/>PasswordVerifier<br/>adapterName()<br/>… +3"]:::c61
        n_include_ithaca_osauth_test_password_verifier_h["<b>test_password_verifier.h</b><br/>TestPasswordVerifier<br/>TestPasswordVerifier()<br/>verify()"]:::c61
        n_src_osauth_password_verifier_cpp["<b>password_verifier.cpp</b><br/>verdictName()<br/>TestPasswordVerifier::verify()"]:::c61
        n_src_osauth_posix_account_h["<b>posix_account.h</b><br/>posixAccountName()<br/>buffer()<br/>posixCurrentAccount()"]:::c61
        n_src_osauth_verifier_none_cpp["<b>verifier_none.cpp</b><br/>NoVerifier<br/>verify()"]:::c61
        n_src_osauth_verifier_pam_cpp["<b>verifier_pam.cpp</b><br/>Conversation<br/>duplicate()<br/>freeResponses()<br/>converse()<br/>resultOf()<br/>PamVerifier<br/>verify()<br/>systemPasswordVerifier()"]:::c61
        n_src_osauth_verifier_windows_cpp["<b>verifier_windows.cpp</b><br/>narrow()<br/>text()<br/>samName()<br/>splitSam()<br/>WindowsVerifier<br/>verify()<br/>currentAccount()"]:::c61
    end
    subgraph n_sg_apssh_access["apssh_access"]
        n_include_ithaca_apssh_access_remote_access_h["remote_access.h"]:::c3
    end
    subgraph n_sg_apssh_c["apssh_c"]
        n_src_apssh_c_api_apssh_c_access_cpp["apssh_c_access.cpp"]:::c4
    end
    subgraph n_sg_apssh_local_ui["apssh_local_ui"]
        n_src_apssh_local_ui_local_service_cpp["local_service.cpp"]:::c20
    end
    subgraph n_sg_apssh_ssh["apssh_ssh"]
        n_include_ithaca_apssh_ssh_ssh_server_h["ssh_server.h"]:::c26
    end
    subgraph n_sg_apssh_ssh_tests["apssh_ssh-tests"]
        n_tests_apssh_ssh_example_apssh_ssh_cpp["example_apssh_ssh.cpp"]:::c27
        n_tests_apssh_ssh_ssh_test_util_h["ssh_test_util.h"]:::c27
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c39
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c41
    end
    subgraph n_sg_osauth_tests["osauth-tests"]
        n_tests_osauth_example_osauth_cpp["example_osauth.cpp"]:::c62
        n_tests_osauth_test_password_verifier_cpp["test_password_verifier.cpp"]:::c62
    end
    n_include_ithaca_apssh_access_remote_access_h --> n_include_ithaca_osauth_password_verifier_h
    n_include_ithaca_apssh_ssh_ssh_server_h --> n_include_ithaca_osauth_password_verifier_h
    n_include_ithaca_osauth_password_verifier_h --> n_include_ithaca_core_result_h
    n_include_ithaca_osauth_password_verifier_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_osauth_test_password_verifier_h --> n_include_ithaca_osauth_password_verifier_h
    n_src_apssh_c_api_apssh_c_access_cpp --> n_include_ithaca_osauth_test_password_verifier_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_osauth_test_password_verifier_h
    n_src_osauth_password_verifier_cpp --> n_include_ithaca_osauth_password_verifier_h
    n_src_osauth_password_verifier_cpp --> n_include_ithaca_osauth_test_password_verifier_h
    n_src_osauth_posix_account_h --> n_include_ithaca_osauth_password_verifier_h
    n_src_osauth_verifier_none_cpp --> n_include_ithaca_osauth_password_verifier_h
    n_src_osauth_verifier_none_cpp --> n_src_osauth_posix_account_h
    n_src_osauth_verifier_pam_cpp --> n_include_ithaca_osauth_password_verifier_h
    n_src_osauth_verifier_pam_cpp --> n_src_osauth_posix_account_h
    n_src_osauth_verifier_windows_cpp --> n_include_ithaca_osauth_password_verifier_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_osauth_test_password_verifier_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_osauth_test_password_verifier_h
    n_tests_osauth_example_osauth_cpp --> n_include_ithaca_osauth_password_verifier_h
    n_tests_osauth_example_osauth_cpp --> n_include_ithaca_osauth_test_password_verifier_h
    n_tests_osauth_test_password_verifier_cpp --> n_include_ithaca_osauth_password_verifier_h
    n_tests_osauth_test_password_verifier_cpp --> n_include_ithaca_osauth_test_password_verifier_h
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
| `include/ithaca/osauth/password_verifier.h` | Overeni hesla uctu operacniho systemu, pod kterym bezi proces: port PasswordVerifier, adapter systemu (Windows LogonUser, Linux a macOS PAM) a informace o uctu. | core, crypto | any | `Account`, `qualifiedName()`, `currentAccount()`, `Verdict`, `verdictName()`, `VerifyResult`, `PasswordVerifier`, `adapterName()`, `verify()`, `SystemVerifierOptions`, `systemPasswordVerifierAvailable()` |
| `include/ithaca/osauth/test_password_verifier.h` | TestPasswordVerifier: overovac hesla JEN PRO TESTY - prijima jedno predem dane heslo a systemu se nepta. | – | any | `TestPasswordVerifier`, `TestPasswordVerifier()`, `verify()` |
| `src/osauth/password_verifier.cpp` | Spolecna cast overeni hesla: jmena, testovaci overovac. | – | any | `verdictName()`, `TestPasswordVerifier::verify()` |
| `src/osauth/posix_account.h` | Vnitrni: jmeno uctu procesu na POSIX systemech (getpwuid_r), spolecne adapterum PAM a "none". | – | any | `posixAccountName()`, `buffer()`, `posixCurrentAccount()` |
| `src/osauth/verifier_none.cpp` | Adapter bez PAM (Linux a macOS, kdyz pri prekladu chybi hlavicky nebo knihovna PAM): overeni hesla neni k dispozici. | – | any | `NoVerifier`, `verify()` |
| `src/osauth/verifier_pam.cpp` | Adapter PAM (Linux, macOS): overeni hesla uctu procesu pres pam_authenticate a pam_acct_mgmt. | – | any | `Conversation`, `duplicate()`, `freeResponses()`, `converse()`, `resultOf()`, `PamVerifier`, `verify()`, `systemPasswordVerifier()` |
| `src/osauth/verifier_windows.cpp` | Adapter Windows: ucet procesu (GetUserNameExW) a overeni hesla pres LogonUserW bez prav spravce. | – | any | `narrow()`, `text()`, `samName()`, `splitSam()`, `WindowsVerifier`, `verify()`, `currentAccount()` |
