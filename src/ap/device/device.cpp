// @component ap_device
// @purpose   Fasada L6: Device a Session - vlakno sluzby nad ridicim spojenim, ukladani uctu a seznamu do profilu, fronta udalosti, relace.
// @depends   log, ap_secure, ap_identity, ap_transport, ap_connection, net
// @thread    any
#include <ithaca/ap/device/device.h>

#include "direct.h"
#include <ithaca/ap/device/punch.h>
#include <ithaca/ap/device/route_share.h>
#include <ithaca/net/system_proxy.h>

#include <ithaca/ap/connection/compat.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/transport/link_runner.h>
#include <ithaca/log/app_log.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <thread>
#include <utility>

namespace ithaca::ap::device {

namespace {

using Clock = std::chrono::steady_clock;
using LinkPhase = connection::ControlConnection::LinkPhase;

// Jak dlouho ceka prichozi zadost na rozhodnuti aplikace (relay drzi nohu 30 s).
constexpr uint64_t kIncomingLifetimeMs = 30000;
// Krok cekani vlakna sluzby na udalosti spojeni (mez reakce na disconnect()).
constexpr int kServicePollMs = 200;

template <typename... Handlers>
struct Overloaded : Handlers... {
    using Handlers::operator()...;
};
template <typename... Handlers>
Overloaded(Handlers...) -> Overloaded<Handlers...>;

Clock::time_point deadlineAfter(int timeout_ms) {
    return timeout_ms < 0 ? Clock::time_point::max() : Clock::now() + std::chrono::milliseconds(timeout_ms);
}

int remainingMs(Clock::time_point deadline) {
    if (deadline == Clock::time_point::max()) return -1;
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
    return left <= 0 ? 0 : static_cast<int>(left);
}

std::optional<secure::Fingerprint> safetyCodeOf(const crypto::P256PublicKey& user_public_key) {
    const Result<secure::Fingerprint> code = secure::userKeyFingerprint(user_public_key);
    return code.ok() ? std::optional<secure::Fingerprint>(code.value()) : std::nullopt;
}

std::optional<identity::DeviceList> listOf(const std::optional<control::ClientAccount>& account) {
    if (!account.has_value()) return std::nullopt;
    const Result<identity::SignedDeviceList> envelope = identity::decodeSignedDeviceList(account->signed_device_list);
    if (!envelope.ok()) return std::nullopt;
    Result<identity::DeviceList> list = identity::parseDeviceList(envelope.value().list_bytes);
    if (!list.ok()) return std::nullopt;
    return list.take();
}

log::Severity severityOf(const std::string& level) {
    if (level == "debug") return log::Severity::Debug;
    if (level == "warning") return log::Severity::Warning;
    if (level == "error") return log::Severity::Error;
    if (level == "off") return log::Severity::Off;
    return log::Severity::Info;
}

Status validateSecondaryRelay(const transport::RelayEndpoint& endpoint,
                              const std::optional<crypto::X25519PublicKey>& primary_service_key) {
    if (endpoint.host.empty()) {
        return makeError(ErrorCode::InvalidArgument, "secondary relay host is empty");
    }
    const Result<transport::RelayAddress> parsed = transport::RelayAddress::parse(endpoint.host);
    if (!parsed.ok()) return parsed.error();
    if (!endpoint.service_key.has_value()) {
        return makeError(ErrorCode::InvalidArgument, "secondary relay requires a pinned service key");
    }
    if (*endpoint.service_key == crypto::X25519PublicKey{}) {
        return makeError(ErrorCode::InvalidArgument, "secondary relay service key must not be all zeros");
    }
    if (primary_service_key.has_value() && *endpoint.service_key == *primary_service_key) {
        return makeError(ErrorCode::VerificationFailed, "secondary relay must not share the primary service key");
    }
    return okStatus();
}

Status validatePrimaryPin(const crypto::X25519PublicKey& pin,
                          const std::optional<transport::RelayEndpoint>& secondary) {
    if (pin == crypto::X25519PublicKey{}) {
        return makeError(ErrorCode::InvalidArgument, "primary_service_key_pin must not be all zeros");
    }
    if (secondary.has_value() && secondary->service_key.has_value() && *secondary->service_key == pin) {
        return makeError(ErrorCode::VerificationFailed, "primary_service_key_pin must not match secondary relay key");
    }
    return okStatus();
}

}  // namespace

const char* eventName(const Event& event) noexcept {
    return std::visit(Overloaded{
                          [](const ConnectionChanged&) { return "connection_changed"; },
                          [](const Connected&) { return "connected"; },
                          [](const AccountLost&) { return "account_lost"; },
                          [](const RegistrationStarted&) { return "registration_started"; },
                          [](const RegistrationEmailConfirmed&) { return "registration_email_confirmed"; },
                          [](const RegistrationCompleted&) { return "registration_completed"; },
                          [](const RegistrationEnded&) { return "registration_ended"; },
                          [](const DeviceAddStarted&) { return "device_add_started"; },
                          [](const PairingCodeReady&) { return "pairing_code_ready"; },
                          [](const DeviceAddCompleted&) { return "device_add_completed"; },
                          [](const DeviceAddEnded&) { return "device_add_ended"; },
                          [](const DeviceAddRequested&) { return "device_add_requested"; },
                          [](const DeviceAddResolved&) { return "device_add_resolved"; },
                          [](const DevicesChanged&) { return "devices_changed"; },
                          [](const IncomingSession&) { return "incoming_session"; },
                          [](const OperationFailed&) { return "operation_failed"; },
                          [](const StorageFailed&) { return "storage_failed"; },
                          [](const InviteCreated&) { return "invite_created"; },
                          [](const InviteCancelCompleted&) { return "invite_cancel_completed"; },
                          [](const InviteFetched&) { return "invite_fetched"; },
                          [](const InviteAccepted&) { return "invite_accepted"; },
                          [](const InviteCompleted&) { return "invite_completed"; },
                          [](const InviteRejected&) { return "invite_rejected"; },
                          [](const InviteStatusReceived&) { return "invite_status_received"; },
                          [](const InviteRequestReceived&) { return "invite_request_received"; },
                          [](const InviteResultReceived&) { return "invite_result_received"; },
                          [](const InviteCancelledReceived&) { return "invite_cancelled_received"; },
                          [](const ContactRemoved&) { return "contact_removed"; },
                      },
                      event);
}

const char* pendingOperationName(PendingOperation operation) noexcept {
    switch (operation) {
        case PendingOperation::None:                     return "none";
        case PendingOperation::RegistrationWaitingEmail: return "registration_waiting_email";
        case PendingOperation::RegistrationWaitingCode:  return "registration_waiting_code";
        case PendingOperation::DeviceAddWaitingCode:     return "device_add_waiting_code";
        case PendingOperation::DeviceAddWaitingPairing:  return "device_add_waiting_pairing";
        case PendingOperation::DeviceAddWaitingApproval: return "device_add_waiting_approval";
    }
    return "none";
}

// ---- Jadro sdilene zarizenim a relacemi --------------------------------------------------------------

// Vysledek cekani connectTo() na odpoved relay.
struct ConnectWaiter {
    std::string                            application;   // pro OperationFailed (kdo vytacel)
    bool                                   done = false;
    std::optional<control::ConnectAccepted> accepted;
    Error                                  error;
};

struct IncomingEntry {
    control::IncomingSessionReceived request;
    IncomingSession                  event;
    uint64_t                         received_ms = 0;
};

class DeviceCore {
public:
    Device::Options                   options;
    std::unique_ptr<log::Logger>      own_logger;   // log do souboru profilu (Options::log_to_profile)
    // Proxy posledniho spojeni s relay (piše vlakno spojeni, proto vlastni zamek a sdilene vlastnictvi).
    struct ProxyUse {
        std::mutex  mutex;
        std::string proxy;
    };
    std::shared_ptr<ProxyUse>         proxy_use = std::make_shared<ProxyUse>();
    // Nastaveni `proxy`, ke kteremu bylo zadano heslo: jine proxy se neposle.
    std::string                       proxy_password_for;
    // Prime cesty (vlakna volaneho); adresa relay pro STUN a nastaveni `direct` (pod mutexem).
    std::shared_ptr<DirectPaths>      direct = std::make_shared<DirectPaths>();
    std::string                       stun_relay;
    bool                              direct_enabled = true;
    std::unique_ptr<profile::Profile> profile;

    std::mutex              mutex;      // vse niz
    std::condition_variable changed;
    std::shared_ptr<connection::ControlConnection> connection;
    std::thread             service;
    bool                    service_done = true;    // vlakno sluzby skoncilo (nebo nebezi)
    std::atomic<bool>       stop{false};
    std::vector<Event>      events;

    LinkPhase            link = LinkPhase::Stopped;
    bool                 connected = false;
    int                  attempt = 0;
    control::CloseReason close_reason = control::CloseReason::None;
    std::string          stop_detail;
    PendingOperation     pending = PendingOperation::None;
    std::optional<secure::Fingerprint> pairing_code;
    std::map<control::DeviceId, control::DeviceStatus> statuses;
    std::map<control::Id16, PendingRequest>            requests;
    std::map<control::Id16, IncomingEntry>             incoming;
    std::map<control::DeviceId, ConnectWaiter>         connects;
    std::vector<Session*>                              sessions;
    // Bajty skoncenych relaci po zarizenich: first = odeslano, second = prijato.
    std::map<control::DeviceId, std::pair<uint64_t, uint64_t>> finished_traffic;
    // Posledni rozhodnuti o prime ceste (P2P vs. relay) k jednotlivym zarizenim.
    std::map<control::DeviceId, DirectPathInfo>                direct_paths;
    // Registr overenych zarizeni cizich kontaktu (thread-safe pod mutexem).
    std::vector<ContactPeer>                                   contact_peers;
    // Volitelny sekundarni relay pro Active-Passive failover.
    std::optional<transport::RelayEndpoint>                    secondary_relay;
    // Volitelny Zero-TOFU pin verejneho klice primarniho relay.
    std::optional<crypto::X25519PublicKey>                     primary_service_key_pin;

    // -- pomocnici, volaji se se zamcenym mutexem --
    bool isOwnDevice(const control::DeviceId& device_id) const {
        const std::optional<identity::DeviceList> list = listOf(profile->account());
        if (!list.has_value()) return false;
        for (const identity::DeviceEntry& entry : list->devices) {
            if (entry.device_id == device_id) return true;
        }
        return false;
    }
    std::optional<ContactPeer> findContactPeer(const control::DeviceId& device_id) const {
        for (const ContactPeer& peer : contact_peers) {
            if (peer.device_id == device_id) return peer;
        }
        return std::nullopt;
    }
    bool isContactApplication(std::string_view application) const {
        return std::find(options.contact_applications.begin(), options.contact_applications.end(), application) !=
               options.contact_applications.end();
    }
    void push(Event event) {
        events.push_back(std::move(event));
        changed.notify_all();
    }
    void failConnects(const char* why) {
        for (auto& [target, waiter] : connects) {
            if (waiter.done) continue;
            waiter.done = true;
            waiter.error = makeError(ErrorCode::Io, why);
        }
        changed.notify_all();
    }
    void purgeIncoming(uint64_t now_ms) {
        std::erase_if(incoming, [&](const auto& entry) { return now_ms - entry.second.received_ms > kIncomingLifetimeMs; });
    }
    std::string nameOf(const control::DeviceId& device_id) const {
        const std::optional<identity::DeviceList> list = listOf(profile->account());
        if (!list.has_value()) return {};
        for (const identity::DeviceEntry& entry : list->devices) {
            if (entry.device_id == device_id) return entry.name;
        }
        return {};
    }

    // -- vlakno sluzby --
    void serve(const std::shared_ptr<connection::ControlConnection>& control_link);
    void handle(const connection::ControlConnectionEvent& event);
    void handleClient(const control::ClientEvent& event);
    void storeAccount(const std::string& user_id, const crypto::P256PublicKey& user_public_key,
                      const std::vector<uint8_t>& signed_device_list, const std::vector<uint8_t>& wrapped_user_key, bool& stored);
    void storeList(const std::vector<uint8_t>& signed_device_list);

    // Seznam, ktery relace prijala od protejsku (vola vlakno aplikace z relace).
    void peerDeviceList(const std::vector<uint8_t>& signed_device_list);
    std::shared_ptr<connection::ControlConnection> current() {
        const std::lock_guard<std::mutex> lock(mutex);
        return connection;
    }
};

void DeviceCore::serve(const std::shared_ptr<connection::ControlConnection>& control_link) {
    if (options.thread_hook) options.thread_hook(true);
    bool stopped = false;
    while (!stopped) {
        const std::vector<connection::ControlConnectionEvent> batch = control_link->waitEvents(kServicePollMs);
        for (const connection::ControlConnectionEvent& event : batch) {
            handle(event);
            if (std::holds_alternative<connection::ConnectionStopped>(event)) stopped = true;
        }
        if (batch.empty() && stop.load()) break;   // disconnect(): fronta je prectena
    }
    if (options.thread_hook) options.thread_hook(false);
    const std::lock_guard<std::mutex> lock(mutex);
    connected = false;
    link = LinkPhase::Stopped;
    failConnects("the control connection stopped");
    service_done = true;
    changed.notify_all();
}

void DeviceCore::handle(const connection::ControlConnectionEvent& event) {
    if (const auto* client = std::get_if<control::ClientEvent>(&event)) return handleClient(*client);
    const std::lock_guard<std::mutex> lock(mutex);
    ConnectionChanged change;
    std::visit(Overloaded{
                   [&](const connection::LinkConnecting& connecting) {
                       link = LinkPhase::Connecting;
                       attempt = connecting.attempt;
                   },
                   [&](const connection::LinkOpened& opened) {
                       link = LinkPhase::Open;
                       attempt = opened.attempt;
                       close_reason = control::CloseReason::None;
                       change.detail = opened.description;
                   },
                   [&](const connection::LinkConnectFailed& failed) {
                       attempt = failed.attempt;
                       change.detail = std::string(transport::connectFailureName(failed.failure)) + ": " + failed.detail;
                       stop_detail = change.detail;
                   },
                   [&](const connection::LinkDisconnected& disconnected) {
                       connected = false;
                       close_reason = disconnected.reason;
                       change.detail = disconnected.detail;
                       stop_detail = std::string(control::closeReasonName(disconnected.reason));
                       if (!disconnected.detail.empty()) stop_detail += " (" + disconnected.detail + ")";
                       failConnects("the control connection was lost");
                   },
                   [&](const connection::RetryScheduled& retry) {
                       link = LinkPhase::Waiting;
                       change.detail = "retry in " + std::to_string(retry.delay_ms) + " ms";
                   },
                   [&](const connection::ConnectionStopped&) {
                       link = LinkPhase::Stopped;
                       connected = false;
                   },
                   [](const control::ClientEvent&) {},
               },
               event);
    change.link = link;
    change.connected = connected;
    change.close_reason = close_reason;
    push(std::move(change));
}

// Ulozi ucet do profilu (pred udalosti, ktera o nem rika aplikaci).
void DeviceCore::storeAccount(const std::string& user_id, const crypto::P256PublicKey& user_public_key,
                              const std::vector<uint8_t>& signed_device_list, const std::vector<uint8_t>& wrapped_user_key,
                              bool& stored) {
    control::ClientAccount account;
    account.user_id = user_id;
    account.user_public_key = user_public_key;
    account.signed_device_list = signed_device_list;
    account.wrapped_user_key = wrapped_user_key;
    // Realm uctu = realm, se kterym spojeni vzniklo (nastaveni se za behu spojeni nemeni).
    const std::string realm = profile->registrationState() == profile::RegistrationState::Unregistered ? profile->settings().realm
                                                                                                        : profile->accountRealm();
    const Status status = profile->storeAccount(account, realm);
    stored = status.ok();
    if (!stored) push(StorageFailed{"account", status.message});
}

void DeviceCore::storeList(const std::vector<uint8_t>& signed_device_list) {
    if (profile->registrationState() == profile::RegistrationState::Unregistered) return;   // ucet ulozi udalost dokonceni
    const Status status = profile->storeDeviceList(signed_device_list);
    if (!status.ok()) {
        push(StorageFailed{"device_list", status.message});
        return;
    }
    // Jmeno tohoto zarizeni urcuje seznam (prejmenovat ho smi i jiny pocitac uctu).
    const std::string name = nameOf(profile->deviceId());
    if (!name.empty() && name != profile->settings().name) {
        const Status renamed = profile->setSetting("name", name);
        if (!renamed.ok()) push(StorageFailed{"settings", renamed.message});
    }
}

void DeviceCore::handleClient(const control::ClientEvent& event) {
    const std::lock_guard<std::mutex> lock(mutex);
    std::visit(
        Overloaded{
            [&](const control::HelloCompleted& hello) {
                connected = true;
                const bool registered = hello.device_state == control::DeviceState::Registered;
                pending = PendingOperation::None;
                pairing_code.reset();
                if (!registered && hello.pending.has_value()) {
                    const control::Pending& held = *hello.pending;
                    if (held.kind == control::PendingKind::Registration) {
                        if (held.state == control::PendingState::WaitingEmail) pending = PendingOperation::RegistrationWaitingEmail;
                        if (held.state == control::PendingState::WaitingCode) pending = PendingOperation::RegistrationWaitingCode;
                    } else if (held.state == control::PendingState::WaitingCode) {
                        pending = PendingOperation::DeviceAddWaitingCode;
                    }
                }
                const profile::RegistrationState held_state = profile->registrationState();
                if (hello.registration_lost && held_state == profile::RegistrationState::Registered) {
                    const Status status = profile->setAccountLost(true);
                    if (!status.ok()) push(StorageFailed{"account", status.message});
                } else if (registered && held_state == profile::RegistrationState::Lost) {
                    const Status status = profile->setAccountLost(false);
                    if (!status.ok()) push(StorageFailed{"account", status.message});
                }
                push(Connected{registered});
                if (hello.registration_lost) push(AccountLost{});
            },
            [&](const control::OperationFailed& failed) {
                const bool retryable = failed.error.code == control::ProtocolError::BadCode ||
                                       failed.error.code == control::ProtocolError::Throttled ||
                                       failed.error.code == control::ProtocolError::Unavailable;
                control::DeviceId target{};   // jen u `connect`, jinak nuly
                std::string       application;
                switch (failed.operation) {
                    case control::MessageType::RegisterConfirm:
                        pending = retryable ? PendingOperation::RegistrationWaitingCode : PendingOperation::None;
                        break;
                    case control::MessageType::DeviceAddConfirm:
                        pending = retryable ? PendingOperation::DeviceAddWaitingCode : PendingOperation::None;
                        break;
                    case control::MessageType::Register:
                    case control::MessageType::AccountInit:
                    case control::MessageType::RegisterCancel:
                    case control::MessageType::DeviceAddRequest:
                        pending = PendingOperation::None;
                        break;
                    case control::MessageType::Connect: {
                        if (failed.id.size() == target.size()) std::copy(failed.id.begin(), failed.id.end(), target.begin());
                        const auto waiter = connects.find(target);
                        if (waiter != connects.end()) application = waiter->second.application;
                        if (waiter != connects.end() && !waiter->second.done) {
                            const control::ProtocolError code = failed.error.code;
                            const ErrorCode mapped = code == control::ProtocolError::PeerOffline ? ErrorCode::NotFound
                                                     : (code == control::ProtocolError::Throttled ||
                                                        code == control::ProtocolError::Unavailable)
                                                           ? ErrorCode::Busy
                                                           : ErrorCode::InvalidArgument;
                            waiter->second.done = true;
                            waiter->second.error =
                                makeError(mapped, std::string("relay refused the connection: ") + control::protocolErrorName(code));
                            changed.notify_all();
                        }
                        break;
                    }
                    default:
                        break;
                }
                push(OperationFailed{control::messageTypeName(failed.operation), control::protocolErrorName(failed.error.code),
                                     failed.error.retry_after, target, application});
            },
            [&](const control::RegistrationCreated& created) {
                pending = PendingOperation::RegistrationWaitingEmail;
                push(RegistrationStarted{created.registration_code, created.expires_at});
            },
            [&](const control::RegistrationEmailConfirmed& confirmed) {
                pending = PendingOperation::RegistrationWaitingCode;
                push(RegistrationEmailConfirmed{confirmed.expires_at});
            },
            [&](const control::RegistrationExpired&) {
                pending = PendingOperation::None;
                push(RegistrationEnded{"expired"});
            },
            [&](const control::RegistrationCancelled&) {
                pending = PendingOperation::None;
                push(RegistrationEnded{"cancelled"});
            },
            [&](const control::RegistrationCompleted& completed) {
                pending = PendingOperation::None;
                bool stored = false;
                storeAccount(completed.user_id, completed.user_public_key, completed.signed_device_list, completed.wrapped_user_key,
                             stored);
                if (!stored) return;
                RegistrationCompleted done;
                done.user_id = completed.user_id;
                if (const auto code = safetyCodeOf(completed.user_public_key)) done.safety_code = *code;
                push(std::move(done));
                push(DevicesChanged{profile->highestDeviceListVersion()});
            },
            [&](const control::DeviceAddCreated& created) {
                pending = PendingOperation::DeviceAddWaitingCode;
                push(DeviceAddStarted{created.expires_at});
            },
            [&](const control::DeviceAddCodeReady& ready) {
                pending = PendingOperation::DeviceAddWaitingPairing;
                pairing_code = ready.pairing_code;
                push(PairingCodeReady{ready.pairing_code});
            },
            [&](const control::DeviceAddCompleted& completed) {
                pending = PendingOperation::None;
                pairing_code.reset();
                bool stored = false;
                storeAccount(completed.user_id, completed.user_public_key, completed.signed_device_list, completed.wrapped_user_key,
                             stored);
                if (!stored) return;
                DeviceAddCompleted done;
                done.user_id = completed.user_id;
                if (const auto code = safetyCodeOf(completed.user_public_key)) done.safety_code = *code;
                push(std::move(done));
                push(DevicesChanged{profile->highestDeviceListVersion()});
            },
            [&](const control::DeviceAddEnded& ended) {
                pending = PendingOperation::None;
                pairing_code.reset();
                push(DeviceAddEnded{ended.end == control::DeviceAddEnd::Rejected  ? "rejected"
                                    : ended.end == control::DeviceAddEnd::Expired ? "expired"
                                                                                  : "discarded"});
            },
            [&](const control::DeviceAddRequested& requested) {
                DeviceAddRequested request;
                request.pairing_id = requested.pairing_id;
                request.device_name = requested.device_name;
                request.device_class = requested.device_class;
                request.new_device_id = requested.new_device_id;
                request.client_address = requested.client_address;
                request.expires_at = requested.expires_at;
                request.pairing_code = requested.pairing_code;
                request.replaces_device_id = requested.replaces_device_id;
                requests[request.pairing_id] = request;
                push(std::move(request));
            },
            [&](const control::DeviceAddDecided& decided) {
                requests.erase(decided.pairing_id);
                push(DeviceAddResolved{decided.pairing_id, decided.approved ? "approved" : "rejected", true});
            },
            [&](const control::DeviceAddResolvedElsewhere& resolved) {
                requests.erase(resolved.pairing_id);
                push(DeviceAddResolved{resolved.pairing_id, control::deviceAddOutcomeName(resolved.outcome), false});
            },
            [&](const control::DeviceListChanged& list) {
                storeList(list.signed_device_list);
                push(DevicesChanged{list.version});
            },
            [&](const control::DevicesStatusReceived& received) {
                for (const control::DeviceStatus& status : received.devices) statuses[status.device_id] = status;
                push(DevicesChanged{profile->highestDeviceListVersion()});
            },
            [&](const control::ConnectAccepted& accepted) {
                const auto waiter = connects.find(accepted.target_device_id);
                if (waiter == connects.end() || waiter->second.done) return;   // nikdo neceka: token se zahodi
                waiter->second.done = true;
                waiter->second.accepted = accepted;
                changed.notify_all();
            },
            [&](const control::IncomingSessionReceived& request) {
                // Pomocnou relaci prime cesty vyrizuje knihovna sama; aplikaci se nehlasi.
                // Prima cesta pres `direct` je povolena jen pro vlastni ucet (cizi kontakty odmitnout).
                if (request.application == kDirectApplication) {
                    if (connection != nullptr && isOwnDevice(request.from_device_id)) {
                        direct->answer(connection, request, stun_relay, direct_enabled);
                    }
                    return;
                }
                const uint64_t now_ms = transport::systemNowMs();
                purgeIncoming(now_ms);
                IncomingEntry entry;
                entry.request = request;
                entry.event = IncomingSession{request.session_id, request.from_device_id, nameOf(request.from_device_id),
                                              request.application};
                entry.received_ms = now_ms;
                push(entry.event);
                incoming[request.session_id] = std::move(entry);
            },
            [&](const control::ConnectionClosed& closed) {
                connected = false;
                close_reason = closed.reason;
                if (closed.reason == control::CloseReason::ByeRevoked &&
                    profile->registrationState() == profile::RegistrationState::Registered) {
                    const Status status = profile->setAccountLost(true);
                    if (!status.ok()) push(StorageFailed{"account", status.message});
                    push(AccountLost{});
                }
            },
            [&](const control::InviteCreated& ev) { push(ev); },
            [&](const control::InviteCancelCompleted& ev) { push(ev); },
            [&](const control::InviteFetched& ev) { push(ev); },
            [&](const control::InviteAccepted& ev) { push(ev); },
            [&](const control::InviteCompleted& ev) { push(ev); },
            [&](const control::InviteRejected& ev) { push(ev); },
            [&](const control::InviteStatusReceived& ev) { push(ev); },
            [&](const control::InviteRequestReceived& ev) { push(ev); },
            [&](const control::InviteResultReceived& ev) { push(ev); },
            [&](const control::InviteCancelledReceived& ev) { push(ev); },
            [&](const control::ContactRemoved& ev) { push(ev); },
        },
        event);
}

void DeviceCore::peerDeviceList(const std::vector<uint8_t>& signed_device_list) {
    // Pres ridici spojeni (automat seznam prijme, ulozi ho vlakno sluzby a relay ho dostane s
    // pristim `hello`); bez spojeni rovnou do profilu.
    const std::shared_ptr<connection::ControlConnection> control_link = current();
    if (control_link != nullptr && control_link->acceptPeerDeviceList(signed_device_list).ok()) return;
    const std::lock_guard<std::mutex> lock(mutex);
    if (profile->registrationState() == profile::RegistrationState::Unregistered) return;
    const uint32_t before = profile->highestDeviceListVersion();
    if (profile->storeDeviceList(signed_device_list).ok() && profile->highestDeviceListVersion() != before) {
        push(DevicesChanged{profile->highestDeviceListVersion()});
    }
}

// ---- Session -----------------------------------------------------------------------------------------

Session::Session(std::shared_ptr<DeviceCore> core, std::unique_ptr<connection::SessionConnection> connection, SessionInfo info,
                 std::shared_ptr<SessionPath> path)
    : core_(std::move(core)), connection_(std::move(connection)), info_(std::move(info)), path_(std::move(path)) {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    core_->sessions.push_back(this);
}

Session::~Session() {
    connection_->close();
    const std::lock_guard<std::mutex> lock(core_->mutex);
    const connection::SessionConnection::State state = connection_->state();
    auto& finished = core_->finished_traffic[info_.peer_device_id];
    finished.first += state.bytes_sent;
    finished.second += state.bytes_received;
    std::erase(core_->sessions, this);
}

void Session::absorb(connection::SessionConnection::Batch& batch) {
    buffered_.insert(buffered_.end(), batch.data.begin(), batch.data.end());
    for (const connection::SessionConnectionEvent& event : batch.events) {
        if (const auto* failed = std::get_if<connection::LinkConnectFailed>(&event)) {
            failure_ = std::string("leg: ") + transport::connectFailureName(failed->failure);
            continue;
        }
        const auto* session = std::get_if<control::SessionEvent>(&event);
        if (session == nullptr) continue;
        std::visit(Overloaded{
                       [&](const control::SessionOpened&) { opened_ = true; },
                       [&](const control::SessionFailed& failed) {
                           reason_ = failed.transport_reason;
                           failure_ = failed.failure != secure::HandshakeFailure::None ? secure::handshakeFailureName(failed.failure)
                                                                                       : control::closeReasonName(failed.transport_reason);
                           if (failure_.empty()) failure_ = "handshake_failed";
                           verification_failed_ = failed.failure != secure::HandshakeFailure::None;
                       },
                       [&](const control::SessionClosed& closed) {
                           reason_ = closed.reason;
                           clean_ = closed.clean;
                       },
                       [&](const control::SessionDeviceListChanged& list) { core_->peerDeviceList(list.signed_device_list); },
                   },
                   *session);
    }
    if (batch.stopped) ended_ = true;
}

Status Session::waitOpen(int timeout_ms) {
    const Clock::time_point deadline = deadlineAfter(timeout_ms);
    while (!opened_ && !ended_) {
        const int left = remainingMs(deadline);
        connection::SessionConnection::Batch batch = connection_->wait(left);
        absorb(batch);
        if (left == 0) break;
    }
    if (opened_) return okStatus();
    if (!ended_ && failure_.empty()) return makeError(ErrorCode::Timeout, "the session did not open in time");
    const std::string why = failure_.empty() ? std::string("the session ended before it opened") : failure_;
    return makeError(verification_failed_ ? ErrorCode::VerificationFailed : ErrorCode::Io, "the session did not open: " + why);
}

Status Session::send(control::ByteView data) { return connection_->send(data); }

Session::Received Session::receive(int timeout_ms) {
    if (buffered_.empty() && !ended_) {
        connection::SessionConnection::Batch batch = connection_->wait(timeout_ms);
        absorb(batch);
    }
    Received out;
    out.data = std::move(buffered_);
    buffered_.clear();
    out.closed = ended_;
    out.clean = clean_;
    out.reason = reason_;
    out.failure = failure_;
    return out;
}

log::Logger* Device::logger() const noexcept { return core_->options.logger; }

connection::SessionConnection::State Session::state() const { return connection_->state(); }

size_t Session::sendBacklogBytes() const noexcept {
    return connection_ ? connection_->sendBacklogBytes() : 0;
}

std::string Session::path() const { return path_ ? path_->get() : std::string("relay"); }
std::string Session::pathReason() const { return path_ ? path_->reason() : std::string(); }
std::string Session::pathDetail() const { return path_ ? path_->detail() : std::string(); }

void Session::close() { connection_->close(); }

// ---- Device ------------------------------------------------------------------------------------------

Device::Device(std::shared_ptr<DeviceCore> core) : core_(std::move(core)) {}

Result<std::unique_ptr<Device>> Device::open(Options options) {
    profile::Profile::Options profile_options;
    profile_options.directory = options.directory;
    profile_options.create = options.create;
    profile_options.default_realm = options.default_realm;
    profile_options.device_keys = options.device_keys;
    profile_options.external_key_store_name = options.external_key_store_name;
    Result<std::unique_ptr<profile::Profile>> opened = profile::Profile::open(profile_options);
    if (!opened.ok()) return opened.error();
    if (options.primary_service_key_pin.has_value()) {
        const Status valid = validatePrimaryPin(*options.primary_service_key_pin, options.secondary_relay);
        if (!valid.ok()) return valid;
    }
    if (options.secondary_relay.has_value()) {
        const std::optional<profile::ServicePin> pin = opened.value()->servicePin();
        const std::optional<crypto::X25519PublicKey> primary_key =
            options.primary_service_key_pin.has_value()
                ? options.primary_service_key_pin
                : (pin.has_value() ? std::optional<crypto::X25519PublicKey>(pin->service_key) : std::nullopt);
        const Status valid = validateSecondaryRelay(*options.secondary_relay, primary_key);
        if (!valid.ok()) return valid;
    }
    auto core = std::make_shared<DeviceCore>();
    core->secondary_relay = options.secondary_relay;
    core->primary_service_key_pin = options.primary_service_key_pin;
    core->options = std::move(options);
    core->proxy_password_for = opened.value()->settings().proxy;
    core->profile = opened.take();
    if (core->options.logger == nullptr && core->options.log_to_profile) {
        core->own_logger = std::make_unique<log::Logger>();
        core->own_logger->setConsole(false);
        core->own_logger->setMinSeverity(severityOf(core->profile->settings().log_level));
        log::AppLogOptions log_options;
        log_options.app = profile::kFilePrefix;
        log_options.log_dir = core->profile->directory();
        log_options.logger = core->own_logger.get();
        log_options.start_rt_flush = false;
        const Result<std::string> log_file = log::openAppLog(log_options);
        if (!log_file.ok()) return log_file.error();
        core->options.logger = core->own_logger.get();
    }
    return std::unique_ptr<Device>(new Device(std::move(core)));
}

Device::~Device() { disconnect(); }

DeviceStatus Device::status() const {
    DeviceCore& core = *core_;
    const std::lock_guard<std::mutex> lock(core.mutex);
    DeviceStatus out;
    out.directory = core.profile->directory();
    out.version = profile::libraryVersion();
    out.device_id = core.profile->deviceId();
    out.key_store = core.profile->keyStore();
    out.settings = core.profile->settings();
    {
        const std::lock_guard<std::mutex> used(core.proxy_use->mutex);
        out.proxy = core.proxy_use->proxy;
    }
    out.registration = core.profile->registrationState();
    const std::optional<control::ClientAccount> account = core.profile->account();
    if (account.has_value()) {
        out.user_id = account->user_id;
        out.safety_code = safetyCodeOf(account->user_public_key);
        out.device_list_version = core.profile->highestDeviceListVersion();
        if (const auto list = listOf(account)) out.device_count = list->devices.size();
    }
    out.service_pin = core.profile->servicePin();
    out.started = core.connection != nullptr && !core.service_done;
    out.link = core.link;
    out.connected = core.connected;
    out.attempt = core.attempt;
    out.close_reason = core.close_reason;
    out.active_relay = core.connection != nullptr ? core.connection->state().active_relay : transport::RelayRole::Primary;
    out.pending = core.pending;
    out.pairing_code = core.pairing_code;
    return out;
}

void Device::setProxyPassword(std::string password) {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    core_->options.transport.proxy_password = std::move(password);
    core_->proxy_password_for = core_->profile->settings().proxy;
}

void Device::setContactPeers(std::vector<ContactPeer> peers) {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    core_->contact_peers = std::move(peers);
    // Volani pod core_->mutex zajisti shodne poradi aktualizaci i pri soubeznem setContactPeers().
    if (core_->connection != nullptr) core_->connection->setContactPeers(core_->contact_peers);
}

std::vector<ContactPeer> Device::contactPeers() const {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    return core_->contact_peers;
}

Status Device::setSecondaryRelay(std::optional<transport::RelayEndpoint> endpoint) {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    if (endpoint.has_value()) {
        const std::optional<profile::ServicePin> pin = core_->profile->servicePin();
        const std::optional<crypto::X25519PublicKey> primary_key =
            core_->primary_service_key_pin.has_value()
                ? core_->primary_service_key_pin
                : (pin.has_value() ? std::optional<crypto::X25519PublicKey>(pin->service_key) : std::nullopt);
        const Status valid = validateSecondaryRelay(*endpoint, primary_key);
        if (!valid.ok()) return valid;
    }
    core_->secondary_relay = std::move(endpoint);
    return okStatus();
}

std::optional<transport::RelayEndpoint> Device::secondaryRelay() const {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    return core_->secondary_relay;
}

Status Device::setPrimaryServiceKeyPin(std::optional<crypto::X25519PublicKey> pin) {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    if (pin.has_value()) {
        const Status valid = validatePrimaryPin(*pin, core_->secondary_relay);
        if (!valid.ok()) return valid;
    }
    core_->primary_service_key_pin = std::move(pin);
    return okStatus();
}

std::optional<crypto::X25519PublicKey> Device::primaryServiceKeyPin() const {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    return core_->primary_service_key_pin;
}

Status Device::setSetting(std::string_view key, std::string_view value) {
    DeviceCore& core = *core_;
    const std::lock_guard<std::mutex> lock(core.mutex);
    // Klicova slova nastaveni (auto, none, off) bez ohledu na velikost pismen; uklada se malymi.
    std::string keyword;
    if (key == "proxy" || key == "direct") {
        keyword.assign(value);
        for (char& c : keyword)
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        if (keyword == "auto" || keyword == "none" || keyword == "off") value = keyword;
        if (key == "proxy" && keyword == "off") value = "none";
    }
    if (key == "proxy" && !value.empty() && value != "auto" && value != "none") {
        const Result<net::ProxyStep> proxy = net::parseProxySetting(value);
        if (!proxy.ok()) return makeError(ErrorCode::InvalidArgument, "setting `proxy`: " + proxy.error().message);
    }
    if (key != "log.level" && key != "language" && key != "proxy" && key != "direct") {   // proxy a direct plati od pristiho spojeni
        if (core.connection != nullptr && !core.service_done) {
            return makeError(ErrorCode::InvalidArgument, "setting `" + std::string(key) + "` cannot be changed while connected");
        }
        if (key == "name" && core.profile->registrationState() != profile::RegistrationState::Unregistered) {
            return makeError(ErrorCode::InvalidArgument, "the name of a device in an account is changed with rename()");
        }
    }
    const Status status = core.profile->setSetting(key, key == "proxy" && value.empty() ? std::string_view("auto") : value);
    if (status.ok() && key == "log.level" && core.own_logger != nullptr) {
        core.own_logger->setMinSeverity(severityOf(std::string(value)));
    }
    return status;
}

Status Device::connect() {
    DeviceCore& core = *core_;
    {
        const std::lock_guard<std::mutex> lock(core.mutex);
        if (core.connection != nullptr && !core.service_done) {
            return makeError(ErrorCode::InvalidArgument, "the device is already connecting or connected");
        }
    }
    disconnect();   // uklid po spojeni, ktere skoncilo samo

    const profile::Settings settings = core.profile->settings();
    if (settings.relay.empty()) return makeError(ErrorCode::InvalidArgument, "no relay is set (setting `relay`)");
    const Result<transport::RelayAddress> relay = transport::RelayAddress::parse(settings.relay);
    if (!relay.ok()) return relay.error();
    const std::optional<control::ClientAccount> account = core.profile->account();
    const std::string realm = account.has_value() ? core.profile->accountRealm() : settings.realm;

    // Volby transportu pro toto spojeni: proxy z nastaveni (volba volajiciho ma prednost).
    core.direct->resume();
    {
        const std::lock_guard<std::mutex> lock(core.mutex);
        core.stun_relay = settings.relay;
        core.direct_enabled = settings.direct != "off";
    }
    transport::TransportOptions transport_options = core.options.transport;
    if (transport_options.proxy == "auto" && !settings.proxy.empty()) transport_options.proxy = settings.proxy;
    if (core.options.transport.proxy == "auto" && settings.proxy != core.proxy_password_for) transport_options.proxy_password.clear();
    transport_options.on_proxy = [use = core.proxy_use](const std::string& proxy) {
        const std::lock_guard<std::mutex> used(use->mutex);
        use->proxy = proxy;
    };
    const Result<connection::Compat> compat = connection::fetchCompat(relay.value(), profile::libraryVersion(), transport_options);
    if (!compat.ok()) return compat.error();
    if (!compat.value().compatible) {
        return makeError(ErrorCode::Unsupported, "relay " + relay.value().display() + " (version " + compat.value().relay_version +
                                                     ") requires client version " + compat.value().minimum_client_version +
                                                     " or newer, this is " + profile::libraryVersion());
    }
    std::optional<crypto::X25519PublicKey> primary_pin;
    {
        const std::lock_guard<std::mutex> lock(core.mutex);
        primary_pin = core.primary_service_key_pin;
    }
    if (primary_pin.has_value() && compat.value().service_key != *primary_pin) {
        return makeError(ErrorCode::VerificationFailed,
                         "relay " + relay.value().display() + " service key does not match primary_service_key_pin");
    }
    const Status pinned = core.profile->pinServiceKey(relay.value(), compat.value().service_key);
    if (!pinned.ok()) return pinned;

    connection::ControlConnection::Config config;
    config.relay = relay.value();
    config.client.service_key = compat.value().service_key;
    config.client.device_keys = &core.profile->deviceKeys();
    config.client.logger = core.options.logger;
    config.client.realm = realm;
    config.client.device_info = core.profile->deviceInfo();
    config.client.account = account;
    config.client.client_role_applications = core.options.client_role_applications;
    if (!config.client.client_role_applications.empty()) config.client.client_role_applications.emplace_back(kDirectApplication);
    config.client.contact_applications = core.options.contact_applications;
    config.client.allow_phone_user_key = core.options.allow_phone_user_key;
    std::optional<transport::RelayEndpoint> secondary;
    {
        const std::lock_guard<std::mutex> lock(core.mutex);
        config.client.contact_peers = core.contact_peers;
        secondary = core.secondary_relay;
    }
    if (secondary.has_value()) {
        const Status valid = validateSecondaryRelay(*secondary, compat.value().service_key);
        if (!valid.ok()) return valid;
        const Result<transport::RelayAddress> parsed_secondary = transport::RelayAddress::parse(secondary->host);
        if (!parsed_secondary.ok()) return parsed_secondary.error();
        config.secondary_relay = parsed_secondary.value();
        config.secondary_service_key = *secondary->service_key;
        config.failover = core.options.failover;
    }
    config.transport = transport_options;
    config.reconnect = core.options.reconnect;
    config.thread_hook = core.options.thread_hook;
    Result<std::unique_ptr<connection::ControlConnection>> opened = connection::ControlConnection::open(std::move(config));
    if (!opened.ok()) return opened.error();

    const std::lock_guard<std::mutex> lock(core.mutex);
    core.connection = std::shared_ptr<connection::ControlConnection>(opened.take());
    core.stop.store(false);
    core.service_done = false;
    core.link = LinkPhase::Connecting;
    core.connected = false;
    core.attempt = 0;
    core.close_reason = control::CloseReason::None;
    core.stop_detail.clear();
    core.statuses.clear();
    core.service = std::thread([raw = core_.get(), link = core.connection] { raw->serve(link); });
    return okStatus();
}

Status Device::waitConnected(int timeout_ms) {
    DeviceCore& core = *core_;
    std::unique_lock<std::mutex> lock(core.mutex);
    if (core.connection == nullptr) return makeError(ErrorCode::Io, "the device is not connecting (call connect first)");
    const auto ready = [&] { return core.connected || core.service_done; };
    if (timeout_ms < 0) {
        core.changed.wait(lock, ready);
    } else if (!core.changed.wait_for(lock, std::chrono::milliseconds(timeout_ms), ready)) {
        std::string text = "the relay did not answer in time";
        if (!core.stop_detail.empty()) text += " (last failure: " + core.stop_detail + ")";
        return makeError(ErrorCode::Timeout, text);
    }
    if (core.connected) return okStatus();
    return makeError(ErrorCode::Io, "the control connection ended: " + (core.stop_detail.empty() ? std::string("closed") : core.stop_detail));
}

void Device::disconnect() {
    DeviceCore& core = *core_;
    std::shared_ptr<connection::ControlConnection> link;
    std::thread service;
    {
        const std::lock_guard<std::mutex> lock(core.mutex);
        link = std::move(core.connection);
        core.connection = nullptr;
        service = std::move(core.service);
    }
    if (link != nullptr) {
        link->close();
        core.stop.store(true);
    }
    if (service.joinable()) service.join();
    core.direct->stop();   // bez zamku: vlakna primych cest koncí sama
    const std::lock_guard<std::mutex> lock(core.mutex);
    core.connected = false;
    core.link = LinkPhase::Stopped;
    core.pending = PendingOperation::None;
    core.pairing_code.reset();
    core.requests.clear();
    core.incoming.clear();
    core.service_done = true;
    core.changed.notify_all();
}

void Device::reconnectNow() {
    const std::shared_ptr<connection::ControlConnection> link = core_->current();
    if (link != nullptr) link->reconnectNow();
}

std::vector<Event> Device::waitEvents(int timeout_ms) {
    DeviceCore& core = *core_;
    std::unique_lock<std::mutex> lock(core.mutex);
    const auto ready = [&] { return !core.events.empty(); };
    if (timeout_ms < 0) {
        core.changed.wait(lock, ready);
    } else if (timeout_ms > 0) {
        core.changed.wait_for(lock, std::chrono::milliseconds(timeout_ms), ready);
    }
    std::vector<Event> out;
    out.swap(core.events);
    return out;
}

namespace {

// Operace automatu nad bezicim spojenim; `after` se provede po uspechu se zamcenym jadrem.
template <typename Operation, typename After>
Status operate(DeviceCore& core, Operation&& operation, After&& after) {
    const std::shared_ptr<connection::ControlConnection> link = core.current();
    if (link == nullptr) return makeError(ErrorCode::Io, "the device is not connected");
    const Status status = operation(*link);
    if (status.ok()) {
        const std::lock_guard<std::mutex> lock(core.mutex);
        after();
    }
    return status;
}
template <typename Operation>
Status operate(DeviceCore& core, Operation&& operation) {
    return operate(core, std::forward<Operation>(operation), [] {});
}

}  // namespace

Status Device::registerAccount(std::string_view email) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.startRegistration(email); });
}
Status Device::completeRegistration(std::string_view totp_code) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.confirmRegistration(totp_code); });
}
Status Device::cancelRegistration() {
    return operate(*core_, [](connection::ControlConnection& link) { return link.cancelRegistration(); });
}
Status Device::requestDeviceAdd(std::string_view email) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.startDeviceAdd(email); });
}
Status Device::confirmDeviceAdd(std::string_view totp_code) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.confirmDeviceAdd(totp_code); });
}
Status Device::confirmPairingCode() {
    DeviceCore& core = *core_;
    return operate(core, [](connection::ControlConnection& link) { return link.confirmPairingCode(); }, [&] {
        // Vysledek mohl prijit driv nez potvrzeni: pak uz je pridani dokoncene.
        if (core.pending == PendingOperation::DeviceAddWaitingPairing) core.pending = PendingOperation::DeviceAddWaitingApproval;
    });
}
Status Device::discardDeviceAdd() {
    return operate(*core_, [](connection::ControlConnection& link) { return link.discardDeviceAdd(); });
}

std::vector<PendingRequest> Device::pendingRequests() const {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    std::vector<PendingRequest> out;
    for (const auto& [id, request] : core_->requests) out.push_back(request);
    return out;
}
Status Device::approveDeviceAdd(const control::Id16& pairing_id) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.approveDeviceAdd(pairing_id); });
}
Status Device::rejectDeviceAdd(const control::Id16& pairing_id) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.rejectDeviceAdd(pairing_id); });
}

std::vector<DeviceRecord> Device::devices() const {
    DeviceCore& core = *core_;
    const std::lock_guard<std::mutex> lock(core.mutex);
    std::vector<DeviceRecord> out;
    const std::optional<identity::DeviceList> list = listOf(core.profile->account());
    if (!list.has_value()) return out;
    for (const identity::DeviceEntry& entry : list->devices) {
        DeviceRecord record;
        record.device_id = entry.device_id;
        record.name = entry.name;
        record.device_class = entry.device_class;
        record.added_at = entry.added_at;
        record.this_device = entry.device_id == core.profile->deviceId();
        const auto status = core.statuses.find(entry.device_id);
        if (status != core.statuses.end()) {
            record.status_known = true;
            record.online = status->second.online;
            record.info = status->second.device_info;
            record.recent_addresses = status->second.recent_addresses;
        }
        if (record.this_device && core.connected) record.online = true;
        out.push_back(std::move(record));
    }
    return out;
}

Status Device::rename(const control::DeviceId& device_id, std::string_view name) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.renameDevice(device_id, name); });
}
Status Device::revoke(const control::DeviceId& device_id) {
    DeviceCore& core = *core_;
    return operate(core, [&](connection::ControlConnection& link) { return link.revokeDevice(device_id); },
                   [&] { core.statuses.erase(device_id); });
}

Status Device::resetAccount() {
    DeviceCore& core = *core_;
    const std::lock_guard<std::mutex> lock(core.mutex);
    if (core.connection != nullptr && !core.service_done) {
        return makeError(ErrorCode::InvalidArgument, "the account cannot be removed while connected");
    }
    core.statuses.clear();
    return core.profile->clearAccount();
}

Status Device::createInvite(const control::InviteHandle& handle, control::ByteView box) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.createInvite(handle, box); });
}
Status Device::cancelInvite(const control::InviteHandle& handle) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.cancelInvite(handle); });
}
Status Device::fetchInvite(const control::InviteHandle& handle) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.fetchInvite(handle); });
}
Status Device::acceptInvite(const control::InviteHandle& handle, control::ByteView box) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.acceptInvite(handle, box); });
}
Status Device::completeInvite(const control::InviteHandle& handle) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.completeInvite(handle); });
}
Status Device::rejectInvite(const control::InviteHandle& handle) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.rejectInvite(handle); });
}
Status Device::queryInviteStatus(const control::InviteHandle& handle) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.queryInviteStatus(handle); });
}
Status Device::removeContact(std::string_view peer_user_id) {
    return operate(*core_, [&](connection::ControlConnection& link) { return link.removeContact(peer_user_id); });
}

Status Device::forgetServiceKey() {
    DeviceCore& core = *core_;
    const std::lock_guard<std::mutex> lock(core.mutex);
    if (core.connection != nullptr && !core.service_done) {
        return makeError(ErrorCode::InvalidArgument, "the service key cannot be forgotten while connected");
    }
    return core.profile->forgetServicePin();
}

Result<control::ConnectAccepted> Device::requestConnect(const control::DeviceId& device_id, std::string_view application,
                                                   int timeout_ms) {
    DeviceCore& core = *core_;
    std::shared_ptr<connection::ControlConnection> link;
    {
        const std::lock_guard<std::mutex> lock(core.mutex);
        link = core.connection;
        if (link == nullptr || !core.connected) return makeError(ErrorCode::Io, "the device is not connected");
        if (core.connects.count(device_id) != 0) {
            return makeError(ErrorCode::Busy, "another connection attempt to this device is in progress");
        }
        core.connects[device_id] = ConnectWaiter{};
        core.connects[device_id].application = std::string(application);
    }
    const auto forget = [&] {
        const std::lock_guard<std::mutex> lock(core.mutex);
        core.connects.erase(device_id);
    };
    const Status sent = link->connect(device_id, application);
    if (!sent.ok()) {
        forget();
        return sent;
    }
    ConnectWaiter result;
    {
        std::unique_lock<std::mutex> lock(core.mutex);
        const auto done = [&] { return core.connects[device_id].done; };
        if (timeout_ms < 0) {
            core.changed.wait(lock, done);
        } else {
            core.changed.wait_for(lock, std::chrono::milliseconds(timeout_ms), done);
        }
        result = std::move(core.connects[device_id]);
        core.connects.erase(device_id);
    }
    if (!result.done) return makeError(ErrorCode::Timeout, "the relay did not answer the connection request in time");
    if (!result.accepted.has_value()) return result.error;

    return *result.accepted;
}

// Zkusebni a pomocne aplikace jdou vzdy pres relay.
static bool mayGoDirect(std::string_view application) {
    return application != kDirectApplication && application != kPunchApplication && application != kRouteApplication;
}

// Zapis do logu a pameti zarizeni, jakou cestou relace jde a kdyz ne primo, proc. Pomocne relace (`not_eligible`) se nelogujou.
static SessionPath::Report pathReporter(const std::shared_ptr<DeviceCore>& core, const control::Id16& session_id,
                                        const control::DeviceId& peer_id) {
    std::weak_ptr<DeviceCore> weak_core = core;
    return [weak_core, session_id, peer_id](const std::string& path, const std::string& reason, const std::string& detail) {
        using events::Field;
        if (reason == "not_eligible") return;
        const std::shared_ptr<DeviceCore> locked = weak_core.lock();
        if (locked == nullptr) return;
        {
            DirectPathInfo info;
            info.peer_device_id = peer_id;
            const bool is_direct = path.rfind("direct", 0) == 0;
            info.path = is_direct ? "direct" : "relay";
            if (is_direct && path.size() > 7 && path[6] == ' ') {
                info.endpoint = path.substr(7);
            } else if (!is_direct) {
                info.reason = reason;
                info.detail = detail;
            }
            info.updated_at = transport::systemNowMs() / 1000;
            const std::lock_guard<std::mutex> lock(locked->mutex);
            locked->direct_paths[peer_id] = std::move(info);
        }
        log::Logger* logger = locked->options.logger;
        if (logger == nullptr) return;
        if (reason.empty()) {
            (void)events::writeEvent(*logger, events::EventId::DirectPathUsed, {Field::bytes(session_id), Field::text(path)});
        } else {
            (void)events::writeEvent(*logger, events::EventId::DirectPathNotUsed,
                                     {Field::bytes(session_id), Field::text(reason), Field::text(detail)});
        }
    };
}

// Relace, ktera po prime ceste nepujde ze sveho duvodu: vypnuto v nastaveni, nebo pomocna aplikace.
static void decideWithoutDirect(SessionPath& path, std::string_view application) {
    if (!mayGoDirect(application)) path.decide("relay", "not_eligible", "this kind of connection always uses the relay");
    else path.decide("relay", "off", "the direct path is switched off in the settings");
}

Result<std::unique_ptr<Session>> Device::connectTo(const control::DeviceId& device_id, std::string_view application,
                                                   int timeout_ms) {
    if (application == kDirectApplication) return makeError(ErrorCode::InvalidArgument, "the application name `direct` is reserved");
    DeviceCore& core = *core_;
    {
        const std::lock_guard<std::mutex> lock(core.mutex);
        if (core.connection == nullptr || !core.connected) {
            return makeError(ErrorCode::Io, "the device is not connected");
        }
        if (!core.isOwnDevice(device_id)) {
            const std::optional<ContactPeer> contact = core.findContactPeer(device_id);
            if (!contact.has_value() || !core.isContactApplication(application)) {
                return makeError(ErrorCode::InvalidArgument, "target is not in the device list or allowed contacts");
            }
        }
    }
    const Result<control::ConnectAccepted> accepted = requestConnect(device_id, application, timeout_ms);
    if (!accepted.ok()) return accepted.error();
    std::shared_ptr<connection::ControlConnection> link;
    std::string                                    relay;
    bool                                           direct_enabled = false;
    {
        const std::lock_guard<std::mutex> lock(core.mutex);
        link = core.connection;
        relay = core.stun_relay;
        direct_enabled = core.direct_enabled;
    }
    if (link == nullptr) return makeError(ErrorCode::Io, "the device is not connected");

    // Konfiguraci relace (vcetne atomickeho peer_account_fp a same_account) sestavi ControlClient.
    Result<connection::SessionConnection::Config> session_cfg = link->sessionConfig(accepted.value());
    if (!session_cfg.ok()) return session_cfg.error();
    const std::optional<std::array<uint8_t, 32>> peer_account_fp = session_cfg.value().session.peer_account_fp;
    // Prima cesta pres `direct` se pouziva jen pro vlastni ucet (pro kontakty je rizena vyslovne).
    const bool direct = !peer_account_fp.has_value() && direct_enabled && mayGoDirect(application);

    auto path = std::make_shared<SessionPath>(pathReporter(core_, accepted.value().session_id, device_id));
    if (direct) {
        DirectFailure failure;
        std::unique_ptr<transport::UdpLink> found = core.direct->dial(
            device_id, accepted.value().session_id, relay,
            [&](const control::DeviceId& peer) -> Result<std::unique_ptr<connection::SessionConnection>> {
                const Result<control::ConnectAccepted> helper = requestConnect(peer, kDirectApplication, 8000);
                if (!helper.ok()) return helper.error();
                return link->openSession(helper.value());
            },
            failure);
        if (found) {
            path->decide(found->description(), "", "");
            auto holder = std::make_shared<std::unique_ptr<transport::UdpLink>>(std::move(found));
            session_cfg.value().wrap_opener = [holder](transport::LinkOpener relay_leg) {
                return directOpener(std::move(*holder), std::move(relay_leg));
            };
        } else {
            path->decide("relay", failure.reason, failure.detail);
        }
    } else if (peer_account_fp.has_value()) {
        path->decide("relay", "not_eligible", "contact sessions use the relay unless direct path is explicitly enabled");
    } else {
        decideWithoutDirect(*path, application);
    }
    Result<std::unique_ptr<connection::SessionConnection>> session = connection::SessionConnection::open(session_cfg.take());
    if (!session.ok()) return session.error();
    SessionInfo info;
    info.session_id = accepted.value().session_id;
    info.peer_device_id = device_id;
    info.application = std::string(application);
    info.incoming = false;
    info.opened_at_ms = transport::systemNowMs();
    info.peer_account_fp = peer_account_fp;
    {
        const std::lock_guard<std::mutex> lock(core.mutex);
        info.peer_name = core.nameOf(device_id);
    }
    return std::unique_ptr<Session>(new Session(core_, session.take(), std::move(info), std::move(path)));
}

Result<std::unique_ptr<Session>> Device::acceptIncoming(const control::Id16& session_id) {
    DeviceCore& core = *core_;
    std::shared_ptr<connection::ControlConnection> link;
    IncomingEntry entry;
    bool          direct_enabled = false;
    {
        const std::lock_guard<std::mutex> lock(core.mutex);
        core.purgeIncoming(transport::systemNowMs());
        const auto found = core.incoming.find(session_id);
        if (found == core.incoming.end()) return makeError(ErrorCode::NotFound, "no such incoming session (it may have expired)");
        entry = std::move(found->second);
        core.incoming.erase(found);
        link = core.connection;
        direct_enabled = core.direct_enabled;
    }
    if (link == nullptr) return makeError(ErrorCode::Io, "the device is not connected");
    // Konfiguraci relace (vcetne atomickeho peer_account_fp a same_account) sestavi ControlClient.
    Result<connection::SessionConnection::Config> session_cfg = link->sessionConfig(entry.request);
    if (!session_cfg.ok()) return session_cfg.error();
    const std::optional<std::array<uint8_t, 32>> peer_account_fp = session_cfg.value().session.peer_account_fp;

    auto path = std::make_shared<SessionPath>(pathReporter(core_, entry.event.session_id, entry.event.from_device_id));
    const bool direct = !peer_account_fp.has_value() && direct_enabled && mayGoDirect(entry.event.application);
    if (!direct) {
        if (peer_account_fp.has_value()) {
            path->decide("relay", "not_eligible", "contact sessions use the relay unless direct path is explicitly enabled");
        } else {
            decideWithoutDirect(*path, entry.event.application);
        }
    }
    if (direct) {
        session_cfg.value().wrap_opener = [paths = core.direct, peer = entry.event.from_device_id, id = entry.event.session_id,
                                           path](transport::LinkOpener relay_leg) {
            return paths->listen(std::move(relay_leg), peer, id, path);
        };
    }
    Result<std::unique_ptr<connection::SessionConnection>> session = connection::SessionConnection::open(session_cfg.take());
    if (!session.ok()) return session.error();
    SessionInfo info;
    info.session_id = entry.event.session_id;
    info.peer_device_id = entry.event.from_device_id;
    info.peer_name = entry.event.from_device_name;
    info.application = entry.event.application;
    info.incoming = true;
    info.opened_at_ms = transport::systemNowMs();
    info.peer_account_fp = peer_account_fp;
    return std::unique_ptr<Session>(new Session(core_, session.take(), std::move(info), std::move(path)));
}

Status Device::rejectIncoming(const control::Id16& session_id) {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    const auto found = core_->incoming.find(session_id);
    if (found == core_->incoming.end()) return makeError(ErrorCode::NotFound, "no such incoming session");
    core_->direct->reject(found->second.event.from_device_id, session_id);
    core_->incoming.erase(found);
    return okStatus();
}

std::vector<IncomingSession> Device::pendingIncoming() const {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    core_->purgeIncoming(transport::systemNowMs());
    std::vector<IncomingSession> out;
    for (const auto& [id, entry] : core_->incoming) out.push_back(entry.event);
    return out;
}

std::vector<PeerTraffic> Device::traffic() const {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    auto totals = core_->finished_traffic;
    for (const Session* session : core_->sessions) {
        const connection::SessionConnection::State state = session->state();
        auto& entry = totals[session->info_.peer_device_id];
        entry.first += state.bytes_sent;
        entry.second += state.bytes_received;
    }
    std::vector<PeerTraffic> out;
    for (const auto& [peer, bytes] : totals) out.push_back({peer, bytes.first, bytes.second});
    return out;
}

std::vector<SessionInfo> Device::sessions() const {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    std::vector<SessionInfo> out;
    for (const Session* session : core_->sessions) {
        SessionInfo info = session->info_;
        const connection::SessionConnection::State state = session->state();
        info.bytes_sent = state.bytes_sent;
        info.bytes_received = state.bytes_received;
        out.push_back(std::move(info));
        out.back().path = session->path();
        out.back().path_reason = session->pathReason();
        out.back().path_detail = session->pathDetail();
    }
    return out;
}

static std::optional<DirectPathInfo> directPathLocked(const DeviceCore& core, const control::DeviceId& device_id) {
    std::optional<DirectPathInfo> out;
    if (const auto found = core.direct_paths.find(device_id); found != core.direct_paths.end()) {
        out = found->second;
        out->active = false;
    }
    for (const Session* session : core.sessions) {
        if (session->peerDeviceId() != device_id || session->peerAccountFp().has_value() || !mayGoDirect(session->application())) {
            continue;
        }
        const std::string p = session->path();
        const bool        is_direct = p.rfind("direct", 0) == 0;
        if (!out.has_value() || !out->active || is_direct) {
            DirectPathInfo live;
            live.peer_device_id = device_id;
            live.path = is_direct ? "direct" : "relay";
            if (is_direct && p.size() > 7 && p[6] == ' ') {
                live.endpoint = p.substr(7);
            } else if (!is_direct) {
                live.reason = session->pathReason();
                live.detail = session->pathDetail();
            }
            live.updated_at = out.has_value() && out->updated_at != 0 ? out->updated_at : transport::systemNowMs() / 1000;
            live.active = true;
            out = std::move(live);
            if (is_direct) break;
        }
    }
    return out;
}

std::optional<DirectPathInfo> Device::directPath(const control::DeviceId& device_id) const {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    return directPathLocked(*core_, device_id);
}

std::vector<DirectPathInfo> Device::directPaths() const {
    const std::lock_guard<std::mutex> lock(core_->mutex);
    std::map<control::DeviceId, DirectPathInfo> combined;
    for (const auto& [peer, info] : core_->direct_paths) {
        if (std::optional<DirectPathInfo> resolved = directPathLocked(*core_, peer)) combined[peer] = std::move(*resolved);
    }
    for (const Session* session : core_->sessions) {
        if (session->peerAccountFp().has_value() || !mayGoDirect(session->application()) ||
            combined.count(session->peerDeviceId()) != 0) {
            continue;
        }
        if (std::optional<DirectPathInfo> resolved = directPathLocked(*core_, session->peerDeviceId()))
            combined[session->peerDeviceId()] = std::move(*resolved);
    }
    std::vector<DirectPathInfo> out;
    out.reserve(combined.size());
    for (auto& [peer, info] : combined) out.push_back(std::move(info));
    return out;
}

}  // namespace ithaca::ap::device
