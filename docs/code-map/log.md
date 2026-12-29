# Mapa kódu – ithaca-lib: `log`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_log["log"]
        n_include_ithaca_log_app_log_h["<b>app_log.h</b><br/>AppLogOptions<br/>resolveLogDir()<br/>openAppLog()"]:::c71
        n_include_ithaca_log_audio_thread_log_h["<b>audio_thread_log.h</b>"]:::c71
        n_include_ithaca_log_log_h["<b>log.h</b><br/>Severity<br/>LogEntry<br/>severity_to_string()<br/>severity_from_string()<br/>Logger<br/>instance()<br/>setMinSeverity()<br/>getMinSeverity()<br/>… +41"]:::c71
        n_include_ithaca_log_log_ring_h["<b>log_ring.h</b><br/>LogRing<br/>LogRing()<br/>attach()<br/>detach()<br/>push()<br/>snapshot()<br/>size()<br/>capacity()<br/>… +1"]:::c71
        n_src_log_app_log_cpp["<b>app_log.cpp</b><br/>resolveLogDir()<br/>openAppLog()"]:::c71
        n_src_log_audio_thread_log_cpp["<b>audio_thread_log.cpp</b><br/>setupAudioThreadOnceLogged()"]:::c71
        n_src_log_log_cpp["<b>log.cpp</b><br/>SubscriberScope<br/>copyText()<br/>toLower()<br/>severity_to_string()<br/>severity_from_string()<br/>Logger::instance()<br/>dumpProcessBlackBox()<br/>Logger::openFile()<br/>… +35"]:::c71
        n_src_log_log_ring_cpp["<b>log_ring.cpp</b><br/>LogRing::attach()<br/>LogRing::detach()<br/>LogRing::push()<br/>lock()<br/>LogRing::snapshot()<br/>LogRing::size()<br/>LogRing::clear()"]:::c71
    end
    subgraph n_sg_ap_tests["ap-tests"]
        n_tests_ap_support_ap_test_util_h["ap_test_util.h"]:::c2
    end
    subgraph n_sg_ap_c["ap_c"]
        n_src_ap_c_api_ap_c_cpp["ap_c.cpp"]:::c3
        n_src_ap_c_api_c_api_support_h["c_api_support.h"]:::c3
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_control_client_h["control_client.h"]:::c9
        n_include_ithaca_ap_control_control_server_h["control_server.h"]:::c9
        n_include_ithaca_ap_control_device_session_h["device_session.h"]:::c9
    end
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_device_h["device.h"]:::c11
        n_src_ap_device_device_cpp["device.cpp"]:::c11
    end
    subgraph n_sg_ap_events["ap_events"]
        n_include_ithaca_ap_events_event_h["event.h"]:::c13
    end
    subgraph n_sg_ap_events_tests["ap_events-tests"]
        n_tests_ap_events_example_ap_events_cpp["example_ap_events.cpp"]:::c14
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_device_list_h["device_list.h"]:::c15
        n_include_ithaca_ap_identity_device_list_keeper_h["device_list_keeper.h"]:::c15
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_device_channel_h["device_channel.h"]:::c21
        n_include_ithaca_ap_secure_relay_channel_h["relay_channel.h"]:::c21
    end
    subgraph n_sg_artifact["artifact"]
        n_src_artifact_throttled_writer_cpp["throttled_writer.cpp"]:::c26
    end
    subgraph n_sg_cb11_c["cb11_c"]
        n_src_cb11_c_api_cb11_c_cpp["cb11_c.cpp"]:::c37
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_examples["examples"]
        n_examples_ap_probe_main_cpp["main.cpp"]:::c57
    end
    subgraph n_sg_gui["gui"]
        n_src_gui_app_host_cpp["app_host.cpp"]:::c58
        n_src_gui_d3d11_renderer_cpp["d3d11_renderer.cpp"]:::c58
        n_src_gui_embedded_view_macos_mm["embedded_view_macos.mm"]:::c58
        n_src_gui_embedded_view_windows_cpp["embedded_view_windows.cpp"]:::c58
        n_src_gui_images_cpp["images.cpp"]:::c58
        n_src_gui_imgui_canvas_cpp["imgui_canvas.cpp"]:::c58
        n_src_gui_metal_renderer_mm["metal_renderer.mm"]:::c58
        n_src_gui_system_macos_mm["system_macos.mm"]:::c58
        n_src_gui_system_windows_cpp["system_windows.cpp"]:::c58
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_test_system_cpp["test_system.cpp"]:::c61
    end
    subgraph n_sg_gui_c["gui_c"]
        n_src_gui_c_api_gui_c_cpp["gui_c.cpp"]:::c62
    end
    subgraph n_sg_io["io"]
        n_src_io_private_file_cpp["private_file.cpp"]:::c69
    end
    subgraph n_sg_log_tests["log-tests"]
        n_tests_log_crash_child_cpp["crash_child.cpp"]:::c72
        n_tests_log_example_log_cpp["example_log.cpp"]:::c72
        n_tests_log_test_log_cpp["test_log.cpp"]:::c72
        n_tests_log_test_log_black_box_cpp["test_log_black_box.cpp"]:::c72
        n_tests_log_test_log_file_cpp["test_log_file.cpp"]:::c72
        n_tests_log_test_log_full_cpp["test_log_full.cpp"]:::c72
        n_tests_log_test_log_ring_cpp["test_log_ring.cpp"]:::c72
        n_tests_log_test_log_rt_noalloc_cpp["test_log_rt_noalloc.cpp"]:::c72
        n_tests_log_test_log_rt_threads_cpp["test_log_rt_threads.cpp"]:::c72
        n_tests_log_test_log_subscribers_cpp["test_log_subscribers.cpp"]:::c72
    end
    subgraph n_sg_process["process"]
        n_src_process_process_job_cpp["process_job.cpp"]:::c83
        n_src_process_process_posix_cpp["process_posix.cpp"]:::c83
        n_src_process_process_win_cpp["process_win.cpp"]:::c83
        n_src_process_worker_process_cpp["worker_process.cpp"]:::c83
    end
    subgraph n_sg_render["render"]
        n_src_render_gl_renderer_cpp["gl_renderer.cpp"]:::c87
        n_src_render_gl_scene_cpp["gl_scene.cpp"]:::c87
    end
    subgraph n_sg_tasks["tasks"]
        n_src_tasks_job_manager_cpp["job_manager.cpp"]:::c90
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_audio_thread_h["audio_thread.h"]:::c97
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c97
        n_include_ithaca_util_iso_time_h["iso_time.h"]:::c97
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c97
    end
    subgraph n_sg_view3d["view3d"]
        n_src_view3d_viewport_cpp["viewport.cpp"]:::c101
    end
    n_examples_ap_probe_main_cpp --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_events_event_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_identity_device_list_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_identity_device_list_keeper_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_log_log_h
    n_include_ithaca_log_app_log_h --> n_include_ithaca_core_result_h
    n_include_ithaca_log_app_log_h --> n_include_ithaca_log_log_h
    n_include_ithaca_log_audio_thread_log_h --> n_include_ithaca_log_log_h
    n_include_ithaca_log_log_h --> n_include_ithaca_core_result_h
    n_include_ithaca_log_log_ring_h --> n_include_ithaca_log_log_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_log_log_h
    n_src_ap_c_api_c_api_support_h --> n_include_ithaca_log_log_h
    n_src_ap_device_device_cpp --> n_include_ithaca_log_app_log_h
    n_src_artifact_throttled_writer_cpp --> n_include_ithaca_log_log_h
    n_src_cb11_c_api_cb11_c_cpp --> n_include_ithaca_log_log_h
    n_src_gui_app_host_cpp --> n_include_ithaca_log_app_log_h
    n_src_gui_app_host_cpp --> n_include_ithaca_log_log_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_log_log_h
    n_src_gui_d3d11_renderer_cpp --> n_include_ithaca_log_log_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_log_log_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_log_log_h
    n_src_gui_images_cpp --> n_include_ithaca_log_log_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_log_log_h
    n_src_gui_metal_renderer_mm --> n_include_ithaca_log_log_h
    n_src_gui_system_macos_mm --> n_include_ithaca_log_log_h
    n_src_gui_system_windows_cpp --> n_include_ithaca_log_log_h
    n_src_io_private_file_cpp --> n_include_ithaca_log_log_h
    n_src_log_app_log_cpp --> n_include_ithaca_log_app_log_h
    n_src_log_app_log_cpp --> n_include_ithaca_util_config_dir_h
    n_src_log_app_log_cpp --> n_include_ithaca_util_iso_time_h
    n_src_log_app_log_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_log_audio_thread_log_cpp --> n_include_ithaca_log_audio_thread_log_h
    n_src_log_audio_thread_log_cpp --> n_include_ithaca_util_audio_thread_h
    n_src_log_log_cpp --> n_include_ithaca_log_log_h
    n_src_log_log_cpp --> n_include_ithaca_util_iso_time_h
    n_src_log_log_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_log_log_ring_cpp --> n_include_ithaca_log_log_ring_h
    n_src_process_process_job_cpp --> n_include_ithaca_log_log_h
    n_src_process_process_posix_cpp --> n_include_ithaca_log_log_h
    n_src_process_process_win_cpp --> n_include_ithaca_log_log_h
    n_src_process_worker_process_cpp --> n_include_ithaca_log_log_h
    n_src_render_gl_renderer_cpp --> n_include_ithaca_log_log_h
    n_src_render_gl_scene_cpp --> n_include_ithaca_log_log_h
    n_src_tasks_job_manager_cpp --> n_include_ithaca_log_log_h
    n_src_view3d_viewport_cpp --> n_include_ithaca_log_log_h
    n_tests_ap_events_example_ap_events_cpp --> n_include_ithaca_log_log_h
    n_tests_ap_support_ap_test_util_h --> n_include_ithaca_log_log_h
    n_tests_gui_test_system_cpp --> n_include_ithaca_log_log_h
    n_tests_log_crash_child_cpp --> n_include_ithaca_log_log_h
    n_tests_log_example_log_cpp --> n_include_ithaca_log_app_log_h
    n_tests_log_example_log_cpp --> n_include_ithaca_log_log_h
    n_tests_log_example_log_cpp --> n_include_ithaca_log_log_ring_h
    n_tests_log_test_log_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_black_box_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_file_cpp --> n_include_ithaca_log_app_log_h
    n_tests_log_test_log_file_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_full_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_ring_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_ring_cpp --> n_include_ithaca_log_log_ring_h
    n_tests_log_test_log_rt_noalloc_cpp --> n_include_ithaca_log_audio_thread_log_h
    n_tests_log_test_log_rt_noalloc_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_rt_threads_cpp --> n_include_ithaca_log_log_h
    n_tests_log_test_log_subscribers_cpp --> n_include_ithaca_log_log_h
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
| `include/ithaca/log/app_log.h` | Otevreni souboru logu aplikace: urceni slozky logu a jmena souboru podle programu. | core | any | `AppLogOptions`, `resolveLogDir()`, `openAppLog()` |
| `include/ithaca/log/audio_thread_log.h` | Nastaveni audio vlakna (denormaly, RT priorita) s hlasenim vysledku do RT logu. | – | audio | – |
| `include/ithaca/log/log.h` | Sdileny logger: urovne, kanaly, zapis z beznych i real-time vlaken, odberatele, soubor. | core | any | `Severity`, `LogEntry`, `severity_to_string()`, `severity_from_string()`, `Logger`, `instance()`, `setMinSeverity()`, `getMinSeverity()`, `setConsole()`, `openFile()`, `closeFile()`, `filePath()`, `setChannelLevel()`, `clearChannelLevels()`, `setChannelLevels()`, `channelLevelsSpec()`, `effectiveSeverity()`, `channels()`, `log()`, `vlog()`, `logFull()`, `logRT()`, `vlogRT()`, `rtDroppedCount()`, `startRtFlush()`, `stopRtFlush()`, `rtFlushRunning()`, `flushRtNow()`, `addSubscriber()`, `removeSubscriber()`, `clearSubscribers()`, `nestedSuppressedCount()`, `dumpBlackBox()`, `Record`, `RtSlot`, `ChannelLevel`, `SubscriberSlot`, `shouldLog()`, `recordBlackBox()`, `writeLine()`, `writeFullLine()`, `rotateFileLocked()`, `deliverToSubscribers()`, `formatClock()`, `refreshLocalOffset()`, `rtFront()`, `rtPop()`, `flushThreadMain()`, `dumpProcessBlackBox()` |
| `include/ithaca/log/log_ring.h` | Kruhovy buffer poslednich zaznamu logu pro stranku logu v GUI (bez zavislosti na GUI). | – | any | `LogRing`, `LogRing()`, `attach()`, `detach()`, `push()`, `snapshot()`, `size()`, `capacity()`, `clear()` |
| `src/log/app_log.cpp` | Urceni slozky logu a otevreni souboru logu aplikace. | util | any | `resolveLogDir()`, `openAppLog()` |
| `src/log/audio_thread_log.cpp` | Hlaseni vysledku nastaveni audio vlakna do RT logu. | util | audio | `setupAudioThreadOnceLogged()` |
| `src/log/log.cpp` | Implementace loggeru: RT fronta MPSC, flush vlakno, kanaly, odberatele, soubor, cerna skrinka. | util | any | `SubscriberScope`, `copyText()`, `toLower()`, `severity_to_string()`, `severity_from_string()`, `Logger::instance()`, `dumpProcessBlackBox()`, `Logger::openFile()`, `lock()`, `okStatus()`, `Logger::closeFile()`, `Logger::filePath()`, `Logger::rotateFileLocked()`, `Logger::effectiveSeverity()`, `Logger::shouldLog()`, `Logger::setChannelLevel()`, `Logger::clearChannelLevels()`, `Logger::setChannelLevels()`, `Logger::channelLevelsSpec()`, `Logger::channels()`, `Logger::refreshLocalOffset()`, `Logger::formatClock()`, `Logger::writeLine()`, `Logger::writeFullLine()`, `Logger::recordBlackBox()`, `Logger::dumpBlackBox()`, `Logger::log()`, `Logger::vlog()`, `Logger::logFull()`, `Logger::logRT()`, `Logger::vlogRT()`, `Logger::rtFront()`, `Logger::rtPop()`, `Logger::flushRtNow()`, `reader_lock()`, `Logger::flushThreadMain()`, `Logger::startRtFlush()`, `control_lock()`, `Logger::stopRtFlush()`, `Logger::addSubscriber()`, `Logger::removeSubscriber()`, `Logger::clearSubscribers()`, `Logger::deliverToSubscribers()` |
| `src/log/log_ring.cpp` | Implementace kruhoveho bufferu zaznamu logu. | – | any | `LogRing::attach()`, `LogRing::detach()`, `LogRing::push()`, `lock()`, `LogRing::snapshot()`, `LogRing::size()`, `LogRing::clear()` |
