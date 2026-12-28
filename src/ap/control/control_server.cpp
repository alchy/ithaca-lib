// @component ap_control
// @purpose   Implementace ControlServer: stavy spojeni, povolene zpravy, kontroly, prikazy pro relay a jejich vysledky, audit, keepalive a meze.
// @depends   ap_secure
// @thread    any
#include <ithaca/ap/control/control_server.h>

#include "helpers.h"

#include <ithaca/ap/secure/auth_frame.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/signatures.h>

#include <algorithm>
#include <iterator>
#include <span>
#include <utility>

namespace ithaca::ap::control {

namespace {

using events::EventId;
using events::Field;
using detail::byeCloseReason;
using detail::emptyId;
using detail::findDevice;

constexpr size_t   kRequestQueueMax = 32;
constexpr uint32_t kUnavailableRetrySeconds = 5;
constexpr uint32_t kEmailRetrySeconds = 60;

constexpr const char* kStatusNames[] = {
    "ok", "invalid", "not_allowed", "expired", "bad_code", "throttled", "realm_unknown", "realm_full", "realm_locked",
    "peer_offline", "already_resolved", "stale_list", "email_failed", "unavailable",
    "invite_invalid", "invite_expired", "contact_limit",
    "mailbox_full", "group_limit", "group_member_limit",
};

Error badCall(const char* what) { return makeError(ErrorCode::InvalidArgument, std::string("control server: ") + what); }

Field idField(const Id16* id) { return id != nullptr ? Field::bytes(*id) : emptyId(); }


// Kod chyby odpovedi pro stav vysledku (jen stavy, ktere jsou zaroven kodem chyby).
ProtocolError errorOf(CommandStatus status) noexcept {
    switch (status) {
        case CommandStatus::Invalid:         return ProtocolError::Invalid;
        case CommandStatus::NotAllowed:      return ProtocolError::NotAllowed;
        case CommandStatus::Expired:         return ProtocolError::Expired;
        case CommandStatus::BadCode:         return ProtocolError::BadCode;
        case CommandStatus::Throttled:       return ProtocolError::Throttled;
        case CommandStatus::RealmUnknown:    return ProtocolError::RealmUnknown;
        case CommandStatus::RealmFull:       return ProtocolError::RealmFull;
        case CommandStatus::RealmLocked:     return ProtocolError::RealmLocked;
        case CommandStatus::PeerOffline:     return ProtocolError::PeerOffline;
        case CommandStatus::AlreadyResolved: return ProtocolError::AlreadyResolved;
        case CommandStatus::StaleList:       return ProtocolError::StaleList;
        case CommandStatus::InviteInvalid:   return ProtocolError::InviteInvalid;
        case CommandStatus::InviteExpired:   return ProtocolError::InviteExpired;
        case CommandStatus::ContactLimit:    return ProtocolError::ContactLimit;
        case CommandStatus::MailboxFull:     return ProtocolError::MailboxFull;
        case CommandStatus::GroupLimit:      return ProtocolError::GroupLimit;
        case CommandStatus::GroupMemberLimit: return ProtocolError::GroupMemberLimit;
        default:                             return ProtocolError::Unavailable;
    }
}

bool statusIn(CommandStatus status, std::initializer_list<CommandStatus> allowed) noexcept {
    return std::find(allowed.begin(), allowed.end(), status) != allowed.end();
}

uint32_t retryOf(const CommandResult& result, uint32_t fallback) noexcept {
    return result.retry_after >= 1 && result.retry_after <= kRetryAfterMax ? result.retry_after : fallback;
}


bool validAuditLimit(std::string_view limit) noexcept {
    return limit.empty() || limit == "registration_address" || limit == "registration_email" ||
           limit == "device_add_address" || limit == "totp";
}

}  // namespace

const char* commandName(const CommandBody& body) noexcept {
    constexpr const char* kNames[] = {
        "lookup_device", "store_device_list", "session_ready", "start_registration", "verify_registration_code",
        "create_account", "cancel_registration", "start_device_add", "verify_device_add_code", "approve_device_add",
        "reject_device_add", "open_session", "refresh_presence", "close_transport",
        "invite_create", "invite_cancel", "invite_fetch", "invite_accept", "invite_done", "invite_reject",
        "invite_status", "contact_remove", "group_edges_sync",
        "device_add_challenge", "device_add_reveal", "push_register", "push_unregister", "mailbox_put",
        "mailbox_fetch", "mailbox_ack", "device_add_account", "device_add_signed",
    };
    static_assert(std::size(kNames) == std::variant_size_v<CommandBody>);
    return kNames[body.index()];
}

const char* commandStatusName(CommandStatus status) noexcept {
    const size_t index = static_cast<size_t>(status);
    return index < std::size(kStatusNames) ? kStatusNames[index] : "";
}

static_assert(std::size(kStatusNames) == static_cast<size_t>(CommandStatus::GroupMemberLimit) + 1);

std::optional<CommandStatus> commandStatusFromName(std::string_view name) noexcept {
    for (size_t index = 0; index < std::size(kStatusNames); ++index) {
        if (name == kStatusNames[index]) return static_cast<CommandStatus>(index);
    }
    return std::nullopt;
}

ControlServer::~ControlServer() = default;

Result<std::unique_ptr<ControlServer>> ControlServer::create(const Config& config, uint64_t now_ms) {
    if (!secure::validProtocolVersions(config.protocol_versions)) return badCall("protocol_versions are not valid");
    if (!validLegNode(config.node)) return badCall("node must match [a-z0-9]{1,16}");
    if (!validClientAddress(config.client_address)) return badCall("client_address is outside the schema");
    if (config.max_devices == 0) return badCall("max_devices must be positive");
    for (const std::string& app : config.cross_account_applications) {
        if (!validApplication(app)) return badCall("cross_account_applications contains an invalid application");
    }

    std::unique_ptr<ControlServer> server(new ControlServer());
    server->config_ = config;
    server->allow_phone_user_key_ = config.allow_phone_user_key;
    server->max_devices_ = config.max_devices;
    server->cross_account_applications_ = config.cross_account_applications;
    // Klic sluzby si kopiruje jen handshake (SecretBytes, smaze se po handshaku); ControlServer zadnou kopii
    // nedrzi a pohled v config_ se zahodi - ukazoval by do pameti volajiciho.
    server->config_.service_private_key = {};
    server->opened_ms_ = now_ms;
    server->last_received_ms_ = now_ms;
    server->last_ping_ms_ = now_ms;

    secure::RelayChannelServer::Config channel;
    channel.service_private_key = config.service_private_key;
    channel.random = config.random;
    channel.handshake_timeout_ms = config.timing.handshake_timeout_ms;
    Result<std::unique_ptr<secure::RelayChannelServer>> created = secure::RelayChannelServer::create(channel, now_ms);
    if (!created.ok()) return created.error();
    server->channel_ = created.take();
    return server;
}

bool ControlServer::isAuthenticated() const noexcept { return authenticated_; }
const DeviceId& ControlServer::deviceId() const noexcept { return channel_->deviceId(); }
const crypto::P256PublicKey& ControlServer::deviceSigningKey() const noexcept { return channel_->deviceSigningKey(); }

std::vector<uint8_t> ControlServer::takeOutput() { return std::exchange(output_, {}); }
std::vector<ServerCommand> ControlServer::takeCommands() { return std::exchange(commands_, {}); }
std::vector<WireMessage> ControlServer::takeWireMessages() { return std::exchange(wire_, {}); }

// ---- Pomocne ---------------------------------------------------------------------------------------

void ControlServer::collectOutput() {
    std::vector<uint8_t> bytes = channel_->takeOutput();
    output_.insert(output_.end(), bytes.begin(), bytes.end());
}

void ControlServer::sendPlain(const Result<std::vector<uint8_t>>& plaintext) {
    if (!plaintext.ok() || channel_->state() != secure::ChannelState::Open) return;
    if (config_.record_messages) wire_.push_back({true, plaintext.value()});
    (void)channel_->sendMessage(plaintext.value());
    collectOutput();
}

void ControlServer::issue(CommandBody body, bool awaits_result) {
    ServerCommand command;
    command.id = next_command_id_++;
    command.awaits_result = awaits_result;
    command.body = std::move(body);
    if (awaits_result && active_.has_value()) {
        active_->command_id = command.id;
        active_->command = command.body;
    }
    commands_.push_back(std::move(command));
}

void ControlServer::replyResult(const ResultBody& result) {
    if (!active_.has_value()) return;
    sendPlain(encodeResult(active_->request.request_id, result));
    active_.reset();
}

void ControlServer::replyError(ProtocolError code, uint32_t retry_after) {
    if (!active_.has_value()) return;
    if (code == ProtocolError::Unavailable && retry_after == 0) retry_after = kUnavailableRetrySeconds;
    if (code == ProtocolError::Throttled && retry_after == 0) retry_after = 1;
    sendPlain(encodeError(active_->request.request_id, ErrorInfo{code, retry_after}));
    active_.reset();
}

void ControlServer::writeEvent(EventId id, const std::vector<Field>& fields) {
    if (config_.logger != nullptr) (void)events::writeEvent(*config_.logger, id, std::span<const Field>(fields));
}

void ControlServer::audit(EventId id, std::string_view realm, std::string_view user_id, std::string_view outcome,
                          std::vector<Field> extra) {
    std::vector<Field> fields = {Field::text(realm), Field::text(config_.node),
                                 authenticated_ ? Field::bytes(deviceId()) : emptyId(), Field::text(user_id),
                                 Field::text(config_.client_address), Field::text(outcome)};
    fields.insert(fields.end(), std::make_move_iterator(extra.begin()), std::make_move_iterator(extra.end()));
    writeEvent(id, fields);
}

void ControlServer::auditRegister(std::string_view step, std::string_view outcome, const Id16* registration_id,
                                  std::string_view email, std::string_view user_id, std::string_view limit) {
    audit(EventId::Register, realm_, user_id, outcome,
          {idField(registration_id), Field::text(step), Field::text(email.empty() ? std::string() : events::emailHint(email)),
           Field::text(limit)});
}

void ControlServer::auditDeviceAdd(std::string_view step, std::string_view outcome, const Id16* pairing_id,
                                   std::string_view email, std::string_view user_id, std::string_view limit) {
    audit(EventId::DeviceAdd, realm_, user_id, outcome,
          {idField(pairing_id), Field::text(step), Field::text(email.empty() ? std::string() : events::emailHint(email)),
           Field::text(limit), Field::text("")});   // reason: jen krok expired (relay), zde nikdy
}

bool ControlServer::parseHeld(const std::vector<uint8_t>& signed_list, HeldList& out) {
    Result<identity::SignedDeviceList> envelope = identity::decodeSignedDeviceList(signed_list);
    if (!envelope.ok()) return false;
    Result<identity::DeviceList> list = identity::parseDeviceList(envelope.value().list_bytes);
    const Result<crypto::Sha256Digest> hash = identity::deviceListHash(envelope.value().list_bytes);
    if (!list.ok() || !hash.ok()) return false;
    out.signed_list = signed_list;
    out.list_bytes = std::move(envelope.value().list_bytes);
    out.hash = hash.value();
    out.list = list.take();
    return true;
}

void ControlServer::finishConnection(CloseReason reason, std::optional<ByeReason> bye) {
    if (closed_) return;
    if (bye.has_value()) sendPlain(encodeNotification(Bye{*bye}));
    collectOutput();
    channel_->transportClosed();
    closed_ = true;
    close_reason_ = reason;
    active_.reset();
    queue_.clear();
    if (hello_done_) audit(EventId::Disconnect, realm_, user_id_, "ok", {Field::text(closeReasonName(reason))});
    issue(CloseTransport{reason}, false);
}

// ---- Transport -------------------------------------------------------------------------------------

Status ControlServer::receive(ByteView bytes, uint64_t now_ms) {
    if (closed_) return badCall("connection is closed");
    const Status status = channel_->receive(bytes, now_ms);
    collectOutput();
    if (!authenticated_ && channel_->state() == secure::ChannelState::Open) {
        authenticated_ = true;
        last_received_ms_ = now_ms;
        last_ping_ms_ = now_ms;
    }
    for (const std::vector<uint8_t>& message : channel_->takeMessages()) {
        if (closed_) break;
        last_received_ms_ = now_ms;
        if (config_.record_messages) wire_.push_back({false, message});
        handleMessage(message, now_ms);
    }
    if (!status.ok() && !closed_) {
        if (!authenticated_) {
            writeEvent(EventId::RelayHandshakeRejected,
                       {Field::text(config_.node), Field::text(config_.client_address),
                        Field::text(secure::handshakeFailureName(channel_->failure()))});
            finishConnection(CloseReason::HandshakeFailed, std::nullopt);
        } else {
            finishConnection(channel_->failure() == secure::HandshakeFailure::DecryptFailed ? CloseReason::DecryptFailed
                                                                                             : CloseReason::ProtocolViolation,
                             std::nullopt);
        }
    }
    return status;
}

void ControlServer::tick(uint64_t now_ms) {
    if (closed_) return;
    if (!authenticated_) {
        if (!channel_->checkTimeout(now_ms).ok()) {
            writeEvent(EventId::RelayHandshakeRejected,
                       {Field::text(config_.node), Field::text(config_.client_address),
                        Field::text(secure::handshakeFailureName(channel_->failure()))});
            finishConnection(CloseReason::HandshakeFailed, std::nullopt);
        }
        return;
    }
    if (now_ms >= last_received_ms_ && now_ms - last_received_ms_ >= config_.timing.keepalive_timeout_ms) {
        return finishConnection(CloseReason::KeepaliveTimeout, std::nullopt);
    }
    if (user_id_.empty() && now_ms >= opened_ms_ && now_ms - opened_ms_ >= config_.timing.unregistered_limit_ms) {
        return finishConnection(CloseReason::ByeExpired, ByeReason::Expired);
    }
    if (now_ms >= last_ping_ms_ && now_ms - last_ping_ms_ >= config_.timing.ping_interval_ms) {
        // Klient, ktery posila jiny provoz, ale na pingy neodpovida: po timing.max_unanswered_pings konec
        // (KeepaliveTimeout), jinak by open_pings_ rostla bez meze. 0 = bez meze (drivejsi chovani).
        const uint32_t max_open = config_.timing.max_unanswered_pings;
        if (max_open > 0 && open_pings_.size() >= max_open) return finishConnection(CloseReason::KeepaliveTimeout, std::nullopt);
        last_ping_ms_ = now_ms;
        Request ping;
        ping.request_id = next_request_id_++;
        ping.body = Ping{};
        open_pings_.insert(ping.request_id);
        sendPlain(encodeRequest(ping));
    }
}

uint64_t ControlServer::nextWakeMs() const noexcept {
    if (closed_) return 0;
    if (!authenticated_) return opened_ms_ + config_.timing.handshake_timeout_ms + 1;
    uint64_t wake = std::min(last_ping_ms_ + config_.timing.ping_interval_ms,
                             last_received_ms_ + config_.timing.keepalive_timeout_ms);
    if (user_id_.empty()) wake = std::min(wake, opened_ms_ + config_.timing.unregistered_limit_ms);
    return wake;
}

void ControlServer::transportClosed(CloseReason reason) {
    if (closed_) return;
    if (!authenticated_) {
        channel_->transportClosed();
        writeEvent(EventId::RelayHandshakeRejected,
                   {Field::text(config_.node), Field::text(config_.client_address),
                    Field::text(secure::handshakeFailureName(channel_->failure()))});
        reason = CloseReason::HandshakeFailed;
    } else {
        channel_->transportClosed();
    }
    closed_ = true;
    close_reason_ = reason;
    active_.reset();
    queue_.clear();
    if (hello_done_) audit(EventId::Disconnect, realm_, user_id_, "ok", {Field::text(closeReasonName(reason))});
}

void ControlServer::close(ByeReason reason) { finishConnection(byeCloseReason(reason), reason); }

void ControlServer::transportClosed(CloseReason reason, uint64_t now_ms) {
    (void)now_ms;
    transportClosed(reason);
}

void ControlServer::close(ByeReason reason, uint64_t now_ms) {
    (void)now_ms;
    close(reason);
}

Status ControlServer::notify(const Notification& notification, uint64_t now_ms) {
    (void)now_ms;
    return notify(notification);
}

Result<bool> ControlServer::offerNotification(const Notification& notification, uint64_t now_ms) {
    (void)now_ms;
    return offerNotification(notification);
}

// ---- Prijem zprav ----------------------------------------------------------------------------------

void ControlServer::handleMessage(ByteView plaintext, uint64_t now_ms) {
    const DecodedMessage message = decodeMessage(plaintext);
    if (message.failure != DecodeFailure::None) {
        if (message.kind == MessageKind::Request && message.request_id.has_value() &&
            message.failure != DecodeFailure::TooLarge) {
            sendPlain(encodeError(*message.request_id,
                                  ErrorInfo{message.failure == DecodeFailure::UnknownType ? ProtocolError::UnknownType
                                                                                          : ProtocolError::Invalid,
                                            0}));
            return;
        }
        return finishConnection(CloseReason::ProtocolViolation, ByeReason::Invalid);
    }
    switch (*message.kind) {
        case MessageKind::Response:
            // Relay posila jako pozadavek jen `ping`; jina odpoved nema na co odpovidat.
            if (open_pings_.erase(message.response.reply_to) == 0) {
                return finishConnection(CloseReason::ProtocolViolation, ByeReason::Invalid);
            }
            if (hello_done_) issue(RefreshPresence{}, false);
            break;
        case MessageKind::Notification:
            if (const auto* bye = std::get_if<Bye>(&message.notification)) {
                return finishConnection(byeCloseReason(bye->reason), std::nullopt);
            }
            return finishConnection(CloseReason::ProtocolViolation, ByeReason::Invalid);
        case MessageKind::Request:
            if (std::holds_alternative<Ping>(message.request.body)) {
                sendPlain(encodeResult(message.request.request_id, EmptyResult{}));
                if (hello_done_) issue(RefreshPresence{}, false);
                break;
            }
            if (queue_.size() >= kRequestQueueMax) return finishConnection(CloseReason::ProtocolViolation, ByeReason::Invalid);
            queue_.push_back(message.request);
            drainQueue(now_ms);
            break;
    }
}

void ControlServer::drainQueue(uint64_t now_ms) {
    while (!closed_ && !active_.has_value() && !queue_.empty()) {
        const Request request = std::move(queue_.front());
        queue_.pop_front();
        startRequest(request, now_ms);
    }
}

void ControlServer::startRequest(const Request& request, uint64_t now_ms) {
    active_.emplace();
    active_->request = request;
    const MessageType type = requestType(request.body);

    // Zpravy verze 4 zna jen spojeni, ktere verzi 4 vyjednalo.
    if (isVersion4Type(type)) {
        if (!hello_done_ || protocol_version_ < kControlProtocolVersionAccountBinding) {
            return replyError(hello_done_ ? ProtocolError::UnknownType : ProtocolError::NotAllowed);
        }
        return startVersion4(request, now_ms);
    }
    // Zpravy verze 2 zna jen spojeni, ktere verzi 2 vyjednalo.
    if (isVersion2Type(type) && (!hello_done_ || protocol_version_ < kControlProtocolVersionPairingMailbox)) {
        return replyError(hello_done_ ? ProtocolError::UnknownType : ProtocolError::NotAllowed);
    }
    if (isVersion2Type(type)) {
        (void)startVersion2(request, now_ms);
        return;
    }

    // Ktera zprava je kdy dovolena (ap-messages.md, kap. 1).
    const bool registered = !user_id_.empty();
    const bool for_registered = type == MessageType::DeviceAddApprove || type == MessageType::DeviceAddReject ||
                                type == MessageType::Connect || type == MessageType::InviteCreate ||
                                type == MessageType::InviteCancel || type == MessageType::InviteFetch ||
                                type == MessageType::InviteAccept || type == MessageType::InviteDone ||
                                type == MessageType::InviteReject || type == MessageType::InviteStatus ||
                                type == MessageType::ContactRemove || type == MessageType::GroupEdgesSync;
    if (type != MessageType::Hello && (!hello_done_ || registered != for_registered)) {
        return replyError(ProtocolError::NotAllowed);
    }

    if (const auto* hello = std::get_if<Hello>(&request.body)) {
        startHello(*hello);
    } else if (const auto* reg = std::get_if<Register>(&request.body)) {
        if (reg->realm != realm_ || reg->device_name != device_info_.device_name ||
            reg->device_class != device_info_.device_class) {
            auditRegister("register", "invalid", nullptr, reg->email);
            return replyError(ProtocolError::Invalid);
        }
        issue(StartRegistration{reg->realm, reg->email, reg->device_name, reg->device_class}, true);
    } else if (const auto* confirm = std::get_if<RegisterConfirm>(&request.body)) {
        if (!registration_.active || registration_.id != confirm->registration_id) {
            auditRegister("confirm", "expired", &confirm->registration_id, {});
            return replyError(ProtocolError::Expired);
        }
        if (registration_.state != PendingState::WaitingCode) {
            auditRegister("confirm", "not_allowed", &confirm->registration_id, registration_.email);
            return replyError(ProtocolError::NotAllowed);
        }
        issue(VerifyRegistrationCode{confirm->registration_id, confirm->totp_code}, true);
    } else if (const auto* init = std::get_if<AccountInit>(&request.body)) {
        // Bez potvrzeneho kodu z telefonu (krok brany) ucet nevznikne.
        if (!registration_.active || registration_.state != PendingState::WaitingAccountInit) {
            auditRegister("account_init", "expired", registration_.active ? &registration_.id : nullptr, registration_.email);
            return replyError(ProtocolError::Expired);
        }
        // Seznam verze 1 podepsany user_public_key s jedinym zarizenim = timto.
        identity::Account account;
        account.user_public_key = init->user_public_key;
        account.user_id = registration_.user_id;
        account.realm = realm_;
        const Result<identity::ListDecision> decision = identity::acceptDeviceList(init->device_list, account, {});
        const bool valid = decision.ok() && decision.value().verdict == identity::ListVerdict::Accepted &&
                           decision.value().list.version == 1 && decision.value().list.devices.size() == 1 &&
                           decision.value().list.devices.front().signing_key == deviceSigningKey();
        if (!valid) {
            auditRegister("account_init", "invalid", &registration_.id, registration_.email, registration_.user_id);
            return replyError(ProtocolError::Invalid);
        }
        CreateAccount command;
        command.registration_id = registration_.id;
        command.user_id = registration_.user_id;
        command.realm = realm_;
        command.user_public_key = init->user_public_key;
        command.signed_device_list = init->device_list;
        command.version = decision.value().list.version;
        command.list_hash = decision.value().list_hash;
        issue(std::move(command), true);
    } else if (const auto* cancel = std::get_if<RegisterCancel>(&request.body)) {
        if (!registration_.active || registration_.id != cancel->registration_id) return replyResult(EmptyResult{});
        issue(CancelRegistration{cancel->registration_id}, true);
    } else if (const auto* add = std::get_if<DeviceAddRequest>(&request.body)) {
        // Pridani zarizeni jen ve verzi 4: dohodovy klic se podepise az pro ucet (ap-ka/2, device_add_signed).
        if (protocol_version_ < kControlProtocolVersionAccountBinding) {
            auditDeviceAdd("request", "version_incompatible", nullptr, add->email);
            return replyError(ProtocolError::VersionIncompatible);
        }
        // Zavazek je povinny, podpis bez uctu chybi; klic musi byt platny bod.
        const bool valid = add->device_name == device_info_.device_name &&
                           add->device_class == device_info_.device_class && add->commit.has_value() &&
                           !add->key_agreement_signature.has_value() &&
                           crypto::p256ParsePublicKey(add->key_agreement_key).ok();
        if (!valid) {
            auditDeviceAdd("request", "invalid", nullptr, add->email);
            return replyError(ProtocolError::Invalid);
        }
        StartDeviceAdd command;
        command.commit = add->commit;
        command.realm = realm_;
        command.email = add->email;
        command.device_name = add->device_name;
        command.device_class = add->device_class;
        command.signing_key = deviceSigningKey();
        command.key_agreement_key = add->key_agreement_key;
        issue(std::move(command), true);
    } else if (const auto* code = std::get_if<DeviceAddConfirm>(&request.body)) {
        if (!pairing_.active || pairing_.id != code->pairing_id) {
            auditDeviceAdd("confirm", "expired", &code->pairing_id, {});
            return replyError(ProtocolError::Expired);
        }
        if (pairing_.state != PendingState::WaitingCode) {
            auditDeviceAdd("confirm", "not_allowed", &code->pairing_id, pairing_.email);
            return replyError(ProtocolError::NotAllowed);
        }
        issue(VerifyDeviceAddCode{code->pairing_id, code->totp_code}, true);
    } else if (const auto* approve = std::get_if<DeviceAddApprove>(&request.body)) {
        startApprove(*approve, now_ms);
    } else if (const auto* reject = std::get_if<DeviceAddReject>(&request.body)) {
        startReject(*reject, now_ms);
    } else if (const auto* connect = std::get_if<Connect>(&request.body)) {
        const std::vector<Field> extra = {emptyId(), Field::bytes(connect->target_device_id), Field::text(connect->application)};
        if (connect->target_device_id == deviceId() || !held_.has_value()) {
            audit(EventId::SessionOpen, realm_, user_id_, "not_allowed", extra);
            return replyError(ProtocolError::NotAllowed);
        }
        const bool own_device = findDevice(held_->list, connect->target_device_id) != nullptr;
        const bool cross_account_allowed =
            std::find(cross_account_applications_.begin(), cross_account_applications_.end(), connect->application) !=
            cross_account_applications_.end();
        if (!own_device && !cross_account_allowed) {
            audit(EventId::SessionOpen, realm_, user_id_, "not_allowed", extra);
            return replyError(ProtocolError::NotAllowed);
        }
        issue(OpenSession{user_id_, realm_, connect->target_device_id, connect->application}, true);
    } else if (const auto* inv_create = std::get_if<InviteCreate>(&request.body)) {
        issue(InviteCreateCmd{realm_, user_id_, inv_create->handle, inv_create->box}, true);
    } else if (const auto* inv_cancel = std::get_if<InviteCancel>(&request.body)) {
        issue(InviteCancelCmd{realm_, user_id_, inv_cancel->handle}, true);
    } else if (const auto* inv_fetch = std::get_if<InviteFetch>(&request.body)) {
        issue(InviteFetchCmd{realm_, user_id_, inv_fetch->handle}, true);
    } else if (const auto* inv_accept = std::get_if<InviteAccept>(&request.body)) {
        issue(InviteAcceptCmd{realm_, user_id_, inv_accept->handle, inv_accept->box}, true);
    } else if (const auto* inv_done = std::get_if<InviteDone>(&request.body)) {
        // Box vysledku je pole verze 3: spojeni verze 2 ho poslat nesmi.
        if (inv_done->box && protocol_version_ < kControlProtocolVersionInviteNotices) return replyError(ProtocolError::Invalid);
        issue(InviteDoneCmd{realm_, user_id_, inv_done->handle, inv_done->box}, true);
    } else if (const auto* inv_reject = std::get_if<InviteReject>(&request.body)) {
        issue(InviteRejectCmd{realm_, user_id_, inv_reject->handle}, true);
    } else if (const auto* inv_status = std::get_if<InviteStatus>(&request.body)) {
        issue(InviteStatusCmd{realm_, user_id_, inv_status->handle}, true);
    } else if (const auto* contact_rm = std::get_if<ContactRemove>(&request.body)) {
        if (contact_rm->peer_user_id == user_id_) return replyError(ProtocolError::Invalid);
        issue(ContactRemoveCmd{realm_, user_id_, contact_rm->peer_user_id}, true);
    } else if (const auto* group_sync = std::get_if<GroupEdgesSync>(&request.body)) {
        issue(GroupEdgesSyncCmd{realm_, user_id_, group_sync->group_id, group_sync->member_user_ids, group_sync->remove}, true);
    } else {
        replyError(ProtocolError::NotAllowed);
    }
}

void ControlServer::startHello(const Hello& hello) {
    // Opakovane `hello` smi prijit kdykoli, ale ne s jinym realmem.
    if (hello_done_ && hello.realm != realm_) return replyError(ProtocolError::Invalid);
    LookupDevice command;
    command.realm = hello.realm;
    if (!hello.device_list.empty()) {
        HeldList candidate;
        if (parseHeld(hello.device_list, candidate) && candidate.list.realm == hello.realm &&
            validUserId(candidate.list.user_id)) {
            command.hint_user_id = candidate.list.user_id;
        }
    }
    issue(std::move(command), true);
}

// Spolecne kontroly `device_add_approve` / `device_add_reject`: zadost znama tomuto pocitaci,
// platna, nerozhodnuta, a rozhoduje pocitac uctu. Pri neuspechu odpovi a vraci nullptr.
const ControlServer::KnownPairing* ControlServer::decisionPairing(const Id16& pairing_id, std::string_view step,
                                                                  uint64_t now_ms) {
    const auto found = known_pairings_.find(pairing_id);
    if (found == known_pairings_.end() || found->second.expires_at <= now_ms / 1000) {
        auditDeviceAdd(step, "expired", &pairing_id, {}, user_id_);
        replyError(ProtocolError::Expired);
        return nullptr;
    }
    if (found->second.resolved) {
        auditDeviceAdd(step, "already_resolved", &pairing_id, {}, user_id_);
        replyError(ProtocolError::AlreadyResolved);
        return nullptr;
    }
    const identity::DeviceEntry* own = held_.has_value() ? findDevice(held_->list, deviceId()) : nullptr;
    if (own == nullptr || (own->device_class != DeviceClass::Computer && !allow_phone_user_key_)) {
        auditDeviceAdd(step, "not_allowed", &pairing_id, {}, user_id_);
        replyError(ProtocolError::NotAllowed);
        return nullptr;
    }
    // Verze 2: zadost se zavazkem rozhoduje jen zarizeni, ktere ji otevrelo; schvalit jde az po
    // reveal (to schvalujici zarizeni overilo zavazek a ukazalo kratky kod). Zamitnout smi i bez otevreni.
    // Verze 4: schvalit jde az po doruceni podpisu ap-ka/2 noveho zarizeni (device_add_signature).
    const KnownPairing& known = found->second;
    const bool approve_early = step == "approve" && (!known.claimed || !known.revealed ||
                                                     (protocol_version_ >= kControlProtocolVersionAccountBinding &&
                                                      !known.signature_delivered));
    if (known.commitment && (known.claimed_elsewhere || approve_early)) {
        auditDeviceAdd(step, "not_allowed", &pairing_id, {}, user_id_);
        replyError(ProtocolError::NotAllowed);
        return nullptr;
    }
    return &found->second;
}

void ControlServer::startApprove(const DeviceAddApprove& approve, uint64_t now_ms) {
    const KnownPairing* pairing = decisionPairing(approve.pairing_id, "approve", now_ms);
    if (pairing == nullptr) return;
    const auto refuse = [&](ProtocolError code) {
        auditDeviceAdd("approve", protocolErrorName(code), &approve.pairing_id, {}, user_id_);
        replyError(code);
    };
    // Pocitac (a telefon pri allow_phone_user_key_) dostava obaleny uzivatelsky klic.
    const bool expects_wrapped = pairing->device_class == DeviceClass::Computer || allow_phone_user_key_;
    if (expects_wrapped != !approve.wrapped_user_key.empty()) {
        return refuse(ProtocolError::Invalid);
    }
    identity::Account account;
    account.user_public_key = user_public_key_;
    account.user_id = user_id_;
    account.realm = realm_;
    const Result<identity::ListDecision> decision = identity::acceptDeviceList(approve.device_list, account, held_->list_bytes);
    if (!decision.ok()) return refuse(ProtocolError::Invalid);
    const identity::ListVerdict verdict = decision.value().verdict;
    if (verdict == identity::ListVerdict::Older || verdict == identity::ListVerdict::Unchanged ||
        verdict == identity::ListVerdict::Fork || verdict == identity::ListVerdict::BrokenChain) {
        return refuse(ProtocolError::StaleList);
    }
    if (verdict != identity::ListVerdict::Accepted || findDevice(decision.value().list, pairing->new_device_id) == nullptr ||
        decision.value().list.devices.size() > max_devices_) {
        return refuse(ProtocolError::Invalid);
    }
    for (const identity::DeviceEntry& entry : decision.value().list.devices) {
        if (findDevice(held_->list, entry.device_id) == nullptr && entry.device_id != pairing->new_device_id) {
            return refuse(ProtocolError::Invalid);
        }
    }
    ApproveDeviceAdd command;
    command.pairing_id = approve.pairing_id;
    command.user_id = user_id_;
    command.realm = realm_;
    command.signed_device_list = approve.device_list;
    command.version = decision.value().list.version;
    command.list_hash = decision.value().list_hash;
    command.held_list_hash = held_->hash;
    command.wrapped_user_key = approve.wrapped_user_key;
    command.new_device_id = pairing->new_device_id;
    for (const identity::DeviceEntry& entry : held_->list.devices) {
        if (findDevice(decision.value().list, entry.device_id) == nullptr) command.removed_device_ids.push_back(entry.device_id);
    }
    issue(std::move(command), true);
}

void ControlServer::startReject(const DeviceAddReject& reject, uint64_t now_ms) {
    if (decisionPairing(reject.pairing_id, "reject", now_ms) == nullptr) return;
    issue(RejectDeviceAdd{reject.pairing_id, user_id_}, true);
}

// ---- Vysledky prikazu ------------------------------------------------------------------------------

Status ControlServer::complete(uint64_t command_id, const CommandResult& result, uint64_t now_ms) {
    if (closed_) return badCall("connection is closed");
    if (!active_.has_value() || active_->command_id != command_id) return badCall("no command with this id awaits a result");
    if (!validAuditLimit(result.limit)) return badCall("limit is not a value of audit_limit");
    const Status status = std::holds_alternative<LookupDevice>(active_->command) ? completeLookup(result) : completeCommand(result);
    if (!status.ok()) return status;
    drainQueue(now_ms);
    return okStatus();
}

Status ControlServer::completeLookup(const CommandResult& result) {
    using S = CommandStatus;
    if (!statusIn(result.status, {S::Ok, S::RealmUnknown, S::Unavailable})) return badCall("status does not belong to lookup_device");
    const Hello& hello = std::get<Hello>(active_->request.body);
    if (result.status == S::RealmUnknown) {
        writeEvent(EventId::HelloRejected, {Field::text(config_.node), Field::text(config_.client_address),
                                            Field::bytes(deviceId()), Field::text("realm_unknown")});
        replyError(ProtocolError::RealmUnknown);
        return okStatus();
    }
    if (result.status == S::Unavailable) {
        replyError(ProtocolError::Unavailable, retryOf(result, 0));
        return okStatus();
    }

    if (result.realm_policy.has_value()) {
        if (result.realm_policy->max_devices == 0) return badCall("realm_policy.max_devices must be positive");
        for (const std::string& app : result.realm_policy->cross_account_applications) {
            if (!validApplication(app)) return badCall("realm_policy.cross_account_applications contains an invalid application");
        }
    }

    HelloWork work;
    HeldList  held;
    if (result.account.has_value()) {
        if (!validUserId(result.account->user_id) || !parseHeld(result.account->signed_device_list, held)) {
            return badCall("account of lookup_device is not valid (user_id, signed_device_list)");
        }
        work.account = result.account;
        work.held_signed = result.account->signed_device_list;
        work.registered = identity::isDeviceInList(held.list, deviceId(), deviceSigningKey());
    } else if (!hello.device_list.empty() && config_.lookup_account_by_user_id) {
        // Atomicka migrace zarizeni A -> B: device_id jeste neni v ulozenem seznamu (verze N),
        // ale hello nese podepsany device_list (verze N+1) s user_id uctu.
        HeldList candidate;
        if (parseHeld(hello.device_list, candidate) && candidate.list.realm == hello.realm &&
            validUserId(candidate.list.user_id)) {
            if (std::optional<ServerAccount> looked_up = config_.lookup_account_by_user_id(hello.realm, candidate.list.user_id)) {
                HeldList stored_held;
                if (looked_up->user_id == candidate.list.user_id && parseHeld(looked_up->signed_device_list, stored_held)) {
                    held = std::move(stored_held);
                    work.account = std::move(*looked_up);
                    work.held_signed = work.account->signed_device_list;
                    work.registered = identity::isDeviceInList(held.list, deviceId(), deviceSigningKey());
                }
            }
        }
    }
    if (result.pending.has_value()) {
        // Tvar pending overi kodek pri odpovedi; tady jen to, co by rozbilo stav spojeni.
        HelloResult probe;
        probe.pending = result.pending;
        if (!encodeResult(0, probe).ok()) return badCall("pending of lookup_device is outside the schema");
        work.pending = result.pending;
    }
    const std::string user_id = work.registered ? work.account->user_id : std::string();

    for (const uint16_t version : hello.protocol_versions) {
        if (std::find(config_.protocol_versions.begin(), config_.protocol_versions.end(), version) !=
            config_.protocol_versions.end()) {
            work.protocol_version = std::max(work.protocol_version, version);
        }
    }
    if (work.protocol_version == 0) {
        audit(EventId::Connect, hello.realm, user_id, "version_incompatible",
              {Field::text(deviceStateName(work.registered ? DeviceState::Registered : DeviceState::Unregistered)),
               Field::text(hello.device_info.ap_version), Field::text(hello.device_info.os_version)});
        replyError(ProtocolError::VersionIncompatible);
        return okStatus();
    }

    active_->hello = std::move(work);
    if (result.realm_policy.has_value()) {
        allow_phone_user_key_ = result.realm_policy->allow_phone_user_key;
        max_devices_ = result.realm_policy->max_devices;
        cross_account_applications_ = result.realm_policy->cross_account_applications;
    } else {
        allow_phone_user_key_ = config_.allow_phone_user_key;
        max_devices_ = config_.max_devices;
        cross_account_applications_ = config_.cross_account_applications;
    }

    HelloWork& stored = active_->hello;
    if (stored.account.has_value() && !hello.device_list.empty()) {
        // Seznam od zarizeni: pravidla prijeti proti drzenemu; prevezme se jen `accepted`.
        // Pro migraci A -> B (nove device_id mimo drzeny seznam N) musi byt toto zarizeni
        // zaroven clenem noveho podepsaneho seznamu (verze N+1) a nesmi pribyt zadne treti zarizeni.
        identity::Account account;
        account.user_public_key = stored.account->user_public_key;
        account.user_id = stored.account->user_id;
        account.realm = hello.realm;
        const Result<identity::ListDecision> decision = identity::acceptDeviceList(hello.device_list, account, held.list_bytes);
        const identity::ListVerdict verdict = decision.ok() ? decision.value().verdict : identity::ListVerdict::Invalid;
        const bool allowed_sender =
            stored.registered || (decision.ok() && identity::isDeviceInList(decision.value().list, deviceId(), deviceSigningKey()));
        bool only_known_or_self = decision.ok() && decision.value().list.devices.size() <= max_devices_;
        if (only_known_or_self) {
            for (const identity::DeviceEntry& entry : decision.value().list.devices) {
                if (findDevice(held.list, entry.device_id) == nullptr && entry.device_id != deviceId()) {
                    only_known_or_self = false;
                    break;
                }
            }
        }
        if (verdict == identity::ListVerdict::Accepted && allowed_sender && only_known_or_self) {
            stored.new_signed = hello.device_list;
            stored.new_version = decision.value().list.version;
            stored.new_hash = decision.value().list_hash;
            StoreDeviceList command;
            command.user_id = account.user_id;
            command.realm = hello.realm;
            command.signed_device_list = hello.device_list;
            command.version = stored.new_version;
            command.list_hash = stored.new_hash;
            command.held_list_hash = held.hash;
            issue(std::move(command), true);
            return okStatus();
        }
        if (verdict != identity::ListVerdict::Unchanged) {
            const bool content = decision.ok() && decision.value().content_valid;
            const bool envelope = decision.ok() && decision.value().envelope_valid;
            const char* reason =
                verdict == identity::ListVerdict::Accepted ? "invalid" : identity::listVerdictName(verdict);
            audit(EventId::DeviceListRefused, hello.realm, account.user_id, "ok",
                  {Field::integer(content ? decision.value().list.version : 0),
                   envelope ? Field::bytes(decision.value().list_hash) : emptyId(),
                   Field::text(reason)});
        }
    }
    continueHello();
    return okStatus();
}

// Po vyhledani (a pripadnem ulozeni seznamu): rozhodne stav zarizeni a pending a zapise spojeni.
void ControlServer::continueHello() {
    const Hello& hello = std::get<Hello>(active_->request.body);
    HelloWork&   work = active_->hello;
    if (work.registered && work.pending.has_value()) {
        const Pending& pending = *work.pending;
        if (pending.kind == PendingKind::DeviceAdd && pending.state == PendingState::Approved && hello.device_list.empty()) {
            // Vysledek pridani zarizeni jeste neni ulozeny: zarizeni zustava neregistrovane,
            // dokud neposle `hello` se seznamem.
            work.registered = false;
        } else {
            if (pending.kind == PendingKind::DeviceAdd) work.finished_device_add = pending.id;
            work.pending.reset();
        }
    }
    SessionReady command;
    command.realm = hello.realm;
    command.user_id = work.registered ? work.account->user_id : std::string();
    command.device_info = hello.device_info;
    command.list_changed = work.list_changed;
    command.finished_device_add = work.finished_device_add;
    issue(std::move(command), true);
}

Status ControlServer::completeCommand(const CommandResult& result) {
    using S = CommandStatus;
    const S           status = result.status;
    const CommandBody command = active_->command;
    const char*       outcome = commandStatusName(status);
    const std::string limit = status == S::Throttled ? result.limit : std::string();

    if (std::holds_alternative<StoreDeviceList>(command)) {
        if (!statusIn(status, {S::Ok, S::StaleList, S::NotAllowed, S::Unavailable})) {
            return badCall("status does not belong to store_device_list");
        }
        if (status == S::Unavailable) {
            replyError(ProtocolError::Unavailable, retryOf(result, 0));
            return okStatus();
        }
        HelloWork& work = active_->hello;
        if (status == S::Ok) {
            HeldList held;
            if (!parseHeld(work.new_signed, held)) return badCall("stored list is not valid");
            work.held_signed = work.new_signed;
            work.list_changed = true;
            work.registered = identity::isDeviceInList(held.list, deviceId(), deviceSigningKey());
            audit(EventId::DeviceListStored, std::get<StoreDeviceList>(command).realm, work.account->user_id, "ok",
                  {Field::integer(work.new_version), Field::bytes(work.new_hash)});
        } else if (status == S::NotAllowed) {
            audit(EventId::DeviceListRefused, std::get<StoreDeviceList>(command).realm, work.account->user_id, "ok",
                  {Field::integer(work.new_version), Field::bytes(work.new_hash), Field::text("invalid")});
        }
        continueHello();
        return okStatus();
    }

    if (const auto* ready = std::get_if<SessionReady>(&command)) {
        if (!statusIn(status, {S::Ok, S::Unavailable})) return badCall("status does not belong to session_ready");
        if (status == S::Unavailable) {
            replyError(ProtocolError::Unavailable, retryOf(result, 0));
            return okStatus();
        }
        HelloWork& work = active_->hello;
        realm_ = ready->realm;
        device_info_ = ready->device_info;
        user_id_ = ready->user_id;
        hello_done_ = true;
        protocol_version_ = work.protocol_version;
        held_.reset();
        if (work.account.has_value() && work.registered) {
            HeldList held;
            if (parseHeld(work.held_signed, held)) held_ = std::move(held);
            user_public_key_ = work.account->user_public_key;
        }
        registration_ = OperationState();
        pairing_ = OperationState();
        if (work.pending.has_value()) {
            OperationState& operation = work.pending->kind == PendingKind::Registration ? registration_ : pairing_;
            operation.active = true;
            operation.id = work.pending->id;
            operation.state = work.pending->state;
            operation.user_id = work.pending->user_id;
        }
        const DeviceState state = deviceState();
        audit(EventId::Connect, realm_, user_id_, "ok",
              {Field::text(deviceStateName(state)), Field::text(device_info_.ap_version), Field::text(device_info_.os_version)});
        HelloResult reply;
        reply.device_state = state;
        reply.user_id = user_id_;
        reply.protocol_version = work.protocol_version;
        reply.pending = work.pending;
        const std::vector<uint8_t> held_signed = held_.has_value() ? held_->signed_list : std::vector<uint8_t>();
        replyResult(reply);
        // Po kazdem `hello` dostane registrovane zarizeni seznam, ktery relay drzi.
        if (!held_signed.empty()) sendPlain(encodeNotification(DeviceListUpdate{held_signed}));
        return okStatus();
    }

    if (const auto* start = std::get_if<StartRegistration>(&command)) {
        if (!statusIn(status, {S::Ok, S::Throttled, S::RealmFull, S::RealmLocked, S::RealmUnknown, S::EmailFailed, S::Unavailable})) {
            return badCall("status does not belong to start_registration");
        }
        if (status == S::Unavailable) {
            replyError(ProtocolError::Unavailable, retryOf(result, 0));
            return okStatus();
        }
        if (status == S::Ok || status == S::EmailFailed) {
            RegisterResult reply{result.id, result.registration_code, result.expires_at};
            if (status == S::Ok && !encodeResult(0, reply).ok()) return badCall("registration_code or expires_at is outside the schema");
            auditRegister("register", "ok", &result.id, start->email);
            if (status == S::EmailFailed) {
                // E-mail neodesel: zarizeni dostane `unavailable` s prodlevou, registrace nevznikla.
                auditRegister("email_sent", "email_failed", &result.id, start->email);
                audit(EventId::EmailFailed, realm_, user_id_, "ok",
                      {Field::text("registration"), Field::text(events::emailHint(start->email))});
                replyError(ProtocolError::Unavailable, retryOf(result, kEmailRetrySeconds));
                return okStatus();
            }
            auditRegister("email_sent", "ok", &result.id, start->email);
            registration_ = OperationState();
            registration_.active = true;
            registration_.id = result.id;
            registration_.state = PendingState::WaitingEmail;
            registration_.email = start->email;
            pairing_ = OperationState();   // zarizeni ma nejvys jednu rozpracovanou operaci
            replyResult(reply);
            return okStatus();
        }
        auditRegister("register", outcome, nullptr, start->email, {},
                      status == S::Throttled && limit.empty() ? std::string("registration_address") : limit);
        replyError(errorOf(status), status == S::Throttled ? retryOf(result, 1) : 0);
        return okStatus();
    }

    if (const auto* verify = std::get_if<VerifyRegistrationCode>(&command)) {
        if (!statusIn(status, {S::Ok, S::BadCode, S::Expired, S::NotAllowed, S::Throttled, S::RealmFull, S::RealmLocked, S::Unavailable})) {
            return badCall("status does not belong to verify_registration_code");
        }
        if (status == S::Unavailable) {
            replyError(ProtocolError::Unavailable, retryOf(result, 0));
            return okStatus();
        }
        const std::string email = result.email.empty() ? registration_.email : result.email;
        if (status == S::Ok) {
            if (!validUserId(result.user_id)) return badCall("user_id of verify_registration_code is not valid");
            registration_.state = PendingState::WaitingAccountInit;
            registration_.user_id = result.user_id;
            registration_.email = email;
            auditRegister("confirm", "ok", &verify->registration_id, email, result.user_id);
            replyResult(RegisterConfirmResult{result.user_id});
            return okStatus();
        }
        auditRegister("confirm", outcome, &verify->registration_id, email, {},
                      status == S::Throttled && limit.empty() ? std::string("totp") : limit);
        if (status == S::Expired) registration_ = OperationState();
        replyError(errorOf(status), status == S::Throttled ? retryOf(result, 1) : 0);
        return okStatus();
    }

    if (const auto* create = std::get_if<CreateAccount>(&command)) {
        if (!statusIn(status, {S::Ok, S::Expired, S::NotAllowed, S::Unavailable})) return badCall("status does not belong to create_account");
        if (status == S::Unavailable) {
            replyError(ProtocolError::Unavailable, retryOf(result, 0));
            return okStatus();
        }
        const std::string email = result.email.empty() ? registration_.email : result.email;
        if (status != S::Ok) {
            auditRegister("account_init", outcome, &create->registration_id, email, create->user_id);
            if (status == S::Expired) registration_ = OperationState();
            replyError(errorOf(status));
            return okStatus();
        }
        HeldList held;
        if (!parseHeld(create->signed_device_list, held)) return badCall("stored list is not valid");
        held_ = std::move(held);
        user_id_ = create->user_id;
        user_public_key_ = create->user_public_key;
        registration_ = OperationState();
        auditRegister("account_init", "ok", &create->registration_id, email, user_id_);
        audit(EventId::DeviceListStored, realm_, user_id_, "ok", {Field::integer(create->version), Field::bytes(create->list_hash)});
        audit(result.account_reset ? EventId::AccountReset : EventId::AccountCreated, realm_, user_id_, "ok",
              {Field::bytes(create->registration_id)});
        replyResult(EmptyResult{});
        return okStatus();
    }

    if (const auto* cancel = std::get_if<CancelRegistration>(&command)) {
        if (!statusIn(status, {S::Ok, S::Unavailable})) return badCall("status does not belong to cancel_registration");
        if (status == S::Unavailable) {
            replyError(ProtocolError::Unavailable, retryOf(result, 0));
            return okStatus();
        }
        auditRegister("cancelled", "ok", &cancel->registration_id, registration_.email);
        registration_ = OperationState();
        replyResult(EmptyResult{});
        return okStatus();
    }

    if (const auto* start = std::get_if<StartDeviceAdd>(&command)) {
        if (!statusIn(status, {S::Ok, S::Throttled, S::Unavailable})) return badCall("status does not belong to start_device_add");
        if (status == S::Unavailable) {
            replyError(ProtocolError::Unavailable, retryOf(result, 0));
            return okStatus();
        }
        if (status == S::Throttled) {
            auditDeviceAdd("request", outcome, nullptr, start->email, {}, limit.empty() ? std::string("device_add_address") : limit);
            replyError(ProtocolError::Throttled, retryOf(result, 1));
            return okStatus();
        }
        const DeviceAddRequestResult reply{result.id, result.expires_at};
        if (!encodeResult(0, reply).ok()) return badCall("expires_at is outside the schema");
        pairing_ = OperationState();
        pairing_.active = true;
        pairing_.id = result.id;
        pairing_.state = PendingState::WaitingCode;
        pairing_.email = start->email;
        pairing_.commit = start->commit;
        pairing_.key_agreement_key = start->key_agreement_key;
        registration_ = OperationState();
        auditDeviceAdd("request", "ok", &result.id, start->email);
        replyResult(reply);
        return okStatus();
    }

    if (const auto* verify = std::get_if<VerifyDeviceAddCode>(&command)) {
        if (!statusIn(status, {S::Ok, S::BadCode, S::Expired, S::NotAllowed, S::Throttled, S::PeerOffline, S::Unavailable})) {
            return badCall("status does not belong to verify_device_add_code");
        }
        if (status == S::Unavailable) {
            replyError(ProtocolError::Unavailable, retryOf(result, 0));
            return okStatus();
        }
        const std::string email = result.email.empty() ? pairing_.email : result.email;
        if (status == S::Ok) {
            if (!validUserId(result.user_id) || !crypto::p256ParsePublicKey(result.user_public_key).ok()) {
                return badCall("user_id or user_public_key of verify_device_add_code is not valid");
            }
            pairing_.state = PendingState::WaitingApproval;
            pairing_.user_id = result.user_id;   // verze 4: ucet, proti kteremu se overi device_add_signed
            auditDeviceAdd("confirm", "ok", &verify->pairing_id, email, result.user_id);
            replyResult(DeviceAddConfirmResult{result.user_public_key});
            return okStatus();
        }
        auditDeviceAdd("confirm", outcome, &verify->pairing_id, email, status == S::PeerOffline ? result.user_id : std::string(),
                       status == S::Throttled && limit.empty() ? std::string("totp") : limit);
        if (status == S::Expired) pairing_ = OperationState();
        replyError(errorOf(status), status == S::Throttled ? retryOf(result, 1) : 0);
        return okStatus();
    }

    if (const auto* approve = std::get_if<ApproveDeviceAdd>(&command)) {
        if (!statusIn(status, {S::Ok, S::Expired, S::AlreadyResolved, S::StaleList, S::NotAllowed, S::Invalid, S::Unavailable})) {
            return badCall("status does not belong to approve_device_add");
        }
        if (status == S::Unavailable) {
            replyError(ProtocolError::Unavailable, retryOf(result, 0));
            return okStatus();
        }
        if (status != S::Ok) {
            auditDeviceAdd("approve", outcome, &approve->pairing_id, result.email, user_id_);
            if (status == S::AlreadyResolved || status == S::Expired) known_pairings_.erase(approve->pairing_id);
            replyError(errorOf(status));
            return okStatus();
        }
        HeldList held;
        if (!parseHeld(approve->signed_device_list, held)) return badCall("stored list is not valid");
        held_ = std::move(held);
        known_pairings_.erase(approve->pairing_id);
        auditDeviceAdd("approve", "ok", &approve->pairing_id, result.email, user_id_);
        audit(EventId::DeviceListStored, realm_, user_id_, "ok", {Field::integer(approve->version), Field::bytes(approve->list_hash)});
        const auto replaced = std::min_element(approve->removed_device_ids.begin(), approve->removed_device_ids.end());
        audit(EventId::DeviceAdded, realm_, user_id_, "ok",
              {Field::bytes(approve->pairing_id), Field::bytes(approve->new_device_id),
               replaced != approve->removed_device_ids.end() ? Field::bytes(*replaced) : emptyId(),
               Field::integer(approve->version)});
        replyResult(EmptyResult{});
        return okStatus();
    }

    if (const auto* reject = std::get_if<RejectDeviceAdd>(&command)) {
        if (!statusIn(status, {S::Ok, S::Expired, S::AlreadyResolved, S::NotAllowed, S::Unavailable})) {
            return badCall("status does not belong to reject_device_add");
        }
        if (status == S::Unavailable) {
            replyError(ProtocolError::Unavailable, retryOf(result, 0));
            return okStatus();
        }
        auditDeviceAdd("reject", outcome, &reject->pairing_id, result.email, user_id_);
        if (status != S::NotAllowed) known_pairings_.erase(reject->pairing_id);
        if (status == S::Ok) {
            replyResult(EmptyResult{});
        } else {
            replyError(errorOf(status));
        }
        return okStatus();
    }

    if (const auto* open = std::get_if<OpenSession>(&command)) {
        if (!statusIn(status, {S::Ok, S::NotAllowed, S::PeerOffline, S::Unavailable})) return badCall("status does not belong to open_session");
        if (status == S::Unavailable) {
            replyError(ProtocolError::Unavailable, retryOf(result, 0));
            return okStatus();
        }
        if (status == S::Ok) {
            const ConnectResult reply{result.id, result.session_token, result.leg_node};
            if (!encodeResult(0, reply).ok()) return badCall("leg_node is outside the schema");
            audit(EventId::SessionOpen, realm_, user_id_, "ok",
                  {Field::bytes(result.id), Field::bytes(open->target_device_id), Field::text(open->application)});
            replyResult(reply);
            return okStatus();
        }
        audit(EventId::SessionOpen, realm_, user_id_, outcome,
              {emptyId(), Field::bytes(open->target_device_id), Field::text(open->application)});
        replyError(errorOf(status));
        return okStatus();
    }

    if (const auto* inv_create = std::get_if<InviteCreateCmd>(&command)) {
        if (!statusIn(status, {S::Ok, S::NotAllowed, S::InviteInvalid, S::Throttled, S::Unavailable})) {
            return badCall("status does not belong to invite_create");
        }
        if (status == S::Ok) {
            const InviteCreateResult reply{inv_create->handle, result.expires_in};
            if (!encodeResult(0, reply).ok()) return badCall("invite_create result is outside the schema");
            replyResult(reply);
            return okStatus();
        }
        replyError(errorOf(status), status == S::Throttled ? retryOf(result, 1) : (status == S::Unavailable ? retryOf(result, 0) : 0));
        return okStatus();
    }

    if (std::holds_alternative<InviteCancelCmd>(command)) {
        if (!statusIn(status, {S::Ok, S::NotAllowed, S::InviteInvalid, S::Unavailable})) {
            return badCall("status does not belong to invite_cancel");
        }
        if (status == S::Ok) {
            replyResult(EmptyResult{});
            return okStatus();
        }
        replyError(errorOf(status), status == S::Unavailable ? retryOf(result, 0) : 0);
        return okStatus();
    }

    if (std::holds_alternative<InviteFetchCmd>(command)) {
        if (!statusIn(status, {S::Ok, S::NotAllowed, S::InviteInvalid, S::Throttled, S::Unavailable})) {
            return badCall("status does not belong to invite_fetch");
        }
        if (status == S::Ok) {
            InviteFetchResult reply{result.invite_box, result.expires_in, std::nullopt};
            // Verze 4: ucet tvurce ze zaznamu relay je povinny (klient verze 4 vysledek bez nej odmitne);
            // nizsi verze pole nezna a nedostane ho.
            if (protocol_version_ >= kControlProtocolVersionAccountBinding) {
                if (!validUserId(result.invite_peer_user_id)) return badCall("invite_fetch result needs peer_user_id on version 4");
                reply.peer_user_id = result.invite_peer_user_id;
            }
            if (!encodeResult(0, reply).ok()) return badCall("invite_fetch result is outside the schema");
            replyResult(reply);
            return okStatus();
        }
        replyError(errorOf(status), status == S::Throttled ? retryOf(result, 1) : (status == S::Unavailable ? retryOf(result, 0) : 0));
        return okStatus();
    }

    if (std::holds_alternative<InviteAcceptCmd>(command)) {
        if (!statusIn(status, {S::Ok, S::NotAllowed, S::InviteInvalid, S::PeerOffline, S::ContactLimit, S::Throttled, S::Unavailable})) {
            return badCall("status does not belong to invite_accept");
        }
        if (status == S::Ok) {
            const InviteAcceptResult reply{result.expires_in};
            if (!encodeResult(0, reply).ok()) return badCall("invite_accept result is outside the schema");
            replyResult(reply);
            return okStatus();
        }
        replyError(errorOf(status), status == S::Throttled ? retryOf(result, 1) : (status == S::Unavailable ? retryOf(result, 0) : 0));
        return okStatus();
    }

    if (std::holds_alternative<InviteDoneCmd>(command) || std::holds_alternative<InviteRejectCmd>(command)) {
        if (!statusIn(status, {S::Ok, S::NotAllowed, S::InviteInvalid, S::InviteExpired, S::ContactLimit, S::Unavailable})) {
            return badCall("status does not belong to invite_done/invite_reject");
        }
        if (status == S::Ok) {
            replyResult(EmptyResult{});
            return okStatus();
        }
        replyError(errorOf(status), status == S::Unavailable ? retryOf(result, 0) : 0);
        return okStatus();
    }

    if (std::holds_alternative<InviteStatusCmd>(command)) {
        if (!statusIn(status, {S::Ok, S::NotAllowed, S::InviteInvalid, S::Unavailable})) {
            return badCall("status does not belong to invite_status");
        }
        if (status == S::Ok) {
            InviteStatusResult reply{result.invite_outcome, result.expires_in, std::nullopt};
            // Box vysledku (verze 3) jen u Done; spojeni verze 2 ho nedostane (nezna ho).
            if (!result.invite_box.empty()) {
                if (result.invite_outcome != InviteOutcome::Done) return badCall("invite_status box belongs to outcome done only");
                if (result.invite_box.size() > kInviteResultBoxMaxBytes) return badCall("invite_status box is larger than 256 bytes");
                if (protocol_version_ >= kControlProtocolVersionInviteNotices) reply.box = result.invite_box;
            }
            if (!encodeResult(0, reply).ok()) return badCall("invite_status result is outside the schema");
            replyResult(reply);
            return okStatus();
        }
        replyError(errorOf(status), status == S::Unavailable ? retryOf(result, 0) : 0);
        return okStatus();
    }

    if (std::holds_alternative<ContactRemoveCmd>(command)) {
        if (!statusIn(status, {S::Ok, S::NotAllowed, S::Invalid, S::Unavailable})) {
            return badCall("status does not belong to contact_remove");
        }
        if (status == S::Ok) {
            replyResult(EmptyResult{});
            return okStatus();
        }
        replyError(errorOf(status), status == S::Unavailable ? retryOf(result, 0) : 0);
        return okStatus();
    }

    if (std::holds_alternative<GroupEdgesSyncCmd>(command)) {
        if (!statusIn(status, {S::Ok, S::NotAllowed, S::Invalid, S::Throttled, S::Unavailable, S::GroupLimit,
                               S::GroupMemberLimit})) {
            return badCall("status does not belong to group_edges_sync");
        }
        if (status == S::Ok) {
            replyResult(GroupEdgesSyncResult{});
            return okStatus();
        }
        if ((status == S::GroupLimit || status == S::GroupMemberLimit) &&
            protocol_version_ < kControlProtocolVersionPairingMailbox) {
            replyError(ProtocolError::NotAllowed);   // spojeni verze 1 kody verze 2 nezna
            return okStatus();
        }
        replyError(errorOf(status),
                   status == S::Throttled ? retryOf(result, 1) : (status == S::Unavailable ? retryOf(result, 0) : 0));
        return okStatus();
    }
    bool handled = false;
    const Status version2 = completeVersion2(result, handled);
    if (handled) return version2;
    const Status version4 = completeVersion4(result, handled);
    if (handled) return version4;
    return badCall("command does not await a result");
}

// ---- Verze 2: parovani se zavazkem, push, offline schranka -------------------------------------------

namespace {

Field platformField(PushPlatform platform) { return Field::text(pushPlatformName(platform)); }

}  // namespace

// Zpravy verze 2 (spojeni verzi 2 vyjednalo). Vraci true, kdyz vydal prikaz.
bool ControlServer::startVersion2(const Request& request, uint64_t now_ms) {
    const bool registered = !user_id_.empty();
    if (const auto* challenge = std::get_if<DeviceAddChallenge>(&request.body)) {
        if (!registered) {
            replyError(ProtocolError::NotAllowed);
            return false;
        }
        const KnownPairing* pairing = decisionPairing(challenge->pairing_id, "challenge", now_ms);
        if (pairing == nullptr) return false;
        if (!pairing->commitment || pairing->claimed) {
            // Bez zavazku neni co otevirat; druhy challenge by dovolil kratky kod prepocitat.
            auditDeviceAdd("challenge", "not_allowed", &challenge->pairing_id, {}, user_id_);
            replyError(ProtocolError::NotAllowed);
            return false;
        }
        issue(DeviceAddChallengeCmd{realm_, user_id_, challenge->pairing_id, challenge->nonce_a}, true);
        return true;
    }
    if (const auto* reveal = std::get_if<DeviceAddReveal>(&request.body)) {
        if (registered) {
            replyError(ProtocolError::NotAllowed);
            return false;
        }
        if (!pairing_.active || pairing_.id != reveal->pairing_id) {
            auditDeviceAdd("reveal", "expired", &reveal->pairing_id, {});
            replyError(ProtocolError::Expired);
            return false;
        }
        if (pairing_.state != PendingState::WaitingApproval || !pairing_.challenged || pairing_.revealed) {
            auditDeviceAdd("reveal", "not_allowed", &reveal->pairing_id, pairing_.email);
            replyError(ProtocolError::NotAllowed);
            return false;
        }
        // Zavazek zadosti z tohoto spojeni: nonce, ktere nesedi, se schvalujicimu zarizeni neposle.
        if (pairing_.commit.has_value() &&
            !secure::verifyPairingCommit(*pairing_.commit, deviceSigningKey(), pairing_.key_agreement_key, reveal->nonce_b).ok()) {
            auditDeviceAdd("reveal", "invalid", &reveal->pairing_id, pairing_.email);
            replyError(ProtocolError::Invalid);
            return false;
        }
        issue(DeviceAddRevealCmd{realm_, reveal->pairing_id, reveal->nonce_b}, true);
        return true;
    }
    if (!registered) {
        replyError(ProtocolError::NotAllowed);
        return false;
    }
    if (const auto* push = std::get_if<PushRegister>(&request.body)) {
        issue(PushRegisterCmd{realm_, user_id_, deviceId(), push->platform, push->token}, true);
        return true;
    }
    if (std::holds_alternative<PushUnregister>(request.body)) {
        issue(PushUnregisterCmd{realm_, user_id_, deviceId()}, true);
        return true;
    }
    if (const auto* put = std::get_if<MailboxPut>(&request.body)) {
        if (put->target_device_id == deviceId() || !held_.has_value()) {
            audit(EventId::MailboxPut, realm_, user_id_, "not_allowed",
                  {emptyId(), Field::bytes(put->target_device_id), Field::integer(put->box.size())});
            replyError(ProtocolError::NotAllowed);
            return false;
        }
        MailboxPutCmd command;
        command.realm = realm_;
        command.user_id = user_id_;
        command.from_device_id = deviceId();
        command.target_device_id = put->target_device_id;
        command.own_device = findDevice(held_->list, put->target_device_id) != nullptr;
        command.box = put->box;
        command.expires_in = put->expires_in;
        issue(std::move(command), true);
        return true;
    }
    if (const auto* fetch = std::get_if<MailboxFetch>(&request.body)) {
        issue(MailboxFetchCmd{realm_, user_id_, deviceId(), fetch->max_items}, true);
        return true;
    }
    if (const auto* ack = std::get_if<MailboxAck>(&request.body)) {
        issue(MailboxAckCmd{realm_, user_id_, deviceId(), ack->item_ids}, true);
        return true;
    }
    replyError(ProtocolError::NotAllowed);
    return false;
}

Status ControlServer::completeVersion2(const CommandResult& result, bool& handled) {
    using S = CommandStatus;
    handled = true;
    const S           status = result.status;
    const CommandBody command = active_->command;
    const char*       outcome = commandStatusName(status);
    const auto        fail = [&](uint32_t fallback_retry) {
        replyError(errorOf(status), status == S::Throttled      ? retryOf(result, 1)
                                    : status == S::Unavailable ? retryOf(result, fallback_retry)
                                                               : 0);
    };

    if (const auto* challenge = std::get_if<DeviceAddChallengeCmd>(&command)) {
        if (!statusIn(status, {S::Ok, S::AlreadyResolved, S::Expired, S::NotAllowed, S::PeerOffline, S::Unavailable})) {
            return badCall("status does not belong to device_add_challenge");
        }
        auditDeviceAdd("challenge", outcome, &challenge->pairing_id, result.email, user_id_);
        const auto found = known_pairings_.find(challenge->pairing_id);
        if (status == S::Ok) {
            if (found != known_pairings_.end()) found->second.claimed = true;
            replyResult(EmptyResult{});
            return okStatus();
        }
        if (found != known_pairings_.end()) {
            if (status == S::AlreadyResolved) found->second.claimed_elsewhere = true;
            if (status == S::Expired) known_pairings_.erase(found);
        }
        fail(0);
        return okStatus();
    }

    if (const auto* reveal = std::get_if<DeviceAddRevealCmd>(&command)) {
        if (!statusIn(status, {S::Ok, S::Expired, S::NotAllowed, S::PeerOffline, S::Unavailable})) {
            return badCall("status does not belong to device_add_reveal");
        }
        auditDeviceAdd("reveal", outcome, &reveal->pairing_id, pairing_.email);
        if (status == S::Ok) {
            pairing_.revealed = true;
            replyResult(EmptyResult{});
            return okStatus();
        }
        if (status == S::Expired) pairing_ = OperationState();
        fail(0);
        return okStatus();
    }

    if (const auto* push = std::get_if<PushRegisterCmd>(&command)) {
        if (!statusIn(status, {S::Ok, S::Invalid, S::Throttled, S::Unavailable})) {
            return badCall("status does not belong to push_register");
        }
        audit(EventId::PushRegister, realm_, user_id_, outcome, {platformField(push->platform)});
        if (status == S::Ok) {
            replyResult(EmptyResult{});
            return okStatus();
        }
        fail(0);
        return okStatus();
    }

    if (std::holds_alternative<PushUnregisterCmd>(command)) {
        if (!statusIn(status, {S::Ok, S::Unavailable})) return badCall("status does not belong to push_unregister");
        audit(EventId::PushUnregister, realm_, user_id_, outcome, {});
        if (status == S::Ok) {
            replyResult(EmptyResult{});
            return okStatus();
        }
        fail(0);
        return okStatus();
    }

    if (const auto* put = std::get_if<MailboxPutCmd>(&command)) {
        if (!statusIn(status, {S::Ok, S::NotAllowed, S::MailboxFull, S::Throttled, S::Unavailable})) {
            return badCall("status does not belong to mailbox_put");
        }
        if (status == S::Ok) {
            const MailboxPutResult reply{result.mailbox_item_id, result.expires_at};
            if (!encodeResult(0, reply).ok()) return badCall("mailbox_put result is outside the schema");
            audit(EventId::MailboxPut, realm_, user_id_, "ok",
                  {Field::bytes(result.mailbox_item_id), Field::bytes(put->target_device_id), Field::integer(put->box.size())});
            replyResult(reply);
            return okStatus();
        }
        audit(EventId::MailboxPut, realm_, user_id_, outcome,
              {emptyId(), Field::bytes(put->target_device_id), Field::integer(put->box.size())});
        fail(0);
        return okStatus();
    }

    if (const auto* fetch = std::get_if<MailboxFetchCmd>(&command)) {
        if (!statusIn(status, {S::Ok, S::Unavailable})) return badCall("status does not belong to mailbox_fetch");
        if (status != S::Ok) {
            audit(EventId::MailboxFetch, realm_, user_id_, outcome, {Field::integer(0), Field::boolean(false)});
            fail(0);
            return okStatus();
        }
        if (result.mailbox_items.size() > fetch->max_items) return badCall("mailbox_fetch returned more items than max_items");
        MailboxFetchResult reply{result.mailbox_items, result.mailbox_more};
        // Polozky, ktere se nevejdou do jedne zpravy, zustanou u relay na pristi fetch. Nejdelsi
        // vejdouci se prefix hleda puleni (nejvys ~log2(64) + 1 kodovani, ne jedno na kazdou polozku).
        if (!encodeResult(active_->request.request_id, reply).ok()) {
            const std::vector<MailboxItem> all = std::move(reply.items);
            size_t fits = 0;                 // prefix teto delky se vejde (0 = prazdna odpoved)
            size_t too_long = all.size();    // prefix teto delky se nevejde
            while (too_long - fits > 1) {
                const size_t middle = fits + (too_long - fits) / 2;
                reply.items.assign(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(middle));
                if (encodeResult(active_->request.request_id, reply).ok()) {
                    fits = middle;
                } else {
                    too_long = middle;
                }
            }
            reply.items.assign(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(fits));
            reply.more = true;
        }
        if (!encodeResult(active_->request.request_id, reply).ok()) return badCall("mailbox_fetch result is outside the schema");
        audit(EventId::MailboxFetch, realm_, user_id_, "ok", {Field::integer(reply.items.size()), Field::boolean(reply.more)});
        replyResult(reply);
        return okStatus();
    }

    if (const auto* ack = std::get_if<MailboxAckCmd>(&command)) {
        if (!statusIn(status, {S::Ok, S::Unavailable})) return badCall("status does not belong to mailbox_ack");
        audit(EventId::MailboxAck, realm_, user_id_, outcome, {Field::integer(ack->item_ids.size())});
        if (status == S::Ok) {
            replyResult(EmptyResult{});
            return okStatus();
        }
        fail(0);
        return okStatus();
    }
    handled = false;
    return okStatus();
}

// ---- Verze 4: pridani zarizeni vazane na ucet --------------------------------------------------------

void ControlServer::startVersion4(const Request& request, uint64_t now_ms) {
    const bool registered = !user_id_.empty();
    if (const auto* account = std::get_if<DeviceAddAccount>(&request.body)) {
        if (!registered) return replyError(ProtocolError::NotAllowed);
        const KnownPairing* pairing = decisionPairing(account->pairing_id, "account", now_ms);
        if (pairing == nullptr) return;
        // Ucet posila jen zarizeni, ktere zadost otevrelo a dostalo reveal (overilo zavazek), a jen jednou.
        if (!pairing->commitment || !pairing->claimed || !pairing->revealed || pairing->account_sent) {
            auditDeviceAdd("account", "not_allowed", &account->pairing_id, {}, user_id_);
            return replyError(ProtocolError::NotAllowed);
        }
        return issue(DeviceAddAccountCmd{realm_, user_id_, account->pairing_id, account->sealed}, true);
    }
    if (const auto* signed_key = std::get_if<DeviceAddSigned>(&request.body)) {
        if (registered) return replyError(ProtocolError::NotAllowed);
        if (!pairing_.active || pairing_.id != signed_key->pairing_id) {
            auditDeviceAdd("signed", "expired", &signed_key->pairing_id, {});
            return replyError(ProtocolError::Expired);
        }
        if (pairing_.state != PendingState::WaitingApproval || !pairing_.revealed || !pairing_.account_delivered ||
            pairing_.signed_sent || pairing_.user_id.empty()) {
            auditDeviceAdd("signed", "not_allowed", &signed_key->pairing_id, pairing_.email);
            return replyError(ProtocolError::NotAllowed);
        }
        // Jeden pokus: neplatny podpis zadost na tomto spojeni ukonci (dalsi device_add_signed = not_allowed).
        pairing_.signed_sent = true;
        // Podpis musi platit pro ucet, ke kteremu relay zadost priradil (realm spojeni + user_id z confirm).
        const Status bound = secure::verifyKeyAgreementSignatureForAccount(
            deviceSigningKey(), pairing_.key_agreement_key, realm_, pairing_.user_id, signed_key->key_agreement_signature);
        if (!bound.ok()) {
            auditDeviceAdd("signed", "invalid", &signed_key->pairing_id, pairing_.email, pairing_.user_id);
            return replyError(ProtocolError::Invalid);
        }
        return issue(DeviceAddSignedCmd{realm_, pairing_.user_id, signed_key->pairing_id, signed_key->key_agreement_signature},
                     true);
    }
    replyError(ProtocolError::UnknownType);
}

Status ControlServer::completeVersion4(const CommandResult& result, bool& handled) {
    using S = CommandStatus;
    handled = true;
    const S           status = result.status;
    const CommandBody command = active_->command;
    const char*       outcome = commandStatusName(status);
    const auto        fail = [&]() {
        replyError(errorOf(status), status == S::Unavailable ? retryOf(result, 0) : 0);
    };

    if (const auto* account = std::get_if<DeviceAddAccountCmd>(&command)) {
        if (!statusIn(status, {S::Ok, S::Expired, S::NotAllowed, S::PeerOffline, S::Unavailable})) {
            return badCall("status does not belong to device_add_account");
        }
        auditDeviceAdd("account", outcome, &account->pairing_id, result.email, user_id_);
        const auto found = known_pairings_.find(account->pairing_id);
        if (status == S::Ok) {
            if (found != known_pairings_.end()) found->second.account_sent = true;
            replyResult(EmptyResult{});
            return okStatus();
        }
        if (status == S::Expired && found != known_pairings_.end()) known_pairings_.erase(found);
        fail();
        return okStatus();
    }

    if (const auto* signed_key = std::get_if<DeviceAddSignedCmd>(&command)) {
        if (!statusIn(status, {S::Ok, S::Expired, S::NotAllowed, S::PeerOffline, S::Unavailable})) {
            return badCall("status does not belong to device_add_signed");
        }
        auditDeviceAdd("signed", outcome, &signed_key->pairing_id, pairing_.email, signed_key->user_id);
        if (status == S::Ok) {
            replyResult(EmptyResult{});
            return okStatus();
        }
        // Jeden pokus i pri PeerOffline/Unavailable: klient pridani po chybe ukonci (signed_failed),
        // server proto podpis znovu neprijme (dalsi device_add_signed = not_allowed).
        if (status == S::Expired) pairing_ = OperationState();
        fail();
        return okStatus();
    }
    handled = false;
    return okStatus();
}

// ---- Oznameni od relay -----------------------------------------------------------------------------

// Patri oznameni stavu zarizeni na tomto spojeni (registrovane / neregistrovane)?
bool ControlServer::notificationFits(const Notification& notification) const noexcept {
    const bool registered = !user_id_.empty();
    const bool for_unregistered = std::holds_alternative<RegisterEmailConfirmed>(notification) ||
                                  std::holds_alternative<RegisterExpired>(notification) ||
                                  std::holds_alternative<DeviceAddResult>(notification) ||
                                  std::holds_alternative<DeviceAddChallenged>(notification) ||
                                  std::holds_alternative<DeviceAddAccountDelivered>(notification);
    // Verze 4: oznameni verze 4 a zadost bez podpisu dohodoveho klice jen spojeni, ktere verzi 4 vyjednalo.
    const bool version4 = isVersion4Type(notificationType(notification)) ||
                          (std::holds_alternative<DeviceAddPending>(notification) &&
                           !std::get<DeviceAddPending>(notification).key_agreement_signature.has_value());
    if (version4 && protocol_version_ < kControlProtocolVersionAccountBinding) return false;
    // Verze 2: oznameni verze 2 a zadost se zavazkem dostane jen spojeni, ktere verzi 2 vyjednalo.
    const bool version2 = isVersion2Type(notificationType(notification)) ||
                          (std::holds_alternative<DeviceAddPending>(notification) &&
                           std::get<DeviceAddPending>(notification).commit.has_value());
    if (version2 && protocol_version_ < kControlProtocolVersionPairingMailbox) return false;
    // Verze 3: contact_account_reset jen spojeni, ktere verzi 3 vyjednalo.
    if (isVersion3Type(notificationType(notification)) && protocol_version_ < kControlProtocolVersionInviteNotices) return false;
    return registered != for_unregistered;
}

Result<bool> ControlServer::offerNotification(const Notification& notification) {
    if (std::holds_alternative<Bye>(notification)) return badCall("bye is sent by close()");
    if (closed_ || !hello_done_ || !notificationFits(notification)) {
        // Vadne oznameni je chyba volajiciho i tehdy, kdyz by se stejne neposlalo.
        const Result<std::vector<uint8_t>> encoded = encodeNotification(notification);
        if (!encoded.ok()) return encoded.error();
        return false;
    }
    const Status status = notify(notification);
    if (!status.ok()) return status;
    return true;
}

Status ControlServer::notify(const Notification& notification) {
    if (closed_) return badCall("connection is closed");
    if (!hello_done_) return badCall("device has not sent hello yet");
    if (std::holds_alternative<Bye>(notification)) return badCall("bye is sent by close()");
    if (!notificationFits(notification)) return badCall("device in this state must not get this notification");
    Result<std::vector<uint8_t>> encoded = encodeNotification(notification);
    if (!encoded.ok()) return encoded.error();
    // Verze 4: invite_request nese ucet prijemce podle relay (povinny); nizsi verze pole nezna.
    if (const auto* invite_request = std::get_if<InviteRequest>(&notification); invite_request != nullptr) {
        if (protocol_version_ >= kControlProtocolVersionAccountBinding) {
            // Tvar overil uz encodeNotification; kontrola tady je explicitni kvuli symetrii s invite_fetch.
            if (!invite_request->peer_user_id || !validUserId(*invite_request->peer_user_id)) {
                return badCall("invite_request needs peer_user_id on version 4");
            }
        } else if (invite_request->peer_user_id) {
            InviteRequest stripped = *invite_request;
            stripped.peer_user_id.reset();
            encoded = encodeNotification(Notification{std::move(stripped)});
            if (!encoded.ok()) return encoded.error();
        }
    }
    // Spojeni verze 2 box vysledku pozvanky nezna: posle se invite_result bez nej (jako ve verzi 2).
    if (const auto* invite_result = std::get_if<InviteResult>(&notification);
        invite_result != nullptr && invite_result->box && protocol_version_ < kControlProtocolVersionInviteNotices) {
        InviteResult stripped = *invite_result;
        stripped.box.reset();
        encoded = encodeNotification(Notification{std::move(stripped)});
        if (!encoded.ok()) return encoded.error();
    }

    if (const auto* confirmed = std::get_if<RegisterEmailConfirmed>(&notification)) {
        if (registration_.active && registration_.id == confirmed->registration_id) registration_.state = PendingState::WaitingCode;
    } else if (const auto* expired = std::get_if<RegisterExpired>(&notification)) {
        if (registration_.active && registration_.id == expired->registration_id) registration_ = OperationState();
    } else if (const auto* result = std::get_if<DeviceAddResult>(&notification)) {
        if (pairing_.active && pairing_.id == result->pairing_id) {
            if (result->outcome == DeviceAddOutcome::Expired) {
                pairing_ = OperationState();
            } else {
                pairing_.state = result->outcome == DeviceAddOutcome::Approved ? PendingState::Approved : PendingState::Rejected;
            }
        }
    } else if (const auto* pending = std::get_if<DeviceAddPending>(&notification)) {
        const Result<DeviceId> new_device_id = secure::deviceIdOf(pending->signing_key);
        if (!new_device_id.ok()) return badCall("signing_key of device_add_pending is not a valid key");
        KnownPairing known{new_device_id.value(), pending->device_class, pending->expires_at, false};
        known.commitment = pending->commit.has_value();
        // Opakovane doruceni teze zadosti zaznam neprepise (nevynuluje claimed/revealed/resolved).
        known_pairings_.try_emplace(pending->pairing_id, known);
    } else if (const auto* challenged = std::get_if<DeviceAddChallenged>(&notification)) {
        // Novemu zarizeni jen jednou a jen k jeho zadosti (druhy nonce_a by dovolil kod prepocitat).
        if (!pairing_.active || pairing_.id != challenged->pairing_id || pairing_.challenged) {
            return badCall("device_add_challenged does not match the pairing of this connection or was already sent");
        }
        pairing_.challenged = true;
    } else if (const auto* revealed = std::get_if<DeviceAddRevealed>(&notification)) {
        const auto found = known_pairings_.find(revealed->pairing_id);
        if (found == known_pairings_.end() || !found->second.claimed || found->second.revealed) {
            return badCall("device_add_revealed does not match a pairing claimed on this connection");
        }
        found->second.revealed = true;
    } else if (const auto* delivered = std::get_if<DeviceAddAccountDelivered>(&notification)) {
        // Novemu zarizeni jen jednou, k jeho zadosti a az po reveal.
        if (!pairing_.active || pairing_.id != delivered->pairing_id || !pairing_.revealed || pairing_.account_delivered) {
            return badCall("device_add_account_delivered does not match the pairing of this connection");
        }
        pairing_.account_delivered = true;
    } else if (const auto* signature = std::get_if<DeviceAddSignature>(&notification)) {
        const auto found = known_pairings_.find(signature->pairing_id);
        if (found == known_pairings_.end() || !found->second.account_sent || found->second.signature_delivered) {
            return badCall("device_add_signature does not match a pairing whose account this connection sent");
        }
        found->second.signature_delivered = true;
    } else if (const auto* claimed = std::get_if<DeviceAddClaimed>(&notification)) {
        const auto found = known_pairings_.find(claimed->pairing_id);
        if (found != known_pairings_.end() && !found->second.claimed) found->second.claimed_elsewhere = true;
    } else if (const auto* resolved = std::get_if<DeviceAddResolved>(&notification)) {
        const auto found = known_pairings_.find(resolved->pairing_id);
        if (found != known_pairings_.end()) found->second.resolved = true;
    } else if (const auto* update = std::get_if<DeviceListUpdate>(&notification)) {
        HeldList held;
        if (!parseHeld(update->device_list, held)) return badCall("device_list of device_list_update is not a valid list");
        held_ = std::move(held);
    }
    sendPlain(encoded);
    return okStatus();
}

}  // namespace ithaca::ap::control
