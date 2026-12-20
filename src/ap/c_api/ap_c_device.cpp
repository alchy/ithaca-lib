// @component ap_c
// @purpose   C API fasady L6: zarizeni nad profilem na disku (ap_device_*) a jeho relace (ap_device_session_*) jako nepruhledne objekty; stav, seznamy a udalosti jako JSON.
// @depends   ap_device, ap_identity, ap_secure
// @thread    any
//
// Funkce smi volat libovolne vlakno; cekaci funkce (wait_connected, wait_events, connect_to,
// session_wait_open, session_receive) blokuji nejdele zadany cas. Log pise fasada do souboru
// <profil>/ap.log (volba "log"); pres API zadny log nejde.
#include <ithaca/ap/ap_c.h>

#include "c_api_support.h"
#include "device_handles.h"
#include "json_values.h"

#include <ithaca/ap/device/device.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/fingerprint.h>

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
            [](const device::DeviceAddStarted& started) { return Json{{"expires_at", started.expires_at}}; },
            [](const device::PairingCodeReady& ready) {
                Json out = Json::object();
                putCode(out, "pairing_code", ready.pairing_code);
                return out;
            },
            [](const device::DeviceAddCompleted& completed) {
                Json out = {{"user_id", completed.user_id}};
                putCode(out, "safety_code", completed.safety_code);
                return out;
            },
            [](const device::DeviceAddEnded& ended) { return Json{{"reason", ended.reason}}; },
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
                return value;
            },
            [](const device::StorageFailed& failed) { return Json{{"what", failed.what}, {"detail", failed.detail}}; },
            [](const device::InviteCreated& ev) {
                return Json{{"handle", hexOf(ev.handle)}, {"expires_in", ev.expires_in}};
            },
            [](const device::InviteCancelCompleted& ev) { return Json{{"handle", hexOf(ev.handle)}}; },
            [](const device::InviteFetched& ev) {
                return Json{{"handle", hexOf(ev.handle)}, {"box", hexOf(ev.box)}, {"expires_in", ev.expires_in}};
            },
            [](const device::InviteAccepted& ev) {
                return Json{{"handle", hexOf(ev.handle)}, {"expires_in", ev.expires_in}};
            },
            [](const device::InviteCompleted& ev) { return Json{{"handle", hexOf(ev.handle)}}; },
            [](const device::InviteRejected& ev) { return Json{{"handle", hexOf(ev.handle)}}; },
            [](const device::InviteStatusReceived& ev) {
                Json out = {{"handle", hexOf(ev.handle)}, {"outcome", control::inviteOutcomeName(ev.outcome)}};
                if (ev.outcome == control::InviteOutcome::Pending) out["expires_in"] = ev.expires_in;
                return out;
            },
            [](const device::InviteRequestReceived& ev) {
                return Json{{"handle", hexOf(ev.handle)}, {"box", hexOf(ev.box)}, {"expires_in", ev.expires_in}};
            },
            [](const device::InviteResultReceived& ev) {
                return Json{{"handle", hexOf(ev.handle)}, {"outcome", control::inviteOutcomeName(ev.outcome)}};
            },
            [](const device::InviteCancelledReceived& ev) { return Json{{"handle", hexOf(ev.handle)}}; },
            [](const device::ContactRemoved& ev) { return Json{{"peer_user_id", ev.peer_user_id}}; },
            [](const device::GroupEdgesSynced& ev) {
                return Json{{"group_id", ev.group_id}, {"remove", ev.remove}};
            },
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
                    {"direct", status.settings.direct}}},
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
                  {"active_relay", transport::relayRoleName(status.active_relay)},
                  {"primary_pin_mismatch", status.primary_pin_mismatch},
                  {"invisible", status.invisible},
                  {"attempt", status.attempt},
                  {"close_reason", c_api::closeReasonText(status.close_reason)},
                  {"pending", device::pendingOperationName(status.pending)},
                  {"pin_source", status.pin_source}};
    Json steps = Json::array();
    for (const device::OnboardingStep& step : status.onboarding_steps) {
        steps.push_back({{"id", step.id},
                         {"state", device::onboardingStepStateName(step.state)},
                         {"detail", step.detail}});
    }
    value["onboarding_steps"] = std::move(steps);
    if (status.safety_code.has_value()) putCode(value, "safety_code", *status.safety_code);
    if (status.pairing_code.has_value()) putCode(value, "pairing_code", *status.pairing_code);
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
    *out_session = handle.release();
    return okStatus();
}

}  // namespace

extern "C" {

// ---- Zarizeni --------------------------------------------------------------------------------------

int32_t ap_device_open_with_keys(const uint8_t* options_json, size_t options_size,
                                 const ap_device_keys_callbacks* callbacks, ap_device** out_device) {
    return guardedCall([&]() -> Status {
        if (out_device == nullptr) return invalid("out_device is NULL");
        *out_device = nullptr;
        device::Device::Options options;
        options.log_to_profile = true;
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
            options.require_service_key_pin = reader.booleanOr("require_service_key_pin", true);
            options.allow_unverified_tofu = reader.booleanOr("allow_unverified_tofu", false);
            options.invisible = reader.booleanOr("invisible", false);
            crypto::X25519PublicKey primary_pin{};
            if (reader.optionalFixed("primary_service_key_pin", primary_pin)) {
                options.primary_service_key_pin = primary_pin;
            }
            if (const Json* secondary = reader.object("secondary_relay")) {
                ObjectReader sec_reader(*secondary, "secondary_relay");
                transport::RelayEndpoint endpoint;
                endpoint.host = sec_reader.text("relay");
                const std::vector<uint8_t> sec_key_bytes = sec_reader.bytesOr("service_key");
                if (!sec_key_bytes.empty()) {
                    if (sec_key_bytes.size() != 32) {
                        sec_reader.fail("service_key has a wrong length");
                    } else {
                        crypto::X25519PublicKey sec_key{};
                        std::memcpy(sec_key.data(), sec_key_bytes.data(), 32);
                        endpoint.service_key = sec_key;
                    }
                }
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
        std::function<void()> shutdown_external_keys;
        if (callbacks != nullptr) {
            std::string store_name;
            auto external_keys =
                c_api::makeCallbackDeviceKeys(callbacks, store_name, arm_external_keys, shutdown_external_keys);
            if (!external_keys.ok()) return external_keys.error();
            options.device_keys = external_keys.take();
            options.external_key_store_name = std::move(store_name);
        }
        Result<std::unique_ptr<device::Device>> opened = device::Device::open(std::move(options));
        if (!opened.ok()) return opened.error();
        auto handle = std::make_unique<ap_device>();
        handle->device = opened.take();
        handle->shutdown_external_keys = std::move(shutdown_external_keys);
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
        transport::RelayEndpoint endpoint;
        endpoint.host = relay;
        if (service_key == nullptr && size == 0) {
            endpoint.service_key = std::nullopt;
        } else {
            const auto key = fixedArray<32>(service_key, size, "service_key");
            if (!key.ok()) return key.error();
            endpoint.service_key = key.value();
        }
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
            peer.user_fp = reader.fixed<32>("user_fp");
            peer.user_id = reader.textOr("user_id", "");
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
    device->device.reset();
    if (device->shutdown_external_keys) {
        device->shutdown_external_keys();
    }
    delete device;
}


int32_t ap_device_status(const ap_device* device, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return onDevice(device, [&](device::Device& target) { return c_api::giveJson(out_json, statusJson(target.status())); });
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
    return onDevice(device, [&](device::Device& target) {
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
                          {"online", record.online}};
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

void ap_device_session_free(ap_device_session* session) { delete session; }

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
                                                                {"failure", received.failure}});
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

}  // namespace ithaca::ap::c_extension
