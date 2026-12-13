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
    DeviceIdentityCreated = 15,   // device_identity_created
    UserKeyCreated = 16,   // user_key_created
    UserKeyStored = 17,   // user_key_stored
    DeviceListSigned = 18,   // device_list_signed
    DeviceListAccepted = 19,   // device_list_accepted
    DeviceListUnchanged = 20,   // device_list_unchanged
    DeviceListRejected = 21,   // device_list_rejected
    DeviceListStateExchanged = 22,   // device_list_state_exchanged
    HelloCompleted = 23,   // hello_completed
    HelloFailed = 24,   // hello_failed
    RegistrationLost = 25,   // registration_lost
    ControlMessageRejected = 26,   // control_message_rejected
    DevicesStatusReceived = 27,   // devices_status_received
    RegistrationStarted = 28,   // registration_started
    RegistrationCreated = 29,   // registration_created
    RegistrationEmailConfirmed = 30,   // registration_email_confirmed
    RegistrationCodeSubmitted = 31,   // registration_code_submitted
    RegistrationCodeAccepted = 32,   // registration_code_accepted
    RegistrationCompleted = 33,   // registration_completed
    RegistrationFailed = 34,   // registration_failed
    RegistrationExpired = 35,   // registration_expired
    RegistrationCancelled = 36,   // registration_cancelled
    DeviceAddStarted = 37,   // device_add_started
    DeviceAddCreated = 38,   // device_add_created
    DeviceAddCodeSubmitted = 39,   // device_add_code_submitted
    DeviceAddCodeAccepted = 40,   // device_add_code_accepted
    DeviceAddConfirmed = 41,   // device_add_confirmed
    DeviceAddResultReceived = 42,   // device_add_result_received
    DeviceAddCompleted = 43,   // device_add_completed
    DeviceAddDiscarded = 44,   // device_add_discarded
    DeviceAddFailed = 45,   // device_add_failed
    DeviceAddPendingReceived = 46,   // device_add_pending_received
    DeviceAddApproved = 47,   // device_add_approved
    DeviceAddRejected = 48,   // device_add_rejected
    DeviceAddApproveFailed = 49,   // device_add_approve_failed
    DeviceAddResolvedReceived = 50,   // device_add_resolved_received
    ConnectRequested = 51,   // connect_requested
    ConnectAccepted = 52,   // connect_accepted
    ConnectFailed = 53,   // connect_failed
    IncomingSessionReceived = 54,   // incoming_session_received
    IncomingSessionRefused = 55,   // incoming_session_refused
    SshStarted = 56,   // ssh_started
    SshAuthenticationRequested = 57,   // ssh_authentication_requested
    SshAuthenticated = 58,   // ssh_authenticated
    SshAuthenticationFailed = 59,   // ssh_authentication_failed
    AccessGranted = 60,   // access_granted
    AccessEnded = 61,   // access_ended
    AccessBlocked = 62,   // access_blocked
    ChannelOpened = 63,   // channel_opened
    ExecStarted = 64,   // exec_started
    ExecFinished = 65,   // exec_finished
    ChannelClosed = 66,   // channel_closed
    SessionClosed = 67,   // session_closed
    RelayStarted = 68,   // relay_started
    CompatRequested = 69,   // compat_requested
    RealmsRequested = 70,   // realms_requested
    RequestThrottled = 71,   // request_throttled
    ProxyHeaderRejected = 72,   // proxy_header_rejected
    RelayHandshakeRejected = 73,   // relay_handshake_rejected
    HelloRejected = 74,   // hello_rejected
    LegRejected = 75,   // leg_rejected
    Connect = 76,   // connect
    Disconnect = 77,   // disconnect
    Register = 78,   // register
    AccountCreated = 79,   // account_created
    AccountReset = 80,   // account_reset
    DeviceAdd = 81,   // device_add
    DeviceAdded = 82,   // device_added
    DeviceListStored = 83,   // device_list_stored
    DeviceListRefused = 84,   // device_list_refused
    SessionOpen = 85,   // session_open
    SessionClose = 86,   // session_close
    EmailFailed = 87,   // email_failed
    AdminCreated = 88,   // admin_created
    AdminLogin = 89,   // admin_login
    AdminLogout = 90,   // admin_logout
    Write = 91,   // write
};

// Pocet udalosti katalogu.
inline constexpr size_t kEventCount = 92;

// Nejdelsi mozna zprava katalogu v bajtech UTF-8 (pole na nejvetsich delkach).
inline constexpr size_t kEventMessageMaxBytes = 2554;

}  // namespace ithaca::apssh::events
