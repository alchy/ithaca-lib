# Mapa kódu – ithaca-lib: `examples`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_examples["examples"]
        n_examples_apssh_probe_main_cpp["<b>main.cpp</b><br/>usage()<br/>printEvent()<br/>main()"]:::c43
        n_examples_apssh_console_cpp["<b>console.cpp</b><br/>Console<br/>append()<br/>Console::size()<br/>Console::read()<br/>Console::write()<br/>EscapeFilter::feed()"]:::c43
        n_examples_apssh_console_h["<b>console.h</b><br/>Console<br/>EscapeFilter<br/>feed()"]:::c43
        n_examples_apssh_main_cpp["<b>main.cpp</b><br/>registerCzech()<br/>useLanguage()<br/>forgetEnvironment()<br/>inputIsTerminal()<br/>environmentValue()<br/>Arguments<br/>usage()<br/>formatted()<br/>… +81"]:::c43
        n_examples_hello_3d_main_cpp["<b>main.cpp</b><br/>HeadMesh<br/>surface()<br/>build()<br/>deform()<br/>checkerTexture()<br/>Anchor<br/>stereoPath()<br/>Hello3dApp<br/>… +7"]:::c43
        n_examples_hello_gui_main_cpp["<b>main.cpp</b><br/>RunReport<br/>SimpleParamSet<br/>indexOf()<br/>set()<br/>valueName()<br/>add()<br/>makeStepImage()<br/>HelloHooks<br/>… +14"]:::c43
        n_examples_hello_steps_count_step_cpp["<b>count_step.cpp</b><br/>CountService<br/>onStart()<br/>step()<br/>makeArtifact()<br/>CountStep<br/>open()<br/>close()<br/>runHeadless()<br/>… +1"]:::c43
        n_examples_hello_steps_main_cpp["<b>main.cpp</b><br/>runLive()<br/>count_args()<br/>session()<br/>main()<br/>args()"]:::c43
        n_examples_hello_steps_report_step_cpp["<b>report_step.cpp</b><br/>ReportStep<br/>open()<br/>runHeadless()<br/>compute()<br/>install_report()"]:::c43
        n_examples_hello_steps_steps_h["<b>steps.h</b><br/>install_count()<br/>install_report()"]:::c43
        n_examples_ithaca_artifact_main_cpp["<b>main.cpp</b><br/>main()<br/>args()"]:::c43
    end
    subgraph n_sg_apssh_access["apssh_access"]
        n_include_ithaca_apssh_access_remote_access_h["remote_access.h"]:::c3
    end
    subgraph n_sg_apssh_chat["apssh_chat"]
        n_include_ithaca_apssh_chat_chat_frames_h["chat_frames.h"]:::c6
        n_include_ithaca_apssh_chat_chat_service_h["chat_service.h"]:::c6
    end
    subgraph n_sg_apssh_connection["apssh_connection"]
        n_include_ithaca_apssh_connection_compat_h["compat.h"]:::c10
        n_include_ithaca_apssh_connection_control_connection_h["control_connection.h"]:::c10
    end
    subgraph n_sg_apssh_device["apssh_device"]
        n_include_ithaca_apssh_device_device_h["device.h"]:::c14
        n_include_ithaca_apssh_device_punch_h["punch.h"]:::c14
        n_include_ithaca_apssh_device_route_share_h["route_share.h"]:::c14
    end
    subgraph n_sg_apssh_identity["apssh_identity"]
        n_include_ithaca_apssh_identity_device_list_h["device_list.h"]:::c18
    end
    subgraph n_sg_apssh_local_ui["apssh_local_ui"]
        n_include_ithaca_apssh_local_ui_local_service_h["local_service.h"]:::c20
        n_include_ithaca_apssh_local_ui_local_ui_h["local_ui.h"]:::c20
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_fingerprint_h["fingerprint.h"]:::c24
    end
    subgraph n_sg_apssh_transport["apssh_transport"]
        n_include_ithaca_apssh_transport_relay_address_h["relay_address.h"]:::c28
    end
    subgraph n_sg_artifact["artifact"]
        n_include_ithaca_artifact_artifact_h["artifact.h"]:::c30
        n_include_ithaca_artifact_inspect_h["inspect.h"]:::c30
        n_include_ithaca_artifact_watcher_h["watcher.h"]:::c30
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c39
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c41
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c41
        n_include_ithaca_crypto_tls_h["tls.h"]:::c41
    end
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["app.h"]:::c44
        n_include_ithaca_gui_images_h["images.h"]:::c44
    end
    subgraph n_sg_hooks["hooks"]
        n_include_ithaca_hooks_jobs_h["jobs.h"]:::c46
        n_include_ithaca_hooks_params_h["params.h"]:::c46
        n_include_ithaca_hooks_state_h["state.h"]:::c46
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_image_h["image.h"]:::c48
        n_include_ithaca_io_native_vfs_h["native_vfs.h"]:::c48
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c50
    end
    subgraph n_sg_net["net"]
        n_include_ithaca_net_route_h["route.h"]:::c56
    end
    subgraph n_sg_process["process"]
        n_include_ithaca_process_pty_process_h["pty_process.h"]:::c63
    end
    subgraph n_sg_tasks["tasks"]
        n_include_ithaca_tasks_job_manager_h["job_manager.h"]:::c68
        n_include_ithaca_tasks_service_h["service.h"]:::c68
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_i18n_h["i18n.h"]:::c75
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_format_h["format.h"]:::c77
        n_include_ithaca_view_grid_h["grid.h"]:::c77
        n_include_ithaca_view_ui_h["ui.h"]:::c77
    end
    subgraph n_sg_view_tests["view-tests"]
        n_tests_view_sample_page_h["sample_page.h"]:::c78
    end
    subgraph n_sg_view3d["view3d"]
        n_include_ithaca_view3d_viewport_h["viewport.h"]:::c79
    end
    subgraph n_sg_view3d_core["view3d_core"]
        n_include_ithaca_view3d_camera_h["camera.h"]:::c81
        n_include_ithaca_view3d_picking_h["picking.h"]:::c81
        n_include_ithaca_view3d_stereo_h["stereo.h"]:::c81
    end
    subgraph n_sg_workflow["workflow"]
        n_include_ithaca_workflow_artifact_service_h["artifact_service.h"]:::c83
        n_include_ithaca_workflow_cli_h["cli.h"]:::c83
        n_include_ithaca_workflow_registry_h["registry.h"]:::c83
        n_include_ithaca_workflow_session_h["session.h"]:::c83
        n_include_ithaca_workflow_state_h["state.h"]:::c83
        n_include_ithaca_workflow_step_h["step.h"]:::c83
    end
    n_examples_apssh_probe_main_cpp --> n_include_ithaca_apssh_connection_compat_h
    n_examples_apssh_probe_main_cpp --> n_include_ithaca_apssh_connection_control_connection_h
    n_examples_apssh_probe_main_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_examples_apssh_probe_main_cpp --> n_include_ithaca_apssh_transport_relay_address_h
    n_examples_apssh_probe_main_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_examples_apssh_probe_main_cpp --> n_include_ithaca_log_log_h
    n_examples_apssh_console_cpp --> n_examples_apssh_console_h
    n_examples_apssh_console_cpp --> n_include_ithaca_process_pty_process_h
    n_examples_apssh_console_h --> n_include_ithaca_process_pty_process_h
    n_examples_apssh_main_cpp --> n_examples_apssh_console_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_access_remote_access_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_chat_chat_frames_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_chat_chat_service_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_device_device_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_device_punch_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_device_route_share_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_identity_device_list_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_local_ui_local_service_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_local_ui_local_ui_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_secure_fingerprint_h
    n_examples_apssh_main_cpp --> n_include_ithaca_apssh_transport_relay_address_h
    n_examples_apssh_main_cpp --> n_include_ithaca_core_result_h
    n_examples_apssh_main_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_examples_apssh_main_cpp --> n_include_ithaca_crypto_tls_h
    n_examples_apssh_main_cpp --> n_include_ithaca_net_route_h
    n_examples_apssh_main_cpp --> n_include_ithaca_util_i18n_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_gui_app_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_gui_images_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_io_image_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view_format_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view_grid_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view_ui_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view3d_camera_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view3d_picking_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view3d_stereo_h
    n_examples_hello_3d_main_cpp --> n_include_ithaca_view3d_viewport_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_gui_app_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_hooks_jobs_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_hooks_params_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_hooks_state_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_io_image_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_tasks_job_manager_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_view_format_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_view_grid_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_view_ui_h
    n_examples_hello_gui_main_cpp --> n_tests_view_sample_page_h
    n_examples_hello_steps_count_step_cpp --> n_examples_hello_steps_steps_h
    n_examples_hello_steps_count_step_cpp --> n_include_ithaca_artifact_artifact_h
    n_examples_hello_steps_count_step_cpp --> n_include_ithaca_tasks_service_h
    n_examples_hello_steps_count_step_cpp --> n_include_ithaca_workflow_artifact_service_h
    n_examples_hello_steps_count_step_cpp --> n_include_ithaca_workflow_step_h
    n_examples_hello_steps_main_cpp --> n_examples_hello_steps_steps_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_hooks_jobs_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_io_native_vfs_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_tasks_job_manager_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_workflow_cli_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_workflow_registry_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_workflow_session_h
    n_examples_hello_steps_report_step_cpp --> n_examples_hello_steps_steps_h
    n_examples_hello_steps_report_step_cpp --> n_include_ithaca_artifact_artifact_h
    n_examples_hello_steps_report_step_cpp --> n_include_ithaca_artifact_watcher_h
    n_examples_hello_steps_report_step_cpp --> n_include_ithaca_workflow_state_h
    n_examples_hello_steps_report_step_cpp --> n_include_ithaca_workflow_step_h
    n_examples_hello_steps_steps_h --> n_include_ithaca_workflow_registry_h
    n_examples_ithaca_artifact_main_cpp --> n_include_ithaca_artifact_inspect_h
    n_examples_ithaca_artifact_main_cpp --> n_include_ithaca_io_native_vfs_h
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
| `examples/apssh-probe/main.cpp` | Ukazka apssh-probe: zkouska ziveho relay - dotaz compat a ridici spojeni noveho (neregistrovaneho) zarizeni az po vyrizene hello, cele pres zasobnik knihovny. | log, crypto, apssh_secure, apssh_transport, apssh_connection | main | `usage()`, `printEvent()`, `main()` |
| `examples/apssh/console.cpp` | Mistni terminal programu apssh: Windows konzole (VT vstup i vystup) a POSIX termios; u roury a souboru jen cteni a zapis. | process | main | `Console`, `append()`, `Console::size()`, `Console::read()`, `Console::write()`, `EscapeFilter::feed()` |
| `examples/apssh/console.h` | Mistni terminal programu apssh pro `shell`: primy rezim (bez radkovani a ozveny), neblokujici vstup, velikost, vystup, odpojeni `~.`. | process | main | `Console`, `EscapeFilter`, `feed()` |
| `examples/apssh/main.cpp` | Radkovy program apssh: cely prubeh zarizeni proti skutecnemu relay nad fasadou apssh_device - stav, registrace, pridani a schvaleni zarizeni, seznam, prejmenovani, odvolani, spojeni s merenim, naslouchani (echo), prikaz na jinem zarizeni (exec), chat a webove rozhrani (gui). | core, util, crypto, apssh_secure, apssh_chat, apssh_device, apssh_identity, apssh_access, apssh_local_ui, net, apssh_transport | main | `registerCzech()`, `useLanguage()`, `forgetEnvironment()`, `inputIsTerminal()`, `environmentValue()`, `Arguments`, `usage()`, `formatted()`, `out()`, `parseNumber()`, `parseArguments()`, `readLine()`, `readLineByByte()`, `readPassword()`, `confirm()`, `hexOf()`, `printCode()`, `report()`, `exitCodeOf()`, `linkText()`, `T()`, `openBrowser()`, `wide()`, `clockOf()`, `safeText()`, `printChatProblems()`, `Program`, `open()`, `askProxyPassword()`, `connect()`, `pump()`, `findDevice()`, `requireAccount()`, `status()`, `registerAccount()`, `deviceAdd()`, `approve()`, `devices()`, `changeList()`, `connectTo()`, `listen()`, `exec()`, `shell()`, `route()`, `punch()`, `openRemote()`, `gui()`, `chatCommand()`, `chatHistory()`, `openChat()`, `conversationOf()`, `chatDelete()`, `chatInteractive()`, `chatSend()`, `resetAccount()`, `forgetServiceKey()`, `printDevices()`, `Program::status()`, `Program::registerAccount()`, `Program::deviceAdd()`, `Program::approve()`, `Program::devices()`, `Program::changeList()`, `patternBytes()`, `data()`, `Program::connectTo()`, `echoSession()`, `Program::listen()`, `Program::openRemote()`, `std::move()`, `Program::exec()`, `Program::shell()`, `printRoute()`, `Program::punch()`, `Program::route()`, `Program::gui()`, `Program::openChat()`, `Program::conversationOf()`, `authorOf()`, `printMessage()`, `Program::chatCommand()`, `Program::chatSend()`, `Program::chatInteractive()`, `Keyboard`, `Program::chatDelete()`, `Program::chatHistory()`, `Program::resetAccount()`, `Program::forgetServiceKey()`, `main()` |
| `examples/hello-3d/main.cpp` | Ukazka hello-3d: procedurni "hlava" (elipsoid s UV sachovnici po rozich), dratovy prekryv, kotvy tazene po povrchu, po ose a v rovine, jedno oko nebo split-screen stereo s parametry. | gui, view, view3d, view3d_core, io | gui | `HeadMesh`, `surface()`, `build()`, `deform()`, `checkerTexture()`, `Anchor`, `stereoPath()`, `Hello3dApp`, `Hello3dApp()`, `onFrameBegin()`, `draw()`, `style()`, `drawControls()`, `drawScene()`, `main()` |
| `examples/hello-gui/main.cpp` | Ukazka hello-gui: ukazkova stranka (view::Ui) ve skutecnem okne, uloha na pozadi a obrazek menici se z pracovniho vlakna. | gui, view, hooks, tasks, io, view-tests | gui | `RunReport`, `SimpleParamSet`, `indexOf()`, `set()`, `valueName()`, `add()`, `makeStepImage()`, `HelloHooks`, `advance()`, `startExport()`, `HelloApp`, `onFrameBegin()`, `draw()`, `addLog()`, `drawMenu()`, `drawLog()`, `drawKeys()`, `drawList()`, `quitRequested()`, `onShutdown()`, `LogEntry`, `main()` |
| `examples/hello-steps/count_step.cpp` | Ukazka hello-steps, modul "count": sluzba pocita na pozadi, prubezne zapisuje artefakt a po preruseni navaze. | workflow, tasks, artifact | any | `CountService`, `onStart()`, `step()`, `makeArtifact()`, `CountStep`, `open()`, `close()`, `runHeadless()`, `install_count()` |
| `examples/hello-steps/main.cpp` | Ukazka hello-steps: dva kroky workflow spojene jen souborem - sluzba prubezne zapisuje artefakt, druhy krok na zmenu reaguje. | workflow, tasks, io, hooks | any | `runLive()`, `count_args()`, `session()`, `main()`, `args()` |
| `examples/hello-steps/report_step.cpp` | Ukazka hello-steps, modul "report": sleduje zmeny vstupniho artefaktu a po kazde zmene prepocita svuj vystup. | workflow, artifact | any | `ReportStep`, `open()`, `runHeadless()`, `compute()`, `install_report()` |
| `examples/hello-steps/steps.h` | Ukazka hello-steps: prihlasovaci funkce dvou modulu kroku (count a report). | workflow | any | `install_count()`, `install_report()` |
| `examples/ithaca-artifact/main.cpp` | Nastroj prikazove radky ithaca-artifact: vypis (dump), hlavicka (header) a kontrola (verify) artefaktu. | artifact, io | any | `main()`, `args()` |
