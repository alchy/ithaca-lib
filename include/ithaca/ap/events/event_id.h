// @component ap_events
// @purpose   Vycet udalosti logu ap (EventId) v poradi katalogu docs/protocols/ap-log-events.md.
// @depends   -
// @thread    any
//
// GENEROVANO nastrojem tools/ap/generate_event_catalog.py z tests/fixtures/ap/log-events.json - NEUPRAVOVAT RUCNE.
#pragma once

#include <cstddef>
#include <cstdint>

namespace ithaca::ap::events {

// Udalost katalogu. Hodnota = poradi v katalogu (od 0).
enum class EventId : uint16_t {
    ControlConnecting = 0,   // control_connecting
    ControlConnected = 1,   // control_connected
    ControlConnectFailed = 2,   // control_connect_failed
    ControlRetryScheduled = 3,   // control_retry_scheduled
    ControlDisconnected = 4,   // control_disconnected
    LegConnecting = 5,   // leg_connecting
    LegConnected = 6,   // leg_connected
    LegConnectFailed = 7,   // leg_connect_failed
    LegClosed = 8,   // leg_closed
    DirectPathUsed = 9,   // direct_path_used
    DirectPathNotUsed = 10,   // direct_path_not_used
    RelayHandshakeStarted = 11,   // relay_handshake_started
    RelayHandshakeCompleted = 12,   // relay_handshake_completed
    RelayHandshakeFailed = 13,   // relay_handshake_failed
    E2eHandshakeStarted = 14,   // e2e_handshake_started
    E2eHandshakeCompleted = 15,   // e2e_handshake_completed
    E2eHandshakeFailed = 16,   // e2e_handshake_failed
    E2eClosed = 17,   // e2e_closed
    DeviceIdentityCreated = 18,   // device_identity_created
    UserKeyCreated = 19,   // user_key_created
    UserKeyStored = 20,   // user_key_stored
    DeviceListSigned = 21,   // device_list_signed
    DeviceListAccepted = 22,   // device_list_accepted
    DeviceListUnchanged = 23,   // device_list_unchanged
    DeviceListRejected = 24,   // device_list_rejected
    DeviceListStateExchanged = 25,   // device_list_state_exchanged
    HelloCompleted = 26,   // hello_completed
    HelloFailed = 27,   // hello_failed
    RegistrationLost = 28,   // registration_lost
    ControlMessageRejected = 29,   // control_message_rejected
    DevicesStatusReceived = 30,   // devices_status_received
    RegistrationStarted = 31,   // registration_started
    RegistrationCreated = 32,   // registration_created
    RegistrationEmailConfirmed = 33,   // registration_email_confirmed
    RegistrationCodeSubmitted = 34,   // registration_code_submitted
    RegistrationCodeAccepted = 35,   // registration_code_accepted
    RegistrationCompleted = 36,   // registration_completed
    RegistrationFailed = 37,   // registration_failed
    RegistrationExpired = 38,   // registration_expired
    RegistrationCancelled = 39,   // registration_cancelled
    DeviceAddStarted = 40,   // device_add_started
    DeviceAddCreated = 41,   // device_add_created
    DeviceAddCodeSubmitted = 42,   // device_add_code_submitted
    DeviceAddCodeAccepted = 43,   // device_add_code_accepted
    DeviceAddConfirmed = 44,   // device_add_confirmed
    DeviceAddResultReceived = 45,   // device_add_result_received
    DeviceAddCompleted = 46,   // device_add_completed
    DeviceAddDiscarded = 47,   // device_add_discarded
    DeviceAddFailed = 48,   // device_add_failed
    DeviceAddPendingReceived = 49,   // device_add_pending_received
    DeviceAddApproved = 50,   // device_add_approved
    DeviceAddRejected = 51,   // device_add_rejected
    DeviceAddApproveFailed = 52,   // device_add_approve_failed
    DeviceAddResolvedReceived = 53,   // device_add_resolved_received
    ConnectRequested = 54,   // connect_requested
    ConnectAccepted = 55,   // connect_accepted
    ConnectFailed = 56,   // connect_failed
    IncomingSessionReceived = 57,   // incoming_session_received
    IncomingSessionRefused = 58,   // incoming_session_refused
    RelayStarted = 59,   // relay_started
    CompatRequested = 60,   // compat_requested
    RealmsRequested = 61,   // realms_requested
    RequestThrottled = 62,   // request_throttled
    ProxyHeaderRejected = 63,   // proxy_header_rejected
    RelayHandshakeRejected = 64,   // relay_handshake_rejected
    HelloRejected = 65,   // hello_rejected
    LegRejected = 66,   // leg_rejected
    Connect = 67,   // connect
    Disconnect = 68,   // disconnect
    Register = 69,   // register
    AccountCreated = 70,   // account_created
    AccountReset = 71,   // account_reset
    DeviceAdd = 72,   // device_add
    DeviceAdded = 73,   // device_added
    DeviceListStored = 74,   // device_list_stored
    DeviceListRefused = 75,   // device_list_refused
    SessionOpen = 76,   // session_open
    SessionClose = 77,   // session_close
    EmailFailed = 78,   // email_failed
    AdminCreated = 79,   // admin_created
    AdminLogin = 80,   // admin_login
    AdminLogout = 81,   // admin_logout
    Write = 82,   // write
    PairingChallengeSent = 83,   // pairing_challenge_sent
    PairingChallengeReceived = 84,   // pairing_challenge_received
    PairingSasReady = 85,   // pairing_sas_ready
    PairingCommitMismatch = 86,   // pairing_commit_mismatch
    PairingQrChecked = 87,   // pairing_qr_checked
    DeviceAddClaimedReceived = 88,   // device_add_claimed_received
    PushRegistered = 89,   // push_registered
    PushUnregistered = 90,   // push_unregistered
    MailboxPutAccepted = 91,   // mailbox_put_accepted
    MailboxFetched = 92,   // mailbox_fetched
    MailboxAcked = 93,   // mailbox_acked
    MailboxAvailableReceived = 94,   // mailbox_available_received
    MailboxFailed = 95,   // mailbox_failed
    PushRegister = 96,   // push_register
    PushUnregister = 97,   // push_unregister
    PushWake = 98,   // push_wake
    MailboxPut = 99,   // mailbox_put
    MailboxFetch = 100,   // mailbox_fetch
    MailboxAck = 101,   // mailbox_ack
    MailboxExpired = 102,   // mailbox_expired
    DeviceAddPendingIgnored = 103,   // device_add_pending_ignored
    PairingSasConfirmed = 104,   // pairing_sas_confirmed
    DeviceAddClaimedIgnored = 105,   // device_add_claimed_ignored
    ContactAccountResetReceived = 106,   // contact_account_reset_received
    DeviceAddReplyIgnored = 107,   // device_add_reply_ignored
    DeviceAddAccountSent = 108,   // device_add_account_sent
    DeviceAddKeySigned = 109,   // device_add_key_signed
    DeviceAddSignatureReceived = 110,   // device_add_signature_received
    DeviceAddSignatureForged = 111,   // device_add_signature_forged
};

// Pocet udalosti katalogu.
inline constexpr size_t kEventCount = 112;

// Nejdelsi mozna zprava katalogu v bajtech UTF-8 (pole na nejvetsich delkach).
inline constexpr size_t kEventMessageMaxBytes = 2551;

}  // namespace ithaca::ap::events
