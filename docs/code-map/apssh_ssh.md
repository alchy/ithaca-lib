# Mapa kódu – ithaca-lib: `apssh_ssh`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_ssh["apssh_ssh"]
        n_include_ithaca_apssh_ssh_access_control_h["<b>access_control.h</b><br/>AccessControl<br/>Options<br/>Grant<br/>FailureResult<br/>VerificationSlot<br/>AccessControl()<br/>hasGrant()<br/>grant()<br/>… +13"]:::c26
        n_include_ithaca_apssh_ssh_byte_stream_h["<b>byte_stream.h</b><br/>ByteStream<br/>Received<br/>send()<br/>receive()<br/>close()<br/>MemoryStreamPair<br/>memoryStreamPair()"]:::c26
        n_include_ithaca_apssh_ssh_command_runner_h["<b>command_runner.h</b><br/>RunningCommand<br/>pump()<br/>writeInput()<br/>closeInput()<br/>terminate()<br/>exitStatus()<br/>RunningTerminal<br/>writeSome()<br/>… +6"]:::c26
        n_include_ithaca_apssh_ssh_host_key_h["<b>host_key.h</b><br/>HostKey<br/>generate()<br/>fromPrivateText()"]:::c26
        n_include_ithaca_apssh_ssh_ssh_client_h["<b>ssh_client.h</b><br/>PasswordRequest<br/>ClientConfig<br/>ExecRequest<br/>ExecResult<br/>ShellRequest<br/>ShellResult<br/>ClientConnection<br/>open()<br/>… +7"]:::c26
        n_include_ithaca_apssh_ssh_ssh_server_h["<b>ssh_server.h</b><br/>ServerConfig<br/>ServerReport<br/>serveConnection()"]:::c26
        n_src_apssh_ssh_access_control_cpp["<b>access_control.cpp</b><br/>AccessControl::hasGrant()<br/>lock()<br/>AccessControl::grant()<br/>AccessControl::revoke()<br/>AccessControl::revokeAll()<br/>AccessControl::grants()<br/>AccessControl::liveEntry()<br/>AccessControl::blockedUntil()<br/>… +9"]:::c26
        n_src_apssh_ssh_bridge_cpp["<b>bridge.cpp</b><br/>remainingMs()<br/>ensureLibssh()<br/>limitedText()<br/>StreamReader::readExactly()<br/>okStatus()<br/>StreamBridge::start()<br/>bridge()<br/>StreamBridge::writeAll()<br/>… +5"]:::c26
        n_src_apssh_ssh_bridge_h["<b>bridge.h</b><br/>ensureLibssh()<br/>StreamReader<br/>readExactly()<br/>StreamBridge<br/>start()<br/>finish()<br/>streamToSocket()<br/>socketToStream()<br/>… +3"]:::c26
        n_src_apssh_ssh_byte_stream_cpp["<b>byte_stream.cpp</b><br/>Pipe<br/>MemoryStream<br/>send()<br/>receive()<br/>close()<br/>memoryStreamPair()"]:::c26
        n_src_apssh_ssh_command_runner_cpp["<b>command_runner.cpp</b><br/>inPath()<br/>narrow()<br/>text()<br/>base64()<br/>homeDirectory()<br/>accountEntry()<br/>buffer()<br/>ProcessCommand<br/>… +7"]:::c26
        n_src_apssh_ssh_host_key_cpp["<b>host_key.cpp</b><br/>KeyGuard<br/>describe()<br/>okStatus()<br/>HostKey::generate()<br/>HostKey::fromPrivateText()<br/>text()"]:::c26
        n_src_apssh_ssh_libssh_config_h["<b>config.h</b><br/>mbedtls_cipher_set_padding_mode()"]:::c26
        n_src_apssh_ssh_libssh_libssh_libssh_version_h["<b>libssh_version.h</b>"]:::c26
        n_src_apssh_ssh_libssh_mbedtls_missing_c["<b>mbedtls_missing.c</b><br/>mbedtls_cipher_set_padding_mode()"]:::c26
        n_src_apssh_ssh_libssh_threads_mbedtls_c["<b>threads_mbedtls.c</b><br/>crypto_thread_init()<br/>crypto_thread_finalize()"]:::c26
        n_src_apssh_ssh_ssh_client_cpp["<b>ssh_client.cpp</b><br/>takeBanner()<br/>bannerError()<br/>okStatus()<br/>ClientConnection<br/>log()<br/>shutdown()<br/>sshError()<br/>preamble()<br/>… +12"]:::c26
        n_src_apssh_ssh_ssh_server_cpp["<b>ssh_server.cpp</b><br/>rejectionReason()<br/>systemClockMs()<br/>Connection<br/>pause()<br/>log()<br/>banner()<br/>deny()<br/>refuseIfBlocked()<br/>… +14"]:::c26
    end
    subgraph n_sg_apssh_access["apssh_access"]
        n_include_ithaca_apssh_access_remote_access_h["remote_access.h"]:::c3
        n_src_apssh_access_remote_access_cpp["remote_access.cpp"]:::c3
    end
    subgraph n_sg_apssh_codec["apssh_codec"]
        n_include_ithaca_apssh_codec_text_h["text.h"]:::c8
    end
    subgraph n_sg_apssh_events["apssh_events"]
        n_include_ithaca_apssh_events_event_h["event.h"]:::c16
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_types_h["types.h"]:::c24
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
        n_src_crypto_mbedtls_ithaca_mbedtls_threading_h["ithaca_mbedtls_threading.h"]:::c41
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c50
    end
    subgraph n_sg_net["net"]
        n_include_ithaca_net_socket_h["socket.h"]:::c56
    end
    subgraph n_sg_osauth["osauth"]
        n_include_ithaca_osauth_password_verifier_h["password_verifier.h"]:::c61
    end
    subgraph n_sg_process["process"]
        n_include_ithaca_process_process_h["process.h"]:::c63
        n_include_ithaca_process_pty_process_h["pty_process.h"]:::c63
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c75
    end
    n_include_ithaca_apssh_access_remote_access_h --> n_include_ithaca_apssh_ssh_access_control_h
    n_include_ithaca_apssh_access_remote_access_h --> n_include_ithaca_apssh_ssh_command_runner_h
    n_include_ithaca_apssh_access_remote_access_h --> n_include_ithaca_apssh_ssh_ssh_client_h
    n_include_ithaca_apssh_ssh_access_control_h --> n_include_ithaca_apssh_secure_types_h
    n_include_ithaca_apssh_ssh_access_control_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_byte_stream_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_command_runner_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_command_runner_h --> n_include_ithaca_process_process_h
    n_include_ithaca_apssh_ssh_command_runner_h --> n_include_ithaca_process_pty_process_h
    n_include_ithaca_apssh_ssh_host_key_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_host_key_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_ssh_ssh_client_h --> n_include_ithaca_apssh_secure_types_h
    n_include_ithaca_apssh_ssh_ssh_client_h --> n_include_ithaca_apssh_ssh_byte_stream_h
    n_include_ithaca_apssh_ssh_ssh_client_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_ssh_client_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_ssh_ssh_client_h --> n_include_ithaca_log_log_h
    n_include_ithaca_apssh_ssh_ssh_client_h --> n_include_ithaca_process_pty_process_h
    n_include_ithaca_apssh_ssh_ssh_server_h --> n_include_ithaca_apssh_secure_types_h
    n_include_ithaca_apssh_ssh_ssh_server_h --> n_include_ithaca_apssh_ssh_access_control_h
    n_include_ithaca_apssh_ssh_ssh_server_h --> n_include_ithaca_apssh_ssh_byte_stream_h
    n_include_ithaca_apssh_ssh_ssh_server_h --> n_include_ithaca_apssh_ssh_command_runner_h
    n_include_ithaca_apssh_ssh_ssh_server_h --> n_include_ithaca_apssh_ssh_host_key_h
    n_include_ithaca_apssh_ssh_ssh_server_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_ssh_server_h --> n_include_ithaca_log_log_h
    n_include_ithaca_apssh_ssh_ssh_server_h --> n_include_ithaca_osauth_password_verifier_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_apssh_ssh_byte_stream_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_apssh_ssh_host_key_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_apssh_ssh_ssh_server_h
    n_src_apssh_ssh_access_control_cpp --> n_include_ithaca_apssh_codec_text_h
    n_src_apssh_ssh_access_control_cpp --> n_include_ithaca_apssh_ssh_access_control_h
    n_src_apssh_ssh_bridge_cpp --> n_src_apssh_ssh_bridge_h
    n_src_apssh_ssh_bridge_h --> n_include_ithaca_apssh_ssh_byte_stream_h
    n_src_apssh_ssh_bridge_h --> n_include_ithaca_core_result_h
    n_src_apssh_ssh_bridge_h --> n_include_ithaca_net_socket_h
    n_src_apssh_ssh_byte_stream_cpp --> n_include_ithaca_apssh_ssh_byte_stream_h
    n_src_apssh_ssh_command_runner_cpp --> n_include_ithaca_apssh_ssh_command_runner_h
    n_src_apssh_ssh_command_runner_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_apssh_ssh_host_key_cpp --> n_include_ithaca_apssh_ssh_host_key_h
    n_src_apssh_ssh_host_key_cpp --> n_src_apssh_ssh_bridge_h
    n_src_apssh_ssh_libssh_mbedtls_missing_c --> n_src_apssh_ssh_libssh_config_h
    n_src_apssh_ssh_libssh_threads_mbedtls_c --> n_src_apssh_ssh_libssh_config_h
    n_src_apssh_ssh_libssh_threads_mbedtls_c --> n_src_crypto_mbedtls_ithaca_mbedtls_threading_h
    n_src_apssh_ssh_ssh_client_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_ssh_ssh_client_cpp --> n_include_ithaca_apssh_ssh_ssh_client_h
    n_src_apssh_ssh_ssh_client_cpp --> n_src_apssh_ssh_bridge_h
    n_src_apssh_ssh_ssh_server_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_ssh_ssh_server_cpp --> n_include_ithaca_apssh_ssh_ssh_server_h
    n_src_apssh_ssh_ssh_server_cpp --> n_src_apssh_ssh_bridge_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_access_control_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_byte_stream_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_command_runner_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_host_key_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_ssh_client_h
    n_tests_apssh_ssh_example_apssh_ssh_cpp --> n_include_ithaca_apssh_ssh_ssh_server_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_access_control_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_byte_stream_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_command_runner_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_host_key_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_ssh_client_h
    n_tests_apssh_ssh_ssh_test_util_h --> n_include_ithaca_apssh_ssh_ssh_server_h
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
| `include/ithaca/apssh/ssh/access_control.h` | AccessControl: povoleni pristupu pro volajici zarizeni (jen v pameti) a omezeni pokusu o heslo s blokaci, kterou jde ulozit a nacist. | core, apssh_secure | any | `AccessControl`, `Options`, `Grant`, `FailureResult`, `VerificationSlot`, `AccessControl()`, `hasGrant()`, `grant()`, `revoke()`, `revokeAll()`, `grants()`, `blockedUntil()`, `attemptsLeft()`, `recordFailure()`, `recordSuccess()`, `beginVerification()`, `endVerification()`, `exportState()`, `importState()`, `setChangeHandler()`, `Attempts` |
| `include/ithaca/apssh/ssh/byte_stream.h` | Port ByteStream: spolehlivy proud bajtu, nad kterym bezi SSH (relace mezi zarizenimi); par proudu v pameti pro testy. | core | any | `ByteStream`, `Received`, `send()`, `receive()`, `close()`, `MemoryStreamPair`, `memoryStreamPair()` |
| `include/ithaca/apssh/ssh/command_runner.h` | Port CommandRunner: spusteni prikazu `exec` na cili (stdout a stderr zvlast jako bajty, vstup, navratovy kod) a adapter, ktery prikaz preda shellu uctu. | core, process | worker | `RunningCommand`, `pump()`, `writeInput()`, `closeInput()`, `terminate()`, `exitStatus()`, `RunningTerminal`, `writeSome()`, `resize()`, `CommandRunner`, `start()`, `startTerminal()`, `shellCommandRunner()`, `shellCommandLine()` |
| `include/ithaca/apssh/ssh/host_key.h` | HostKey: softwarovy klic hostitele SSH (Ed25519) - vznik, tvar pro ulozeni do profilu, verejny radek a otisk. | core, crypto | any | `HostKey`, `generate()`, `fromPrivateText()` |
| `include/ithaca/apssh/ssh/ssh_client.h` | Klient SSH nad proudem ByteStream (volajici): overeni klice hostitele z uvodni vymeny, prihlaseni povolenim nebo heslem uctu OS, `exec`, zruseni povoleni. | core, log, crypto, process, apssh_secure | worker | `PasswordRequest`, `ClientConfig`, `ExecRequest`, `ExecResult`, `ShellRequest`, `ShellResult`, `ClientConnection`, `open()`, `usedPassword()`, `hostKeyFingerprint()`, `exec()`, `shell()`, `endAccess()`, `close()`, `ClientConnection()` |
| `include/ithaca/apssh/ssh/ssh_server.h` | Server SSH nad proudem ByteStream (cil vzdaleneho pristupu): klic hostitele z uvodni vymeny, prihlaseni povolenim nebo heslem uctu OS, `exec` s vystupem a navratovym kodem. | core, log, osauth, apssh_secure | worker | `ServerConfig`, `ServerReport`, `serveConnection()` |
| `src/apssh/ssh/access_control.cpp` | Povoleni pristupu v pameti a pocitani spatnych hesel s blokaci; vyvoz a nacteni stavu pokusu jako JSON. | apssh_codec | any | `AccessControl::hasGrant()`, `lock()`, `AccessControl::grant()`, `AccessControl::revoke()`, `AccessControl::revokeAll()`, `AccessControl::grants()`, `AccessControl::liveEntry()`, `AccessControl::blockedUntil()`, `AccessControl::attemptsLeft()`, `std::max()`, `AccessControl::recordSuccess()`, `key()`, `AccessControl::endVerification()`, `AccessControl::exportState()`, `AccessControl::importState()`, `okStatus()`, `AccessControl::setChangeHandler()` |
| `src/apssh/ssh/bridge.cpp` | Most mezi proudem ByteStream a soketem pro libssh, cteni uvodni vymeny, inicializace libssh. | – | any | `remainingMs()`, `ensureLibssh()`, `limitedText()`, `StreamReader::readExactly()`, `okStatus()`, `StreamBridge::start()`, `bridge()`, `StreamBridge::writeAll()`, `StreamBridge::streamToSocket()`, `StreamBridge::socketToStream()`, `lock()`, `StreamBridge::forwardSocket()`, `StreamBridge::finish()` |
| `src/apssh/ssh/bridge.h` | Vnitrni: most mezi proudem ByteStream a soketem pro libssh (dve vlakna pumpy), uvodni vymena pred SSH a jednorazova inicializace libssh. | core, net | any | `ensureLibssh()`, `StreamReader`, `readExactly()`, `StreamBridge`, `start()`, `finish()`, `streamToSocket()`, `socketToStream()`, `forwardSocket()`, `writeAll()`, `limitedText()` |
| `src/apssh/ssh/byte_stream.cpp` | Par proudu bajtu v pameti (falesna implementace portu ByteStream pro testy). | – | any | `Pipe`, `MemoryStream`, `send()`, `receive()`, `close()`, `memoryStreamPair()` |
| `src/apssh/ssh/command_runner.cpp` | Adapter portu CommandRunner: prikaz `exec` vykona shell uctu jako podproces (komponenta process), vystup jako surove bajty. | util | worker | `inPath()`, `narrow()`, `text()`, `base64()`, `homeDirectory()`, `accountEntry()`, `buffer()`, `ProcessCommand`, `start()`, `exitStatus()`, `safeTerm()`, `ShellTerminal`, `ShellRunner`, `startTerminal()`, `shellCommandLine()` |
| `src/apssh/ssh/host_key.cpp` | Klic hostitele SSH nad libssh: vznik, import a export textu OpenSSH, verejny radek a otisk. | – | any | `KeyGuard`, `describe()`, `okStatus()`, `HostKey::generate()`, `HostKey::fromPrivateText()`, `text()` |
| `src/apssh/ssh/libssh/config.h` | Konfigurace libssh 0.12.2 pro ithaca-lib: rucne psana nahrada generovaneho config.h (co system umi a co se z libssh stavi). | – | – | `mbedtls_cipher_set_padding_mode()` |
| `src/apssh/ssh/libssh/libssh/libssh_version.h` | Verze libssh pro preklad ze zdrojaku v 3rd-party/libssh (nahrazuje soubor, ktery jinak generuje CMake libssh z libssh_version.h.cmake). | – | – | – |
| `src/apssh/ssh/libssh/mbedtls_missing.c` | Funkce mbedTLS, ktere libssh vola, ale spolecna konfigurace mbedTLS je zamerne nema (rezim CBC). | – | any | `mbedtls_cipher_set_padding_mode()` |
| `src/apssh/ssh/libssh/threads_mbedtls.c` | Napojeni libssh na spolecnou kopii mbedTLS: nahrada souboru libssh src/threads/mbedtls.c. | crypto | any | `crypto_thread_init()`, `crypto_thread_finalize()` |
| `src/apssh/ssh/ssh_client.cpp` | Klient SSH nad proudem: uvodni vymena, overeni klice hostitele, prihlaseni, `exec` a zruseni povoleni nad libssh. | apssh_events | worker | `takeBanner()`, `bannerError()`, `okStatus()`, `ClientConnection`, `log()`, `shutdown()`, `sshError()`, `preamble()`, `verifyHostKey()`, `authenticate()`, `connect()`, `Collector`, `onData()`, `openChannel()`, `closeChannel()`, `exec()`, `onShellData()`, `shell()`, `endAccess()`, `ClientConnection::open()` |
| `src/apssh/ssh/ssh_server.cpp` | Server SSH nad proudem: uvodni vymena, prihlaseni povolenim nebo heslem uctu OS, `exec` pres port CommandRunner, zruseni povoleni. | apssh_events | worker | `rejectionReason()`, `systemClockMs()`, `Connection`, `pause()`, `log()`, `banner()`, `deny()`, `refuseIfBlocked()`, `handleNone()`, `handleInteractive()`, `authenticate()`, `ChannelSink`, `runExec()`, `WindowChange`, `onShellMessage()`, `runShell()`, `serveChannels()`, `sendPreambleReply()`, `reply()`, `serve()`, `reader()`, `serveConnection()` |
