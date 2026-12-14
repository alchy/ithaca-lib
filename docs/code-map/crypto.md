# Mapa kódu – ithaca-lib: `crypto`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_aead_h["<b>aead.h</b><br/>AeadAlgorithm"]:::c41
        n_include_ithaca_crypto_device_keys_h["<b>device_keys.h</b><br/>DeviceKeys<br/>sign()<br/>signingPublicKey()<br/>agree()<br/>keyAgreementPublicKey()"]:::c41
        n_include_ithaca_crypto_hash_h["<b>hash.h</b><br/>sha256()<br/>hmacSha256()<br/>hkdfSha256()<br/>hkdfSha256Extract()<br/>hkdfSha256Expand()"]:::c41
        n_include_ithaca_crypto_p256_h["<b>p256.h</b><br/>P256KeyPair<br/>p256GenerateKeyPair()<br/>p256KeyPairFromPrivateKey()<br/>p256ParsePublicKey()<br/>p256Sign()<br/>p256Verify()<br/>p256SharedSecret()"]:::c41
        n_include_ithaca_crypto_random_h["<b>random.h</b><br/>randomBytes()<br/>randomSecret()"]:::c41
        n_include_ithaca_crypto_secret_bytes_h["<b>secret_bytes.h</b><br/>secureZero()<br/>constantTimeEqual()<br/>SecretBytes<br/>SecretBytes()<br/>clone()<br/>wipe()"]:::c41
        n_include_ithaca_crypto_software_device_keys_h["<b>software_device_keys.h</b><br/>SoftwareDeviceKeys<br/>generate()<br/>fromSeed()<br/>fromSerialized()<br/>serializeForTests()<br/>sign()<br/>signingPublicKey()<br/>agree()<br/>… +1"]:::c41
        n_include_ithaca_crypto_tls_h["<b>tls.h</b><br/>StreamStatus<br/>StreamResult<br/>ByteStream<br/>send()<br/>receive()<br/>TlsTrust<br/>system()<br/>testRoot()<br/>… +16"]:::c41
        n_include_ithaca_crypto_x25519_h["<b>x25519.h</b><br/>X25519KeyPair<br/>x25519GenerateKeyPair()<br/>x25519KeyPairFromPrivateKey()<br/>x25519SharedSecret()"]:::c41
        n_src_crypto_aead_cpp["<b>aead.cpp</b><br/>AeadParameters<br/>parametersOf()<br/>checkSizes()<br/>okStatus()<br/>output()"]:::c41
        n_src_crypto_hash_cpp["<b>hash.cpp</b><br/>output()<br/>sha256()<br/>hmacSha256()<br/>hkdfSha256()<br/>deriveBytes()<br/>hkdfSha256Extract()<br/>hkdfSha256Expand()"]:::c41
        n_src_crypto_mbedtls_ithaca_mbedtls_config_h["<b>ithaca_mbedtls_config.h</b>"]:::c41
        n_src_crypto_mbedtls_ithaca_mbedtls_ssh_config_h["<b>ithaca_mbedtls_ssh_config.h</b>"]:::c41
        n_src_crypto_mbedtls_ithaca_mbedtls_threading_c["<b>ithaca_mbedtls_threading.c</b><br/>ithaca_mutex_init()<br/>ithaca_mutex_free()<br/>ithaca_mutex_lock()<br/>ithaca_mutex_unlock()<br/>ithaca_threading_once()<br/>ithaca_mbedtls_threading_setup()"]:::c41
        n_src_crypto_mbedtls_ithaca_mbedtls_threading_h["<b>ithaca_mbedtls_threading.h</b><br/>ithaca_mbedtls_threading_setup()"]:::c41
        n_src_crypto_mbedtls_threading_alt_h["<b>threading_alt.h</b>"]:::c41
        n_src_crypto_p256_cpp["<b>p256.cpp</b><br/>hasUncompressedShape()<br/>detail::importKey()<br/>exportPublicKey()<br/>p256GenerateKeyPair()<br/>p256KeyPairFromPrivateKey()<br/>p256ParsePublicKey()<br/>p256Sign()<br/>p256Verify()<br/>… +3"]:::c41
        n_src_crypto_psa_support_cpp["<b>psa_support.cpp</b><br/>psaMutex()<br/>psaError()<br/>makeError()<br/>psa_import_key()<br/>inputPointer()"]:::c41
        n_src_crypto_psa_support_h["<b>psa_support.h</b><br/>PsaSession<br/>psaError()<br/>PsaKey<br/>inputPointer()"]:::c41
        n_src_crypto_random_cpp["<b>random.cpp</b><br/>randomBytes()<br/>okStatus()<br/>randomSecret()<br/>secret()"]:::c41
        n_src_crypto_secret_bytes_cpp["<b>secret_bytes.cpp</b><br/>secureZero()<br/>constantTimeEqual()<br/>data_()<br/>SecretBytes::wipe()"]:::c41
        n_src_crypto_software_device_keys_cpp["<b>software_device_keys.cpp</b><br/>deriveKeyPair()<br/>info()<br/>makeError()<br/>SoftwareDeviceKeys::generate()<br/>SoftwareDeviceKeys::fromSeed()<br/>SoftwareDeviceKeys::fromSerialized()<br/>SoftwareDeviceKeys::serializeForTests()<br/>serialized()<br/>… +4"]:::c41
        n_src_crypto_system_trust_files_cpp["<b>system_trust_files.cpp</b><br/>isFile()<br/>stat()<br/>isDirectory()<br/>environment()<br/>addFile()<br/>addDirectory()<br/>systemRoots()<br/>cache_lock()"]:::c41
        n_src_crypto_system_trust_macos_cpp["<b>system_trust_macos.cpp</b><br/>Owned<br/>textOf()<br/>verifyChainWithSystem()<br/>certificates()<br/>policy()<br/>makeError()"]:::c41
        n_src_crypto_system_trust_windows_cpp["<b>system_trust_windows.cpp</b><br/>wideOf()<br/>wide()<br/>policyErrorText()<br/>StoreCloser<br/>CertificateCloser<br/>ChainCloser<br/>verifyChainWithSystem()<br/>okStatus()"]:::c41
        n_src_crypto_tls_client_cpp["<b>tls_client.cpp</b><br/>hexCode()<br/>verifyFlagsText()<br/>randomCallback()<br/>noRootsCallback()<br/>TlsTrust::testRoot()<br/>TlsClient<br/>sendCallback()<br/>receiveCallback()<br/>… +10"]:::c41
        n_src_crypto_tls_internal_h["<b>tls_internal.h</b><br/>TlsTrust<br/>verifyChainWithSystem()<br/>systemRoots()"]:::c41
        n_src_crypto_x25519_cpp["<b>x25519.cpp</b><br/>exportPublicKey()<br/>x25519GenerateKeyPair()<br/>x25519KeyPairFromPrivateKey()<br/>x25519SharedSecret()<br/>secret()"]:::c41
    end
    subgraph n_sg_apssh_tests["apssh-tests"]
        n_tests_apssh_support_apssh_test_util_h["apssh_test_util.h"]:::c2
    end
    subgraph n_sg_apssh_c["apssh_c"]
        n_src_apssh_c_api_apssh_c_cpp["apssh_c.cpp"]:::c4
    end
    subgraph n_sg_apssh_chat["apssh_chat"]
        n_include_ithaca_apssh_chat_chat_store_h["chat_store.h"]:::c6
        n_src_apssh_chat_chat_frames_cpp["chat_frames.cpp"]:::c6
        n_src_apssh_chat_chat_store_cpp["chat_store.cpp"]:::c6
    end
    subgraph n_sg_apssh_connection["apssh_connection"]
        n_include_ithaca_apssh_connection_compat_h["compat.h"]:::c10
    end
    subgraph n_sg_apssh_connection_tests["apssh_connection-tests"]
        n_tests_apssh_network_network_test_util_h["network_test_util.h"]:::c11
    end
    subgraph n_sg_apssh_control["apssh_control"]
        n_include_ithaca_apssh_control_control_client_h["control_client.h"]:::c12
        n_include_ithaca_apssh_control_control_server_h["control_server.h"]:::c12
        n_include_ithaca_apssh_control_device_session_h["device_session.h"]:::c12
        n_include_ithaca_apssh_control_messages_h["messages.h"]:::c12
    end
    subgraph n_sg_apssh_control_tests["apssh_control-tests"]
        n_tests_apssh_control_example_apssh_control_cpp["example_apssh_control.cpp"]:::c13
        n_tests_apssh_control_test_client_cpp["test_client.cpp"]:::c13
        n_tests_apssh_control_test_device_session_cpp["test_device_session.cpp"]:::c13
    end
    subgraph n_sg_apssh_device["apssh_device"]
        n_src_apssh_device_direct_cpp["direct.cpp"]:::c14
        n_src_apssh_device_punch_cpp["punch.cpp"]:::c14
    end
    subgraph n_sg_apssh_identity["apssh_identity"]
        n_include_ithaca_apssh_identity_device_list_h["device_list.h"]:::c18
    end
    subgraph n_sg_apssh_identity_tests["apssh_identity-tests"]
        n_tests_apssh_identity_example_apssh_identity_cpp["example_apssh_identity.cpp"]:::c19
        n_tests_apssh_identity_test_device_list_cpp["test_device_list.cpp"]:::c19
    end
    subgraph n_sg_apssh_local_ui["apssh_local_ui"]
        n_src_apssh_local_ui_http_server_cpp["http_server.cpp"]:::c20
        n_src_apssh_local_ui_local_service_cpp["local_service.cpp"]:::c20
        n_src_apssh_local_ui_local_ui_cpp["local_ui.cpp"]:::c20
    end
    subgraph n_sg_apssh_profile["apssh_profile"]
        n_include_ithaca_apssh_profile_profile_h["profile.h"]:::c22
        n_src_apssh_profile_profile_cpp["profile.cpp"]:::c22
    end
    subgraph n_sg_apssh_profile_tests["apssh_profile-tests"]
        n_tests_apssh_profile_test_profile_cpp["test_profile.cpp"]:::c23
    end
    subgraph n_sg_apssh_secure["apssh_secure"]
        n_include_ithaca_apssh_secure_auth_frame_h["auth_frame.h"]:::c24
        n_include_ithaca_apssh_secure_device_channel_h["device_channel.h"]:::c24
        n_include_ithaca_apssh_secure_device_list_port_h["device_list_port.h"]:::c24
        n_include_ithaca_apssh_secure_fingerprint_h["fingerprint.h"]:::c24
        n_include_ithaca_apssh_secure_noise_h["noise.h"]:::c24
        n_include_ithaca_apssh_secure_random_source_h["random_source.h"]:::c24
        n_include_ithaca_apssh_secure_relay_channel_h["relay_channel.h"]:::c24
        n_include_ithaca_apssh_secure_secret_wrap_h["secret_wrap.h"]:::c24
        n_include_ithaca_apssh_secure_signatures_h["signatures.h"]:::c24
        n_include_ithaca_apssh_secure_types_h["types.h"]:::c24
        n_src_apssh_secure_channel_support_h["channel_support.h"]:::c24
        n_src_apssh_secure_noise_cpp["noise.cpp"]:::c24
        n_src_apssh_secure_random_source_cpp["random_source.cpp"]:::c24
        n_src_apssh_secure_secret_wrap_cpp["secret_wrap.cpp"]:::c24
    end
    subgraph n_sg_apssh_secure_tests["apssh_secure-tests"]
        n_tests_apssh_secure_example_apssh_secure_cpp["example_apssh_secure.cpp"]:::c25
        n_tests_apssh_secure_test_fingerprint_cpp["test_fingerprint.cpp"]:::c25
        n_tests_apssh_secure_test_relay_channel_cpp["test_relay_channel.cpp"]:::c25
        n_tests_apssh_secure_test_secret_wrap_cpp["test_secret_wrap.cpp"]:::c25
    end
    subgraph n_sg_apssh_ssh["apssh_ssh"]
        n_include_ithaca_apssh_ssh_host_key_h["host_key.h"]:::c26
        n_include_ithaca_apssh_ssh_ssh_client_h["ssh_client.h"]:::c26
        n_src_apssh_ssh_libssh_threads_mbedtls_c["threads_mbedtls.c"]:::c26
    end
    subgraph n_sg_apssh_transport["apssh_transport"]
        n_include_ithaca_apssh_transport_transport_options_h["transport_options.h"]:::c28
        n_src_apssh_transport_link_runner_cpp["link_runner.cpp"]:::c28
        n_src_apssh_transport_secure_socket_h["secure_socket.h"]:::c28
        n_src_apssh_transport_udp_link_cpp["udp_link.cpp"]:::c28
        n_src_apssh_transport_websocket_link_cpp["websocket_link.cpp"]:::c28
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c39
    end
    subgraph n_sg_crypto_tests["crypto-tests"]
        n_tests_crypto_crypto_test_util_h["crypto_test_util.h"]:::c42
        n_tests_crypto_example_crypto_cpp["example_crypto.cpp"]:::c42
        n_tests_crypto_test_aead_cpp["test_aead.cpp"]:::c42
        n_tests_crypto_test_device_keys_cpp["test_device_keys.cpp"]:::c42
        n_tests_crypto_test_hash_cpp["test_hash.cpp"]:::c42
        n_tests_crypto_test_p256_cpp["test_p256.cpp"]:::c42
        n_tests_crypto_test_secret_bytes_cpp["test_secret_bytes.cpp"]:::c42
        n_tests_crypto_test_x25519_cpp["test_x25519.cpp"]:::c42
    end
    subgraph n_sg_examples["examples"]
        n_examples_apssh_probe_main_cpp["main.cpp"]:::c43
        n_examples_apssh_main_cpp["main.cpp"]:::c43
    end
    subgraph n_sg_osauth["osauth"]
        n_include_ithaca_osauth_password_verifier_h["password_verifier.h"]:::c61
    end
    n_examples_apssh_probe_main_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_examples_apssh_main_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_examples_apssh_main_cpp --> n_include_ithaca_crypto_tls_h
    n_include_ithaca_apssh_chat_chat_store_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_connection_compat_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_control_control_client_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_apssh_control_control_server_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_apssh_control_device_session_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_apssh_control_messages_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_apssh_identity_device_list_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_apssh_identity_device_list_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_apssh_profile_profile_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_apssh_profile_profile_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_apssh_secure_auth_frame_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_apssh_secure_device_channel_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_apssh_secure_device_list_port_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_apssh_secure_fingerprint_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_apssh_secure_fingerprint_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_apssh_secure_noise_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_secure_noise_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_apssh_secure_random_source_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_secure_relay_channel_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_apssh_secure_relay_channel_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_secure_relay_channel_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_apssh_secure_secret_wrap_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_apssh_secure_secret_wrap_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_apssh_secure_secret_wrap_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_secure_signatures_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_apssh_secure_signatures_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_apssh_secure_types_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_apssh_secure_types_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_ssh_host_key_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_ssh_ssh_client_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_apssh_transport_transport_options_h --> n_include_ithaca_crypto_tls_h
    n_include_ithaca_crypto_aead_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_aead_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_device_keys_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_device_keys_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_crypto_device_keys_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_hash_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_hash_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_p256_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_p256_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_random_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_random_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_software_device_keys_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_software_device_keys_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_crypto_software_device_keys_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_crypto_software_device_keys_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_tls_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_tls_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_x25519_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_x25519_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_osauth_password_verifier_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_src_apssh_c_api_apssh_c_cpp --> n_include_ithaca_crypto_x25519_h
    n_src_apssh_chat_chat_frames_cpp --> n_include_ithaca_crypto_hash_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_crypto_aead_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_crypto_hash_h
    n_src_apssh_chat_chat_store_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_device_direct_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_device_punch_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_local_ui_http_server_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_local_ui_local_service_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_apssh_local_ui_local_ui_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_local_ui_local_ui_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_apssh_profile_profile_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_src_apssh_secure_channel_support_h --> n_include_ithaca_crypto_device_keys_h
    n_src_apssh_secure_channel_support_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_apssh_secure_channel_support_h --> n_include_ithaca_crypto_x25519_h
    n_src_apssh_secure_noise_cpp --> n_include_ithaca_crypto_aead_h
    n_src_apssh_secure_noise_cpp --> n_include_ithaca_crypto_hash_h
    n_src_apssh_secure_random_source_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_secure_secret_wrap_cpp --> n_include_ithaca_crypto_aead_h
    n_src_apssh_secure_secret_wrap_cpp --> n_include_ithaca_crypto_hash_h
    n_src_apssh_ssh_libssh_threads_mbedtls_c --> n_src_crypto_mbedtls_ithaca_mbedtls_threading_h
    n_src_apssh_transport_link_runner_cpp --> n_include_ithaca_crypto_random_h
    n_src_apssh_transport_secure_socket_h --> n_include_ithaca_crypto_tls_h
    n_src_apssh_transport_udp_link_cpp --> n_include_ithaca_crypto_hash_h
    n_src_apssh_transport_websocket_link_cpp --> n_include_ithaca_crypto_random_h
    n_src_crypto_aead_cpp --> n_include_ithaca_crypto_aead_h
    n_src_crypto_aead_cpp --> n_src_crypto_psa_support_h
    n_src_crypto_hash_cpp --> n_include_ithaca_crypto_hash_h
    n_src_crypto_hash_cpp --> n_src_crypto_psa_support_h
    n_src_crypto_mbedtls_ithaca_mbedtls_threading_c --> n_src_crypto_mbedtls_ithaca_mbedtls_threading_h
    n_src_crypto_p256_cpp --> n_include_ithaca_crypto_p256_h
    n_src_crypto_p256_cpp --> n_src_crypto_psa_support_h
    n_src_crypto_psa_support_cpp --> n_src_crypto_mbedtls_ithaca_mbedtls_threading_h
    n_src_crypto_psa_support_cpp --> n_src_crypto_psa_support_h
    n_src_crypto_psa_support_h --> n_include_ithaca_core_result_h
    n_src_crypto_psa_support_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_crypto_random_cpp --> n_include_ithaca_crypto_random_h
    n_src_crypto_random_cpp --> n_src_crypto_psa_support_h
    n_src_crypto_secret_bytes_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_crypto_software_device_keys_cpp --> n_include_ithaca_crypto_hash_h
    n_src_crypto_software_device_keys_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_src_crypto_system_trust_files_cpp --> n_src_crypto_psa_support_h
    n_src_crypto_system_trust_files_cpp --> n_src_crypto_tls_internal_h
    n_src_crypto_system_trust_macos_cpp --> n_src_crypto_tls_internal_h
    n_src_crypto_system_trust_windows_cpp --> n_src_crypto_tls_internal_h
    n_src_crypto_tls_client_cpp --> n_include_ithaca_crypto_tls_h
    n_src_crypto_tls_client_cpp --> n_src_crypto_psa_support_h
    n_src_crypto_tls_client_cpp --> n_src_crypto_tls_internal_h
    n_src_crypto_tls_internal_h --> n_include_ithaca_core_result_h
    n_src_crypto_tls_internal_h --> n_include_ithaca_crypto_tls_h
    n_src_crypto_x25519_cpp --> n_include_ithaca_crypto_x25519_h
    n_src_crypto_x25519_cpp --> n_src_crypto_psa_support_h
    n_tests_apssh_control_example_apssh_control_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_apssh_control_example_apssh_control_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_apssh_control_test_client_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_apssh_control_test_device_session_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_apssh_identity_example_apssh_identity_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_apssh_identity_example_apssh_identity_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_apssh_identity_test_device_list_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_apssh_network_network_test_util_h --> n_include_ithaca_crypto_tls_h
    n_tests_apssh_profile_test_profile_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_apssh_secure_example_apssh_secure_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_apssh_secure_example_apssh_secure_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_apssh_secure_test_fingerprint_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_apssh_secure_test_relay_channel_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_apssh_secure_test_secret_wrap_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_apssh_support_apssh_test_util_h --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_apssh_support_apssh_test_util_h --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_crypto_crypto_test_util_h --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_aead_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_device_keys_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_random_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_crypto_test_aead_cpp --> n_include_ithaca_crypto_aead_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_device_keys_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_crypto_test_hash_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_p256_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_crypto_random_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_crypto_test_x25519_cpp --> n_include_ithaca_crypto_x25519_h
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
| `include/ithaca/crypto/aead.h` | Overene sifrovani s pridruzenymi daty (AEAD): ChaCha20-Poly1305 (RFC 8439) a AES-256-GCM. | core | any | `AeadAlgorithm` |
| `include/ithaca/crypto/device_keys.h` | Port identity zarizeni DeviceKeys ("cip"): podpisovy a dohodovy klic P-256, soukrome klice nevychazeji. | core | any | `DeviceKeys`, `sign()`, `signingPublicKey()`, `agree()`, `keyAgreementPublicKey()` |
| `include/ithaca/crypto/hash.h` | SHA-256, HMAC-SHA256 a HKDF-SHA256 (RFC 5869: cele, jen extract, jen expand). | core | any | `sha256()`, `hmacSha256()`, `hkdfSha256()`, `hkdfSha256Extract()`, `hkdfSha256Expand()` |
| `include/ithaca/crypto/p256.h` | Krivka P-256: par klicu, deterministicky podpis ECDSA-SHA256 (r//s), overeni, ECDH, validace bodu. | core | any | `P256KeyPair`, `p256GenerateKeyPair()`, `p256KeyPairFromPrivateKey()`, `p256ParsePublicKey()`, `p256Sign()`, `p256Verify()`, `p256SharedSecret()` |
| `include/ithaca/crypto/random.h` | Kryptograficky bezpecna nahoda (CTR-DRBG nad entropii operacniho systemu). | core | any | `randomBytes()`, `randomSecret()` |
| `include/ithaca/crypto/secret_bytes.h` | Tajne bajty, ktere se pri zaniku vynuluji; bezpecne nulovani a porovnani v konstantnim case. | – | any | `secureZero()`, `constantTimeEqual()`, `SecretBytes`, `SecretBytes()`, `clone()`, `wipe()` |
| `include/ithaca/crypto/software_device_keys.h` | SoftwareDeviceKeys: softwarova implementace portu DeviceKeys s klici v pameti (testy, M1a). | core | any | `SoftwareDeviceKeys`, `generate()`, `fromSeed()`, `fromSerialized()`, `serializeForTests()`, `sign()`, `signingPublicKey()`, `agree()`, `keyAgreementPublicKey()` |
| `include/ithaca/crypto/tls.h` | Klient TLS 1.3 / 1.2 nad cizim proudem bajtu: handshake se SNI, overeni certifikatu ulozistem duvery systemu, sifrovane cteni a zapis. | core | any | `StreamStatus`, `StreamResult`, `ByteStream`, `send()`, `receive()`, `TlsTrust`, `system()`, `testRoot()`, `TlsStatus`, `TlsResult`, `TlsFailure`, `TlsClient`, `Config`, `create()`, `handshake()`, `read()`, `write()`, `closeNotify()`, `hasBufferedData()`, `failure()`, `error()`, `protocolVersion()`, `cipherSuite()`, `TlsClient()` |
| `include/ithaca/crypto/x25519.h` | X25519 (RFC 7748): par klicu a sdilene tajemstvi, s odmitnutim nuloveho vysledku. | core | any | `X25519KeyPair`, `x25519GenerateKeyPair()`, `x25519KeyPairFromPrivateKey()`, `x25519SharedSecret()` |
| `src/crypto/aead.cpp` | AEAD ChaCha20-Poly1305 a AES-256-GCM nad PSA Crypto (seal / open). | – | any | `AeadParameters`, `parametersOf()`, `checkSizes()`, `okStatus()`, `output()` |
| `src/crypto/hash.cpp` | SHA-256, HMAC-SHA256 a HKDF-SHA256 nad PSA Crypto. | – | any | `output()`, `sha256()`, `hmacSha256()`, `hkdfSha256()`, `deriveBytes()`, `hkdfSha256Extract()`, `hkdfSha256Expand()` |
| `src/crypto/mbedtls/ithaca_mbedtls_config.h` | Konfigurace mbedTLS 3.6 pro ithaca-lib: jen moduly, ktere potrebuje komponenta crypto (PSA Crypto a klient TLS). | – | – | – |
| `src/crypto/mbedtls/ithaca_mbedtls_ssh_config.h` | Doplnek konfigurace mbedTLS pro sestaveni s SSH (ITHACA_LIB_WITH_APSSH_SSH): moduly, ktere navic potrebuje libssh. | – | – | – |
| `src/crypto/mbedtls/ithaca_mbedtls_threading.c` | Zamky vlaken pro mbedTLS na Windows (SRWLOCK) a jejich jednorazove zapnuti; jen sestaveni s SSH. | – | any | `ithaca_mutex_init()`, `ithaca_mutex_free()`, `ithaca_mutex_lock()`, `ithaca_mutex_unlock()`, `ithaca_threading_once()`, `ithaca_mbedtls_threading_setup()` |
| `src/crypto/mbedtls/ithaca_mbedtls_threading.h` | Zapnuti zamku vlaken mbedTLS (jen sestaveni s SSH): jedno volani pred prvnim pouzitim mbedTLS. | – | any | `ithaca_mbedtls_threading_setup()` |
| `src/crypto/mbedtls/threading_alt.h` | Typ zamku mbedTLS pro MBEDTLS_THREADING_ALT (Windows, jen sestaveni s SSH): misto pro jeden SRWLOCK. | – | – | – |
| `src/crypto/p256.cpp` | P-256 nad PSA Crypto: par klicu, deterministicky ECDSA-SHA256 (r//s), overeni, ECDH, validace bodu. | – | any | `hasUncompressedShape()`, `detail::importKey()`, `exportPublicKey()`, `p256GenerateKeyPair()`, `p256KeyPairFromPrivateKey()`, `p256ParsePublicKey()`, `p256Sign()`, `p256Verify()`, `okStatus()`, `p256SharedSecret()`, `secret()` |
| `src/crypto/psa_support.cpp` | Zamek a inicializace PSA Crypto, prevod stavu PSA na ErrorCode, drzitel klice. | – | any | `psaMutex()`, `psaError()`, `makeError()`, `psa_import_key()`, `inputPointer()` |
| `src/crypto/psa_support.h` | Vnitrni pomocnici nad PSA Crypto: zamek s inicializaci, prevod chyb, drzitel klice. | core | any | `PsaSession`, `psaError()`, `PsaKey`, `inputPointer()` |
| `src/crypto/random.cpp` | Bezpecna nahoda z generatoru PSA Crypto (CTR-DRBG nad entropii systemu). | – | any | `randomBytes()`, `okStatus()`, `randomSecret()`, `secret()` |
| `src/crypto/secret_bytes.cpp` | SecretBytes, bezpecne nulovani a porovnani v konstantnim case (nad mbedTLS). | – | any | `secureZero()`, `constantTimeEqual()`, `data_()`, `SecretBytes::wipe()` |
| `src/crypto/software_device_keys.cpp` | SoftwareDeviceKeys: klice zarizeni v pameti - nahodne, ze semena nebo ze serializace (testy, M1a). | – | any | `deriveKeyPair()`, `info()`, `makeError()`, `SoftwareDeviceKeys::generate()`, `SoftwareDeviceKeys::fromSeed()`, `SoftwareDeviceKeys::fromSerialized()`, `SoftwareDeviceKeys::serializeForTests()`, `serialized()`, `SoftwareDeviceKeys::sign()`, `p256Sign()`, `SoftwareDeviceKeys::agree()`, `p256SharedSecret()` |
| `src/crypto/system_trust_files.cpp` | Linux a ostatni Unixy: nacteni svazku CA systemu ze souboru (SSL_CERT_FILE, SSL_CERT_DIR, bezne cesty distribuci). | – | any | `isFile()`, `stat()`, `isDirectory()`, `environment()`, `addFile()`, `addDirectory()`, `systemRoots()`, `cache_lock()` |
| `src/crypto/system_trust_macos.cpp` | macOS: overeni retezu certifikatu serveru ulozistem duvery systemu (Security.framework, politika SSL). | – | any | `Owned`, `textOf()`, `verifyChainWithSystem()`, `certificates()`, `policy()`, `makeError()` |
| `src/crypto/system_trust_windows.cpp` | Windows: overeni retezu certifikatu serveru ulozistem duvery systemu (CryptoAPI, politika SSL). | – | any | `wideOf()`, `wide()`, `policyErrorText()`, `StoreCloser`, `CertificateCloser`, `ChainCloser`, `verifyChainWithSystem()`, `okStatus()` |
| `src/crypto/tls_client.cpp` | Klient TLS nad mbedTLS: neblokujici handshake, cteni a zapis pres port ByteStream, overeni certifikatu serveru. | – | any | `hexCode()`, `verifyFlagsText()`, `randomCallback()`, `noRootsCallback()`, `TlsTrust::testRoot()`, `TlsClient`, `sendCallback()`, `receiveCallback()`, `verifyCallback()`, `fail()`, `TlsClient::create()`, `TlsClient::handshake()`, `TlsClient::read()`, `TlsClient::write()`, `TlsClient::closeNotify()`, `TlsClient::hasBufferedData()`, `TlsClient::protocolVersion()`, `TlsClient::cipherSuite()` |
| `src/crypto/tls_internal.h` | Vnitrni typy klienta TLS: rozebrane koreny duvery (mbedTLS) a overeni retezu ulozistem systemu. | core | any | `TlsTrust`, `verifyChainWithSystem()`, `systemRoots()` |
| `src/crypto/x25519.cpp` | X25519 nad PSA Crypto: par klicu a sdilene tajemstvi s odmitnutim nuloveho vysledku. | – | any | `exportPublicKey()`, `x25519GenerateKeyPair()`, `x25519KeyPairFromPrivateKey()`, `x25519SharedSecret()`, `secret()` |
