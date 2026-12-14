// GENEROVANO nastrojem tools/apssh/generate_event_catalog.py z tests/fixtures/apssh/log-events.json - NEUPRAVOVAT RUCNE.
// Vklada ho jen src/apssh/events/event.cpp (typy EnumRow, FieldRow a EventRow jsou definovane tam).

constexpr const char* kEnumValues_error_code[] = {"version_incompatible", "realm_unknown", "realm_full", "realm_locked", "bad_code", "throttled", "expired", "peer_offline", "already_resolved", "stale_list", "not_allowed", "invalid", "unknown_type", "unavailable"};
constexpr const char* kEnumValues_outcome[] = {"ok", "email_failed", "version_incompatible", "realm_unknown", "realm_full", "realm_locked", "bad_code", "throttled", "expired", "peer_offline", "already_resolved", "stale_list", "not_allowed", "invalid", "unknown_type", "unavailable"};
constexpr const char* kEnumValues_connect_failure[] = {"dns", "tcp", "tls", "certificate", "websocket", "timeout", "proxy"};
constexpr const char* kEnumValues_close_reason[] = {"local", "peer", "network", "keepalive_timeout", "bye_shutdown", "bye_replaced", "bye_revoked", "bye_invalid", "bye_expired", "decrypt_failed", "protocol_error", "token_invalid", "pair_timeout"};
constexpr const char* kEnumValues_handshake_role[] = {"init", "resp"};
constexpr const char* kEnumValues_handshake_failure[] = {"message_length", "decrypt_failed", "auth_frame_invalid", "peer_is_self", "peer_mismatch", "signature_invalid", "version_mismatch", "peer_unknown", "list_fork", "list_rejected", "list_state_invalid", "closed", "timeout"};
constexpr const char* kEnumValues_device_class[] = {"computer", "phone"};
constexpr const char* kEnumValues_device_state[] = {"unregistered", "registered"};
constexpr const char* kEnumValues_pending_kind[] = {"", "registration", "device_add"};
constexpr const char* kEnumValues_pending_state[] = {"", "waiting_email", "waiting_code", "waiting_account_init", "waiting_approval", "approved", "rejected"};
constexpr const char* kEnumValues_list_source[] = {"local", "relay", "peer", "device"};
constexpr const char* kEnumValues_list_rejection[] = {"invalid", "bad_signature", "wrong_account", "older", "fork", "broken_chain"};
constexpr const char* kEnumValues_list_action[] = {"none", "send", "receive"};
constexpr const char* kEnumValues_registration_step[] = {"register", "confirm", "account_init"};
constexpr const char* kEnumValues_device_add_step[] = {"request", "confirm", "result"};
constexpr const char* kEnumValues_device_add_outcome[] = {"approved", "rejected", "expired"};
constexpr const char* kEnumValues_device_add_discard[] = {"not_confirmed", "list_rejected", "user_key_mismatch", "unwrap_failed"};
constexpr const char* kEnumValues_device_add_rejection[] = {"user_rejected", "device_id_mismatch", "key_agreement_signature_invalid"};
constexpr const char* kEnumValues_session_refusal[] = {"role_client", "unknown_device", "self"};
constexpr const char* kEnumValues_message_rejection[] = {"invalid", "unknown_type", "too_large", "unexpected_reply"};
constexpr const char* kEnumValues_ssh_role[] = {"client", "server"};
constexpr const char* kEnumValues_ssh_request[] = {"none", "keyboard_interactive"};
constexpr const char* kEnumValues_ssh_method[] = {"password", "grant"};
constexpr const char* kEnumValues_ssh_failure[] = {"bad_password", "blocked", "policy_denied", "cancelled", "account_locked", "password_expired", "account_restricted"};
constexpr const char* kEnumValues_access_end[] = {"caller_request", "local_revoke"};
constexpr const char* kEnumValues_throttle_limit[] = {"compat", "realms", "registration_address", "registration_email", "device_add_address", "totp"};
constexpr const char* kEnumValues_audit_limit[] = {"", "registration_address", "registration_email", "device_add_address", "totp"};
constexpr const char* kEnumValues_email_kind[] = {"registration", "account_reset", "device_added"};
constexpr const char* kEnumValues_audit_register_step[] = {"register", "email_sent", "email_confirmed", "confirm", "account_init", "expired", "cancelled"};
constexpr const char* kEnumValues_audit_device_add_step[] = {"request", "confirm", "approve", "reject", "expired"};
constexpr const char* kEnumValues_write_setting[] = {"slots_total", "locked"};
constexpr const char* kEnumValues_chat_direction[] = {"incoming", "outgoing"};
constexpr const char* kEnumValues_chat_close_reason[] = {"idle", "shutdown", "disabled", "duplicate", "invalid", "version_incompatible", "limit", "timeout", "storage", "network"};
constexpr const char* kEnumValues_chat_refusal[] = {"frame_length", "decode", "unknown_type", "field", "text", "have_order", "not_member", "conversation_kind", "origin", "hello_missing", "hello_repeated", "hello_identity", "version", "sync_repeated", "time_order", "rate"};
constexpr const char* kEnumValues_chat_session_refusal[] = {"limit", "not_started"};
constexpr const char* kEnumValues_chat_store_part[] = {"key", "state", "segment"};
constexpr const char* kEnumValues_chat_store_failure[] = {"io", "format", "verification", "unsupported", "quota"};

constexpr EnumRow kEnumRows[] = {
    {"error_code", kEnumValues_error_code, 14},
    {"outcome", kEnumValues_outcome, 16},
    {"connect_failure", kEnumValues_connect_failure, 7},
    {"close_reason", kEnumValues_close_reason, 13},
    {"handshake_role", kEnumValues_handshake_role, 2},
    {"handshake_failure", kEnumValues_handshake_failure, 13},
    {"device_class", kEnumValues_device_class, 2},
    {"device_state", kEnumValues_device_state, 2},
    {"pending_kind", kEnumValues_pending_kind, 3},
    {"pending_state", kEnumValues_pending_state, 7},
    {"list_source", kEnumValues_list_source, 4},
    {"list_rejection", kEnumValues_list_rejection, 6},
    {"list_action", kEnumValues_list_action, 3},
    {"registration_step", kEnumValues_registration_step, 3},
    {"device_add_step", kEnumValues_device_add_step, 3},
    {"device_add_outcome", kEnumValues_device_add_outcome, 3},
    {"device_add_discard", kEnumValues_device_add_discard, 4},
    {"device_add_rejection", kEnumValues_device_add_rejection, 3},
    {"session_refusal", kEnumValues_session_refusal, 3},
    {"message_rejection", kEnumValues_message_rejection, 4},
    {"ssh_role", kEnumValues_ssh_role, 2},
    {"ssh_request", kEnumValues_ssh_request, 2},
    {"ssh_method", kEnumValues_ssh_method, 2},
    {"ssh_failure", kEnumValues_ssh_failure, 7},
    {"access_end", kEnumValues_access_end, 2},
    {"throttle_limit", kEnumValues_throttle_limit, 6},
    {"audit_limit", kEnumValues_audit_limit, 5},
    {"email_kind", kEnumValues_email_kind, 3},
    {"audit_register_step", kEnumValues_audit_register_step, 7},
    {"audit_device_add_step", kEnumValues_audit_device_add_step, 5},
    {"write_setting", kEnumValues_write_setting, 2},
    {"chat_direction", kEnumValues_chat_direction, 2},
    {"chat_close_reason", kEnumValues_chat_close_reason, 10},
    {"chat_refusal", kEnumValues_chat_refusal, 16},
    {"chat_session_refusal", kEnumValues_chat_session_refusal, 2},
    {"chat_store_part", kEnumValues_chat_store_part, 3},
    {"chat_store_failure", kEnumValues_chat_store_failure, 5},
};

constexpr FieldRow kEventFields_0[] = {{"relay", FieldType::Text, -1}, {"attempt", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_1[] = {{"relay", FieldType::Text, -1}, {"attempt", FieldType::Integer, -1}, {"proxy", FieldType::Text, -1}};
constexpr FieldRow kEventFields_2[] = {{"relay", FieldType::Text, -1}, {"attempt", FieldType::Integer, -1}, {"reason", FieldType::Enum, 2}};
constexpr FieldRow kEventFields_3[] = {{"attempt", FieldType::Integer, -1}, {"delay_seconds", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_4[] = {{"relay", FieldType::Text, -1}, {"reason", FieldType::Enum, 3}};
constexpr FieldRow kEventFields_5[] = {{"session_id", FieldType::Id16, -1}, {"leg_node", FieldType::Text, -1}};
constexpr FieldRow kEventFields_6[] = {{"session_id", FieldType::Id16, -1}, {"leg_node", FieldType::Text, -1}};
constexpr FieldRow kEventFields_7[] = {{"session_id", FieldType::Id16, -1}, {"leg_node", FieldType::Text, -1}, {"reason", FieldType::Enum, 2}};
constexpr FieldRow kEventFields_8[] = {{"session_id", FieldType::Id16, -1}, {"reason", FieldType::Enum, 3}};
constexpr FieldRow kEventFields_9[] = {{"service_key_fingerprint", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_10[] = {{"service_key_fingerprint", FieldType::Fingerprint, -1}, {"device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_11[] = {{"service_key_fingerprint", FieldType::Fingerprint, -1}, {"reason", FieldType::Enum, 5}};
constexpr FieldRow kEventFields_12[] = {{"session_id", FieldType::Id16, -1}, {"role", FieldType::Enum, 4}, {"peer_device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_13[] = {{"session_id", FieldType::Id16, -1}, {"role", FieldType::Enum, 4}, {"peer_device_id", FieldType::Id32, -1}, {"protocol_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_14[] = {{"session_id", FieldType::Id16, -1}, {"role", FieldType::Enum, 4}, {"peer_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 5}};
constexpr FieldRow kEventFields_15[] = {{"session_id", FieldType::Id16, -1}, {"role", FieldType::Enum, 4}, {"peer_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 3}, {"clean", FieldType::Boolean, -1}};
constexpr FieldRow kEventFields_16[] = {{"device_id", FieldType::Id32, -1}, {"device_class", FieldType::Enum, 6}};
constexpr FieldRow kEventFields_17[] = {{"user_key_fingerprint", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_18[] = {{"user_key_fingerprint", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_19[] = {{"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}, {"device_count", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_20[] = {{"source", FieldType::Enum, 10}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}, {"device_count", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_21[] = {{"source", FieldType::Enum, 10}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_22[] = {{"source", FieldType::Enum, 10}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}, {"reason", FieldType::Enum, 11}};
constexpr FieldRow kEventFields_23[] = {{"session_id", FieldType::Id16, -1}, {"own_version", FieldType::Integer, -1}, {"peer_version", FieldType::Integer, -1}, {"action", FieldType::Enum, 12}};
constexpr FieldRow kEventFields_24[] = {{"realm", FieldType::Text, -1}, {"device_state", FieldType::Enum, 7}, {"user_id", FieldType::Text, -1}, {"protocol_version", FieldType::Integer, -1}, {"pending_kind", FieldType::Enum, 8}, {"pending_state", FieldType::Enum, 9}};
constexpr FieldRow kEventFields_25[] = {{"realm", FieldType::Text, -1}, {"error_code", FieldType::Enum, 0}};
constexpr FieldRow kEventFields_26[] = {{"realm", FieldType::Text, -1}, {"user_id", FieldType::Text, -1}};
constexpr FieldRow kEventFields_27[] = {{"reason", FieldType::Enum, 19}};
constexpr FieldRow kEventFields_28[] = {{"device_count", FieldType::Integer, -1}, {"online_count", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_29[] = {{"realm", FieldType::Text, -1}, {"email_hint", FieldType::Text, -1}};
constexpr FieldRow kEventFields_30[] = {{"registration_id", FieldType::Id16, -1}, {"expires_at", FieldType::Seconds, -1}};
constexpr FieldRow kEventFields_31[] = {{"registration_id", FieldType::Id16, -1}, {"expires_at", FieldType::Seconds, -1}};
constexpr FieldRow kEventFields_32[] = {{"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_33[] = {{"registration_id", FieldType::Id16, -1}, {"user_id", FieldType::Text, -1}};
constexpr FieldRow kEventFields_34[] = {{"registration_id", FieldType::Id16, -1}, {"user_id", FieldType::Text, -1}, {"user_key_fingerprint", FieldType::Fingerprint, -1}, {"device_list_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_35[] = {{"registration_id", FieldType::Id16, -1}, {"step", FieldType::Enum, 13}, {"error_code", FieldType::Enum, 0}, {"retry_after", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_36[] = {{"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_37[] = {{"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_38[] = {{"realm", FieldType::Text, -1}, {"email_hint", FieldType::Text, -1}};
constexpr FieldRow kEventFields_39[] = {{"pairing_id", FieldType::Id16, -1}, {"expires_at", FieldType::Seconds, -1}};
constexpr FieldRow kEventFields_40[] = {{"pairing_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_41[] = {{"pairing_id", FieldType::Id16, -1}, {"user_key_fingerprint", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_42[] = {{"pairing_id", FieldType::Id16, -1}, {"user_key_fingerprint", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_43[] = {{"pairing_id", FieldType::Id16, -1}, {"outcome", FieldType::Enum, 15}};
constexpr FieldRow kEventFields_44[] = {{"pairing_id", FieldType::Id16, -1}, {"user_id", FieldType::Text, -1}, {"device_list_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_45[] = {{"pairing_id", FieldType::Id16, -1}, {"reason", FieldType::Enum, 16}};
constexpr FieldRow kEventFields_46[] = {{"pairing_id", FieldType::Id16, -1}, {"step", FieldType::Enum, 14}, {"error_code", FieldType::Enum, 0}, {"retry_after", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_47[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}, {"device_class", FieldType::Enum, 6}, {"client_address", FieldType::Text, -1}};
constexpr FieldRow kEventFields_48[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}, {"replaced_device_id", FieldType::Id32, -1}, {"device_list_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_49[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 17}};
constexpr FieldRow kEventFields_50[] = {{"pairing_id", FieldType::Id16, -1}, {"error_code", FieldType::Enum, 0}};
constexpr FieldRow kEventFields_51[] = {{"pairing_id", FieldType::Id16, -1}, {"outcome", FieldType::Enum, 15}, {"resolved_by_device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_52[] = {{"target_device_id", FieldType::Id32, -1}, {"application", FieldType::Text, -1}};
constexpr FieldRow kEventFields_53[] = {{"session_id", FieldType::Id16, -1}, {"target_device_id", FieldType::Id32, -1}, {"leg_node", FieldType::Text, -1}};
constexpr FieldRow kEventFields_54[] = {{"target_device_id", FieldType::Id32, -1}, {"error_code", FieldType::Enum, 0}, {"retry_after", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_55[] = {{"session_id", FieldType::Id16, -1}, {"from_device_id", FieldType::Id32, -1}, {"application", FieldType::Text, -1}, {"leg_node", FieldType::Text, -1}};
constexpr FieldRow kEventFields_56[] = {{"session_id", FieldType::Id16, -1}, {"from_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 18}};
constexpr FieldRow kEventFields_57[] = {{"session_id", FieldType::Id16, -1}, {"role", FieldType::Enum, 20}};
constexpr FieldRow kEventFields_58[] = {{"session_id", FieldType::Id16, -1}, {"peer_device_id", FieldType::Id32, -1}, {"request", FieldType::Enum, 21}};
constexpr FieldRow kEventFields_59[] = {{"session_id", FieldType::Id16, -1}, {"peer_device_id", FieldType::Id32, -1}, {"method", FieldType::Enum, 22}};
constexpr FieldRow kEventFields_60[] = {{"session_id", FieldType::Id16, -1}, {"peer_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 23}, {"attempts_left", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_61[] = {{"peer_device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_62[] = {{"peer_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 24}};
constexpr FieldRow kEventFields_63[] = {{"peer_device_id", FieldType::Id32, -1}, {"blocked_until", FieldType::Seconds, -1}};
constexpr FieldRow kEventFields_64[] = {{"session_id", FieldType::Id16, -1}, {"channel", FieldType::Integer, -1}, {"channel_type", FieldType::Text, -1}};
constexpr FieldRow kEventFields_65[] = {{"session_id", FieldType::Id16, -1}, {"channel", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_66[] = {{"session_id", FieldType::Id16, -1}, {"channel", FieldType::Integer, -1}, {"exit_status", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_67[] = {{"session_id", FieldType::Id16, -1}, {"channel", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_68[] = {{"session_id", FieldType::Id16, -1}, {"reason", FieldType::Enum, 3}};
constexpr FieldRow kEventFields_69[] = {{"node", FieldType::Text, -1}, {"relay_version", FieldType::Text, -1}};
constexpr FieldRow kEventFields_70[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"client_version", FieldType::Text, -1}, {"compatible", FieldType::Boolean, -1}};
constexpr FieldRow kEventFields_71[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}};
constexpr FieldRow kEventFields_72[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"limit", FieldType::Enum, 25}};
constexpr FieldRow kEventFields_73[] = {{"node", FieldType::Text, -1}};
constexpr FieldRow kEventFields_74[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"reason", FieldType::Enum, 5}};
constexpr FieldRow kEventFields_75[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"error_code", FieldType::Enum, 0}};
constexpr FieldRow kEventFields_76[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"reason", FieldType::Enum, 3}};
constexpr FieldRow kEventFields_77[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"device_state", FieldType::Enum, 7}, {"apssh_version", FieldType::Text, -1}, {"os_version", FieldType::Text, -1}};
constexpr FieldRow kEventFields_78[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"reason", FieldType::Enum, 3}};
constexpr FieldRow kEventFields_79[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"registration_id", FieldType::Id16, -1}, {"step", FieldType::Enum, 28}, {"email_hint", FieldType::Text, -1}, {"limit", FieldType::Enum, 26}};
constexpr FieldRow kEventFields_80[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_81[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_82[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"pairing_id", FieldType::Id16, -1}, {"step", FieldType::Enum, 29}, {"email_hint", FieldType::Text, -1}, {"limit", FieldType::Enum, 26}};
constexpr FieldRow kEventFields_83[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}, {"replaced_device_id", FieldType::Id32, -1}, {"device_list_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_84[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_85[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}, {"reason", FieldType::Enum, 11}};
constexpr FieldRow kEventFields_86[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"session_id", FieldType::Id16, -1}, {"target_device_id", FieldType::Id32, -1}, {"application", FieldType::Text, -1}};
constexpr FieldRow kEventFields_87[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"session_id", FieldType::Id16, -1}, {"reason", FieldType::Enum, 3}, {"bytes_to_target", FieldType::Integer, -1}, {"bytes_to_caller", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_88[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"email_kind", FieldType::Enum, 27}, {"email_hint", FieldType::Text, -1}};
constexpr FieldRow kEventFields_89[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}};
constexpr FieldRow kEventFields_90[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}};
constexpr FieldRow kEventFields_91[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}};
constexpr FieldRow kEventFields_92[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"target_realm", FieldType::Text, -1}, {"setting", FieldType::Enum, 30}, {"value", FieldType::Text, -1}};
constexpr FieldRow kEventFields_93[] = {{"peer_device_id", FieldType::Id32, -1}, {"direction", FieldType::Enum, 31}, {"protocol_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_94[] = {{"peer_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 32}, {"by_peer", FieldType::Boolean, -1}, {"messages_sent", FieldType::Integer, -1}, {"messages_received", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_95[] = {{"peer_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 34}};
constexpr FieldRow kEventFields_96[] = {{"peer_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 33}};
constexpr FieldRow kEventFields_97[] = {{"part", FieldType::Enum, 35}, {"reason", FieldType::Enum, 36}, {"quarantined", FieldType::Boolean, -1}};

constexpr EventRow kEventRows[] = {
    {"control_connecting", log::Severity::Info, "apssh.transport", kEventFields_0, 2},
    {"control_connected", log::Severity::Info, "apssh.transport", kEventFields_1, 3},
    {"control_connect_failed", log::Severity::Warning, "apssh.transport", kEventFields_2, 3},
    {"control_retry_scheduled", log::Severity::Info, "apssh.transport", kEventFields_3, 2},
    {"control_disconnected", log::Severity::Warning, "apssh.transport", kEventFields_4, 2},
    {"leg_connecting", log::Severity::Info, "apssh.transport", kEventFields_5, 2},
    {"leg_connected", log::Severity::Info, "apssh.transport", kEventFields_6, 2},
    {"leg_connect_failed", log::Severity::Warning, "apssh.transport", kEventFields_7, 3},
    {"leg_closed", log::Severity::Info, "apssh.transport", kEventFields_8, 2},
    {"relay_handshake_started", log::Severity::Info, "apssh.secure", kEventFields_9, 1},
    {"relay_handshake_completed", log::Severity::Info, "apssh.secure", kEventFields_10, 2},
    {"relay_handshake_failed", log::Severity::Error, "apssh.secure", kEventFields_11, 2},
    {"e2e_handshake_started", log::Severity::Info, "apssh.secure", kEventFields_12, 3},
    {"e2e_handshake_completed", log::Severity::Info, "apssh.secure", kEventFields_13, 4},
    {"e2e_handshake_failed", log::Severity::Warning, "apssh.secure", kEventFields_14, 4},
    {"e2e_closed", log::Severity::Info, "apssh.secure", kEventFields_15, 5},
    {"device_identity_created", log::Severity::Info, "apssh.identity", kEventFields_16, 2},
    {"user_key_created", log::Severity::Info, "apssh.identity", kEventFields_17, 1},
    {"user_key_stored", log::Severity::Info, "apssh.identity", kEventFields_18, 1},
    {"device_list_signed", log::Severity::Info, "apssh.identity", kEventFields_19, 3},
    {"device_list_accepted", log::Severity::Info, "apssh.identity", kEventFields_20, 4},
    {"device_list_unchanged", log::Severity::Debug, "apssh.identity", kEventFields_21, 3},
    {"device_list_rejected", log::Severity::Warning, "apssh.identity", kEventFields_22, 4},
    {"device_list_state_exchanged", log::Severity::Info, "apssh.identity", kEventFields_23, 4},
    {"hello_completed", log::Severity::Info, "apssh.service", kEventFields_24, 6},
    {"hello_failed", log::Severity::Error, "apssh.service", kEventFields_25, 2},
    {"registration_lost", log::Severity::Warning, "apssh.service", kEventFields_26, 2},
    {"control_message_rejected", log::Severity::Warning, "apssh.service", kEventFields_27, 1},
    {"devices_status_received", log::Severity::Debug, "apssh.service", kEventFields_28, 2},
    {"registration_started", log::Severity::Info, "apssh.service", kEventFields_29, 2},
    {"registration_created", log::Severity::Info, "apssh.service", kEventFields_30, 2},
    {"registration_email_confirmed", log::Severity::Info, "apssh.service", kEventFields_31, 2},
    {"registration_code_submitted", log::Severity::Info, "apssh.service", kEventFields_32, 1},
    {"registration_code_accepted", log::Severity::Info, "apssh.service", kEventFields_33, 2},
    {"registration_completed", log::Severity::Info, "apssh.service", kEventFields_34, 4},
    {"registration_failed", log::Severity::Warning, "apssh.service", kEventFields_35, 4},
    {"registration_expired", log::Severity::Warning, "apssh.service", kEventFields_36, 1},
    {"registration_cancelled", log::Severity::Info, "apssh.service", kEventFields_37, 1},
    {"device_add_started", log::Severity::Info, "apssh.service", kEventFields_38, 2},
    {"device_add_created", log::Severity::Info, "apssh.service", kEventFields_39, 2},
    {"device_add_code_submitted", log::Severity::Info, "apssh.service", kEventFields_40, 1},
    {"device_add_code_accepted", log::Severity::Info, "apssh.service", kEventFields_41, 2},
    {"device_add_confirmed", log::Severity::Info, "apssh.service", kEventFields_42, 2},
    {"device_add_result_received", log::Severity::Info, "apssh.service", kEventFields_43, 2},
    {"device_add_completed", log::Severity::Info, "apssh.service", kEventFields_44, 3},
    {"device_add_discarded", log::Severity::Error, "apssh.service", kEventFields_45, 2},
    {"device_add_failed", log::Severity::Warning, "apssh.service", kEventFields_46, 4},
    {"device_add_pending_received", log::Severity::Info, "apssh.service", kEventFields_47, 4},
    {"device_add_approved", log::Severity::Info, "apssh.service", kEventFields_48, 4},
    {"device_add_rejected", log::Severity::Warning, "apssh.service", kEventFields_49, 3},
    {"device_add_approve_failed", log::Severity::Warning, "apssh.service", kEventFields_50, 2},
    {"device_add_resolved_received", log::Severity::Info, "apssh.service", kEventFields_51, 3},
    {"connect_requested", log::Severity::Info, "apssh.service", kEventFields_52, 2},
    {"connect_accepted", log::Severity::Info, "apssh.service", kEventFields_53, 3},
    {"connect_failed", log::Severity::Warning, "apssh.service", kEventFields_54, 3},
    {"incoming_session_received", log::Severity::Info, "apssh.service", kEventFields_55, 4},
    {"incoming_session_refused", log::Severity::Warning, "apssh.service", kEventFields_56, 3},
    {"ssh_started", log::Severity::Info, "apssh.session", kEventFields_57, 2},
    {"ssh_authentication_requested", log::Severity::Info, "apssh.session", kEventFields_58, 3},
    {"ssh_authenticated", log::Severity::Info, "apssh.session", kEventFields_59, 3},
    {"ssh_authentication_failed", log::Severity::Warning, "apssh.session", kEventFields_60, 4},
    {"access_granted", log::Severity::Info, "apssh.session", kEventFields_61, 1},
    {"access_ended", log::Severity::Info, "apssh.session", kEventFields_62, 2},
    {"access_blocked", log::Severity::Warning, "apssh.session", kEventFields_63, 2},
    {"channel_opened", log::Severity::Info, "apssh.session", kEventFields_64, 3},
    {"exec_started", log::Severity::Info, "apssh.session", kEventFields_65, 2},
    {"exec_finished", log::Severity::Info, "apssh.session", kEventFields_66, 3},
    {"channel_closed", log::Severity::Info, "apssh.session", kEventFields_67, 2},
    {"session_closed", log::Severity::Info, "apssh.session", kEventFields_68, 2},
    {"relay_started", log::Severity::Info, "apssh.relay", kEventFields_69, 2},
    {"compat_requested", log::Severity::Info, "apssh.relay", kEventFields_70, 4},
    {"realms_requested", log::Severity::Info, "apssh.relay", kEventFields_71, 2},
    {"request_throttled", log::Severity::Warning, "apssh.relay", kEventFields_72, 3},
    {"proxy_header_rejected", log::Severity::Error, "apssh.relay", kEventFields_73, 1},
    {"relay_handshake_rejected", log::Severity::Warning, "apssh.relay", kEventFields_74, 3},
    {"hello_rejected", log::Severity::Warning, "apssh.relay", kEventFields_75, 4},
    {"leg_rejected", log::Severity::Warning, "apssh.relay", kEventFields_76, 3},
    {"connect", log::Severity::Info, "apssh.audit", kEventFields_77, 9},
    {"disconnect", log::Severity::Info, "apssh.audit", kEventFields_78, 7},
    {"register", log::Severity::Info, "apssh.audit", kEventFields_79, 10},
    {"account_created", log::Severity::Info, "apssh.audit", kEventFields_80, 7},
    {"account_reset", log::Severity::Warning, "apssh.audit", kEventFields_81, 7},
    {"device_add", log::Severity::Info, "apssh.audit", kEventFields_82, 10},
    {"device_added", log::Severity::Info, "apssh.audit", kEventFields_83, 10},
    {"device_list_stored", log::Severity::Info, "apssh.audit", kEventFields_84, 8},
    {"device_list_refused", log::Severity::Warning, "apssh.audit", kEventFields_85, 9},
    {"session_open", log::Severity::Info, "apssh.audit", kEventFields_86, 9},
    {"session_close", log::Severity::Info, "apssh.audit", kEventFields_87, 10},
    {"email_failed", log::Severity::Warning, "apssh.audit", kEventFields_88, 8},
    {"admin_created", log::Severity::Info, "apssh.audit", kEventFields_89, 6},
    {"admin_login", log::Severity::Info, "apssh.audit", kEventFields_90, 6},
    {"admin_logout", log::Severity::Info, "apssh.audit", kEventFields_91, 6},
    {"write", log::Severity::Info, "apssh.audit", kEventFields_92, 9},
    {"chat_session_opened", log::Severity::Info, "apssh.chat", kEventFields_93, 3},
    {"chat_session_closed", log::Severity::Info, "apssh.chat", kEventFields_94, 5},
    {"chat_session_refused", log::Severity::Info, "apssh.chat", kEventFields_95, 2},
    {"chat_frame_refused", log::Severity::Warning, "apssh.chat", kEventFields_96, 2},
    {"chat_store_failed", log::Severity::Error, "apssh.chat", kEventFields_97, 3},
};
