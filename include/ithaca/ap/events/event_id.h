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
    ContactRequestSent = 59,   // contact_request_sent
    ContactRequestFailed = 60,   // contact_request_failed
    ContactNotificationReceived = 61,   // contact_notification_received
    RelayStarted = 62,   // relay_started
    CompatRequested = 63,   // compat_requested
    RealmsRequested = 64,   // realms_requested
    RequestThrottled = 65,   // request_throttled
    ProxyHeaderRejected = 66,   // proxy_header_rejected
    RelayHandshakeRejected = 67,   // relay_handshake_rejected
    HelloRejected = 68,   // hello_rejected
    LegRejected = 69,   // leg_rejected
    Connect = 70,   // connect
    Disconnect = 71,   // disconnect
    Register = 72,   // register
    AccountCreated = 73,   // account_created
    AccountReset = 74,   // account_reset
    DeviceAdd = 75,   // device_add
    DeviceAdded = 76,   // device_added
    DeviceListStored = 77,   // device_list_stored
    DeviceListRefused = 78,   // device_list_refused
    Invite = 79,   // invite
    Contact = 80,   // contact
    SessionOpen = 81,   // session_open
    SessionClose = 82,   // session_close
    EmailFailed = 83,   // email_failed
    AdminCreated = 84,   // admin_created
    AdminLogin = 85,   // admin_login
    AdminLogout = 86,   // admin_logout
    Write = 87,   // write
};

// Pocet udalosti katalogu.
inline constexpr size_t kEventCount = 88;

// Nejdelsi mozna zprava katalogu v bajtech UTF-8 (pole na nejvetsich delkach).
inline constexpr size_t kEventMessageMaxBytes = 2551;

}  // namespace ithaca::ap::events
