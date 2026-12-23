// @component ap_c
// @purpose   C API nad siti: dotaz compat, ridici spojeni (ControlConnection) a relace nad datovou nohou (SessionConnection) jako nepruhledne objekty s frontou udalosti a logu.
// @depends   ap_transport, ap_connection
// @thread    any
//
// Kazdy objekt ma vlastni vlakno spojeni (uvnitr knihovny). Funkce smi volat libovolne vlakno;
// cekaci funkce (ap_connection_wait_events, ap_session_connection_wait) blokuji nejdele
// zadany cas. Log: vlakno spojeni pise do fronty objektu (c_api::ThreadLog) s casem systemu.
#include <ithaca/ap/ap_c.h>

#include "c_api_support.h"
#include "json_values.h"

#include <ithaca/ap/connection/compat.h>
#include <ithaca/ap/connection/control_connection.h>
#include <ithaca/ap/connection/session_connection.h>
#include <ithaca/ap/transport/relay_address.h>

#include <algorithm>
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

struct ap_connection {
    c_api::ThreadLog                               log;
    std::unique_ptr<connection::ControlConnection> connection;   // posledni clen: zanika prvni (vlakno pise do log)
};

struct ap_session_connection {
    c_api::ThreadLog                               log;
    std::unique_ptr<connection::SessionConnection> session;
};

namespace {

Error invalid(const char* message) { return makeError(ErrorCode::InvalidArgument, message); }

int limitedInt(uint64_t value) { return static_cast<int>(std::min<uint64_t>(value, 0x7fffffff)); }

Status readTransportText(const uint8_t* json, size_t size, transport::TransportOptions& options) {
    if (json == nullptr && size == 0) return okStatus();
    if (json == nullptr) return invalid("transport is NULL with non-zero size");
    if (size == 0) return okStatus();
    const Result<crypto::ByteView> bytes = c_api::viewOf(json, size);
    if (!bytes.ok()) return bytes.error();
    const Result<Json> parsed = c_api::parseObject(bytes.value(), "transport");
    if (!parsed.ok()) return parsed.error();
    return c_api::readTransport(parsed.value(), options);
}

const char* clientStateName(control::ControlClient::State state) noexcept {
    switch (state) {
        case control::ControlClient::State::Handshake: return "handshake";
        case control::ControlClient::State::Hello:     return "hello";
        case control::ControlClient::State::Ready:     return "ready";
        case control::ControlClient::State::Closed:    return "closed";
    }
    return "closed";
}

// Udalosti linky spolecne obema objektum; false = neni to udalost linky.
template <typename Event>
bool linkEventJson(const Event& event, Json& value) {
    if (const auto* connecting = std::get_if<connection::LinkConnecting>(&event)) {
        value = {{"event", "link_connecting"}, {"attempt", connecting->attempt}};
    } else if (const auto* opened = std::get_if<connection::LinkOpened>(&event)) {
        value = {{"event", "link_opened"}, {"attempt", opened->attempt}, {"description", opened->description}};
    } else if (const auto* failed = std::get_if<connection::LinkConnectFailed>(&event)) {
        value = {{"event", "link_connect_failed"},
                 {"attempt", failed->attempt},
                 {"reason", transport::connectFailureName(failed->failure)},
                 {"detail", failed->detail}};
    } else if (const auto* closed = std::get_if<connection::LinkDisconnected>(&event)) {
        value = {{"event", "link_closed"},
                 {"cause", transport::linkCloseCauseName(closed->cause)},
                 {"code", closed->code},
                 {"reason", c_api::closeReasonText(closed->reason)},
                 {"detail", closed->detail}};
    } else if (std::holds_alternative<connection::ConnectionStopped>(event)) {
        value = {{"event", "connection_stopped"}};
    } else {
        return false;
    }
    return true;
}

Json connectionEventJson(const connection::ControlConnectionEvent& event) {
    Json value;
    if (linkEventJson(event, value)) return value;
    if (const auto* retry = std::get_if<connection::RetryScheduled>(&event)) {
        return {{"event", "retry_scheduled"}, {"attempt", retry->attempt}, {"delay_ms", retry->delay_ms}};
    }
    return c_api::clientEventJson(std::get<control::ClientEvent>(event));
}

Json sessionConnectionEventJson(const connection::SessionConnectionEvent& event) {
    Json value;
    if (linkEventJson(event, value)) return value;
    return c_api::sessionEventJson(std::get<control::SessionEvent>(event));
}

Json takeThreadLog(c_api::ThreadLog& log) {
    std::vector<c_api::LogRecord> records;
    {
        const std::lock_guard<std::mutex> lock(log.mutex);
        records.swap(log.records);
    }
    return c_api::takeLogJson(records);
}

template <typename Body>
int32_t onConnection(ap_connection* handle, Body&& body) noexcept {
    return guardedCall([&]() -> Status {
        if (handle == nullptr) return invalid("connection is NULL");
        return body(*handle->connection);
    });
}

template <size_t N>
Result<std::array<uint8_t, N>> fixedArray(const uint8_t* data, size_t size, const char* what) {
    if (data == nullptr || size != N) return makeError(ErrorCode::InvalidArgument, std::string(what) + " has a wrong length");
    std::array<uint8_t, N> out{};
    std::memcpy(out.data(), data, N);
    return out;
}

}  // namespace

// Volby transportu z JSON: {"test_root": hex (jen testy), "connect_timeout_ms", "open_timeout_ms"}.
Status c_api::readTransport(const Json& value, transport::TransportOptions& options) {
    ObjectReader reader(value, "transport");
    const std::vector<uint8_t> test_root = reader.bytesOr("test_root");
    options.connect_timeout_ms = limitedInt(reader.numberOr("connect_timeout_ms", static_cast<uint64_t>(options.connect_timeout_ms)));
    options.open_timeout_ms = limitedInt(reader.numberOr("open_timeout_ms", static_cast<uint64_t>(options.open_timeout_ms)));
    const Status status = reader.finish();
    if (!status.ok()) return status;
    if (options.connect_timeout_ms <= 0 || options.open_timeout_ms <= 0) return invalid("transport timeouts must be positive");
    if (!test_root.empty()) {
        Result<crypto::TlsTrust> trust = crypto::TlsTrust::testRoot(test_root);
        if (!trust.ok()) return trust.error();
        options.trust = trust.take();
    }
    return okStatus();
}

const char* c_api::linkPhaseName(connection::ControlConnection::LinkPhase phase) noexcept {
    switch (phase) {
        case connection::ControlConnection::LinkPhase::Connecting: return "connecting";
        case connection::ControlConnection::LinkPhase::Open:       return "open";
        case connection::ControlConnection::LinkPhase::Waiting:    return "waiting";
        case connection::ControlConnection::LinkPhase::Stopped:    return "stopped";
    }
    return "stopped";
}

const char* c_api::sessionStateName(control::DeviceSession::State state) noexcept {
    switch (state) {
        case control::DeviceSession::State::Handshake: return "handshake";
        case control::DeviceSession::State::Open:      return "open";
        case control::DeviceSession::State::Closed:    return "closed";
    }
    return "closed";
}

Status c_api::readReconnect(const Json& value, transport::ReconnectPolicy& policy) {
    ObjectReader fields(value, "reconnect");
    policy.enabled = fields.booleanOr("enabled", true);
    policy.first_delay_ms = limitedInt(fields.numberOr("first_delay_ms", 1000));
    policy.max_delay_ms = limitedInt(fields.numberOr("max_delay_ms", 30000));
    const Status status = fields.finish();
    if (!status.ok()) return status;
    if (policy.first_delay_ms <= 0 || policy.max_delay_ms < policy.first_delay_ms) return invalid("reconnect delays are not valid");
    return okStatus();
}

extern "C" {

// ---- compat ----------------------------------------------------------------------------------------

int32_t ap_relay_compat(const char* relay, const char* client_version, const uint8_t* transport_json, size_t transport_size,
                           ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return guardedCall([&]() -> Status {
        if (relay == nullptr || client_version == nullptr) return invalid("relay and client_version are required");
        const Result<transport::RelayAddress> address = transport::RelayAddress::parse(relay);
        if (!address.ok()) return address.error();
        transport::TransportOptions options;
        const Status transport_status = readTransportText(transport_json, transport_size, options);
        if (!transport_status.ok()) return transport_status;
        const Result<connection::Compat> compat = connection::fetchCompat(address.value(), client_version, options);
        if (!compat.ok()) return compat.error();
        return c_api::giveJson(out_json, Json{{"compatible", compat.value().compatible},
                                              {"relay_version", compat.value().relay_version},
                                              {"minimum_client_version", compat.value().minimum_client_version},
                                              {"service_key", hexOf(compat.value().service_key)}});
    });
}

// ---- Ridici spojeni --------------------------------------------------------------------------------

int32_t ap_connection_open(const uint8_t* config_json, size_t config_size, const ap_device_keys* keys,
                              ap_connection** out_connection) {
    return guardedCall([&]() -> Status {
        if (out_connection == nullptr) return invalid("out_connection is NULL");
        *out_connection = nullptr;
        if (keys == nullptr) return invalid("keys is NULL");
        const Result<crypto::ByteView> bytes = c_api::viewOf(config_json, config_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "config");
        if (!parsed.ok()) return parsed.error();
        ObjectReader reader(parsed.value(), "config");

        connection::ControlConnection::Config config;
        const Result<transport::RelayAddress> relay = transport::RelayAddress::parse(reader.text("relay"));
        if (const Json* options = reader.object("transport")) {
            const Status status = c_api::readTransport(*options, config.transport);
            if (!status.ok()) return status;
        }
        if (const Json* reconnect = reader.object("reconnect")) {
            const Status status = c_api::readReconnect(*reconnect, config.reconnect);
            if (!status.ok()) return status;
        }
        std::unique_ptr<secure::QueuedRandomSource> random;
        const Status client_status = c_api::readClientConfig(reader, keys, config.client, random);
        if (!client_status.ok()) return client_status;
        const Status status = reader.finish();
        if (!status.ok()) return status;
        if (!relay.ok()) return relay.error();
        // Pevna fronta nahody a zaznam zprav patri testum automatu bez site; spojeni zaklada novy
        // automat pri kazdem pokusu.
        if (random != nullptr || config.client.record_messages) {
            return invalid("random and record_messages are not supported for a connection");
        }
        config.relay = relay.value();

        auto handle = std::make_unique<ap_connection>();
        c_api::ThreadLog* log = &handle->log;
        config.thread_hook = [log](bool started) { c_api::setThreadLog(started ? log : nullptr); };
        Result<std::unique_ptr<connection::ControlConnection>> opened = connection::ControlConnection::open(std::move(config));
        if (!opened.ok()) return opened.error();
        handle->connection = opened.take();
        *out_connection = handle.release();
        return okStatus();
    });
}

void ap_connection_free(ap_connection* connection) { delete connection; }

int32_t ap_connection_close(ap_connection* connection) {
    return onConnection(connection, [](connection::ControlConnection& control) {
        control.close();
        return okStatus();
    });
}

int32_t ap_connection_wait_events(ap_connection* connection, int32_t timeout_ms, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        Json events = Json::array();
        for (const connection::ControlConnectionEvent& event : control.waitEvents(timeout_ms)) {
            events.push_back(connectionEventJson(event));
        }
        return c_api::giveJson(out_json, events);
    });
}

int32_t ap_connection_take_log(ap_connection* connection, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return guardedCall([&]() -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        if (connection == nullptr) return invalid("connection is NULL");
        return c_api::giveJson(out_json, takeThreadLog(connection->log));
    });
}

int32_t ap_connection_state(const ap_connection* connection, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return guardedCall([&]() -> Status {
        if (connection == nullptr) return invalid("connection is NULL");
        const connection::ControlConnection::State state = connection->connection->state();
        return c_api::giveJson(out_json, Json{{"relay", connection->connection->relay().display()},
                                              {"link", c_api::linkPhaseName(state.link)},
                                              {"attempt", state.attempt},
                                              {"state", clientStateName(state.client)},
                                              {"close_reason", c_api::closeReasonText(state.close_reason)},
                                              {"registered", state.registered},
                                              {"device_id", hexOf(state.device_id)},
                                              {"user_id", state.user_id},
                                              {"device_list_version", state.device_list_version},
                                              {"signed_device_list", hexOf(state.signed_device_list)}});
    });
}

int32_t ap_connection_reconnect_now(ap_connection* connection) {
    return onConnection(connection, [](connection::ControlConnection& control) {
        control.reconnectNow();
        return okStatus();
    });
}

int32_t ap_connection_start_registration(ap_connection* connection, const char* email) {
    return onConnection(connection, [&](connection::ControlConnection& control) {
        return email == nullptr ? invalid("email is NULL") : control.startRegistration(email);
    });
}

int32_t ap_connection_confirm_registration(ap_connection* connection, const char* totp_code) {
    return onConnection(connection, [&](connection::ControlConnection& control) {
        return totp_code == nullptr ? invalid("totp_code is NULL") : control.confirmRegistration(totp_code);
    });
}

int32_t ap_connection_cancel_registration(ap_connection* connection) {
    return onConnection(connection, [](connection::ControlConnection& control) { return control.cancelRegistration(); });
}

int32_t ap_connection_start_device_add(ap_connection* connection, const char* email) {
    return onConnection(connection, [&](connection::ControlConnection& control) {
        return email == nullptr ? invalid("email is NULL") : control.startDeviceAdd(email);
    });
}

int32_t ap_connection_confirm_device_add(ap_connection* connection, const char* totp_code) {
    return onConnection(connection, [&](connection::ControlConnection& control) {
        return totp_code == nullptr ? invalid("totp_code is NULL") : control.confirmDeviceAdd(totp_code);
    });
}

int32_t ap_connection_confirm_pairing_code(ap_connection* connection) {
    return onConnection(connection, [](connection::ControlConnection& control) { return control.confirmPairingCode(); });
}

int32_t ap_connection_discard_device_add(ap_connection* connection) {
    return onConnection(connection, [](connection::ControlConnection& control) { return control.discardDeviceAdd(); });
}

int32_t ap_connection_approve_device_add(ap_connection* connection, const uint8_t* pairing_id, size_t size) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        const Result<control::Id16> id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return control.approveDeviceAdd(id.value());
    });
}

int32_t ap_connection_reject_device_add(ap_connection* connection, const uint8_t* pairing_id, size_t size) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        const Result<control::Id16> id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return control.rejectDeviceAdd(id.value());
    });
}

int32_t ap_connection_connect(ap_connection* connection, const uint8_t* target_device_id, size_t size, const char* application) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        if (application == nullptr) return invalid("application is NULL");
        const Result<control::DeviceId> target = fixedArray<32>(target_device_id, size, "target_device_id");
        if (!target.ok()) return target.error();
        return control.connect(target.value(), application);
    });
}

int32_t ap_connection_confirm_pairing_sas(ap_connection* connection, const uint8_t* pairing_id, size_t size) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        const Result<control::Id16> id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return control.confirmPairingSas(id.value());
    });
}

int32_t ap_connection_claim_device_add(ap_connection* connection, const uint8_t* pairing_id, size_t size) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        const Result<control::Id16> id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return control.claimDeviceAdd(id.value());
    });
}

int32_t ap_connection_verify_pairing_qr(ap_connection* connection, const uint8_t* pairing_id, size_t size, const char* qr_text) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        if (qr_text == nullptr) return invalid("qr_text is NULL");
        const Result<control::Id16> id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return control.verifyPairingQr(id.value(), qr_text);
    });
}

int32_t ap_connection_register_push(ap_connection* connection, const char* platform, const char* token) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        const Result<control::PushPlatform> parsed = c_api::pushPlatformArg(platform);
        if (!parsed.ok()) return parsed.error();
        if (token == nullptr) return invalid("token is NULL");
        return control.registerPush(parsed.value(), token);
    });
}

int32_t ap_connection_unregister_push(ap_connection* connection) {
    return onConnection(connection, [](connection::ControlConnection& control) { return control.unregisterPush(); });
}

int32_t ap_connection_mailbox_put(ap_connection* connection, const uint8_t* target_device_id, size_t target_size,
                                  const uint8_t* box, size_t box_size, uint32_t expires_in) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        const Result<control::DeviceId> target = fixedArray<32>(target_device_id, target_size, "target_device_id");
        if (!target.ok()) return target.error();
        const Result<crypto::ByteView> bytes = c_api::viewOf(box, box_size);
        if (!bytes.ok()) return bytes.error();
        return control.putMailbox(target.value(), bytes.value(), expires_in);
    });
}

int32_t ap_connection_mailbox_fetch(ap_connection* connection, uint32_t max_items) {
    return onConnection(connection, [&](connection::ControlConnection& control) { return control.fetchMailbox(max_items); });
}

int32_t ap_connection_mailbox_ack(ap_connection* connection, const uint8_t* item_ids, size_t size) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        const Result<std::vector<control::MailboxItemId>> ids = c_api::mailboxItemIds(item_ids, size);
        if (!ids.ok()) return ids.error();
        return control.ackMailbox(ids.value());
    });
}

int32_t ap_connection_send_hello(ap_connection* connection) {
    return onConnection(connection, [](connection::ControlConnection& control) { return control.sendHello(); });
}

int32_t ap_connection_accept_peer_device_list(ap_connection* connection, const uint8_t* signed_device_list, size_t size) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        const Result<crypto::ByteView> bytes = c_api::viewOf(signed_device_list, size);
        if (!bytes.ok()) return bytes.error();
        return control.acceptPeerDeviceList(bytes.value());
    });
}

int32_t ap_connection_open_session(ap_connection* connection, const uint8_t* event_json, size_t event_size,
                                      ap_session_connection** out_session) {
    return guardedCall([&]() -> Status {
        if (out_session == nullptr) return invalid("out_session is NULL");
        *out_session = nullptr;
        if (connection == nullptr) return invalid("connection is NULL");
        const Result<crypto::ByteView> bytes = c_api::viewOf(event_json, event_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "event");
        if (!parsed.ok()) return parsed.error();
        const Result<c_api::SessionRequest> request = c_api::sessionRequestFromJson(parsed.value());
        if (!request.ok()) return request.error();
        Result<connection::SessionConnection::Config> config =
            std::visit([&](const auto& event) { return connection->connection->sessionConfig(event); }, request.value());
        if (!config.ok()) return config.error();

        // Relace ma vlastni vlakno a vlastni frontu logu.
        auto handle = std::make_unique<ap_session_connection>();
        c_api::ThreadLog* log = &handle->log;
        config.value().thread_hook = [log](bool started) { c_api::setThreadLog(started ? log : nullptr); };
        Result<std::unique_ptr<connection::SessionConnection>> opened = connection::SessionConnection::open(config.take());
        if (!opened.ok()) return opened.error();
        handle->session = opened.take();
        c_api::registerWakeTarget(handle.get());
        *out_session = handle.release();
        return okStatus();
    });
}

// ---- Relace nad datovou nohou ----------------------------------------------------------------------

void ap_session_connection_free(ap_session_connection* session) {
    if (session == nullptr) return;
    c_api::unregisterWakeTarget(session);   // od ted wake handle nevidi (a rozbehnute dobehlo)
    delete session;
}

int32_t ap_session_connection_wait(ap_session_connection* session, int32_t timeout_ms, ap_buffer* out_events_json,
                                      ap_buffer* out_data) {
    c_api::resetBuffer(out_events_json);
    c_api::resetBuffer(out_data);
    return guardedCall([&]() -> Status {
        if (session == nullptr) return invalid("session is NULL");
        if (out_events_json == nullptr || out_data == nullptr) return invalid("output buffer is NULL");
        const connection::SessionConnection::Batch batch = session->session->wait(timeout_ms);
        Json events = Json::array();
        for (const connection::SessionConnectionEvent& event : batch.events) events.push_back(sessionConnectionEventJson(event));
        if (batch.woken) events.push_back(Json{{"event", "woken"}});   // jen po ap_session_connection_wake
        const Status given = c_api::giveJson(out_events_json, events);
        if (!given.ok()) return given;
        const Status data = c_api::giveBytes(out_data, batch.data);
        if (!data.ok()) ap_buffer_free(out_events_json);
        return data;
    });
}

int32_t ap_session_connection_send(ap_session_connection* session, const uint8_t* data, size_t size) {
    return guardedCall([&]() -> Status {
        if (session == nullptr) return invalid("session is NULL");
        const Result<crypto::ByteView> bytes = c_api::viewOf(data, size);
        if (!bytes.ok()) return bytes.error();
        return session->session->send(bytes.value());
    });
}

int32_t ap_session_connection_state(const ap_session_connection* session, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return guardedCall([&]() -> Status {
        if (session == nullptr) return invalid("session is NULL");
        const connection::SessionConnection::State state = session->session->state();
        return c_api::giveJson(out_json, Json{{"state", c_api::sessionStateName(state.session)},
                                              {"role", control::sessionRoleName(state.role)},
                                              {"session_id", hexOf(state.session_id)},
                                              {"leg_node", state.leg_node},
                                              {"device_id", hexOf(state.device_id)},
                                              {"peer_device_id", hexOf(state.peer_device_id)},
                                              {"bytes_sent", state.bytes_sent},
                                              {"bytes_received", state.bytes_received},
                                              {"stopped", state.stopped}});
    });
}

int32_t ap_session_connection_take_log(ap_session_connection* session, ap_buffer* out_json) {
    c_api::resetBuffer(out_json);
    return guardedCall([&]() -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        if (session == nullptr) return invalid("session is NULL");
        return c_api::giveJson(out_json, takeThreadLog(session->log));
    });
}

int32_t ap_session_connection_wake(ap_session_connection* session) {
    return guardedCall([&]() -> Status {
        if (session == nullptr) return invalid("session is NULL");
        // Soubezne s ap_session_connection_free: handle se cte jen pod zamkem registru zivych relaci.
        if (!c_api::wakeIfLive(session, [session] { session->session->wake(); })) return invalid("session was freed");
        return okStatus();
    });
}

int32_t ap_session_connection_close(ap_session_connection* session) {
    return guardedCall([&]() -> Status {
        if (session == nullptr) return invalid("session is NULL");
        session->session->close();
        return okStatus();
    });
}

int32_t ap_connection_revoke_device(ap_connection* connection, const uint8_t* device_id, size_t size) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        const Result<control::DeviceId> target = fixedArray<32>(device_id, size, "device_id");
        if (!target.ok()) return target.error();
        return control.revokeDevice(target.value());
    });
}

int32_t ap_connection_rename_device(ap_connection* connection, const uint8_t* device_id, size_t size, const char* name) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        const Result<control::DeviceId> target = fixedArray<32>(device_id, size, "device_id");
        if (!target.ok()) return target.error();
        if (name == nullptr) return invalid("name is NULL");
        return control.renameDevice(target.value(), name);
    });
}

int32_t ap_connection_set_own_device_name(ap_connection* connection, const char* name) {
    return onConnection(connection, [&](connection::ControlConnection& control) -> Status {
        if (name == nullptr) return invalid("name is NULL");
        return control.setOwnDeviceName(name);
    });
}

}  // extern "C"
