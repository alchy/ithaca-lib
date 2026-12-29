# Mapa kódu – ithaca-lib: `ap_secure`

Uzel je soubor s výčtem funkcí a typů; šipka vede od souboru, který používá, k souboru, který používá.
Soubory jiných komponent jsou v čárkovaných rámečcích jen jménem.

```mermaid
flowchart LR
    subgraph n_sg_ap_secure["ap_secure"]
        n_include_ithaca_ap_secure_auth_frame_h["<b>auth_frame.h</b><br/>AuthFrame<br/>validProtocolVersions()<br/>encodeAuthFrame()<br/>decodeAuthFrame()<br/>AuthFrameExpectation<br/>AuthFrameVerdict<br/>checkAuthFrame()<br/>ListState<br/>… +2"]:::c21
        n_include_ithaca_ap_secure_device_channel_h["<b>device_channel.h</b><br/>DeviceChannel<br/>Config<br/>create()<br/>receive()<br/>send()<br/>takeOutput()<br/>takeReceived()<br/>checkTimeout()<br/>… +10"]:::c21
        n_include_ithaca_ap_secure_device_list_port_h["<b>device_list_port.h</b><br/>DeviceListPort<br/>listState()<br/>signedDeviceList()<br/>acceptPeerList()<br/>isMember()"]:::c21
        n_include_ithaca_ap_secure_fingerprint_h["<b>fingerprint.h</b><br/>deviceIdOf()<br/>userKeyFingerprint()<br/>serviceKeyFingerprint()<br/>pairingCode()<br/>fingerprintDisplay()<br/>fingerprintHex()<br/>fingerprintShort()"]:::c21
        n_include_ithaca_ap_secure_frame_h["<b>frame.h</b><br/>encodeFrame()<br/>FrameAssembler<br/>append()<br/>appendChecked()<br/>next()<br/>clear()<br/>FrameCipher<br/>FrameCipher()<br/>… +5"]:::c21
        n_include_ithaca_ap_secure_noise_h["<b>noise.h</b><br/>NoiseCipher<br/>NoiseCipher()<br/>encrypt()<br/>decrypt()<br/>rekey()<br/>NoiseTransport<br/>NoiseHandshake<br/>Config<br/>… +10"]:::c21
        n_include_ithaca_ap_secure_pairing_h["<b>pairing.h</b><br/>pairingSasFromDigest()<br/>pairingSasDisplay()<br/>validPairingSas()<br/>PairingQr<br/>pairingQrTextFromTag()<br/>parsePairingQr()"]:::c21
        n_include_ithaca_ap_secure_random_source_h["<b>random_source.h</b><br/>RandomSource<br/>fill()<br/>systemRandomSource()<br/>QueuedRandomSource<br/>push()"]:::c21
        n_include_ithaca_ap_secure_relay_channel_h["<b>relay_channel.h</b><br/>RelayChannelClient<br/>Config<br/>create()<br/>receive()<br/>sendMessage()<br/>takeOutput()<br/>takeMessages()<br/>checkTimeout()<br/>… +6"]:::c21
        n_include_ithaca_ap_secure_seal_h["<b>seal.h</b><br/>openFromDevice()"]:::c21
        n_include_ithaca_ap_secure_secret_wrap_h["<b>secret_wrap.h</b>"]:::c21
        n_include_ithaca_ap_secure_signatures_h["<b>signatures.h</b><br/>handshakeSignatureInput()<br/>keyAgreementSignatureInput()<br/>signKeyAgreementKey()<br/>AddAccountBinding"]:::c21
        n_include_ithaca_ap_secure_types_h["<b>types.h</b><br/>handshakeRoleName()<br/>HandshakeFailure<br/>handshakeFailureName()<br/>ChannelState"]:::c21
        n_src_ap_secure_auth_frame_cpp["<b>auth_frame.cpp</b><br/>validProtocolVersions()<br/>encodeAuthFrame()<br/>codec::encodeCbor()<br/>decodeAuthFrame()<br/>checkAuthFrame()<br/>encodeListStateFrame()<br/>decodeListStateFrame()"]:::c21
        n_src_ap_secure_channel_support_h["<b>channel_support.h</b><br/>bytesOf()<br/>ByteView()<br/>prologue()<br/>ephemeralPrivateKey()<br/>key()<br/>encodeAuthFrame()"]:::c21
        n_src_ap_secure_device_channel_cpp["<b>device_channel.cpp</b><br/>DeviceChannel::create()<br/>channel()<br/>DeviceChannel::fail()<br/>makeError()<br/>DeviceChannel::queueFrame()<br/>okStatus()<br/>DeviceChannel::startTransport()<br/>queueFrame()<br/>… +11"]:::c21
        n_src_ap_secure_fingerprint_cpp["<b>fingerprint.cpp</b><br/>fingerprintOf()<br/>input()<br/>crypto::sha256()<br/>userKeyFingerprint()<br/>serviceKeyFingerprint()<br/>pairingCode()<br/>keys()<br/>fingerprintDisplay()<br/>… +1"]:::c21
        n_src_ap_secure_frame_cpp["<b>frame.cpp</b><br/>encodeFrame()<br/>FrameAssembler::append()<br/>FrameAssembler::appendChecked()<br/>okStatus()<br/>FrameAssembler::next()<br/>message()<br/>FrameAssembler::clear()<br/>FrameCipher::afterFrame()<br/>… +5"]:::c21
        n_src_ap_secure_noise_cpp["<b>noise.cpp</b><br/>nonceBytes()<br/>HkdfPair<br/>noiseHkdf()<br/>NoiseCipher::encrypt()<br/>NoiseCipher::decrypt()<br/>NoiseCipher::rekey()<br/>okStatus()<br/>NoiseHandshake::create()<br/>… +12"]:::c21
        n_src_ap_secure_pairing_cpp["<b>pairing.cpp</b><br/>Transcript<br/>add()<br/>upperHexBytes()<br/>Transcript()<br/>okStatus()<br/>pairingSasFromDigest()<br/>out()<br/>validPairingSas()<br/>… +5"]:::c21
        n_src_ap_secure_random_source_cpp["<b>random_source.cpp</b><br/>SystemRandomSource<br/>systemRandomSource()<br/>QueuedRandomSource::fill()<br/>okStatus()"]:::c21
        n_src_ap_secure_relay_channel_cpp["<b>relay_channel.cpp</b><br/>RelayChannelClient::create()<br/>channel()<br/>RelayChannelClient::fail()<br/>makeError()<br/>RelayChannelClient::finishHandshake()<br/>okStatus()<br/>RelayChannelClient::receive()<br/>RelayChannelClient::sendMessage()<br/>… +10"]:::c21
        n_src_ap_secure_seal_cpp["<b>seal.cpp</b><br/>appendPrefixed()<br/>info()<br/>sealKey()<br/>crypto::hkdfSha256()<br/>ephemeralKeyPair()<br/>makeError()<br/>openFromDevice()"]:::c21
        n_src_ap_secure_secret_wrap_cpp["<b>secret_wrap.cpp</b><br/>validPurpose()<br/>validUserId()<br/>appendPrefixed()<br/>bytesOf()<br/>ByteView()<br/>info()<br/>wrapKey()<br/>crypto::hkdfSha256()<br/>… +4"]:::c21
        n_src_ap_secure_signatures_cpp["<b>signatures.cpp</b><br/>appendBytes()<br/>appendPrefixed()<br/>validAccountRealm()<br/>validAccountUserId()<br/>checkAccount()<br/>okStatus()<br/>handshakeSignatureInput()<br/>keyAgreementSignatureInput()<br/>… +3"]:::c21
        n_src_ap_secure_types_cpp["<b>types.cpp</b><br/>handshakeRoleName()<br/>handshakeFailureName()"]:::c21
    end
    subgraph n_sg_ap_c["ap_c"]
        n_src_ap_c_api_ap_c_cpp["ap_c.cpp"]:::c3
        n_src_ap_c_api_ap_c_device_cpp["ap_c_device.cpp"]:::c3
        n_src_ap_c_api_c_api_support_h["c_api_support.h"]:::c3
    end
    subgraph n_sg_ap_codec["ap_codec"]
        n_include_ithaca_ap_codec_cbor_h["cbor.h"]:::c5
        n_include_ithaca_ap_codec_text_h["text.h"]:::c5
    end
    subgraph n_sg_ap_connection["ap_connection"]
        n_include_ithaca_ap_connection_dns_pin_h["dns_pin.h"]:::c7
        n_src_ap_connection_dns_pin_cpp["dns_pin.cpp"]:::c7
    end
    subgraph n_sg_ap_connection_tests["ap_connection-tests"]
        n_tests_ap_connection_test_dns_pin_cpp["test_dns_pin.cpp"]:::c8
    end
    subgraph n_sg_ap_control["ap_control"]
        n_include_ithaca_ap_control_control_client_h["control_client.h"]:::c9
        n_include_ithaca_ap_control_control_server_h["control_server.h"]:::c9
        n_include_ithaca_ap_control_device_session_h["device_session.h"]:::c9
        n_include_ithaca_ap_control_messages_h["messages.h"]:::c9
        n_src_ap_control_control_client_cpp["control_client.cpp"]:::c9
        n_src_ap_control_control_server_cpp["control_server.cpp"]:::c9
        n_src_ap_control_messages_cpp["messages.cpp"]:::c9
    end
    subgraph n_sg_ap_control_tests["ap_control-tests"]
        n_tests_ap_control_control_client_test_access_h["control_client_test_access.h"]:::c10
        n_tests_ap_control_control_test_relay_h["control_test_relay.h"]:::c10
        n_tests_ap_control_test_client_cpp["test_client.cpp"]:::c10
        n_tests_ap_control_test_device_session_cpp["test_device_session.cpp"]:::c10
        n_tests_ap_control_test_flows_cpp["test_flows.cpp"]:::c10
        n_tests_ap_control_test_flows_v2_cpp["test_flows_v2.cpp"]:::c10
        n_tests_ap_control_test_flows_v4_cpp["test_flows_v4.cpp"]:::c10
        n_tests_ap_control_test_server_cpp["test_server.cpp"]:::c10
    end
    subgraph n_sg_ap_device["ap_device"]
        n_include_ithaca_ap_device_device_h["device.h"]:::c11
        n_src_ap_device_device_cpp["device.cpp"]:::c11
    end
    subgraph n_sg_ap_device_tests["ap_device-tests"]
        n_tests_ap_device_test_device_cpp["test_device.cpp"]:::c12
        n_tests_ap_device_test_session_cpp["test_session.cpp"]:::c12
    end
    subgraph n_sg_ap_events["ap_events"]
        n_include_ithaca_ap_events_event_h["event.h"]:::c13
    end
    subgraph n_sg_ap_identity["ap_identity"]
        n_include_ithaca_ap_identity_device_list_h["device_list.h"]:::c15
        n_include_ithaca_ap_identity_device_list_keeper_h["device_list_keeper.h"]:::c15
        n_src_ap_identity_device_list_cpp["device_list.cpp"]:::c15
    end
    subgraph n_sg_ap_identity_tests["ap_identity-tests"]
        n_tests_ap_identity_example_ap_identity_cpp["example_ap_identity.cpp"]:::c16
        n_tests_ap_identity_test_device_list_cpp["test_device_list.cpp"]:::c16
    end
    subgraph n_sg_ap_profile["ap_profile"]
        n_include_ithaca_ap_profile_profile_h["profile.h"]:::c19
        n_src_ap_profile_profile_cpp["profile.cpp"]:::c19
    end
    subgraph n_sg_ap_profile_tests["ap_profile-tests"]
        n_tests_ap_profile_test_profile_cpp["test_profile.cpp"]:::c20
    end
    subgraph n_sg_ap_secure_tests["ap_secure-tests"]
        n_tests_ap_secure_example_ap_secure_cpp["example_ap_secure.cpp"]:::c22
        n_tests_ap_secure_test_account_signatures_cpp["test_account_signatures.cpp"]:::c22
        n_tests_ap_secure_test_auth_frame_cpp["test_auth_frame.cpp"]:::c22
        n_tests_ap_secure_test_device_channel_cpp["test_device_channel.cpp"]:::c22
        n_tests_ap_secure_test_fingerprint_cpp["test_fingerprint.cpp"]:::c22
        n_tests_ap_secure_test_frame_cpp["test_frame.cpp"]:::c22
        n_tests_ap_secure_test_noise_cpp["test_noise.cpp"]:::c22
        n_tests_ap_secure_test_pairing_cpp["test_pairing.cpp"]:::c22
        n_tests_ap_secure_test_relay_channel_cpp["test_relay_channel.cpp"]:::c22
        n_tests_ap_secure_test_seal_cpp["test_seal.cpp"]:::c22
        n_tests_ap_secure_test_secret_wrap_cpp["test_secret_wrap.cpp"]:::c22
    end
    subgraph n_sg_ap_testkit["ap_testkit"]
        n_src_ap_testkit_session_pair_cpp["session_pair.cpp"]:::c23
    end
    subgraph n_sg_core["core"]
        n_include_ithaca_core_result_h["result.h"]:::c50
    end
    subgraph n_sg_crypto["crypto"]
        n_include_ithaca_crypto_aead_h["aead.h"]:::c52
        n_include_ithaca_crypto_device_keys_h["device_keys.h"]:::c52
        n_include_ithaca_crypto_hash_h["hash.h"]:::c52
        n_include_ithaca_crypto_p256_h["p256.h"]:::c52
        n_include_ithaca_crypto_random_h["random.h"]:::c52
        n_include_ithaca_crypto_secret_bytes_h["secret_bytes.h"]:::c52
        n_include_ithaca_crypto_x25519_h["x25519.h"]:::c52
    end
    subgraph n_sg_examples["examples"]
        n_examples_ap_probe_main_cpp["main.cpp"]:::c57
    end
    subgraph n_sg_log["log"]
        n_include_ithaca_log_log_h["log.h"]:::c71
    end
    n_examples_ap_probe_main_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_include_ithaca_ap_connection_dns_pin_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_secure_pairing_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_secure_random_source_h
    n_include_ithaca_ap_control_control_client_h --> n_include_ithaca_ap_secure_relay_channel_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_ap_secure_pairing_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_ap_secure_random_source_h
    n_include_ithaca_ap_control_control_server_h --> n_include_ithaca_ap_secure_relay_channel_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_ap_secure_device_channel_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_ap_secure_random_source_h
    n_include_ithaca_ap_control_device_session_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_ap_secure_pairing_h
    n_include_ithaca_ap_control_messages_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_device_device_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_identity_device_list_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_identity_device_list_keeper_h --> n_include_ithaca_ap_secure_device_list_port_h
    n_include_ithaca_ap_profile_profile_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_auth_frame_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_auth_frame_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_auth_frame_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_ap_secure_auth_frame_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_ap_secure_device_list_port_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_ap_secure_frame_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_ap_secure_noise_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_ap_secure_random_source_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_secure_device_channel_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_secure_device_list_port_h --> n_include_ithaca_ap_secure_auth_frame_h
    n_include_ithaca_ap_secure_device_list_port_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_device_list_port_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_fingerprint_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_fingerprint_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_fingerprint_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_fingerprint_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_secure_frame_h --> n_include_ithaca_ap_secure_noise_h
    n_include_ithaca_ap_secure_frame_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_frame_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_noise_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_noise_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_noise_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_secure_noise_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_secure_pairing_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_pairing_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_pairing_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_random_source_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_random_source_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_ap_secure_frame_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_ap_secure_noise_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_ap_secure_random_source_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_crypto_x25519_h
    n_include_ithaca_ap_secure_relay_channel_h --> n_include_ithaca_log_log_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_ap_secure_random_source_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_crypto_aead_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_seal_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_secure_secret_wrap_h --> n_include_ithaca_ap_secure_random_source_h
    n_include_ithaca_ap_secure_secret_wrap_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_secret_wrap_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_secret_wrap_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_secure_secret_wrap_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_secret_wrap_h --> n_include_ithaca_crypto_secret_bytes_h
    n_include_ithaca_ap_secure_signatures_h --> n_include_ithaca_ap_secure_pairing_h
    n_include_ithaca_ap_secure_signatures_h --> n_include_ithaca_ap_secure_types_h
    n_include_ithaca_ap_secure_signatures_h --> n_include_ithaca_core_result_h
    n_include_ithaca_ap_secure_signatures_h --> n_include_ithaca_crypto_device_keys_h
    n_include_ithaca_ap_secure_signatures_h --> n_include_ithaca_crypto_p256_h
    n_include_ithaca_ap_secure_types_h --> n_include_ithaca_crypto_hash_h
    n_include_ithaca_ap_secure_types_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_secure_random_source_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_secure_seal_h
    n_src_ap_c_api_ap_c_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_c_api_ap_c_device_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_c_api_c_api_support_h --> n_include_ithaca_ap_secure_random_source_h
    n_src_ap_connection_dns_pin_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_control_control_client_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_control_control_client_cpp --> n_include_ithaca_ap_secure_seal_h
    n_src_ap_control_control_client_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_src_ap_control_control_client_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_control_control_server_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_src_ap_control_control_server_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_control_control_server_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_control_messages_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_src_ap_control_messages_cpp --> n_include_ithaca_ap_secure_seal_h
    n_src_ap_control_messages_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_secure_seal_h
    n_src_ap_device_device_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_identity_device_list_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_identity_device_list_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_profile_profile_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_secure_auth_frame_cpp --> n_include_ithaca_ap_codec_cbor_h
    n_src_ap_secure_auth_frame_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_src_ap_secure_auth_frame_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_secure_auth_frame_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_ap_secure_auth_frame_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_ap_secure_random_source_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_ap_secure_types_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_core_result_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_crypto_device_keys_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_crypto_secret_bytes_h
    n_src_ap_secure_channel_support_h --> n_include_ithaca_crypto_x25519_h
    n_src_ap_secure_device_channel_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_secure_device_channel_cpp --> n_include_ithaca_ap_secure_device_channel_h
    n_src_ap_secure_device_channel_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_secure_device_channel_cpp --> n_src_ap_secure_channel_support_h
    n_src_ap_secure_fingerprint_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_secure_fingerprint_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_secure_frame_cpp --> n_include_ithaca_ap_secure_frame_h
    n_src_ap_secure_noise_cpp --> n_include_ithaca_ap_secure_noise_h
    n_src_ap_secure_noise_cpp --> n_include_ithaca_crypto_aead_h
    n_src_ap_secure_noise_cpp --> n_include_ithaca_crypto_hash_h
    n_src_ap_secure_pairing_cpp --> n_include_ithaca_ap_codec_text_h
    n_src_ap_secure_pairing_cpp --> n_include_ithaca_ap_secure_pairing_h
    n_src_ap_secure_random_source_cpp --> n_include_ithaca_ap_secure_random_source_h
    n_src_ap_secure_random_source_cpp --> n_include_ithaca_crypto_random_h
    n_src_ap_secure_relay_channel_cpp --> n_include_ithaca_ap_events_event_h
    n_src_ap_secure_relay_channel_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_src_ap_secure_relay_channel_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_secure_relay_channel_cpp --> n_include_ithaca_ap_secure_relay_channel_h
    n_src_ap_secure_relay_channel_cpp --> n_src_ap_secure_channel_support_h
    n_src_ap_secure_seal_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_secure_seal_cpp --> n_include_ithaca_ap_secure_seal_h
    n_src_ap_secure_seal_cpp --> n_include_ithaca_crypto_hash_h
    n_src_ap_secure_secret_wrap_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_secure_secret_wrap_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_src_ap_secure_secret_wrap_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_secure_secret_wrap_cpp --> n_include_ithaca_crypto_aead_h
    n_src_ap_secure_secret_wrap_cpp --> n_include_ithaca_crypto_hash_h
    n_src_ap_secure_signatures_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_secure_signatures_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_src_ap_secure_types_cpp --> n_include_ithaca_ap_secure_types_h
    n_src_ap_testkit_session_pair_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_src_ap_testkit_session_pair_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_connection_test_dns_pin_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_control_control_client_test_access_h --> n_include_ithaca_ap_secure_pairing_h
    n_tests_ap_control_control_test_relay_h --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_control_test_client_cpp --> n_include_ithaca_ap_secure_relay_channel_h
    n_tests_ap_control_test_client_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_control_test_client_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_control_test_device_session_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_control_test_flows_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_control_test_flows_v2_cpp --> n_include_ithaca_ap_secure_pairing_h
    n_tests_ap_control_test_flows_v2_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_control_test_flows_v4_cpp --> n_include_ithaca_ap_secure_pairing_h
    n_tests_ap_control_test_flows_v4_cpp --> n_include_ithaca_ap_secure_seal_h
    n_tests_ap_control_test_flows_v4_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_control_test_flows_v4_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_control_test_server_cpp --> n_include_ithaca_ap_secure_pairing_h
    n_tests_ap_control_test_server_cpp --> n_include_ithaca_ap_secure_relay_channel_h
    n_tests_ap_control_test_server_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_control_test_server_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_secure_seal_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_device_test_device_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_device_test_session_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_identity_example_ap_identity_cpp --> n_include_ithaca_ap_secure_device_channel_h
    n_tests_ap_identity_example_ap_identity_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_identity_example_ap_identity_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_identity_test_device_list_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_identity_test_device_list_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_profile_test_profile_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_profile_test_profile_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_profile_test_profile_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_example_ap_secure_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_secure_example_ap_secure_cpp --> n_include_ithaca_ap_secure_relay_channel_h
    n_tests_ap_secure_test_account_signatures_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_test_auth_frame_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_tests_ap_secure_test_auth_frame_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_secure_test_auth_frame_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_secure_device_channel_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_secure_frame_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_secure_noise_h
    n_tests_ap_secure_test_device_channel_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_test_fingerprint_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_secure_test_fingerprint_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_test_frame_cpp --> n_include_ithaca_ap_secure_frame_h
    n_tests_ap_secure_test_noise_cpp --> n_include_ithaca_ap_secure_frame_h
    n_tests_ap_secure_test_noise_cpp --> n_include_ithaca_ap_secure_noise_h
    n_tests_ap_secure_test_pairing_cpp --> n_include_ithaca_ap_secure_pairing_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_ap_secure_auth_frame_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_ap_secure_frame_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_ap_secure_noise_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_ap_secure_relay_channel_h
    n_tests_ap_secure_test_relay_channel_cpp --> n_include_ithaca_ap_secure_signatures_h
    n_tests_ap_secure_test_seal_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_secure_test_seal_cpp --> n_include_ithaca_ap_secure_seal_h
    n_tests_ap_secure_test_secret_wrap_cpp --> n_include_ithaca_ap_secure_fingerprint_h
    n_tests_ap_secure_test_secret_wrap_cpp --> n_include_ithaca_ap_secure_secret_wrap_h
    n_tests_ap_secure_test_secret_wrap_cpp --> n_include_ithaca_ap_secure_signatures_h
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
| `include/ithaca/ap/secure/auth_frame.h` | Overovaci ramec {signing_key, signature, protocol_versions}, jeho kontroly v zavaznem poradi a ramec stavu seznamu. | core, crypto | any | `AuthFrame`, `validProtocolVersions()`, `encodeAuthFrame()`, `decodeAuthFrame()`, `AuthFrameExpectation`, `AuthFrameVerdict`, `checkAuthFrame()`, `ListState`, `encodeListStateFrame()`, `decodeListStateFrame()` |
| `include/ithaca/ap/secure/device_channel.h` | ap obal (Noise NN + podpisy cipem obou stran): stavovy automat sifry od konce ke konci mezi dvema zarizenimi, bez I/O. | core, crypto, log | any | `DeviceChannel`, `Config`, `create()`, `receive()`, `send()`, `takeOutput()`, `takeReceived()`, `checkTimeout()`, `transportClosed()`, `close()`, `fail()`, `startTransport()`, `handleMessage()`, `handleAuthFrame()`, `handleListState()`, `handlePeerList()`, `completeHandshake()`, `queueFrame()` |
| `include/ithaca/ap/secure/device_list_port.h` | Port DeviceListPort: co ap obal potrebuje od vrstvy identity (stav seznamu, prijeti seznamu protejsku, clenstvi). | crypto | any | `DeviceListPort`, `listState()`, `signedDeviceList()`, `acceptPeerList()`, `isMember()` |
| `include/ithaca/ap/secure/fingerprint.h` | Otisky klicu, id zarizeni, parovaci kod a jejich zobrazeni (64 hex, 16 skupin po 4). | core, crypto | any | `deviceIdOf()`, `userKeyFingerprint()`, `serviceKeyFingerprint()`, `pairingCode()`, `fingerprintDisplay()`, `fingerprintHex()`, `fingerprintShort()` |
| `include/ithaca/ap/secure/frame.h` | Ramce obalu: delka 2 B + zprava Noise, skladani ramcu z proudu bajtu a sifra smeru s mezemi a vymenou klice. | core | any | `encodeFrame()`, `FrameAssembler`, `append()`, `appendChecked()`, `next()`, `clear()`, `FrameCipher`, `FrameCipher()`, `seal()`, `open()`, `sealClosing()`, `openClosing()`, `afterFrame()` |
| `include/ithaca/ap/secure/noise.h` | Noise rev. 34 pro ap: handshake NN a NK (25519, ChaChaPoly, SHA256) a sifra smeru s REKEY. | core, crypto | any | `NoiseCipher`, `NoiseCipher()`, `encrypt()`, `decrypt()`, `rekey()`, `NoiseTransport`, `NoiseHandshake`, `Config`, `create()`, `isMyTurn()`, `writeMessage()`, `readMessage()`, `split()`, `mixHash()`, `mixKey()`, `encryptAndHash()`, `decryptAndHash()`, `mixDh()` |
| `include/ithaca/ap/secure/pairing.h` | Parovaci kod se zavazkem: zavazek noveho zarizeni, kratky overovaci kod (SAS, 6 cislic) a obsah QR pro overeni skenem. | core, crypto | any | `pairingSasFromDigest()`, `pairingSasDisplay()`, `validPairingSas()`, `PairingQr`, `pairingQrTextFromTag()`, `parsePairingQr()` |
| `include/ithaca/ap/secure/random_source.h` | Port nahody pro jadro protokolu (jednorazove klice) a jeho dve implementace: system a pevna fronta. | core, crypto | any | `RandomSource`, `fill()`, `systemRandomSource()`, `QueuedRandomSource`, `push()` |
| `include/ithaca/ap/secure/relay_channel.h` | Obal relay (Noise NK + podpis cipem): stavove automaty zarizeni (RelayChannelClient) a relay (RelayChannelServer) bez I/O. | core, crypto, log | any | `RelayChannelClient`, `Config`, `create()`, `receive()`, `sendMessage()`, `takeOutput()`, `takeMessages()`, `checkTimeout()`, `transportClosed()`, `fail()`, `finishHandshake()`, `RelayChannelServer`, `readFirstMessage()`, `readAuthFrame()` |
| `include/ithaca/ap/secure/seal.h` | Zapeceteni dat pro jedno zarizeni (offline schranka): jednorazovy P-256 + dohodovy klic prijemce, HKDF-SHA256, AES-256-GCM s pridruzenymi daty. | core, crypto | any | `openFromDevice()` |
| `include/ithaca/ap/secure/secret_wrap.h` | Obaleni tajemstvi pro jedno zarizeni (jednorazovy P-256 + dohodovy klic, HKDF-SHA256, AES-256-GCM) a obaleny uzivatelsky klic. | core, crypto | any | – |
| `include/ithaca/ap/secure/signatures.h` | Podpisy s kontextem vrstvy L2: vstup podpisu handshaku, podpis dohodoveho klice vazany na ucet (ap-ka/2) a podpis uctu pri pridani zarizeni (ap-add-account/1). | core, crypto | any | `handshakeSignatureInput()`, `keyAgreementSignatureInput()`, `signKeyAgreementKey()`, `AddAccountBinding` |
| `include/ithaca/ap/secure/types.h` | Spolecne typy vrstvy L2 protokolu ap: id zarizeni, role, obal, duvody selhani, meze ramcu. | crypto | any | `handshakeRoleName()`, `HandshakeFailure`, `handshakeFailureName()`, `ChannelState` |
| `src/ap/secure/auth_frame.cpp` | Implementace overovaciho ramce, jeho kontrol 1-5 a ramce stavu seznamu. | ap_codec | any | `validProtocolVersions()`, `encodeAuthFrame()`, `codec::encodeCbor()`, `decodeAuthFrame()`, `checkAuthFrame()`, `encodeListStateFrame()`, `decodeListStateFrame()` |
| `src/ap/secure/channel_support.h` | Vnitrni pomocnici obalu: prolog ap obalu, sestaveni podepsaneho overovaciho ramce, jednorazovy klic z portu nahody. | core, crypto | any | `bytesOf()`, `ByteView()`, `prologue()`, `ephemeralPrivateKey()`, `key()`, `encodeAuthFrame()` |
| `src/ap/secure/device_channel.cpp` | Implementace ap obalu: Noise NN, overovaci ramce, vymena stavu seznamu, kontrola clenstvi a proud dat. | ap_events | any | `DeviceChannel::create()`, `channel()`, `DeviceChannel::fail()`, `makeError()`, `DeviceChannel::queueFrame()`, `okStatus()`, `DeviceChannel::startTransport()`, `queueFrame()`, `DeviceChannel::handleAuthFrame()`, `DeviceChannel::handleListState()`, `completeHandshake()`, `DeviceChannel::handlePeerList()`, `DeviceChannel::completeHandshake()`, `DeviceChannel::handleMessage()`, `DeviceChannel::receive()`, `DeviceChannel::send()`, `DeviceChannel::close()`, `DeviceChannel::checkTimeout()`, `DeviceChannel::transportClosed()` |
| `src/ap/secure/fingerprint.cpp` | Implementace otisku klicu, parovaciho kodu a jejich zobrazeni. | ap_codec | any | `fingerprintOf()`, `input()`, `crypto::sha256()`, `userKeyFingerprint()`, `serviceKeyFingerprint()`, `pairingCode()`, `keys()`, `fingerprintDisplay()`, `fingerprintShort()` |
| `src/ap/secure/frame.cpp` | Implementace ramcu obalu: skladani z proudu, meze delky a vymena klice smeru. | – | any | `encodeFrame()`, `FrameAssembler::append()`, `FrameAssembler::appendChecked()`, `okStatus()`, `FrameAssembler::next()`, `message()`, `FrameAssembler::clear()`, `FrameCipher::afterFrame()`, `FrameCipher::seal()`, `FrameCipher::open()`, `FrameCipher::sealClosing()`, `FrameCipher::openClosing()`, `afterFrame()` |
| `src/ap/secure/noise.cpp` | Implementace Noise NN a NK (25519, ChaChaPoly, SHA256) nad komponentou crypto. | crypto | any | `nonceBytes()`, `HkdfPair`, `noiseHkdf()`, `NoiseCipher::encrypt()`, `NoiseCipher::decrypt()`, `NoiseCipher::rekey()`, `okStatus()`, `NoiseHandshake::create()`, `NoiseHandshake::isMyTurn()`, `NoiseHandshake::mixHash()`, `input()`, `NoiseHandshake::mixKey()`, `NoiseHandshake::encryptAndHash()`, `NoiseHandshake::decryptAndHash()`, `NoiseHandshake::mixDh()`, `mixKey()`, `NoiseHandshake::writeMessage()`, `message()`, `NoiseHandshake::readMessage()`, `NoiseHandshake::split()` |
| `src/ap/secure/pairing.cpp` | Implementace zavazku, kratkeho overovaciho kodu (SAS) a textu QR pro pridani zarizeni. | ap_codec | any | `Transcript`, `add()`, `upperHexBytes()`, `Transcript()`, `okStatus()`, `pairingSasFromDigest()`, `out()`, `validPairingSas()`, `pairingSasDisplay()`, `std::string()`, `pairingQrTextFromTag()`, `text()`, `parsePairingQr()` |
| `src/ap/secure/random_source.cpp` | Implementace zdroju nahody: system (crypto::randomBytes) a pevna fronta pro testy. | crypto | any | `SystemRandomSource`, `systemRandomSource()`, `QueuedRandomSource::fill()`, `okStatus()` |
| `src/ap/secure/relay_channel.cpp` | Implementace obalu relay: automat zarizeni (Noise NK, overovaci ramec) a automat relay (kontroly 1, 4 a 5). | ap_events | any | `RelayChannelClient::create()`, `channel()`, `RelayChannelClient::fail()`, `makeError()`, `RelayChannelClient::finishHandshake()`, `okStatus()`, `RelayChannelClient::receive()`, `RelayChannelClient::sendMessage()`, `RelayChannelClient::checkTimeout()`, `RelayChannelClient::transportClosed()`, `RelayChannelServer::create()`, `RelayChannelServer::fail()`, `RelayChannelServer::readFirstMessage()`, `RelayChannelServer::readAuthFrame()`, `RelayChannelServer::receive()`, `RelayChannelServer::sendMessage()`, `RelayChannelServer::checkTimeout()`, `RelayChannelServer::transportClosed()` |
| `src/ap/secure/seal.cpp` | Implementace zapeceteni pro jedno zarizeni (ECDH P-256, HKDF-SHA256, AES-256-GCM s pridruzenymi daty). | crypto | any | `appendPrefixed()`, `info()`, `sealKey()`, `crypto::hkdfSha256()`, `ephemeralKeyPair()`, `makeError()`, `openFromDevice()` |
| `src/ap/secure/secret_wrap.cpp` | Implementace obaleni tajemstvi (ECDH P-256, HKDF-SHA256, AES-256-GCM) a obaleneho uzivatelskeho klice. | crypto | any | `validPurpose()`, `validUserId()`, `appendPrefixed()`, `bytesOf()`, `ByteView()`, `info()`, `wrapKey()`, `crypto::hkdfSha256()`, `ephemeralKeyPair()`, `makeError()`, `wrapped()`, `wrapSecret()` |
| `src/ap/secure/signatures.cpp` | Implementace podpisu s kontextem: vstup podpisu handshaku, podpis dohodoveho klice vazany na ucet (ap-ka/2) a podpis uctu pri pridani zarizeni. | – | any | `appendBytes()`, `appendPrefixed()`, `validAccountRealm()`, `validAccountUserId()`, `checkAccount()`, `okStatus()`, `handshakeSignatureInput()`, `keyAgreementSignatureInput()`, `signKeyAgreementKey()`, `crypto::p256Verify()`, `crypto::p256Sign()` |
| `src/ap/secure/types.cpp` | Jmena roli a duvodu selhani obalu podle katalogu logu. | – | any | `handshakeRoleName()`, `handshakeFailureName()` |
