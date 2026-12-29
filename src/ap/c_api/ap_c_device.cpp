// @component ap_c
// @purpose   C API fasady L6: zarizeni nad profilem na disku (ap_device_*) a jeho relace (ap_device_session_*) jako nepruhledne objekty; stav, seznamy a udalosti jako JSON.
// @depends   ap_device, ap_identity, ap_secure, ap_connection, crypto
// @thread    any
//
// Funkce smi volat libovolne vlakno; cekaci funkce (wait_connected, wait_events, connect_to,
// session_wait_open, session_receive) blokuji nejdele zadany cas. Log pise fasada do souboru
// <profil>/ap.log (volba "log"); pres API zadny log nejde.
#include <ithaca/ap/ap_c.h>

#include "c_api_support.h"
#include "device_handles.h"
#include "json_values.h"

#include <ithaca/ap/connection/dns_pin.h>
#include <ithaca/ap/device/device.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/crypto/c_device_keys.h>

#include <array>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap;
using c_api::Json;
using c_api::ObjectReader;
using c_api::guardedCall;
using c_api::hexOf;

namespace {

Error invalid(const char* message) { return makeError(ErrorCode::InvalidArgument, message); }

template <typename Body>
int32_t onDevice(const ap_device* handle, Body&& body) noexcept {
    return guardedCall([&]() -> Status {
        if (handle == nullptr) return invalid("device is NULL");
        return body(*handle->device);
    });
}

template <typename Body>
int32_t onSession(const ap_device_session* handle, Body&& body) noexcept {
    return guardedCall([&]() -> Status {
        if (handle == nullptr) return invalid("session is NULL");
        return body(*handle->session);
    });
}

template <size_t N>
Result<std::array<uint8_t, N>> fixedArray(const uint8_t* data, size_t size, const char* what) {
    if (data == nullptr || size != N) return makeError(ErrorCode::InvalidArgument, std::string(what) + " has a wrong length");
    std::array<uint8_t, N> out{};
    std::memcpy(out.data(), data, N);
    return out;
}

// Otisk jako hex a jako text ve skupinach (k zobrazeni uzivateli).
void putCode(Json& value, const char* key, const secure::Fingerprint& code) {
    value[key] = hexOf(code);
    value[std::string(key) + "_display"] = secure::fingerprintDisplay(code);
}

Json requestJson(const device::DeviceAddRequested& request) {
    Json value = {{"pairing_id", hexOf(request.pairing_id)},
                  {"device_name", request.device_name},
                  {"device_class", identity::deviceClassName(request.device_class)},
                  {"new_device_id", hexOf(request.new_device_id)},
                  {"client_address", request.client_address},
                  {"expires_at", request.expires_at}};
    putCode(value, "pairing_code", request.pairing_code);
    if (request.replaces_device_id.has_value()) value["replaces_device_id"] = hexOf(*request.replaces_device_id);
    value["commitment"] = request.commitment;
    value["pairing_sas"] = request.pairing_sas;
    return value;
}

Json incomingJson(const device::IncomingSession& incoming) {
    return {{"session_id", hexOf(incoming.session_id)},
            {"from_device_id", hexOf(incoming.from_device_id)},
            {"from_device_name", incoming.from_device_name},
            {"application", incoming.application}};
}

template <typename... Handlers>
struct Overloaded : Handlers... {
    using Handlers::operator()...;
};
template <typename... Handlers>
Overloaded(Handlers...) -> Overloaded<Handlers...>;

Json eventJson(const device::Event& event) {
    Json value = std::visit(
        Overloaded{
            [](const device::ConnectionChanged& changed) {
                return Json{{"link", c_api::linkPhaseName(changed.link)},
                            {"connected", changed.connected},
                            {"close_reason", c_api::closeReasonText(changed.close_reason)},
                            {"detail", changed.detail}};
            },
            [](const device::Connected& connected) { return Json{{"registered", connected.registered}}; },
            [](const device::AccountLost&) { return Json::object(); },
            [](const device::RegistrationStarted& started) {
                return Json{{"registration_code", started.registration_code}, {"expires_at", started.expires_at}};
            },
            [](const device::RegistrationEmailConfirmed& confirmed) { return Json{{"expires_at", confirmed.expires_at}}; },
            [](const device::RegistrationCompleted& completed) {
                Json out = {{"user_id", completed.user_id}};
                putCode(out, "safety_code", completed.safety_code);
                return out;
            },
            [](const device::RegistrationEnded& ended) { return Json{{"reason", ended.reason}}; },
            [](const device::DeviceAddStarted& started) {
                return Json{{"expires_at", started.expires_at}, {"pairing_id", hexOf(started.pairing_id)}};
            },
            [](const device::PairingCodeReady& ready) {
                Json out = Json::object();
                putCode(out, "pairing_code", ready.pairing_code);
                out["pairing_qr"] = ready.pairing_qr;
                out["pairing_sas"] = ready.pairing_sas;
                return out;
            },
            [](const device::DeviceAddCompleted& completed) {
                Json out = {{"user_id", completed.user_id}, {"pairing_id", hexOf(completed.pairing_id)}};
                putCode(out, "safety_code", completed.safety_code);
                return out;
            },
            [](const device::DeviceAddEnded& ended) {
                return Json{{"reason", ended.reason}, {"pairing_id", hexOf(ended.pairing_id)}, {"detail", ended.detail}};
            },
            [](const device::DeviceAddRequested& requested) { return requestJson(requested); },
            [](const device::DeviceAddResolved& resolved) {
                return Json{{"pairing_id", hexOf(resolved.pairing_id)},
                            {"outcome", resolved.outcome},
                            {"by_this_device", resolved.by_this_device}};
            },
            [](const device::DevicesChanged& changed) { return Json{{"device_list_version", changed.device_list_version}}; },
            [](const device::IncomingSession& incoming) { return incomingJson(incoming); },
            [](const device::OperationFailed& failed) {
                Json value{{"operation", failed.operation}, {"error", failed.error}, {"retry_after", failed.retry_after}};
                if (failed.operation == "connect") {
                    value["target_device_id"] = hexOf(failed.target_device_id);
                    value["application"] = failed.application;
                }
                value["request_ref"] = hexOf(failed.id);   // od 10400; "" = pozadavek id nema
                if (failed.operation == "group_edges_sync") value["remove"] = failed.remove;   // od 10500
                return value;
            },
            [](const device::StorageFailed& failed) { return Json{{"what", failed.what}, {"detail", failed.detail}}; },
            [](const device::InviteCreated& ev) {
                return Json{{"handle", hexOf(ev.handle)}, {"expires_in", ev.expires_in}};
            },
            [](const device::InviteCancelCompleted& ev) { return Json{{"handle", hexOf(ev.handle)}}; },
            [](const device::InviteFetched& ev) {
                Json out = {{"handle", hexOf(ev.handle)}, {"box", hexOf(ev.box)}, {"expires_in", ev.expires_in}};
                if (!ev.peer_user_id.empty()) out["peer_user_id"] = ev.peer_user_id;   // verze 4
                return out;
            },
            [](const device::InviteAccepted& ev) {
                return Json{{"handle", hexOf(ev.handle)}, {"expires_in", ev.expires_in}};
            },
            [](const device::InviteCompleted& ev) { return Json{{"handle", hexOf(ev.handle)}}; },
            [](const device::InviteRejected& ev) { return Json{{"handle", hexOf(ev.handle)}}; },
            [](const device::InviteStatusReceived& ev) {
                Json out = {{"handle", hexOf(ev.handle)}, {"outcome", control::inviteOutcomeName(ev.outcome)}};
                if (ev.outcome == control::InviteOutcome::Pending) out["expires_in"] = ev.expires_in;
                if (ev.box) out["box"] = hexOf(*ev.box);   // verze 3
                return out;
            },
            [](const device::InviteRequestReceived& ev) {
                Json out = {{"handle", hexOf(ev.handle)}, {"box", hexOf(ev.box)}, {"expires_in", ev.expires_in}};
                if (!ev.peer_user_id.empty()) out["peer_user_id"] = ev.peer_user_id;   // verze 4
                return out;
            },
            [](const device::InviteResultReceived& ev) {
                Json out = {{"handle", hexOf(ev.handle)}, {"outcome", control::inviteOutcomeName(ev.outcome)}};
                if (ev.box) out["box"] = hexOf(*ev.box);   // verze 3
                return out;
            },
            [](const device::InviteCancelledReceived& ev) { return Json{{"handle", hexOf(ev.handle)}}; },
            [](const device::ContactRemoved& ev) { return Json{{"peer_user_id", ev.peer_user_id}}; },
            [](const device::GroupEdgesSynced& ev) {
                return Json{{"group_id", ev.group_id}, {"remove", ev.remove}};
            },
            [](const device::PairingSasReady& ev) {
                return Json{{"pairing_id", hexOf(ev.pairing_id)}, {"pairing_sas", ev.pairing_sas}, {"approver", ev.approver}};
            },
            [](const device::PairingCommitMismatch& ev) {
                return Json{{"pairing_id", hexOf(ev.pairing_id)}, {"new_device_id", hexOf(ev.new_device_id)}};
            },
            [](const device::PairingSignatureInvalid& ev) { return Json{{"pairing_id", hexOf(ev.pairing_id)}}; },
            [](const device::DeviceAddClaimedElsewhere& ev) {
                return Json{{"pairing_id", hexOf(ev.pairing_id)}, {"claimed_by_device_id", hexOf(ev.claimed_by_device_id)}};
            },
            [](const device::PushRegistered& ev) { return Json{{"platform", control::pushPlatformName(ev.platform)}}; },
            [](const device::PushUnregistered&) { return Json::object(); },
            [](const device::MailboxStored& ev) {
                return Json{{"item_id", hexOf(ev.item_id)}, {"target_device_id", hexOf(ev.target_device_id)},
                            {"expires_at", ev.expires_at}};
            },
            [](const device::MailboxFetched& ev) {
                Json items = Json::array();
                for (const control::MailboxItem& item : ev.items) {
                    items.push_back({{"item_id", hexOf(item.item_id)},
                                     {"from_device_id", hexOf(item.from_device_id)},
                                     {"box", hexOf(item.box)},
                                     {"stored_at", item.stored_at},
                                     {"expires_at", item.expires_at}});
                }
                return Json{{"items", std::move(items)}, {"more", ev.more}};
            },
            [](const device::MailboxAcked& ev) {
                Json ids = Json::array();
                for (const control::MailboxItemId& id : ev.item_ids) ids.push_back(hexOf(id));
                return Json{{"item_ids", std::move(ids)}};
            },
            [](const device::MailboxAvailable& ev) { return Json{{"pending_items", ev.pending_items}}; },
            [](const device::ContactAccountResetReceived& ev) { return Json{{"user_id", ev.user_id}}; },
        },
        event);
    value["event"] = device::eventName(event);
    return value;
}

Json statusJson(const device::DeviceStatus& status) {
    Json value = {{"directory", status.directory},
                  {"version", status.version},
                  {"device_id", hexOf(status.device_id)},
                  {"key_store", status.key_store},
                  {"settings",
                   {{"name", status.settings.name},
                    {"device_class", identity::deviceClassName(status.settings.device_class)},
                    {"role", control::deviceRoleName(status.settings.role)},
                    {"relay", status.settings.relay},
                    {"realm", status.settings.realm},
                    {"log.level", status.settings.log_level},
                    {"language", status.settings.language},
                    {"proxy", status.settings.proxy},
                    {"direct", status.settings.direct},
                    {"connection.user_disconnected", status.settings.user_disconnected}}},
                  {"proxy", status.proxy},
                  {"registration", profile::registrationStateName(status.registration)},
                  {"user_id", status.user_id},
                  {"device_list_version", status.device_list_version},
                  {"device_count", status.device_count},
                  {"service_pin", nullptr},
                  {"started", status.started},
                  {"link", c_api::linkPhaseName(status.link)},
                  {"connected", status.connected},
                  {"gateway_state", device::gatewayStateName(status.gateway_state)},
                  {"invisible", status.invisible},
                  {"attempt", status.attempt},
                  {"close_reason", c_api::closeReasonText(status.close_reason)},
                  {"pending", device::pendingOperationName(status.pending)},
                  {"pin_source", status.pin_source},
                  {"primary_pin_mismatch", status.primary_pin_mismatch},
                  {"dns_pin", status.dns_pin_status.has_value() ? Json(connection::dnsPinStatusName(*status.dns_pin_status))
                                                                : Json(nullptr)}};
    if (status.safety_code.has_value()) putCode(value, "safety_code", *status.safety_code);
    if (status.pairing_code.has_value()) putCode(value, "pairing_code", *status.pairing_code);
    value["pairing_qr"] = status.pairing_qr;
    value["pairing_sas"] = status.pairing_sas;
    value["pairing_id"] = status.pairing_id.has_value() ? Json(hexOf(*status.pairing_id)) : Json(nullptr);
    value["protocol_version"] = status.protocol_version;
    if (status.service_pin.has_value()) {
        Json pin = {{"relay", status.service_pin->relay}, {"service_key", hexOf(status.service_pin->service_key)}};
        putCode(pin, "fingerprint", status.service_pin->fingerprint);
        value["service_pin"] = std::move(pin);
    }
    return value;
}

Json sessionInfoJson(const device::Session& session) {
    const connection::SessionConnection::State state = session.state();
    return {{"session_id", hexOf(session.sessionId())},
            {"peer_device_id", hexOf(session.peerDeviceId())},
            {"peer_name", session.peerName()},
            {"application", session.application()},
            {"incoming", session.incoming()},
            {"path", session.path()},
            {"path_reason", session.pathReason()},
            {"path_detail", session.pathDetail()},
            {"state", c_api::sessionStateName(state.session)},
            {"bytes_sent", state.bytes_sent},
            {"bytes_received", state.bytes_received},
            {"stopped", state.stopped}};
}

Status giveSession(Result<std::unique_ptr<device::Session>> session, ap_device_session** out_session) {
    if (!session.ok()) return session.error();
    auto handle = std::make_unique<ap_device_session>();
    handle->session = session.take();
    c_api::registerWakeTarget(handle.get());
    *out_session = handle.release();
    return okStatus();
}

}  // namespace

// Vnitrni: JSON udalosti fasady pro testy (device_handles.h).
Json c_api::deviceEventJson(const device::Event& event) { return eventJson(event); }

extern "C" {

// ---- Zarizeni --------------------------------------------------------------------------------------

int32_t ap_device_open_with_keys(const uint8_t* options_json, size_t options_size,
                                 const ap_device_keys_callbacks* callbacks, ap_device** out_device) {
    return guardedCall([&]() -> Status {
        if (out_device == nullptr) return invalid("out_device is NULL");
        *out_device = nullptr;
        device::Device::Options options;
        options.log_to_profile = true;
        std::string key_store = "software";
        if (options_json == nullptr && options_size != 0) return invalid("options_json is NULL with non-zero size");
        if (options_json != nullptr && options_size != 0) {
            const Result<crypto::ByteView> bytes = c_api::viewOf(options_json, options_size);
            if (!bytes.ok()) return bytes.error();
            const Result<Json> parsed = c_api::parseObject(bytes.value(), "options");
            if (!parsed.ok()) return parsed.error();
            ObjectReader reader(parsed.value(), "options");
            options.directory = reader.textOr("profile", "");
            options.create = reader.booleanOr("create", true);
            options.default_realm = reader.textOr("default_realm", "");
            options.log_to_profile = reader.booleanOr("log", true);
            options.allow_phone_user_key = reader.booleanOr("allow_phone_user_key", false);
            options.require_pairing_commitment = reader.booleanOr("require_pairing_commitment", false);
            options.require_service_key_pin = reader.booleanOr("require_service_key_pin", false);
            options.invisible = reader.booleanOr("invisible", false);
            options.verify_dns_pin = reader.booleanOr("verify_dns_pin", false);
            key_store = reader.textOr("key_store", "software");
            crypto::X25519PublicKey primary_pin{};
            if (reader.optionalFixed("primary_service_key_pin", primary_pin)) {
                options.primary_service_key_pin = primary_pin;
            }
            if (const Json* secondary = reader.object("secondary_relay")) {
                ObjectReader sec_reader(*secondary, "secondary_relay");
                transport::RelayEndpoint endpoint;
                endpoint.host = sec_reader.text("relay");
                endpoint.service_key = sec_reader.fixed<32>("service_key");
                const Status sec_status = sec_reader.finish();
                if (!sec_status.ok()) return sec_status;
                options.secondary_relay = std::move(endpoint);
            }
            if (const Json* transport_options = reader.object("transport")) {
                const Status status = c_api::readTransport(*transport_options, options.transport);
                if (!status.ok()) return status;
            }
            if (const Json* reconnect = reader.object("reconnect")) {
                const Status status = c_api::readReconnect(*reconnect, options.reconnect);
                if (!status.ok()) return status;
            }
            if (const Json* applications = reader.array("client_role_applications")) {
                for (const Json& application : *applications) {
                    if (!application.is_string() || application.get_ref<const std::string&>().empty())
                        return invalid("client_role_applications must be non-empty texts");
                    options.client_role_applications.push_back(application.get<std::string>());
                }
            }
            if (const Json* versions = reader.array("protocol_versions")) {
                const Status versions_status = c_api::protocolVersionsFromJson(*versions, options.protocol_versions);
                if (!versions_status.ok()) return versions_status;
            }
            if (const Json* contact_apps = reader.array("contact_applications")) {
                for (const Json& application : *contact_apps) {
                    if (!application.is_string() || application.get_ref<const std::string&>().empty())
                        return invalid("contact_applications must be non-empty texts");
                    options.contact_applications.push_back(application.get<std::string>());
                }
            }
            const Status status = reader.finish();
            if (!status.ok()) return status;
        }
        std::function<void()> arm_external_keys;
        if (key_store == "platform") {
            // Doplnek S19 bod 17: klice v ulozisti OS (znacka ve slozce profilu).
            if (callbacks != nullptr) return invalid("key_store \"platform\" cannot be combined with callbacks");
            if (options.directory.empty()) return invalid("key_store \"platform\" needs an explicit \"profile\" folder");
            Result<c_api::PlatformKeysOpened> platform_keys =
                c_api::openPlatformDeviceKeys(c_api::kDevicePlatformKeyService, "", options.directory, true, true);
            if (!platform_keys.ok()) return platform_keys.error();
            options.external_key_store_name = platform_keys.value().store_kind;
            options.device_keys = std::move(platform_keys.value().keys);
        } else if (key_store != "software") {
            return invalid("key_store must be \"software\" or \"platform\"");
        }
        if (callbacks != nullptr) {
            std::string store_name;
            auto external_keys = c_api::makeCallbackDeviceKeys(callbacks, store_name, arm_external_keys);
            if (!external_keys.ok()) return external_keys.error();
            options.device_keys = external_keys.take();
            options.external_key_store_name = std::move(store_name);
        }
        Result<std::unique_ptr<device::Device>> opened = device::Device::open(std::move(options));
        if (!opened.ok()) return opened.error();
        auto handle = std::make_unique<ap_device>();
        handle->device = opened.take();
        if (arm_external_keys) arm_external_keys();
        *out_device = handle.release();
        return okStatus();
    });
}

int32_t ap_device_open(const uint8_t* options_json, size_t options_size, ap_device** out_device) {
    return ap_device_open_with_keys(options_json, options_size, nullptr, out_device);
}

int32_t ap_device_set_primary_pin(ap_device* device, const uint8_t* service_key, size_t size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (service_key == nullptr && size == 0) {
            return target.setPrimaryServiceKeyPin(std::nullopt);
        }
        const auto pin = fixedArray<32>(service_key, size, "service_key");
        if (!pin.ok()) return pin.error();
        return target.setPrimaryServiceKeyPin(pin.value());
    });
}

int32_t ap_device_set_secondary_relay(ap_device* device, const char* relay, const uint8_t* service_key, size_t size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (relay == nullptr) {
            if (service_key != nullptr || size != 0) {
                return invalid("service_key must be NULL with size 0 when clearing secondary relay");
            }
            return target.setSecondaryRelay(std::nullopt);
        }
        const auto key = fixedArray<32>(service_key, size, "service_key");
        if (!key.ok()) return key.error();
        transport::RelayEndpoint endpoint;
        endpoint.host = relay;
        endpoint.service_key = key.value();
        return target.setSecondaryRelay(std::move(endpoint));
    });
}

int32_t ap_device_set_invisible(ap_device* device, int32_t invisible) {
    return onDevice(device, [&](device::Device& target) -> Status {
        target.setInvisible(invisible != 0);
        return okStatus();
    });
}

int32_t ap_device_set_contact_peers(ap_device* device, const uint8_t* peers_json, size_t peers_size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const Result<crypto::ByteView> bytes = c_api::viewOf(peers_json, peers_size);
        if (!bytes.ok()) return bytes.error();
        const Json parsed = Json::parse(bytes.value().begin(), bytes.value().end(), nullptr, false);
        if (parsed.is_discarded() || !parsed.is_array()) return invalid("peers_json is not a JSON array");
        std::vector<device::ContactPeer> peers;
        peers.reserve(parsed.size());
        for (const Json& elem : parsed) {
            ObjectReader reader(elem, "contact_peer");
            device::ContactPeer peer;
            peer.device_id = reader.fixed<32>("device_id");
            peer.signing_public_key = reader.fixed<65>("signing_key");
            crypto::P256PublicKey ka_key{};
            if (reader.optionalFixed("key_agreement_key", ka_key)) peer.key_agreement_public_key = ka_key;
            crypto::P256Signature ka_signature{};
            if (reader.optionalFixed("key_agreement_signature", ka_signature)) peer.key_agreement_signature = ka_signature;
            peer.realm = reader.textOr("realm", "");       // od 10800: ucet kontaktu pro ap-ka/2
            peer.user_id = reader.textOr("user_id", "");
            peer.user_fp = reader.fixed<32>("user_fp");
            const Status status = reader.finish();
            if (!status.ok()) return status;
            peers.push_back(std::move(peer));
        }
        target.setContactPeers(std::move(peers));
        return okStatus();
    });
}

int32_t ap_device_delete_hardware_keys(ap_device* device) {
    return onDevice(device, [](device::Device& target) { return target.deleteHardwareKeys(); });
}

void ap_device_free(ap_device* device) {
    if (device == nullptr) return;
    {
        // Zavisle objekty (rozsireni C API) zavrit drive, nez zarizeni zanikne: pak uz na nej nesahnou.
        const std::lock_guard<std::mutex> lock(device->link->mutex);
        device->link->alive = false;
        for (auto& [token, close] : device->link->closers) {
            if (close) close();
        }
        device->link->closers.clear();
    }
    delete device;
}


int32_t ap_device_status(const ap_device* device, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return onDevice(device, [&](device::Device& target) { return c_api::giveJson(out_json, statusJson(target.status())); });
}

int32_t ap_device_self_user_key(const ap_device* device, ap_buffer* out_key) {
    c_api::resetBuffer(out_key);
    return onDevice(device, [&](device::Device& target) -> Status {
        if (out_key == nullptr) return invalid("out_key is NULL");
        const Result<crypto::P256PublicKey> key = target.selfUserKey();
        if (!key.ok()) return key.error();
        return c_api::giveBytes(out_key, crypto::ByteView(key.value()));
    });
}

int32_t ap_device_signed_device_list(const ap_device* device, ap_buffer* out_list) {
    c_api::resetBuffer(out_list);
    return onDevice(device, [&](device::Device& target) -> Status {
        if (out_list == nullptr) return invalid("out_list is NULL");
        const Result<std::vector<uint8_t>> list = target.signedDeviceList();
        if (!list.ok()) return list.error();
        return c_api::giveBytes(out_list, crypto::ByteView(list.value()));
    });
}

int32_t ap_device_profile_created(const ap_device* device, int32_t* out_created) {
    if (out_created != nullptr) *out_created = 0;
    return onDevice(device, [&](device::Device& target) -> Status {
        if (out_created == nullptr) return invalid("out_created is NULL");
        *out_created = target.profileCreated() ? 1 : 0;
        return okStatus();
    });
}

int32_t ap_device_set_setting(ap_device* device, const char* key, const char* value) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (key == nullptr || value == nullptr) return invalid("key and value are required");
        return target.setSetting(key, value);
    });
}

int32_t ap_device_connect(ap_device* device) {
    return onDevice(device, [](device::Device& target) { return target.connect(); });
}

int32_t ap_device_wait_connected(ap_device* device, int32_t timeout_ms) {
    return onDevice(device, [&](device::Device& target) { return target.waitConnected(timeout_ms); });
}

int32_t ap_device_disconnect(ap_device* device) {
    return onDevice(device, [](device::Device& target) {
        target.disconnect();
        return okStatus();
    });
}

int32_t ap_device_reconnect_now(ap_device* device) {
    return onDevice(device, [](device::Device& target) {
        target.reconnectNow();
        return okStatus();
    });
}

int32_t ap_device_wait_events(ap_device* device, int32_t timeout_ms, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return onDevice(device, [&](device::Device& target) -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        Json events = Json::array();
        for (const device::Event& event : target.waitEvents(timeout_ms)) events.push_back(eventJson(event));
        return c_api::giveJson(out_json, events);
    });
}

int32_t ap_device_register_account(ap_device* device, const char* email) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (email == nullptr) return invalid("email is NULL");
        return target.registerAccount(email);
    });
}

int32_t ap_device_complete_registration(ap_device* device, const char* totp_code) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (totp_code == nullptr) return invalid("totp_code is NULL");
        return target.completeRegistration(totp_code);
    });
}

int32_t ap_device_cancel_registration(ap_device* device) {
    return onDevice(device, [](device::Device& target) { return target.cancelRegistration(); });
}

int32_t ap_device_request_device_add(ap_device* device, const char* email) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (email == nullptr) return invalid("email is NULL");
        return target.requestDeviceAdd(email);
    });
}

int32_t ap_device_confirm_device_add(ap_device* device, const char* totp_code) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (totp_code == nullptr) return invalid("totp_code is NULL");
        return target.confirmDeviceAdd(totp_code);
    });
}

int32_t ap_device_confirm_pairing_code(ap_device* device) {
    return onDevice(device, [](device::Device& target) { return target.confirmPairingCode(); });
}

int32_t ap_device_discard_device_add(ap_device* device) {
    return onDevice(device, [](device::Device& target) { return target.discardDeviceAdd(); });
}

int32_t ap_device_pending_requests(const ap_device* device, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return onDevice(device, [&](device::Device& target) {
        Json requests = Json::array();
        for (const device::PendingRequest& request : target.pendingRequests()) requests.push_back(requestJson(request));
        return c_api::giveJson(out_json, requests);
    });
}

int32_t ap_device_approve_device_add(ap_device* device, const uint8_t* pairing_id, size_t size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const Result<control::Id16> id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return target.approveDeviceAdd(id.value());
    });
}

int32_t ap_device_reject_device_add(ap_device* device, const uint8_t* pairing_id, size_t size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const Result<control::Id16> id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return target.rejectDeviceAdd(id.value());
    });
}

int32_t ap_device_devices(const ap_device* device, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return onDevice(device, [&](device::Device& target) {
        Json devices = Json::array();
        for (const device::DeviceRecord& record : target.devices()) {
            Json value = {{"device_id", hexOf(record.device_id)},
                          {"name", record.name},
                          {"device_class", identity::deviceClassName(record.device_class)},
                          {"added_at", record.added_at},
                          {"this_device", record.this_device},
                          {"status_known", record.status_known},
                          {"online", record.online},
                          {"signing_key", hexOf(record.signing_key)},
                          {"key_agreement_key", hexOf(record.key_agreement_key)},
                          {"key_agreement_signature", hexOf(record.key_agreement_signature)}};
            if (record.status_known) {
                value["device_info"] = c_api::deviceInfoJson(record.info);
                Json addresses = Json::array();
                for (const control::RecentAddress& address : record.recent_addresses) {
                    addresses.push_back({{"address", address.address}, {"seen_at", address.seen_at}});
                }
                value["recent_addresses"] = std::move(addresses);
            }
            devices.push_back(std::move(value));
        }
        return c_api::giveJson(out_json, devices);
    });
}

int32_t ap_device_rename(ap_device* device, const uint8_t* device_id, size_t size, const char* name) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const Result<control::DeviceId> id = fixedArray<32>(device_id, size, "device_id");
        if (!id.ok()) return id.error();
        if (name == nullptr) return invalid("name is NULL");
        return target.rename(id.value(), name);
    });
}

int32_t ap_device_set_own_device_name(ap_device* device, const char* name) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (name == nullptr) return invalid("name is NULL");
        return target.setOwnDeviceName(name);
    });
}

int32_t ap_device_revoke(ap_device* device, const uint8_t* device_id, size_t size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const Result<control::DeviceId> id = fixedArray<32>(device_id, size, "device_id");
        if (!id.ok()) return id.error();
        return target.revoke(id.value());
    });
}

int32_t ap_device_reset_account(ap_device* device) {
    return onDevice(device, [](device::Device& target) { return target.resetAccount(); });
}

int32_t ap_device_forget_service_key(ap_device* device) {
    return onDevice(device, [](device::Device& target) { return target.forgetServiceKey(); });
}

// ---- Relace ----------------------------------------------------------------------------------------

int32_t ap_device_connect_to(ap_device* device, const uint8_t* device_id, size_t size, const char* application,
                                int32_t timeout_ms, ap_device_session** out_session) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (out_session == nullptr) return invalid("out_session is NULL");
        *out_session = nullptr;
        const Result<control::DeviceId> id = fixedArray<32>(device_id, size, "device_id");
        if (!id.ok()) return id.error();
        if (application == nullptr) return invalid("application is NULL");
        return giveSession(target.connectTo(id.value(), application, timeout_ms), out_session);
    });
}

int32_t ap_device_connect_to_failure(ap_device* device, const uint8_t* device_id, size_t size, const char* application,
                                     int32_t timeout_ms, ap_device_session** out_session, int32_t* out_failure) {
    if (out_failure != nullptr) *out_failure = static_cast<int32_t>(device::ConnectFailure::Other);
    return onDevice(device, [&](device::Device& target) -> Status {
        if (out_session == nullptr || out_failure == nullptr) return invalid("out_session or out_failure is NULL");
        *out_session = nullptr;
        *out_failure = static_cast<int32_t>(device::ConnectFailure::Invalid);
        const Result<control::DeviceId> id = fixedArray<32>(device_id, size, "device_id");
        if (!id.ok()) return id.error();
        if (application == nullptr) return invalid("application is NULL");
        device::ConnectFailure failure = device::ConnectFailure::None;
        Result<std::unique_ptr<device::Session>> session = target.connectTo(id.value(), application, timeout_ms, failure);
        *out_failure = static_cast<int32_t>(failure);
        return giveSession(std::move(session), out_session);
    });
}

int32_t ap_device_connect_to_retry_after(ap_device* device, const uint8_t* device_id, size_t size, const char* application,
                                         int32_t timeout_ms, ap_device_session** out_session, int32_t* out_failure,
                                         uint32_t* out_retry_after) {
    if (out_failure != nullptr) *out_failure = static_cast<int32_t>(device::ConnectFailure::Other);
    if (out_retry_after != nullptr) *out_retry_after = 0;
    return onDevice(device, [&](device::Device& target) -> Status {
        if (out_session == nullptr || out_failure == nullptr || out_retry_after == nullptr) {
            return invalid("out_session, out_failure or out_retry_after is NULL");
        }
        *out_session = nullptr;
        *out_failure = static_cast<int32_t>(device::ConnectFailure::Invalid);
        const Result<control::DeviceId> id = fixedArray<32>(device_id, size, "device_id");
        if (!id.ok()) return id.error();
        if (application == nullptr) return invalid("application is NULL");
        device::ConnectFailure failure = device::ConnectFailure::None;
        uint32_t               retry_after = 0;
        Result<std::unique_ptr<device::Session>> session =
            target.connectTo(id.value(), application, timeout_ms, failure, retry_after);
        *out_failure = static_cast<int32_t>(failure);
        *out_retry_after = retry_after;
        return giveSession(std::move(session), out_session);
    });
}

const char* ap_connect_failure_name(int32_t failure) {
    if (failure < 0 || failure > static_cast<int32_t>(device::ConnectFailure::Other)) return "";
    return device::connectFailureName(static_cast<device::ConnectFailure>(failure));
}

int32_t ap_device_confirm_pairing_sas(ap_device* device, const uint8_t* pairing_id, size_t size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const Result<control::Id16> id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return target.confirmPairingSas(id.value());
    });
}

int32_t ap_device_claim_device_add(ap_device* device, const uint8_t* pairing_id, size_t size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const Result<control::Id16> id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return target.claimDeviceAdd(id.value());
    });
}

int32_t ap_device_verify_pairing_qr(ap_device* device, const uint8_t* pairing_id, size_t size, const char* qr_text) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (qr_text == nullptr) return invalid("qr_text is NULL");
        const Result<control::Id16> id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return target.verifyPairingQr(id.value(), qr_text);
    });
}

int32_t ap_device_register_push(ap_device* device, const char* platform, const char* token) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const Result<control::PushPlatform> parsed = c_api::pushPlatformArg(platform);
        if (!parsed.ok()) return parsed.error();
        if (token == nullptr) return invalid("token is NULL");
        return target.registerPush(parsed.value(), token);
    });
}

int32_t ap_device_unregister_push(ap_device* device) {
    return onDevice(device, [](device::Device& target) { return target.unregisterPush(); });
}

int32_t ap_device_mailbox_put(ap_device* device, const uint8_t* target_device_id, size_t target_size, const uint8_t* box,
                              size_t box_size, uint32_t expires_in) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const Result<control::DeviceId> id = fixedArray<32>(target_device_id, target_size, "target_device_id");
        if (!id.ok()) return id.error();
        const Result<crypto::ByteView> bytes = c_api::viewOf(box, box_size);
        if (!bytes.ok()) return bytes.error();
        return target.putMailbox(id.value(), bytes.value(), expires_in);
    });
}

int32_t ap_device_seal_to_device(const ap_device* device, const uint8_t* target_device_id, size_t target_size,
                                 const uint8_t* plaintext, size_t plaintext_size, const uint8_t* associated_data,
                                 size_t associated_data_size, ap_buffer* out_sealed) {
    c_api::resetBuffer(out_sealed);
    return onDevice(device, [&](device::Device& target) -> Status {
        if (out_sealed == nullptr) return invalid("out_sealed is NULL");
        const Result<control::DeviceId> id = fixedArray<32>(target_device_id, target_size, "target_device_id");
        if (!id.ok()) return id.error();
        const Result<crypto::ByteView> data = c_api::viewOf(plaintext, plaintext_size);
        if (!data.ok()) return data.error();
        const Result<crypto::ByteView> aad = c_api::viewOf(associated_data, associated_data_size);
        if (!aad.ok()) return aad.error();
        const Result<std::vector<uint8_t>> sealed = target.sealToDevice(id.value(), data.value(), aad.value());
        if (!sealed.ok()) return sealed.error();
        return c_api::giveBytes(out_sealed, crypto::ByteView(sealed.value()));
    });
}

int32_t ap_device_open_from_device(const ap_device* device, const uint8_t* sealed, size_t sealed_size,
                                   const uint8_t* associated_data, size_t associated_data_size, ap_buffer* out_plaintext) {
    c_api::resetBuffer(out_plaintext);
    return onDevice(device, [&](device::Device& target) -> Status {
        if (out_plaintext == nullptr) return invalid("out_plaintext is NULL");
        const Result<crypto::ByteView> input = c_api::viewOf(sealed, sealed_size);
        if (!input.ok()) return input.error();
        const Result<crypto::ByteView> aad = c_api::viewOf(associated_data, associated_data_size);
        if (!aad.ok()) return aad.error();
        const Result<crypto::SecretBytes> opened = target.openFromDevice(input.value(), aad.value());
        if (!opened.ok()) return opened.error();
        return c_api::giveBytes(out_plaintext, opened.value().view());
    });
}

int32_t ap_device_mailbox_fetch(ap_device* device, uint32_t max_items) {
    return onDevice(device, [&](device::Device& target) { return target.fetchMailbox(max_items); });
}

int32_t ap_device_mailbox_ack(ap_device* device, const uint8_t* item_ids, size_t size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const Result<std::vector<control::MailboxItemId>> ids = c_api::mailboxItemIds(item_ids, size);
        if (!ids.ok()) return ids.error();
        return target.ackMailbox(ids.value());
    });
}

int32_t ap_device_accept_incoming(ap_device* device, const uint8_t* session_id, size_t size,
                                     ap_device_session** out_session) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (out_session == nullptr) return invalid("out_session is NULL");
        *out_session = nullptr;
        const Result<control::Id16> id = fixedArray<16>(session_id, size, "session_id");
        if (!id.ok()) return id.error();
        return giveSession(target.acceptIncoming(id.value()), out_session);
    });
}

int32_t ap_device_reject_incoming(ap_device* device, const uint8_t* session_id, size_t size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const Result<control::Id16> id = fixedArray<16>(session_id, size, "session_id");
        if (!id.ok()) return id.error();
        return target.rejectIncoming(id.value());
    });
}

int32_t ap_device_pending_incoming(const ap_device* device, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return onDevice(device, [&](device::Device& target) {
        Json incoming = Json::array();
        for (const device::IncomingSession& request : target.pendingIncoming()) incoming.push_back(incomingJson(request));
        return c_api::giveJson(out_json, incoming);
    });
}

int32_t ap_device_sessions(const ap_device* device, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return onDevice(device, [&](device::Device& target) {
        Json sessions = Json::array();
        for (const device::SessionInfo& info : target.sessions()) {
            sessions.push_back({{"session_id", hexOf(info.session_id)},
                                {"peer_device_id", hexOf(info.peer_device_id)},
                                {"peer_name", info.peer_name},
                                {"application", info.application},
                                {"incoming", info.incoming},
                                {"path", info.path},
                                {"path_reason", info.path_reason},
                                {"path_detail", info.path_detail},
                                {"opened_at_ms", info.opened_at_ms},
                                {"bytes_sent", info.bytes_sent},
                                {"bytes_received", info.bytes_received}});
        }
        return c_api::giveJson(out_json, sessions);
    });
}

void ap_device_session_free(ap_device_session* session) {
    if (session == nullptr) return;
    c_api::unregisterWakeTarget(session);   // od ted wake handle nevidi (a rozbehnute dobehlo)
    delete session;
}

int32_t ap_device_session_wait_open(ap_device_session* session, int32_t timeout_ms) {
    return onSession(session, [&](device::Session& target) { return target.waitOpen(timeout_ms); });
}

int32_t ap_device_session_send(ap_device_session* session, const uint8_t* data, size_t size) {
    return onSession(session, [&](device::Session& target) -> Status {
        const Result<crypto::ByteView> bytes = c_api::viewOf(data, size);
        if (!bytes.ok()) return bytes.error();
        return target.send(bytes.value());
    });
}

int32_t ap_device_session_receive(ap_device_session* session, int32_t timeout_ms, ap_buffer* out_info_json,
                                     ap_buffer* out_data) {
    c_api::resetBuffer(out_info_json);
    c_api::resetBuffer(out_data);
    return onSession(session, [&](device::Session& target) -> Status {
        if (out_info_json == nullptr || out_data == nullptr) return invalid("output buffer is NULL");
        const device::Session::Received received = target.receive(timeout_ms);
        const Status info = c_api::giveJson(out_info_json, Json{{"closed", received.closed},
                                                                {"clean", received.clean},
                                                                {"reason", c_api::closeReasonText(received.reason)},
                                                                {"failure", received.failure},
                                                                {"woken", received.woken}});
        if (!info.ok()) return info;
        const Status data = c_api::giveBytes(out_data, received.data);
        if (!data.ok()) ap_buffer_free(out_info_json);
        return data;
    });
}

int32_t ap_device_session_state(const ap_device_session* session, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return onSession(session, [&](device::Session& target) { return c_api::giveJson(out_json, sessionInfoJson(target)); });
}

int32_t ap_device_session_close(ap_device_session* session) {
    return onSession(session, [](device::Session& target) {
        target.close();
        return okStatus();
    });
}

int32_t ap_device_session_wake(ap_device_session* session) {
    return c_api::guardedCall([&]() -> Status {
        if (session == nullptr) return invalid("session is NULL");
        // Soubezne s ap_device_session_free: handle se cte jen pod zamkem registru zivych relaci.
        if (!c_api::wakeIfLive(session, [session] { session->session->wake(); })) return invalid("session was freed");
        return okStatus();
    });
}

int32_t ap_device_invite_create(ap_device* device, const uint8_t* handle, size_t handle_size,
                                const uint8_t* box, size_t box_size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const auto h = fixedArray<8>(handle, handle_size, "handle");
        if (!h.ok()) return h.error();
        const Result<crypto::ByteView> b = c_api::viewOf(box, box_size);
        if (!b.ok()) return b.error();
        return target.createInvite(h.value(), b.value());
    });
}

int32_t ap_device_invite_cancel(ap_device* device, const uint8_t* handle, size_t handle_size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const auto h = fixedArray<8>(handle, handle_size, "handle");
        if (!h.ok()) return h.error();
        return target.cancelInvite(h.value());
    });
}

int32_t ap_device_invite_fetch(ap_device* device, const uint8_t* handle, size_t handle_size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const auto h = fixedArray<8>(handle, handle_size, "handle");
        if (!h.ok()) return h.error();
        return target.fetchInvite(h.value());
    });
}

int32_t ap_device_invite_accept(ap_device* device, const uint8_t* handle, size_t handle_size,
                                const uint8_t* box, size_t box_size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const auto h = fixedArray<8>(handle, handle_size, "handle");
        if (!h.ok()) return h.error();
        const Result<crypto::ByteView> b = c_api::viewOf(box, box_size);
        if (!b.ok()) return b.error();
        return target.acceptInvite(h.value(), b.value());
    });
}

int32_t ap_device_invite_done(ap_device* device, const uint8_t* handle, size_t handle_size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const auto h = fixedArray<8>(handle, handle_size, "handle");
        if (!h.ok()) return h.error();
        return target.completeInvite(h.value());
    });
}

int32_t ap_device_invite_done_box(ap_device* device, const uint8_t* handle, size_t handle_size, const uint8_t* box,
                                  size_t box_size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const auto h = fixedArray<8>(handle, handle_size, "handle");
        if (!h.ok()) return h.error();
        if (box == nullptr || box_size == 0 || box_size > control::kInviteResultBoxMaxBytes) {
            return makeError(ErrorCode::InvalidArgument, "box must be 1..256 bytes");
        }
        const Result<crypto::ByteView> b = c_api::viewOf(box, box_size);
        if (!b.ok()) return b.error();
        return target.completeInvite(h.value(), b.value());
    });
}

int32_t ap_device_invite_reject(ap_device* device, const uint8_t* handle, size_t handle_size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const auto h = fixedArray<8>(handle, handle_size, "handle");
        if (!h.ok()) return h.error();
        return target.rejectInvite(h.value());
    });
}

int32_t ap_device_invite_status(ap_device* device, const uint8_t* handle, size_t handle_size) {
    return onDevice(device, [&](device::Device& target) -> Status {
        const auto h = fixedArray<8>(handle, handle_size, "handle");
        if (!h.ok()) return h.error();
        return target.queryInviteStatus(h.value());
    });
}

int32_t ap_device_contact_remove(ap_device* device, const char* peer_user_id) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (peer_user_id == nullptr) return invalid("peer_user_id is NULL");
        return target.removeContact(peer_user_id);
    });
}

int32_t ap_device_group_edges_sync(ap_device* device, const char* group_id, const uint8_t* members_json,
                                   size_t members_size, int32_t remove) {
    return onDevice(device, [&](device::Device& target) -> Status {
        if (group_id == nullptr) return invalid("group_id is NULL");
        std::vector<std::string> members;
        if (members_json == nullptr && members_size == 0) {
            if (remove == 0) return invalid("members_json is required when remove is 0");
        } else {
            const Result<crypto::ByteView> bytes = c_api::viewOf(members_json, members_size);
            if (!bytes.ok()) return bytes.error();
            const Json parsed = Json::parse(bytes.value().begin(), bytes.value().end(), nullptr, false);
            if (parsed.is_discarded() || !parsed.is_array()) return invalid("members_json is not a JSON array");
            members.reserve(parsed.size());
            for (const Json& elem : parsed) {
                if (!elem.is_string()) return invalid("members_json items must be user_id strings");
                members.push_back(elem.get<std::string>());
            }
        }
        return target.syncGroupEdges(group_id, members, remove != 0);
    });
}

}  // extern "C"

namespace ithaca::ap::c_extension {

device::Device* deviceOf(ap_device* device) noexcept { return device == nullptr ? nullptr : device->device.get(); }

std::shared_ptr<DeviceLink> linkOf(ap_device* device) noexcept { return device == nullptr ? nullptr : device->link; }

int32_t finishCall(const Status& status) { return c_api::finishCall(status); }
Status giveBytes(ap_buffer* out, const uint8_t* data, size_t size) {
    const Result<crypto::ByteView> bytes = c_api::viewOf(data, size);
    if (!bytes.ok()) return bytes.error();
    return c_api::giveBytes(out, bytes.value());
}
Status  giveText(ap_buffer* out, std::string_view text) { return c_api::giveText(out, text); }
Status  giveJson(ap_buffer* out, const Json& value) { return c_api::giveJson(out, value); }
void    resetBuffer(ap_buffer* out) noexcept { c_api::resetBuffer(out); }

Result<std::shared_ptr<crypto::DeviceKeys>> makeCallbackDeviceKeys(const ap_device_keys_callbacks* callbacks,
                                                                   std::string& out_key_store_name,
                                                                   std::function<void()>& out_arm) {
    return crypto::makeCallbackDeviceKeys(callbacks, out_key_store_name, out_arm);
}

}  // namespace ithaca::ap::c_extension
