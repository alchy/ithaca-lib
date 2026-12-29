// @component ap_c
// @purpose   Implementace prevodu hodnot ridiciho spojeni mezi typy C++ a JSON pro C API.
// @depends   ap_codec
// @thread    any
#include "json_values.h"

#include <ithaca/ap/codec/text.h>

#include <algorithm>
#include <cstring>
#include <optional>
#include <string>
#include <utility>

namespace ithaca::ap::c_api {

using namespace control;

namespace {

Error invalid(const std::string& message) { return makeError(ErrorCode::InvalidArgument, message); }

// Hodnota vyctu podle jmena (vycty jsou male a souvisle od nuly).
template <typename Enum>
bool enumFromName(std::string_view name, const char* (*name_of)(Enum) noexcept, int count, Enum& out) {
    for (int index = 0; index < count; ++index) {
        if (name == name_of(static_cast<Enum>(index))) {
            out = static_cast<Enum>(index);
            return true;
        }
    }
    return false;
}

template <typename Enum>
Enum readEnum(ObjectReader& reader, const char* key, const char* (*name_of)(Enum) noexcept, int count) {
    Enum out{};
    const std::string name = reader.text(key);
    if (!reader.failed() && !enumFromName(name, name_of, count, out)) reader.fail(std::string("unknown value of ") + key);
    return out;
}

DeviceClass readDeviceClass(ObjectReader& reader, const char* key) {
    return readEnum<DeviceClass>(reader, key, identity::deviceClassName, 2);
}

Json optionalId(const std::optional<DeviceId>& id) { return id.has_value() ? Json(hexOf(*id)) : Json(nullptr); }

const char* deviceAddEndName(DeviceAddEnd end) noexcept {
    switch (end) {
        case DeviceAddEnd::Rejected:  return "rejected";
        case DeviceAddEnd::Expired:   return "expired";
        case DeviceAddEnd::Discarded: return "discarded";
    }
    return "";
}

Json deviceStatusJson(const DeviceStatus& status) {
    Json addresses = Json::array();
    for (const RecentAddress& address : status.recent_addresses) {
        addresses.push_back({{"address", address.address}, {"seen_at", address.seen_at}});
    }
    return {{"device_id", hexOf(status.device_id)},
            {"online", status.online},
            {"device_info", deviceInfoJson(status.device_info)},
            {"recent_addresses", std::move(addresses)}};
}

}  // namespace

}  // namespace ithaca::ap::c_api

// ---- Verejna cast pro rozsireni C API (ap_c_extension.h) --------------------------------------------

namespace ithaca::ap::c_extension {

namespace {

Error invalid(const std::string& message) { return makeError(ErrorCode::InvalidArgument, message); }

}  // namespace

std::string hexOf(std::span<const uint8_t> bytes) { return codec::toHexLower(bytes); }

Result<Json> parseObject(std::span<const uint8_t> text, const char* what) {
    Json value = Json::parse(text.begin(), text.end(), nullptr, false);
    if (value.is_discarded() || !value.is_object()) return invalid(std::string(what) + " is not a JSON object");
    return value;
}

// ---- ObjectReader ----------------------------------------------------------------------------------

ObjectReader::ObjectReader(const Json& value, std::string what) : value_(&value), what_(std::move(what)) {
    if (!value.is_object()) fail("is not an object");
}

void ObjectReader::fail(const std::string& message) {
    if (error_.empty()) error_ = what_ + ": " + message;
}

bool ObjectReader::has(const char* key) const {
    if (!value_->is_object()) return false;
    const auto found = value_->find(key);
    return found != value_->end() && !found->is_null();
}

const Json* ObjectReader::take(const char* key, bool required) {
    seen_.insert(key);
    if (failed() || !value_->is_object()) return nullptr;
    const auto found = value_->find(key);
    if (found == value_->end() || found->is_null()) {
        if (required) fail(std::string("missing ") + key);
        return nullptr;
    }
    return &*found;
}

std::string ObjectReader::text(const char* key) {
    const Json* value = take(key, true);
    if (value == nullptr) return {};
    if (!value->is_string()) {
        fail(std::string(key) + " is not a text");
        return {};
    }
    return value->get<std::string>();
}

std::string ObjectReader::textOr(const char* key, std::string fallback) {
    const Json* value = take(key, false);
    if (value == nullptr) return fallback;
    if (!value->is_string()) {
        fail(std::string(key) + " is not a text");
        return fallback;
    }
    return value->get<std::string>();
}

uint64_t ObjectReader::number(const char* key) {
    const Json* value = take(key, true);
    if (value == nullptr) return 0;
    if (!value->is_number_unsigned()) {
        fail(std::string(key) + " is not a non-negative integer");
        return 0;
    }
    return value->get<uint64_t>();
}

uint64_t ObjectReader::numberOr(const char* key, uint64_t fallback) {
    const Json* value = take(key, false);
    if (value == nullptr) return fallback;
    if (!value->is_number_unsigned()) {
        fail(std::string(key) + " is not a non-negative integer");
        return fallback;
    }
    return value->get<uint64_t>();
}

bool ObjectReader::booleanOr(const char* key, bool fallback) {
    const Json* value = take(key, false);
    if (value == nullptr) return fallback;
    if (!value->is_boolean()) {
        fail(std::string(key) + " is not a boolean");
        return fallback;
    }
    return value->get<bool>();
}

std::vector<uint8_t> ObjectReader::bytes(const char* key) {
    const Json* value = take(key, true);
    if (value == nullptr) return {};
    Result<std::vector<uint8_t>> decoded = value->is_string() ? codec::fromHex(value->get<std::string>())
                                                               : Result<std::vector<uint8_t>>(invalid("not a text"));
    if (!decoded.ok()) {
        fail(std::string(key) + " is not a hex text");
        return {};
    }
    return decoded.take();
}

std::vector<uint8_t> ObjectReader::bytesOr(const char* key) {
    if (!has(key)) {
        seen_.insert(key);
        return {};
    }
    return bytes(key);
}

bool ObjectReader::copyFixed(const char* key, uint8_t* out, size_t size, bool required) {
    if (!required && !has(key)) {
        seen_.insert(key);
        return false;
    }
    const std::vector<uint8_t> value = bytes(key);
    if (failed()) return false;
    if (value.size() != size) {
        fail(std::string(key) + " must have " + std::to_string(size) + " bytes");
        return false;
    }
    std::memcpy(out, value.data(), size);
    return true;
}

const Json* ObjectReader::object(const char* key) {
    const Json* value = take(key, false);
    if (value != nullptr && !value->is_object()) {
        fail(std::string(key) + " is not an object");
        return nullptr;
    }
    return value;
}

const Json* ObjectReader::array(const char* key) {
    const Json* value = take(key, false);
    if (value != nullptr && !value->is_array()) {
        fail(std::string(key) + " is not an array");
        return nullptr;
    }
    return value;
}

Status ObjectReader::finish() {
    if (!failed() && value_->is_object()) {
        for (const auto& [key, unused] : value_->items()) {
            if (seen_.count(key) == 0) {
                fail("unknown key " + key);
                break;
            }
        }
    }
    return failed() ? invalid(error_) : okStatus();
}

}  // namespace ithaca::ap::c_extension

namespace ithaca::ap::c_api {

using namespace control;

// ---- Hodnoty -> JSON -------------------------------------------------------------------------------

const char* closeReasonText(CloseReason reason) noexcept {
    if (reason == CloseReason::None) return "none";
    if (reason == CloseReason::HandshakeFailed) return "handshake_failed";
    return closeReasonName(reason);
}

Json deviceInfoJson(const DeviceInfo& info) {
    return {{"device_name", info.device_name},   {"device_class", identity::deviceClassName(info.device_class)},
            {"role", deviceRoleName(info.role)}, {"os_account", info.os_account},
            {"os_version", info.os_version},     {"ap_version", info.ap_version}};
}

Json pendingJson(const Pending& pending) {
    Json value = {{"kind", pendingKindName(pending.kind)},
                  {"id", hexOf(pending.id)},
                  {"state", pendingStateName(pending.state)},
                  {"expires_at", pending.expires_at}};
    if (!pending.user_id.empty()) value["user_id"] = pending.user_id;
    if (pending.user_public_key.has_value()) value["user_public_key"] = hexOf(*pending.user_public_key);
    if (!pending.device_list.empty()) value["device_list"] = hexOf(pending.device_list);
    if (!pending.wrapped_user_key.empty()) value["wrapped_user_key"] = hexOf(pending.wrapped_user_key);
    return value;
}

Json mailboxItemJson(const MailboxItem& item) {
    return {{"item_id", hexOf(item.item_id)},
            {"from_device_id", hexOf(item.from_device_id)},
            {"box", hexOf(item.box)},
            {"stored_at", item.stored_at},
            {"expires_at", item.expires_at}};
}

// Udalosti verze 2 (parovani se zavazkem, push, offline schranka).
void version2EventJson(const ClientEvent& event, Json& value) {
    if (const auto* sas = std::get_if<PairingSasReady>(&event)) {
        value["pairing_id"] = hexOf(sas->pairing_id);
        value["pairing_sas"] = sas->pairing_sas;
        value["approver"] = sas->approver;
    } else if (const auto* mismatch = std::get_if<PairingCommitMismatch>(&event)) {
        value["pairing_id"] = hexOf(mismatch->pairing_id);
        value["new_device_id"] = hexOf(mismatch->new_device_id);
    } else if (const auto* claimed = std::get_if<DeviceAddClaimedElsewhere>(&event)) {
        value["pairing_id"] = hexOf(claimed->pairing_id);
        value["claimed_by_device_id"] = hexOf(claimed->claimed_by_device_id);
    } else if (const auto* push = std::get_if<PushRegistered>(&event)) {
        value["platform"] = pushPlatformName(push->platform);
    } else if (const auto* stored = std::get_if<MailboxStored>(&event)) {
        value["item_id"] = hexOf(stored->item_id);
        value["target_device_id"] = hexOf(stored->target_device_id);
        value["expires_at"] = stored->expires_at;
    } else if (const auto* fetched = std::get_if<MailboxFetched>(&event)) {
        Json items = Json::array();
        for (const MailboxItem& item : fetched->items) items.push_back(mailboxItemJson(item));
        value["items"] = std::move(items);
        value["more"] = fetched->more;
    } else if (const auto* acked = std::get_if<MailboxAcked>(&event)) {
        Json ids = Json::array();
        for (const MailboxItemId& id : acked->item_ids) ids.push_back(hexOf(id));
        value["item_ids"] = std::move(ids);
    } else if (const auto* available = std::get_if<MailboxAvailableReceived>(&event)) {
        value["pending_items"] = available->pending_items;
    } else if (const auto* reset = std::get_if<ContactAccountResetReceived>(&event)) {
        value["user_id"] = reset->user_id;   // verze 3
    } else if (const auto* invalid = std::get_if<PairingSignatureInvalid>(&event)) {
        value["pairing_id"] = hexOf(invalid->pairing_id);   // since 11300
    }
}

Json clientEventJson(const ClientEvent& event) {
    Json value = Json::object();
    value["event"] = clientEventName(event);
    if (const auto* hello = std::get_if<HelloCompleted>(&event)) {
        value["device_state"] = deviceStateName(hello->device_state);
        value["user_id"] = hello->user_id;
        value["protocol_version"] = hello->protocol_version;
        value["pending"] = hello->pending.has_value() ? pendingJson(*hello->pending) : Json(nullptr);
        // Id rozpracovane operace jako ostatni identifikatory (v Pythonu bytes); "" = zadna neni.
        // `pending.id` zustava kvuli stavajicim uzivatelum beze zmeny.
        value["pending_id"] = hello->pending.has_value() ? hexOf(hello->pending->id) : std::string();
        value["registration_lost"] = hello->registration_lost;
    } else if (const auto* failed = std::get_if<OperationFailed>(&event)) {
        value["operation"] = messageTypeName(failed->operation);
        value["error_code"] = protocolErrorName(failed->error.code);
        value["retry_after"] = failed->error.retry_after;
        value["id"] = hexOf(failed->id);
        if (failed->operation == MessageType::GroupEdgesSync) value["remove"] = failed->remove;   // od 10500
    } else if (const auto* created = std::get_if<RegistrationCreated>(&event)) {
        value["registration_id"] = hexOf(created->registration_id);
        value["registration_code"] = created->registration_code;
        value["expires_at"] = created->expires_at;
    } else if (const auto* confirmed = std::get_if<RegistrationEmailConfirmed>(&event)) {
        value["registration_id"] = hexOf(confirmed->registration_id);
        value["expires_at"] = confirmed->expires_at;
    } else if (const auto* expired = std::get_if<RegistrationExpired>(&event)) {
        value["registration_id"] = hexOf(expired->registration_id);
    } else if (const auto* cancelled = std::get_if<RegistrationCancelled>(&event)) {
        value["registration_id"] = hexOf(cancelled->registration_id);
    } else if (const auto* registered = std::get_if<RegistrationCompleted>(&event)) {
        value["registration_id"] = hexOf(registered->registration_id);
        value["user_id"] = registered->user_id;
        value["user_public_key"] = hexOf(registered->user_public_key);
        value["signed_device_list"] = hexOf(registered->signed_device_list);
        value["wrapped_user_key"] = hexOf(registered->wrapped_user_key);
    } else if (const auto* add = std::get_if<DeviceAddCreated>(&event)) {
        value["pairing_id"] = hexOf(add->pairing_id);
        value["expires_at"] = add->expires_at;
    } else if (const auto* ready = std::get_if<DeviceAddCodeReady>(&event)) {
        value["pairing_id"] = hexOf(ready->pairing_id);
        value["user_public_key"] = hexOf(ready->user_public_key);
        value["pairing_code"] = hexOf(ready->pairing_code);
        value["pairing_qr"] = ready->pairing_qr;
    } else if (const auto* added = std::get_if<DeviceAddCompleted>(&event)) {
        value["pairing_id"] = hexOf(added->pairing_id);
        value["user_id"] = added->user_id;
        value["user_public_key"] = hexOf(added->user_public_key);
        value["signed_device_list"] = hexOf(added->signed_device_list);
        value["wrapped_user_key"] = hexOf(added->wrapped_user_key);
    } else if (const auto* ended = std::get_if<DeviceAddEnded>(&event)) {
        value["pairing_id"] = hexOf(ended->pairing_id);
        value["end"] = deviceAddEndName(ended->end);
        value["discard_reason"] = ended->discard_reason;
    } else if (const auto* requested = std::get_if<DeviceAddRequested>(&event)) {
        value["pairing_id"] = hexOf(requested->pairing_id);
        value["device_name"] = requested->device_name;
        value["device_class"] = identity::deviceClassName(requested->device_class);
        value["new_device_id"] = hexOf(requested->new_device_id);
        value["client_address"] = requested->client_address;
        value["requested_at"] = requested->requested_at;
        value["expires_at"] = requested->expires_at;
        value["pairing_code"] = hexOf(requested->pairing_code);
        value["replaces_device_id"] = optionalId(requested->replaces_device_id);
        value["commitment"] = requested->commitment;
        value["pairing_sas"] = requested->pairing_sas;
    } else if (const auto* decided = std::get_if<DeviceAddDecided>(&event)) {
        value["pairing_id"] = hexOf(decided->pairing_id);
        value["approved"] = decided->approved;
    } else if (const auto* resolved = std::get_if<DeviceAddResolvedElsewhere>(&event)) {
        value["pairing_id"] = hexOf(resolved->pairing_id);
        value["outcome"] = deviceAddOutcomeName(resolved->outcome);
        value["resolved_by_device_id"] = optionalId(resolved->resolved_by_device_id);
    } else if (const auto* changed = std::get_if<DeviceListChanged>(&event)) {
        value["signed_device_list"] = hexOf(changed->signed_device_list);
        value["version"] = changed->version;
    } else if (const auto* status = std::get_if<DevicesStatusReceived>(&event)) {
        Json devices = Json::array();
        for (const DeviceStatus& device : status->devices) devices.push_back(deviceStatusJson(device));
        value["devices"] = std::move(devices);
    } else if (const auto* accepted = std::get_if<ConnectAccepted>(&event)) {
        value["target_device_id"] = hexOf(accepted->target_device_id);
        value["session_id"] = hexOf(accepted->session_id);
        value["session_token"] = hexOf(accepted->session_token);
        value["leg_node"] = accepted->leg_node;
        value["application"] = accepted->application;
    } else if (const auto* incoming = std::get_if<IncomingSessionReceived>(&event)) {
        value["session_id"] = hexOf(incoming->session_id);
        value["from_device_id"] = hexOf(incoming->from_device_id);
        value["application"] = incoming->application;
        value["session_token"] = hexOf(incoming->session_token);
        value["leg_node"] = incoming->leg_node;
    } else if (const auto* closed = std::get_if<ConnectionClosed>(&event)) {
        value["reason"] = closeReasonText(closed->reason);
    } else if (const auto* inv_created = std::get_if<InviteCreated>(&event)) {
        value["handle"] = hexOf(inv_created->handle);
        value["expires_in"] = inv_created->expires_in;
    } else if (const auto* inv_cancel = std::get_if<InviteCancelCompleted>(&event)) {
        value["handle"] = hexOf(inv_cancel->handle);
    } else if (const auto* inv_fetch = std::get_if<InviteFetched>(&event)) {
        value["handle"] = hexOf(inv_fetch->handle);
        value["box"] = hexOf(inv_fetch->box);
        value["expires_in"] = inv_fetch->expires_in;
        if (!inv_fetch->peer_user_id.empty()) value["peer_user_id"] = inv_fetch->peer_user_id;   // verze 4
    } else if (const auto* inv_accept = std::get_if<InviteAccepted>(&event)) {
        value["handle"] = hexOf(inv_accept->handle);
        value["expires_in"] = inv_accept->expires_in;
    } else if (const auto* inv_done = std::get_if<InviteCompleted>(&event)) {
        value["handle"] = hexOf(inv_done->handle);
    } else if (const auto* inv_rej = std::get_if<InviteRejected>(&event)) {
        value["handle"] = hexOf(inv_rej->handle);
    } else if (const auto* inv_status = std::get_if<InviteStatusReceived>(&event)) {
        value["handle"] = hexOf(inv_status->handle);
        value["outcome"] = inviteOutcomeName(inv_status->outcome);
        if (inv_status->outcome == InviteOutcome::Pending) value["expires_in"] = inv_status->expires_in;
        if (inv_status->box) value["box"] = hexOf(*inv_status->box);   // verze 3
    } else if (const auto* inv_req = std::get_if<InviteRequestReceived>(&event)) {
        value["handle"] = hexOf(inv_req->handle);
        value["box"] = hexOf(inv_req->box);
        value["expires_in"] = inv_req->expires_in;
        if (!inv_req->peer_user_id.empty()) value["peer_user_id"] = inv_req->peer_user_id;   // verze 4
    } else if (const auto* inv_res = std::get_if<InviteResultReceived>(&event)) {
        value["handle"] = hexOf(inv_res->handle);
        value["outcome"] = inviteOutcomeName(inv_res->outcome);
        if (inv_res->box) value["box"] = hexOf(*inv_res->box);   // verze 3
    } else if (const auto* inv_cancelled = std::get_if<InviteCancelledReceived>(&event)) {
        value["handle"] = hexOf(inv_cancelled->handle);
    } else if (const auto* contact_rm = std::get_if<ContactRemoved>(&event)) {
        value["peer_user_id"] = contact_rm->peer_user_id;
    } else if (const auto* group_sync = std::get_if<GroupEdgesSynced>(&event)) {
        value["group_id"] = group_sync->group_id;
        value["remove"] = group_sync->remove;
    } else {
        version2EventJson(event, value);
    }
    return value;
}

Json sessionEventJson(const SessionEvent& event) {
    Json value = Json::object();
    value["event"] = sessionEventName(event);
    if (const auto* opened = std::get_if<SessionOpened>(&event)) {
        value["peer_device_id"] = hexOf(opened->peer_device_id);
    } else if (const auto* failed = std::get_if<SessionFailed>(&event)) {
        value["reason"] = secure::handshakeFailureName(failed->failure);
        value["transport_reason"] = closeReasonText(failed->transport_reason);
    } else if (const auto* closed = std::get_if<SessionClosed>(&event)) {
        value["reason"] = closeReasonText(closed->reason);
        value["clean"] = closed->clean;
    } else if (const auto* changed = std::get_if<SessionDeviceListChanged>(&event)) {
        value["signed_device_list"] = hexOf(changed->signed_device_list);
        value["version"] = changed->version;
    }
    return value;
}

Json commandJson(const ServerCommand& command) {
    Json value = Json::object();
    value["id"] = command.id;
    value["awaits_result"] = command.awaits_result;
    value["command"] = commandName(command.body);
    if (const auto* lookup = std::get_if<LookupDevice>(&command.body)) {
        value["realm"] = lookup->realm;
        if (!lookup->hint_user_id.empty()) value["hint_user_id"] = lookup->hint_user_id;
    } else if (const auto* store = std::get_if<StoreDeviceList>(&command.body)) {
        value["user_id"] = store->user_id;
        value["realm"] = store->realm;
        value["signed_device_list"] = hexOf(store->signed_device_list);
        value["version"] = store->version;
        value["list_hash"] = hexOf(store->list_hash);
        value["held_list_hash"] = hexOf(store->held_list_hash);
    } else if (const auto* ready = std::get_if<SessionReady>(&command.body)) {
        value["realm"] = ready->realm;
        value["user_id"] = ready->user_id;
        value["device_info"] = deviceInfoJson(ready->device_info);
        value["list_changed"] = ready->list_changed;
        value["finished_device_add"] = ready->finished_device_add.has_value() ? Json(hexOf(*ready->finished_device_add)) : Json(nullptr);
    } else if (const auto* registration = std::get_if<StartRegistration>(&command.body)) {
        value["realm"] = registration->realm;
        value["email"] = registration->email;
        value["device_name"] = registration->device_name;
        value["device_class"] = identity::deviceClassName(registration->device_class);
    } else if (const auto* code = std::get_if<VerifyRegistrationCode>(&command.body)) {
        value["registration_id"] = hexOf(code->registration_id);
        value["totp_code"] = code->totp_code;
    } else if (const auto* create = std::get_if<CreateAccount>(&command.body)) {
        value["registration_id"] = hexOf(create->registration_id);
        value["user_id"] = create->user_id;
        value["realm"] = create->realm;
        value["user_public_key"] = hexOf(create->user_public_key);
        value["signed_device_list"] = hexOf(create->signed_device_list);
        value["version"] = create->version;
        value["list_hash"] = hexOf(create->list_hash);
    } else if (const auto* cancel = std::get_if<CancelRegistration>(&command.body)) {
        value["registration_id"] = hexOf(cancel->registration_id);
    } else if (const auto* add = std::get_if<StartDeviceAdd>(&command.body)) {
        value["realm"] = add->realm;
        value["email"] = add->email;
        value["device_name"] = add->device_name;
        value["device_class"] = identity::deviceClassName(add->device_class);
        value["signing_key"] = hexOf(add->signing_key);
        value["key_agreement_key"] = hexOf(add->key_agreement_key);
        if (add->key_agreement_signature.has_value()) value["key_agreement_signature"] = hexOf(*add->key_agreement_signature);
        if (add->commit.has_value()) value["commit"] = hexOf(*add->commit);
    } else if (const auto* verify = std::get_if<VerifyDeviceAddCode>(&command.body)) {
        value["pairing_id"] = hexOf(verify->pairing_id);
        value["totp_code"] = verify->totp_code;
    } else if (const auto* approve = std::get_if<ApproveDeviceAdd>(&command.body)) {
        value["pairing_id"] = hexOf(approve->pairing_id);
        value["user_id"] = approve->user_id;
        value["realm"] = approve->realm;
        value["signed_device_list"] = hexOf(approve->signed_device_list);
        value["version"] = approve->version;
        value["list_hash"] = hexOf(approve->list_hash);
        value["held_list_hash"] = hexOf(approve->held_list_hash);
        value["wrapped_user_key"] = hexOf(approve->wrapped_user_key);
        value["new_device_id"] = hexOf(approve->new_device_id);
        Json removed = Json::array();
        for (const DeviceId& device_id : approve->removed_device_ids) removed.push_back(hexOf(device_id));
        value["removed_device_ids"] = std::move(removed);
    } else if (const auto* reject = std::get_if<RejectDeviceAdd>(&command.body)) {
        value["pairing_id"] = hexOf(reject->pairing_id);
        value["user_id"] = reject->user_id;
    } else if (const auto* open = std::get_if<OpenSession>(&command.body)) {
        value["user_id"] = open->user_id;
        value["realm"] = open->realm;
        value["target_device_id"] = hexOf(open->target_device_id);
        value["application"] = open->application;
    } else if (const auto* close = std::get_if<CloseTransport>(&command.body)) {
        value["reason"] = closeReasonText(close->reason);
    } else if (const auto* inv_create = std::get_if<InviteCreateCmd>(&command.body)) {
        value["realm"] = inv_create->realm;
        value["user_id"] = inv_create->user_id;
        value["handle"] = hexOf(inv_create->handle);
        value["box"] = hexOf(inv_create->box);
    } else if (const auto* inv_cancel = std::get_if<InviteCancelCmd>(&command.body)) {
        value["realm"] = inv_cancel->realm;
        value["user_id"] = inv_cancel->user_id;
        value["handle"] = hexOf(inv_cancel->handle);
    } else if (const auto* inv_fetch = std::get_if<InviteFetchCmd>(&command.body)) {
        value["realm"] = inv_fetch->realm;
        value["user_id"] = inv_fetch->user_id;
        value["handle"] = hexOf(inv_fetch->handle);
    } else if (const auto* inv_accept = std::get_if<InviteAcceptCmd>(&command.body)) {
        value["realm"] = inv_accept->realm;
        value["user_id"] = inv_accept->user_id;
        value["handle"] = hexOf(inv_accept->handle);
        value["box"] = hexOf(inv_accept->box);
    } else if (const auto* inv_done = std::get_if<InviteDoneCmd>(&command.body)) {
        value["realm"] = inv_done->realm;
        value["user_id"] = inv_done->user_id;
        value["handle"] = hexOf(inv_done->handle);
        if (inv_done->box) value["box"] = hexOf(*inv_done->box);   // verze 3
    } else if (const auto* inv_rej = std::get_if<InviteRejectCmd>(&command.body)) {
        value["realm"] = inv_rej->realm;
        value["user_id"] = inv_rej->user_id;
        value["handle"] = hexOf(inv_rej->handle);
    } else if (const auto* inv_status = std::get_if<InviteStatusCmd>(&command.body)) {
        value["realm"] = inv_status->realm;
        value["user_id"] = inv_status->user_id;
        value["handle"] = hexOf(inv_status->handle);
    } else if (const auto* contact_rm = std::get_if<ContactRemoveCmd>(&command.body)) {
        value["realm"] = contact_rm->realm;
        value["user_id"] = contact_rm->user_id;
        value["peer_user_id"] = contact_rm->peer_user_id;
    } else if (const auto* group_sync = std::get_if<GroupEdgesSyncCmd>(&command.body)) {
        value["realm"] = group_sync->realm;
        value["user_id"] = group_sync->user_id;
        value["group_id"] = group_sync->group_id;
        value["member_user_ids"] = group_sync->member_user_ids;
        value["remove"] = group_sync->remove;
    } else if (const auto* challenge = std::get_if<DeviceAddChallengeCmd>(&command.body)) {
        value["realm"] = challenge->realm;
        value["user_id"] = challenge->user_id;
        value["pairing_id"] = hexOf(challenge->pairing_id);
        value["nonce_a"] = hexOf(challenge->nonce_a);
    } else if (const auto* reveal = std::get_if<DeviceAddRevealCmd>(&command.body)) {
        value["realm"] = reveal->realm;
        value["pairing_id"] = hexOf(reveal->pairing_id);
        value["nonce_b"] = hexOf(reveal->nonce_b);
    } else if (const auto* push = std::get_if<PushRegisterCmd>(&command.body)) {
        value["realm"] = push->realm;
        value["user_id"] = push->user_id;
        value["device_id"] = hexOf(push->device_id);
        value["platform"] = pushPlatformName(push->platform);
        value["token"] = push->token;   // tajemstvi: relay ho ulozi, nikam neloguje
    } else if (const auto* unpush = std::get_if<PushUnregisterCmd>(&command.body)) {
        value["realm"] = unpush->realm;
        value["user_id"] = unpush->user_id;
        value["device_id"] = hexOf(unpush->device_id);
    } else if (const auto* put = std::get_if<MailboxPutCmd>(&command.body)) {
        value["realm"] = put->realm;
        value["user_id"] = put->user_id;
        value["from_device_id"] = hexOf(put->from_device_id);
        value["target_device_id"] = hexOf(put->target_device_id);
        value["own_device"] = put->own_device;
        value["box"] = hexOf(put->box);
        value["expires_in"] = put->expires_in;
    } else if (const auto* fetch = std::get_if<MailboxFetchCmd>(&command.body)) {
        value["realm"] = fetch->realm;
        value["user_id"] = fetch->user_id;
        value["device_id"] = hexOf(fetch->device_id);
        value["max_items"] = fetch->max_items;
    } else if (const auto* ack = std::get_if<MailboxAckCmd>(&command.body)) {
        value["realm"] = ack->realm;
        value["user_id"] = ack->user_id;
        value["device_id"] = hexOf(ack->device_id);
        Json ids = Json::array();
        for (const MailboxItemId& id : ack->item_ids) ids.push_back(hexOf(id));
        value["item_ids"] = std::move(ids);
    } else if (const auto* account = std::get_if<DeviceAddAccountCmd>(&command.body)) {   // verze 4
        value["realm"] = account->realm;
        value["user_id"] = account->user_id;
        value["pairing_id"] = hexOf(account->pairing_id);
        value["sealed"] = hexOf(account->sealed);
    } else if (const auto* signed_key = std::get_if<DeviceAddSignedCmd>(&command.body)) {   // verze 4
        value["realm"] = signed_key->realm;
        value["user_id"] = signed_key->user_id;
        value["pairing_id"] = hexOf(signed_key->pairing_id);
        value["key_agreement_signature"] = hexOf(signed_key->key_agreement_signature);
    }
    return value;
}

Json wireMessagesJson(const std::vector<WireMessage>& messages, bool outgoing_is_device) {
    Json value = Json::array();
    for (const WireMessage& message : messages) {
        value.push_back({{"from", message.outgoing == outgoing_is_device ? "device" : "relay"}, {"cbor", hexOf(message.plaintext)}});
    }
    return value;
}

// ---- JSON -> hodnoty -------------------------------------------------------------------------------

Result<DeviceInfo> deviceInfoFromJson(const Json& value) {
    ObjectReader reader(value, "device_info");
    DeviceInfo info;
    info.device_name = reader.text("device_name");
    info.device_class = readDeviceClass(reader, "device_class");
    info.role = readEnum<DeviceRole>(reader, "role", deviceRoleName, 3);
    info.os_account = reader.text("os_account");
    info.os_version = reader.text("os_version");
    info.ap_version = reader.text("ap_version");
    const Status status = reader.finish();
    if (!status.ok()) return status;
    return info;
}

Result<Pending> pendingFromJson(const Json& value) {
    ObjectReader reader(value, "pending");
    Pending pending;
    pending.kind = readEnum<PendingKind>(reader, "kind", pendingKindName, 2);
    pending.id = reader.fixed<16>("id");
    pending.state = readEnum<PendingState>(reader, "state", pendingStateName, 6);
    pending.expires_at = reader.number("expires_at");
    pending.user_id = reader.textOr("user_id", "");
    crypto::P256PublicKey key{};
    if (reader.optionalFixed("user_public_key", key)) pending.user_public_key = key;
    pending.device_list = reader.bytesOr("device_list");
    pending.wrapped_user_key = reader.bytesOr("wrapped_user_key");
    const Status status = reader.finish();
    if (!status.ok()) return status;
    return pending;
}

Result<CommandResult> commandResultFromJson(const Json& value) {
    ObjectReader reader(value, "result");
    CommandResult result;
    const std::string status_name = reader.text("status");
    const std::optional<CommandStatus> status = commandStatusFromName(status_name);
    if (!reader.failed() && !status.has_value()) reader.fail("unknown status");
    if (status.has_value()) result.status = *status;
    result.retry_after = static_cast<uint32_t>(std::min<uint64_t>(reader.numberOr("retry_after", 0), UINT32_MAX));
    result.limit = reader.textOr("limit", "");
    result.user_id = reader.textOr("user_id", "");
    result.email = reader.textOr("email", "");
    (void)reader.optionalFixed("id", result.id);
    result.registration_code = reader.textOr("registration_code", "");
    result.expires_at = reader.numberOr("expires_at", 0);
    if (const Json* account = reader.object("account")) {
        ObjectReader fields(*account, "account");
        ServerAccount stored;
        stored.user_id = fields.text("user_id");
        stored.user_public_key = fields.fixed<65>("user_public_key");
        stored.signed_device_list = fields.bytes("signed_device_list");
        (void)fields.textOr("device_list_hash", "");
        const Status account_status = fields.finish();
        if (!account_status.ok()) return account_status;
        result.account = std::move(stored);
    }
    if (const Json* policy_json = reader.object("realm_policy")) {
        ObjectReader fields(*policy_json, "realm_policy");
        RealmPolicy policy;
        policy.allow_phone_user_key = fields.booleanOr("allow_phone_user_key", false);
        policy.max_devices =
            static_cast<uint32_t>(std::min<uint64_t>(fields.numberOr("max_devices", policy.max_devices), UINT32_MAX));
        if (const Json* apps = fields.array("cross_account_applications")) {
            for (const Json& app : *apps) {
                if (!app.is_string()) return invalid("realm_policy.cross_account_applications must contain texts");
                policy.cross_account_applications.push_back(app.get<std::string>());
            }
        }
        const Status policy_status = fields.finish();
        if (!policy_status.ok()) return policy_status;
        result.realm_policy = std::move(policy);
    }
    if (const Json* pending = reader.object("pending")) {
        Result<Pending> parsed = pendingFromJson(*pending);
        if (!parsed.ok()) return parsed.error();
        result.pending = parsed.take();
    }
    (void)reader.optionalFixed("user_public_key", result.user_public_key);
    result.account_reset = reader.booleanOr("account_reset", false);
    (void)reader.optionalFixed("session_token", result.session_token);
    result.leg_node = reader.textOr("leg_node", "");
    (void)reader.optionalFixed("handle", result.invite_handle);
    result.invite_box = reader.bytesOr("box");
    result.invite_peer_user_id = reader.textOr("peer_user_id", "");   // invite_fetch, verze 4
    result.expires_in = static_cast<uint32_t>(std::min<uint64_t>(reader.numberOr("expires_in", 0), UINT32_MAX));
    const std::string outcome_name = reader.textOr("outcome", "");
    if (!outcome_name.empty()) {
        const std::optional<InviteOutcome> parsed_outcome = inviteOutcomeFromName(outcome_name);
        if (!parsed_outcome.has_value()) reader.fail("unknown invite outcome");
        else result.invite_outcome = *parsed_outcome;
    }
    // Verze 2: vysledky mailbox_put / mailbox_fetch.
    (void)reader.optionalFixed("item_id", result.mailbox_item_id);
    result.mailbox_more = reader.booleanOr("more", false);
    if (const Json* items = reader.array("items")) {
        for (const Json& item : *items) {
            ObjectReader fields(item, "items item");
            MailboxItem parsed;
            parsed.item_id = fields.fixed<16>("item_id");
            parsed.from_device_id = fields.fixed<32>("from_device_id");
            parsed.box = fields.bytes("box");
            parsed.stored_at = fields.number("stored_at");
            parsed.expires_at = fields.number("expires_at");
            const Status item_status = fields.finish();
            if (!item_status.ok()) return item_status;
            result.mailbox_items.push_back(std::move(parsed));
        }
    }
    const Status finished = reader.finish();
    if (!finished.ok()) return finished;
    return result;
}

Result<Notification> notificationFromJson(const Json& value) {
    ObjectReader reader(value, "notification");
    const std::string type = reader.text("type");
    Notification notification;
    if (type == "register_email_confirmed") {
        RegisterEmailConfirmed message;
        message.registration_id = reader.fixed<16>("registration_id");
        message.expires_at = reader.number("expires_at");
        notification = message;
    } else if (type == "register_expired") {
        notification = RegisterExpired{reader.fixed<16>("registration_id")};
    } else if (type == "device_add_pending") {
        DeviceAddPending message;
        message.pairing_id = reader.fixed<16>("pairing_id");
        message.device_name = reader.text("device_name");
        message.device_class = readDeviceClass(reader, "device_class");
        message.signing_key = reader.fixed<65>("signing_key");
        message.key_agreement_key = reader.fixed<65>("key_agreement_key");
        crypto::P256Signature signature{};   // jen verze 1-3; verze 4 ho neposila
        if (reader.optionalFixed("key_agreement_signature", signature)) message.key_agreement_signature = signature;
        message.requested_at = reader.number("requested_at");
        message.expires_at = reader.number("expires_at");
        message.client_address = reader.text("client_address");
        DeviceId replaces{};
        if (reader.optionalFixed("replaces_device_id", replaces)) message.replaces_device_id = replaces;
        secure::PairingCommit commit{};
        if (reader.optionalFixed("commit", commit)) message.commit = commit;
        notification = std::move(message);
    } else if (type == "device_add_result") {
        DeviceAddResult message;
        message.pairing_id = reader.fixed<16>("pairing_id");
        message.outcome = readEnum<DeviceAddOutcome>(reader, "outcome", deviceAddOutcomeName, 3);
        message.device_list = reader.bytesOr("device_list");
        message.wrapped_user_key = reader.bytesOr("wrapped_user_key");
        notification = std::move(message);
    } else if (type == "device_add_resolved") {
        DeviceAddResolved message;
        message.pairing_id = reader.fixed<16>("pairing_id");
        message.outcome = readEnum<DeviceAddOutcome>(reader, "outcome", deviceAddOutcomeName, 3);
        DeviceId resolver{};
        if (reader.optionalFixed("resolved_by_device_id", resolver)) message.resolved_by_device_id = resolver;
        notification = message;
    } else if (type == "incoming_session") {
        IncomingSession message;
        message.session_id = reader.fixed<16>("session_id");
        message.from_device_id = reader.fixed<32>("from_device_id");
        message.application = reader.text("application");
        message.session_token = reader.fixed<32>("session_token");
        message.leg_node = reader.text("leg_node");
        notification = std::move(message);
    } else if (type == "device_list_update") {
        notification = DeviceListUpdate{reader.bytes("device_list")};
    } else if (type == "devices_status") {
        DevicesStatus message;
        const Json* devices = reader.array("devices");
        if (devices == nullptr) reader.fail("missing devices");
        for (size_t index = 0; devices != nullptr && index < devices->size(); ++index) {
            ObjectReader fields((*devices)[index], "devices item");
            DeviceStatus status;
            status.device_id = fields.fixed<32>("device_id");
            status.online = fields.booleanOr("online", false);
            if (const Json* info = fields.object("device_info")) {
                Result<DeviceInfo> parsed = deviceInfoFromJson(*info);
                if (!parsed.ok()) return parsed.error();
                status.device_info = parsed.take();
            } else {
                fields.fail("missing device_info");
            }
            if (const Json* addresses = fields.array("recent_addresses")) {
                for (const Json& item : *addresses) {
                    ObjectReader address(item, "recent_addresses item");
                    RecentAddress recent;
                    recent.address = address.text("address");
                    recent.seen_at = address.number("seen_at");
                    const Status address_status = address.finish();
                    if (!address_status.ok()) return address_status;
                    status.recent_addresses.push_back(std::move(recent));
                }
            }
            const Status device_status = fields.finish();
            if (!device_status.ok()) return device_status;
            message.devices.push_back(std::move(status));
        }
        notification = std::move(message);
    } else if (type == "invite_request") {
        InviteRequest message;
        message.handle = reader.fixed<8>("handle");
        message.box = reader.bytes("box");
        message.expires_in = static_cast<uint32_t>(std::min<uint64_t>(reader.number("expires_in"), UINT32_MAX));
        if (reader.has("peer_user_id")) message.peer_user_id = reader.text("peer_user_id");   // verze 4 (overi kodek)
        notification = std::move(message);
    } else if (type == "invite_result") {
        InviteResult message;
        message.handle = reader.fixed<8>("handle");
        const std::string outcome_name = reader.text("outcome");
        const std::optional<InviteOutcome> parsed_outcome = inviteOutcomeFromName(outcome_name);
        if (!reader.failed() && (!parsed_outcome.has_value() || *parsed_outcome == InviteOutcome::Pending)) {
            reader.fail("invalid invite_result outcome");
        } else if (parsed_outcome.has_value()) {
            message.outcome = *parsed_outcome;
        }
        if (reader.has("box")) message.box = reader.bytes("box");   // verze 3, jen u done (overi kodek)
        notification = std::move(message);
    } else if (type == "invite_cancelled") {
        notification = InviteCancelled{reader.fixed<8>("handle")};
    } else if (type == "device_add_challenged") {
        notification = DeviceAddChallenged{reader.fixed<16>("pairing_id"), reader.fixed<32>("nonce_a")};
    } else if (type == "device_add_revealed") {
        notification = DeviceAddRevealed{reader.fixed<16>("pairing_id"), reader.fixed<32>("nonce_b")};
    } else if (type == "device_add_claimed") {
        notification = DeviceAddClaimed{reader.fixed<16>("pairing_id"), reader.fixed<32>("claimed_by_device_id")};
    } else if (type == "mailbox_available") {
        notification = MailboxAvailable{static_cast<uint32_t>(std::min<uint64_t>(reader.number("pending_items"), UINT32_MAX))};
    } else if (type == "contact_account_reset") {
        notification = ContactAccountReset{reader.text("user_id")};   // verze 3
    } else if (type == "device_add_account_delivered") {   // verze 4
        notification = DeviceAddAccountDelivered{reader.fixed<16>("pairing_id"), reader.bytes("sealed")};
    } else if (type == "device_add_signature") {   // verze 4
        notification = DeviceAddSignature{reader.fixed<16>("pairing_id"), reader.fixed<64>("key_agreement_signature")};
    } else if (!reader.failed()) {
        reader.fail("unknown type (bye is sent by close)");
    }
    const Status status = reader.finish();
    if (!status.ok()) return status;
    return notification;
}

// Zretezena 16B id polozek schranky -> vektor.
Result<std::vector<control::MailboxItemId>> mailboxItemIds(const uint8_t* data, size_t size) {
    if (data == nullptr || size == 0 || size % 16 != 0) return invalid("item_ids must be a non-empty multiple of 16 bytes");
    std::vector<control::MailboxItemId> ids(size / 16);
    for (size_t index = 0; index < ids.size(); ++index) std::copy(data + index * 16, data + index * 16 + 16, ids[index].begin());
    return ids;
}

Result<control::PushPlatform> pushPlatformArg(const char* platform) {
    if (platform == nullptr) return invalid("platform is NULL");
    const std::optional<control::PushPlatform> parsed = control::pushPlatformFromName(platform);
    if (!parsed.has_value()) return invalid("platform must be fcm or apns");
    return *parsed;
}

Status timingFromJson(const Json& value, ControlTiming& timing) {
    ObjectReader reader(value, "timing");
    timing.ping_interval_ms = reader.numberOr("ping_interval_ms", timing.ping_interval_ms);
    timing.keepalive_timeout_ms = reader.numberOr("keepalive_timeout_ms", timing.keepalive_timeout_ms);
    timing.unregistered_limit_ms = reader.numberOr("unregistered_limit_ms", timing.unregistered_limit_ms);
    timing.handshake_timeout_ms = reader.numberOr("handshake_timeout_ms", timing.handshake_timeout_ms);
    timing.list_confirm_timeout_ms = reader.numberOr("list_confirm_timeout_ms", timing.list_confirm_timeout_ms);
    timing.max_unanswered_pings =
        static_cast<uint32_t>(std::min<uint64_t>(reader.numberOr("max_unanswered_pings", timing.max_unanswered_pings), UINT32_MAX));
    return reader.finish();
}

Status protocolVersionsFromJson(const Json& value, std::vector<uint16_t>& versions) {
    versions.clear();
    for (const Json& item : value) {
        if (!item.is_number_unsigned() || item.get<uint64_t>() > UINT16_MAX) return invalid("protocol_versions must be integers 0..65535");
        versions.push_back(item.get<uint16_t>());
    }
    return okStatus();
}

Result<CloseReason> transportCloseReason(std::string_view name) {
    if (name == "peer") return CloseReason::Peer;
    if (name == "network") return CloseReason::Network;
    if (name == "protocol") return CloseReason::ProtocolViolation;
    return invalid("reason must be peer, network or protocol");
}

Result<CloseReason> legCloseReason(std::string_view name) {
    if (name == "token_invalid") return CloseReason::TokenInvalid;
    if (name == "pair_timeout") return CloseReason::PairTimeout;
    const Result<CloseReason> common = transportCloseReason(name);
    if (!common.ok()) return invalid("reason must be peer, network, protocol, token_invalid or pair_timeout");
    return common;
}

Result<ByeReason> byeReasonFromName(std::string_view name) {
    ByeReason reason{};
    if (!enumFromName<ByeReason>(name, byeReasonName, 5, reason) || reason == ByeReason::Invalid || reason == ByeReason::Expired) {
        return invalid("reason must be shutdown, replaced or revoked");
    }
    return reason;
}

Result<SessionRequest> sessionRequestFromJson(const Json& value) {
    ObjectReader reader(value, "event");
    const std::string name = reader.text("event");
    SessionRequest request;
    if (name == "connect_accepted") {
        ConnectAccepted accepted;
        accepted.target_device_id = reader.fixed<32>("target_device_id");
        accepted.session_id = reader.fixed<16>("session_id");
        accepted.session_token = reader.fixed<32>("session_token");
        accepted.leg_node = reader.text("leg_node");
        accepted.application = reader.textOr("application", "");
        request = std::move(accepted);
    } else if (name == "incoming_session_received") {
        IncomingSessionReceived incoming;
        incoming.session_id = reader.fixed<16>("session_id");
        incoming.from_device_id = reader.fixed<32>("from_device_id");
        incoming.application = reader.text("application");
        incoming.session_token = reader.fixed<32>("session_token");
        incoming.leg_node = reader.text("leg_node");
        request = std::move(incoming);
    } else {
        return makeError(ErrorCode::InvalidArgument, "event must be connect_accepted or incoming_session_received");
    }
    const Status status = reader.finish();
    if (!status.ok()) return status;
    return request;
}

}  // namespace ithaca::ap::c_api
