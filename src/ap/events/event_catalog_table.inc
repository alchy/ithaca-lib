// GENEROVANO nastrojem tools/ap/generate_event_catalog.py z tests/fixtures/ap/log-events.json - NEUPRAVOVAT RUCNE.
// Vklada ho jen src/ap/events/event.cpp (typy EnumRow, FieldRow a EventRow jsou definovane tam).

constexpr const char* kEnumValues_error_code[] = {"version_incompatible", "realm_unknown", "realm_full", "realm_locked", "bad_code", "throttled", "expired", "peer_offline", "already_resolved", "stale_list", "not_allowed", "invalid", "unknown_type", "unavailable", "invite_invalid", "invite_expired", "contact_limit", "device_limit"};
constexpr const char* kEnumValues_outcome[] = {"ok", "email_failed", "version_incompatible", "realm_unknown", "realm_full", "realm_locked", "bad_code", "throttled", "expired", "peer_offline", "already_resolved", "stale_list", "not_allowed", "invalid", "unknown_type", "unavailable", "invite_invalid", "invite_expired", "contact_limit", "device_limit"};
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
constexpr const char* kEnumValues_device_add_step[] = {"request", "confirm", "result"};
constexpr const char* kEnumValues_device_add_outcome[] = {"approved", "rejected", "expired"};
constexpr const char* kEnumValues_device_add_discard[] = {"not_confirmed", "list_rejected", "user_key_mismatch", "unwrap_failed"};
constexpr const char* kEnumValues_device_add_rejection[] = {"user_rejected", "device_id_mismatch", "key_agreement_signature_invalid"};
constexpr const char* kEnumValues_session_refusal[] = {"role_client", "unknown_device", "self"};
constexpr const char* kEnumValues_message_rejection[] = {"invalid", "unknown_type", "too_large", "unexpected_reply"};
constexpr const char* kEnumValues_throttle_limit[] = {"compat", "realms", "registration_address", "registration_email", "device_add_address", "totp"};
constexpr const char* kEnumValues_audit_limit[] = {"", "registration_address", "registration_email", "device_add_address", "totp", "invite_create_account", "invite_fetch_device", "invite_fetch_address", "invite_accept_device"};
constexpr const char* kEnumValues_email_kind[] = {"registration", "account_reset", "device_added"};
constexpr const char* kEnumValues_audit_register_step[] = {"register", "email_sent", "email_confirmed", "confirm", "account_init", "expired", "cancelled"};
constexpr const char* kEnumValues_audit_device_add_step[] = {"request", "confirm", "approve", "reject", "expired"};
constexpr const char* kEnumValues_contact_operation[] = {"invite_create", "invite_cancel", "invite_fetch", "invite_accept", "invite_reject", "invite_done", "invite_status", "contact_remove", "contact_list"};
constexpr const char* kEnumValues_contact_notification[] = {"invite_request", "invite_cancelled", "invite_result"};
constexpr const char* kEnumValues_audit_invite_step[] = {"create", "cancel", "fetch", "accept", "reject", "done", "status", "expired"};
constexpr const char* kEnumValues_audit_contact_step[] = {"created", "removed", "listed"};
constexpr const char* kEnumValues_write_setting[] = {"slots_total", "locked"};

constexpr EnumRow kEnumRows[] = {
    {"error_code", kEnumValues_error_code, 18},
    {"outcome", kEnumValues_outcome, 20},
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
    {"device_add_step", kEnumValues_device_add_step, 3},
    {"device_add_outcome", kEnumValues_device_add_outcome, 3},
    {"device_add_discard", kEnumValues_device_add_discard, 4},
    {"device_add_rejection", kEnumValues_device_add_rejection, 3},
    {"session_refusal", kEnumValues_session_refusal, 3},
    {"message_rejection", kEnumValues_message_rejection, 4},
    {"throttle_limit", kEnumValues_throttle_limit, 6},
    {"audit_limit", kEnumValues_audit_limit, 9},
    {"email_kind", kEnumValues_email_kind, 3},
    {"audit_register_step", kEnumValues_audit_register_step, 7},
    {"audit_device_add_step", kEnumValues_audit_device_add_step, 5},
    {"contact_operation", kEnumValues_contact_operation, 9},
    {"contact_notification", kEnumValues_contact_notification, 3},
    {"audit_invite_step", kEnumValues_audit_invite_step, 8},
    {"audit_contact_step", kEnumValues_audit_contact_step, 3},
    {"write_setting", kEnumValues_write_setting, 2},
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
constexpr FieldRow kEventFields_59[] = {{"operation", FieldType::Enum, 26}};
constexpr FieldRow kEventFields_60[] = {{"operation", FieldType::Enum, 26}, {"error_code", FieldType::Enum, 0}, {"retry_after", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_61[] = {{"notification", FieldType::Enum, 27}};
constexpr FieldRow kEventFields_62[] = {{"node", FieldType::Text, -1}, {"relay_version", FieldType::Text, -1}};
constexpr FieldRow kEventFields_63[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"client_version", FieldType::Text, -1}, {"compatible", FieldType::Boolean, -1}};
constexpr FieldRow kEventFields_64[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}};
constexpr FieldRow kEventFields_65[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"limit", FieldType::Enum, 21}};
constexpr FieldRow kEventFields_66[] = {{"node", FieldType::Text, -1}};
constexpr FieldRow kEventFields_67[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"reason", FieldType::Enum, 6}};
constexpr FieldRow kEventFields_68[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"error_code", FieldType::Enum, 0}};
constexpr FieldRow kEventFields_69[] = {{"node", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"reason", FieldType::Enum, 3}};
constexpr FieldRow kEventFields_70[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"device_state", FieldType::Enum, 8}, {"ap_version", FieldType::Text, -1}, {"os_version", FieldType::Text, -1}};
constexpr FieldRow kEventFields_71[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"reason", FieldType::Enum, 3}};
constexpr FieldRow kEventFields_72[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"registration_id", FieldType::Id16, -1}, {"step", FieldType::Enum, 24}, {"email_hint", FieldType::Text, -1}, {"limit", FieldType::Enum, 22}};
constexpr FieldRow kEventFields_73[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_74[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"registration_id", FieldType::Id16, -1}};
constexpr FieldRow kEventFields_75[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"pairing_id", FieldType::Id16, -1}, {"step", FieldType::Enum, 25}, {"email_hint", FieldType::Text, -1}, {"limit", FieldType::Enum, 22}};
constexpr FieldRow kEventFields_76[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"pairing_id", FieldType::Id16, -1}, {"new_device_id", FieldType::Id32, -1}, {"replaced_device_id", FieldType::Id32, -1}, {"device_list_version", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_77[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}};
constexpr FieldRow kEventFields_78[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"version", FieldType::Integer, -1}, {"list_hash", FieldType::Fingerprint, -1}, {"reason", FieldType::Enum, 12}};
constexpr FieldRow kEventFields_79[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"step", FieldType::Enum, 28}, {"limit", FieldType::Enum, 22}};
constexpr FieldRow kEventFields_80[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"step", FieldType::Enum, 29}};
constexpr FieldRow kEventFields_81[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"session_id", FieldType::Id16, -1}, {"target_device_id", FieldType::Id32, -1}, {"application", FieldType::Text, -1}};
constexpr FieldRow kEventFields_82[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"session_id", FieldType::Id16, -1}, {"reason", FieldType::Enum, 3}, {"bytes_to_target", FieldType::Integer, -1}, {"bytes_to_caller", FieldType::Integer, -1}};
constexpr FieldRow kEventFields_83[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"email_kind", FieldType::Enum, 23}, {"email_hint", FieldType::Text, -1}};
constexpr FieldRow kEventFields_84[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}};
constexpr FieldRow kEventFields_85[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}};
constexpr FieldRow kEventFields_86[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}};
constexpr FieldRow kEventFields_87[] = {{"realm", FieldType::Text, -1}, {"node", FieldType::Text, -1}, {"device_id", FieldType::Id32, -1}, {"user_id", FieldType::Text, -1}, {"client_address", FieldType::Text, -1}, {"outcome", FieldType::Enum, 1}, {"target_realm", FieldType::Text, -1}, {"setting", FieldType::Enum, 30}, {"value", FieldType::Text, -1}};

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
    {"contact_request_sent", log::Severity::Info, "ap.service", kEventFields_59, 1},
    {"contact_request_failed", log::Severity::Warning, "ap.service", kEventFields_60, 3},
    {"contact_notification_received", log::Severity::Info, "ap.service", kEventFields_61, 1},
    {"relay_started", log::Severity::Info, "ap.relay", kEventFields_62, 2},
    {"compat_requested", log::Severity::Info, "ap.relay", kEventFields_63, 4},
    {"realms_requested", log::Severity::Info, "ap.relay", kEventFields_64, 2},
    {"request_throttled", log::Severity::Warning, "ap.relay", kEventFields_65, 3},
    {"proxy_header_rejected", log::Severity::Error, "ap.relay", kEventFields_66, 1},
    {"relay_handshake_rejected", log::Severity::Warning, "ap.relay", kEventFields_67, 3},
    {"hello_rejected", log::Severity::Warning, "ap.relay", kEventFields_68, 4},
    {"leg_rejected", log::Severity::Warning, "ap.relay", kEventFields_69, 3},
    {"connect", log::Severity::Info, "ap.audit", kEventFields_70, 9},
    {"disconnect", log::Severity::Info, "ap.audit", kEventFields_71, 7},
    {"register", log::Severity::Info, "ap.audit", kEventFields_72, 10},
    {"account_created", log::Severity::Info, "ap.audit", kEventFields_73, 7},
    {"account_reset", log::Severity::Warning, "ap.audit", kEventFields_74, 7},
    {"device_add", log::Severity::Info, "ap.audit", kEventFields_75, 10},
    {"device_added", log::Severity::Info, "ap.audit", kEventFields_76, 10},
    {"device_list_stored", log::Severity::Info, "ap.audit", kEventFields_77, 8},
    {"device_list_refused", log::Severity::Warning, "ap.audit", kEventFields_78, 9},
    {"invite", log::Severity::Info, "ap.audit", kEventFields_79, 8},
    {"contact", log::Severity::Info, "ap.audit", kEventFields_80, 7},
    {"session_open", log::Severity::Info, "ap.audit", kEventFields_81, 9},
    {"session_close", log::Severity::Info, "ap.audit", kEventFields_82, 10},
    {"email_failed", log::Severity::Warning, "ap.audit", kEventFields_83, 8},
    {"admin_created", log::Severity::Info, "ap.audit", kEventFields_84, 6},
    {"admin_login", log::Severity::Info, "ap.audit", kEventFields_85, 6},
    {"admin_logout", log::Severity::Info, "ap.audit", kEventFields_86, 6},
    {"write", log::Severity::Info, "ap.audit", kEventFields_87, 9},
};
