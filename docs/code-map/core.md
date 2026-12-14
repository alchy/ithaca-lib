# Mapa kódu – ithaca-lib: `core`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["<b>result.h</b><br/>ErrorCode<br/>errorCodeName()<br/>Error<br/>makeError()<br/>errorText()<br/>value()<br/>take()"]:::c39
        n_include_ithaca_core_version_h["<b>version.h</b><br/>versionString()<br/>versionMajor()<br/>versionMinor()<br/>versionPatch()"]:::c39
        n_src_core_version_cpp["<b>version.cpp</b><br/>versionString()"]:::c39
    end
    subgraph n_sg_apssh_access["apssh_access"]
        n_include_ithaca_apssh_access_remote_access_h["remote_access.h"]:::c3
    end
    subgraph n_sg_apssh_c["apssh_c"]
        n_src_apssh_c_api_c_api_support_h["c_api_support.h"]:::c4
        n_src_apssh_c_api_json_values_h["json_values.h"]:::c4
    end
    subgraph n_sg_apssh_chat["apssh_chat"]
        n_include_ithaca_apssh_chat_chat_frames_h["chat_frames.h"]:::c6
    end
    subgraph n_sg_apssh_codec["apssh_codec"]
        n_include_ithaca_apssh_codec_cbor_h["cbor.h"]:::c8
        n_include_ithaca_apssh_codec_text_h["text.h"]:::c8
    end
    subgraph n_sg_apssh_connection["apssh_connection"]
        n_include_ithaca_apssh_connection_compat_h["compat.h"]:::c10
        n_include_ithaca_apssh_connection_control_connection_h["control_connection.h"]:::c10
        n_include_ithaca_apssh_connection_session_connection_h["session_connection.h"]:::c10
    end
    subgraph n_sg_apssh_control["apssh_control"]
        n_include_ithaca_apssh_control_control_client_h["control_client.h"]:::c12
        n_include_ithaca_apssh_control_control_server_h["control_server.h"]:::c12
        n_include_ithaca_apssh_control_device_session_h["device_session.h"]:::c12
        n_include_ithaca_apssh_control_messages_h["messages.h"]:::c12
    end
    subgraph n_sg_apssh_device["apssh_device"]
        n_include_ithaca_apssh_device_device_h["device.h"]:::c14
        n_src_apssh_device_candidates_h["candidates.h"]:::c14
        n_src_apssh_device_direct_cpp["direct.cpp"]:::c14
        n_src_apssh_device_direct_h["direct.h"]:::c14
        n_src_apssh_device_frame_h["frame.h"]:::c14
        n_src_apssh_device_punch_cpp["punch.cpp"]:::c14
        n_src_apssh_device_route_share_cpp["route_share.cpp"]:::c14
    end
    subgraph n_sg_apssh_events["apssh_events"]
        n_include_ithaca_apssh_events_event_h["event.h"]:::c16
    end
    subgraph n_sg_apssh_identity["apssh_identity"]
        n_include_ithaca_apssh_identity_device_list_h["device_list.h"]:::c18
        n_include_ithaca_apssh_identity_device_list_keeper_h["device_list_keeper.h"]:::c18
    end
    subgraph n_sg_apssh_local_ui["apssh_local_ui"]
        n_include_ithaca_apssh_local_ui_http_server_h["http_server.h"]:::c20
        n_include_ithaca_apssh_local_ui_local_service_h["local_service.h"]:::c20
        n_include_ithaca_apssh_local_ui_local_ui_h["local_ui.h"]:::c20
    end
    subgraph n_sg_apssh_profile["apssh_profile"]
        n_include_ithaca_apssh_profile_profile_h["profile.h"]:::c22
        n_src_apssh_profile_profile_cpp["profile.cpp"]:::c22
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_auth_frame_h["auth_frame.h"]:::c24
        n_include_ithaca_apssh_secure_device_channel_h["device_channel.h"]:::c24
        n_include_ithaca_apssh_secure_fingerprint_h["fingerprint.h"]:::c24
        n_include_ithaca_apssh_secure_frame_h["frame.h"]:::c24
        n_include_ithaca_apssh_secure_noise_h["noise.h"]:::c24
        n_include_ithaca_apssh_secure_random_source_h["random_source.h"]:::c24
        n_include_ithaca_apssh_secure_relay_channel_h["relay_channel.h"]:::c24
        n_include_ithaca_apssh_secure_secret_wrap_h["secret_wrap.h"]:::c24
        n_include_ithaca_apssh_secure_signatures_h["signatures.h"]:::c24
        n_src_apssh_secure_channel_support_h["channel_support.h"]:::c24
    end
    subgraph n_sg_apssh_ssh["apssh_ssh"]
        n_include_ithaca_apssh_ssh_access_control_h["access_control.h"]:::c26
        n_include_ithaca_apssh_ssh_byte_stream_h["byte_stream.h"]:::c26
        n_include_ithaca_apssh_ssh_command_runner_h["command_runner.h"]:::c26
        n_include_ithaca_apssh_ssh_host_key_h["host_key.h"]:::c26
        n_include_ithaca_apssh_ssh_ssh_client_h["ssh_client.h"]:::c26
        n_include_ithaca_apssh_ssh_ssh_server_h["ssh_server.h"]:::c26
        n_src_apssh_ssh_bridge_h["bridge.h"]:::c26
    end
    subgraph n_sg_apssh_transport["apssh_transport"]
        n_include_ithaca_apssh_transport_http_client_h["http_client.h"]:::c28
        n_include_ithaca_apssh_transport_link_h["link.h"]:::c28
        n_include_ithaca_apssh_transport_link_runner_h["link_runner.h"]:::c28
        n_include_ithaca_apssh_transport_relay_address_h["relay_address.h"]:::c28
        n_include_ithaca_apssh_transport_udp_link_h["udp_link.h"]:::c28
        n_include_ithaca_apssh_transport_websocket_codec_h["websocket_codec.h"]:::c28
        n_src_apssh_transport_proxy_auth_cpp["proxy_auth.cpp"]:::c28
        n_src_apssh_transport_proxy_auth_h["proxy_auth.h"]:::c28
        n_src_apssh_transport_proxy_tunnel_cpp["proxy_tunnel.cpp"]:::c28
        n_src_apssh_transport_proxy_tunnel_h["proxy_tunnel.h"]:::c28
        n_src_apssh_transport_secure_socket_cpp["secure_socket.cpp"]:::c28
        n_src_apssh_transport_udp_link_cpp["udp_link.cpp"]:::c28
    end
    subgraph n_sg_apssh_transport_tests["apssh_transport-tests"]
        n_tests_apssh_transport_test_proxy_tunnel_cpp["test_proxy_tunnel.cpp"]:::c29
        n_tests_apssh_transport_test_udp_link_cpp["test_udp_link.cpp"]:::c29
    end
    subgraph n_sg_artifact["artifact"]
        n_include_ithaca_artifact_artifact_h["artifact.h"]:::c30
        n_include_ithaca_artifact_inspect_h["inspect.h"]:::c30
        n_src_artifact_artifact_cpp["artifact.cpp"]:::c30
    end
    subgraph n_sg_artifact_tests["artifact-tests"]
        n_tests_artifact_example_artifact_cpp["example_artifact.cpp"]:::c33
        n_tests_artifact_fixture_set_h["fixture_set.h"]:::c33
    end
    subgraph n_sg_cmake_tests["cmake-tests"]
        n_tests_cmake_consumer_main_cpp["main.cpp"]:::c38
        n_tests_cmake_test_cmake_gui_app_cpp["test_cmake_gui_app.cpp"]:::c38
        n_tests_cmake_test_cmake_helpers_cpp["test_cmake_helpers.cpp"]:::c38
    end
    subgraph n_sg_core_tests["core-tests"]
        n_tests_core_example_core_cpp["example_core.cpp"]:::c40
        n_tests_core_test_result_cpp["test_result.cpp"]:::c40
        n_tests_core_test_version_cpp["test_version.cpp"]:::c40
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_aead_h["aead.h"]:::c41
        n_include_ithaca_crypto_device_keys_h["device_keys.h"]:::c41
        n_include_ithaca_crypto_hash_h["hash.h"]:::c41
        n_include_ithaca_crypto_p256_h["p256.h"]:::c41
        n_include_ithaca_crypto_random_h["random.h"]:::c41
        n_include_ithaca_crypto_software_device_keys_h["software_device_keys.h"]:::c41
        n_include_ithaca_crypto_tls_h["tls.h"]:::c41
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c41
        n_src_crypto_psa_support_h["psa_support.h"]:::c41
        n_src_crypto_tls_internal_h["tls_internal.h"]:::c41
    end
    subgraph n_sg_crypto_tests["crypto-tests"]
        n_tests_crypto_example_crypto_cpp["example_crypto.cpp"]:::c42
        n_tests_crypto_test_aead_cpp["test_aead.cpp"]:::c42
        n_tests_crypto_test_device_keys_cpp["test_device_keys.cpp"]:::c42
        n_tests_crypto_test_hash_cpp["test_hash.cpp"]:::c42
        n_tests_crypto_test_p256_cpp["test_p256.cpp"]:::c42
        n_tests_crypto_test_secret_bytes_cpp["test_secret_bytes.cpp"]:::c42
        n_tests_crypto_test_x25519_cpp["test_x25519.cpp"]:::c42
    end
    subgraph n_sg_examples["examples"]
        n_examples_apssh_main_cpp["main.cpp"]:::c43
    end
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["app.h"]:::c44
        n_include_ithaca_gui_images_h["images.h"]:::c44
    end
    subgraph n_sg_hooks["hooks"]
        n_include_ithaca_hooks_service_h["service.h"]:::c46
    end
    subgraph n_sg_hooks_tests["hooks-tests"]
        n_tests_hooks_test_service_state_cpp["test_service_state.cpp"]:::c47
    end
    subgraph n_sg_io["io"]
        n_include_ithaca_io_flat_json_h["flat_json.h"]:::c48
        n_include_ithaca_io_hash_h["hash.h"]:::c48
        n_include_ithaca_io_image_h["image.h"]:::c48
        n_include_ithaca_io_json_file_h["json_file.h"]:::c48
        n_include_ithaca_io_layered_config_h["layered_config.h"]:::c48
        n_include_ithaca_io_ndarray_h["ndarray.h"]:::c48
        n_include_ithaca_io_prefs_h["prefs.h"]:::c48
        n_include_ithaca_io_private_file_h["private_file.h"]:::c48
        n_include_ithaca_io_vfs_h["vfs.h"]:::c48
        n_include_ithaca_io_work_dir_h["work_dir.h"]:::c48
    end
    subgraph n_sg_io_tests["io-tests"]
        n_tests_io_example_io_cpp["example_io.cpp"]:::c49
        n_tests_io_example_settings_cpp["example_settings.cpp"]:::c49
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_app_log_h["app_log.h"]:::c50
        n_include_ithaca_log_log_h["log.h"]:::c50
    end
    subgraph n_sg_log_tests["log-tests"]
        n_tests_log_crash_child_cpp["crash_child.cpp"]:::c51
        n_tests_log_example_log_cpp["example_log.cpp"]:::c51
    end
    subgraph n_sg_net["net"]
        n_include_ithaca_net_punch_h["punch.h"]:::c56
        n_include_ithaca_net_route_h["route.h"]:::c56
        n_include_ithaca_net_socket_h["socket.h"]:::c56
        n_include_ithaca_net_system_proxy_h["system_proxy.h"]:::c56
        n_src_net_punch_cpp["punch.cpp"]:::c56
        n_src_net_route_cpp["route.cpp"]:::c56
        n_src_net_system_proxy_cpp["system_proxy.cpp"]:::c56
    end
    subgraph n_sg_net_tests["net-tests"]
        n_tests_net_test_punch_cpp["test_punch.cpp"]:::c57
        n_tests_net_test_route_cpp["test_route.cpp"]:::c57
        n_tests_net_test_system_proxy_cpp["test_system_proxy.cpp"]:::c57
    end
    subgraph n_sg_osauth["osauth"]
        n_include_ithaca_osauth_password_verifier_h["password_verifier.h"]:::c61
    end
    subgraph n_sg_process["process"]
        n_include_ithaca_process_process_h["process.h"]:::c63
        n_include_ithaca_process_pty_process_h["pty_process.h"]:::c63
        n_include_ithaca_process_worker_process_h["worker_process.h"]:::c63
        n_src_process_pty_posix_cpp["pty_posix.cpp"]:::c63
        n_src_process_pty_win_cpp["pty_win.cpp"]:::c63
    end
    subgraph n_sg_process_tests["process-tests"]
        n_tests_process_test_process_cpp["test_process.cpp"]:::c64
        n_tests_process_test_process_job_cpp["test_process_job.cpp"]:::c64
        n_tests_process_test_pty_cpp["test_pty.cpp"]:::c64
        n_tests_process_test_worker_cpp["test_worker.cpp"]:::c64
    end
    subgraph n_sg_render["render"]
        n_include_ithaca_render_opengl_h["opengl.h"]:::c65
        n_src_render_gl_scene_h["gl_scene.h"]:::c65
    end
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_renderer_h["renderer.h"]:::c67
    end
    subgraph n_sg_tasks["tasks"]
        n_include_ithaca_tasks_job_manager_h["job_manager.h"]:::c68
        n_include_ithaca_tasks_service_h["service.h"]:::c68
    end
    subgraph n_sg_tasks_tests["tasks-tests"]
        n_tests_tasks_test_job_manager_cpp["test_job_manager.cpp"]:::c69
        n_tests_tasks_test_locks_cpp["test_locks.cpp"]:::c69
        n_tests_tasks_test_service_cpp["test_service.cpp"]:::c69
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_fake_hooks_h["fake_hooks.h"]:::c70
        n_include_ithaca_testkit_step_conformance_h["step_conformance.h"]:::c70
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c75
        n_include_ithaca_util_crash_handler_h["crash_handler.h"]:::c75
    end
    subgraph n_sg_util_tests["util-tests"]
        n_tests_util_example_util_cpp["example_util.cpp"]:::c76
    end
    subgraph n_sg_view3d["view3d"]
        n_include_ithaca_view3d_viewport_h["viewport.h"]:::c79
    end
    subgraph n_sg_workflow["workflow"]
        n_include_ithaca_workflow_artifact_service_h["artifact_service.h"]:::c83
        n_include_ithaca_workflow_registry_h["registry.h"]:::c83
        n_include_ithaca_workflow_session_h["session.h"]:::c83
        n_include_ithaca_workflow_state_h["state.h"]:::c83
        n_include_ithaca_workflow_step_h["step.h"]:::c83
    end
    subgraph n_sg_workflow_tests["workflow-tests"]
        n_tests_workflow_test_registry_cpp["test_registry.cpp"]:::c84
        n_tests_workflow_workflow_test_steps_h["workflow_test_steps.h"]:::c84
    end
    n_examples_apssh_main_cpp --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_access_remote_access_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_chat_chat_frames_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_codec_cbor_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_codec_text_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_connection_compat_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_connection_control_connection_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_connection_session_connection_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_control_control_server_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_control_messages_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_device_device_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_events_event_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_identity_device_list_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_identity_device_list_keeper_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_local_ui_http_server_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_local_ui_local_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_local_ui_local_ui_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_profile_profile_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_secure_auth_frame_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_secure_device_channel_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_secure_fingerprint_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_secure_frame_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_secure_noise_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_secure_random_source_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_secure_relay_channel_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_secure_secret_wrap_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_secure_signatures_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_access_control_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_byte_stream_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_command_runner_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_host_key_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_ssh_client_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_ssh_ssh_server_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_http_client_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_link_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_link_runner_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_relay_address_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_udp_link_h --> n_include_ithaca_core_result_h
    n_include_ithaca_apssh_transport_websocket_codec_h --> n_include_ithaca_core_result_h
    n_include_ithaca_artifact_artifact_h --> n_include_ithaca_core_result_h
    n_include_ithaca_artifact_inspect_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_aead_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_device_keys_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_hash_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_p256_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_random_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_software_device_keys_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_tls_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_x25519_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_core_result_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_core_result_h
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
    n_include_ithaca_osauth_password_verifier_h --> n_include_ithaca_core_result_h
    n_include_ithaca_process_process_h --> n_include_ithaca_core_result_h
    n_include_ithaca_process_pty_process_h --> n_include_ithaca_core_result_h
    n_include_ithaca_process_worker_process_h --> n_include_ithaca_core_result_h
    n_include_ithaca_render_opengl_h --> n_include_ithaca_core_result_h
    n_include_ithaca_render_renderer_h --> n_include_ithaca_core_result_h
    n_include_ithaca_tasks_job_manager_h --> n_include_ithaca_core_result_h
    n_include_ithaca_tasks_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_testkit_fake_hooks_h --> n_include_ithaca_core_result_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_core_result_h
    n_include_ithaca_util_config_dir_h --> n_include_ithaca_core_result_h
    n_include_ithaca_util_crash_handler_h --> n_include_ithaca_core_result_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_registry_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_state_h --> n_include_ithaca_core_result_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_core_result_h
    n_src_apssh_c_api_c_api_support_h --> n_include_ithaca_core_result_h
    n_src_apssh_c_api_json_values_h --> n_include_ithaca_core_result_h
    n_src_apssh_device_candidates_h --> n_include_ithaca_core_result_h
    n_src_apssh_device_direct_cpp --> n_include_ithaca_core_result_h
    n_src_apssh_device_direct_h --> n_include_ithaca_core_result_h
    n_src_apssh_device_frame_h --> n_include_ithaca_core_result_h
    n_src_apssh_device_punch_cpp --> n_include_ithaca_core_result_h
    n_src_apssh_device_route_share_cpp --> n_include_ithaca_core_result_h
    n_src_apssh_profile_profile_cpp --> n_include_ithaca_core_version_h
    n_src_apssh_secure_channel_support_h --> n_include_ithaca_core_result_h
    n_src_apssh_ssh_bridge_h --> n_include_ithaca_core_result_h
    n_src_apssh_transport_proxy_auth_cpp --> n_include_ithaca_core_result_h
    n_src_apssh_transport_proxy_auth_h --> n_include_ithaca_core_result_h
    n_src_apssh_transport_proxy_tunnel_cpp --> n_include_ithaca_core_result_h
    n_src_apssh_transport_proxy_tunnel_h --> n_include_ithaca_core_result_h
    n_src_apssh_transport_secure_socket_cpp --> n_include_ithaca_core_version_h
    n_src_apssh_transport_udp_link_cpp --> n_include_ithaca_core_result_h
    n_src_artifact_artifact_cpp --> n_include_ithaca_core_version_h
    n_src_core_version_cpp --> n_include_ithaca_core_version_h
    n_src_crypto_psa_support_h --> n_include_ithaca_core_result_h
    n_src_crypto_tls_internal_h --> n_include_ithaca_core_result_h
    n_src_net_punch_cpp --> n_include_ithaca_core_result_h
    n_src_net_route_cpp --> n_include_ithaca_core_result_h
    n_src_net_system_proxy_cpp --> n_include_ithaca_core_result_h
    n_src_process_pty_posix_cpp --> n_include_ithaca_core_result_h
    n_src_process_pty_win_cpp --> n_include_ithaca_core_result_h
    n_src_render_gl_scene_h --> n_include_ithaca_core_result_h
    n_tests_apssh_transport_test_proxy_tunnel_cpp --> n_include_ithaca_core_result_h
    n_tests_apssh_transport_test_udp_link_cpp --> n_include_ithaca_core_result_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_core_result_h
    n_tests_artifact_fixture_set_h --> n_include_ithaca_core_result_h
    n_tests_cmake_consumer_main_cpp --> n_include_ithaca_core_version_h
    n_tests_cmake_test_cmake_gui_app_cpp --> n_include_ithaca_core_version_h
    n_tests_cmake_test_cmake_helpers_cpp --> n_include_ithaca_core_version_h
    n_tests_core_example_core_cpp --> n_include_ithaca_core_result_h
    n_tests_core_example_core_cpp --> n_include_ithaca_core_version_h
    n_tests_core_test_result_cpp --> n_include_ithaca_core_result_h
    n_tests_core_test_version_cpp --> n_include_ithaca_core_version_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_aead_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_hash_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_p256_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_core_result_h
    n_tests_crypto_test_x25519_cpp --> n_include_ithaca_core_result_h
    n_tests_hooks_test_service_state_cpp --> n_include_ithaca_core_result_h
    n_tests_io_example_io_cpp --> n_include_ithaca_core_result_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_core_result_h
    n_tests_log_crash_child_cpp --> n_include_ithaca_core_result_h
    n_tests_log_example_log_cpp --> n_include_ithaca_core_result_h
    n_tests_net_test_punch_cpp --> n_include_ithaca_core_result_h
    n_tests_net_test_route_cpp --> n_include_ithaca_core_result_h
    n_tests_net_test_system_proxy_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_process_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_process_job_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_pty_cpp --> n_include_ithaca_core_result_h
    n_tests_process_test_worker_cpp --> n_include_ithaca_core_result_h
    n_tests_tasks_test_job_manager_cpp --> n_include_ithaca_core_result_h
    n_tests_tasks_test_locks_cpp --> n_include_ithaca_core_result_h
    n_tests_tasks_test_service_cpp --> n_include_ithaca_core_result_h
    n_tests_util_example_util_cpp --> n_include_ithaca_core_result_h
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
    classDef outside fill:#f8fafc,stroke:#94a3b8,stroke-dasharray:4 3,color:#475569;
```

| Soubor | Účel | Závisí na | Vlákno | Funkce a typy |
|---|---|---|---|---|
| `include/ithaca/core/result.h` | Jednotne hlaseni chyb hodnotou: ErrorCode, Error (Status) a Result<T>. | – | any | `ErrorCode`, `errorCodeName()`, `Error`, `makeError()`, `errorText()`, `value()`, `take()` |
| `include/ithaca/core/version.h` | Verze knihovny ithaca-lib: cisla verze a funkce vracejici retezec verze. | – | any | `versionString()`, `versionMajor()`, `versionMinor()`, `versionPatch()` |
| `src/core/version.cpp` | Implementace funkci vracejicich verzi knihovny. | – | any | `versionString()` |
