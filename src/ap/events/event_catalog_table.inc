// GENEROVANO nastrojem tools/ap/generate_event_catalog.py z tests/fixtures/ap/log-events.json - NEUPRAVOVAT RUCNE.
// Vklada ho jen src/ap/events/event.cpp (typy EnumRow, FieldRow a EventRow jsou definovane tam).

constexpr const char* kEnumValues_error_code[] = {"version_incompatible", "realm_unknown", "realm_full", "realm_locked", "bad_code", "throttled", "expired", "peer_offline", "already_resolved", "stale_list", "not_allowed", "invalid", "unknown_type", "unavailable", "invite_invalid", "invite_expired", "contact_limit", "mailbox_full", "group_limit", "group_member_limit"};
constexpr const char* kEnumValues_outcome[] = {"ok", "email_failed", "version_incompatible", "realm_unknown", "realm_full", "realm_locked", "bad_code", "throttled", "expired", "peer_offline", "already_resolved", "stale_list", "not_allowed", "invalid", "unknown_type", "unavailable", "invite_invalid", "invite_expired", "contact_limit", "mailbox_full", "group_limit", "group_member_limit"};
constexpr const char* kEnumValues_connect_failure[] = {"dns", "tcp", "tls", "certificate", "websocket", "timeout", "proxy"};
constexpr const char* kEnumValues_close_reason[] = {"local", "peer", "network", "keepalive_timeout", "bye_shutdown", "bye_replaced", "bye_revoked", "bye_invalid", "bye_expired", "decrypt_failed", "protocol_error", "token_invalid", "pair_timeout"};
constexpr const char* kEnumValues_direct_reason[] = {"off", "not_eligible", "recent_failure", "busy", "helper_refused", "helper_not_opened", "no_answer", "no_address", "no_path", "internal", "cancelled", "not_offered", "relay_first"};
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
constexpr const char* kEnumValues_device_add_step[] = {"request", "confirm", "result", "challenge", "reveal", "account", "signed"};
constexpr const char* kEnumValues_device_add_outcome[] = {"approved", "rejected", "expired"};
constexpr const char* kEnumValues_device_add_discard[] = {"not_confirmed", "list_rejected", "user_key_mismatch", "unwrap_failed", "commitment_lost", "reveal_failed", "sas_failed", "account_invalid", "account_mismatch", "signed_failed", "link_closed", "result_unexpected"};
constexpr const char* kEnumValues_device_add_rejection[] = {"user_rejected", "device_id_mismatch", "key_agreement_signature_invalid", "pending_conflict", "commitment_missing", "sas_failed"};
constexpr const char* kEnumValues_session_refusal[] = {"role_client", "unknown_device", "self"};
constexpr const char* kEnumValues_message_rejection[] = {"invalid", "unknown_type", "too_large", "unexpected_reply"};
constexpr const char* kEnumValues_throttle_limit[] = {"compat", "realms", "registration_address", "registration_email", "device_add_address", "totp"};
constexpr const char* kEnumValues_audit_limit[] = {"", "registration_address", "registration_email", "device_add_address", "totp"};
constexpr const char* kEnumValues_email_kind[] = {"registration", "account_reset", "device_added"};
constexpr const char* kEnumValues_audit_register_step[] = {"register", "email_sent", "email_confirmed", "confirm", "account_init", "expired", "cancelled"};
constexpr const char* kEnumValues_audit_device_add_step[] = {"request", "confirm", "approve", "reject", "expired", "challenge", "reveal", "account", "signed"};
constexpr const char* kEnumValues_write_setting[] = {"slots_total", "locked"};
constexpr const char* kEnumValues_pairing_qr_outcome[] = {"match", "mismatch", "other_request", "malformed", "unsupported"};
constexpr const char* kEnumValues_push_platform[] = {"fcm", "apns"};
constexpr const char* kEnumValues_push_wake_reason[] = {"mailbox", "device_add", "incoming_session"};
constexpr const char* kEnumValues_mailbox_operation[] = {"push_register", "push_unregister", "mailbox_put", "mailbox_fetch", "mailbox_ack"};
constexpr const char* kEnumValues_device_add_pending_ignore[] = {"duplicate", "finished", "limit"};
constexpr const char* kEnumValues_device_add_reply_ignore[] = {"other_pairing", "wrong_step", "stale_request"};
constexpr const char* kEnumValues_audit_device_add_expiry[] = {"", "deadline", "replaced", "link_closed"};

constexpr EnumRow kEnumRows[] = {
    {"error_code", kEnumValues_error_code, 20},
    {"outcome", kEnumValues_outcome, 22},
    {"connect_failure", kEnumValues_connect_failure, 7},
    {"close_reason", kEnumValues_close_reason, 13},
    {"direct_reason", kEnumValues_direct_reason, 13},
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
    {"device_add_step", kEnumValues_device_add_step, 7},
    {"device_add_outcome", kEnumValues_device_add_outcome, 3},
    {"device_add_discard", kEnumValues_device_add_discard, 12},
    {"device_add_rejection", kEnumValues_device_add_rejection, 6},
    {"session_refusal", kEnumValues_session_refusal, 3},
    {"message_rejection", kEnumValues_message_rejection, 4},
    {"throttle_limit", kEnumValues_throttle_limit, 6},
    {"audit_limit", kEnumValues_audit_limit, 5},
    {"email_kind", kEnumValues_email_kind, 3},
    {"audit_register_step", kEnumValues_audit_register_step, 7},
    {"audit_device_add_step", kEnumValues_audit_device_add_step, 9},
    {"write_setting", kEnumValues_write_setting, 2},
    {"pairing_qr_outcome", kEnumValues_pairing_qr_outcome, 5},
    {"push_platform", kEnumValues_push_platform, 2},
    {"push_wake_reason", kEnumValues_push_wake_reason, 3},
    {"mailbox_operation", kEnumValues_mailbox_operation, 5},
    {"device_add_pending_ignore", kEnumValues_device_add_pending_ignore, 3},
    {"device_add_reply_ignore", kEnumValues_device_add_reply_ignore, 3},
    {"audit_device_add_expiry", kEnumValues_audit_device_add_expiry, 4},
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
constexpr FieldRow kEventFields_9[] = {{"session_id", FieldType::Id16, -1}, {"address", FieldType::Text, -1}};
constexpr FieldRow kEventFields_10[] = {{"session_id", FieldType::Id16, -1}, {"reason", FieldType::Enum, 4}, {"detail", FieldType::Text, -1}};
constexpr FieldRow kEventFields_11[] = {{"service_key_fingerprint", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_12[] = {{"service_key_fingerprint", FieldType::Fingerprint, -1}, {"device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_13[] = {{"service_key_fingerprint", FieldType::Fingerprint, -1}, {"reason", FieldType::Enum, 6}};
constexpr FieldRow kEventFields_14[] = {{"session_id", FieldType::Id16, -1}, {"role", FieldType::Enum, 5}, {"peer_device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_15[] = {{"session_id", FieldType::Id16, -1}, {"role", FieldType::Enum, 5}, {"peer_device_id", FieldType::Id32, -1}, {"protocol_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_16[] = {{"session_id", FieldType::Id16, -1}, {"role", FieldType::Enum, 5}, {"peer_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 6}};
constexpr FieldRow kEventFields_17[] = {{"session_id", FieldType::Id16, -1}, {"role", FieldType::Enum, 5}, {"peer_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 3}, {"clean", FieldType::Boolean, -1}};
constexpr FieldRow kEventFields_18[] = {{"device_id", FieldType::Id32, -1}, {"device_class", FieldType::Enum, 7}};
constexpr FieldRow kEventFields_19[] = {{"user_key_fingerprint", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_20[] = {{"user_key_fingerprint", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_21[] = {{"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}, {"device_count", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_22[] = {{"source", FieldType::Enum, 11}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}, {"device_count", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_23[] = {{"source", FieldType::Enum, 11}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_24[] = {{"source", FieldType::Enum, 11}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}, {"reason", FieldType::Enum, 12}};
constexpr FieldRow kEventFields_25[] = {{"session_id", FieldType::Id16, -1}, {"own_version", FieldType::Integer, -1}, {"peer_version", FieldType::Integer, -1}, {"action", FieldType::Enum, 13}};
constexpr FieldRow kEventFields_26[] = {{"realm", FieldType::Text, -1}, {"device_state", FieldType::Enum, 8}, {"user_id", FieldType::Text, -1}, {"protocol_version", FieldType::Integer, -1}, {"pending_kind", FieldType::Enum, 9}, {"pending_state", FieldType::Enum, 10}};
constexpr FieldRow kEventFields_27[] = {{"realm", FieldType::Text, -1}, {"error_code", FieldType::Enum, 0}};
constexpr FieldRow kEventFields_28[] = {{"realm", FieldType::Text, -1}, {"user_id", FieldType::Text, -1}};
constexpr FieldRow kEventFields_29[] = {{"reason", FieldType::Enum, 20}};
constexpr FieldRow kEventFields_30[] = {{"device_count", FieldType::Integer, -1}, {"online_count", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_31[] = {{"realm", FieldType::Text, -1}, {"email_hint", FieldType::Text, -1}};
constexpr FieldRow kEventFields_32[] = {{"registration_id", FieldType::Id16, -1}, {"expires_at", FieldType::Seconds, -1}};
constexpr FieldRow kEventFields_33[] = {{"registration_id", FieldType::Id16, -1}, {"expires_at", FieldType::Seconds, -1}};
constexpr FieldRow kEventFields_34[] = {{"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_35[] = {{"registration_id", FieldType::Id16, -1}, {"user_id", FieldType::Text, -1}};
constexpr FieldRow kEventFields_36[] = {{"registration_id", FieldType::Id16, -1}, {"user_id", FieldType::Text, -1}, {"user_key_fingerprint", FieldType::Fingerprint, -1}, {"device_list_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_37[] = {{"registration_id", FieldType::Id16, -1}, {"step", FieldType::Enum, 14}, {"error_code", FieldType::Enum, 0}, {"retry_after", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_38[] = {{"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_39[] = {{"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_40[] = {{"realm", FieldType::Text, -1}, {"email_hint", FieldType::Text, -1}};
constexpr FieldRow kEventFields_41[] = {{"pairing_id", FieldType::Id16, -1}, {"expires_at", FieldType::Seconds, -1}};
constexpr FieldRow kEventFields_42[] = {{"pairing_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_43[] = {{"pairing_id", FieldType::Id16, -1}, {"user_key_fingerprint", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_44[] = {{"pairing_id", FieldType::Id16, -1}, {"user_key_fingerprint", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_45[] = {{"pairing_id", FieldType::Id16, -1}, {"outcome", FieldType::Enum, 16}};
constexpr FieldRow kEventFields_46[] = {{"pairing_id", FieldType::Id16, -1}, {"user_id", FieldType::Text, -1}, {"device_list_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_47[] = {{"pairing_id", FieldType::Id16, -1}, {"reason", FieldType::Enum, 17}};
constexpr FieldRow kEventFields_48[] = {{"pairing_id", FieldType::Id16, -1}, {"step", FieldType::Enum, 15}, {"error_code", FieldType::Enum, 0}, {"retry_after", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_49[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}, {"device_class", FieldType::Enum, 7}, {"client_address", FieldType::Text, -1}};
constexpr FieldRow kEventFields_50[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}, {"replaced_device_id", FieldType::Id32, -1}, {"device_list_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_51[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 18}};
constexpr FieldRow kEventFields_52[] = {{"pairing_id", FieldType::Id16, -1}, {"error_code", FieldType::Enum, 0}};
constexpr FieldRow kEventFields_53[] = {{"pairing_id", FieldType::Id16, -1}, {"outcome", FieldType::Enum, 16}, {"resolved_by_device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_54[] = {{"target_device_id", FieldType::Id32, -1}, {"application", FieldType::Text, -1}};
constexpr FieldRow kEventFields_55[] = {{"session_id", FieldType::Id16, -1}, {"target_device_id", FieldType::Id32, -1}, {"leg_node", FieldType::Text, -1}};
constexpr FieldRow kEventFields_56[] = {{"target_device_id", FieldType::Id32, -1}, {"error_code", FieldType::Enum, 0}, {"retry_after", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_57[] = {{"session_id", FieldType::Id16, -1}, {"from_device_id", FieldType::Id32, -1}, {"application", FieldType::Text, -1}, {"leg_node", FieldType::Text, -1}};
constexpr FieldRow kEventFields_58[] = {{"session_id", FieldType::Id16, -1}, {"from_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 19}};
constexpr FieldRow kEventFields_59[] = {{"node", FieldType::Text, -1}, {"relay_version", FieldType::Text, -1}};
constexpr FieldRow kEventFields_60[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"client_version", FieldType::Text, -1}, {"compatible", FieldType::Boolean, -1}};
constexpr FieldRow kEventFields_61[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}};
constexpr FieldRow kEventFields_62[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"limit", FieldType::Enum, 21}};
constexpr FieldRow kEventFields_63[] = {{"node", FieldType::Text, -1}};
constexpr FieldRow kEventFields_64[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"reason", FieldType::Enum, 6}};
constexpr FieldRow kEventFields_65[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"error_code", FieldType::Enum, 0}};
constexpr FieldRow kEventFields_66[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"reason", FieldType::Enum, 3}};
constexpr FieldRow kEventFields_67[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"device_state", FieldType::Enum, 8}, {"ap_version", FieldType::Text, -1}, {"os_version", FieldType::Text, -1}};
constexpr FieldRow kEventFields_68[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"reason", FieldType::Enum, 3}};
constexpr FieldRow kEventFields_69[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"registration_id", FieldType::Id16, -1}, {"step", FieldType::Enum, 24}, {"email_hint", FieldType::Text, -1}, {"limit", FieldType::Enum, 22}};
constexpr FieldRow kEventFields_70[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_71[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_72[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"pairing_id", FieldType::Id16, -1}, {"step", FieldType::Enum, 25}, {"email_hint", FieldType::Text, -1}, {"limit", FieldType::Enum, 22}, {"reason", FieldType::Enum, 33}};
constexpr FieldRow kEventFields_73[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}, {"replaced_device_id", FieldType::Id32, -1}, {"device_list_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_74[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_75[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}, {"reason", FieldType::Enum, 12}};
constexpr FieldRow kEventFields_76[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"session_id", FieldType::Id16, -1}, {"target_device_id", FieldType::Id32, -1}, {"application", FieldType::Text, -1}};
constexpr FieldRow kEventFields_77[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"session_id", FieldType::Id16, -1}, {"reason", FieldType::Enum, 3}, {"bytes_to_target", FieldType::Integer, -1}, {"bytes_to_caller", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_78[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"email_kind", FieldType::Enum, 23}, {"email_hint", FieldType::Text, -1}};
constexpr FieldRow kEventFields_79[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}};
constexpr FieldRow kEventFields_80[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}};
constexpr FieldRow kEventFields_81[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}};
constexpr FieldRow kEventFields_82[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"target_realm", FieldType::Text, -1}, {"setting", FieldType::Enum, 26}, {"value", FieldType::Text, -1}};
constexpr FieldRow kEventFields_83[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_84[] = {{"pairing_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_85[] = {{"pairing_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_86[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_87[] = {{"pairing_id", FieldType::Id16, -1}, {"outcome", FieldType::Enum, 27}};
constexpr FieldRow kEventFields_88[] = {{"pairing_id", FieldType::Id16, -1}, {"claimed_by_device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_89[] = {{"platform", FieldType::Enum, 28}, {"request_id", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_90[] = {{"request_id", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_91[] = {{"item_id", FieldType::Id16, -1}, {"target_device_id", FieldType::Id32, -1}, {"size", FieldType::Integer, -1}, {"request_id", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_92[] = {{"count", FieldType::Integer, -1}, {"more", FieldType::Boolean, -1}, {"request_id", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_93[] = {{"count", FieldType::Integer, -1}, {"request_id", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_94[] = {{"pending_items", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_95[] = {{"operation", FieldType::Enum, 30}, {"error_code", FieldType::Enum, 0}, {"retry_after", FieldType::Integer, -1}, {"request_id", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_96[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"platform", FieldType::Enum, 28}};
constexpr FieldRow kEventFields_97[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}};
constexpr FieldRow kEventFields_98[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"platform", FieldType::Enum, 28}, {"reason", FieldType::Enum, 29}};
constexpr FieldRow kEventFields_99[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"item_id", FieldType::Id16, -1}, {"target_device_id", FieldType::Id32, -1}, {"size", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_100[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"count", FieldType::Integer, -1}, {"more", FieldType::Boolean, -1}};
constexpr FieldRow kEventFields_101[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"count", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_102[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"count", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_103[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}, {"reason", FieldType::Enum, 31}};
constexpr FieldRow kEventFields_104[] = {{"pairing_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_105[] = {{"pairing_id", FieldType::Id16, -1}, {"claimed_by_device_id", FieldType::Id32, -1}};
constexpr const FieldRow* kEventFields_106 = nullptr;
constexpr FieldRow kEventFields_107[] = {{"pairing_id", FieldType::Id16, -1}, {"reason", FieldType::Enum, 32}};
constexpr FieldRow kEventFields_108[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_109[] = {{"pairing_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_110[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}};
constexpr FieldRow kEventFields_111[] = {{"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}};

constexpr EventRow kEventRows[] = {
    {"control_connecting", log::Severity::Info, "ap.transport", kEventFields_0, 2},
    {"control_connected", log::Severity::Info, "ap.transport", kEventFields_1, 3},
    {"control_connect_failed", log::Severity::Warning, "ap.transport", kEventFields_2, 3},
    {"control_retry_scheduled", log::Severity::Info, "ap.transport", kEventFields_3, 2},
    {"control_disconnected", log::Severity::Warning, "ap.transport", kEventFields_4, 2},
    {"leg_connecting", log::Severity::Info, "ap.transport", kEventFields_5, 2},
    {"leg_connected", log::Severity::Info, "ap.transport", kEventFields_6, 2},
    {"leg_connect_failed", log::Severity::Warning, "ap.transport", kEventFields_7, 3},
    {"leg_closed", log::Severity::Info, "ap.transport", kEventFields_8, 2},
    {"direct_path_used", log::Severity::Info, "ap.transport", kEventFields_9, 2},
    {"direct_path_not_used", log::Severity::Info, "ap.transport", kEventFields_10, 3},
    {"relay_handshake_started", log::Severity::Info, "ap.secure", kEventFields_11, 1},
    {"relay_handshake_completed", log::Severity::Info, "ap.secure", kEventFields_12, 2},
    {"relay_handshake_failed", log::Severity::Error, "ap.secure", kEventFields_13, 2},
    {"e2e_handshake_started", log::Severity::Info, "ap.secure", kEventFields_14, 3},
    {"e2e_handshake_completed", log::Severity::Info, "ap.secure", kEventFields_15, 4},
    {"e2e_handshake_failed", log::Severity::Warning, "ap.secure", kEventFields_16, 4},
    {"e2e_closed", log::Severity::Info, "ap.secure", kEventFields_17, 5},
    {"device_identity_created", log::Severity::Info, "ap.identity", kEventFields_18, 2},
    {"user_key_created", log::Severity::Info, "ap.identity", kEventFields_19, 1},
    {"user_key_stored", log::Severity::Info, "ap.identity", kEventFields_20, 1},
    {"device_list_signed", log::Severity::Info, "ap.identity", kEventFields_21, 3},
    {"device_list_accepted", log::Severity::Info, "ap.identity", kEventFields_22, 4},
    {"device_list_unchanged", log::Severity::Debug, "ap.identity", kEventFields_23, 3},
    {"device_list_rejected", log::Severity::Warning, "ap.identity", kEventFields_24, 4},
    {"device_list_state_exchanged", log::Severity::Info, "ap.identity", kEventFields_25, 4},
    {"hello_completed", log::Severity::Info, "ap.service", kEventFields_26, 6},
    {"hello_failed", log::Severity::Error, "ap.service", kEventFields_27, 2},
    {"registration_lost", log::Severity::Warning, "ap.service", kEventFields_28, 2},
    {"control_message_rejected", log::Severity::Warning, "ap.service", kEventFields_29, 1},
    {"devices_status_received", log::Severity::Debug, "ap.service", kEventFields_30, 2},
    {"registration_started", log::Severity::Info, "ap.service", kEventFields_31, 2},
    {"registration_created", log::Severity::Info, "ap.service", kEventFields_32, 2},
    {"registration_email_confirmed", log::Severity::Info, "ap.service", kEventFields_33, 2},
    {"registration_code_submitted", log::Severity::Info, "ap.service", kEventFields_34, 1},
    {"registration_code_accepted", log::Severity::Info, "ap.service", kEventFields_35, 2},
    {"registration_completed", log::Severity::Info, "ap.service", kEventFields_36, 4},
    {"registration_failed", log::Severity::Warning, "ap.service", kEventFields_37, 4},
    {"registration_expired", log::Severity::Warning, "ap.service", kEventFields_38, 1},
    {"registration_cancelled", log::Severity::Info, "ap.service", kEventFields_39, 1},
    {"device_add_started", log::Severity::Info, "ap.service", kEventFields_40, 2},
    {"device_add_created", log::Severity::Info, "ap.service", kEventFields_41, 2},
    {"device_add_code_submitted", log::Severity::Info, "ap.service", kEventFields_42, 1},
    {"device_add_code_accepted", log::Severity::Info, "ap.service", kEventFields_43, 2},
    {"device_add_confirmed", log::Severity::Info, "ap.service", kEventFields_44, 2},
    {"device_add_result_received", log::Severity::Info, "ap.service", kEventFields_45, 2},
    {"device_add_completed", log::Severity::Info, "ap.service", kEventFields_46, 3},
    {"device_add_discarded", log::Severity::Error, "ap.service", kEventFields_47, 2},
    {"device_add_failed", log::Severity::Warning, "ap.service", kEventFields_48, 4},
    {"device_add_pending_received", log::Severity::Info, "ap.service", kEventFields_49, 4},
    {"device_add_approved", log::Severity::Info, "ap.service", kEventFields_50, 4},
    {"device_add_rejected", log::Severity::Warning, "ap.service", kEventFields_51, 3},
    {"device_add_approve_failed", log::Severity::Warning, "ap.service", kEventFields_52, 2},
    {"device_add_resolved_received", log::Severity::Info, "ap.service", kEventFields_53, 3},
    {"connect_requested", log::Severity::Info, "ap.service", kEventFields_54, 2},
    {"connect_accepted", log::Severity::Info, "ap.service", kEventFields_55, 3},
    {"connect_failed", log::Severity::Warning, "ap.service", kEventFields_56, 3},
    {"incoming_session_received", log::Severity::Info, "ap.service", kEventFields_57, 4},
    {"incoming_session_refused", log::Severity::Warning, "ap.service", kEventFields_58, 3},
    {"relay_started", log::Severity::Info, "ap.relay", kEventFields_59, 2},
    {"compat_requested", log::Severity::Info, "ap.relay", kEventFields_60, 4},
    {"realms_requested", log::Severity::Info, "ap.relay", kEventFields_61, 2},
    {"request_throttled", log::Severity::Warning, "ap.relay", kEventFields_62, 3},
    {"proxy_header_rejected", log::Severity::Error, "ap.relay", kEventFields_63, 1},
    {"relay_handshake_rejected", log::Severity::Warning, "ap.relay", kEventFields_64, 3},
    {"hello_rejected", log::Severity::Warning, "ap.relay", kEventFields_65, 4},
    {"leg_rejected", log::Severity::Warning, "ap.relay", kEventFields_66, 3},
    {"connect", log::Severity::Info, "ap.audit", kEventFields_67, 9},
    {"disconnect", log::Severity::Info, "ap.audit", kEventFields_68, 7},
    {"register", log::Severity::Info, "ap.audit", kEventFields_69, 10},
    {"account_created", log::Severity::Info, "ap.audit", kEventFields_70, 7},
    {"account_reset", log::Severity::Warning, "ap.audit", kEventFields_71, 7},
    {"device_add", log::Severity::Info, "ap.audit", kEventFields_72, 11},
    {"device_added", log::Severity::Info, "ap.audit", kEventFields_73, 10},
    {"device_list_stored", log::Severity::Info, "ap.audit", kEventFields_74, 8},
    {"device_list_refused", log::Severity::Warning, "ap.audit", kEventFields_75, 9},
    {"session_open", log::Severity::Info, "ap.audit", kEventFields_76, 9},
    {"session_close", log::Severity::Info, "ap.audit", kEventFields_77, 10},
    {"email_failed", log::Severity::Warning, "ap.audit", kEventFields_78, 8},
    {"admin_created", log::Severity::Info, "ap.audit", kEventFields_79, 6},
    {"admin_login", log::Severity::Info, "ap.audit", kEventFields_80, 6},
    {"admin_logout", log::Severity::Info, "ap.audit", kEventFields_81, 6},
    {"write", log::Severity::Info, "ap.audit", kEventFields_82, 9},
    {"pairing_challenge_sent", log::Severity::Info, "ap.service", kEventFields_83, 2},
    {"pairing_challenge_received", log::Severity::Info, "ap.service", kEventFields_84, 1},
    {"pairing_sas_ready", log::Severity::Info, "ap.service", kEventFields_85, 1},
    {"pairing_commit_mismatch", log::Severity::Error, "ap.service", kEventFields_86, 2},
    {"pairing_qr_checked", log::Severity::Info, "ap.service", kEventFields_87, 2},
    {"device_add_claimed_received", log::Severity::Info, "ap.service", kEventFields_88, 2},
    {"push_registered", log::Severity::Info, "ap.service", kEventFields_89, 2},
    {"push_unregistered", log::Severity::Info, "ap.service", kEventFields_90, 1},
    {"mailbox_put_accepted", log::Severity::Info, "ap.service", kEventFields_91, 4},
    {"mailbox_fetched", log::Severity::Info, "ap.service", kEventFields_92, 3},
    {"mailbox_acked", log::Severity::Info, "ap.service", kEventFields_93, 2},
    {"mailbox_available_received", log::Severity::Info, "ap.service", kEventFields_94, 1},
    {"mailbox_failed", log::Severity::Warning, "ap.service", kEventFields_95, 4},
    {"push_register", log::Severity::Info, "ap.audit", kEventFields_96, 7},
    {"push_unregister", log::Severity::Info, "ap.audit", kEventFields_97, 6},
    {"push_wake", log::Severity::Info, "ap.audit", kEventFields_98, 8},
    {"mailbox_put", log::Severity::Info, "ap.audit", kEventFields_99, 9},
    {"mailbox_fetch", log::Severity::Info, "ap.audit", kEventFields_100, 8},
    {"mailbox_ack", log::Severity::Info, "ap.audit", kEventFields_101, 7},
    {"mailbox_expired", log::Severity::Info, "ap.audit", kEventFields_102, 7},
    {"device_add_pending_ignored", log::Severity::Warning, "ap.service", kEventFields_103, 3},
    {"pairing_sas_confirmed", log::Severity::Info, "ap.service", kEventFields_104, 1},
    {"device_add_claimed_ignored", log::Severity::Warning, "ap.service", kEventFields_105, 2},
    {"contact_account_reset_received", log::Severity::Info, "ap.service", kEventFields_106, 0},
    {"device_add_reply_ignored", log::Severity::Warning, "ap.service", kEventFields_107, 2},
    {"device_add_account_sent", log::Severity::Info, "ap.service", kEventFields_108, 2},
    {"device_add_key_signed", log::Severity::Info, "ap.service", kEventFields_109, 1},
    {"device_add_signature_received", log::Severity::Info, "ap.service", kEventFields_110, 2},
    {"device_add_signature_forged", log::Severity::Error, "ap.service", kEventFields_111, 2},
};
