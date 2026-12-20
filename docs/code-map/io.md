# Mapa kódu – ithaca-lib: `io`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_io["io"]
        n_include_ithaca_io_file_handle_h["<b>file_handle.h</b><br/>IFileHandle<br/>readAt()<br/>size()<br/>openFileHandle()<br/>replaceFile()<br/>SequentialReader<br/>read()"]:::c68
        n_include_ithaca_io_file_writer_h["<b>file_writer.h</b><br/>IFileWriter<br/>write()<br/>writeAt()<br/>size()<br/>readBack()<br/>commit()<br/>abandon()<br/>openFileWriter()"]:::c68
        n_include_ithaca_io_flat_json_h["<b>flat_json.h</b><br/>FlatJson<br/>parse()<br/>load()<br/>i()<br/>f()<br/>b()<br/>FlatJsonWriter<br/>str()<br/>… +4"]:::c68
        n_include_ithaca_io_hash_h["<b>hash.h</b><br/>hashHex()<br/>hashBytes()<br/>crcOfHandle()<br/>hashFile()<br/>canonicalNumber()<br/>canonicalJson()<br/>hashJson()"]:::c68
        n_include_ithaca_io_image_h["<b>image.h</b><br/>bytesPerPixel()<br/>Image<br/>valid()<br/>makeImage()<br/>decodeImage()<br/>loadImage()<br/>encodePng()<br/>savePng()"]:::c68
        n_include_ithaca_io_json_file_h["<b>json_file.h</b><br/>parseJson()<br/>dumpJson()<br/>readJson()<br/>writeJson()<br/>binaryJsonCodecName()<br/>binaryJsonExtension()<br/>binaryJsonCodecFromPath()<br/>encodeBinaryJson()<br/>… +2"]:::c68
        n_include_ithaca_io_layered_config_h["<b>layered_config.h</b><br/>configLayerName()<br/>configEnvName()<br/>LayeredConfig<br/>setDefault()<br/>loadDefaults()<br/>loadUser()<br/>setUser()<br/>setOverride()<br/>… +9"]:::c68
        n_include_ithaca_io_mem_vfs_h["<b>mem_vfs.h</b><br/>MemVfs<br/>addDir()<br/>addFile()<br/>file()<br/>text()<br/>setCommitHook()<br/>commitLog()<br/>stat()<br/>… +16"]:::c68
        n_include_ithaca_io_native_vfs_h["<b>native_vfs.h</b><br/>nativeVfs()"]:::c68
        n_include_ithaca_io_ndarray_h["<b>ndarray.h</b><br/>dtypeSize()<br/>dtypeName()<br/>dtypeFromName()<br/>dtypeOf()<br/>NdArray<br/>elementCount()<br/>consistent()<br/>makeArray()<br/>… +5"]:::c68
        n_include_ithaca_io_prefs_h["<b>prefs.h</b><br/>AppPrefs<br/>writePrefs()<br/>RecentList<br/>push()<br/>read()<br/>write()<br/>prefsFile()<br/>loadPrefsFile()<br/>… +1"]:::c68
        n_include_ithaca_io_private_file_h["<b>private_file.h</b><br/>writePrivateFile()<br/>isPrivateFile()<br/>readPrivateFile()<br/>readPrivateFileInto()<br/>shredFile()<br/>FileLock<br/>acquire()<br/>ensurePrivateDirectory()<br/>… +1"]:::c68
        n_include_ithaca_io_private_file_h["<b>private_file.h</b><br/>writePrivateFile()<br/>isPrivateFile()<br/>readPrivateFile()<br/>readPrivateFileInto()<br/>shredFile()<br/>FileLock<br/>acquire()<br/>ensurePrivateDirectory()<br/>… +1"]:::c68
        n_include_ithaca_io_private_file_h["<b>private_file.h</b><br/>writePrivateFile()<br/>isPrivateFile()<br/>readPrivateFile()<br/>readPrivateFileInto()<br/>shredFile()<br/>FileLock<br/>acquire()<br/>ensurePrivateDirectory()<br/>… +1"]:::c68
        n_include_ithaca_io_vfs_h["<b>vfs.h</b><br/>Stat<br/>DirEntry<br/>Vfs<br/>stat()<br/>list()<br/>openRead()<br/>openWrite()<br/>makeDirs()<br/>… +13"]:::c68
        n_include_ithaca_io_work_dir_h["<b>work_dir.h</b><br/>isValidWorkName()<br/>isWorkDir()<br/>clearWorkDir()"]:::c68
        n_src_io_file_handle_cpp["<b>file_handle.cpp</b><br/>lastErrorText()<br/>text()<br/>Win32FileHandle<br/>readAt()<br/>PosixFileHandle<br/>setError()<br/>openFileHandle()<br/>replaceFile()"]:::c68
        n_src_io_file_writer_cpp["<b>file_writer.cpp</b><br/>NativeWriter<br/>open()<br/>write()<br/>writeAt()<br/>readBack()<br/>commit()<br/>abandon()<br/>closeOutput()<br/>… +1"]:::c68
        n_src_io_flat_json_cpp["<b>flat_json.cpp</b><br/>appendUtf8()<br/>readHex4()<br/>decodeEscape()<br/>FlatJson::parse()<br/>FlatJson::load()<br/>parse()<br/>FlatJson::str()<br/>FlatJson::i()<br/>… +7"]:::c68
        n_src_io_hash_cpp["<b>hash.cpp</b><br/>scientificDigits()<br/>parseScientific()<br/>quoted()<br/>Json()<br/>appendNewline()<br/>appendCanonical()<br/>hashHex()<br/>crcOfHandle()<br/>… +4"]:::c68
        n_src_io_image_stb_cpp["<b>image_stb.cpp</b><br/>appendToVector()<br/>makeImage()<br/>decodeImage()<br/>loadImage()<br/>encodePng()<br/>savePng()<br/>writeAll()"]:::c68
        n_src_io_json_file_cpp["<b>json_file.cpp</b><br/>WriterOutput<br/>write_character()<br/>write_characters()<br/>flush()<br/>VectorOutput<br/>okStatus()<br/>parseJson()<br/>dumpJson()<br/>… +10"]:::c68
        n_src_io_layered_config_cpp["<b>layered_config.cpp</b><br/>parseInt()<br/>writeValue()<br/>dashed()<br/>configLayerName()<br/>configEnvName()<br/>LayeredConfig::loadDefaults()<br/>okStatus()<br/>LayeredConfig::loadUser()<br/>… +11"]:::c68
        n_src_io_msgpack_reader_cpp["<b>msgpack_reader.cpp</b><br/>Input<br/>read()<br/>readUnsigned()<br/>readValue()<br/>readString()<br/>okStatus()<br/>readBinary()<br/>readExtension()<br/>… +4"]:::c68
        n_src_io_native_vfs_cpp["<b>native_vfs.cpp</b><br/>modificationTime()<br/>NativeVfs<br/>stat()<br/>list()<br/>openRead()<br/>openWrite()<br/>makeDirs()<br/>remove()<br/>… +7"]:::c68
        n_src_io_ndarray_cpp["<b>ndarray.cpp</b><br/>DTypeInfo<br/>elementCountChecked()<br/>readArrayHeader()<br/>okStatus()<br/>checkDataSize()<br/>dtypeSize()<br/>dtypeName()<br/>dtypeFromName()<br/>… +5"]:::c68
        n_src_io_prefs_cpp["<b>prefs.cpp</b><br/>readPrefs()<br/>writePrefs()<br/>RecentList::push()<br/>RecentList::read()<br/>RecentList::write()<br/>loadPrefsFile()<br/>savePrefsFile()"]:::c68
        n_src_io_private_file_cpp["<b>private_file.cpp</b><br/>removeQuietly()<br/>currentUserSid()<br/>writePrivateFile()<br/>acl_storage()<br/>okStatus()<br/>isPrivateFile()<br/>WindowsFile<br/>handleIsPrivate()<br/>… +25"]:::c68
        n_src_io_private_file_cpp["<b>private_file.cpp</b><br/>removeQuietly()<br/>currentUserSid()<br/>writePrivateFile()<br/>acl_storage()<br/>okStatus()<br/>isPrivateFile()<br/>WindowsFile<br/>handleIsPrivate()<br/>… +25"]:::c68
        n_src_io_private_file_cpp["<b>private_file.cpp</b><br/>removeQuietly()<br/>currentUserSid()<br/>writePrivateFile()<br/>acl_storage()<br/>okStatus()<br/>isPrivateFile()<br/>WindowsFile<br/>handleIsPrivate()<br/>… +25"]:::c68
        n_src_io_vfs_cpp["<b>vfs.cpp</b><br/>stem()<br/>lowerExt()<br/>readAll()<br/>bytes()<br/>readText()<br/>std::string()<br/>writeAll()<br/>okStatus()<br/>… +1"]:::c68
        n_src_io_work_dir_cpp["<b>work_dir.cpp</b><br/>clearFolder()<br/>isValidWorkName()<br/>workDirPath()<br/>prepareWorkDir()<br/>isWorkDir()<br/>clearWorkDir()"]:::c68
    end
    subgraph n_sg_ap_tests["ap-tests"]
        n_tests_ap_support_ap_test_util_h["ap_test_util.h"]:::c2
    end
    subgraph n_sg_ap_c["ap_c"]
        n_src_ap_c_api_ap_c_platform_cpp["ap_c_platform.cpp"]:::c3
        n_src_ap_c_api_ap_c_primitives_cpp["ap_c_primitives.cpp"]:::c3
    end
    subgraph n_sg_ap_local_web["ap_local_web"]
        n_src_ap_local_ui_local_ui_cpp["local_ui.cpp"]:::c18
    end
    subgraph n_sg_ap_profile["ap_profile"]
        n_src_ap_profile_profile_cpp["profile.cpp"]:::c19
    end
    subgraph n_sg_ap_profile_tests["ap_profile-tests"]
        n_tests_ap_profile_test_profile_cpp["test_profile.cpp"]:::c20
    end
    subgraph n_sg_artifact["artifact"]
        n_include_ithaca_artifact_artifact_h["artifact.h"]:::c26
        n_include_ithaca_artifact_inspect_h["inspect.h"]:::c26
        n_src_artifact_artifact_cpp["artifact.cpp"]:::c26
        n_src_artifact_inspect_cpp["inspect.cpp"]:::c26
    end
    subgraph n_sg_artifact_tests["artifact-tests"]
        n_tests_artifact_bench_codecs_cpp["bench_codecs.cpp"]:::c29
        n_tests_artifact_cross_peer_cpp["cross_peer.cpp"]:::c29
        n_tests_artifact_example_artifact_cpp["example_artifact.cpp"]:::c29
        n_tests_artifact_fixture_set_h["fixture_set.h"]:::c29
        n_tests_artifact_make_fixtures_cpp["make_fixtures.cpp"]:::c29
        n_tests_artifact_test_concurrency_cpp["test_concurrency.cpp"]:::c29
        n_tests_artifact_test_fixtures_cpp["test_fixtures.cpp"]:::c29
        n_tests_artifact_test_header_cpp["test_header.cpp"]:::c29
        n_tests_artifact_test_inspect_cpp["test_inspect.cpp"]:::c29
        n_tests_artifact_test_large_cpp["test_large.cpp"]:::c29
        n_tests_artifact_test_throttled_writer_cpp["test_throttled_writer.cpp"]:::c29
        n_tests_artifact_test_watcher_cpp["test_watcher.cpp"]:::c29
        n_tests_artifact_test_write_cpp["test_write.cpp"]:::c29
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto_platform["crypto_platform"]
        n_src_crypto_platform_device_keys_cpp["device_keys.cpp"]:::c54
        n_src_crypto_platform_os_store_windows_cpp["os_store_windows.cpp"]:::c54
        n_src_crypto_platform_secret_store_cpp["secret_store.cpp"]:::c54
    end
    subgraph n_sg_crypto_platform_tests["crypto_platform-tests"]
        n_tests_crypto_platform_example_crypto_platform_cpp["example_crypto_platform.cpp"]:::c55
        n_tests_crypto_platform_test_device_keys_cpp["test_device_keys.cpp"]:::c55
    end
    subgraph n_sg_examples["examples"]
        n_examples_hello_3d_main_cpp["main.cpp"]:::c56
        n_examples_hello_gui_main_cpp["main.cpp"]:::c56
        n_examples_hello_steps_main_cpp["main.cpp"]:::c56
        n_examples_ithaca_artifact_main_cpp["main.cpp"]:::c56
    end
    subgraph n_sg_gui["gui"]
        n_include_ithaca_gui_app_h["app.h"]:::c57
        n_include_ithaca_gui_images_h["images.h"]:::c57
        n_src_gui_app_host_cpp["app_host.cpp"]:::c57
        n_src_gui_images_cpp["images.cpp"]:::c57
        n_src_gui_imgui_canvas_cpp["imgui_canvas.cpp"]:::c57
    end
    subgraph n_sg_gui_tests["gui-tests"]
        n_tests_gui_example_gui_cpp["example_gui.cpp"]:::c60
        n_tests_gui_gui_test_app_h["gui_test_app.h"]:::c60
        n_tests_gui_test_images_cpp["test_images.cpp"]:::c60
        n_tests_gui_test_window_cpp["test_window.cpp"]:::c60
    end
    subgraph n_sg_gui_c["gui_c"]
        n_src_gui_c_api_gui_c_cpp["gui_c.cpp"]:::c61
    end
    subgraph n_sg_io_tests["io-tests"]
        n_tests_io_example_io_cpp["example_io.cpp"]:::c69
        n_tests_io_example_settings_cpp["example_settings.cpp"]:::c69
        n_tests_io_test_file_handle_cpp["test_file_handle.cpp"]:::c69
        n_tests_io_test_flat_json_cpp["test_flat_json.cpp"]:::c69
        n_tests_io_test_hash_cpp["test_hash.cpp"]:::c69
        n_tests_io_test_image_cpp["test_image.cpp"]:::c69
        n_tests_io_test_json_cpp["test_json.cpp"]:::c69
        n_tests_io_test_layered_config_cpp["test_layered_config.cpp"]:::c69
        n_tests_io_test_msgpack_reader_cpp["test_msgpack_reader.cpp"]:::c69
        n_tests_io_test_prefs_cpp["test_prefs.cpp"]:::c69
        n_tests_io_test_private_directory_cpp["test_private_directory.cpp"]:::c69
        n_tests_io_test_private_file_cpp["test_private_file.cpp"]:::c69
        n_tests_io_test_private_file_read_shred_cpp["test_private_file_read_shred.cpp"]:::c69
        n_tests_io_test_vfs_cpp["test_vfs.cpp"]:::c69
        n_tests_io_test_work_dir_cpp["test_work_dir.cpp"]:::c69
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c70
    end
    subgraph n_sg_render_tests["render-tests"]
        n_tests_render_example_render_cpp["example_render.cpp"]:::c85
        n_tests_render_test_gl_renderer_cpp["test_gl_renderer.cpp"]:::c85
    end
    subgraph n_sg_render_api["render_api"]
        n_include_ithaca_render_renderer_h["renderer.h"]:::c86
    end
    subgraph n_sg_testkit["testkit"]
        n_include_ithaca_testkit_step_conformance_h["step_conformance.h"]:::c89
    end
    subgraph n_sg_testkit_tests["testkit-tests"]
        n_tests_testkit_test_fake_renderer_cpp["test_fake_renderer.cpp"]:::c90
    end
    subgraph n_sg_util["util"]
        n_include_ithaca_util_config_dir_h["config_dir.h"]:::c94
        n_include_ithaca_util_crc32_h["crc32.h"]:::c94
        n_include_ithaca_util_utf8_path_h["utf8_path.h"]:::c94
    end
    subgraph n_sg_view3d["view3d"]
        n_include_ithaca_view3d_viewport_h["viewport.h"]:::c98
    end
    subgraph n_sg_view3d_tests["view3d-tests"]
        n_tests_view3d_test_render_cpp["test_render.cpp"]:::c99
    end
    subgraph n_sg_workflow["workflow"]
        n_include_ithaca_workflow_artifact_service_h["artifact_service.h"]:::c102
        n_include_ithaca_workflow_cli_h["cli.h"]:::c102
        n_include_ithaca_workflow_session_h["session.h"]:::c102
        n_include_ithaca_workflow_state_h["state.h"]:::c102
        n_include_ithaca_workflow_step_h["step.h"]:::c102
        n_src_workflow_cli_cpp["cli.cpp"]:::c102
    end
    subgraph n_sg_workflow_tests["workflow-tests"]
        n_tests_workflow_example_workflow_cpp["example_workflow.cpp"]:::c103
        n_tests_workflow_test_artifact_service_cpp["test_artifact_service.cpp"]:::c103
        n_tests_workflow_test_cli_cpp["test_cli.cpp"]:::c103
        n_tests_workflow_test_conformance_cpp["test_conformance.cpp"]:::c103
        n_tests_workflow_test_session_cpp["test_session.cpp"]:::c103
        n_tests_workflow_test_state_cpp["test_state.cpp"]:::c103
        n_tests_workflow_workflow_test_steps_h["workflow_test_steps.h"]:::c103
    end
    n_examples_hello_3d_main_cpp --> n_include_ithaca_io_image_h
    n_examples_hello_gui_main_cpp --> n_include_ithaca_io_image_h
    n_examples_hello_steps_main_cpp --> n_include_ithaca_io_native_vfs_h
    n_examples_ithaca_artifact_main_cpp --> n_include_ithaca_io_native_vfs_h
    n_include_ithaca_artifact_artifact_h --> n_include_ithaca_io_json_file_h
    n_include_ithaca_artifact_artifact_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_artifact_inspect_h --> n_include_ithaca_io_json_file_h
    n_include_ithaca_artifact_inspect_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_gui_app_h --> n_include_ithaca_io_image_h
    n_include_ithaca_gui_images_h --> n_include_ithaca_io_image_h
    n_include_ithaca_io_file_writer_h --> n_include_ithaca_io_file_handle_h
    n_include_ithaca_io_flat_json_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_flat_json_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_io_hash_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_hash_h --> n_include_ithaca_io_file_handle_h
    n_include_ithaca_io_hash_h --> n_include_ithaca_io_json_file_h
    n_include_ithaca_io_hash_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_io_image_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_image_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_io_json_file_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_json_file_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_io_layered_config_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_layered_config_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_io_mem_vfs_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_io_native_vfs_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_io_ndarray_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_ndarray_h --> n_include_ithaca_io_json_file_h
    n_include_ithaca_io_prefs_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_prefs_h --> n_include_ithaca_io_flat_json_h
    n_include_ithaca_io_prefs_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_io_prefs_h --> n_include_ithaca_util_config_dir_h
    n_include_ithaca_io_private_file_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_vfs_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_vfs_h --> n_include_ithaca_io_file_handle_h
    n_include_ithaca_io_vfs_h --> n_include_ithaca_io_file_writer_h
    n_include_ithaca_io_work_dir_h --> n_include_ithaca_core_result_h
    n_include_ithaca_io_work_dir_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_render_renderer_h --> n_include_ithaca_io_image_h
    n_include_ithaca_testkit_step_conformance_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_view3d_viewport_h --> n_include_ithaca_io_image_h
    n_include_ithaca_workflow_artifact_service_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_workflow_cli_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_workflow_session_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_workflow_state_h --> n_include_ithaca_io_vfs_h
    n_include_ithaca_workflow_step_h --> n_include_ithaca_io_vfs_h
    n_src_ap_c_api_ap_c_platform_cpp --> n_include_ithaca_io_private_file_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_io_private_file_h
    n_src_ap_local_ui_local_ui_cpp --> n_include_ithaca_io_private_file_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_io_json_file_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_io_layered_config_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_io_private_file_h
    n_src_artifact_artifact_cpp --> n_include_ithaca_io_hash_h
    n_src_artifact_inspect_cpp --> n_include_ithaca_io_hash_h
    n_src_artifact_inspect_cpp --> n_include_ithaca_io_ndarray_h
    n_src_crypto_platform_device_keys_cpp --> n_include_ithaca_io_private_file_h
    n_src_crypto_platform_os_store_windows_cpp --> n_include_ithaca_io_private_file_h
    n_src_crypto_platform_secret_store_cpp --> n_include_ithaca_io_private_file_h
    n_src_gui_app_host_cpp --> n_include_ithaca_io_flat_json_h
    n_src_gui_app_host_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_io_image_h
    n_src_gui_c_api_gui_c_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_gui_images_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_gui_imgui_canvas_cpp --> n_include_ithaca_io_image_h
    n_src_io_file_handle_cpp --> n_include_ithaca_io_file_handle_h
    n_src_io_file_handle_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_io_file_writer_cpp --> n_include_ithaca_io_file_writer_h
    n_src_io_file_writer_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_io_flat_json_cpp --> n_include_ithaca_io_flat_json_h
    n_src_io_hash_cpp --> n_include_ithaca_io_hash_h
    n_src_io_hash_cpp --> n_include_ithaca_util_crc32_h
    n_src_io_image_stb_cpp --> n_include_ithaca_io_image_h
    n_src_io_json_file_cpp --> n_include_ithaca_io_json_file_h
    n_src_io_layered_config_cpp --> n_include_ithaca_io_flat_json_h
    n_src_io_layered_config_cpp --> n_include_ithaca_io_json_file_h
    n_src_io_layered_config_cpp --> n_include_ithaca_io_layered_config_h
    n_src_io_msgpack_reader_cpp --> n_include_ithaca_io_json_file_h
    n_src_io_native_vfs_cpp --> n_include_ithaca_io_native_vfs_h
    n_src_io_native_vfs_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_io_ndarray_cpp --> n_include_ithaca_io_ndarray_h
    n_src_io_prefs_cpp --> n_include_ithaca_io_prefs_h
    n_src_io_private_file_cpp --> n_include_ithaca_io_file_handle_h
    n_src_io_private_file_cpp --> n_include_ithaca_io_private_file_h
    n_src_io_private_file_cpp --> n_include_ithaca_log_log_h
    n_src_io_private_file_cpp --> n_include_ithaca_util_utf8_path_h
    n_src_io_vfs_cpp --> n_include_ithaca_io_vfs_h
    n_src_io_work_dir_cpp --> n_include_ithaca_io_work_dir_h
    n_src_workflow_cli_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_ap_profile_test_profile_cpp --> n_include_ithaca_io_json_file_h
    n_tests_ap_profile_test_profile_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_ap_profile_test_profile_cpp --> n_include_ithaca_io_private_file_h
    n_tests_ap_profile_test_profile_cpp --> n_include_ithaca_io_vfs_h
    n_tests_ap_support_ap_test_util_h --> n_include_ithaca_io_json_file_h
    n_tests_ap_support_ap_test_util_h --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_bench_codecs_cpp --> n_include_ithaca_io_json_file_h
    n_tests_artifact_bench_codecs_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_bench_codecs_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_cross_peer_cpp --> n_include_ithaca_io_hash_h
    n_tests_artifact_cross_peer_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_cross_peer_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_example_artifact_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_fixture_set_h --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_fixture_set_h --> n_include_ithaca_io_vfs_h
    n_tests_artifact_make_fixtures_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_test_concurrency_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_test_concurrency_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_test_fixtures_cpp --> n_include_ithaca_io_hash_h
    n_tests_artifact_test_fixtures_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_test_fixtures_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_test_header_cpp --> n_include_ithaca_io_hash_h
    n_tests_artifact_test_header_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_test_inspect_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_test_inspect_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_test_large_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_test_large_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_artifact_test_throttled_writer_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_test_watcher_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_test_watcher_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_artifact_test_write_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_artifact_test_write_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_crypto_platform_example_crypto_platform_cpp --> n_include_ithaca_io_private_file_h
    n_tests_crypto_platform_test_device_keys_cpp --> n_include_ithaca_io_private_file_h
    n_tests_gui_example_gui_cpp --> n_include_ithaca_io_image_h
    n_tests_gui_gui_test_app_h --> n_include_ithaca_io_image_h
    n_tests_gui_test_images_cpp --> n_include_ithaca_io_image_h
    n_tests_gui_test_window_cpp --> n_include_ithaca_io_image_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_image_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_json_file_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_io_example_io_cpp --> n_include_ithaca_io_vfs_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_flat_json_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_layered_config_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_prefs_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_vfs_h
    n_tests_io_example_settings_cpp --> n_include_ithaca_io_work_dir_h
    n_tests_io_test_file_handle_cpp --> n_include_ithaca_io_file_handle_h
    n_tests_io_test_flat_json_cpp --> n_include_ithaca_io_flat_json_h
    n_tests_io_test_flat_json_cpp --> n_include_ithaca_io_json_file_h
    n_tests_io_test_flat_json_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_hash_cpp --> n_include_ithaca_io_hash_h
    n_tests_io_test_hash_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_image_cpp --> n_include_ithaca_io_image_h
    n_tests_io_test_image_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_image_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_json_cpp --> n_include_ithaca_io_json_file_h
    n_tests_io_test_json_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_json_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_io_test_layered_config_cpp --> n_include_ithaca_io_flat_json_h
    n_tests_io_test_layered_config_cpp --> n_include_ithaca_io_layered_config_h
    n_tests_io_test_layered_config_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_msgpack_reader_cpp --> n_include_ithaca_io_json_file_h
    n_tests_io_test_msgpack_reader_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_msgpack_reader_cpp --> n_include_ithaca_io_ndarray_h
    n_tests_io_test_prefs_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_prefs_cpp --> n_include_ithaca_io_prefs_h
    n_tests_io_test_private_directory_cpp --> n_include_ithaca_io_private_file_h
    n_tests_io_test_private_file_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_private_file_cpp --> n_include_ithaca_io_private_file_h
    n_tests_io_test_private_file_cpp --> n_include_ithaca_io_vfs_h
    n_tests_io_test_private_file_read_shred_cpp --> n_include_ithaca_io_private_file_h
    n_tests_io_test_vfs_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_vfs_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_vfs_cpp --> n_include_ithaca_io_vfs_h
    n_tests_io_test_work_dir_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_io_test_work_dir_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_io_test_work_dir_cpp --> n_include_ithaca_io_work_dir_h
    n_tests_render_example_render_cpp --> n_include_ithaca_io_image_h
    n_tests_render_test_gl_renderer_cpp --> n_include_ithaca_io_image_h
    n_tests_testkit_test_fake_renderer_cpp --> n_include_ithaca_io_image_h
    n_tests_view3d_test_render_cpp --> n_include_ithaca_io_image_h
    n_tests_workflow_example_workflow_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_test_artifact_service_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_test_cli_cpp --> n_include_ithaca_io_native_vfs_h
    n_tests_workflow_test_conformance_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_test_session_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_test_state_cpp --> n_include_ithaca_io_mem_vfs_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_io_json_file_h
    n_tests_workflow_workflow_test_steps_h --> n_include_ithaca_io_vfs_h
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
| `include/ithaca/io/file_handle.h` | Pozicovane cteni souboru sdilene vlakny (IFileHandle), postupne cteni a atomicka zamena souboru. | – | worker | `IFileHandle`, `readAt()`, `size()`, `openFileHandle()`, `replaceFile()`, `SequentialReader`, `read()` |
| `include/ithaca/io/file_writer.h` | Zapis souboru s atomickou zamenou: pise se do docasneho souboru, commit ho prejmenuje na cil. | – | worker | `IFileWriter`, `write()`, `writeAt()`, `size()`, `readBack()`, `commit()`, `abandon()`, `openFileWriter()` |
| `include/ithaca/io/flat_json.h` | Plochy JSON (objekt klic -> skalar) s tolerantnim ctenim pro soubory nastaveni aplikaci. | core | worker | `FlatJson`, `parse()`, `load()`, `i()`, `f()`, `b()`, `FlatJsonWriter`, `str()`, `num()`, `text()`, `save()`, `jsonQuote()` |
| `include/ithaca/io/hash.h` | Otisk obsahu (CRC-32 jako 8 hexadecimalnich znaku) a kanonicky text JSON, ze ktereho se otisk pocita. | core | worker | `hashHex()`, `hashBytes()`, `crcOfHandle()`, `hashFile()`, `canonicalNumber()`, `canonicalJson()`, `hashJson()` |
| `include/ithaca/io/image.h` | Obrazek v pameti (Image) a jeho nacteni z PNG / JPG a ulozeni do PNG (8 bitu na kanal). | core | worker | `bytesPerPixel()`, `Image`, `valid()`, `makeImage()`, `decodeImage()`, `loadImage()`, `encodePng()`, `savePng()` |
| `include/ithaca/io/json_file.h` | Cteni a zapis JSON: citelny text a binarne kodovany JSON (MessagePack, CBOR, BJData). | core | worker | `parseJson()`, `dumpJson()`, `readJson()`, `writeJson()`, `binaryJsonCodecName()`, `binaryJsonExtension()`, `binaryJsonCodecFromPath()`, `encodeBinaryJson()`, `decodeBinaryJson()`, `readMsgpack()` |
| `include/ithaca/io/layered_config.h` | Vrstvena konfigurace: vychozi hodnoty -> uzivatelsky soubor -> prepsani z prostredi a prikazove radky. | core | worker | `configLayerName()`, `configEnvName()`, `LayeredConfig`, `setDefault()`, `loadDefaults()`, `loadUser()`, `setUser()`, `setOverride()`, `applyEnvironment()`, `applyArguments()`, `load()`, `layerOf()`, `getInt()`, `getNumber()`, `getBool()`, `keys()`, `find()` |
| `include/ithaca/io/mem_vfs.h` | Souborovy system v pameti (adapter Vfs) pro testy: loadery a artefakty bez disku. | – | any | `MemVfs`, `addDir()`, `addFile()`, `file()`, `text()`, `setCommitHook()`, `commitLog()`, `stat()`, `list()`, `openRead()`, `openWrite()`, `makeDirs()`, `remove()`, `parent()`, `filename()`, `join()`, `normalize()`, `isUnder()`, `Entry`, `MemFile`, `MemWriter`, `commitFile()`, `putFileLocked()`, `addDirsLocked()` |
| `include/ithaca/io/native_vfs.h` | Nativni adapter portu Vfs nad std::filesystem (skutecny disk). | – | any | `nativeVfs()` |
| `include/ithaca/io/ndarray.h` | Ciselne pole (dtype, shape, data) a jeho prevod do JSON s binarnim blokem (rozhodnuti D8). | core | any | `dtypeSize()`, `dtypeName()`, `dtypeFromName()`, `dtypeOf()`, `NdArray`, `elementCount()`, `consistent()`, `makeArray()`, `arrayValues()`, `values()`, `arrayToJson()`, `isArrayJson()`, `arrayFromJson()` |
| `include/ithaca/io/prefs.h` | Uzivatelske predvolby aplikace (jazyk, motiv, nedavne polozky) v souboru <app>.prefs.json ve spolecne slozce konfigurace. | core, util | worker | `AppPrefs`, `writePrefs()`, `RecentList`, `push()`, `read()`, `write()`, `prefsFile()`, `loadPrefsFile()`, `savePrefsFile()` |
| `include/ithaca/io/private_file.h` | Soubor, slozka a zamek jen pro prihlaseneho uzivatele: atomicky zapis s pravy 0600 / ACL jen pro uzivatele, soukroma slozka 0700 / ACL, cteni jen soukromeho souboru, prepsani a smazani, kontrola prav a vyhradni zamek slozky. | core | worker | `writePrivateFile()`, `isPrivateFile()`, `readPrivateFile()`, `readPrivateFileInto()`, `shredFile()`, `FileLock`, `acquire()`, `ensurePrivateDirectory()`, `isPrivateDirectory()` |
| `include/ithaca/io/private_file.h` | Soubor, slozka a zamek jen pro prihlaseneho uzivatele: atomicky zapis s pravy 0600 / ACL jen pro uzivatele, soukroma slozka 0700 / ACL, cteni jen soukromeho souboru, prepsani a smazani, kontrola prav a vyhradni zamek slozky. | core | worker | `writePrivateFile()`, `isPrivateFile()`, `readPrivateFile()`, `readPrivateFileInto()`, `shredFile()`, `FileLock`, `acquire()`, `ensurePrivateDirectory()`, `isPrivateDirectory()` |
| `include/ithaca/io/private_file.h` | Soubor, slozka a zamek jen pro prihlaseneho uzivatele: atomicky zapis s pravy 0600 / ACL jen pro uzivatele, soukroma slozka 0700 / ACL, cteni jen soukromeho souboru, prepsani a smazani, kontrola prav a vyhradni zamek slozky. | core | worker | `writePrivateFile()`, `isPrivateFile()`, `readPrivateFile()`, `readPrivateFileInto()`, `shredFile()`, `FileLock`, `acquire()`, `ensurePrivateDirectory()`, `isPrivateDirectory()` |
| `include/ithaca/io/vfs.h` | Port souboroveho systemu (Vfs) a pomocne funkce pro cteni a zapis celych souboru. | core | worker | `Stat`, `DirEntry`, `Vfs`, `stat()`, `list()`, `openRead()`, `openWrite()`, `makeDirs()`, `remove()`, `parent()`, `filename()`, `join()`, `normalize()`, `isUnder()`, `cwd()`, `stem()`, `lowerExt()`, `readAll()`, `readText()`, `writeAll()`, `writeText()` |
| `include/ithaca/io/work_dir.h` | Pracovni slozka nastroje nebo kroku: smazatelna mezipamet se znackou, podle ktere se smi vycistit. | core | worker | `isValidWorkName()`, `isWorkDir()`, `clearWorkDir()` |
| `src/io/file_handle.cpp` | Nativni IFileHandle (POSIX pread, Windows ReadFile s pozici) a atomicka zamena souboru. | util | worker | `lastErrorText()`, `text()`, `Win32FileHandle`, `readAt()`, `PosixFileHandle`, `setError()`, `openFileHandle()`, `replaceFile()` |
| `src/io/file_writer.cpp` | Nativni IFileWriter: zapis do "<cil>.tmp" a atomicka zamena pri commit. | util | worker | `NativeWriter`, `open()`, `write()`, `writeAt()`, `readBack()`, `commit()`, `abandon()`, `closeOutput()`, `openFileWriter()` |
| `src/io/flat_json.cpp` | Tolerantni rozbor plocheho JSON a jeho zapis v poradi pridani. | – | worker | `appendUtf8()`, `readHex4()`, `decodeEscape()`, `FlatJson::parse()`, `FlatJson::load()`, `parse()`, `FlatJson::str()`, `FlatJson::i()`, `FlatJson::f()`, `FlatJson::b()`, `jsonQuote()`, `FlatJsonWriter::num()`, `FlatJsonWriter::text()`, `FlatJsonWriter::save()`, `writeText()` |
| `src/io/hash.cpp` | Otisk CRC-32 bloku a souboru, kanonicky zapis cisla a kanonicky text JSON. | util | worker | `scientificDigits()`, `parseScientific()`, `quoted()`, `Json()`, `appendNewline()`, `appendCanonical()`, `hashHex()`, `crcOfHandle()`, `chunk()`, `hashFile()`, `canonicalNumber()`, `canonicalJson()` |
| `src/io/image_stb.cpp` | Adapter stb: dekodovani PNG / JPG a kodovani PNG. JEDINY soubor knihovny s implementaci stb. | – | worker | `appendToVector()`, `makeImage()`, `decodeImage()`, `loadImage()`, `encodePng()`, `savePng()`, `writeAll()` |
| `src/io/json_file.cpp` | Adapter nlohmann/json: text JSON a binarni kodeky za jednim uzkym rozhranim. | – | worker | `WriterOutput`, `write_character()`, `write_characters()`, `flush()`, `VectorOutput`, `okStatus()`, `parseJson()`, `dumpJson()`, `readJson()`, `writeJson()`, `writeText()`, `binaryJsonCodecName()`, `binaryJsonExtension()`, `binaryJsonCodecFromPath()`, `encodeBinaryJson()`, `decodeBinaryJson()`, `readBinaryJson()`, `writeBinaryJson()` |
| `src/io/layered_config.cpp` | Vrstvena konfigurace nad plochym JSON: vychozi hodnoty, uzivatelsky soubor, prepsani z prostredi a argumentu. | – | worker | `parseInt()`, `writeValue()`, `dashed()`, `configLayerName()`, `configEnvName()`, `LayeredConfig::loadDefaults()`, `okStatus()`, `LayeredConfig::loadUser()`, `LayeredConfig::setUser()`, `LayeredConfig::applyEnvironment()`, `LayeredConfig::applyArguments()`, `LayeredConfig::load()`, `LayeredConfig::find()`, `LayeredConfig::layerOf()`, `LayeredConfig::getString()`, `LayeredConfig::getInt()`, `LayeredConfig::getNumber()`, `LayeredConfig::getBool()`, `LayeredConfig::keys()` |
| `src/io/msgpack_reader.cpp` | Cteni MessagePacku primo ze souboru: binarni blok se cte rovnou do ciloveho bufferu (bez mezikopie). | – | worker | `Input`, `read()`, `readUnsigned()`, `readValue()`, `readString()`, `okStatus()`, `readBinary()`, `readExtension()`, `readArray()`, `readMap()`, `readMsgpack()`, `input()` |
| `src/io/native_vfs.cpp` | Nativni adapter Vfs: std::filesystem pro dotazy a cesty, IFileHandle / IFileWriter pro data. | util | any | `modificationTime()`, `NativeVfs`, `stat()`, `list()`, `openRead()`, `openWrite()`, `makeDirs()`, `remove()`, `parent()`, `filename()`, `join()`, `normalize()`, `isUnder()`, `cwd()`, `nativeVfs()` |
| `src/io/ndarray.cpp` | Prevod ciselneho pole NdArray na objekt JSON {dtype, shape, data} a zpet. | – | any | `DTypeInfo`, `elementCountChecked()`, `readArrayHeader()`, `okStatus()`, `checkDataSize()`, `dtypeSize()`, `dtypeName()`, `dtypeFromName()`, `NdArray::elementCount()`, `NdArray::consistent()`, `arrayToJson()`, `isArrayJson()`, `arrayFromJson()` |
| `src/io/prefs.cpp` | Cteni a zapis spolecnych predvoleb, seznam nedavnych polozek, soubor <app>.prefs.json. | – | worker | `readPrefs()`, `writePrefs()`, `RecentList::push()`, `RecentList::read()`, `RecentList::write()`, `loadPrefsFile()`, `savePrefsFile()` |
| `src/io/private_file.cpp` | Soubor a slozka jen pro uzivatele procesu (POSIX 0600/0700, Windows chraneny ACL): soukroma slozka, atomicky zapis, fail-closed cteni, prepsani se smazanim, kontrola prav a vyhradni zamek souborem. | util, log | worker | `removeQuietly()`, `currentUserSid()`, `writePrivateFile()`, `acl_storage()`, `okStatus()`, `isPrivateFile()`, `WindowsFile`, `handleIsPrivate()`, `checkRegularHandle()`, `openError()`, `ioError()`, `FileDescriptor`, `openPrivateForRead()`, `readUpTo()`, `hasMoreData()`, `tooLarge()`, `makeError()`, `readIntoUnlogged()`, `readUnlogged()`, `data()`, `shredUnlogged()`, `zeros()`, `logReadFailure()`, `readPrivateFileInto()`, `readPrivateFile()`, `shredFile()`, `FileLock::acquire()`, `lock()`, `withoutTrailingSeparators()`, `buildUserOnlyDirectoryAcl()`, `hasUserOnlyProtectedAcl()`, `ensurePrivateDirectory()`, `isPrivateDirectory()` |
| `src/io/private_file.cpp` | Soubor a slozka jen pro uzivatele procesu (POSIX 0600/0700, Windows chraneny ACL): soukroma slozka, atomicky zapis, fail-closed cteni, prepsani se smazanim, kontrola prav a vyhradni zamek souborem. | util, log | worker | `removeQuietly()`, `currentUserSid()`, `writePrivateFile()`, `acl_storage()`, `okStatus()`, `isPrivateFile()`, `WindowsFile`, `handleIsPrivate()`, `checkRegularHandle()`, `openError()`, `ioError()`, `FileDescriptor`, `openPrivateForRead()`, `readUpTo()`, `hasMoreData()`, `tooLarge()`, `makeError()`, `readIntoUnlogged()`, `readUnlogged()`, `data()`, `shredUnlogged()`, `zeros()`, `logReadFailure()`, `readPrivateFileInto()`, `readPrivateFile()`, `shredFile()`, `FileLock::acquire()`, `lock()`, `withoutTrailingSeparators()`, `buildUserOnlyDirectoryAcl()`, `hasUserOnlyProtectedAcl()`, `ensurePrivateDirectory()`, `isPrivateDirectory()` |
| `src/io/private_file.cpp` | Soubor a slozka jen pro uzivatele procesu (POSIX 0600/0700, Windows chraneny ACL): soukroma slozka, atomicky zapis, fail-closed cteni, prepsani se smazanim, kontrola prav a vyhradni zamek souborem. | util, log | worker | `removeQuietly()`, `currentUserSid()`, `writePrivateFile()`, `acl_storage()`, `okStatus()`, `isPrivateFile()`, `WindowsFile`, `handleIsPrivate()`, `checkRegularHandle()`, `openError()`, `ioError()`, `FileDescriptor`, `openPrivateForRead()`, `readUpTo()`, `hasMoreData()`, `tooLarge()`, `makeError()`, `readIntoUnlogged()`, `readUnlogged()`, `data()`, `shredUnlogged()`, `zeros()`, `logReadFailure()`, `readPrivateFileInto()`, `readPrivateFile()`, `shredFile()`, `FileLock::acquire()`, `lock()`, `withoutTrailingSeparators()`, `buildUserOnlyDirectoryAcl()`, `hasUserOnlyProtectedAcl()`, `ensurePrivateDirectory()`, `isPrivateDirectory()` |
| `src/io/vfs.cpp` | Pomocne funkce nad portem Vfs: pripony, cteni a zapis celeho souboru. | – | worker | `stem()`, `lowerExt()`, `readAll()`, `bytes()`, `readText()`, `std::string()`, `writeAll()`, `okStatus()`, `writeText()` |
| `src/io/work_dir.cpp` | Cesta, zalozeni a vycisteni pracovni slozky nastroje (mezipameti) se znackou. | – | worker | `clearFolder()`, `isValidWorkName()`, `workDirPath()`, `prepareWorkDir()`, `isWorkDir()`, `clearWorkDir()` |
