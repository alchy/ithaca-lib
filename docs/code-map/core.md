# Mapa kódu – ithaca-lib: `core`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_core["core"]
        n_include_ithaca_core_base32_h["<b>base32.h</b><br/>Base32Padding<br/>base32Encode()<br/>base32Decode()<br/>base32DecodeInto()<br/>CrockfordInput<br/>crockfordEncode()<br/>crockfordDecode()<br/>crockfordDecodeInto()<br/>… +3"]:::c50
        n_include_ithaca_core_base45_h["<b>base45.h</b><br/>base45Encode()<br/>base45Decode()<br/>base45DecodeInto()"]:::c50
        n_include_ithaca_core_c_abi_guard_h["<b>c_abi_guard.h</b><br/>wipeMemory()<br/>wipeString()<br/>appendHexLower()<br/>toHexLower()<br/>hexNibble()<br/>parseHexFixed()<br/>checkJsonDepthLimit()<br/>okStatus()<br/>… +1"]:::c50
        n_include_ithaca_core_c_buffer_h["<b>c_buffer.h</b><br/>cResultCode()<br/>resetCBuffer()<br/>fillCBuffer()<br/>okStatus()<br/>releaseCBuffer()"]:::c50
        n_include_ithaca_core_jni_raii_h["<b>jni_raii.h</b><br/>attachCurrentThread()<br/>JniThreadEnv<br/>JniThreadEnv()<br/>ScopedCBuffer<br/>ScopedJniSecretBytes<br/>ScopedJniSecretCString<br/>ScopedJniUtfChars<br/>wipeJavaByteArray()<br/>… +2"]:::c50
        n_include_ithaca_core_result_h["<b>result.h</b><br/>ErrorCode<br/>errorCodeName()<br/>Error<br/>makeError()<br/>withSubcode()<br/>errorText()<br/>value()<br/>take()"]:::c50
        n_include_ithaca_core_version_h["<b>version.h</b><br/>versionString()<br/>versionMajor()<br/>versionMinor()<br/>versionPatch()"]:::c50
        n_src_core_base32_cpp["<b>base32.cpp</b><br/>wipe()<br/>validSymbolCount()<br/>rfc4648Value()<br/>encodeWith()<br/>decodeSymbols()<br/>toVector()<br/>bytes()<br/>base32DecodeRequired()<br/>… +12"]:::c50
        n_src_core_base45_cpp["<b>base45.cpp</b><br/>base45Value()<br/>base45Encode()<br/>base45DecodeInto()<br/>base45Decode()<br/>bytes()"]:::c50
        n_src_core_version_cpp["<b>version.cpp</b><br/>versionString()"]:::c50
    end
    subgraph n_sg_ap_c["ap_c"]
        n_include_ithaca_ap_ap_c_extension_h["ap_c_extension.h"]:::c3
        n_src_ap_c_api_ap_c_primitives_cpp["ap_c_primitives.cpp"]:::c3
        n_src_ap_c_api_c_api_support_h["c_api_support.h"]:::c3
        n_src_ap_c_api_json_values_h["json_values.h"]:::c3
    end
    subgraph n_sg_ap_c_tests["ap_c-tests"]
        n_tests_ap_c_api_header_order_check_c["header_order_check.c"]:::c4
        n_tests_ap_c_api_test_ap_c_cpp["test_ap_c.cpp"]:::c4
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_cbor_h["cbor.h"]:::c5
        n_include_ithaca_ap_codec_text_h["text.h"]:::c5
    end
    subgraph n_sg_ap_connection["ap_connection"]
        n_include_ithaca_ap_connection_compat_h["compat.h"]:::c7
        n_include_ithaca_ap_connection_control_connection_h["control_connection.h"]:::c7
        n_include_ithaca_ap_connection_dns_pin_h["dns_pin.h"]:::c7
        n_include_ithaca_ap_connection_session_connection_h["session_connection.h"]:::c7
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_control_client_h["control_client.h"]:::c9
        n_include_ithaca_ap_control_control_server_h["control_server.h"]:::c9
        n_include_ithaca_ap_control_device_session_h["device_session.h"]:::c9
        n_include_ithaca_ap_control_messages_h["messages.h"]:::c9
    end
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_device_h["device.h"]:::c11
        n_include_ithaca_ap_device_session_h["session.h"]:::c11
        n_src_ap_device_candidates_h["candidates.h"]:::c11
        n_src_ap_device_direct_cpp["direct.cpp"]:::c11
        n_src_ap_device_direct_h["direct.h"]:::c11
        n_src_ap_device_frame_h["frame.h"]:::c11
        n_src_ap_device_punch_cpp["punch.cpp"]:::c11
        n_src_ap_device_route_share_cpp["route_share.cpp"]:::c11
    end
    subgraph n_sg_ap_events["ap_events"]
        n_include_ithaca_ap_events_event_h["event.h"]:::c13
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_device_list_h["device_list.h"]:::c15
        n_include_ithaca_ap_identity_device_list_keeper_h["device_list_keeper.h"]:::c15
    end
    subgraph n_sg_ap_local_web["ap_local_web"]
        n_include_ithaca_ap_local_ui_http_server_h["http_server.h"]:::c18
        n_include_ithaca_ap_local_ui_local_ui_h["local_ui.h"]:::c18
    end
    subgraph n_sg_ap_profile["ap_profile"]
        n_include_ithaca_ap_profile_profile_h["profile.h"]:::c19
        n_src_ap_profile_profile_cpp["profile.cpp"]:::c19
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_auth_frame_h["auth_frame.h"]:::c21
        n_include_ithaca_ap_secure_device_channel_h["device_channel.h"]:::c21
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
        n_include_ithaca_ap_secure_frame_h["frame.h"]:::c21
        n_include_ithaca_ap_secure_noise_h["noise.h"]:::c21
        n_include_ithaca_ap_secure_pairing_h["pairing.h"]:::c21
        n_include_ithaca_ap_secure_random_source_h["random_source.h"]:::c21
        n_include_ithaca_ap_secure_relay_channel_h["relay_channel.h"]:::c21
        n_include_ithaca_ap_secure_seal_h["seal.h"]:::c21
        n_include_ithaca_ap_secure_secret_wrap_h["secret_wrap.h"]:::c21
        n_include_ithaca_ap_secure_signatures_h["signatures.h"]:::c21
        n_src_ap_secure_channel_support_h["channel_support.h"]:::c21
    end
    subgraph n_sg_ap_secure_tests["ap_secure-tests"]
        n_tests_ap_secure_test_primitives_vectors_cpp["test_primitives_vectors.cpp"]:::c22
    end
    subgraph n_sg_ap_testkit["ap_testkit"]
        n_include_ithaca_testkit_session_pair_h["session_pair.h"]:::c23
    end
    subgraph n_sg_ap_transport["ap_transport"]
        n_include_ithaca_ap_transport_http_client_h["http_client.h"]:::c24
        n_include_ithaca_ap_transport_link_h["link.h"]:::c24
        n_include_ithaca_ap_transport_link_runner_h["link_runner.h"]:::c24
        n_include_ithaca_ap_transport_noise_datagram_link_h["noise_datagram_link.h"]:::c24
        n_include_ithaca_ap_transport_relay_address_h["relay_address.h"]:::c24
        n_include_ithaca_ap_transport_udp_link_h["udp_link.h"]:::c24
        n_include_ithaca_ap_transport_websocket_codec_h["websocket_codec.h"]:::c24
        n_src_ap_transport_proxy_auth_cpp["proxy_auth.cpp"]:::c24
        n_src_ap_transport_proxy_auth_h["proxy_auth.h"]:::c24
        n_src_ap_transport_proxy_tunnel_cpp["proxy_tunnel.cpp"]:::c24
        n_src_ap_transport_proxy_tunnel_h["proxy_tunnel.h"]:::c24
        n_src_ap_transport_secure_socket_cpp["secure_socket.cpp"]:::c24
        n_src_ap_transport_udp_link_cpp["udp_link.cpp"]:::c24
    end
    subgraph n_sg_ap_transport_tests["ap_transport-tests"]
        n_tests_ap_transport_test_noise_datagram_link_cpp["test_noise_datagram_link.cpp"]:::c25
        n_tests_ap_transport_test_proxy_tunnel_cpp["test_proxy_tunnel.cpp"]:::c25
        n_tests_ap_transport_test_secure_socket_cpp["test_secure_socket.cpp"]:::c25
        n_tests_ap_transport_test_udp_link_cpp["test_udp_link.cpp"]:::c25
    end
    subgraph n_sg_artifact["artifact"]
        n_include_ithaca_artifact_artifact_h["artifact.h"]:::c26
        n_include_ithaca_artifact_inspect_h["inspect.h"]:::c26
        n_src_artifact_artifact_cpp["artifact.cpp"]:::c26
    end
    subgraph n_sg_artifact_tests["artifact-tests"]
        n_tests_artifact_example_artifact_cpp["example_artifact.cpp"]:::c29
        n_tests_artifact_fixture_set_h["fixture_set.h"]:::c29
    end
    subgraph n_sg_cb11_conllu["cb11_conllu"]
        n_include_ithaca_cb11_conllu_h["conllu.h"]:::c39
    end
    subgraph n_sg_cb11_graph["cb11_graph"]
        n_include_ithaca_cb11_graph_h["graph.h"]:::c41
    end
    subgraph n_sg_cb11_net_kg2["cb11_net_kg2"]
        n_include_ithaca_cb11_net_kg2_h["net_kg2.h"]:::c43
    end
    subgraph n_sg_cb11_net_sv["cb11_net_sv"]
        n_include_ithaca_cb11_net_sv_h["net_sv.h"]:::c44
    end
    subgraph n_sg_cb11_ports["cb11_ports"]
        n_include_ithaca_cb11_ports_index_storage_port_h["index_storage_port.h"]:::c45
        n_include_ithaca_cb11_ports_weight_store_port_h["weight_store_port.h"]:::c45
    end
    subgraph n_sg_cb11_runtime["cb11_runtime"]
        n_include_ithaca_cb11_runtime_h["runtime.h"]:::c46
    end
    subgraph n_sg_cb11_weights["cb11_weights"]
        n_include_ithaca_cb11_weights_h["weights.h"]:::c47
    end
    subgraph n_sg_cmake_tests["cmake-tests"]
        n_tests_cmake_consumer_main_cpp["main.cpp"]:::c49
        n_tests_cmake_test_cmake_gui_app_cpp["test_cmake_gui_app.cpp"]:::c49
        n_tests_cmake_test_cmake_helpers_cpp["test_cmake_helpers.cpp"]:::c49
    end
    subgraph n_sg_core_tests["core-tests"]
        n_tests_core_c_buffer_check_c["c_buffer_check.c"]:::c51
        n_tests_core_example_core_cpp["example_core.cpp"]:::c51
        n_tests_core_test_base32_cpp["test_base32.cpp"]:::c51
        n_tests_core_test_base45_cpp["test_base45.cpp"]:::c51
        n_tests_core_test_c_abi_guard_cpp["test_c_abi_guard.cpp"]:::c51
        n_tests_core_test_c_buffer_cpp["test_c_buffer.cpp"]:::c51
        n_tests_core_test_jni_raii_cpp["test_jni_raii.cpp"]:::c51
        n_tests_core_test_result_cpp["test_result.cpp"]:::c51
        n_tests_core_test_version_cpp["test_version.cpp"]:::c51
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_aead_h["aead.h"]:::c52
        n_include_ithaca_crypto_aead_pages_h["aead_pages.h"]:::c52
        n_include_ithaca_crypto_argon2_h["argon2.h"]:::c52
        n_include_ithaca_crypto_blake2b_h["blake2b.h"]:::c52
        n_include_ithaca_crypto_c_device_keys_h["c_device_keys.h"]:::c52
        n_include_ithaca_crypto_device_keys_h["device_keys.h"]:::c52
        n_include_ithaca_crypto_hash_h["hash.h"]:::c52
        n_include_ithaca_crypto_p256_h["p256.h"]:::c52
        n_include_ithaca_crypto_pbkdf2_h["pbkdf2.h"]:::c52
        n_include_ithaca_crypto_random_h["random.h"]:::c52
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c52
        n_include_ithaca_crypto_tls_h["tls.h"]:::c52
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c52
        n_src_crypto_psa_support_h["psa_support.h"]:::c52
        n_src_crypto_tls_internal_h["tls_internal.h"]:::c52
    end
    subgraph n_sg_crypto_tests["crypto-tests"]
        n_tests_crypto_example_crypto_cpp["example_crypto.cpp"]:::c54
        n_tests_crypto_test_aead_cpp["test_aead.cpp"]:::c54
        n_tests_crypto_test_aead_pages_cpp["test_aead_pages.cpp"]:::c54
        n_tests_crypto_test_argon2_cpp["test_argon2.cpp"]:::c54
        n_tests_crypto_test_blake2b_cpp["test_blake2b.cpp"]:::c54
        n_tests_crypto_test_device_keys_cpp["test_device_keys.cpp"]:::c54
        n_tests_crypto_test_hash_cpp["test_hash.cpp"]:::c54
        n_tests_crypto_test_hmac_cpp["test_hmac.cpp"]:::c54
        n_tests_crypto_test_p256_cpp["test_p256.cpp"]:::c54
        n_tests_crypto_test_pbkdf2_cpp["test_pbkdf2.cpp"]:::c54
        n_tests_crypto_test_secret_bytes_cpp["test_secret_bytes.cpp"]:::c54
        n_tests_crypto_test_sha256_stream_cpp["test_sha256_stream.cpp"]:::c54
        n_tests_crypto_test_system_trust_cpp["test_system_trust.cpp"]:::c54
        n_tests_crypto_test_x25519_cpp["test_x25519.cpp"]:::c54
    end
    subgraph n_sg_crypto_platform["crypto_platform"]
        n_include_ithaca_crypto_platform_device_keys_h["platform_device_keys.h"]:::c55
        n_include_ithaca_crypto_platform_secret_store_h["platform_secret_store.h"]:::c55
        n_src_crypto_platform_os_store_h["os_store.h"]:::c55
        n_src_crypto_platform_os_store_macos_cpp["os_store_macos.cpp"]:::c55
        n_src_crypto_platform_secret_file_posix_h["secret_file_posix.h"]:::c55
        n_src_crypto_platform_secret_service_h["secret_service.h"]:::c55
    end
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["app.h"]:::c58
        n_include_ithaca_gui_embedded_view_h["embedded_view.h"]:::c58
        n_include_ithaca_gui_images_h["images.h"]:::c58
        n_include_ithaca_gui_system_h["system.h"]:::c58
        n_src_gui_d3d11_renderer_cpp["d3d11_renderer.cpp"]:::c58
        n_src_gui_d3d11_renderer_h["d3d11_renderer.h"]:::c58
        n_src_gui_embedded_view_macos_mm["embedded_view_macos.mm"]:::c58
        n_src_gui_embedded_view_stub_cpp["embedded_view_stub.cpp"]:::c58
        n_src_gui_embedded_view_windows_cpp["embedded_view_windows.cpp"]:::c58
        n_src_gui_metal_renderer_h["metal_renderer.h"]:::c58
        n_src_gui_metal_renderer_mm["metal_renderer.mm"]:::c58
        n_src_gui_system_ports_h["system_ports.h"]:::c58
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_test_embedded_view_cpp["test_embedded_view.cpp"]:::c61
    end
    subgraph n_sg_gui_c["gui_c"]
        n_src_gui_c_api_gui_c_cpp["gui_c.cpp"]:::c62
    end
    subgraph n_sg_hooks["hooks"]
        n_include_ithaca_hooks_service_h["service.h"]:::c64
    end
    subgraph n_sg_hooks_tests["hooks-tests"]
        n_tests_hooks_test_service_state_cpp["test_service_state.cpp"]:::c65
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_flat_json_h["flat_json.h"]:::c69
        n_include_ithaca_io_hash_h["hash.h"]:::c69
        n_include_ithaca_io_image_h["image.h"]:::c69
        n_include_ithaca_io_json_file_h["json_file.h"]:::c69
        n_include_ithaca_io_layered_config_h["layered_config.h"]:::c69
        n_include_ithaca_io_ndarray_h["ndarray.h"]:::c69
        n_include_ithaca_io_prefs_h["prefs.h"]:::c69
        n_include_ithaca_io_private_file_h["private_file.h"]:::c69
        n_include_ithaca_io_vfs_h["vfs.h"]:::c69
        n_include_ithaca_io_work_dir_h["work_dir.h"]:::c69
    end
    subgraph n_sg_io_tests["io-tests"]
        n_tests_io_example_io_cpp["example_io.cpp"]:::c70
        n_tests_io_example_settings_cpp["example_settings.cpp"]:::c70
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_app_log_h["app_log.h"]:::c71
        n_include_ithaca_log_log_h["log.h"]:::c71
    end
    subgraph n_sg_log_tests["log-tests"]
        n_tests_log_crash_child_cpp["crash_child.cpp"]:::c72
        n_tests_log_example_log_cpp["example_log.cpp"]:::c72
    end
    subgraph n_sg_net["net"]
        n_include_ithaca_net_punch_h["punch.h"]:::c77
        n_include_ithaca_net_route_h["route.h"]:::c77
        n_include_ithaca_net_socket_h["socket.h"]:::c77
        n_include_ithaca_net_system_proxy_h["system_proxy.h"]:::c77
        n_src_net_punch_cpp["punch.cpp"]:::c77
        n_src_net_route_cpp["route.cpp"]:::c77
        n_src_net_system_proxy_cpp["system_proxy.cpp"]:::c77
    end
    subgraph n_sg_net_tests["net-tests"]
        n_tests_net_test_punch_cpp["test_punch.cpp"]:::c78
        n_tests_net_test_route_cpp["test_route.cpp"]:::c78
        n_tests_net_test_system_proxy_cpp["test_system_proxy.cpp"]:::c78
    end
    subgraph n_sg_process["process"]
        n_include_ithaca_process_process_h["process.h"]:::c83
        n_include_ithaca_process_pty_process_h["pty_process.h"]:::c83
        n_include_ithaca_process_worker_process_h["worker_process.h"]:::c83
        n_src_process_pty_posix_cpp["pty_posix.cpp"]:::c83
        n_src_process_pty_win_cpp["pty_win.cpp"]:::c83
    end
    subgraph n_sg_process_tests["process-tests"]
        n_tests_process_test_executable_path_cpp["test_executable_path.cpp"]:::c84
        n_tests_process_test_process_cpp["test_process.cpp"]:::c84
        n_tests_process_test_process_job_cpp["test_process_job.cpp"]:::c84
        n_tests_process_test_pty_cpp["test_pty.cpp"]:::c84
        n_tests_process_test_worker_cpp["test_worker.cpp"]:::c84
    end
    subgraph n_sg_render["render"]
        n_include_ithaca_render_opengl_h["opengl.h"]:::c87
        n_src_render_gl_scene_h["gl_scene.h"]:::c87
    end
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_renderer_h["renderer.h"]:::c89
    end
    subgraph n_sg_tasks["tasks"]
        n_include_ithaca_tasks_job_manager_h["job_manager.h"]:::c90
        n_include_ithaca_tasks_service_h["service.h"]:::c90
    end
    subgraph n_sg_tasks_tests["tasks-tests"]
        n_tests_tasks_test_job_manager_cpp["test_job_manager.cpp"]:::c91
        n_tests_tasks_test_locks_cpp["test_locks.cpp"]:::c91
        n_tests_tasks_test_service_cpp["test_service.cpp"]:::c91
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_fake_hooks_h["fake_hooks.h"]:::c92
        n_include_ithaca_testkit_step_conformance_h["step_conformance.h"]:::c92
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c97
        n_include_ithaca_util_crash_handler_h["crash_handler.h"]:::c97
        n_include_ithaca_util_utf8_h["utf8.h"]:::c97
    end
    subgraph n_sg_util_tests["util-tests"]
        n_tests_util_example_util_cpp["example_util.cpp"]:::c98
    end
    subgraph n_sg_view["view"]
        n_include_ithaca_view_qr_code_h["qr_code.h"]:::c99
        n_include_ithaca_view_qr_decode_h["qr_decode.h"]:::c99
    end
    subgraph n_sg_view_tests["view-tests"]
        n_tests_view_test_qr_decode_cpp["test_qr_decode.cpp"]:::c100
    end
    subgraph n_sg_view3d["view3d"]
        n_include_ithaca_view3d_viewport_h["viewport.h"]:::c101
    end
    subgraph n_sg_workflow["workflow"]
        n_include_ithaca_workflow_artifact_service_h["artifact_service.h"]:::c105
        n_include_ithaca_workflow_registry_h["registry.h"]:::c105
        n_include_ithaca_workflow_session_h["session.h"]:::c105
        n_include_ithaca_workflow_state_h["state.h"]:::c105
        n_include_ithaca_workflow_step_h["step.h"]:::c105
    end
    subgraph n_sg_workflow_tests["workflow-tests"]
        n_tests_workflow_test_registry_cpp["test_registry.cpp"]:::c106
        n_tests_workflow_workflow_test_steps_h["workflow_test_steps.h"]:::c106
    end
    n_include_ithaca_ap_ap_c_extension_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_codec_cbor_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_codec_text_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_connection_compat_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_connection_control_connection_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_connection_dns_pin_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_connection_session_connection_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_device_session_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_events_event_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_identity_device_list_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_identity_device_list_keeper_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_local_ui_http_server_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_local_ui_local_ui_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_auth_frame_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_fingerprint_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_frame_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_noise_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_pairing_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_random_source_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_secret_wrap_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_signatures_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_transport_http_client_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_transport_link_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_transport_link_runner_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_transport_noise_datagram_link_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_transport_relay_address_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_transport_udp_link_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_transport_websocket_codec_h --> n_include_ithaca_core_result_h
    n_include_ithaca_artifact_artifact_h --> n_include_ithaca_core_result_h
    n_include_ithaca_artifact_inspect_h --> n_include_ithaca_core_result_h
    n_include_ithaca_cb11_conllu_h --> n_include_ithaca_core_result_h
    n_include_ithaca_cb11_graph_h --> n_include_ithaca_core_result_h
    n_include_ithaca_cb11_net_kg2_h --> n_include_ithaca_core_result_h
    n_include_ithaca_cb11_net_sv_h --> n_include_ithaca_core_result_h
    n_include_ithaca_cb11_ports_index_storage_port_h --> n_include_ithaca_core_result_h
    n_include_ithaca_cb11_ports_weight_store_port_h --> n_include_ithaca_core_result_h
    n_include_ithaca_cb11_runtime_h --> n_include_ithaca_core_result_h
    n_include_ithaca_cb11_weights_h --> n_include_ithaca_core_result_h
    n_include_ithaca_core_base32_h --> n_include_ithaca_core_result_h
    n_include_ithaca_core_base45_h --> n_include_ithaca_core_result_h
    n_include_ithaca_core_c_abi_guard_h --> n_include_ithaca_core_c_buffer_h
    n_include_ithaca_core_c_abi_guard_h --> n_include_ithaca_core_result_h
    n_include_ithaca_core_c_buffer_h --> n_include_ithaca_core_result_h
    n_include_ithaca_core_jni_raii_h --> n_include_ithaca_core_c_abi_guard_h
    n_include_ithaca_crypto_aead_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_aead_pages_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_argon2_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_blake2b_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_c_device_keys_h --> n_include_ithaca_core_c_buffer_h
    n_include_ithaca_crypto_c_device_keys_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_device_keys_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_hash_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_p256_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_pbkdf2_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_platform_device_keys_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_platform_secret_store_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_random_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_software_device_keys_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_tls_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_x25519_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_embedded_view_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_system_h --> n_include_ithaca_core_result_h
    n_include_ithaca_hooks_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_flat_json_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_hash_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_image_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_json_file_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_layered_config_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_ndarray_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_prefs_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_private_file_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_vfs_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_work_dir_h --> n_include_ithaca_core_result_h
    n_include_ithaca_log_app_log_h --> n_include_ithaca_core_result_h
    n_include_ithaca_log_log_h --> n_include_ithaca_core_result_h
    n_include_ithaca_net_punch_h --> n_include_ithaca_core_result_h
    n_include_ithaca_net_route_h --> n_include_ithaca_core_result_h
    n_include_ithaca_net_socket_h --> n_include_ithaca_core_result_h
    n_include_ithaca_net_system_proxy_h --> n_include_ithaca_core_result_h
    n_include_ithaca_process_process_h --> n_include_ithaca_core_result_h
    n_include_ithaca_process_pty_process_h --> n_include_ithaca_core_result_h
    n_include_ithaca_process_worker_process_h --> n_include_ithaca_core_result_h
    n_include_ithaca_render_opengl_h --> n_include_ithaca_core_result_h
    n_include_ithaca_render_renderer_h --> n_include_ithaca_core_result_h
    n_include_ithaca_tasks_job_manager_h --> n_include_ithaca_core_result_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_core_result_h
    n_include_ithaca_testkit_session_pair_h --> n_include_ithaca_core_result_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_core_result_h
    n_include_ithaca_util_config_dir_h --> n_include_ithaca_core_result_h
    n_include_ithaca_util_crash_handler_h --> n_include_ithaca_core_result_h
    n_include_ithaca_util_utf8_h --> n_include_ithaca_core_result_h
    n_include_ithaca_view_qr_code_h --> n_include_ithaca_core_result_h
    n_include_ithaca_view_qr_decode_h --> n_include_ithaca_core_result_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_registry_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_state_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_core_result_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_core_base32_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_core_base45_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_core_c_abi_guard_h
    n_src_ap_c_api_c_api_support_h --> n_include_ithaca_core_result_h
    n_src_ap_c_api_json_values_h --> n_include_ithaca_core_result_h
    n_src_ap_device_candidates_h --> n_include_ithaca_core_result_h
    n_src_ap_device_direct_cpp --> n_include_ithaca_core_result_h
    n_src_ap_device_direct_h --> n_include_ithaca_core_result_h
    n_src_ap_device_frame_h --> n_include_ithaca_core_result_h
    n_src_ap_device_punch_cpp --> n_include_ithaca_core_result_h
    n_src_ap_device_route_share_cpp --> n_include_ithaca_core_result_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_core_version_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_core_result_h
    n_src_ap_transport_proxy_auth_cpp --> n_include_ithaca_core_result_h
    n_src_ap_transport_proxy_auth_h --> n_include_ithaca_core_result_h
    n_src_ap_transport_proxy_tunnel_cpp --> n_include_ithaca_core_result_h
    n_src_ap_transport_proxy_tunnel_h --> n_include_ithaca_core_result_h
    n_src_ap_transport_secure_socket_cpp --> n_include_ithaca_core_version_h
    n_src_ap_transport_udp_link_cpp --> n_include_ithaca_core_result_h
    n_src_artifact_artifact_cpp --> n_include_ithaca_core_version_h
    n_src_core_base32_cpp --> n_include_ithaca_core_base32_h
    n_src_core_base45_cpp --> n_include_ithaca_core_base45_h
    n_src_core_version_cpp --> n_include_ithaca_core_version_h
    n_src_crypto_platform_os_store_h --> n_include_ithaca_core_result_h
    n_src_crypto_platform_os_store_macos_cpp --> n_include_ithaca_core_result_h
    n_src_crypto_platform_secret_file_posix_h --> n_include_ithaca_core_result_h
    n_src_crypto_platform_secret_service_h --> n_include_ithaca_core_result_h
    n_src_crypto_psa_support_h --> n_include_ithaca_core_result_h
    n_src_crypto_tls_internal_h --> n_include_ithaca_core_result_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_core_result_h
    n_src_gui_d3d11_renderer_cpp --> n_include_ithaca_core_result_h
    n_src_gui_d3d11_renderer_h --> n_include_ithaca_core_result_h
    n_src_gui_embedded_view_macos_mm --> n_include_ithaca_core_result_h
    n_src_gui_embedded_view_stub_cpp --> n_include_ithaca_core_result_h
    n_src_gui_embedded_view_windows_cpp --> n_include_ithaca_core_result_h
    n_src_gui_metal_renderer_h --> n_include_ithaca_core_result_h
    n_src_gui_metal_renderer_mm --> n_include_ithaca_core_result_h
    n_src_gui_system_ports_h --> n_include_ithaca_core_result_h
    n_src_net_punch_cpp --> n_include_ithaca_core_result_h
    n_src_net_route_cpp --> n_include_ithaca_core_result_h
    n_src_net_system_proxy_cpp --> n_include_ithaca_core_result_h
    n_src_process_pty_posix_cpp --> n_include_ithaca_core_result_h
    n_src_process_pty_win_cpp --> n_include_ithaca_core_result_h
    n_src_render_gl_scene_h --> n_include_ithaca_core_result_h
    n_tests_ap_c_api_header_order_check_c --> n_include_ithaca_core_c_buffer_h
    n_tests_ap_c_api_test_ap_c_cpp --> n_include_ithaca_core_c_abi_guard_h
    n_tests_ap_c_api_test_ap_c_cpp --> n_include_ithaca_core_c_buffer_h
    n_tests_ap_secure_test_primitives_vectors_cpp --> n_include_ithaca_core_base32_h
    n_tests_ap_secure_test_primitives_vectors_cpp --> n_include_ithaca_core_base45_h
    n_tests_ap_transport_test_noise_datagram_link_cpp --> n_include_ithaca_core_result_h
    n_tests_ap_transport_test_proxy_tunnel_cpp --> n_include_ithaca_core_result_h
    n_tests_ap_transport_test_secure_socket_cpp --> n_include_ithaca_core_result_h
    n_tests_ap_transport_test_udp_link_cpp --> n_include_ithaca_core_result_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_core_result_h
    n_tests_artifact_fixture_set_h --> n_include_ithaca_core_result_h
    n_tests_cmake_consumer_main_cpp --> n_include_ithaca_core_version_h
    n_tests_cmake_test_cmake_gui_app_cpp --> n_include_ithaca_core_version_h
    n_tests_cmake_test_cmake_helpers_cpp --> n_include_ithaca_core_version_h
    n_tests_core_c_buffer_check_c --> n_include_ithaca_core_c_buffer_h
    n_tests_core_example_core_cpp --> n_include_ithaca_core_result_h
    n_tests_core_example_core_cpp --> n_include_ithaca_core_version_h
    n_tests_core_test_base32_cpp --> n_include_ithaca_core_base32_h
    n_tests_core_test_base32_cpp --> n_include_ithaca_core_result_h
    n_tests_core_test_base45_cpp --> n_include_ithaca_core_base45_h
    n_tests_core_test_base45_cpp --> n_include_ithaca_core_result_h
    n_tests_core_test_c_abi_guard_cpp --> n_include_ithaca_core_c_abi_guard_h
    n_tests_core_test_c_buffer_cpp --> n_include_ithaca_core_c_buffer_h
    n_tests_core_test_c_buffer_cpp --> n_include_ithaca_core_result_h
    n_tests_core_test_jni_raii_cpp --> n_include_ithaca_core_c_buffer_h
    n_tests_core_test_jni_raii_cpp --> n_include_ithaca_core_jni_raii_h
    n_tests_core_test_result_cpp --> n_include_ithaca_core_result_h
    n_tests_core_test_version_cpp --> n_include_ithaca_core_version_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_aead_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_aead_pages_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_argon2_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_blake2b_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_hash_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_hmac_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_p256_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_pbkdf2_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_sha256_stream_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_system_trust_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_x25519_cpp --> n_include_ithaca_core_result_h
    n_tests_gui_test_embedded_view_cpp --> n_include_ithaca_core_result_h
    n_tests_hooks_test_service_state_cpp --> n_include_ithaca_core_result_h
    n_tests_io_example_io_cpp --> n_include_ithaca_core_result_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_core_result_h
    n_tests_log_crash_child_cpp --> n_include_ithaca_core_result_h
    n_tests_log_example_log_cpp --> n_include_ithaca_core_result_h
    n_tests_net_test_punch_cpp --> n_include_ithaca_core_result_h
    n_tests_net_test_route_cpp --> n_include_ithaca_core_result_h
    n_tests_net_test_system_proxy_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_executable_path_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_process_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_pty_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_worker_cpp --> n_include_ithaca_core_result_h
    n_tests_tasks_test_job_manager_cpp --> n_include_ithaca_core_result_h
    n_tests_tasks_test_locks_cpp --> n_include_ithaca_core_result_h
    n_tests_tasks_test_service_cpp --> n_include_ithaca_core_result_h
    n_tests_util_example_util_cpp --> n_include_ithaca_core_result_h
    n_tests_view_test_qr_decode_cpp --> n_include_ithaca_core_result_h
    n_tests_workflow_test_registry_cpp --> n_include_ithaca_core_result_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_core_result_h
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
| `include/ithaca/core/base32.h` | Base32 podle RFC 4648 (s vyplni '=' nebo bez ni) a Crockford Base32: kodovani bajtu a striktni dekodovani. | – | any | `Base32Padding`, `base32Encode()`, `base32Decode()`, `base32DecodeInto()`, `CrockfordInput`, `crockfordEncode()`, `crockfordDecode()`, `crockfordDecodeInto()`, `crockfordBitBufferSize()`, `crockfordSymbol()`, `crockfordValue()` |
| `include/ithaca/core/base45.h` | Base45 podle RFC 9285 (text pro alfanumericky rezim QR kodu): kodovani bajtu a striktni dekodovani. | – | any | `base45Encode()`, `base45Decode()`, `base45DecodeInto()` |
| `include/ithaca/core/c_abi_guard.h` | Hlavickovi pomocnici pro vlastni C ABI knihovny (nulovani pameti, hex, limit hloubky JSON, bez-vyjimkovy trampolin) bez zavislosti na tretich stranach ani na nlohmann/json. | – | any | `wipeMemory()`, `wipeString()`, `appendHexLower()`, `toHexLower()`, `hexNibble()`, `parseHexFixed()`, `checkJsonDepthLimit()`, `okStatus()`, `guardedCAbiCall()` |
| `include/ithaca/core/c_buffer.h` | Spolecny tvar pameti a kodu chyb pro plocha C rozhrani (ap_buffer, AP_*) bez zavislosti na protokolu ap; v C++ pomocnici pro plneni a uvolneni bufferu a prevod ErrorCode na AP_*. | – | any | `cResultCode()`, `resetCBuffer()`, `fillCBuffer()`, `okStatus()`, `releaseCBuffer()` |
| `include/ithaca/core/jni_raii.h` | Podminene hlavickove RAII obaly pro JNI (Android i desktop JDK): pripojeni vlakna, ScopedCBuffer, citlive byte[] a jstring s nulovanim pameti. | – | any | `attachCurrentThread()`, `JniThreadEnv`, `JniThreadEnv()`, `ScopedCBuffer`, `ScopedJniSecretBytes`, `ScopedJniSecretCString`, `ScopedJniUtfChars`, `wipeJavaByteArray()`, `makeJavaByteArray()`, `utf8ToJavaByteArray()` |
| `include/ithaca/core/result.h` | Jednotne hlaseni chyb hodnotou: ErrorCode, Error (Status) a Result<T>. | – | any | `ErrorCode`, `errorCodeName()`, `Error`, `makeError()`, `withSubcode()`, `errorText()`, `value()`, `take()` |
| `include/ithaca/core/version.h` | Verze knihovny ithaca-lib: cisla verze a funkce vracejici retezec verze. | – | any | `versionString()`, `versionMajor()`, `versionMinor()`, `versionPatch()` |
| `src/core/base32.cpp` | Implementace Base32 (RFC 4648) a Crockford Base32: kodovani a striktni dekodovani. | – | any | `wipe()`, `validSymbolCount()`, `rfc4648Value()`, `encodeWith()`, `decodeSymbols()`, `toVector()`, `bytes()`, `base32DecodeRequired()`, `base32DecodeInto()`, `base32DecodeNone()`, `crockfordDecodeCanonical()`, `crockfordDecodeInto()`, `crockfordDecodeHuman()`, `crockfordDecodeStrictCaseInsensitive()`, `isAsciiWhitespace()`, `base32Encode()`, `base32Decode()`, `crockfordValue()`, `crockfordDecode()`, `okStatus()` |
| `src/core/base45.cpp` | Implementace Base45 (RFC 9285): kodovani a striktni dekodovani. | – | any | `base45Value()`, `base45Encode()`, `base45DecodeInto()`, `base45Decode()`, `bytes()` |
| `src/core/version.cpp` | Implementace funkci vracejicich verzi knihovny. | – | any | `versionString()` |
