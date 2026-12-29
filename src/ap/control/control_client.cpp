// @component ap_control
// @purpose   Implementace ControlClient: hello a pending, parovani odpovedi, registrace, pridani zarizeni z obou stran, spojeni, keepalive.
// @depends   ap_secure, ap_codec
// @thread    any
#include <ithaca/ap/control/control_client.h>

#include "helpers.h"

#include <ithaca/ap/codec/cbor.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/seal.h>
#include <ithaca/ap/secure/secret_wrap.h>
#include <ithaca/ap/secure/signatures.h>

#include <algorithm>
#include <cstdint>
#include <span>
#include <utility>

namespace ithaca::ap::control {

namespace {


using events::EventId;
using events::Field;
using detail::byeCloseReason;
using detail::emptyId;
using detail::findDevice;

Error wrongState(const char* what) { return makeError(ErrorCode::InvalidArgument, std::string("control client: ") + what); }

std::vector<uint8_t> idBytes(const Id16& id) { return std::vector<uint8_t>(id.begin(), id.end()); }
std::vector<uint8_t> handleBytes(const InviteHandle& handle) { return std::vector<uint8_t>(handle.begin(), handle.end()); }
InviteHandle handleFromBytes(const std::vector<uint8_t>& bytes) {
    InviteHandle out{};
    if (bytes.size() == out.size()) std::copy(bytes.begin(), bytes.end(), out.begin());
    return out;
}

Field userKeyField(const crypto::P256PublicKey& user_public_key) {
    const Result<secure::Fingerprint> fingerprint = secure::userKeyFingerprint(user_public_key);
    return fingerprint.ok() ? Field::bytes(fingerprint.value()) : emptyId();
}

// Verze 4: associated_data zapeceteneho uctu = "ap-add-account/1" || pairing_id (vaze box na parovani).
std::vector<uint8_t> addAccountAssociatedData(const Id16& pairing_id) {
    constexpr std::string_view kTag = "ap-add-account/1";
    std::vector<uint8_t> data(kTag.begin(), kTag.end());
    data.insert(data.end(), pairing_id.begin(), pairing_id.end());
    return data;
}

// Obsah zapeceteneho uctu (docs/ap/pairing.md, kap. "Verze 4"): CBOR mapa presne s klici realm,
// user_id, nonce_a (32 B) a user_sig (64 B).
struct AddAccountPayload {
    std::string           realm;
    std::string           user_id;
    secure::PairingNonce  nonce_a{};
    crypto::P256Signature user_sig{};
};

std::vector<uint8_t> encodeAddAccountPayload(const AddAccountPayload& payload) {
    codec::CborValue map = codec::CborValue::map();
    map.set("realm", codec::CborValue::text(payload.realm));
    map.set("user_id", codec::CborValue::text(payload.user_id));
    map.set("nonce_a", codec::CborValue::bytes(payload.nonce_a));
    map.set("user_sig", codec::CborValue::bytes(payload.user_sig));
    return codec::encodeCbor(map);
}

// Prisne rozebere obsah; tvar realm a user_id overi az verifyAddAccount. Vadny tvar = nullopt.
std::optional<AddAccountPayload> decodeAddAccountPayload(ByteView bytes) {
    const Result<codec::CborValue> decoded = codec::decodeCbor(bytes);
    if (!decoded.ok() || !decoded.value().hasExactKeys({"realm", "user_id", "nonce_a", "user_sig"})) return std::nullopt;
    const codec::CborValue& map = decoded.value();
    const codec::CborValue* realm = map.find("realm");
    const codec::CborValue* user_id = map.find("user_id");
    const codec::CborValue* nonce_a = map.find("nonce_a");
    const codec::CborValue* user_sig = map.find("user_sig");
    if (!realm->isText() || !user_id->isText() || !nonce_a->isBytesOfSize(secure::kPairingNonceSize) ||
        !user_sig->isBytesOfSize(crypto::kP256SignatureSize)) {
        return std::nullopt;
    }
    AddAccountPayload payload;
    payload.realm = std::string(realm->asText());
    payload.user_id = std::string(user_id->asText());
    std::copy(nonce_a->asBytes().begin(), nonce_a->asBytes().end(), payload.nonce_a.begin());
    std::copy(user_sig->asBytes().begin(), user_sig->asBytes().end(), payload.user_sig.begin());
    return payload;
}

}  // namespace

const char* clientEventName(const ClientEvent& event) noexcept {
    constexpr const char* kNames[] = {
        "hello_completed", "operation_failed", "registration_created", "registration_email_confirmed",
        "registration_expired", "registration_cancelled", "registration_completed", "device_add_created",
        "device_add_code_ready", "device_add_completed", "device_add_ended", "device_add_requested",
        "device_add_decided", "device_add_resolved_elsewhere", "device_list_changed", "devices_status_received",
        "connect_accepted", "incoming_session_received", "connection_closed",
        "invite_created", "invite_cancel_completed", "invite_fetched", "invite_accepted", "invite_completed",
        "invite_rejected", "invite_status_received", "invite_request_received", "invite_result_received",
        "invite_cancelled_received", "contact_removed", "group_edges_synced",
        "pairing_sas_ready", "pairing_commit_mismatch", "device_add_claimed_elsewhere", "push_registered",
        "push_unregistered", "mailbox_stored", "mailbox_fetched", "mailbox_acked", "mailbox_available_received",
        "contact_account_reset_received", "pairing_signature_invalid",
    };
    static_assert(std::size(kNames) == std::variant_size_v<ClientEvent>);
    return kNames[event.index()];
}

ControlClient::~ControlClient() = default;

Result<std::unique_ptr<ControlClient>> ControlClient::create(const Config& config, uint64_t now_ms) {
    if (config.device_keys == nullptr) return wrongState("device_keys are required");
    if (!validRealm(config.realm) || !validDeviceInfo(config.device_info)) {
        return wrongState("realm or device_info is outside the schema");
    }
    if (!secure::validProtocolVersions(config.protocol_versions)) return wrongState("protocol_versions are not valid");

    std::unique_ptr<ControlClient> client(new ControlClient());
    client->config_ = config;
    client->created_ms_ = now_ms;
    client->last_received_ms_ = now_ms;
    client->last_ping_ms_ = now_ms;

    if (config.account.has_value()) {
        const ClientAccount& account = *config.account;
        identity::Account known;
        known.user_public_key = account.user_public_key;
        known.user_id = account.user_id;
        known.realm = config.realm;
        client->keeper_ = std::make_unique<identity::DeviceListKeeper>(known, config.logger);
        const Result<identity::ListVerdict> verdict = client->keeper_->accept(account.signed_device_list, identity::ListSource::Local);
        if (!verdict.ok()) return verdict.error();
        if (verdict.value() != identity::ListVerdict::Accepted) return wrongState("held device list of the account is not valid");
        client->had_account_ = true;
        client->user_id_ = account.user_id;
        client->user_public_key_ = account.user_public_key;
        client->wrapped_user_key_ = account.wrapped_user_key;
    }

    secure::RelayChannelClient::Config channel;
    channel.service_key = config.service_key;
    channel.device_keys = config.device_keys;
    channel.random = config.random;
    channel.logger = config.logger;
    channel.handshake_timeout_ms = config.timing.handshake_timeout_ms;
    Result<std::unique_ptr<secure::RelayChannelClient>> created = secure::RelayChannelClient::create(channel, now_ms);
    if (!created.ok()) return created.error();
    client->channel_ = created.take();
    client->collectOutput();
    return client;
}

const DeviceId& ControlClient::deviceId() const noexcept { return channel_->deviceId(); }

secure::HandshakeFailure ControlClient::handshakeFailure() const noexcept {
    return channel_ != nullptr ? channel_->failure() : secure::HandshakeFailure::None;
}

// ---- Pomocne ---------------------------------------------------------------------------------------

void ControlClient::emit(ClientEvent event) { events_.push_back(std::move(event)); }

void ControlClient::log(EventId id, std::initializer_list<Field> fields) {
    if (config_.logger != nullptr) (void)events::writeEvent(*config_.logger, id, fields);
}

void ControlClient::collectOutput() {
    std::vector<uint8_t> bytes = channel_->takeOutput();
    output_.insert(output_.end(), bytes.begin(), bytes.end());
}

std::vector<uint8_t> ControlClient::takeOutput() { return std::exchange(output_, {}); }
std::vector<ClientEvent> ControlClient::takeEvents() { return std::exchange(events_, {}); }
std::vector<WireMessage> ControlClient::takeWireMessages() { return std::exchange(wire_, {}); }

Status ControlClient::sendPlain(const Result<std::vector<uint8_t>>& plaintext) {
    if (!plaintext.ok()) return plaintext.error();
    if (channel_->state() != secure::ChannelState::Open) return wrongState("relay envelope is not open");
    if (config_.record_messages) wire_.push_back({true, plaintext.value()});
    const Status sent = channel_->sendMessage(plaintext.value());
    collectOutput();
    return sent;
}

Result<uint32_t> ControlClient::sendRequest(RequestBody body, std::vector<uint8_t> id, uint64_t now_ms) {
    (void)now_ms;
    Request request;
    request.request_id = next_request_id_;
    request.body = std::move(body);
    const Result<std::vector<uint8_t>> encoded = encodeRequest(request);
    if (!encoded.ok()) return encoded.error();
    ++next_request_id_;
    OutstandingRequest outstanding{requestType(request.body), std::move(id), {}};
    outstanding.request_id = request.request_id;
    requests_[request.request_id] = std::move(outstanding);
    const Status sent = sendPlain(encoded);
    if (!sent.ok()) {
        requests_.erase(request.request_id);   // nic neodeslano - odpoved neprijde
        return sent;
    }
    return request.request_id;
}

void ControlClient::sendErrorReply(uint32_t request_id, ProtocolError code) {
    (void)sendPlain(encodeError(request_id, ErrorInfo{code, 0}));
}

void ControlClient::rejectMessage(const char* reason) {
    log(EventId::ControlMessageRejected, {Field::text(reason)});
    finish(CloseReason::ProtocolViolation, ByeReason::Invalid);
}

void ControlClient::finish(CloseReason reason, std::optional<ByeReason> bye) {
    if (state_ == State::Closed) return;
    if (bye.has_value()) (void)sendPlain(encodeNotification(Bye{*bye}));
    channel_->transportClosed();
    state_ = State::Closed;
    close_reason_ = reason;
    requests_.clear();
    failPendingList(ProtocolError::Unavailable);   // verdikt uz neprijde; pred ConnectionClosed
    endDeviceAddOnClose();
    emit(ConnectionClosed{reason});
}

Status ControlClient::requireVersion2(bool registered) const {
    const Status ready = requireReady(registered);
    if (!ready.ok()) return ready;
    if (protocol_version_ < kControlProtocolVersionPairingMailbox) {
        return makeError(ErrorCode::Unsupported, "control client: version_incompatible (protocol version 2 was not negotiated)");
    }
    return okStatus();
}

Status ControlClient::fillRandom(std::span<uint8_t> output) {
    secure::RandomSource& random = config_.random != nullptr ? *config_.random : secure::systemRandomSource();
    return random.fill(output);
}

Status ControlClient::requireReady(bool registered) const {
    if (state_ != State::Ready) return wrongState("hello has not completed");
    if (registered && (!registered_ || keeper_ == nullptr)) return wrongState("device is not registered");
    if (!registered && registered_) return wrongState("device is already registered");
    return okStatus();
}

Hello ControlClient::makeHello() const {
    Hello hello;
    hello.realm = config_.realm;
    hello.protocol_versions = config_.protocol_versions;
    hello.device_info = config_.device_info;
    if (pending_list_.has_value()) {
        hello.device_list = pending_list_->signed_list;   // nova verze ceka na verdikt relay
    } else if (keeper_ != nullptr && keeper_->hasList()) {
        hello.device_list = keeper_->signedList();
    }
    return hello;
}

Status ControlClient::doSendHello(uint64_t now_ms) {
    const Result<uint32_t> sent = sendRequest(makeHello(), {}, now_ms);
    if (!sent.ok()) return sent.error();
    hello_outstanding_ = true;
    if (state_ == State::Handshake) state_ = State::Hello;
    return okStatus();
}

Status ControlClient::sendHello(uint64_t now_ms) {
    if (state_ != State::Hello && state_ != State::Ready) return wrongState("connection is not open");
    if (hello_outstanding_) return wrongState("hello is already on its way");
    return doSendHello(now_ms);
}

Status ControlClient::setOwnDeviceName(std::string_view name, uint64_t now_ms) {
    // Drzeny ucet (i kdyz ho relay uz nezna - registration_lost: novy ucet az po resetu a novem spojeni).
    if (registered_ || keeper_ != nullptr) return wrongState("device has an account: use renameDevice");
    if (registration_step_ != RegistrationStep::None || device_add_step_ != DeviceAddStep::None) {
        return wrongState("registration or device add is in progress");
    }
    DeviceInfo info = config_.device_info;
    info.device_name = std::string(name);
    if (!validDeviceInfo(info)) return wrongState("device name is outside the schema");
    // Zavreny automat: jmeno jen pro konfiguraci dalsiho spojeni (ControlConnection ho prevezme).
    if (state_ == State::Closed) {
        config_.device_info.device_name = std::move(info.device_name);
        return okStatus();
    }
    // Stejne jmeno = nic; jen kdyz ho relay jeste nepotvrdila (hello skoncilo chybou), posle se znovu.
    if (info.device_name == config_.device_info.device_name && !own_name_unconfirmed_) return okStatus();
    if (hello_outstanding_) return wrongState("hello is already on its way");
    config_.device_info.device_name = std::move(info.device_name);
    if (state_ != State::Ready) return okStatus();   // v handshaku ho ponese prvni `hello`
    // Jmeno plati i kdyz `hello` neprojde (profil vrstvy nad nim ho uz drzi); do potvrzeni relay se ale
    // registrace / pridani odmitne - jinak by se `register` s relay neshodl.
    own_name_unconfirmed_ = true;
    return doSendHello(now_ms);
}

// ---- Zmena seznamu zarizeni --------------------------------------------------------------------------

// Novou verzi seznamu posle relay v `hello`; drzenou se stane az po verdiktu relay (resolvePendingList).
// Pravidla prijeti se na ni pouziji uz ted (bez prevzeti), aby relay nesel seznam, ktery by zarizeni
// samo odmitlo.
Status ControlClient::publishList(const Result<identity::SignedListResult>& list, uint64_t now_ms) {
    if (!list.ok()) return list.error();
    if (keeper_ == nullptr) return makeError(ErrorCode::Internal, "device holds no device list");
    const std::vector<uint8_t>&                signed_list = list.value().signed_device_list;
    const Result<identity::ListDecision> decision = identity::acceptDeviceList(signed_list, keeper_->account(), keeper_->listBytes());
    if (!decision.ok() || decision.value().verdict != identity::ListVerdict::Accepted) {
        return makeError(ErrorCode::Internal, "the newly signed device list was not accepted");
    }
    PendingList pending;
    pending.signed_list = signed_list;
    pending.version = decision.value().list.version;
    // 0 = bez casove meze; soucet se saturuje (hodnota z konfigurace muze byt az UINT64_MAX).
    const uint64_t timeout = config_.timing.list_confirm_timeout_ms;
    pending.deadline_ms = (timeout == 0 || timeout > UINT64_MAX - now_ms) ? UINT64_MAX : now_ms + timeout;
    pending_list_ = std::move(pending);
    const Status sent = doSendHello(now_ms);
    if (!sent.ok()) pending_list_.reset();
    return sent;
}

// Verdikt relay: prvni device_list_update po vysledku `hello`, ktere neslo cekajici verzi (relay ho
// posila hned za vysledkem). Shoda = relay verzi prevzal, prevezme ji i handleListUpdate (pravidla
// prijeti beze zmeny). Jiny seznam = relay ji odmitl (stale_list, not_allowed, rozdvojeni).
void ControlClient::resolvePendingList(const std::vector<uint8_t>& relay_signed_list) {
    if (!pending_list_.has_value() || !pending_list_->answered) return;
    // Shoda = relay verzi prevzal. Prevzit ji ale musi i keeper (pravidla prijeti proti drzenemu seznamu,
    // ktery se mezitim mohl zmenit napr. seznamem od protejsku); jinak by cekani skoncilo bez udalosti.
    // Drzi-li keeper uz prave tuto verzi (prisla driv od protejsku), je to take potvrzeni.
    if (relay_signed_list == pending_list_->signed_list && keeper_ != nullptr) {
        if (keeper_->signedList() == relay_signed_list) {
            pending_list_.reset();
            return;
        }
        const Result<identity::ListDecision> decision =
            identity::acceptDeviceList(relay_signed_list, keeper_->account(), keeper_->listBytes());
        if (decision.ok() && decision.value().verdict == identity::ListVerdict::Accepted) {
            pending_list_.reset();   // potvrzeno: DeviceListChanged posle handleListUpdate
            return;
        }
    }
    failPendingList(ProtocolError::StaleList);
}

// Zahodi cekajici verzi a vrati jmeno zarizeni pred renameDevice. Vraci, zda nejaka cekala.
bool ControlClient::dropPendingList() {
    if (!pending_list_.has_value()) return false;
    if (pending_list_->previous_name.has_value()) config_.device_info.device_name = *pending_list_->previous_name;
    pending_list_.reset();
    return true;
}

// Cekajici verze neprosla: log jen kodem (bez seznamu a jmen) a OperationFailed{hello, code}.
void ControlClient::failPendingList(ProtocolError code) {
    if (!dropPendingList()) return;
    log(EventId::HelloFailed, {Field::text(config_.realm), Field::text(protocolErrorName(code))});
    emit(OperationFailed{MessageType::Hello, ErrorInfo{code, 0}, {}});
}

Status ControlClient::revokeDevice(const DeviceId& device_id, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    if (hello_outstanding_) return wrongState("hello is already on its way");
    if (pending_list_.has_value()) return wrongState("a device list change is waiting for the relay");
    if (device_id == deviceId()) return wrongState("a device cannot revoke itself");
    const Result<crypto::SecretBytes> user_key = userPrivateKey();
    if (!user_key.ok()) return user_key.error();
    return publishList(identity::removeDeviceFromList(keeper_->listBytes(), device_id, now_ms / 1000, user_key.value().view(),
                                                      config_.logger),
                       now_ms);
}

Status ControlClient::renameDevice(const DeviceId& device_id, std::string_view name, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    if (hello_outstanding_) return wrongState("hello is already on its way");
    if (pending_list_.has_value()) return wrongState("a device list change is waiting for the relay");
    const Result<crypto::SecretBytes> user_key = userPrivateKey();
    if (!user_key.ok()) return user_key.error();
    const Result<identity::SignedListResult> list =
        identity::renameDeviceInList(keeper_->listBytes(), device_id, name, now_ms / 1000, user_key.value().view(), config_.logger);
    if (!list.ok()) return list.error();
    if (device_id != deviceId()) return publishList(list, now_ms);
    std::string previous = config_.device_info.device_name;
    config_.device_info.device_name = std::string(name);   // nese ho uz toto `hello`
    const Status published = publishList(list, now_ms);
    if (!published.ok()) {
        config_.device_info.device_name = std::move(previous);
    } else if (pending_list_.has_value()) {
        pending_list_->previous_name = std::move(previous);
    }
    return published;
}

// ---- Transport -------------------------------------------------------------------------------------

Status ControlClient::receive(ByteView bytes, uint64_t now_ms) {
    if (state_ == State::Closed) return wrongState("connection is closed");
    const bool was_handshake = channel_->state() == secure::ChannelState::Handshake;
    const Status status = channel_->receive(bytes, now_ms);
    collectOutput();
    if (was_handshake && channel_->state() == secure::ChannelState::Open) {
        last_received_ms_ = now_ms;
        last_ping_ms_ = now_ms;
        const Status hello = doSendHello(now_ms);
        if (!hello.ok()) {
            finish(CloseReason::Local, std::nullopt);
            return hello;
        }
    }
    for (const std::vector<uint8_t>& message : channel_->takeMessages()) {
        if (state_ == State::Closed) break;
        last_received_ms_ = now_ms;
        if (config_.record_messages) wire_.push_back({false, message});
        handleMessage(message, now_ms);
    }
    if (!status.ok() && state_ != State::Closed) {
        CloseReason reason = CloseReason::ProtocolViolation;
        if (was_handshake) {
            reason = CloseReason::HandshakeFailed;
        } else if (channel_->failure() == secure::HandshakeFailure::DecryptFailed) {
            reason = CloseReason::DecryptFailed;
        }
        finish(reason, std::nullopt);
    }
    return status;
}

void ControlClient::tick(uint64_t now_ms) {
    if (state_ == State::Closed) return;
    if (state_ == State::Handshake) {
        if (!channel_->checkTimeout(now_ms).ok()) finish(CloseReason::HandshakeFailed, std::nullopt);
        return;
    }
    if (now_ms - last_received_ms_ >= config_.timing.keepalive_timeout_ms && now_ms >= last_received_ms_) {
        finish(CloseReason::KeepaliveTimeout, std::nullopt);
        return;
    }
    if (pending_list_.has_value() && now_ms >= pending_list_->deadline_ms) failPendingList(ProtocolError::Unavailable);
    if (now_ms >= last_ping_ms_ && now_ms - last_ping_ms_ >= config_.timing.ping_interval_ms) {
        last_ping_ms_ = now_ms;
        // Dalsi ping jen kdyz predchozi ma odpoved: relay, ktery na pingy neodpovida, jinak nafukuje
        // requests_. Mrtve spojeni ukonci keepalive_timeout_ms.
        const bool ping_outstanding = std::any_of(requests_.begin(), requests_.end(),
                                                  [](const auto& entry) { return entry.second.type == MessageType::Ping; });
        // Neodeslany ping (obal uz neni otevreny) nema co hlasit: spojeni ukonci keepalive_timeout_ms.
        if (!ping_outstanding) (void)sendRequest(Ping{}, {}, now_ms);
    }
}

uint64_t ControlClient::nextWakeMs() const noexcept {
    if (state_ == State::Closed) return 0;
    if (state_ == State::Handshake) return created_ms_ + config_.timing.handshake_timeout_ms + 1;
    const uint64_t wake =
        std::min(last_ping_ms_ + config_.timing.ping_interval_ms, last_received_ms_ + config_.timing.keepalive_timeout_ms);
    return pending_list_.has_value() ? std::min(wake, pending_list_->deadline_ms) : wake;
}

void ControlClient::transportClosed(CloseReason reason) {
    if (state_ == State::Closed) return;
    const bool handshake = state_ == State::Handshake;
    channel_->transportClosed();   // v handshaku zapise relay_handshake_failed (closed)
    state_ = State::Closed;
    close_reason_ = handshake ? CloseReason::HandshakeFailed : reason;
    requests_.clear();
    failPendingList(ProtocolError::Unavailable);   // verdikt uz neprijde; pred ConnectionClosed
    endDeviceAddOnClose();
    emit(ConnectionClosed{close_reason_});
}

void ControlClient::close() { finish(CloseReason::Local, ByeReason::Shutdown); }

void ControlClient::transportClosed(CloseReason reason, uint64_t now_ms) {
    (void)now_ms;
    transportClosed(reason);
}

void ControlClient::close(uint64_t now_ms) {
    (void)now_ms;
    close();
}

// ---- Prijem zprav ----------------------------------------------------------------------------------

void ControlClient::handleMessage(ByteView plaintext, uint64_t now_ms) {
    const DecodedMessage message = decodeMessage(plaintext);
    if (message.failure != DecodeFailure::None) {
        if (message.kind == MessageKind::Request && message.request_id.has_value() &&
            message.failure != DecodeFailure::TooLarge) {
            sendErrorReply(*message.request_id, message.failure == DecodeFailure::UnknownType ? ProtocolError::UnknownType
                                                                                              : ProtocolError::Invalid);
            return;
        }
        rejectMessage(message.failure == DecodeFailure::TooLarge
                          ? "too_large"
                          : (message.failure == DecodeFailure::UnknownType ? "unknown_type" : "invalid"));
        return;
    }
    switch (*message.kind) {
        case MessageKind::Request:
            // Relay posila jako pozadavek jen `ping`.
            if (std::holds_alternative<Ping>(message.request.body)) {
                (void)sendPlain(encodeResult(message.request.request_id, EmptyResult{}));
            } else {
                sendErrorReply(message.request.request_id, ProtocolError::NotAllowed);
            }
            break;
        case MessageKind::Response:
            handleResponse(message.response, now_ms);
            break;
        case MessageKind::Notification:
            handleNotification(message.notification, now_ms);
            break;
    }
}

void ControlClient::handleResponse(const Response& response, uint64_t now_ms) {
    const auto found = requests_.find(response.reply_to);
    if (found == requests_.end()) return rejectMessage("unexpected_reply");
    const OutstandingRequest request = std::move(found->second);
    requests_.erase(found);
    if (request.type == MessageType::Hello) hello_outstanding_ = false;
    if (response.is_error) return handleError(request, response.error, now_ms);
    const Result<ResultBody> result = decodeResult(request.type, response.result);
    if (!result.ok()) return rejectMessage("invalid");
    handleResult(request, result.value(), now_ms);
}

void ControlClient::handleResult(const OutstandingRequest& request, const ResultBody& result, uint64_t now_ms) {
    switch (request.type) {
        case MessageType::Hello:
            handleHelloResult(std::get<HelloResult>(result), now_ms);
            break;
        case MessageType::Register: {
            const RegisterResult& created = std::get<RegisterResult>(result);
            registration_id_ = created.registration_id;
            registration_step_ = RegistrationStep::WaitingEmail;
            log(EventId::RegistrationCreated, {Field::bytes(created.registration_id), Field::integer(created.expires_at)});
            emit(RegistrationCreated{created.registration_id, created.registration_code, created.expires_at});
            break;
        }
        case MessageType::RegisterConfirm: {
            registration_user_id_ = std::get<RegisterConfirmResult>(result).user_id;
            log(EventId::RegistrationCodeAccepted, {Field::bytes(registration_id_), Field::text(registration_user_id_)});
            const Status sent = sendAccountInit(now_ms);
            if (!sent.ok()) {
                registration_step_ = RegistrationStep::None;
                emit(OperationFailed{MessageType::AccountInit, ErrorInfo{ProtocolError::Invalid, 0}, idBytes(registration_id_)});
            }
            break;
        }
        case MessageType::AccountInit:
            completeRegistration();
            break;
        case MessageType::RegisterCancel:
            log(EventId::RegistrationCancelled, {Field::bytes(registration_id_)});
            registration_step_ = RegistrationStep::None;
            emit(RegistrationCancelled{registration_id_});
            break;
        case MessageType::DeviceAddRequest: {
            const DeviceAddRequestResult& created = std::get<DeviceAddRequestResult>(result);
            if (!addRequestReplyCurrent(request, created.pairing_id)) break;
            pairing_id_ = created.pairing_id;
            device_add_step_ = DeviceAddStep::WaitingCode;
            log(EventId::DeviceAddCreated, {Field::bytes(created.pairing_id), Field::integer(created.expires_at)});
            emit(DeviceAddCreated{created.pairing_id, created.expires_at});
            break;
        }
        case MessageType::DeviceAddConfirm:
            if (!confirmReplyCurrent(request)) break;   // po discard / jinem parovani se odpoved zahodi
            pairingCodeKnown(std::get<DeviceAddConfirmResult>(result).user_public_key);
            break;
        case MessageType::DeviceAddApprove:
        case MessageType::DeviceAddReject: {
            Id16 pairing_id{};
            if (request.id.size() == pairing_id.size()) std::copy(request.id.begin(), request.id.end(), pairing_id.begin());
            const auto found = approvals_.find(pairing_id);
            if (found == approvals_.end()) break;
            const bool approved = request.type == MessageType::DeviceAddApprove;
            if (approved && adoptList(found->second.signed_list, identity::ListSource::Local)) {
                emit(DeviceListChanged{keeper_->signedList(), keeper_->list().version});
            }
            approvals_.erase(found);
            finishApproval(pairing_id);
            emit(DeviceAddDecided{pairing_id, approved});
            break;
        }
        case MessageType::Connect: {
            const ConnectResult& accepted = std::get<ConnectResult>(result);
            ConnectAccepted event;
            if (request.id.size() == event.target_device_id.size()) {
                std::copy(request.id.begin(), request.id.end(), event.target_device_id.begin());
            }
            event.session_id = accepted.session_id;
            event.session_token = accepted.session_token;
            event.leg_node = accepted.leg_node;
            event.application = request.application;
            log(EventId::ConnectAccepted,
                {Field::bytes(accepted.session_id), Field::bytes(event.target_device_id), Field::text(accepted.leg_node)});
            emit(std::move(event));
            break;
        }
        case MessageType::InviteCreate: {
            const InviteCreateResult& created = std::get<InviteCreateResult>(result);
            emit(InviteCreated{created.handle, created.expires_in});
            break;
        }
        case MessageType::InviteCancel:
            emit(InviteCancelCompleted{handleFromBytes(request.id)});
            break;
        case MessageType::InviteFetch: {
            const InviteFetchResult& fetched = std::get<InviteFetchResult>(result);
            // Verze 4: ucet tvurce podle relay je povinny (aplikace ho porovna s uctem v boxu); pod verzi 4
            // se pole ignoruje.
            if (version4() && !fetched.peer_user_id) return rejectMessage("invalid");
            emit(InviteFetched{handleFromBytes(request.id), fetched.box, fetched.expires_in,
                               version4() ? *fetched.peer_user_id : std::string()});
            break;
        }
        case MessageType::InviteAccept: {
            const InviteAcceptResult& accepted = std::get<InviteAcceptResult>(result);
            emit(InviteAccepted{handleFromBytes(request.id), accepted.expires_in});
            break;
        }
        case MessageType::InviteDone:
            emit(InviteCompleted{handleFromBytes(request.id)});
            break;
        case MessageType::InviteReject:
            emit(InviteRejected{handleFromBytes(request.id)});
            break;
        case MessageType::InviteStatus: {
            const InviteStatusResult& status = std::get<InviteStatusResult>(result);
            // Box je pole verze 3: na spojeni nizsi verze ho relay posilat nesmi - ignoruje se.
            emit(InviteStatusReceived{handleFromBytes(request.id), status.outcome, status.expires_in,
                                      version3() ? status.box : std::nullopt});
            break;
        }
        case MessageType::ContactRemove:
            emit(ContactRemoved{std::string(request.id.begin(), request.id.end())});
            break;
        case MessageType::GroupEdgesSync:
            emit(GroupEdgesSynced{std::string(request.id.begin(), request.id.end()), request.remove});
            break;
        case MessageType::DeviceAddChallenge:
        case MessageType::DeviceAddReveal:
        case MessageType::DeviceAddAccount:
        case MessageType::DeviceAddSigned:
            break;   // vysledek prinese oznameni (device_add_revealed, _signature, _result) nebo nic
        case MessageType::PushRegister:
            log(EventId::PushRegistered, {Field::text(pushPlatformName(request.platform)), Field::integer(request.request_id)});
            emit(PushRegistered{request.platform});
            break;
        case MessageType::PushUnregister:
            log(EventId::PushUnregistered, {Field::integer(request.request_id)});
            emit(PushUnregistered{});
            break;
        case MessageType::MailboxPut: {
            const MailboxPutResult& stored = std::get<MailboxPutResult>(result);
            MailboxStored event;
            event.item_id = stored.item_id;
            event.expires_at = stored.expires_at;
            if (request.id.size() == event.target_device_id.size()) {
                std::copy(request.id.begin(), request.id.end(), event.target_device_id.begin());
            }
            log(EventId::MailboxPutAccepted,
                {Field::bytes(stored.item_id), Field::bytes(event.target_device_id), Field::integer(request.size),
                 Field::integer(request.request_id)});
            emit(std::move(event));
            break;
        }
        case MessageType::MailboxFetch: {
            const MailboxFetchResult& fetched = std::get<MailboxFetchResult>(result);
            log(EventId::MailboxFetched,
                {Field::integer(fetched.items.size()), Field::boolean(fetched.more), Field::integer(request.request_id)});
            emit(MailboxFetched{fetched.items, fetched.more});
            break;
        }
        case MessageType::MailboxAck: {
            MailboxAcked event;
            for (size_t offset = 0; offset + 16 <= request.id.size(); offset += 16) {
                MailboxItemId id{};
                std::copy(request.id.begin() + static_cast<std::ptrdiff_t>(offset),
                          request.id.begin() + static_cast<std::ptrdiff_t>(offset + 16), id.begin());
                event.item_ids.push_back(id);
            }
            log(EventId::MailboxAcked, {Field::integer(event.item_ids.size()), Field::integer(request.request_id)});
            emit(std::move(event));
            break;
        }
        default:
            break;   // ping
    }
}

void ControlClient::handleError(const OutstandingRequest& request, const ErrorInfo& error, uint64_t now_ms) {
    const Field code = Field::text(protocolErrorName(error.code));
    const Field retry = Field::integer(error.retry_after);
    const bool  retryable = error.code == ProtocolError::BadCode || error.code == ProtocolError::Throttled ||
                            error.code == ProtocolError::Unavailable || error.code == ProtocolError::PeerOffline;
    std::vector<uint8_t> id = request.id;
    switch (request.type) {
        case MessageType::Hello:
            log(EventId::HelloFailed, {Field::text(config_.realm), code});
            (void)dropPendingList();   // OperationFailed{hello} nize nese chybu relay
            break;
        case MessageType::Register:
            log(EventId::RegistrationFailed, {emptyId(), Field::text("register"), code, retry});
            registration_step_ = RegistrationStep::None;
            break;
        case MessageType::RegisterConfirm:
            log(EventId::RegistrationFailed, {Field::bytes(registration_id_), Field::text("confirm"), code, retry});
            registration_step_ = retryable ? RegistrationStep::WaitingCode : RegistrationStep::None;
            break;
        case MessageType::AccountInit:
            log(EventId::RegistrationFailed, {Field::bytes(registration_id_), Field::text("account_init"), code, retry});
            registration_step_ = RegistrationStep::None;
            new_user_private_key_ = crypto::SecretBytes();
            break;
        case MessageType::RegisterCancel:
            registration_step_ = RegistrationStep::None;
            break;
        case MessageType::DeviceAddRequest:
            if (!addRequestReplyCurrent(request, Id16{})) return;   // chyba zahozene zadosti se nehlasi
            log(EventId::DeviceAddFailed, {emptyId(), Field::text("request"), code, retry});
            device_add_step_ = DeviceAddStep::None;
            break;
        case MessageType::DeviceAddConfirm:
            // Chyba stare odpovedi se nehlasi (OperationFailed by aplikace vztahla k aktualnimu parovani)
            // a krok nemeni: discard ani nove parovani nesmi otevrit znovu zadani kodu.
            if (!confirmReplyCurrent(request)) return;
            log(EventId::DeviceAddFailed, {Field::bytes(pairing_id_), Field::text("confirm"), code, retry});
            device_add_step_ = retryable ? DeviceAddStep::WaitingCode : DeviceAddStep::None;
            break;
        case MessageType::DeviceAddApprove:
        case MessageType::DeviceAddReject: {
            Id16 pairing_id{};
            if (id.size() == pairing_id.size()) std::copy(id.begin(), id.end(), pairing_id.begin());
            log(EventId::DeviceAddApproveFailed, {Field::bytes(pairing_id), code});
            const auto found = approvals_.find(pairing_id);
            if (found == approvals_.end()) break;
            Approval& approval = found->second;
            if (approval.approve && error.code == ProtocolError::StaleList) {
                // Relay mezitim prijal jinou verzi: podepsat znovu nad seznamem z device_list_update.
                if (keeper_ != nullptr && keeper_->list().version != approval.based_on_version) {
                    if (signAndSendApproval(approval, now_ms).ok()) return;
                } else {
                    approval.resign_on_update = true;
                    return;
                }
            }
            if (error.code == ProtocolError::Unavailable || error.code == ProtocolError::Throttled) {
                approval.decision_sent = false;   // jde zkusit znovu
            } else {
                approvals_.erase(found);
                finishApproval(pairing_id);
            }
            break;
        }
        case MessageType::Connect:
            log(EventId::ConnectFailed, {Field::bytes(id), code, retry});
            break;
        case MessageType::InviteCreate:
        case MessageType::InviteCancel:
        case MessageType::InviteFetch:
        case MessageType::InviteAccept:
        case MessageType::InviteDone:
        case MessageType::InviteReject:
        case MessageType::InviteStatus:
        case MessageType::ContactRemove:
        case MessageType::GroupEdgesSync:
            break;
        case MessageType::DeviceAddChallenge: {
            Id16 pairing_id{};
            if (id.size() == pairing_id.size()) std::copy(id.begin(), id.end(), pairing_id.begin());
            log(EventId::DeviceAddFailed, {Field::bytes(pairing_id), Field::text("challenge"), code, retry});
            const auto found = approvals_.find(pairing_id);
            if (found != approvals_.end()) {
                // already_resolved = zadost otevrelo jine zarizeni; jinak jde zkusit znovu, ale se stejnym
                // nonce_a (claimDeviceAdd ho nelosuje znovu: pokus o shodu kodu je jeden).
                if (error.code == ProtocolError::AlreadyResolved) {
                    found->second.claimed_elsewhere = true;
                } else if (!found->second.sas_ready) {
                    found->second.claimed = false;
                }
            }
            break;
        }
        case MessageType::DeviceAddReveal:
            log(EventId::DeviceAddFailed, {Field::bytes(pairing_id_), Field::text("reveal"), code, retry});
            break;
        case MessageType::DeviceAddAccount: {
            Id16 pairing_id{};
            if (id.size() == pairing_id.size()) std::copy(id.begin(), id.end(), pairing_id.begin());
            log(EventId::DeviceAddFailed, {Field::bytes(pairing_id), Field::text("account"), code, retry});
            const auto found = approvals_.find(pairing_id);
            if (found != approvals_.end() && !found->second.signature_verified) {
                // Ucet relay neprevzal: approveDeviceAdd ho jde poslat znovu (stejna nonce, nove zapeceteni).
                found->second.account_sent = false;
                found->second.approve_requested = false;
            }
            break;
        }
        case MessageType::DeviceAddSigned:
            // Podpis relay neprevzal: pridani konci (podpis jde poslat jen jednou).
            log(EventId::DeviceAddFailed, {Field::bytes(pairing_id_), Field::text("signed"), code, retry});
            if (device_add_step_ != DeviceAddStep::None) discardResult("signed_failed");
            break;
        case MessageType::PushRegister:
        case MessageType::PushUnregister:
        case MessageType::MailboxPut:
        case MessageType::MailboxFetch:
        case MessageType::MailboxAck:
            log(EventId::MailboxFailed,
                {Field::text(messageTypeName(request.type)), code, retry, Field::integer(request.request_id)});
            break;
        default:
            return;   // ping
    }
    emit(OperationFailed{request.type, error, std::move(id), request.type == MessageType::GroupEdgesSync && request.remove});
}

void ControlClient::handleHelloResult(const HelloResult& result, uint64_t now_ms) {
    // Relay smi vybrat jen verzi z nabidky klienta (jinak by vnutil starsi parovani bez zavazku).
    if (std::find(config_.protocol_versions.begin(), config_.protocol_versions.end(), result.protocol_version) ==
        config_.protocol_versions.end()) {
        const ErrorInfo error{ProtocolError::VersionIncompatible, 0};
        log(EventId::HelloFailed, {Field::text(config_.realm), Field::text(protocolErrorName(error.code))});
        (void)dropPendingList();   // jedno OperationFailed{hello} i pro cekajici zmenu seznamu
        emit(OperationFailed{MessageType::Hello, error, {}});
        finish(CloseReason::ProtocolViolation, ByeReason::Invalid);
        return;
    }
    registered_ = result.device_state == DeviceState::Registered;
    protocol_version_ = result.protocol_version;
    own_name_unconfirmed_ = false;   // relay jmeno z tohoto `hello` prevzala
    if (registered_) user_id_ = result.user_id;
    const bool approved_pending = result.pending.has_value() && result.pending->kind == PendingKind::DeviceAdd &&
                                  result.pending->state == PendingState::Approved;
    const bool lost = had_account_ && !registered_ && !approved_pending;

    log(EventId::HelloCompleted,
        {Field::text(config_.realm), Field::text(deviceStateName(result.device_state)), Field::text(result.user_id),
         Field::integer(result.protocol_version),
         Field::text(result.pending.has_value() ? pendingKindName(result.pending->kind) : ""),
         Field::text(result.pending.has_value() ? pendingStateName(result.pending->state) : "")});
    if (lost) log(EventId::RegistrationLost, {Field::text(config_.realm), Field::text(user_id_)});

    state_ = State::Ready;
    HelloCompleted event;
    event.device_state = result.device_state;
    event.user_id = result.user_id;
    event.protocol_version = result.protocol_version;
    event.pending = result.pending;
    event.registration_lost = lost;
    emit(std::move(event));
    if (pending_list_.has_value()) {
        // Registrovane zarizeni dostane hned za vysledkem device_list_update s verdiktem; jine ho nedostane.
        if (registered_) {
            pending_list_->answered = true;
        } else {
            failPendingList(ProtocolError::NotAllowed);
        }
    }

    if (registered_ || !result.pending.has_value()) return;
    const Pending& pending = *result.pending;
    if (pending.kind == PendingKind::Registration) {
        registration_id_ = pending.id;
        if (pending.state == PendingState::WaitingEmail) {
            registration_step_ = RegistrationStep::WaitingEmail;
        } else if (pending.state == PendingState::WaitingCode) {
            registration_step_ = RegistrationStep::WaitingCode;
        } else {
            registration_user_id_ = pending.user_id;
            if (!sendAccountInit(now_ms).ok()) registration_step_ = RegistrationStep::None;
        }
        return;
    }
    // Podpis pro ucet (ap-ka/2) plati jen pro parovani, ve kterem vznikl: jina zadost od relay ho nedostane.
    if (pending.id != pairing_id_) {
        pairing_signed_ = false;
        pairing_account_user_id_.clear();
    }
    pairing_id_ = pending.id;
    pairing_code_confirmed_ = false;
    pairing_result_.reset();
    // Verze 2: nonce_b a zavazek zna jen spojeni, ktere zadost zalozilo. Po vypadku spojeni je
    // zadost bez nich neoveritelna - zahodi se a uzivatel zacne znovu (docs/ap/pairing.md).
    if (protocol_version_ >= kControlProtocolVersionPairingMailbox && !pairing_commit_.has_value() &&
        pending.state != PendingState::Rejected) {
        device_add_step_ = DeviceAddStep::WaitingApproval;
        discardResult("commitment_lost");
        return;
    }
    switch (pending.state) {
        case PendingState::WaitingCode:
            device_add_step_ = DeviceAddStep::WaitingCode;
            break;
        case PendingState::WaitingApproval:
            pairingCodeKnown(*pending.user_public_key);
            break;
        case PendingState::Approved: {
            pairingCodeKnown(*pending.user_public_key);
            if (device_add_step_ != DeviceAddStep::WaitingApproval) break;
            DeviceAddResult approved;
            approved.pairing_id = pending.id;
            approved.outcome = DeviceAddOutcome::Approved;
            approved.device_list = pending.device_list;
            approved.wrapped_user_key = pending.wrapped_user_key;
            pairing_result_ = std::move(approved);
            break;
        }
        default:
            device_add_step_ = DeviceAddStep::WaitingApproval;
            log(EventId::DeviceAddResultReceived, {Field::bytes(pairing_id_), Field::text("rejected")});
            endDeviceAdd(DeviceAddEnd::Rejected, "");
            break;
    }
}

void ControlClient::handleNotification(const Notification& notification, uint64_t now_ms) {
    if (const auto* confirmed = std::get_if<RegisterEmailConfirmed>(&notification)) {
        if (registration_step_ != RegistrationStep::WaitingEmail || confirmed->registration_id != registration_id_) return;
        registration_step_ = RegistrationStep::WaitingCode;
        log(EventId::RegistrationEmailConfirmed, {Field::bytes(registration_id_), Field::integer(confirmed->expires_at)});
        emit(RegistrationEmailConfirmed{confirmed->registration_id, confirmed->expires_at});
    } else if (const auto* expired = std::get_if<RegisterExpired>(&notification)) {
        if (registration_step_ == RegistrationStep::None || expired->registration_id != registration_id_) return;
        registration_step_ = RegistrationStep::None;
        new_user_private_key_ = crypto::SecretBytes();
        log(EventId::RegistrationExpired, {Field::bytes(registration_id_)});
        emit(RegistrationExpired{expired->registration_id});
    } else if (const auto* pending = std::get_if<DeviceAddPending>(&notification)) {
        handleDeviceAddPending(*pending, now_ms);
    } else if (const auto* result = std::get_if<DeviceAddResult>(&notification)) {
        handleDeviceAddResult(*result, now_ms);
    } else if (const auto* resolved = std::get_if<DeviceAddResolved>(&notification)) {
        approvals_.erase(resolved->pairing_id);
        finishApproval(resolved->pairing_id);
        log(EventId::DeviceAddResolvedReceived,
            {Field::bytes(resolved->pairing_id), Field::text(deviceAddOutcomeName(resolved->outcome)),
             resolved->resolved_by_device_id.has_value() ? Field::bytes(*resolved->resolved_by_device_id) : emptyId()});
        emit(DeviceAddResolvedElsewhere{resolved->pairing_id, resolved->outcome, resolved->resolved_by_device_id});
    } else if (const auto* session = std::get_if<IncomingSession>(&notification)) {
        if (!registered_ || keeper_ == nullptr) return;
        const char* refusal = nullptr;
        if (session->from_device_id == deviceId()) {
            refusal = "self";
        } else {
            const bool own_device = findDevice(keeper_->list(), session->from_device_id) != nullptr;
            const bool allowed_contact =
                !own_device && findContactPeer(session->from_device_id) != nullptr && isContactApplication(session->application);
            if (!own_device && !allowed_contact) {
                refusal = "unknown_device";
            } else if (config_.device_info.role == DeviceRole::Client &&
                       std::find(config_.client_role_applications.begin(), config_.client_role_applications.end(),
                                 session->application) == config_.client_role_applications.end()) {
                refusal = "role_client";   // klient prijima jen aplikace, ktere mu dovolila aplikace (Config::client_role_applications)
            }
        }
        if (refusal != nullptr) {
            log(EventId::IncomingSessionRefused,
                {Field::bytes(session->session_id), Field::bytes(session->from_device_id), Field::text(refusal)});
            return;
        }
        log(EventId::IncomingSessionReceived, {Field::bytes(session->session_id), Field::bytes(session->from_device_id),
                                               Field::text(session->application), Field::text(session->leg_node)});
        emit(IncomingSessionReceived{session->session_id, session->from_device_id, session->application,
                                     session->session_token, session->leg_node});
    } else if (const auto* update = std::get_if<DeviceListUpdate>(&notification)) {
        resolvePendingList(update->device_list);
        handleListUpdate(update->device_list, now_ms);
    } else if (const auto* status = std::get_if<DevicesStatus>(&notification)) {
        const size_t online = static_cast<size_t>(
            std::count_if(status->devices.begin(), status->devices.end(), [](const DeviceStatus& d) { return d.online; }));
        log(EventId::DevicesStatusReceived, {Field::integer(status->devices.size()), Field::integer(online)});
        emit(DevicesStatusReceived{status->devices});
    } else if (const auto* bye = std::get_if<Bye>(&notification)) {
        finish(byeCloseReason(bye->reason), std::nullopt);
    } else if (const auto* invite_req = std::get_if<InviteRequest>(&notification)) {
        if (!registered_) return;
        // Verze 4: ucet prijemce podle relay je povinny; pod verzi 4 se pole ignoruje.
        if (version4() && !invite_req->peer_user_id) return rejectMessage("invalid");
        emit(InviteRequestReceived{invite_req->handle, invite_req->box, invite_req->expires_in,
                                   version4() ? *invite_req->peer_user_id : std::string()});
    } else if (const auto* invite_res = std::get_if<InviteResult>(&notification)) {
        if (!registered_) return;
        emit(InviteResultReceived{invite_res->handle, invite_res->outcome, version3() ? invite_res->box : std::nullopt});
    } else if (const auto* invite_cancel = std::get_if<InviteCancelled>(&notification)) {
        if (!registered_) return;
        emit(InviteCancelledReceived{invite_cancel->handle});
    } else if (const auto* challenged = std::get_if<DeviceAddChallenged>(&notification)) {
        handleChallenged(*challenged, now_ms);
    } else if (const auto* revealed = std::get_if<DeviceAddRevealed>(&notification)) {
        handleRevealed(*revealed, now_ms);
    } else if (const auto* delivered = std::get_if<DeviceAddAccountDelivered>(&notification)) {
        if (version4()) handleAccountDelivered(*delivered, now_ms);
    } else if (const auto* key_signature = std::get_if<DeviceAddSignature>(&notification)) {
        if (version4()) handleSignature(*key_signature, now_ms);
    } else if (const auto* claimed = std::get_if<DeviceAddClaimed>(&notification)) {
        const auto found = approvals_.find(claimed->pairing_id);
        if (!registered_ || found == approvals_.end()) return;
        // Zadost otevrelo toto zarizeni (challenge odeslan): tvrzeni relay o jinem zarizeni se ignoruje.
        if (found->second.claimed || claimed->claimed_by_device_id == deviceId()) {
            log(EventId::DeviceAddClaimedIgnored, {Field::bytes(claimed->pairing_id), Field::bytes(claimed->claimed_by_device_id)});
            return;
        }
        found->second.claimed_elsewhere = true;
        log(EventId::DeviceAddClaimedReceived, {Field::bytes(claimed->pairing_id), Field::bytes(claimed->claimed_by_device_id)});
        emit(DeviceAddClaimedElsewhere{claimed->pairing_id, claimed->claimed_by_device_id});
    } else if (const auto* available = std::get_if<MailboxAvailable>(&notification)) {
        if (!registered_) return;
        log(EventId::MailboxAvailableReceived, {Field::integer(available->pending_items)});
        emit(MailboxAvailableReceived{available->pending_items});
    } else if (const auto* reset = std::get_if<ContactAccountReset>(&notification)) {
        if (!registered_ || !version3()) return;   // oznameni verze 3 na spojeni nizsi verze se ignoruje
        log(EventId::ContactAccountResetReceived, {});   // user_id kontaktu se neloguje
        emit(ContactAccountResetReceived{reset->user_id});
    }
}

bool ControlClient::adoptList(const std::vector<uint8_t>& signed_device_list, identity::ListSource source) {
    if (keeper_ == nullptr) return false;
    const Result<identity::ListVerdict> verdict = keeper_->accept(signed_device_list, source);
    return verdict.ok() && verdict.value() == identity::ListVerdict::Accepted;
}

void ControlClient::handleListUpdate(const std::vector<uint8_t>& signed_device_list, uint64_t now_ms) {
    handleListUpdate(signed_device_list, identity::ListSource::Relay, now_ms);
}

void ControlClient::handleListUpdate(const std::vector<uint8_t>& signed_device_list, identity::ListSource source,
                                     uint64_t now_ms) {
    if (!registered_ || keeper_ == nullptr) return;
    if (!adoptList(signed_device_list, source)) return;
    emit(DeviceListChanged{keeper_->signedList(), keeper_->list().version});
    // Znovupodepsani schvaleni po StaleList. Selhani (napr. strop zarizeni, klic uzivatele nedostupny) se
    // nezahodi: schvaleni skonci jako po odmitnuti relay - log, OperationFailed a konec zadosti.
    for (auto it = approvals_.begin(); it != approvals_.end();) {
        Approval& approval = it->second;
        if (!approval.resign_on_update || signAndSendApproval(approval, now_ms).ok()) {
            ++it;
            continue;
        }
        const Id16 pairing_id = it->first;
        log(EventId::DeviceAddApproveFailed, {Field::bytes(pairing_id), Field::text(protocolErrorName(ProtocolError::StaleList))});
        it = approvals_.erase(it);
        finishApproval(pairing_id);
        emit(OperationFailed{MessageType::DeviceAddApprove, ErrorInfo{ProtocolError::StaleList, 0}, idBytes(pairing_id)});
    }
}

Status ControlClient::acceptPeerDeviceList(ByteView signed_device_list, uint64_t now_ms) {
    if (!registered_ || keeper_ == nullptr) return wrongState("device is not registered");
    handleListUpdate(std::vector<uint8_t>(signed_device_list.begin(), signed_device_list.end()), identity::ListSource::Peer,
                     now_ms);
    return okStatus();
}

// ---- Relace mezi zarizenimi ------------------------------------------------------------------------

Result<DeviceSession::Config> ControlClient::makeSessionConfig(SessionRole role, const Id16& session_id,
                                                               const SessionToken& session_token,
                                                               const DeviceId& peer_device_id,
                                                               const std::string& leg_node,
                                                               const std::string& application) const {
    if (!registered_ || keeper_ == nullptr || !keeper_->hasList()) return wrongState("device is not registered");
    DeviceSession::Config session;
    session.role = role;
    session.session_id = session_id;
    session.session_token = session_token;
    session.peer_device_id = peer_device_id;
    session.application = application;
    session.leg_node = leg_node;
    session.device_keys = config_.device_keys;
    session.account = keeper_->account();
    session.signed_device_list = keeper_->signedList();
    session.random = config_.random;
    session.logger = config_.logger;
    session.handshake_timeout_ms = config_.timing.handshake_timeout_ms;
    if (findDevice(keeper_->list(), peer_device_id) == nullptr) {
        const ContactPeer* contact = findContactPeer(peer_device_id);
        if (contact == nullptr || !isContactApplication(application)) {
            return wrongState("peer is not in the device list or contacts");
        }
        session.same_account = false;
        session.peer_signing_key = contact->signing_public_key;
        session.peer_account_fp = contact->user_fp;
    }
    return session;
}

Result<DeviceSession::Config> ControlClient::sessionConfig(const ConnectAccepted& accepted) const {
    return makeSessionConfig(SessionRole::Caller, accepted.session_id, accepted.session_token, accepted.target_device_id,
                             accepted.leg_node, accepted.application);
}

Result<DeviceSession::Config> ControlClient::sessionConfig(const IncomingSessionReceived& incoming) const {
    return makeSessionConfig(SessionRole::Target, incoming.session_id, incoming.session_token, incoming.from_device_id,
                             incoming.leg_node, incoming.application);
}

Result<std::unique_ptr<DeviceSession>> ControlClient::openSession(const ConnectAccepted& accepted, uint64_t now_ms) const {
    const Result<DeviceSession::Config> session = sessionConfig(accepted);
    if (!session.ok()) return session.error();
    return DeviceSession::create(session.value(), now_ms);
}

Result<std::unique_ptr<DeviceSession>> ControlClient::openSession(const IncomingSessionReceived& incoming,
                                                                   uint64_t now_ms) const {
    const Result<DeviceSession::Config> session = sessionConfig(incoming);
    if (!session.ok()) return session.error();
    return DeviceSession::create(session.value(), now_ms);
}

// ---- Registrace ------------------------------------------------------------------------------------

Status ControlClient::startRegistration(std::string_view email, uint64_t now_ms) {
    const Status ready = requireReady(false);
    if (!ready.ok()) return ready;
    if (own_name_unconfirmed_ && !hello_outstanding_) return wrongState("device name is not confirmed by the relay: call setOwnDeviceName again");
    if (registration_step_ != RegistrationStep::None && registration_step_ != RegistrationStep::WaitingEmail &&
        registration_step_ != RegistrationStep::WaitingCode) {
        return wrongState("registration request is in progress");
    }
    Register message;
    message.email = lowercaseEmail(email);
    message.device_name = config_.device_info.device_name;
    message.device_class = config_.device_info.device_class;
    message.realm = config_.realm;
    if (!validEmail(message.email)) return wrongState("email is outside the schema");
    registration_email_ = message.email;
    const Result<uint32_t> sent = sendRequest(std::move(message), {}, now_ms);
    if (!sent.ok()) return sent.error();
    registration_step_ = RegistrationStep::Requested;
    device_add_step_ = DeviceAddStep::None;   // zarizeni ma nejvys jednu rozpracovanou operaci
    log(EventId::RegistrationStarted, {Field::text(config_.realm), Field::text(events::emailHint(registration_email_))});
    return okStatus();
}

Status ControlClient::confirmRegistration(std::string_view totp_code, uint64_t now_ms) {
    const Status ready = requireReady(false);
    if (!ready.ok()) return ready;
    if (registration_step_ != RegistrationStep::WaitingCode) return wrongState("registration does not wait for the code");
    RegisterConfirm message;
    message.registration_id = registration_id_;
    message.totp_code = std::string(totp_code);
    const Result<uint32_t> sent = sendRequest(std::move(message), idBytes(registration_id_), now_ms);
    if (!sent.ok()) return sent.error();
    registration_step_ = RegistrationStep::CodeSent;
    log(EventId::RegistrationCodeSubmitted, {Field::bytes(registration_id_)});
    return okStatus();
}

Status ControlClient::cancelRegistration(uint64_t now_ms) {
    const Status ready = requireReady(false);
    if (!ready.ok()) return ready;
    if (registration_step_ != RegistrationStep::WaitingEmail && registration_step_ != RegistrationStep::WaitingCode) {
        return wrongState("there is no registration to cancel");
    }
    const Result<uint32_t> sent = sendRequest(RegisterCancel{registration_id_}, idBytes(registration_id_), now_ms);
    if (!sent.ok()) return sent.error();
    registration_step_ = RegistrationStep::CancelSent;
    return okStatus();
}

// Vytvori uzivatelsky klic a prvni seznam a posle `account_init`.
Status ControlClient::sendAccountInit(uint64_t now_ms) {
    secure::RandomSource& random = config_.random != nullptr ? *config_.random : secure::systemRandomSource();
    Result<crypto::P256KeyPair> pair = makeError(ErrorCode::Internal, "random source did not give a valid P-256 scalar");
    for (int attempt = 0; attempt < 8 && !pair.ok(); ++attempt) {
        crypto::SecretBytes scalar(crypto::kP256PrivateKeySize);
        const Status filled = random.fill(scalar.mutableView());
        if (!filled.ok()) return filled;
        pair = crypto::p256KeyPairFromPrivateKey(scalar.view());
        if (!pair.ok() && pair.error().code != ErrorCode::InvalidArgument) return pair.error();
    }
    if (!pair.ok()) return pair.error();
    log(EventId::UserKeyCreated, {userKeyField(pair.value().public_key)});

    // Prvni zarizeni zna ucet uz pri registraci: dohodovy klic podepise rovnou pro nej (ap-ka/2).
    const Result<crypto::P256Signature> signature =
        secure::signKeyAgreementKeyForAccount(*config_.device_keys, config_.realm, registration_user_id_);
    if (!signature.ok()) return signature.error();
    identity::NewDevice device;
    device.name = config_.device_info.device_name;
    device.device_class = config_.device_info.device_class;
    device.signing_key = config_.device_keys->signingPublicKey();
    device.key_agreement_key = config_.device_keys->keyAgreementPublicKey();
    device.key_agreement_signature = signature.value();
    const Result<identity::SignedListResult> list = identity::createFirstDeviceList(
        registration_user_id_, config_.realm, device, now_ms / 1000, pair.value().private_key.view(), config_.logger);
    if (!list.ok()) return list.error();

    AccountInit message;
    message.user_public_key = pair.value().public_key;
    message.device_list = list.value().signed_device_list;
    const Result<uint32_t> sent = sendRequest(std::move(message), idBytes(registration_id_), now_ms);
    if (!sent.ok()) return sent.error();
    new_user_public_key_ = pair.value().public_key;
    new_user_private_key_ = pair.value().private_key.clone();
    new_signed_list_ = list.value().signed_device_list;
    registration_step_ = RegistrationStep::InitSent;
    return okStatus();
}

void ControlClient::completeRegistration() {
    registration_step_ = RegistrationStep::None;
    identity::Account account;
    account.user_public_key = new_user_public_key_;
    account.user_id = registration_user_id_;
    account.realm = config_.realm;
    auto keeper = std::make_unique<identity::DeviceListKeeper>(account, config_.logger);
    const Result<identity::ListVerdict> verdict = keeper->accept(new_signed_list_, identity::ListSource::Local);
    const Result<crypto::P256Signature> signature =
        secure::signKeyAgreementKeyForAccount(*config_.device_keys, config_.realm, registration_user_id_);
    Result<std::vector<uint8_t>> wrapped = makeError(ErrorCode::Internal, "user key was not wrapped");
    if (signature.ok()) {
        wrapped = secure::wrapUserKey(new_user_private_key_.view(), config_.realm, registration_user_id_,
                                      config_.device_keys->signingPublicKey(), config_.device_keys->keyAgreementPublicKey(),
                                      signature.value(), config_.random);
    }
    new_user_private_key_ = crypto::SecretBytes();
    if (!verdict.ok() || verdict.value() != identity::ListVerdict::Accepted || !wrapped.ok()) {
        emit(OperationFailed{MessageType::AccountInit, ErrorInfo{ProtocolError::Invalid, 0}, idBytes(registration_id_)});
        return;
    }
    keeper_ = std::move(keeper);
    registered_ = true;
    had_account_ = true;
    user_id_ = registration_user_id_;
    user_public_key_ = new_user_public_key_;
    wrapped_user_key_ = wrapped.value();
    log(EventId::RegistrationCompleted, {Field::bytes(registration_id_), Field::text(user_id_), userKeyField(user_public_key_),
                                         Field::integer(keeper_->list().version)});
    emit(RegistrationCompleted{registration_id_, user_id_, user_public_key_, keeper_->signedList(), wrapped_user_key_});
}

// ---- Pridani zarizeni: nove zarizeni -----------------------------------------------------------------

Status ControlClient::startDeviceAdd(std::string_view email, uint64_t now_ms) {
    const Status ready = requireReady(false);
    if (!ready.ok()) return ready;
    if (own_name_unconfirmed_ && !hello_outstanding_) return wrongState("device name is not confirmed by the relay: call setOwnDeviceName again");
    if (device_add_step_ == DeviceAddStep::Requested || device_add_step_ == DeviceAddStep::CodeSent) {
        return wrongState("device add request is in progress");
    }
    // Pridani zarizeni je jen ve verzi 4 (dohodovy klic se podepise az pro ucet po SAS).
    if (protocol_version_ < kControlProtocolVersionAccountBinding) {
        return makeError(ErrorCode::Unsupported, "control client: device add needs control protocol version 4");
    }
    DeviceAddRequest message;
    message.email = lowercaseEmail(email);
    if (!validEmail(message.email)) return wrongState("email is outside the schema");
    message.device_name = config_.device_info.device_name;
    message.device_class = config_.device_info.device_class;
    message.key_agreement_key = config_.device_keys->keyAgreementPublicKey();
    std::optional<secure::PairingCommit> commit;
    secure::PairingNonce                 nonce_b{};
    const Status filled = fillRandom(nonce_b);
    if (!filled.ok()) return filled;
    const Result<secure::PairingCommit> made =
        secure::pairingCommit(config_.device_keys->signingPublicKey(), message.key_agreement_key, nonce_b);
    if (!made.ok()) return made.error();
    commit = made.value();
    message.commit = commit;
    const std::string hint = events::emailHint(message.email);
    const Result<uint32_t> sent = sendRequest(std::move(message), {}, now_ms);
    if (!sent.ok()) return sent.error();
    device_add_request_id_ = sent.value();
    pairing_id_ = Id16{};   // id da az odpoved relay; do te doby konec (discard, link_closed) nese nuly
    device_add_step_ = DeviceAddStep::Requested;
    registration_step_ = RegistrationStep::None;
    pairing_code_confirmed_ = false;
    pairing_result_.reset();
    pairing_commit_ = commit;
    pairing_nonce_b_ = nonce_b;
    crypto::secureZero(nonce_b.data(), nonce_b.size());
    pairing_nonce_a_.reset();
    pairing_revealed_ = false;
    pairing_sas_known_ = false;
    pairing_account_user_id_.clear();
    pairing_signed_ = false;
    log(EventId::DeviceAddStarted, {Field::text(config_.realm), Field::text(hint)});
    return okStatus();
}

Status ControlClient::confirmDeviceAdd(std::string_view totp_code, uint64_t now_ms) {
    const Status ready = requireReady(false);
    if (!ready.ok()) return ready;
    if (device_add_step_ != DeviceAddStep::WaitingCode) return wrongState("device add does not wait for the code");
    DeviceAddConfirm message;
    message.pairing_id = pairing_id_;
    message.totp_code = std::string(totp_code);
    const Result<uint32_t> sent = sendRequest(std::move(message), idBytes(pairing_id_), now_ms);
    if (!sent.ok()) return sent.error();
    device_add_step_ = DeviceAddStep::CodeSent;
    log(EventId::DeviceAddCodeSubmitted, {Field::bytes(pairing_id_)});
    return okStatus();
}

// Odpoved na device_add_request patri probihajicimu pridani jen tehdy, kdyz je na posledni odeslanou
// zadost a klient na ni ceka (krok Requested). Starsi zadost (discardDeviceAdd + nova zadost pred
// odpovedi relay) se zaloguje (stale_request) a zahodi: jinak by kod z telefonu sel k ni.
bool ControlClient::addRequestReplyCurrent(const OutstandingRequest& request, const Id16& pairing_id) {
    if (request.request_id == device_add_request_id_ && device_add_step_ == DeviceAddStep::Requested) return true;
    log(EventId::DeviceAddReplyIgnored, {Field::bytes(pairing_id), Field::text("stale_request")});
    return false;
}

// Konec spojeni (nove zarizeni): nonce_b zavazku zna jen tento automat (jen v pameti), rozpracovane
// pridani uz nejde dokoncit - ani zadost, na kterou relay jeste neodpovedel. Konec se ohlasi hned,
// pred ConnectionClosed (link_closed); relay zadost po konci spojeni sam ukonci (docs/ap/pairing.md).
void ControlClient::endDeviceAddOnClose() {
    // Verze 1 zavazek nema: zadost po vypadku pokracuje z `hello.pending` (WaitingCode, CodeSent...).
    if (device_add_step_ == DeviceAddStep::None || protocol_version_ < kControlProtocolVersionPairingMailbox) return;
    discardResult("link_closed");
}

// Odpoved na device_add_confirm patri probihajicimu parovani jen tehdy, kdyz nese jeho pairing_id
// (id pozadavku) a klient na ni ceka (krok CodeSent). Jinak se zaloguje a zahodi.
bool ControlClient::confirmReplyCurrent(const OutstandingRequest& request) {
    const char* reason = nullptr;
    if (request.id != idBytes(pairing_id_)) {
        reason = "other_pairing";
    } else if (device_add_step_ != DeviceAddStep::CodeSent) {
        reason = "wrong_step";
    }
    if (reason == nullptr) return true;
    log(EventId::DeviceAddReplyIgnored, {Field::bytes(request.id), Field::text(reason)});
    return false;
}

void ControlClient::pairingCodeKnown(const crypto::P256PublicKey& user_public_key) {
    const Result<crypto::P256PublicKey> parsed = crypto::p256ParsePublicKey(user_public_key);
    const Result<secure::Fingerprint> code = secure::pairingCode(config_.device_keys->signingPublicKey(), user_public_key);
    if (!parsed.ok() || !code.ok()) return rejectMessage("invalid");
    pairing_user_public_key_ = user_public_key;
    device_add_step_ = DeviceAddStep::WaitingApproval;
    log(EventId::DeviceAddCodeAccepted, {Field::bytes(pairing_id_), userKeyField(user_public_key)});
    std::string qr;
    if (pairing_commit_.has_value()) {
        const Result<std::string> text = secure::pairingQrText(pairing_id_, config_.device_keys->signingPublicKey(),
                                                               config_.device_keys->keyAgreementPublicKey(),
                                                               user_public_key, *pairing_commit_);
        if (!text.ok()) return rejectMessage("invalid");
        qr = text.value();
    }
    emit(DeviceAddCodeReady{pairing_id_, user_public_key, code.value(), std::move(qr)});
    // Nonce_a mohlo prijit driv nez vysledek `device_add_confirm`. Chybu revealIfChallenged sam
    // zaloguje a vyda (DeviceAddEnded); obsluha zpravy ji nema komu vratit.
    (void)revealIfChallenged(0);
}

// Verze 2, nove zarizeni: nonce_b se odhali prave jednou, az po nonce_a a az kdyz je znamy
// uzivatelsky klic. Druhy challenge se ignoruje (jinak by relay mohl kod dopocitat).
// Neodeslane odhaleni nejde zopakovat (druhy challenge se ignoruje): pridani se zahodi
// (DeviceAddEnded / reveal_failed) a chyba se vrati.
Status ControlClient::revealIfChallenged(uint64_t now_ms) {
    if (!pairing_commit_.has_value() || !pairing_nonce_a_.has_value() || pairing_revealed_ ||
        device_add_step_ != DeviceAddStep::WaitingApproval) {
        return okStatus();
    }
    const Result<uint32_t> sent = sendRequest(DeviceAddReveal{pairing_id_, pairing_nonce_b_}, idBytes(pairing_id_), now_ms);
    if (!sent.ok()) {
        discardResult("reveal_failed");
        return sent.error();
    }
    pairing_revealed_ = true;
    log(EventId::PairingChallengeReceived, {Field::bytes(pairing_id_)});
    const Result<std::string> sas =
        secure::pairingSas(pairing_id_, config_.device_keys->signingPublicKey(), config_.device_keys->keyAgreementPublicKey(),
                           pairing_user_public_key_, *pairing_nonce_a_, pairing_nonce_b_);
    if (!sas.ok()) {
        discardResult("sas_failed");   // kod by nikdy neprisel - pridani se ukonci hned
        return sas.error();
    }
    pairing_sas_known_ = true;
    log(EventId::PairingSasReady, {Field::bytes(pairing_id_)});
    emit(PairingSasReady{pairing_id_, sas.value(), false});
    return okStatus();
}

void ControlClient::handleChallenged(const DeviceAddChallenged& challenged, uint64_t now_ms) {
    if (registered_ || !pairing_commit_.has_value() || challenged.pairing_id != pairing_id_ ||
        device_add_step_ == DeviceAddStep::None || pairing_nonce_a_.has_value()) {
        return;
    }
    pairing_nonce_a_ = challenged.nonce_a;
    (void)revealIfChallenged(now_ms);   // chybu zaloguje a vyda sam
}

void ControlClient::handleRevealed(const DeviceAddRevealed& revealed, uint64_t now_ms) {
    const auto found = approvals_.find(revealed.pairing_id);
    if (!registered_ || found == approvals_.end()) return;
    Approval& approval = found->second;
    if (!approval.request.commit.has_value() || !approval.claimed || approval.sas_ready || approval.decision_sent ||
        approval.refused) {
        return;
    }
    const DeviceAddPending& request = approval.request;
    const Status matches =
        secure::verifyPairingCommit(*request.commit, request.signing_key, request.key_agreement_key, revealed.nonce_b);
    if (!matches.ok()) {
        log(EventId::PairingCommitMismatch, {Field::bytes(request.pairing_id), Field::bytes(approval.new_device_id)});
        const Result<uint32_t> sent = sendRequest(DeviceAddReject{request.pairing_id}, idBytes(request.pairing_id), now_ms);
        if (sent.ok()) {
            approval.decision_sent = true;
            approval.approve = false;
        }
        emit(PairingCommitMismatch{request.pairing_id, approval.new_device_id});
        return;
    }
    const Result<std::string> sas = secure::pairingSas(request.pairing_id, request.signing_key, request.key_agreement_key,
                                                       user_public_key_, approval.nonce_a, revealed.nonce_b);
    if (!sas.ok()) {
        // Kod nejde spocitat - zadost se zamitne (DeviceAddDecided), at uzivatel nezustane cekat.
        approval.refused = true;
        if (!approval.decision_sent) {
            approval.decision_sent = sendRequest(DeviceAddReject{request.pairing_id}, idBytes(request.pairing_id), now_ms).ok();
            approval.approve = false;
        }
        log(EventId::DeviceAddRejected,
            {Field::bytes(request.pairing_id), Field::bytes(approval.new_device_id), Field::text("sas_failed")});
        return;
    }
    approval.sas_ready = true;
    approval.nonce_b = revealed.nonce_b;
    log(EventId::PairingSasReady, {Field::bytes(request.pairing_id)});
    emit(PairingSasReady{request.pairing_id, sas.value(), true});
}

Status ControlClient::confirmPairingCode(uint64_t now_ms) {
    if (state_ != State::Ready || device_add_step_ != DeviceAddStep::WaitingApproval) {
        return wrongState("there is no pairing code to confirm");
    }
    if (pairing_commit_.has_value() && !pairing_sas_known_) {
        return wrongState("short pairing code is not known yet (no device_add_challenged)");
    }
    if (!pairing_code_confirmed_) {
        pairing_code_confirmed_ = true;
        log(EventId::DeviceAddConfirmed, {Field::bytes(pairing_id_), userKeyField(pairing_user_public_key_)});
    }
    tryCompleteDeviceAdd(now_ms);
    return okStatus();
}

Status ControlClient::discardDeviceAdd() {
    if (device_add_step_ == DeviceAddStep::None) return wrongState("there is no device add in progress");
    discardResult("not_confirmed");
    return okStatus();
}

Status ControlClient::discardDeviceAdd(uint64_t now_ms) {
    (void)now_ms;
    return discardDeviceAdd();
}

// Konec pridani (nove zarizeni): neodhalene nonce_b se vynuluje.
void ControlClient::clearPairingSecrets() {
    pairing_commit_.reset();
    crypto::secureZero(pairing_nonce_b_.data(), pairing_nonce_b_.size());
    pairing_nonce_a_.reset();
    pairing_revealed_ = false;
    pairing_sas_known_ = false;
    pairing_account_user_id_.clear();
    pairing_signed_ = false;
}

void ControlClient::endDeviceAdd(DeviceAddEnd end, const char* reason) {
    device_add_step_ = DeviceAddStep::None;
    pairing_code_confirmed_ = false;
    pairing_result_.reset();
    clearPairingSecrets();
    emit(DeviceAddEnded{pairing_id_, end, reason});
}

void ControlClient::discardResult(const char* reason) {
    log(EventId::DeviceAddDiscarded, {Field::bytes(pairing_id_), Field::text(reason)});
    endDeviceAdd(DeviceAddEnd::Discarded, reason);
}

void ControlClient::handleDeviceAddResult(const DeviceAddResult& result, uint64_t now_ms) {
    if (device_add_step_ == DeviceAddStep::None || result.pairing_id != pairing_id_) return;
    log(EventId::DeviceAddResultReceived, {Field::bytes(pairing_id_), Field::text(deviceAddOutcomeName(result.outcome))});
    if (result.outcome != DeviceAddOutcome::Approved) {
        endDeviceAdd(result.outcome == DeviceAddOutcome::Rejected ? DeviceAddEnd::Rejected : DeviceAddEnd::Expired, "");
        return;
    }
    // Bez klice uctu z `device_add_confirm` neni parovaci kod - vysledek nejde prijmout.
    // Neni to zruseni uzivatelem (not_confirmed), ale vysledek mimo krok: vlastni duvod (aplikace ukaze chybu).
    if (device_add_step_ != DeviceAddStep::WaitingApproval) return discardResult("result_unexpected");
    // Verze 4: schvaleni plati jen pro ucet, pro ktery toto zarizeni podepsalo dohodovy klic.
    if (!pairing_signed_) return discardResult("account_mismatch");
    pairing_result_ = result;
    tryCompleteDeviceAdd(now_ms);
}

// Prijme seznam a klic z `device_add_result` - az po potvrzeni parovaciho kodu na tomto zarizeni
// (ap-registry.md, kap. 6).
void ControlClient::tryCompleteDeviceAdd(uint64_t now_ms) {
    if (!pairing_result_.has_value() || !pairing_code_confirmed_) return;
    const DeviceAddResult result = std::move(*pairing_result_);
    pairing_result_.reset();
    // Verze 4: seznam se prijme jen pro ucet, pro ktery toto zarizeni v tomto parovani podepsalo dohodovy klic
    // (i kdyz vysledek prisel v `pending` po vypadku spojeni).
    if (!pairing_signed_ || pairing_account_user_id_.empty()) return discardResult("account_mismatch");

    const Result<identity::SignedDeviceList> envelope = identity::decodeSignedDeviceList(result.device_list);
    if (!envelope.ok()) return discardResult("list_rejected");
    const Result<identity::DeviceList> content = identity::parseDeviceList(envelope.value().list_bytes);
    if (!content.ok()) return discardResult("list_rejected");
    // Druha vrstva (ap-ka/2): seznam musi byt presne uctu, pro ktery zarizeni podepsalo dohodovy klic.
    if (content.value().user_id != pairing_account_user_id_ || content.value().realm != config_.realm) {
        return discardResult("account_mismatch");
    }

    identity::Account account;
    account.user_public_key = pairing_user_public_key_;
    account.user_id = pairing_account_user_id_;
    account.realm = config_.realm;
    auto keeper = std::make_unique<identity::DeviceListKeeper>(account, config_.logger);
    const Result<identity::ListVerdict> verdict = keeper->accept(result.device_list, identity::ListSource::Relay);
    if (!verdict.ok() || verdict.value() != identity::ListVerdict::Accepted ||
        !keeper->isMember(deviceId(), config_.device_keys->signingPublicKey())) {
        return discardResult("list_rejected");
    }

    std::vector<uint8_t> wrapped;
    if (config_.device_info.device_class == DeviceClass::Computer || config_.allow_phone_user_key) {
        if (result.wrapped_user_key.empty()) return discardResult("unwrap_failed");
        const Result<crypto::SecretBytes> secret =
            secure::unwrapSecret(result.wrapped_user_key, account.user_id, secure::kWrapPurposeUserKey, *config_.device_keys);
        if (!secret.ok()) return discardResult("unwrap_failed");
        const Result<crypto::P256KeyPair> pair = crypto::p256KeyPairFromPrivateKey(secret.value().view());
        if (!pair.ok() || !crypto::constantTimeEqual(pair.value().public_key, pairing_user_public_key_)) {
            return discardResult("user_key_mismatch");
        }
        wrapped = result.wrapped_user_key;
    }

    keeper_ = std::move(keeper);
    had_account_ = true;
    user_id_ = account.user_id;
    user_public_key_ = pairing_user_public_key_;
    wrapped_user_key_ = wrapped;
    device_add_step_ = DeviceAddStep::None;
    pairing_code_confirmed_ = false;
    clearPairingSecrets();
    log(EventId::DeviceAddCompleted, {Field::bytes(pairing_id_), Field::text(user_id_), Field::integer(keeper_->list().version)});
    emit(DeviceAddCompleted{pairing_id_, user_id_, user_public_key_, keeper_->signedList(), wrapped_user_key_});
    // Relay drzi zarizeni jako neregistrovane, dokud neposle `hello` se seznamem.
    if (!hello_outstanding_) (void)doSendHello(now_ms);
}

// ---- Pridani zarizeni: schvalujici pocitac -----------------------------------------------------------

namespace {

// Nese druha zadost se stejnym pairing_id tytez klice a zavazek? (Jmeno, trida a casy se neprebiraji.)
bool samePairingKeys(const DeviceAddPending& first, const DeviceAddPending& second) {
    return first.signing_key == second.signing_key && first.key_agreement_key == second.key_agreement_key &&
           first.key_agreement_signature == second.key_agreement_signature && first.commit == second.commit;
}

}  // namespace

// Zadost skoncila (rozhodnuti prijato, vyresena jinde, chyba): dalsi pending k ni se ignoruje.
void ControlClient::finishApproval(const Id16& pairing_id) {
    if (finished_pairings_.size() < kMaxKnownPairings) finished_pairings_.insert(pairing_id);
}

// Zadost zamitne automat sam (bez dotazu na uzivatele); zaznam zustane, aby ji relay nemohl
// podstrcit znovu a schvaleni ani otevreni neproslo.
void ControlClient::refusePending(const DeviceAddPending& pending, const DeviceId& new_device_id, const char* reason,
                                  uint64_t now_ms) {
    Approval approval;
    approval.request = pending;
    approval.new_device_id = new_device_id;
    approval.refused = true;
    approval.decision_sent = sendRequest(DeviceAddReject{pending.pairing_id}, idBytes(pending.pairing_id), now_ms).ok();
    approvals_[pending.pairing_id] = std::move(approval);
    log(EventId::DeviceAddRejected, {Field::bytes(pending.pairing_id), Field::bytes(new_device_id), Field::text(reason)});
}

void ControlClient::handleDeviceAddPending(const DeviceAddPending& pending, uint64_t now_ms) {
    if (!registered_ || keeper_ == nullptr) return;
    const Result<DeviceId> new_device_id = secure::deviceIdOf(pending.signing_key);
    const DeviceId device_id = new_device_id.ok() ? new_device_id.value() : DeviceId{};

    // Relay neni duveryhodny: zadost ke znamemu pairing_id nesmi prepsat zaznam (neshodu QR, nonce_a,
    // stav otevreni) ani vymenit klice. Stejne klice = opakovane doruceni, jine = podvrh.
    if (finished_pairings_.count(pending.pairing_id) != 0) {
        log(EventId::DeviceAddPendingIgnored, {Field::bytes(pending.pairing_id), Field::bytes(device_id), Field::text("finished")});
        return;
    }
    if (const auto known = approvals_.find(pending.pairing_id); known != approvals_.end()) {
        Approval& approval = known->second;
        if (samePairingKeys(approval.request, pending)) {
            log(EventId::DeviceAddPendingIgnored,
                {Field::bytes(pending.pairing_id), Field::bytes(device_id), Field::text("duplicate")});
            return;
        }
        const bool was_refused = approval.refused;
        approval.refused = true;
        if (!approval.decision_sent) {
            approval.decision_sent =
                sendRequest(DeviceAddReject{pending.pairing_id}, idBytes(pending.pairing_id), now_ms).ok();
            approval.approve = false;
        }
        log(EventId::DeviceAddRejected,
            {Field::bytes(pending.pairing_id), Field::bytes(approval.new_device_id), Field::text("pending_conflict")});
        if (!was_refused) emit(PairingCommitMismatch{pending.pairing_id, approval.new_device_id});
        return;
    }
    if (approvals_.size() + finished_pairings_.size() >= kMaxKnownPairings) {
        log(EventId::DeviceAddPendingIgnored, {Field::bytes(pending.pairing_id), Field::bytes(device_id), Field::text("limit")});
        return;
    }
    // Verze 2 (nebo politika require_pairing_commitment): zadost bez zavazku = protejsek bez doplnku,
    // nebo relay zavazek odstranil.
    if ((protocol_version_ >= kControlProtocolVersionPairingMailbox || config_.require_pairing_commitment) &&
        !pending.commit.has_value()) {
        refusePending(pending, device_id, "commitment_missing", now_ms);
        emit(OperationFailed{MessageType::DeviceAddPending, ErrorInfo{ProtocolError::VersionIncompatible, 0},
                             idBytes(pending.pairing_id)});
        return;
    }
    // Verze 4: zadost podpis dohodoveho klice nenese (prijde az pro ucet v device_add_signature); klice
    // musi byt platne body. Pod verzi 4 by nesla jen ap-ka/1, ktery uz neplati nikde - zadost se zamitne.
    const bool signature_valid =
        new_device_id.ok() &&
        (protocol_version_ >= kControlProtocolVersionAccountBinding
             ? !pending.key_agreement_signature.has_value() &&
                   crypto::p256ParsePublicKey(pending.key_agreement_key).ok()
             : pending.key_agreement_signature.has_value() &&
                   secure::verifyKeyAgreementSignature(pending.signing_key, pending.key_agreement_key,
                                                       *pending.key_agreement_signature)
                       .ok());
    if (!signature_valid) {
        // Klice noveho zarizeni nesedi: zadost se zamitne bez dotazu na uzivatele.
        refusePending(pending, device_id, "key_agreement_signature_invalid", now_ms);
        return;
    }
    const Result<secure::Fingerprint> code = secure::pairingCode(pending.signing_key, user_public_key_);
    if (!code.ok()) return;
    Approval approval;
    approval.request = pending;
    approval.new_device_id = device_id;
    log(EventId::DeviceAddPendingReceived,
        {Field::bytes(pending.pairing_id), Field::bytes(approval.new_device_id),
         Field::text(identity::deviceClassName(pending.device_class)), Field::text(pending.client_address)});
    DeviceAddRequested event;
    event.pairing_id = pending.pairing_id;
    event.device_name = pending.device_name;
    event.device_class = pending.device_class;
    event.new_device_id = approval.new_device_id;
    event.client_address = pending.client_address;
    event.requested_at = pending.requested_at;
    event.expires_at = pending.expires_at;
    event.pairing_code = code.value();
    event.replaces_device_id = pending.replaces_device_id;
    event.commitment = pending.commit.has_value();
    approvals_[pending.pairing_id] = std::move(approval);
    emit(std::move(event));
}

Result<crypto::SecretBytes> ControlClient::userPrivateKey() {
    if (wrapped_user_key_.empty()) return wrongState("this device does not hold the user key");
    return secure::unwrapUserKey(wrapped_user_key_, user_id_, *config_.device_keys, user_public_key_);
}

Status ControlClient::signAndSendApproval(Approval& approval, uint64_t now_ms) {
    const Result<crypto::SecretBytes> user_key = userPrivateKey();
    if (!user_key.ok()) return user_key.error();
    const DeviceAddPending& request = approval.request;
    identity::NewDevice device;
    device.name = request.device_name;
    device.device_class = request.device_class;
    device.signing_key = request.signing_key;
    device.key_agreement_key = request.key_agreement_key;
    // Jen podpis overeny proti vlastnimu uctu (handleSignature); bez nej se neschvaluje.
    if (!approval.signature_verified || !request.key_agreement_signature.has_value()) {
        return wrongState("key agreement signature of the new device is not verified");
    }
    device.key_agreement_signature = *request.key_agreement_signature;
    const uint32_t based_on = keeper_->list().version;
    const Result<identity::SignedListResult> list =
        identity::addDeviceToList(keeper_->listBytes(), device, now_ms / 1000, user_key.value().view(), config_.logger);
    if (!list.ok()) return list.error();

    DeviceAddApprove message;
    message.pairing_id = request.pairing_id;
    message.device_list = list.value().signed_device_list;
    if (request.device_class == DeviceClass::Computer || config_.allow_phone_user_key) {
        // Obaluje se jen na dohodovy klic s overenym podpisem (wrapUserKey ho overi znovu).
        Result<std::vector<uint8_t>> wrapped =
            secure::wrapUserKey(user_key.value().view(), config_.realm, user_id_, request.signing_key,
                                request.key_agreement_key, *request.key_agreement_signature, config_.random);
        if (!wrapped.ok()) return wrapped.error();
        message.wrapped_user_key = wrapped.take();
    }
    const Result<uint32_t> sent = sendRequest(std::move(message), idBytes(request.pairing_id), now_ms);
    if (!sent.ok()) return sent.error();
    approval.decision_sent = true;
    approval.approve = true;
    approval.resign_on_update = false;
    approval.based_on_version = based_on;
    approval.signed_list = list.value().signed_device_list;
    const std::vector<DeviceId>& replaced = list.value().replaced_device_ids;
    log(EventId::DeviceAddApproved,
        {Field::bytes(request.pairing_id), Field::bytes(approval.new_device_id),
         replaced.empty() ? emptyId() : Field::bytes(replaced.front()), Field::integer(list.value().version)});
    return okStatus();
}

Status ControlClient::approveDeviceAdd(const Id16& pairing_id, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    const auto found = approvals_.find(pairing_id);
    if (found == approvals_.end()) return wrongState("unknown pairing_id");
    const Approval& approval = found->second;
    if (approval.refused) return wrongState("request was refused by this device");
    if (approval.decision_sent) return wrongState("decision was already sent");
    if (approval.request.commit.has_value()) {
        if (approval.claimed_elsewhere) return wrongState("request is handled by another device");
        if (!approval.sas_ready) return wrongState("short pairing code is not ready (claimDeviceAdd first)");
        if (approval.qr_mismatch) return wrongState("scanned QR code did not match the request");
        if (!approval.qr_verified && !approval.sas_confirmed) {
            return wrongState("pairing is not verified (verifyPairingQr or confirmPairingSas first)");
        }
    }
    // Verze 4: nejdriv ucet novemu zarizeni; schvaleni dokonci az overeny podpis (handleSignature).
    if (!approval.request.commit.has_value()) return wrongState("request has no pairing commitment");
    if (approval.signature_verified) return signAndSendApproval(found->second, now_ms);
    if (approval.approve_requested) return wrongState("approval waits for the key agreement signature of the new device");
    if (!approval.account_sent) {
        const Status sent = sendAccount(found->second, now_ms);
        if (!sent.ok()) return sent;
    }
    found->second.approve_requested = true;
    return okStatus();
}

// Verze 4: ucet (realm, user_id) pro nove zarizeni, podepsany uzivatelskym klicem (ap-add-account/1) a
// zapeceteny pro jeho dohodovy klic, ktery overil zavazek a SAS. Relay obsah nevidi.
Status ControlClient::sendAccount(Approval& approval, uint64_t now_ms) {
    const Result<crypto::SecretBytes> user_key = userPrivateKey();
    if (!user_key.ok()) return user_key.error();
    const DeviceAddPending& request = approval.request;
    secure::AddAccountBinding binding;
    binding.pairing_id = request.pairing_id;
    binding.nonce_a = approval.nonce_a;
    binding.nonce_b = approval.nonce_b;
    binding.signing_key = request.signing_key;
    binding.key_agreement_key = request.key_agreement_key;
    const Result<crypto::P256Signature> user_sig = secure::signAddAccount(user_key.value().view(), binding, config_.realm, user_id_);
    if (!user_sig.ok()) return user_sig.error();
    AddAccountPayload payload{config_.realm, user_id_, approval.nonce_a, user_sig.value()};
    const std::vector<uint8_t> plaintext = encodeAddAccountPayload(payload);
    Result<std::vector<uint8_t>> sealed =
        secure::sealToDevice(plaintext, addAccountAssociatedData(request.pairing_id), approval.new_device_id,
                             request.key_agreement_key, config_.random);
    if (!sealed.ok()) return sealed.error();
    const Result<uint32_t> sent =
        sendRequest(DeviceAddAccount{request.pairing_id, sealed.take()}, idBytes(request.pairing_id), now_ms);
    if (!sent.ok()) return sent.error();
    approval.account_sent = true;
    log(EventId::DeviceAddAccountSent, {Field::bytes(request.pairing_id), Field::bytes(approval.new_device_id)});
    return okStatus();
}

// Verze 4, schvalujici zarizeni: podpis dohodoveho klice noveho zarizeni (ap-ka/2) se overi proti
// klicum ze zadosti a VLASTNIMU uctu (realm, user_id tohoto zarizeni), nikdy proti hodnotam relay.
void ControlClient::handleSignature(const DeviceAddSignature& signature, uint64_t now_ms) {
    const auto found = approvals_.find(signature.pairing_id);
    if (!registered_ || found == approvals_.end()) return;
    Approval& approval = found->second;
    if (!approval.account_sent || approval.signature_verified || approval.refused || approval.decision_sent) return;
    const DeviceAddPending& request = approval.request;
    const Status valid = secure::verifyKeyAgreementSignatureForAccount(
        request.signing_key, request.key_agreement_key, config_.realm, user_id_, signature.key_agreement_signature);
    if (!valid.ok()) {
        // Relay podpis overuje pred predanim (device_add_signed), takze neplatny podpis tady znamena
        // podvrh nebo chybu relay: samostatna udalost podezreni, ne bezne zamitnuti.
        log(EventId::DeviceAddSignatureForged, {Field::bytes(request.pairing_id), Field::bytes(approval.new_device_id)});
        approval.refused = true;
        approval.decision_sent = sendRequest(DeviceAddReject{request.pairing_id}, idBytes(request.pairing_id), now_ms).ok();
        approval.approve = false;
        log(EventId::DeviceAddRejected,
            {Field::bytes(request.pairing_id), Field::bytes(approval.new_device_id), Field::text("key_agreement_signature_invalid")});
        emit(PairingSignatureInvalid{request.pairing_id});   // since 11300: lets the application show an alert
        return;
    }
    approval.request.key_agreement_signature = signature.key_agreement_signature;
    approval.signature_verified = true;
    log(EventId::DeviceAddSignatureReceived, {Field::bytes(request.pairing_id), Field::bytes(approval.new_device_id)});
    if (!approval.approve_requested) return;
    const Status sent = signAndSendApproval(approval, now_ms);
    if (sent.ok()) return;
    // Schvaleni nejde podepsat ani odeslat: aplikace to musi videt. Zadost zustava a jde zkusit
    // approveDeviceAdd znovu, proto kod unavailable (opakovatelne) - ne invalid, ktery po chybe relay
    // zadost konci (approvals_ se maze).
    approval.approve_requested = false;
    log(EventId::DeviceAddApproveFailed, {Field::bytes(request.pairing_id), Field::text(protocolErrorName(ProtocolError::Unavailable))});
    emit(OperationFailed{MessageType::DeviceAddApprove, ErrorInfo{ProtocolError::Unavailable, 0}, idBytes(request.pairing_id)});
}

// Verze 4, nove zarizeni: ucet od schvalujiciho zarizeni. Dohodovy klic se podepise pro ucet (ap-ka/2)
// jen kdyz user_sig plati pro uzivatelsky klic z vlastniho SAS a pro toto parovani (pairing_id, obe
// nonce, vlastni klice) a realm je realm tohoto zarizeni. Jinak se nic nepodepise a pridani skonci.
void ControlClient::handleAccountDelivered(const DeviceAddAccountDelivered& delivered, uint64_t now_ms) {
    if (registered_ || delivered.pairing_id != pairing_id_ || device_add_step_ != DeviceAddStep::WaitingApproval ||
        !pairing_revealed_ || !pairing_sas_known_ || !pairing_nonce_a_.has_value() || pairing_signed_) {
        return;
    }
    const Result<crypto::SecretBytes> opened =
        secure::openFromDevice(delivered.sealed, addAccountAssociatedData(pairing_id_), *config_.device_keys);
    if (!opened.ok()) return discardResult("account_invalid");
    const std::optional<AddAccountPayload> payload = decodeAddAccountPayload(opened.value().view());
    if (!payload.has_value() || payload->realm != config_.realm ||
        !crypto::constantTimeEqual(payload->nonce_a, *pairing_nonce_a_)) {
        return discardResult("account_invalid");
    }
    secure::AddAccountBinding binding;
    binding.pairing_id = pairing_id_;
    binding.nonce_a = *pairing_nonce_a_;
    binding.nonce_b = pairing_nonce_b_;
    binding.signing_key = config_.device_keys->signingPublicKey();
    binding.key_agreement_key = config_.device_keys->keyAgreementPublicKey();
    if (!secure::verifyAddAccount(pairing_user_public_key_, binding, payload->realm, payload->user_id, payload->user_sig).ok()) {
        return discardResult("account_invalid");
    }
    const Result<crypto::P256Signature> signature =
        secure::signKeyAgreementKeyForAccount(*config_.device_keys, payload->realm, payload->user_id);
    if (!signature.ok()) return discardResult("signed_failed");
    const Result<uint32_t> sent =
        sendRequest(DeviceAddSigned{pairing_id_, signature.value()}, idBytes(pairing_id_), now_ms);
    if (!sent.ok()) return discardResult("signed_failed");
    pairing_account_user_id_ = payload->user_id;
    pairing_signed_ = true;
    log(EventId::DeviceAddKeySigned, {Field::bytes(pairing_id_)});
}

// ---- Verze 2: parovani se zavazkem (schvalujici zarizeni) ----------------------------------------

Status ControlClient::claimDeviceAdd(const Id16& pairing_id, uint64_t now_ms) {
    const Status ready = requireVersion2(true);
    if (!ready.ok()) return ready;
    const auto found = approvals_.find(pairing_id);
    if (found == approvals_.end()) return wrongState("unknown pairing_id");
    Approval& approval = found->second;
    if (!approval.request.commit.has_value()) return wrongState("request has no pairing commitment");
    if (approval.refused) return wrongState("request was refused by this device");
    if (approval.claimed || approval.decision_sent) return wrongState("request was already opened");
    if (approval.claimed_elsewhere) return wrongState("request is handled by another device");
    // nonce_a jen jednou pro pairing_id: opakovani po chybe relay posle totez (pokus o shodu je jeden).
    if (!approval.nonce_a_drawn) {
        const Status filled = fillRandom(approval.nonce_a);
        if (!filled.ok()) return filled;
        approval.nonce_a_drawn = true;
    }
    const Result<uint32_t> sent = sendRequest(DeviceAddChallenge{pairing_id, approval.nonce_a}, idBytes(pairing_id), now_ms);
    if (!sent.ok()) return sent.error();
    approval.claimed = true;
    log(EventId::PairingChallengeSent, {Field::bytes(pairing_id), Field::bytes(approval.new_device_id)});
    return okStatus();
}

Status ControlClient::verifyPairingQr(const Id16& pairing_id, std::string_view qr_text, uint64_t now_ms) {
    (void)now_ms;
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    const auto found = approvals_.find(pairing_id);
    if (found == approvals_.end()) return wrongState("unknown pairing_id");
    Approval& approval = found->second;
    if (!approval.request.commit.has_value()) return wrongState("request has no pairing commitment");
    const DeviceAddPending& request = approval.request;
    const Status checked = secure::verifyPairingQr(qr_text, pairing_id, request.signing_key, request.key_agreement_key,
                                                   user_public_key_, *request.commit);
    const char* outcome = "match";
    if (!checked.ok()) {
        switch (checked.code) {
            case ErrorCode::VerificationFailed: outcome = "mismatch"; break;
            case ErrorCode::InvalidArgument: outcome = "other_request"; break;
            case ErrorCode::Unsupported: outcome = "unsupported"; break;
            default: outcome = "malformed"; break;
        }
        if (checked.code == ErrorCode::VerificationFailed) approval.qr_mismatch = true;
    } else {
        approval.qr_verified = true;   // schvaleni bez porovnani kodu; neshodu (qr_mismatch) nezrusi
    }
    log(EventId::PairingQrChecked, {Field::bytes(pairing_id), Field::text(outcome)});
    return checked;
}

Status ControlClient::confirmPairingSas(const Id16& pairing_id, uint64_t now_ms) {
    (void)now_ms;
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    const auto found = approvals_.find(pairing_id);
    if (found == approvals_.end()) return wrongState("unknown pairing_id");
    Approval& approval = found->second;
    if (!approval.request.commit.has_value()) return wrongState("request has no pairing commitment");
    if (approval.refused || approval.decision_sent) return wrongState("decision was already sent");
    if (!approval.sas_ready) return wrongState("short pairing code is not ready (claimDeviceAdd first)");
    if (approval.qr_mismatch) return wrongState("scanned QR code did not match the request");
    if (!approval.sas_confirmed) {
        approval.sas_confirmed = true;
        log(EventId::PairingSasConfirmed, {Field::bytes(pairing_id)});
    }
    return okStatus();
}

// ---- Verze 2: push a offline schranka ----------------------------------------------------------------

Status ControlClient::registerPush(PushPlatform platform, std::string_view token, uint64_t now_ms) {
    const Status ready = requireVersion2(true);
    if (!ready.ok()) return ready;
    if (!validPushToken(token)) return wrongState("push token is outside the schema");
    const Result<uint32_t> sent = sendRequest(PushRegister{platform, std::string(token)}, {}, now_ms);
    if (!sent.ok()) return sent.error();
    requests_[sent.value()].platform = platform;
    return okStatus();
}

Status ControlClient::unregisterPush(uint64_t now_ms) {
    const Status ready = requireVersion2(true);
    if (!ready.ok()) return ready;
    const Result<uint32_t> sent = sendRequest(PushUnregister{}, {}, now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::putMailbox(const DeviceId& target_device_id, ByteView box, uint32_t expires_in, uint64_t now_ms) {
    const Status ready = requireVersion2(true);
    if (!ready.ok()) return ready;
    if (target_device_id == deviceId()) return wrongState("target is this device");
    if (box.empty() || box.size() > kMailboxBoxMaxBytes) return wrongState("mailbox box size is outside 1..32768");
    if (expires_in < 1 || expires_in > kMailboxExpiresInMax) return wrongState("expires_in is outside 1..604800");
    MailboxPut message;
    message.target_device_id = target_device_id;
    message.box.assign(box.begin(), box.end());
    message.expires_in = expires_in;
    const Result<uint32_t> sent =
        sendRequest(std::move(message), std::vector<uint8_t>(target_device_id.begin(), target_device_id.end()), now_ms);
    if (!sent.ok()) return sent.error();
    requests_[sent.value()].size = box.size();
    return okStatus();
}

Status ControlClient::fetchMailbox(uint32_t max_items, uint64_t now_ms) {
    const Status ready = requireVersion2(true);
    if (!ready.ok()) return ready;
    if (max_items < 1 || max_items > kMailboxFetchMaxItems) return wrongState("max_items is outside 1..64");
    const Result<uint32_t> sent = sendRequest(MailboxFetch{max_items}, {}, now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::ackMailbox(const std::vector<MailboxItemId>& item_ids, uint64_t now_ms) {
    const Status ready = requireVersion2(true);
    if (!ready.ok()) return ready;
    if (item_ids.empty() || item_ids.size() > kMailboxAckMaxItems) return wrongState("item_ids count is outside 1..64");
    MailboxAck message{item_ids};
    std::vector<uint8_t> id;
    for (const MailboxItemId& item : item_ids) id.insert(id.end(), item.begin(), item.end());
    const Result<uint32_t> sent = sendRequest(std::move(message), std::move(id), now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::rejectDeviceAdd(const Id16& pairing_id, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    const auto found = approvals_.find(pairing_id);
    if (found == approvals_.end()) return wrongState("unknown pairing_id");
    if (found->second.decision_sent) return wrongState("decision was already sent");
    const Result<uint32_t> sent = sendRequest(DeviceAddReject{pairing_id}, idBytes(pairing_id), now_ms);
    if (!sent.ok()) return sent.error();
    found->second.decision_sent = true;
    found->second.approve = false;
    log(EventId::DeviceAddRejected,
        {Field::bytes(pairing_id), Field::bytes(found->second.new_device_id), Field::text("user_rejected")});
    return okStatus();
}

// ---- Spojeni ---------------------------------------------------------------------------------------

void ControlClient::setContactPeers(std::vector<ContactPeer> peers) { config_.contact_peers = std::move(peers); }

const ContactPeer* ControlClient::findContactPeer(const DeviceId& device_id) const noexcept {
    for (const ContactPeer& peer : config_.contact_peers) {
        if (peer.device_id == device_id) return &peer;
    }
    return nullptr;
}

bool ControlClient::isContactApplication(std::string_view application) const noexcept {
    return std::find(config_.contact_applications.begin(), config_.contact_applications.end(), application) !=
           config_.contact_applications.end();
}

Status ControlClient::connect(const DeviceId& target_device_id, std::string_view application, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    if (!validApplication(application)) return wrongState("application name is outside the schema");
    if (target_device_id == deviceId()) return wrongState("target is this device");
    const bool own_device = findDevice(keeper_->list(), target_device_id) != nullptr;
    if (!own_device && (findContactPeer(target_device_id) == nullptr || !isContactApplication(application))) {
        return wrongState("target is not in the device list");
    }
    Connect message;
    message.target_device_id = target_device_id;
    message.application = std::string(application);
    const Result<uint32_t> sent =
        sendRequest(std::move(message), std::vector<uint8_t>(target_device_id.begin(), target_device_id.end()), now_ms);
    if (!sent.ok()) return sent.error();
    requests_[sent.value()].application = std::string(application);
    log(EventId::ConnectRequested, {Field::bytes(target_device_id), Field::text(application)});
    return okStatus();
}

// ---- Pozvanky kontaktu a sprava hran ---------------------------------------------------------------

Status ControlClient::createInvite(const InviteHandle& handle, ByteView box, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    if (box.empty() || box.size() > kInviteBoxMaxBytes) return wrongState("invite box size is outside 1..16384");
    InviteCreate message;
    message.handle = handle;
    message.box.assign(box.begin(), box.end());
    const Result<uint32_t> sent = sendRequest(std::move(message), handleBytes(handle), now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::cancelInvite(const InviteHandle& handle, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    const Result<uint32_t> sent = sendRequest(InviteCancel{handle}, handleBytes(handle), now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::fetchInvite(const InviteHandle& handle, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    const Result<uint32_t> sent = sendRequest(InviteFetch{handle}, handleBytes(handle), now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::acceptInvite(const InviteHandle& handle, ByteView box, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    if (box.empty() || box.size() > kInviteBoxMaxBytes) return wrongState("invite box size is outside 1..16384");
    InviteAccept message;
    message.handle = handle;
    message.box.assign(box.begin(), box.end());
    const Result<uint32_t> sent = sendRequest(std::move(message), handleBytes(handle), now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::completeInvite(const InviteHandle& handle, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    const Result<uint32_t> sent = sendRequest(InviteDone{handle}, handleBytes(handle), now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::completeInvite(const InviteHandle& handle, ByteView result_box, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    if (protocol_version_ < kControlProtocolVersionInviteNotices) {
        return makeError(ErrorCode::Unsupported, "control client: version_incompatible (protocol version 3 was not negotiated)");
    }
    if (result_box.empty() || result_box.size() > kInviteResultBoxMaxBytes) {
        return wrongState("invite result box size is outside 1..256");
    }
    InviteDone message;
    message.handle = handle;
    message.box = std::vector<uint8_t>(result_box.begin(), result_box.end());
    const Result<uint32_t> sent = sendRequest(std::move(message), handleBytes(handle), now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::rejectInvite(const InviteHandle& handle, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    const Result<uint32_t> sent = sendRequest(InviteReject{handle}, handleBytes(handle), now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::queryInviteStatus(const InviteHandle& handle, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    const Result<uint32_t> sent = sendRequest(InviteStatus{handle}, handleBytes(handle), now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::removeContact(std::string_view peer_user_id, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    if (!validUserId(peer_user_id) || peer_user_id == user_id_) {
        return wrongState("peer_user_id is invalid or matches own user_id");
    }
    ContactRemove message{std::string(peer_user_id)};
    std::vector<uint8_t> id(peer_user_id.begin(), peer_user_id.end());
    const Result<uint32_t> sent = sendRequest(std::move(message), std::move(id), now_ms);
    return sent.ok() ? okStatus() : sent.error();
}

Status ControlClient::syncGroupEdges(std::string_view group_id, const std::vector<std::string>& member_user_ids,
                                     bool remove, uint64_t now_ms) {
    const Status ready = requireReady(true);
    if (!ready.ok()) return ready;
    if (!validGroupId(group_id)) return wrongState("group_id is outside the schema");
    if (member_user_ids.size() > kGroupMembersMax || (!remove && member_user_ids.empty())) {
        return wrongState("member_user_ids count is outside the schema");
    }
    for (const std::string& uid : member_user_ids) {
        if (!validUserId(uid)) return wrongState("member_user_ids contains an invalid user_id");
    }
    GroupEdgesSync message;
    message.group_id = std::string(group_id);
    message.member_user_ids = member_user_ids;
    message.remove = remove;
    std::vector<uint8_t> id(group_id.begin(), group_id.end());
    const Result<uint32_t> sent = sendRequest(std::move(message), std::move(id), now_ms);
    if (!sent.ok()) return sent.error();
    requests_[sent.value()].remove = remove;
    return okStatus();
}

}  // namespace ithaca::ap::control
