# Mapa kódu – ithaca-lib: `apssh_access`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_apssh_access["apssh_access"]
        n_include_ithaca_apssh_access_remote_access_h["<b>remote_access.h</b><br/>AccessPassword<br/>set()<br/>isSet()<br/>verify()<br/>AccessService<br/>Options<br/>Info<br/>Grant<br/>… +16"]:::c3
        n_src_apssh_access_remote_access_cpp["<b>remote_access.cpp</b><br/>nowMs()<br/>profileFile()<br/>util::u8str()<br/>SessionStream<br/>receive()<br/>AccessService<br/>Connection<br/>storeAttempts()<br/>… +19"]:::c3
    end
    subgraph n_sg_apssh_c["apssh_c"]
        n_src_apssh_c_api_apssh_c_access_cpp["apssh_c_access.cpp"]:::c4
    end
    subgraph n_sg_apssh_device["apssh_device"]
        n_include_ithaca_apssh_device_device_h["device.h"]:::c14
    end
    subgraph n_sg_apssh_events["apssh_events"]
        n_include_ithaca_apssh_events_event_h["event.h"]:::c16
    end
    subgraph n_sg_apssh_local_ui["apssh_local_ui"]
        n_src_apssh_local_ui_local_service_cpp["local_service.cpp"]:::c20
    end
    subgraph n_sg_apssh_ssh["apssh_ssh"]
        n_include_ithaca_apssh_ssh_access_control_h["access_control.h"]:::c26
        n_include_ithaca_apssh_ssh_byte_stream_h["byte_stream.h"]:::c26
        n_include_ithaca_apssh_ssh_command_runner_h["command_runner.h"]:::c26
        n_include_ithaca_apssh_ssh_host_key_h["host_key.h"]:::c26
        n_include_ithaca_apssh_ssh_ssh_client_h["ssh_client.h"]:::c26
        n_include_ithaca_apssh_ssh_ssh_server_h["ssh_server.h"]:::c26
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c39
    end
    subgraph n_sg_examples["examples"]
        n_examples_apssh_main_cpp["main.cpp"]:::c43
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c48
        n_include_ithaca_io_private_file_h["private_file.h"]:::c48
        n_include_ithaca_io_vfs_h["vfs.h"]:::c48
    end
    subgraph n_sg_osauth["osauth"]
        n_include_ithaca_osauth_password_verifier_h["password_verifier.h"]:::c61
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c75
    end
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_access_remote_access_h
    n_include_ithaca_apssh_access_remote_access_h --> n_include_ithaca_apssh_device_device_h
    n_include_ithaca_apssh_access_remote_access_h --> n_include_ithaca_apssh_ssh_access_control_h
    n_include_ithaca_apssh_access_remote_access_h --> n_include_ithaca_apssh_ssh_command_runner_h
    n_include_ithaca_apssh_access_remote_access_h --> n_include_ithaca_apssh_ssh_ssh_client_h
    n_include_ithaca_apssh_access_remote_access_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_access_remote_access_h --> n_include_ithaca_osauth_password_verifier_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_apssh_access_remote_access_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_apssh_events_event_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_apssh_ssh_byte_stream_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_apssh_ssh_host_key_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_apssh_ssh_ssh_server_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_io_private_file_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_io_vfs_h
    n_src_apssh_access_remote_access_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_apssh_c_api_apssh_c_access_cpp --> n_include_ithaca_apssh_access_remote_access_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_apssh_access_remote_access_h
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
| `include/ithaca/apssh/access/remote_access.h` | Vzdaleny pristup nad fasadou zarizeni: AccessService (cil - prijima relace SSH, klic hostitele a pokusy drzi v profilu) a RemoteConnection / exec (volajici). | core, osauth, apssh_ssh, apssh_device | any | `AccessPassword`, `set()`, `isSet()`, `verify()`, `AccessService`, `Options`, `Info`, `Grant`, `open()`, `info()`, `setAllowExec()`, `serve()`, `grants()`, `revoke()`, `revokeAll()`, `shutdown()`, `AccessService()`, `ConnectOptions`, `RemoteConnection`, `ssh()`, `close()`, `RemoteConnection()`, `ExecOutcome`, `endAccess()` |
| `src/apssh/access/remote_access.cpp` | Sluzba vzdaleneho pristupu (klic hostitele a pokusy v profilu, vlakno na prichozi relaci) a spojeni volajiciho nad relaci fasady. | io, util, apssh_ssh, apssh_events | any | `nowMs()`, `profileFile()`, `util::u8str()`, `SessionStream`, `receive()`, `AccessService`, `Connection`, `storeAttempts()`, `reapLocked()`, `run()`, `closePeer()`, `AccessPassword::set()`, `lock()`, `AccessPassword::isSet()`, `AccessPassword::verify()`, `AccessService::open()`, `AccessService::info()`, `AccessService::setAllowExec()`, `AccessService::serve()`, `okStatus()`, `AccessService::grants()`, `AccessService::revoke()`, `AccessService::revokeAll()`, `AccessService::shutdown()`, `RemoteConnection`, `RemoteConnection::close()`, `endAccess()` |
