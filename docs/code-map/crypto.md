# Mapa kódu – ithaca-lib: `crypto`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_aead_h["<b>aead.h</b><br/>AeadAlgorithm"]:::c52
        n_include_ithaca_crypto_aead_pages_h["<b>aead_pages.h</b><br/>deriveAeadSubkey()"]:::c52
        n_include_ithaca_crypto_argon2_h["<b>argon2.h</b><br/>Argon2Params<br/>validateArgon2Params()"]:::c52
        n_include_ithaca_crypto_blake2b_h["<b>blake2b.h</b><br/>blake2b()<br/>blake2bKeyed()"]:::c52
        n_include_ithaca_crypto_c_device_keys_h["<b>c_device_keys.h</b>"]:::c52
        n_include_ithaca_crypto_device_keys_h["<b>device_keys.h</b><br/>DeviceKeys<br/>sign()<br/>signingPublicKey()<br/>agree()<br/>keyAgreementPublicKey()<br/>deleteStoredKeys()<br/>rotateStoredKeys()"]:::c52
        n_include_ithaca_crypto_hash_h["<b>hash.h</b><br/>sha256()<br/>hmacSha256()<br/>hkdfSha256()<br/>hkdfSha256Extract()<br/>hkdfSha256Expand()<br/>hmacSha1()<br/>hmacSha512()<br/>Sha256Stream<br/>… +3"]:::c52
        n_include_ithaca_crypto_p256_h["<b>p256.h</b><br/>P256KeyPair<br/>p256GenerateKeyPair()<br/>p256KeyPairFromPrivateKey()<br/>p256ParsePublicKey()<br/>p256Sign()<br/>p256NormalizeLowS()<br/>p256DerToRaw64LowS()<br/>p256Verify()<br/>… +1"]:::c52
        n_include_ithaca_crypto_pbkdf2_h["<b>pbkdf2.h</b>"]:::c52
        n_include_ithaca_crypto_random_h["<b>random.h</b><br/>randomBytes()<br/>randomSecret()"]:::c52
        n_include_ithaca_crypto_secret_bytes_h["<b>secret_bytes.h</b><br/>secureZero()<br/>constantTimeEqual()<br/>SecretBytes<br/>SecretBytes()<br/>clone()<br/>wipe()"]:::c52
        n_include_ithaca_crypto_software_device_keys_h["<b>software_device_keys.h</b><br/>SoftwareDeviceKeys<br/>generate()<br/>fromSeed()<br/>fromSerialized()<br/>serializeForTests()<br/>sign()<br/>signingPublicKey()<br/>agree()<br/>… +1"]:::c52
        n_include_ithaca_crypto_tls_h["<b>tls.h</b><br/>StreamStatus<br/>StreamResult<br/>ByteStream<br/>send()<br/>receive()<br/>TlsTrust<br/>system()<br/>testRoot()<br/>… +16"]:::c52
        n_include_ithaca_crypto_x25519_h["<b>x25519.h</b><br/>X25519KeyPair<br/>x25519GenerateKeyPair()<br/>x25519KeyPairFromPrivateKey()<br/>x25519SharedSecret()"]:::c52
        n_src_crypto_aead_cpp["<b>aead.cpp</b><br/>AeadParameters<br/>parametersOf()<br/>checkSizes()<br/>okStatus()<br/>output()"]:::c52
        n_src_crypto_aead_pages_cpp["<b>aead_pages.cpp</b><br/>appendBe64()<br/>buildPageAad()<br/>buildChunkAad()<br/>wipeSpan()<br/>deriveAeadSubkey()<br/>info()<br/>okStatus()<br/>aeadSeal()<br/>… +2"]:::c52
        n_src_crypto_argon2_cpp["<b>argon2.cpp</b><br/>writablePointer()<br/>okStatus()<br/>output()<br/>validateArgon2Params()<br/>validate()<br/>derive()"]:::c52
        n_src_crypto_blake2b_cpp["<b>blake2b.cpp</b><br/>blake2b()<br/>blake2bKeyed()<br/>output()"]:::c52
        n_src_crypto_ca_directory_cpp["<b>ca_directory.cpp</b><br/>isRegularFile()<br/>stat()<br/>ParsedFile<br/>ParsedFile()<br/>sameDer()<br/>isRemoved()<br/>addCaDirectory()"]:::c52
        n_src_crypto_callback_device_keys_cpp["<b>callback_device_keys.cpp</b><br/>CallbackDeviceKeys<br/>create()<br/>sign()<br/>agree()<br/>deleteStoredKeys()"]:::c52
        n_src_crypto_hash_cpp["<b>hash.cpp</b><br/>output()<br/>sha256()<br/>hmacSha256()<br/>hkdfSha256()<br/>deriveBytes()<br/>hkdfSha256Extract()<br/>hkdfSha256Expand()<br/>hmacSha1()<br/>… +7"]:::c52
        n_src_crypto_mbedtls_ithaca_mbedtls_config_h["<b>ithaca_mbedtls_config.h</b>"]:::c52
        n_src_crypto_mbedtls_ithaca_mbedtls_threading_c["<b>ithaca_mbedtls_threading.c</b><br/>ithaca_mutex_init()<br/>ithaca_mutex_free()<br/>ithaca_mutex_lock()<br/>ithaca_mutex_unlock()<br/>ithaca_threading_once()<br/>ithaca_mbedtls_threading_setup()"]:::c52
        n_src_crypto_mbedtls_ithaca_mbedtls_threading_h["<b>ithaca_mbedtls_threading.h</b><br/>ithaca_mbedtls_threading_setup()"]:::c52
        n_src_crypto_mbedtls_threading_alt_h["<b>threading_alt.h</b>"]:::c52
        n_src_crypto_p256_cpp["<b>p256.cpp</b><br/>isZero32()<br/>lessThan32()<br/>parseDerScalar32()<br/>hasUncompressedShape()<br/>detail::importKey()<br/>exportPublicKey()<br/>p256GenerateKeyPair()<br/>p256KeyPairFromPrivateKey()<br/>… +8"]:::c52
        n_src_crypto_pbkdf2_cpp["<b>pbkdf2.cpp</b><br/>output()<br/>derivePbkdf2()"]:::c52
        n_src_crypto_psa_support_cpp["<b>psa_support.cpp</b><br/>psaMutex()<br/>psaError()<br/>makeError()<br/>psa_import_key()<br/>inputPointer()"]:::c52
        n_src_crypto_psa_support_h["<b>psa_support.h</b><br/>PsaSession<br/>psaError()<br/>PsaKey<br/>inputPointer()"]:::c52
        n_src_crypto_random_cpp["<b>random.cpp</b><br/>randomBytes()<br/>okStatus()<br/>randomSecret()<br/>secret()"]:::c52
        n_src_crypto_secret_bytes_cpp["<b>secret_bytes.cpp</b><br/>secureZero()<br/>constantTimeEqual()<br/>data_()<br/>SecretBytes::wipe()"]:::c52
        n_src_crypto_software_device_keys_cpp["<b>software_device_keys.cpp</b><br/>deriveKeyPair()<br/>info()<br/>makeError()<br/>SoftwareDeviceKeys::generate()<br/>SoftwareDeviceKeys::fromSeed()<br/>SoftwareDeviceKeys::fromSerialized()<br/>SoftwareDeviceKeys::serializeForTests()<br/>serialized()<br/>… +4"]:::c52
        n_src_crypto_system_trust_files_cpp["<b>system_trust_files.cpp</b><br/>removedDirectory()<br/>isFile()<br/>stat()<br/>isDirectory()<br/>environment()<br/>addFile()<br/>addDirectory()<br/>systemRoots()<br/>… +1"]:::c52
        n_src_crypto_system_trust_macos_cpp["<b>system_trust_macos.cpp</b><br/>Owned<br/>textOf()<br/>verifyChainWithSystem()<br/>certificates()<br/>policy()<br/>makeError()"]:::c52
        n_src_crypto_system_trust_windows_cpp["<b>system_trust_windows.cpp</b><br/>wideOf()<br/>wide()<br/>policyErrorText()<br/>StoreCloser<br/>CertificateCloser<br/>ChainCloser<br/>verifyChainWithSystem()<br/>okStatus()"]:::c52
        n_src_crypto_tls_client_cpp["<b>tls_client.cpp</b><br/>hexCode()<br/>verifyFlagsText()<br/>randomCallback()<br/>noRootsCallback()<br/>TlsTrust::testRoot()<br/>TlsClient<br/>sendCallback()<br/>receiveCallback()<br/>… +10"]:::c52
        n_src_crypto_tls_internal_h["<b>tls_internal.h</b><br/>TlsTrust<br/>verifyChainWithSystem()<br/>systemRoots()<br/>CaDirectoryCount<br/>addCaDirectory()"]:::c52
        n_src_crypto_x25519_cpp["<b>x25519.cpp</b><br/>exportPublicKey()<br/>x25519GenerateKeyPair()<br/>x25519KeyPairFromPrivateKey()<br/>x25519SharedSecret()<br/>secret()"]:::c52
    end
    subgraph n_sg_ap_tests["ap-tests"]
        n_tests_ap_support_ap_test_util_h["ap_test_util.h"]:::c2
    end
    subgraph n_sg_ap_c["ap_c"]
        n_include_ithaca_ap_ap_c_extension_h["ap_c_extension.h"]:::c3
        n_src_ap_c_api_ap_c_cpp["ap_c.cpp"]:::c3
        n_src_ap_c_api_ap_c_device_cpp["ap_c_device.cpp"]:::c3
        n_src_ap_c_api_ap_c_primitives_cpp["ap_c_primitives.cpp"]:::c3
    end
    subgraph n_sg_ap_c_tests["ap_c-tests"]
        n_tests_ap_c_api_header_order_check_c["header_order_check.c"]:::c4
        n_tests_ap_c_api_test_ap_c_cpp["test_ap_c.cpp"]:::c4
        n_tests_ap_c_api_test_ap_c_extension_cpp["test_ap_c_extension.cpp"]:::c4
    end
    subgraph n_sg_ap_connection["ap_connection"]
        n_include_ithaca_ap_connection_compat_h["compat.h"]:::c7
        n_include_ithaca_ap_connection_dns_pin_h["dns_pin.h"]:::c7
        n_src_ap_connection_dns_pin_cpp["dns_pin.cpp"]:::c7
    end
    subgraph n_sg_ap_connection_tests["ap_connection-tests"]
        n_tests_ap_connection_test_dns_pin_cpp["test_dns_pin.cpp"]:::c8
        n_tests_ap_network_network_test_util_h["network_test_util.h"]:::c8
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_control_client_h["control_client.h"]:::c9
        n_include_ithaca_ap_control_control_server_h["control_server.h"]:::c9
        n_include_ithaca_ap_control_device_session_h["device_session.h"]:::c9
        n_include_ithaca_ap_control_messages_h["messages.h"]:::c9
        n_src_ap_control_device_session_cpp["device_session.cpp"]:::c9
    end
    subgraph n_sg_ap_control_tests["ap_control-tests"]
        n_tests_ap_control_example_ap_control_cpp["example_ap_control.cpp"]:::c10
        n_tests_ap_control_test_client_cpp["test_client.cpp"]:::c10
        n_tests_ap_control_test_device_session_cpp["test_device_session.cpp"]:::c10
    end
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_device_h["device.h"]:::c11
        n_src_ap_device_direct_cpp["direct.cpp"]:::c11
        n_src_ap_device_punch_cpp["punch.cpp"]:::c11
    end
    subgraph n_sg_ap_device_tests["ap_device-tests"]
        n_tests_ap_device_test_device_cpp["test_device.cpp"]:::c12
        n_tests_ap_device_test_session_cpp["test_session.cpp"]:::c12
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_device_list_h["device_list.h"]:::c15
    end
    subgraph n_sg_ap_identity_tests["ap_identity-tests"]
        n_tests_ap_identity_example_ap_identity_cpp["example_ap_identity.cpp"]:::c16
        n_tests_ap_identity_test_device_list_cpp["test_device_list.cpp"]:::c16
    end
    subgraph n_sg_ap_local_web["ap_local_web"]
        n_src_ap_local_ui_http_server_cpp["http_server.cpp"]:::c18
        n_src_ap_local_ui_local_ui_cpp["local_ui.cpp"]:::c18
    end
    subgraph n_sg_ap_profile["ap_profile"]
        n_include_ithaca_ap_profile_profile_h["profile.h"]:::c19
        n_src_ap_profile_profile_cpp["profile.cpp"]:::c19
    end
    subgraph n_sg_ap_profile_tests["ap_profile-tests"]
        n_tests_ap_profile_test_profile_cpp["test_profile.cpp"]:::c20
    end
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_auth_frame_h["auth_frame.h"]:::c21
        n_include_ithaca_ap_secure_device_channel_h["device_channel.h"]:::c21
        n_include_ithaca_ap_secure_device_list_port_h["device_list_port.h"]:::c21
        n_include_ithaca_ap_secure_fingerprint_h["fingerprint.h"]:::c21
        n_include_ithaca_ap_secure_noise_h["noise.h"]:::c21
        n_include_ithaca_ap_secure_pairing_h["pairing.h"]:::c21
        n_include_ithaca_ap_secure_random_source_h["random_source.h"]:::c21
        n_include_ithaca_ap_secure_relay_channel_h["relay_channel.h"]:::c21
        n_include_ithaca_ap_secure_seal_h["seal.h"]:::c21
        n_include_ithaca_ap_secure_secret_wrap_h["secret_wrap.h"]:::c21
        n_include_ithaca_ap_secure_signatures_h["signatures.h"]:::c21
        n_include_ithaca_ap_secure_types_h["types.h"]:::c21
        n_src_ap_secure_channel_support_h["channel_support.h"]:::c21
        n_src_ap_secure_noise_cpp["noise.cpp"]:::c21
        n_src_ap_secure_random_source_cpp["random_source.cpp"]:::c21
        n_src_ap_secure_seal_cpp["seal.cpp"]:::c21
        n_src_ap_secure_secret_wrap_cpp["secret_wrap.cpp"]:::c21
    end
    subgraph n_sg_ap_secure_tests["ap_secure-tests"]
        n_tests_ap_secure_example_ap_secure_cpp["example_ap_secure.cpp"]:::c22
        n_tests_ap_secure_test_account_signatures_cpp["test_account_signatures.cpp"]:::c22
        n_tests_ap_secure_test_fingerprint_cpp["test_fingerprint.cpp"]:::c22
        n_tests_ap_secure_test_primitives_vectors_cpp["test_primitives_vectors.cpp"]:::c22
        n_tests_ap_secure_test_relay_channel_cpp["test_relay_channel.cpp"]:::c22
        n_tests_ap_secure_test_seal_cpp["test_seal.cpp"]:::c22
        n_tests_ap_secure_test_secret_wrap_cpp["test_secret_wrap.cpp"]:::c22
    end
    subgraph n_sg_ap_testkit["ap_testkit"]
        n_include_ithaca_testkit_session_pair_h["session_pair.h"]:::c23
        n_src_ap_testkit_session_pair_cpp["session_pair.cpp"]:::c23
    end
    subgraph n_sg_ap_transport["ap_transport"]
        n_include_ithaca_ap_transport_link_runner_h["link_runner.h"]:::c24
        n_include_ithaca_ap_transport_noise_datagram_link_h["noise_datagram_link.h"]:::c24
        n_include_ithaca_ap_transport_transport_options_h["transport_options.h"]:::c24
        n_include_ithaca_ap_transport_udp_link_h["udp_link.h"]:::c24
        n_src_ap_transport_link_runner_cpp["link_runner.cpp"]:::c24
        n_src_ap_transport_noise_datagram_link_cpp["noise_datagram_link.cpp"]:::c24
        n_src_ap_transport_proxy_tunnel_cpp["proxy_tunnel.cpp"]:::c24
        n_src_ap_transport_proxy_tunnel_h["proxy_tunnel.h"]:::c24
        n_src_ap_transport_secure_socket_h["secure_socket.h"]:::c24
        n_src_ap_transport_udp_link_cpp["udp_link.cpp"]:::c24
        n_src_ap_transport_websocket_link_cpp["websocket_link.cpp"]:::c24
    end
    subgraph n_sg_ap_transport_tests["ap_transport-tests"]
        n_tests_ap_transport_test_udp_link_cpp["test_udp_link.cpp"]:::c25
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_c_buffer_h["c_buffer.h"]:::c50
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto_tests["crypto-tests"]
        n_tests_crypto_crypto_test_util_h["crypto_test_util.h"]:::c54
        n_tests_crypto_example_crypto_cpp["example_crypto.cpp"]:::c54
        n_tests_crypto_internal_ca_directory_cpp["internal_ca_directory.cpp"]:::c54
        n_tests_crypto_test_aead_cpp["test_aead.cpp"]:::c54
        n_tests_crypto_test_aead_pages_cpp["test_aead_pages.cpp"]:::c54
        n_tests_crypto_test_argon2_cpp["test_argon2.cpp"]:::c54
        n_tests_crypto_test_blake2b_cpp["test_blake2b.cpp"]:::c54
        n_tests_crypto_test_callback_device_keys_cpp["test_callback_device_keys.cpp"]:::c54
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
        n_src_crypto_platform_device_keys_cpp["device_keys.cpp"]:::c55
        n_src_crypto_platform_linux_store_cpp["linux_store.cpp"]:::c55
        n_src_crypto_platform_os_store_h["os_store.h"]:::c55
        n_src_crypto_platform_os_store_macos_cpp["os_store_macos.cpp"]:::c55
        n_src_crypto_platform_os_store_windows_cpp["os_store_windows.cpp"]:::c55
        n_src_crypto_platform_secret_file_posix_cpp["secret_file_posix.cpp"]:::c55
        n_src_crypto_platform_secret_file_posix_h["secret_file_posix.h"]:::c55
        n_src_crypto_platform_secret_service_h["secret_service.h"]:::c55
        n_src_crypto_platform_secret_store_cpp["secret_store.cpp"]:::c55
    end
    subgraph n_sg_crypto_platform_tests["crypto_platform-tests"]
        n_tests_crypto_platform_os_keystore_test_device_keys_cpp["test_device_keys.cpp"]:::c56
    end
    subgraph n_sg_examples["examples"]
        n_examples_ap_probe_main_cpp["main.cpp"]:::c57
    end
    n_examples_ap_probe_main_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_include_ithaca_ap_ap_c_extension_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_connection_compat_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_connection_dns_pin_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_identity_device_list_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_ap_identity_device_list_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_secure_auth_frame_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_secure_device_list_port_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_fingerprint_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_fingerprint_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_secure_noise_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_secure_noise_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_secure_pairing_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_random_source_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_crypto_aead_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_secure_secret_wrap_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_secure_secret_wrap_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_secret_wrap_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_secure_signatures_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_secure_signatures_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_types_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_ap_secure_types_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_transport_link_runner_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_transport_noise_datagram_link_h --> n_include_ithaca_crypto_aead_h
    n_include_ithaca_ap_transport_noise_datagram_link_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_transport_transport_options_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_transport_transport_options_h --> n_include_ithaca_crypto_tls_h
    n_include_ithaca_ap_transport_udp_link_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_aead_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_aead_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_aead_pages_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_aead_pages_h --> n_include_ithaca_crypto_aead_h
    n_include_ithaca_crypto_aead_pages_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_argon2_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_argon2_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_blake2b_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_blake2b_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_c_device_keys_h --> n_include_ithaca_core_c_buffer_h
    n_include_ithaca_crypto_c_device_keys_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_c_device_keys_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_crypto_device_keys_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_device_keys_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_crypto_device_keys_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_hash_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_hash_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_p256_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_p256_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_pbkdf2_h --> n_include_ithaca_core_result_h
    n_include_ithaca_crypto_pbkdf2_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_platform_device_keys_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_crypto_platform_device_keys_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_crypto_platform_device_keys_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_crypto_platform_secret_store_h --> n_include_ithaca_crypto_secret_bytes_h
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
    n_include_ithaca_testkit_session_pair_h --> n_include_ithaca_crypto_device_keys_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_crypto_c_device_keys_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_crypto_p256_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_crypto_x25519_h
    n_src_ap_c_api_ap_c_device_cpp --> n_include_ithaca_crypto_c_device_keys_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_crypto_aead_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_crypto_aead_pages_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_crypto_argon2_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_crypto_blake2b_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_crypto_hash_h
    n_src_ap_c_api_ap_c_primitives_cpp --> n_include_ithaca_crypto_pbkdf2_h
    n_src_ap_connection_dns_pin_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_connection_dns_pin_cpp --> n_include_ithaca_crypto_tls_h
    n_src_ap_control_device_session_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_device_direct_cpp --> n_include_ithaca_crypto_random_h
    n_src_ap_device_direct_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_device_punch_cpp --> n_include_ithaca_crypto_random_h
    n_src_ap_local_ui_http_server_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_local_ui_local_ui_cpp --> n_include_ithaca_crypto_random_h
    n_src_ap_local_ui_local_ui_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_crypto_device_keys_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_crypto_x25519_h
    n_src_ap_secure_noise_cpp --> n_include_ithaca_crypto_aead_h
    n_src_ap_secure_noise_cpp --> n_include_ithaca_crypto_hash_h
    n_src_ap_secure_random_source_cpp --> n_include_ithaca_crypto_random_h
    n_src_ap_secure_seal_cpp --> n_include_ithaca_crypto_hash_h
    n_src_ap_secure_secret_wrap_cpp --> n_include_ithaca_crypto_aead_h
    n_src_ap_secure_secret_wrap_cpp --> n_include_ithaca_crypto_hash_h
    n_src_ap_testkit_session_pair_cpp --> n_include_ithaca_crypto_p256_h
    n_src_ap_testkit_session_pair_cpp --> n_include_ithaca_crypto_random_h
    n_src_ap_testkit_session_pair_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_src_ap_transport_link_runner_cpp --> n_include_ithaca_crypto_random_h
    n_src_ap_transport_noise_datagram_link_cpp --> n_include_ithaca_crypto_hash_h
    n_src_ap_transport_proxy_tunnel_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_transport_proxy_tunnel_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_transport_secure_socket_h --> n_include_ithaca_crypto_tls_h
    n_src_ap_transport_udp_link_cpp --> n_include_ithaca_crypto_hash_h
    n_src_ap_transport_udp_link_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_transport_websocket_link_cpp --> n_include_ithaca_crypto_random_h
    n_src_crypto_aead_cpp --> n_include_ithaca_crypto_aead_h
    n_src_crypto_aead_cpp --> n_src_crypto_psa_support_h
    n_src_crypto_aead_pages_cpp --> n_include_ithaca_crypto_aead_pages_h
    n_src_crypto_aead_pages_cpp --> n_include_ithaca_crypto_hash_h
    n_src_crypto_aead_pages_cpp --> n_include_ithaca_crypto_random_h
    n_src_crypto_argon2_cpp --> n_include_ithaca_crypto_argon2_h
    n_src_crypto_blake2b_cpp --> n_include_ithaca_crypto_blake2b_h
    n_src_crypto_ca_directory_cpp --> n_src_crypto_tls_internal_h
    n_src_crypto_callback_device_keys_cpp --> n_include_ithaca_crypto_c_device_keys_h
    n_src_crypto_callback_device_keys_cpp --> n_include_ithaca_crypto_p256_h
    n_src_crypto_callback_device_keys_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_crypto_hash_cpp --> n_include_ithaca_crypto_hash_h
    n_src_crypto_hash_cpp --> n_src_crypto_psa_support_h
    n_src_crypto_mbedtls_ithaca_mbedtls_threading_c --> n_src_crypto_mbedtls_ithaca_mbedtls_threading_h
    n_src_crypto_p256_cpp --> n_include_ithaca_crypto_p256_h
    n_src_crypto_p256_cpp --> n_src_crypto_psa_support_h
    n_src_crypto_pbkdf2_cpp --> n_include_ithaca_crypto_pbkdf2_h
    n_src_crypto_platform_device_keys_cpp --> n_include_ithaca_crypto_hash_h
    n_src_crypto_platform_linux_store_cpp --> n_include_ithaca_crypto_hash_h
    n_src_crypto_platform_linux_store_cpp --> n_include_ithaca_crypto_p256_h
    n_src_crypto_platform_linux_store_cpp --> n_include_ithaca_crypto_random_h
    n_src_crypto_platform_os_store_h --> n_include_ithaca_crypto_p256_h
    n_src_crypto_platform_os_store_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_crypto_platform_os_store_macos_cpp --> n_include_ithaca_crypto_p256_h
    n_src_crypto_platform_os_store_macos_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_src_crypto_platform_os_store_windows_cpp --> n_include_ithaca_crypto_hash_h
    n_src_crypto_platform_os_store_windows_cpp --> n_include_ithaca_crypto_random_h
    n_src_crypto_platform_secret_file_posix_cpp --> n_include_ithaca_crypto_random_h
    n_src_crypto_platform_secret_file_posix_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_crypto_platform_secret_service_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_crypto_platform_secret_store_cpp --> n_include_ithaca_crypto_hash_h
    n_src_crypto_platform_secret_store_cpp --> n_include_ithaca_crypto_random_h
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
    n_tests_ap_c_api_header_order_check_c --> n_include_ithaca_crypto_c_device_keys_h
    n_tests_ap_c_api_test_ap_c_cpp --> n_include_ithaca_crypto_c_device_keys_h
    n_tests_ap_c_api_test_ap_c_extension_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_connection_test_dns_pin_cpp --> n_include_ithaca_crypto_tls_h
    n_tests_ap_control_example_ap_control_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_control_example_ap_control_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_ap_control_test_client_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_control_test_device_session_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_device_test_session_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_identity_example_ap_identity_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_identity_example_ap_identity_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_identity_test_device_list_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_network_network_test_util_h --> n_include_ithaca_crypto_tls_h
    n_tests_ap_profile_test_profile_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_profile_test_profile_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_secure_example_ap_secure_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_secure_example_ap_secure_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_ap_secure_test_account_signatures_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_secure_test_fingerprint_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_secure_test_primitives_vectors_cpp --> n_include_ithaca_crypto_argon2_h
    n_tests_ap_secure_test_primitives_vectors_cpp --> n_include_ithaca_crypto_blake2b_h
    n_tests_ap_secure_test_primitives_vectors_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_ap_secure_test_seal_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_secure_test_secret_wrap_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_ap_support_ap_test_util_h --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_ap_support_ap_test_util_h --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_ap_transport_test_udp_link_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_crypto_test_util_h --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_aead_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_device_keys_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_random_h
    n_tests_crypto_example_crypto_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_crypto_internal_ca_directory_cpp --> n_src_crypto_psa_support_h
    n_tests_crypto_internal_ca_directory_cpp --> n_src_crypto_tls_internal_h
    n_tests_crypto_test_aead_cpp --> n_include_ithaca_crypto_aead_h
    n_tests_crypto_test_aead_pages_cpp --> n_include_ithaca_crypto_aead_h
    n_tests_crypto_test_aead_pages_cpp --> n_include_ithaca_crypto_aead_pages_h
    n_tests_crypto_test_aead_pages_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_argon2_cpp --> n_include_ithaca_crypto_argon2_h
    n_tests_crypto_test_blake2b_cpp --> n_include_ithaca_crypto_blake2b_h
    n_tests_crypto_test_callback_device_keys_cpp --> n_include_ithaca_crypto_c_device_keys_h
    n_tests_crypto_test_callback_device_keys_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_test_callback_device_keys_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_device_keys_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_test_device_keys_cpp --> n_include_ithaca_crypto_software_device_keys_h
    n_tests_crypto_test_hash_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_hmac_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_p256_cpp --> n_include_ithaca_crypto_p256_h
    n_tests_crypto_test_pbkdf2_cpp --> n_include_ithaca_crypto_pbkdf2_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_crypto_random_h
    n_tests_crypto_test_secret_bytes_cpp --> n_include_ithaca_crypto_secret_bytes_h
    n_tests_crypto_test_sha256_stream_cpp --> n_include_ithaca_crypto_hash_h
    n_tests_crypto_test_system_trust_cpp --> n_include_ithaca_crypto_tls_h
    n_tests_crypto_test_x25519_cpp --> n_include_ithaca_crypto_x25519_h
    n_tests_crypto_platform_os_keystore_test_device_keys_cpp --> n_include_ithaca_crypto_hash_h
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
| `include/ithaca/crypto/aead.h` | Overene sifrovani s pridruzenymi daty (AEAD): ChaCha20-Poly1305 (RFC 8439) a AES-256-GCM. | core | any | `AeadAlgorithm` |
| `include/ithaca/crypto/aead_pages.h` | Sans-I/O strankovy a chunkovany AEAD kodek pro blokova uloziste, bloby a zalohy: HKDF podklice, AAD vazba na domenu/roli/index a deterministicke odvozeni nonce. | core | any | `deriveAeadSubkey()` |
| `include/ithaca/crypto/argon2.h` | Argon2id (RFC 9106, verze 0x13): odvozeni klice z hesla nebo PINu s volitelnym tajemstvim a pridruzenymi daty. | core | worker | `Argon2Params`, `validateArgon2Params()` |
| `include/ithaca/crypto/blake2b.h` | BLAKE2b (RFC 7693): hash s volitelnou delkou vystupu 1-64 B, bez klice i s klicem (MAC). | core | any | `blake2b()`, `blake2bKeyed()` |
| `include/ithaca/crypto/c_device_keys.h` | C11 vtable ap_device_keys_callbacks a C++ tovarna makeCallbackDeviceKeys ve staticke knihovne ithaca::crypto (bez zavislosti na sdilene vrstve ap_c). | core | any | – |
| `include/ithaca/crypto/device_keys.h` | Port identity zarizeni DeviceKeys ("cip"): podpisovy a dohodovy klic P-256, soukrome klice nevychazeji. | core | any | `DeviceKeys`, `sign()`, `signingPublicKey()`, `agree()`, `keyAgreementPublicKey()`, `deleteStoredKeys()`, `rotateStoredKeys()` |
| `include/ithaca/crypto/hash.h` | SHA-256 (najednou i po castech), HMAC-SHA1/256/512 a HKDF-SHA256 (RFC 5869: cele, jen extract, jen expand). | core | any | `sha256()`, `hmacSha256()`, `hkdfSha256()`, `hkdfSha256Extract()`, `hkdfSha256Expand()`, `hmacSha1()`, `hmacSha512()`, `Sha256Stream`, `update()`, `finish()`, `reset()` |
| `include/ithaca/crypto/p256.h` | Krivka P-256: par klicu, deterministicky podpis ECDSA-SHA256 (r//s), overeni, ECDH, validace bodu. | core | any | `P256KeyPair`, `p256GenerateKeyPair()`, `p256KeyPairFromPrivateKey()`, `p256ParsePublicKey()`, `p256Sign()`, `p256NormalizeLowS()`, `p256DerToRaw64LowS()`, `p256Verify()`, `p256SharedSecret()` |
| `include/ithaca/crypto/pbkdf2.h` | Odvozeni klice z hesla PBKDF2-HMAC-SHA256 a PBKDF2-HMAC-SHA512 (RFC 8018 / RFC 6070). | core | any | – |
| `include/ithaca/crypto/random.h` | Kryptograficky bezpecna nahoda (CTR-DRBG nad entropii operacniho systemu). | core | any | `randomBytes()`, `randomSecret()` |
| `include/ithaca/crypto/secret_bytes.h` | Tajne bajty, ktere se pri zaniku vynuluji; bezpecne nulovani a porovnani v konstantnim case. | – | any | `secureZero()`, `constantTimeEqual()`, `SecretBytes`, `SecretBytes()`, `clone()`, `wipe()` |
| `include/ithaca/crypto/software_device_keys.h` | SoftwareDeviceKeys: softwarova implementace portu DeviceKeys s klici v pameti (testy, M1a). | core | any | `SoftwareDeviceKeys`, `generate()`, `fromSeed()`, `fromSerialized()`, `serializeForTests()`, `sign()`, `signingPublicKey()`, `agree()`, `keyAgreementPublicKey()` |
| `include/ithaca/crypto/tls.h` | Klient TLS 1.3 / 1.2 nad cizim proudem bajtu: handshake se SNI, overeni certifikatu ulozistem duvery systemu, sifrovane cteni a zapis. | core | any | `StreamStatus`, `StreamResult`, `ByteStream`, `send()`, `receive()`, `TlsTrust`, `system()`, `testRoot()`, `TlsStatus`, `TlsResult`, `TlsFailure`, `TlsClient`, `Config`, `create()`, `handshake()`, `read()`, `write()`, `closeNotify()`, `hasBufferedData()`, `failure()`, `error()`, `protocolVersion()`, `cipherSuite()`, `TlsClient()` |
| `include/ithaca/crypto/x25519.h` | X25519 (RFC 7748): par klicu a sdilene tajemstvi, s odmitnutim nuloveho vysledku. | core | any | `X25519KeyPair`, `x25519GenerateKeyPair()`, `x25519KeyPairFromPrivateKey()`, `x25519SharedSecret()` |
| `src/crypto/aead.cpp` | AEAD ChaCha20-Poly1305 a AES-256-GCM nad PSA Crypto (seal / open). | – | any | `AeadParameters`, `parametersOf()`, `checkSizes()`, `okStatus()`, `output()` |
| `src/crypto/aead_pages.cpp` | Implementace sans-I/O strankoveho a chunkovaneho AEAD kodeku (HKDF podklice, AAD a deterministicke nonce). | – | any | `appendBe64()`, `buildPageAad()`, `buildChunkAad()`, `wipeSpan()`, `deriveAeadSubkey()`, `info()`, `okStatus()`, `aeadSeal()`, `aeadOpen()`, `openAeadChunkWithNonce()` |
| `src/crypto/argon2.cpp` | Argon2id (RFC 9106) nad referencni implementaci Argon2 prelozenou bez vlaken. | – | worker | `writablePointer()`, `okStatus()`, `output()`, `validateArgon2Params()`, `validate()`, `derive()` |
| `src/crypto/blake2b.cpp` | BLAKE2b (RFC 7693) nad referencni implementaci z kodu Argon2. | – | any | `blake2b()`, `blake2bKeyed()`, `output()` |
| `src/crypto/ca_directory.cpp` | Nacteni slozky CA ve tvaru Androidu (<hash>.<n>, jeden certifikat na soubor) s vynechanim CA, ktere uzivatel vypnul (slozka cacerts-removed). | – | any (volajici drzi zamek komponenty - PsaSession) | `isRegularFile()`, `stat()`, `ParsedFile`, `ParsedFile()`, `sameDer()`, `isRemoved()`, `addCaDirectory()` |
| `src/crypto/callback_device_keys.cpp` | Implementace adapteru crypto::DeviceKeys nad C tabulkou ap_device_keys_callbacks. | – | any | `CallbackDeviceKeys`, `create()`, `sign()`, `agree()`, `deleteStoredKeys()` |
| `src/crypto/hash.cpp` | SHA-256 (i po castech), HMAC-SHA1/256/512 a HKDF-SHA256 nad PSA Crypto. | – | any | `output()`, `sha256()`, `hmacSha256()`, `hkdfSha256()`, `deriveBytes()`, `hkdfSha256Extract()`, `hkdfSha256Expand()`, `hmacSha1()`, `hmacSha512()`, `Sha256Stream`, `abortLocked()`, `Sha256Stream::update()`, `okStatus()`, `Sha256Stream::finish()`, `Sha256Stream::reset()` |
| `src/crypto/mbedtls/ithaca_mbedtls_config.h` | Konfigurace mbedTLS 3.6 pro ithaca-lib: jen moduly, ktere potrebuje komponenta crypto (PSA Crypto a klient TLS). | – | – | – |
| `src/crypto/mbedtls/ithaca_mbedtls_threading.c` | Zamky vlaken pro mbedTLS na Windows (SRWLOCK) a jejich jednorazove zapnuti; jen s doplnkem konfigurace od aplikace. | – | any | `ithaca_mutex_init()`, `ithaca_mutex_free()`, `ithaca_mutex_lock()`, `ithaca_mutex_unlock()`, `ithaca_threading_once()`, `ithaca_mbedtls_threading_setup()` |
| `src/crypto/mbedtls/ithaca_mbedtls_threading.h` | Zapnuti zamku vlaken mbedTLS (jen s doplnkem konfigurace od aplikace): jedno volani pred prvnim pouzitim mbedTLS. | – | any | `ithaca_mbedtls_threading_setup()` |
| `src/crypto/mbedtls/threading_alt.h` | Typ zamku mbedTLS pro MBEDTLS_THREADING_ALT (Windows, jen s doplnkem konfigurace od aplikace): misto pro jeden SRWLOCK. | – | – | – |
| `src/crypto/p256.cpp` | P-256 nad PSA Crypto: par klicu, deterministicky ECDSA-SHA256 (r//s), overeni, ECDH, validace bodu. | – | any | `isZero32()`, `lessThan32()`, `parseDerScalar32()`, `hasUncompressedShape()`, `detail::importKey()`, `exportPublicKey()`, `p256GenerateKeyPair()`, `p256KeyPairFromPrivateKey()`, `p256ParsePublicKey()`, `p256Sign()`, `p256NormalizeLowS()`, `p256DerToRaw64LowS()`, `p256Verify()`, `okStatus()`, `p256SharedSecret()`, `secret()` |
| `src/crypto/pbkdf2.cpp` | Implementace PBKDF2-HMAC-SHA256 a PBKDF2-HMAC-SHA512 nad mbedtls_pkcs5_pbkdf2_hmac_ext bez globalniho zamku PSA. | – | any | `output()`, `derivePbkdf2()` |
| `src/crypto/psa_support.cpp` | Zamek a inicializace PSA Crypto, prevod stavu PSA na ErrorCode, drzitel klice. | – | any | `psaMutex()`, `psaError()`, `makeError()`, `psa_import_key()`, `inputPointer()` |
| `src/crypto/psa_support.h` | Vnitrni pomocnici nad PSA Crypto: zamek s inicializaci, prevod chyb, drzitel klice. | core | any | `PsaSession`, `psaError()`, `PsaKey`, `inputPointer()` |
| `src/crypto/random.cpp` | Bezpecna nahoda z generatoru PSA Crypto (CTR-DRBG nad entropii systemu). | – | any | `randomBytes()`, `okStatus()`, `randomSecret()`, `secret()` |
| `src/crypto/secret_bytes.cpp` | SecretBytes, bezpecne nulovani a porovnani v konstantnim case (nad mbedTLS). | – | any | `secureZero()`, `constantTimeEqual()`, `data_()`, `SecretBytes::wipe()` |
| `src/crypto/software_device_keys.cpp` | SoftwareDeviceKeys: klice zarizeni v pameti - nahodne, ze semena nebo ze serializace (testy, M1a). | – | any | `deriveKeyPair()`, `info()`, `makeError()`, `SoftwareDeviceKeys::generate()`, `SoftwareDeviceKeys::fromSeed()`, `SoftwareDeviceKeys::fromSerialized()`, `SoftwareDeviceKeys::serializeForTests()`, `serialized()`, `SoftwareDeviceKeys::sign()`, `p256Sign()`, `SoftwareDeviceKeys::agree()`, `p256SharedSecret()` |
| `src/crypto/system_trust_files.cpp` | Linux, Android a ostatni Unixy: nacteni svazku CA systemu ze souboru (SSL_CERT_FILE, SSL_CERT_DIR, bezne cesty systemu). | – | any | `removedDirectory()`, `isFile()`, `stat()`, `isDirectory()`, `environment()`, `addFile()`, `addDirectory()`, `systemRoots()`, `cache_lock()` |
| `src/crypto/system_trust_macos.cpp` | macOS: overeni retezu certifikatu serveru ulozistem duvery systemu (Security.framework, politika SSL). | – | any | `Owned`, `textOf()`, `verifyChainWithSystem()`, `certificates()`, `policy()`, `makeError()` |
| `src/crypto/system_trust_windows.cpp` | Windows: overeni retezu certifikatu serveru ulozistem duvery systemu (CryptoAPI, politika SSL). | – | any | `wideOf()`, `wide()`, `policyErrorText()`, `StoreCloser`, `CertificateCloser`, `ChainCloser`, `verifyChainWithSystem()`, `okStatus()` |
| `src/crypto/tls_client.cpp` | Klient TLS nad mbedTLS: neblokujici handshake, cteni a zapis pres port ByteStream, overeni certifikatu serveru. | – | any | `hexCode()`, `verifyFlagsText()`, `randomCallback()`, `noRootsCallback()`, `TlsTrust::testRoot()`, `TlsClient`, `sendCallback()`, `receiveCallback()`, `verifyCallback()`, `fail()`, `TlsClient::create()`, `TlsClient::handshake()`, `TlsClient::read()`, `TlsClient::write()`, `TlsClient::closeNotify()`, `TlsClient::hasBufferedData()`, `TlsClient::protocolVersion()`, `TlsClient::cipherSuite()` |
| `src/crypto/tls_internal.h` | Vnitrni typy klienta TLS: rozebrane koreny duvery (mbedTLS) a overeni retezu ulozistem systemu. | core | any | `TlsTrust`, `verifyChainWithSystem()`, `systemRoots()`, `CaDirectoryCount`, `addCaDirectory()` |
| `src/crypto/x25519.cpp` | X25519 nad PSA Crypto: par klicu a sdilene tajemstvi s odmitnutim nuloveho vysledku. | – | any | `exportPublicKey()`, `x25519GenerateKeyPair()`, `x25519KeyPairFromPrivateKey()`, `x25519SharedSecret()`, `secret()` |
