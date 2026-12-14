// @component apssh_events
// @purpose   Vycet udalosti logu apssh (EventId) v poradi katalogu docs/protocols/apssh-log-events.md.
// @depends   -
// @thread    any
//
// GENEROVANO nastrojem tools/apssh/generate_event_catalog.py z tests/fixtures/apssh/log-events.json - NEUPRAVOVAT RUCNE.
#pragma once

#include <cstddef>
#include <cstdint>

namespace ithaca::apssh::events {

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
    RelayHandshakeStarted = 9,   // relay_handshake_started
    RelayHandshakeCompleted = 10,   // relay_handshake_completed
    RelayHandshakeFailed = 11,   // relay_handshake_failed
    E2eHandshakeStarted = 12,   // e2e_handshake_started
    E2eHandshakeCompleted = 13,   // e2e_handshake_completed
    E2eHandshakeFailed = 14,   // e2e_handshake_failed
    E2eClosed = 15,   // e2e_closed
    DeviceIdentityCreated = 16,   // device_identity_created
    UserKeyCreated = 17,   // user_key_created
    UserKeyStored = 18,   // user_key_stored
    DeviceListSigned = 19,   // device_list_signed
    DeviceListAccepted = 20,   // device_list_accepted
    DeviceListUnchanged = 21,   // device_list_unchanged
    DeviceListRejected = 22,   // device_list_rejected
    DeviceListStateExchanged = 23,   // device_list_state_exchanged
    HelloCompleted = 24,   // hello_completed
    HelloFailed = 25,   // hello_failed
    RegistrationLost = 26,   // registration_lost
    ControlMessageRejected = 27,   // control_message_rejected
    DevicesStatusReceived = 28,   // devices_status_received
    RegistrationStarted = 29,   // registration_started
    RegistrationCreated = 30,   // registration_created
    RegistrationEmailConfirmed = 31,   // registration_email_confirmed
    RegistrationCodeSubmitted = 32,   // registration_code_submitted
    RegistrationCodeAccepted = 33,   // registration_code_accepted
    RegistrationCompleted = 34,   // registration_completed
    RegistrationFailed = 35,   // registration_failed
    RegistrationExpired = 36,   // registration_expired
    RegistrationCancelled = 37,   // registration_cancelled
    DeviceAddStarted = 38,   // device_add_started
    DeviceAddCreated = 39,   // device_add_created
    DeviceAddCodeSubmitted = 40,   // device_add_code_submitted
    DeviceAddCodeAccepted = 41,   // device_add_code_accepted
    DeviceAddConfirmed = 42,   // device_add_confirmed
    DeviceAddResultReceived = 43,   // device_add_result_received
    DeviceAddCompleted = 44,   // device_add_completed
    DeviceAddDiscarded = 45,   // device_add_discarded
    DeviceAddFailed = 46,   // device_add_failed
    DeviceAddPendingReceived = 47,   // device_add_pending_received
    DeviceAddApproved = 48,   // device_add_approved
    DeviceAddRejected = 49,   // device_add_rejected
    DeviceAddApproveFailed = 50,   // device_add_approve_failed
    DeviceAddResolvedReceived = 51,   // device_add_resolved_received
    ConnectRequested = 52,   // connect_requested
    ConnectAccepted = 53,   // connect_accepted
    ConnectFailed = 54,   // connect_failed
    IncomingSessionReceived = 55,   // incoming_session_received
    IncomingSessionRefused = 56,   // incoming_session_refused
    SshStarted = 57,   // ssh_started
    SshAuthenticationRequested = 58,   // ssh_authentication_requested
    SshAuthenticated = 59,   // ssh_authenticated
    SshAuthenticationFailed = 60,   // ssh_authentication_failed
    AccessGranted = 61,   // access_granted
    AccessEnded = 62,   // access_ended
    AccessBlocked = 63,   // access_blocked
    ChannelOpened = 64,   // channel_opened
    ExecStarted = 65,   // exec_started
    ExecFinished = 66,   // exec_finished
    ChannelClosed = 67,   // channel_closed
    SessionClosed = 68,   // session_closed
    RelayStarted = 69,   // relay_started
    CompatRequested = 70,   // compat_requested
    RealmsRequested = 71,   // realms_requested
    RequestThrottled = 72,   // request_throttled
    ProxyHeaderRejected = 73,   // proxy_header_rejected
    RelayHandshakeRejected = 74,   // relay_handshake_rejected
    HelloRejected = 75,   // hello_rejected
    LegRejected = 76,   // leg_rejected
    Connect = 77,   // connect
    Disconnect = 78,   // disconnect
    Register = 79,   // register
    AccountCreated = 80,   // account_created
    AccountReset = 81,   // account_reset
    DeviceAdd = 82,   // device_add
    DeviceAdded = 83,   // device_added
    DeviceListStored = 84,   // device_list_stored
    DeviceListRefused = 85,   // device_list_refused
    SessionOpen = 86,   // session_open
    SessionClose = 87,   // session_close
    EmailFailed = 88,   // email_failed
    AdminCreated = 89,   // admin_created
    AdminLogin = 90,   // admin_login
    AdminLogout = 91,   // admin_logout
    Write = 92,   // write
    ChatSessionOpened = 93,   // chat_session_opened
    ChatSessionClosed = 94,   // chat_session_closed
    ChatSessionRefused = 95,   // chat_session_refused
    ChatFrameRefused = 96,   // chat_frame_refused
    ChatStoreFailed = 97,   // chat_store_failed
};

// Pocet udalosti katalogu.
inline constexpr size_t kEventCount = 98;

// Nejdelsi mozna zprava katalogu v bajtech UTF-8 (pole na nejvetsich delkach).
inline constexpr size_t kEventMessageMaxBytes = 2554;

}  // namespace ithaca::apssh::events
