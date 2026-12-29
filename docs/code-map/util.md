# Mapa kódu – ithaca-lib: `util`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_util["util"]
        n_include_ithaca_util_audio_thread_h["<b>audio_thread.h</b><br/>AudioThreadSetup<br/>setupAudioThreadOnce()"]:::c97
        n_include_ithaca_util_config_dir_h["<b>config_dir.h</b><br/>ConfigDirCandidates<br/>defaultConfigDirCandidates()<br/>ConfigDirScope<br/>ConfigDir<br/>resolveConfigDir()<br/>isValidAppId()<br/>AppDirs<br/>appDirs()<br/>… +2"]:::c97
        n_include_ithaca_util_console_input_h["<b>console_input.h</b><br/>readInput()<br/>readInputLine()<br/>inputBuffered()"]:::c97
        n_include_ithaca_util_crash_handler_h["<b>crash_handler.h</b><br/>Options<br/>PreviousRun<br/>install()<br/>markCleanExit()<br/>writeTestReport()"]:::c97
        n_include_ithaca_util_crc32_h["<b>crc32.h</b><br/>crc32Update()"]:::c97
        n_include_ithaca_util_denormals_h["<b>denormals.h</b><br/>readArm64Fpcr()<br/>volatile()<br/>writeArm64Fpcr()<br/>enableFlushDenormals()<br/>ScopedFlushDenormals"]:::c97
        n_include_ithaca_util_endian_h["<b>endian.h</b><br/>putBe16()<br/>putBe32()<br/>putBe64()<br/>getBe16()<br/>getBe32()<br/>getBe64()<br/>putLe16()<br/>putLe32()<br/>… +4"]:::c97
        n_include_ithaca_util_i18n_h["<b>i18n.h</b><br/>setLang()<br/>lang()<br/>langKey()<br/>langFromKey()<br/>add()<br/>addDefault()<br/>addScoped()<br/>tr()<br/>… +3"]:::c97
        n_include_ithaca_util_iso_time_h["<b>iso_time.h</b><br/>nowMicros()<br/>microsToIso()<br/>nowIso()"]:::c97
        n_include_ithaca_util_parallel_h["<b>parallel.h</b><br/>workerBudget()<br/>parallelFor()<br/>loaderWorkers()"]:::c97
        n_include_ithaca_util_rt_priority_h["<b>rt_priority.h</b><br/>RtAudioStatus<br/>RtAudioParams<br/>enableRealtimeAudio()<br/>disableRealtimeAudio()"]:::c97
        n_include_ithaca_util_rt_retire_queue_h["<b>rt_retire_queue.h</b><br/>RtRetireQueue<br/>push()<br/>collect()"]:::c97
        n_include_ithaca_util_safe_filename_h["<b>safe_filename.h</b><br/>SafeFilenameOptions"]:::c97
        n_include_ithaca_util_sysinfo_h["<b>sysinfo.h</b><br/>systemTotalRamBytes()<br/>systemAvailableRamBytes()"]:::c97
        n_include_ithaca_util_triple_buffer_h["<b>triple_buffer.h</b><br/>TripleBuffer<br/>TripleBuffer()<br/>publish()<br/>prepareWrite()<br/>commitWrite()<br/>hasPending()<br/>consume()<br/>read()<br/>… +1"]:::c97
        n_include_ithaca_util_utf8_h["<b>utf8.h</b><br/>isValidUtf8()<br/>utf8PrefixSize()<br/>utf8TruncateBytes()<br/>utf8CodepointCount()<br/>normalizeUtf8Nfc()<br/>utf8NfcEncodedSize()<br/>normalizeUtf8NfcInto()"]:::c97
        n_include_ithaca_util_utf8_path_h["<b>utf8_path.h</b><br/>u8path()<br/>std::filesystem::path()<br/>u8str()<br/>std::string()<br/>processIsUtf8()<br/>requireProcessUtf8()<br/>ConsoleUtf8"]:::c97
        n_src_util_audio_thread_cpp["<b>audio_thread.cpp</b><br/>setupAudioThreadOnce()"]:::c97
        n_src_util_config_dir_cpp["<b>config_dir.cpp</b><br/>envValue()<br/>joinPath()<br/>u8str()<br/>tryDirectory()<br/>checkSuffix()<br/>checkDirs()<br/>defaultConfigDirCandidates()<br/>resolveConfigDir()<br/>… +4"]:::c97
        n_src_util_console_input_cpp["<b>console_input.cpp</b><br/>wipe()<br/>PendingInput<br/>stdinIsConsole()<br/>encodeUtf8()<br/>fillFromConsoleLocked()<br/>charLength()<br/>dropTakenLocked()<br/>readLocked()<br/>… +5"]:::c97
        n_src_util_crash_handler_cpp["<b>crash_handler.cpp</b><br/>Out<br/>ok()<br/>write()<br/>printf()<br/>close()<br/>makeReportBaseName()<br/>openOut()<br/>writeStack()<br/>… +14"]:::c97
        n_src_util_crc32_cpp["<b>crc32.cpp</b><br/>tables()<br/>readLe32()<br/>crc32Update()"]:::c97
        n_src_util_i18n_cpp["<b>i18n.cpp</b><br/>tableMutex()<br/>storage()<br/>commonMap()<br/>scopedMap()<br/>keepText()<br/>langFromKey()<br/>add()<br/>key()<br/>… +5"]:::c97
        n_src_util_iso_time_cpp["<b>iso_time.cpp</b><br/>nowMicros()<br/>daysToCivil()<br/>microsToIso()<br/>std::string()"]:::c97
        n_src_util_parallel_cpp["<b>parallel.cpp</b><br/>parseWorkerBudgetEnv()<br/>workerBudget()"]:::c97
        n_src_util_rt_priority_cpp["<b>rt_priority.cpp</b><br/>enableRealtimeAudio()<br/>disableRealtimeAudio()"]:::c97
        n_src_util_safe_filename_cpp["<b>safe_filename.cpp</b><br/>decodeUtf8Char()<br/>isBidiControl()<br/>isForbiddenAsciiChar()<br/>trimDotsAndSpaces()<br/>isWindowsReservedName()<br/>u()<br/>sanitizeCore()<br/>truncateToMaxBytes()<br/>… +1"]:::c97
        n_src_util_sysinfo_cpp["<b>sysinfo.cpp</b><br/>systemTotalRamBytes()<br/>systemAvailableRamBytes()"]:::c97
        n_src_util_utf8_cpp["<b>utf8.cpp</b><br/>wipeBytes()<br/>ScopedCodepointWipe<br/>decodeUtf8At()<br/>utf8EncodedLengthOf()<br/>encodeUtf8One()<br/>combiningClass()<br/>decomposeRecursive()<br/>tryComposePair()<br/>… +10"]:::c97
        n_src_util_utf8_nfc_tables_h["<b>utf8_nfc_tables.h</b><br/>CanonicalPair<br/>isStrictlySortedDecomp()<br/>isStrictlySortedComp()"]:::c97
        n_src_util_utf8_path_cpp["<b>utf8_path.cpp</b><br/>processIsUtf8()<br/>requireProcessUtf8()"]:::c97
    end
    subgraph n_sg_ap_c["ap_c"]
        n_src_ap_c_api_ap_c_primitives_cpp["ap_c_primitives.cpp"]:::c3
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_src_ap_codec_text_cpp["text.cpp"]:::c5
    end
    subgraph n_sg_ap_device_tests["ap_device-tests"]
        n_tests_ap_device_test_device_cpp["test_device.cpp"]:::c12
    end
    subgraph n_sg_ap_local_web["ap_local_web"]
        n_src_ap_local_ui_local_ui_cpp["local_ui.cpp"]:::c18
    end
    subgraph n_sg_ap_profile["ap_profile"]
        n_src_ap_profile_profile_cpp["profile.cpp"]:::c19
    end
    subgraph n_sg_artifact["artifact"]
        n_src_artifact_artifact_cpp["artifact.cpp"]:::c26
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto_platform["crypto_platform"]
        n_src_crypto_platform_device_keys_cpp["device_keys.cpp"]:::c55
        n_src_crypto_platform_os_store_windows_cpp["os_store_windows.cpp"]:::c55
    end
    subgraph n_sg_gui["gui"]
        n_src_gui_app_host_cpp["app_host.cpp"]:::c58
        n_src_gui_embedded_view_macos_mm["embedded_view_macos.mm"]:::c58
        n_src_gui_embedded_view_windows_cpp["embedded_view_windows.cpp"]:::c58
        n_src_gui_imgui_canvas_cpp["imgui_canvas.cpp"]:::c58
        n_src_gui_imgui_ui_h["imgui_ui.h"]:::c58
        n_src_gui_imgui_ui_more_cpp["imgui_ui_more.cpp"]:::c58
        n_src_gui_imgui_ui_util_h["imgui_ui_util.h"]:::c58
        n_src_gui_texts_cpp["texts.cpp"]:::c58
        n_src_gui_theme_cpp["theme.cpp"]:::c58
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_test_dialogs_theme_cpp["test_dialogs_theme.cpp"]:::c61
        n_tests_gui_test_status_texts_cpp["test_status_texts.cpp"]:::c61
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_prefs_h["prefs.h"]:::c69
        n_src_io_file_handle_cpp["file_handle.cpp"]:::c69
        n_src_io_file_writer_cpp["file_writer.cpp"]:::c69
        n_src_io_hash_cpp["hash.cpp"]:::c69
        n_src_io_native_vfs_cpp["native_vfs.cpp"]:::c69
        n_src_io_private_file_cpp["private_file.cpp"]:::c69
    end
    subgraph n_sg_io_tests["io-tests"]
        n_tests_io_example_settings_cpp["example_settings.cpp"]:::c70
        n_tests_io_test_prefs_cpp["test_prefs.cpp"]:::c70
    end
    subgraph n_sg_log["log"]
        n_src_log_app_log_cpp["app_log.cpp"]:::c71
        n_src_log_audio_thread_log_cpp["audio_thread_log.cpp"]:::c71
        n_src_log_log_cpp["log.cpp"]:::c71
    end
    subgraph n_sg_log_tests["log-tests"]
        n_tests_log_crash_child_cpp["crash_child.cpp"]:::c72
        n_tests_log_test_crash_report_cpp["test_crash_report.cpp"]:::c72
        n_tests_log_test_log_file_cpp["test_log_file.cpp"]:::c72
    end
    subgraph n_sg_process["process"]
        n_src_process_executable_path_cpp["executable_path.cpp"]:::c83
        n_src_process_process_common_cpp["process_common.cpp"]:::c83
    end
    subgraph n_sg_tasks["tasks"]
        n_src_tasks_thread_rules_cpp["thread_rules.cpp"]:::c90
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_recording_ui_h["recording_ui.h"]:::c92
    end
    subgraph n_sg_util_tests["util-tests"]
        n_tests_util_example_util_cpp["example_util.cpp"]:::c98
        n_tests_util_test_config_dir_cpp["test_config_dir.cpp"]:::c98
        n_tests_util_test_console_input_cpp["test_console_input.cpp"]:::c98
        n_tests_util_test_crash_handler_cpp["test_crash_handler.cpp"]:::c98
        n_tests_util_test_crc32_cpp["test_crc32.cpp"]:::c98
        n_tests_util_test_endian_cpp["test_endian.cpp"]:::c98
        n_tests_util_test_i18n_cpp["test_i18n.cpp"]:::c98
        n_tests_util_test_i18n_threads_cpp["test_i18n_threads.cpp"]:::c98
        n_tests_util_test_rt_retire_queue_cpp["test_rt_retire_queue.cpp"]:::c98
        n_tests_util_test_safe_filename_cpp["test_safe_filename.cpp"]:::c98
        n_tests_util_test_system_cpp["test_system.cpp"]:::c98
        n_tests_util_test_triple_buffer_cpp["test_triple_buffer.cpp"]:::c98
        n_tests_util_test_utf8_cpp["test_utf8.cpp"]:::c98
        n_tests_util_test_utf8_path_cpp["test_utf8_path.cpp"]:::c98
    end
    n_include_ithaca_io_prefs_h --> n_include_ithaca_util_config_dir_h
    n_include_ithaca_testkit_recording_ui_h --> n_include_ithaca_util_i18n_h
    n_include_ithaca_util_audio_thread_h --> n_include_ithaca_util_rt_priority_h
    n_include_ithaca_util_config_dir_h --> n_include_ithaca_core_result_h
    n_include_ithaca_util_crash_handler_h --> n_include_ithaca_core_result_h
    n_include_ithaca_util_utf8_h --> n_include_ithaca_core_result_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_util_safe_filename_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_util_utf8_h
    n_src_ap_codec_text_cpp --> n_include_ithaca_util_utf8_h
    n_src_ap_local_ui_local_ui_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_util_config_dir_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_util_crc32_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_artifact_artifact_cpp --> n_include_ithaca_util_crc32_h
    n_src_artifact_artifact_cpp --> n_include_ithaca_util_iso_time_h
    n_src_crypto_platform_device_keys_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_crypto_platform_os_store_windows_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_gui_app_host_cpp --> n_include_ithaca_util_config_dir_h
    n_src_gui_app_host_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_util_config_dir_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_util_utf8_path_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_util_config_dir_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_util_i18n_h
    n_src_gui_imgui_ui_h --> n_include_ithaca_util_i18n_h
    n_src_gui_imgui_ui_more_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_gui_imgui_ui_util_h --> n_include_ithaca_util_i18n_h
    n_src_gui_texts_cpp --> n_include_ithaca_util_i18n_h
    n_src_gui_theme_cpp --> n_include_ithaca_util_i18n_h
    n_src_io_file_handle_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_io_file_writer_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_io_hash_cpp --> n_include_ithaca_util_crc32_h
    n_src_io_native_vfs_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_io_private_file_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_log_app_log_cpp --> n_include_ithaca_util_config_dir_h
    n_src_log_app_log_cpp --> n_include_ithaca_util_iso_time_h
    n_src_log_app_log_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_log_audio_thread_log_cpp --> n_include_ithaca_util_audio_thread_h
    n_src_log_log_cpp --> n_include_ithaca_util_iso_time_h
    n_src_log_log_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_process_executable_path_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_process_process_common_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_tasks_thread_rules_cpp --> n_include_ithaca_util_parallel_h
    n_src_util_audio_thread_cpp --> n_include_ithaca_util_audio_thread_h
    n_src_util_audio_thread_cpp --> n_include_ithaca_util_denormals_h
    n_src_util_config_dir_cpp --> n_include_ithaca_util_config_dir_h
    n_src_util_config_dir_cpp --> n_include_ithaca_util_iso_time_h
    n_src_util_config_dir_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_util_console_input_cpp --> n_include_ithaca_util_console_input_h
    n_src_util_crash_handler_cpp --> n_include_ithaca_util_config_dir_h
    n_src_util_crash_handler_cpp --> n_include_ithaca_util_crash_handler_h
    n_src_util_crash_handler_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_util_crc32_cpp --> n_include_ithaca_util_crc32_h
    n_src_util_i18n_cpp --> n_include_ithaca_util_i18n_h
    n_src_util_iso_time_cpp --> n_include_ithaca_util_iso_time_h
    n_src_util_parallel_cpp --> n_include_ithaca_util_parallel_h
    n_src_util_rt_priority_cpp --> n_include_ithaca_util_rt_priority_h
    n_src_util_safe_filename_cpp --> n_include_ithaca_util_safe_filename_h
    n_src_util_safe_filename_cpp --> n_include_ithaca_util_utf8_h
    n_src_util_sysinfo_cpp --> n_include_ithaca_util_sysinfo_h
    n_src_util_utf8_cpp --> n_include_ithaca_util_utf8_h
    n_src_util_utf8_cpp --> n_src_util_utf8_nfc_tables_h
    n_src_util_utf8_path_cpp --> n_include_ithaca_util_utf8_path_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_util_utf8_path_h
    n_tests_gui_test_dialogs_theme_cpp --> n_include_ithaca_util_i18n_h
    n_tests_gui_test_status_texts_cpp --> n_include_ithaca_util_i18n_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_util_config_dir_h
    n_tests_io_test_prefs_cpp --> n_include_ithaca_util_config_dir_h
    n_tests_log_crash_child_cpp --> n_include_ithaca_util_crash_handler_h
    n_tests_log_test_crash_report_cpp --> n_include_ithaca_util_crash_handler_h
    n_tests_log_test_log_file_cpp --> n_include_ithaca_util_config_dir_h
    n_tests_util_example_util_cpp --> n_include_ithaca_util_config_dir_h
    n_tests_util_example_util_cpp --> n_include_ithaca_util_crash_handler_h
    n_tests_util_example_util_cpp --> n_include_ithaca_util_crc32_h
    n_tests_util_example_util_cpp --> n_include_ithaca_util_utf8_path_h
    n_tests_util_test_config_dir_cpp --> n_include_ithaca_util_config_dir_h
    n_tests_util_test_console_input_cpp --> n_include_ithaca_util_console_input_h
    n_tests_util_test_crash_handler_cpp --> n_include_ithaca_util_crash_handler_h
    n_tests_util_test_crc32_cpp --> n_include_ithaca_util_crc32_h
    n_tests_util_test_endian_cpp --> n_include_ithaca_util_endian_h
    n_tests_util_test_i18n_cpp --> n_include_ithaca_util_i18n_h
    n_tests_util_test_i18n_threads_cpp --> n_include_ithaca_util_i18n_h
    n_tests_util_test_rt_retire_queue_cpp --> n_include_ithaca_util_rt_retire_queue_h
    n_tests_util_test_safe_filename_cpp --> n_include_ithaca_util_safe_filename_h
    n_tests_util_test_safe_filename_cpp --> n_include_ithaca_util_utf8_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_audio_thread_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_denormals_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_iso_time_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_parallel_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_rt_priority_h
    n_tests_util_test_system_cpp --> n_include_ithaca_util_sysinfo_h
    n_tests_util_test_triple_buffer_cpp --> n_include_ithaca_util_triple_buffer_h
    n_tests_util_test_utf8_cpp --> n_include_ithaca_util_utf8_h
    n_tests_util_test_utf8_path_cpp --> n_include_ithaca_util_utf8_path_h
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
| `include/ithaca/util/audio_thread.h` | Jednorazove nastaveni audio vlakna: vypnuti denormalu a volitelne RT priorita. | – | audio | `AudioThreadSetup`, `setupAudioThreadOnce()` |
| `include/ithaca/util/config_dir.h` | Spolecna uzivatelska slozka konfigurace a jmena souboru podle identifikatoru aplikace. | core | any | `ConfigDirCandidates`, `defaultConfigDirCandidates()`, `ConfigDirScope`, `ConfigDir`, `resolveConfigDir()`, `isValidAppId()`, `AppDirs`, `appDirs()`, `configFile()`, `configSubdir()` |
| `include/ithaca/util/console_input.h` | Cteni standardniho vstupu v UTF-8 nezavisle na kodove strance konzole (Windows: ReadConsoleW). | – | any (stdin cte naraz jedno vlakno; funkce se vzajemne vylucuji) | `readInput()`, `readInputLine()`, `inputBuffered()` |
| `include/ithaca/util/crash_handler.h` | Obsluha padu aplikace: zprava o padu se zasobnikem a poslednimi zaznamy logu. | core | any | `Options`, `PreviousRun`, `install()`, `markCleanExit()`, `writeTestReport()` |
| `include/ithaca/util/crc32.h` | Kontrolni soucet CRC-32 (IEEE 802.3, jako zlib a PNG), rychla varianta slicing-by-8. | – | any | `crc32Update()` |
| `include/ithaca/util/denormals.h` | Vypnuti denormalnich cisel (flush-to-zero) na aktualnim vlakne - trvale i RAII rozsahem. | – | audio | `readArm64Fpcr()`, `volatile()`, `writeArm64Fpcr()`, `enableFlushDenormals()`, `ScopedFlushDenormals` |
| `include/ithaca/util/endian.h` | Zapis a cteni celych cisel bez znamenka (16, 32, 64 bitu) do bajtoveho bufferu v poradi big-endian a little-endian, nezavisle na poradi bajtu procesoru a na zarovnani. | – | any | `putBe16()`, `putBe32()`, `putBe64()`, `getBe16()`, `getBe32()`, `getBe64()`, `putLe16()`, `putLe32()`, `putLe64()`, `getLe16()`, `getLe32()`, `getLe64()` |
| `include/ithaca/util/i18n.h` | Mechanismus prekladu textu rozhrani: anglicky text je klic, tr() vrati preklad. | – | gui | `setLang()`, `lang()`, `langKey()`, `langFromKey()`, `add()`, `addDefault()`, `addScoped()`, `tr()`, `clearForTests()`, `Scope`, `Scope()` |
| `include/ithaca/util/iso_time.h` | Aktualni cas: mikrosekundy od roku 1970 a text ISO 8601 (metadata souboru, logy). | – | any | `nowMicros()`, `microsToIso()`, `nowIso()` |
| `include/ithaca/util/parallel.h` | Jednoduchy fork-join (parallelFor) a jednotny rozpocet pracovnich vlaken (ITHACA_JOBS). | – | worker | `workerBudget()`, `parallelFor()`, `loaderWorkers()` |
| `include/ithaca/util/rt_priority.h` | Real-time priorita audio vlakna na macOS a Windows. | – | audio | `RtAudioStatus`, `RtAudioParams`, `enableRealtimeAudio()`, `disableRealtimeAudio()` |
| `include/ithaca/util/rt_retire_queue.h` | Bezzamkova fronta odlozeneho uvolnovani ukazatelu (RT-SAFE push, ne-RT collect). | – | any | `RtRetireQueue`, `push()`, `collect()` |
| `include/ithaca/util/safe_filename.h` | Bezpecna sanitizace nazvu souboru pro macOS, Linux i Windows (ochrana proti path traversal, rezervam Windows i Unicode BiDi RLO) bez I/O. | – | any | `SafeFilenameOptions` |
| `include/ithaca/util/sysinfo.h` | Dotazy na pamet pocitace: celkova a prave volna fyzicka RAM. | – | any | `systemTotalRamBytes()`, `systemAvailableRamBytes()` |
| `include/ithaca/util/triple_buffer.h` | Wait-free SPSC trojity buffer (TripleBuffer) pro predavani nejnovejsiho snimku bez zamku. | – | any | `TripleBuffer`, `TripleBuffer()`, `publish()`, `prepareWrite()`, `commitWrite()`, `hasPending()`, `consume()`, `read()`, `current()` |
| `include/ithaca/util/utf8.h` | Prisna kontrola a kraceni UTF-8 (RFC 3629) a deterministicka normalizace UTF-8 do tvaru NFC bez ICU, vhodna i pro hesla (nulovani docasnych bufferu). | core | any | `isValidUtf8()`, `utf8PrefixSize()`, `utf8TruncateBytes()`, `utf8CodepointCount()`, `normalizeUtf8Nfc()`, `utf8NfcEncodedSize()`, `normalizeUtf8NfcInto()` |
| `include/ithaca/util/utf8_path.h` | Jediny prevod mezi cestou v UTF-8 (std::string) a std::filesystem::path. | – | any | `u8path()`, `std::filesystem::path()`, `u8str()`, `std::string()`, `processIsUtf8()`, `requireProcessUtf8()`, `ConsoleUtf8` |
| `src/util/audio_thread.cpp` | Jednorazove nastaveni audio vlakna (denormaly, RT priorita) bez logovani. | – | audio | `setupAudioThreadOnce()` |
| `src/util/config_dir.cpp` | Urceni a priprava spolecne slozky konfigurace a skladani jmen souboru aplikace. | – | any | `envValue()`, `joinPath()`, `u8str()`, `tryDirectory()`, `checkSuffix()`, `checkDirs()`, `defaultConfigDirCandidates()`, `resolveConfigDir()`, `isValidAppId()`, `appDirs()`, `configFile()`, `configSubdir()` |
| `src/util/console_input.cpp` | Cteni standardniho vstupu v UTF-8: Windows konzole pres ReadConsoleW, jinak bajty beze zmeny. | – | any (stdin cte naraz jedno vlakno; g_mutex) | `wipe()`, `PendingInput`, `stdinIsConsole()`, `encodeUtf8()`, `fillFromConsoleLocked()`, `charLength()`, `dropTakenLocked()`, `readLocked()`, `readConsoleLineLocked()`, `inputBuffered()`, `lock()`, `readInput()`, `readInputLine()` |
| `src/util/crash_handler.cpp` | Obsluha padu: signaly / SEH / std::terminate, zapis zpravy o padu bez alokaci. | – | any | `Out`, `ok()`, `write()`, `printf()`, `close()`, `makeReportBaseName()`, `openOut()`, `writeStack()`, `writeMinidump()`, `writeReport()`, `onTerminate()`, `onSehException()`, `onAbortSignal()`, `onPureCall()`, `onInvalidParameter()`, `onSignal()`, `isOwnReport()`, `pruneReports()`, `newestReportSince()`, `install()`, `markCleanExit()`, `writeTestReport()` |
| `src/util/crc32.cpp` | Vypocet CRC-32 metodou slicing-by-8 (8 tabulek, 8 bajtu na krok). | – | any | `tables()`, `readLe32()`, `crc32Update()` |
| `src/util/i18n.cpp` | Preklad textu rozhrani: tabulky registrovane aplikaci, aktivni jazyk, oblasti. | – | gui | `tableMutex()`, `storage()`, `commonMap()`, `scopedMap()`, `keepText()`, `langFromKey()`, `add()`, `key()`, `lock()`, `addDefault()`, `addScoped()`, `tr()`, `clearForTests()` |
| `src/util/iso_time.cpp` | Aktualni cas v mikrosekundach a prevod na text ISO 8601 v UTC. | – | any | `nowMicros()`, `daysToCivil()`, `microsToIso()`, `std::string()` |
| `src/util/parallel.cpp` | Jednotny vypocet rozpoctu pracovnich vlaken z promenne prostredi ITHACA_JOBS a poctu jader. | – | any | `parseWorkerBudgetEnv()`, `workerBudget()` |
| `src/util/rt_priority.cpp` | Nastaveni real-time priority audio vlakna (macOS Mach, Windows MMCSS). | – | audio | `enableRealtimeAudio()`, `disableRealtimeAudio()` |
| `src/util/safe_filename.cpp` | Implementace bezpecne sanitizace nazvu souboru (path traversal, Windows rezervy, Unicode BiDi RLO, UTF-8 hranice). | – | any | `decodeUtf8Char()`, `isBidiControl()`, `isForbiddenAsciiChar()`, `trimDotsAndSpaces()`, `isWindowsReservedName()`, `u()`, `sanitizeCore()`, `truncateToMaxBytes()`, `sanitizeFilename()` |
| `src/util/sysinfo.cpp` | Dotazy na fyzickou pamet pocitace pro macOS a Windows. | – | any | `systemTotalRamBytes()`, `systemAvailableRamBytes()` |
| `src/util/utf8.cpp` | Implementace RFC 3629 UTF-8 validace/kraceni a deterministicke NFC normalizace bez ICU s bezpecnym nulovanim docasnych bufferu. | – | any | `wipeBytes()`, `ScopedCodepointWipe`, `decodeUtf8At()`, `utf8EncodedLengthOf()`, `encodeUtf8One()`, `combiningClass()`, `decomposeRecursive()`, `tryComposePair()`, `computeNfcCodepoints()`, `isValidUtf8()`, `utf8PrefixSize()`, `utf8TruncateBytes()`, `utf8CodepointCount()`, `utf8NfcEncodedSize()`, `guard()`, `normalizeUtf8NfcInto()`, `normalizeUtf8Nfc()`, `out()` |
| `src/util/utf8_nfc_tables.h` | Kanonicke Unicode NFC tabulky (Latin-1, Latin Ext-A/B/Add, Greek, Cyrillic, Hiragana/Katakana, singletons, CCC) bez ICU. | – | any | `CanonicalPair`, `isStrictlySortedDecomp()`, `isStrictlySortedComp()` |
| `src/util/utf8_path.cpp` | Overeni, ze proces pracuje s uzkymi retezci v UTF-8 (Windows: manifest), hlaska pri selhani a konzole v UTF-8. | – | any | `processIsUtf8()`, `requireProcessUtf8()` |
