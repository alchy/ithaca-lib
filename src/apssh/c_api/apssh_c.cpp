// @component apssh_c
// @purpose   Implementace plocheho C API: nepruhledne objekty nad ControlClient a ControlServer, prevod chyb na kody, log do fronty objektu.
// @depends   crypto, log, apssh_codec, apssh_events, apssh_secure, apssh_identity, apssh_control
// @thread    any
//
// Log: jadro pise do jednoho sdileneho loggeru procesu (bez konzole a souboru). Jeho odberatel
// zaznam ulozi do fronty objektu, nad kterym prave bezi volani C API na tomto vlakne (ukazatel v
// thread_local); mimo volani se zaznamy zahazuji. Logger::logFull dorucuje odberatelum na
// volajicim vlakne, takze poradi zaznamu = poradi kroku protokolu.
#include <ithaca/apssh/apssh_c.h>

#include "json_values.h"

#include <ithaca/apssh/codec/text.h>
#include <ithaca/apssh/control/control_client.h>
#include <ithaca/apssh/control/control_server.h>
#include <ithaca/apssh/events/event.h>
#include <ithaca/apssh/identity/device_list.h>
#include <ithaca/apssh/secure/fingerprint.h>
#include <ithaca/apssh/secure/random_source.h>
#include <ithaca/apssh/secure/signatures.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/crypto/x25519.h>
#include <ithaca/log/log.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace ithaca;
using namespace ithaca::apssh;
using c_api::Json;
using c_api::ObjectReader;
using c_api::hexOf;
using crypto::ByteView;

static_assert(APSSH_INVALID_ARGUMENT == static_cast<int>(ErrorCode::InvalidArgument));
static_assert(APSSH_FORMAT == static_cast<int>(ErrorCode::Format));
static_assert(APSSH_TIMEOUT == static_cast<int>(ErrorCode::Timeout));
static_assert(APSSH_INTERNAL == static_cast<int>(ErrorCode::Internal));
static_assert(APSSH_VERIFICATION_FAILED == static_cast<int>(ErrorCode::VerificationFailed));

namespace {

struct LogRecord {
    long long   timestamp_us = 0;
    std::string channel;
    std::string level;
    std::string message;
};

thread_local std::string             t_last_error;
thread_local std::vector<LogRecord>* t_log_sink = nullptr;

// Sdileny logger procesu. Zamerne se nikdy nerusi: ma vlastni vlakno a jeho ukonceni pri
// uvolnovani sdilene knihovny by na Windows uvizlo.
log::Logger& sharedLogger() {
    static log::Logger* logger = [] {
        auto* created = new log::Logger();
        created->setConsole(false);
        created->setMinSeverity(log::Severity::Debug);
        created->addSubscriber([](const log::LogEntry& entry) {
            if (t_log_sink != nullptr) {
                t_log_sink->push_back({entry.timestamp_us, entry.topic, log::severity_to_string(entry.sev), entry.message});
            }
        });
        return created;
    }();
    return *logger;
}

// Po dobu volani smeruje zaznamy logu do fronty objektu.
class LogScope {
public:
    explicit LogScope(std::vector<LogRecord>* sink) : previous_(t_log_sink) { t_log_sink = sink; }
    ~LogScope() { t_log_sink = previous_; }
    LogScope(const LogScope&) = delete;
    LogScope& operator=(const LogScope&) = delete;

private:
    std::vector<LogRecord>* previous_;
};

Error invalid(const char* message) { return makeError(ErrorCode::InvalidArgument, message); }

int32_t finish(const Status& status) {
    t_last_error = status.ok() ? std::string() : errorText(status);
    return static_cast<int32_t>(status.code);
}

// Spusti telo funkce; zadna vyjimka neprojde pres hranici.
template <typename Body>
int32_t guarded(Body&& body) noexcept {
    try {
        return finish(body());
    } catch (const std::exception& error) {
        try {
            return finish(makeError(ErrorCode::Internal, std::string("unexpected exception: ") + error.what()));
        } catch (...) {
            return APSSH_INTERNAL;
        }
    } catch (...) {
        return APSSH_INTERNAL;
    }
}

Status give(apssh_buffer* out, const uint8_t* data, size_t size) {
    if (out == nullptr) return invalid("output buffer is NULL");
    auto* memory = static_cast<uint8_t*>(std::malloc(size == 0 ? 1 : size));
    if (memory == nullptr) return makeError(ErrorCode::Internal, "out of memory");
    if (size != 0) std::memcpy(memory, data, size);
    out->data = memory;
    out->size = size;
    return okStatus();
}
Status give(apssh_buffer* out, ByteView bytes) { return give(out, bytes.data(), bytes.size()); }
Status give(apssh_buffer* out, std::string_view text) {
    return give(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
}
Status give(apssh_buffer* out, const Json& value) {
    return give(out, std::string_view(value.dump(-1, ' ', false, Json::error_handler_t::replace)));
}

void reset(apssh_buffer* out) {
    if (out != nullptr) {
        out->data = nullptr;
        out->size = 0;
    }
}

ByteView view(const uint8_t* data, size_t size) { return data == nullptr ? ByteView() : ByteView(data, size); }

template <size_t N>
Result<std::array<uint8_t, N>> fixedArray(const uint8_t* data, size_t size, const char* what) {
    if (data == nullptr || size != N) return makeError(ErrorCode::InvalidArgument, std::string(what) + " has a wrong length");
    std::array<uint8_t, N> out{};
    std::memcpy(out.data(), data, N);
    return out;
}

Json logJson(std::vector<LogRecord>& records) {
    Json value = Json::array();
    for (const LogRecord& record : records) {
        value.push_back({{"timestamp_us", record.timestamp_us},
                         {"channel", record.channel},
                         {"level", record.level},
                         {"message", record.message}});
    }
    records.clear();
    return value;
}

const char* fieldTypeName(events::FieldType type) noexcept {
    switch (type) {
        case events::FieldType::Text:        return "text";
        case events::FieldType::Integer:     return "integer";
        case events::FieldType::Boolean:     return "boolean";
        case events::FieldType::Seconds:     return "seconds";
        case events::FieldType::Id16:        return "id16";
        case events::FieldType::Id32:        return "id32";
        case events::FieldType::Fingerprint: return "fingerprint";
        case events::FieldType::Enum:        return "enum";
    }
    return "";
}

// Spolecna cast konfigurace obou automatu: nahoda, verze, casy, zaznam zprav.
struct CommonConfig {
    std::unique_ptr<secure::QueuedRandomSource> random;
    std::vector<uint16_t>                       protocol_versions = {control::kControlProtocolVersion};
    control::ControlTiming                      timing;
    bool                                        record_messages = false;
};

Status readCommon(ObjectReader& reader, CommonConfig& common) {
    if (reader.has("random")) {
        common.random = std::make_unique<secure::QueuedRandomSource>();
        common.random->push(reader.bytes("random"));
    } else {
        (void)reader.bytesOr("random");
    }
    if (const Json* versions = reader.array("protocol_versions")) {
        const Status status = c_api::protocolVersionsFromJson(*versions, common.protocol_versions);
        if (!status.ok()) return status;
    }
    if (const Json* timing = reader.object("timing")) {
        const Status status = c_api::timingFromJson(*timing, common.timing);
        if (!status.ok()) return status;
    }
    common.record_messages = reader.booleanOr("record_messages", false);
    return okStatus();
}

}  // namespace

struct apssh_device_keys {
    std::unique_ptr<crypto::SoftwareDeviceKeys> keys;
};

struct apssh_client {
    std::unique_ptr<secure::QueuedRandomSource> random;
    std::unique_ptr<control::ControlClient>     client;
    std::vector<LogRecord>                      log;
};

struct apssh_server {
    std::unique_ptr<secure::QueuedRandomSource> random;
    std::unique_ptr<control::ControlServer>     server;
    std::vector<LogRecord>                      log;
};

namespace {

// Spolecny tvar operaci automatu zarizeni: kontrola objektu, log do fronty, volani.
template <typename Body>
int32_t onClient(apssh_client* client, Body&& body) noexcept {
    return guarded([&]() -> Status {
        if (client == nullptr) return invalid("client is NULL");
        const LogScope scope(&client->log);
        return body(*client->client);
    });
}

template <typename Body>
int32_t onServer(apssh_server* server, Body&& body) noexcept {
    return guarded([&]() -> Status {
        if (server == nullptr) return invalid("server is NULL");
        const LogScope scope(&server->log);
        return body(*server->server);
    });
}

}  // namespace

extern "C" {

// ---- Obecne ----------------------------------------------------------------------------------------

uint32_t apssh_api_version(void) { return APSSH_API_VERSION; }

void apssh_buffer_free(apssh_buffer* buffer) {
    if (buffer == nullptr) return;
    std::free(buffer->data);
    buffer->data = nullptr;
    buffer->size = 0;
}

int32_t apssh_last_error(apssh_buffer* out_text) {
    reset(out_text);
    if (out_text == nullptr) return APSSH_INVALID_ARGUMENT;
    try {
        const std::string text = t_last_error;   // give() pres finish() by text prepsal
        return static_cast<int32_t>(give(out_text, std::string_view(text)).code);
    } catch (...) {
        return APSSH_INTERNAL;
    }
}

const char* apssh_error_name(int32_t code) {
    if (code < 0 || code > static_cast<int32_t>(ErrorCode::VerificationFailed)) return "Unknown";
    return errorCodeName(static_cast<ErrorCode>(code));
}

// ---- Softwarove klice zarizeni ---------------------------------------------------------------------

int32_t apssh_device_keys_generate(apssh_device_keys** out_keys) {
    return guarded([&]() -> Status {
        if (out_keys == nullptr) return invalid("out_keys is NULL");
        *out_keys = nullptr;
        auto keys = crypto::SoftwareDeviceKeys::generate();
        if (!keys.ok()) return keys.error();
        *out_keys = new apssh_device_keys{keys.take()};
        return okStatus();
    });
}

int32_t apssh_device_keys_from_serialized(const uint8_t* data, size_t size, apssh_device_keys** out_keys) {
    return guarded([&]() -> Status {
        if (out_keys == nullptr) return invalid("out_keys is NULL");
        *out_keys = nullptr;
        auto keys = crypto::SoftwareDeviceKeys::fromSerialized(view(data, size));
        if (!keys.ok()) return keys.error();
        *out_keys = new apssh_device_keys{keys.take()};
        return okStatus();
    });
}

int32_t apssh_device_keys_serialize_for_tests(const apssh_device_keys* keys, apssh_buffer* out_data) {
    reset(out_data);
    return guarded([&]() -> Status {
        if (keys == nullptr) return invalid("keys is NULL");
        const crypto::SecretBytes serialized = keys->keys->serializeForTests();
        return give(out_data, serialized.view());
    });
}

int32_t apssh_device_keys_describe(const apssh_device_keys* keys, apssh_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (keys == nullptr) return invalid("keys is NULL");
        const Result<secure::DeviceId> device_id = secure::deviceIdOf(keys->keys->signingPublicKey());
        if (!device_id.ok()) return device_id.error();
        const Result<crypto::P256Signature> signature = secure::signKeyAgreementKey(*keys->keys);
        if (!signature.ok()) return signature.error();
        return give(out_json, Json{{"signing_key", hexOf(keys->keys->signingPublicKey())},
                                   {"key_agreement_key", hexOf(keys->keys->keyAgreementPublicKey())},
                                   {"key_agreement_signature", hexOf(signature.value())},
                                   {"device_id", hexOf(device_id.value())}});
    });
}

void apssh_device_keys_free(apssh_device_keys* keys) { delete keys; }

// ---- Klic sluzby relay -----------------------------------------------------------------------------

int32_t apssh_service_key_generate(apssh_buffer* out_private_key) {
    reset(out_private_key);
    return guarded([&]() -> Status {
        const Result<crypto::X25519KeyPair> pair = crypto::x25519GenerateKeyPair();
        if (!pair.ok()) return pair.error();
        return give(out_private_key, pair.value().private_key.view());
    });
}

int32_t apssh_service_public_key(const uint8_t* private_key, size_t size, apssh_buffer* out_public_key) {
    reset(out_public_key);
    return guarded([&]() -> Status {
        const Result<crypto::X25519KeyPair> pair = crypto::x25519KeyPairFromPrivateKey(view(private_key, size));
        if (!pair.ok()) return pair.error();
        return give(out_public_key, ByteView(pair.value().public_key));
    });
}

// ---- Otisky, parovaci kod, seznam zarizeni ---------------------------------------------------------

int32_t apssh_fingerprint(const char* role, const uint8_t* key, size_t key_size, apssh_buffer* out_fingerprint) {
    reset(out_fingerprint);
    return guarded([&]() -> Status {
        if (role == nullptr) return invalid("role is NULL");
        const std::string_view name(role);
        Result<secure::Fingerprint> fingerprint = invalid("role must be device, user or service");
        if (name == "service") {
            const auto service_key = fixedArray<32>(key, key_size, "service key");
            if (!service_key.ok()) return service_key.error();
            fingerprint = secure::serviceKeyFingerprint(service_key.value());
        } else if (name == "device" || name == "user") {
            const auto public_key = fixedArray<65>(key, key_size, "public key");
            if (!public_key.ok()) return public_key.error();
            fingerprint = name == "device" ? secure::deviceIdOf(public_key.value()) : secure::userKeyFingerprint(public_key.value());
        }
        if (!fingerprint.ok()) return fingerprint.error();
        return give(out_fingerprint, ByteView(fingerprint.value()));
    });
}

int32_t apssh_fingerprint_text(const uint8_t* fingerprint, size_t size, const char* form, apssh_buffer* out_text) {
    reset(out_text);
    return guarded([&]() -> Status {
        if (form == nullptr) return invalid("form is NULL");
        const auto value = fixedArray<32>(fingerprint, size, "fingerprint");
        if (!value.ok()) return value.error();
        const std::string_view name(form);
        if (name == "hex") return give(out_text, std::string_view(secure::fingerprintHex(value.value())));
        if (name == "display") return give(out_text, std::string_view(secure::fingerprintDisplay(value.value())));
        if (name == "short") return give(out_text, std::string_view(secure::fingerprintShort(value.value())));
        return invalid("form must be hex, display or short");
    });
}

int32_t apssh_pairing_code(const uint8_t* signing_key, size_t signing_key_size, const uint8_t* user_public_key,
                           size_t user_public_key_size, apssh_buffer* out_code) {
    reset(out_code);
    return guarded([&]() -> Status {
        const auto device = fixedArray<65>(signing_key, signing_key_size, "signing_key");
        if (!device.ok()) return device.error();
        const auto user = fixedArray<65>(user_public_key, user_public_key_size, "user_public_key");
        if (!user.ok()) return user.error();
        const Result<secure::Fingerprint> code = secure::pairingCode(device.value(), user.value());
        if (!code.ok()) return code.error();
        return give(out_code, ByteView(code.value()));
    });
}

int32_t apssh_device_list_describe(const uint8_t* signed_device_list, size_t size, apssh_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        const Result<identity::SignedDeviceList> envelope = identity::decodeSignedDeviceList(view(signed_device_list, size));
        if (!envelope.ok()) return envelope.error();
        const Result<identity::DeviceList> list = identity::parseDeviceList(envelope.value().list_bytes);
        if (!list.ok()) return list.error();
        const Result<crypto::Sha256Digest> hash = identity::deviceListHash(envelope.value().list_bytes);
        if (!hash.ok()) return hash.error();
        Json devices = Json::array();
        for (const identity::DeviceEntry& entry : list.value().devices) {
            devices.push_back({{"device_id", hexOf(entry.device_id)},
                               {"name", entry.name},
                               {"device_class", identity::deviceClassName(entry.device_class)},
                               {"signing_key", hexOf(entry.signing_key)},
                               {"key_agreement_key", hexOf(entry.key_agreement_key)},
                               {"added_at", entry.added_at}});
        }
        return give(out_json, Json{{"version", list.value().version},
                                   {"list_hash", hexOf(hash.value())},
                                   {"previous_list_hash", hexOf(list.value().previous_list_hash)},
                                   {"user_id", list.value().user_id},
                                   {"realm", list.value().realm},
                                   {"issued_at", list.value().issued_at},
                                   {"devices", std::move(devices)}});
    });
}

// ---- Log udalosti ----------------------------------------------------------------------------------

int32_t apssh_event_encode(const char* event_name, const uint8_t* fields_json, size_t fields_size, apssh_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (event_name == nullptr) return invalid("event_name is NULL");
        const events::EventInfo* info = events::findEvent(event_name);
        if (info == nullptr) return invalid("event is not in the catalog");
        const Result<Json> parsed = c_api::parseObject(view(fields_json, fields_size), "fields");
        if (!parsed.ok()) return parsed.error();
        ObjectReader reader(parsed.value(), "fields");
        std::vector<events::Field> fields;
        for (size_t index = 0; index < info->field_count; ++index) {
            const Result<events::FieldInfo> field = events::eventField(info->id, index);
            if (!field.ok()) return field.error();
            const char* name = field.value().name;
            switch (field.value().type) {
                case events::FieldType::Text:
                case events::FieldType::Enum:
                    fields.push_back(events::Field::text(reader.text(name)));
                    break;
                case events::FieldType::Integer:
                case events::FieldType::Seconds:
                    fields.push_back(events::Field::integer(reader.number(name)));
                    break;
                case events::FieldType::Boolean:
                    if (!reader.has(name)) reader.fail(std::string("missing ") + name);
                    fields.push_back(events::Field::boolean(reader.booleanOr(name, false)));
                    break;
                default:
                    fields.push_back(events::Field::bytes(reader.bytes(name)));
                    break;
            }
        }
        const Status status = reader.finish();
        if (!status.ok()) return status;
        const Result<std::string> message = events::encodeEvent(info->id, std::span<const events::Field>(fields));
        if (!message.ok()) return message.error();
        return give(out_json, Json{{"channel", info->channel},
                                   {"level", log::severity_to_string(info->severity)},
                                   {"message", message.value()}});
    });
}

int32_t apssh_relay_line(uint64_t timestamp_us, const char* level, const char* channel, const char* message,
                         apssh_buffer* out_line) {
    reset(out_line);
    return guarded([&]() -> Status {
        if (level == nullptr || channel == nullptr || message == nullptr) return invalid("level, channel or message is NULL");
        log::LogEntry entry;
        entry.timestamp_us = static_cast<long long>(timestamp_us);
        entry.topic = channel;
        entry.message = message;
        if (!log::severity_from_string(level, entry.sev)) return invalid("unknown level");
        const Result<std::string> line = events::relayLine(entry);
        if (!line.ok()) return line.error();
        return give(out_line, std::string_view(line.value()));
    });
}

int32_t apssh_email_hint(const char* email, apssh_buffer* out_text) {
    reset(out_text);
    return guarded([&]() -> Status {
        if (email == nullptr) return invalid("email is NULL");
        return give(out_text, std::string_view(events::emailHint(email)));
    });
}

int32_t apssh_event_catalog(apssh_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        Json catalog = Json::array();
        for (size_t index = 0; index < events::kEventCount; ++index) {
            const events::EventInfo* info = events::eventInfo(static_cast<events::EventId>(index));
            if (info == nullptr) return makeError(ErrorCode::Internal, "event catalog has a gap");
            Json fields = Json::array();
            for (size_t field_index = 0; field_index < info->field_count; ++field_index) {
                const Result<events::FieldInfo> field = events::eventField(info->id, field_index);
                if (!field.ok()) return field.error();
                std::string type = fieldTypeName(field.value().type);
                if (field.value().type == events::FieldType::Enum) type += std::string(":") + field.value().enum_name;
                fields.push_back({{"name", field.value().name}, {"type", type}});
            }
            catalog.push_back({{"event", info->name},
                               {"level", log::severity_to_string(info->severity)},
                               {"channel", info->channel},
                               {"fields", std::move(fields)}});
        }
        return give(out_json, catalog);
    });
}

// ---- Automat zarizeni ------------------------------------------------------------------------------

int32_t apssh_client_create(const uint8_t* config_json, size_t config_size, const apssh_device_keys* keys, uint64_t now_ms,
                            apssh_client** out_client) {
    return guarded([&]() -> Status {
        if (out_client == nullptr) return invalid("out_client is NULL");
        *out_client = nullptr;
        if (keys == nullptr) return invalid("keys is NULL");
        const Result<Json> parsed = c_api::parseObject(view(config_json, config_size), "config");
        if (!parsed.ok()) return parsed.error();
        ObjectReader reader(parsed.value(), "config");

        auto handle = std::make_unique<apssh_client>();
        CommonConfig common;
        const Status common_status = readCommon(reader, common);
        if (!common_status.ok()) return common_status;
        control::ControlClient::Config config;
        config.service_key = reader.fixed<32>("service_key");
        config.device_keys = keys->keys.get();
        config.logger = &sharedLogger();
        config.realm = reader.text("realm");
        if (const Json* info = reader.object("device_info")) {
            Result<control::DeviceInfo> device_info = c_api::deviceInfoFromJson(*info);
            if (!device_info.ok()) return device_info.error();
            config.device_info = device_info.take();
        } else {
            reader.fail("missing device_info");
        }
        if (const Json* account = reader.object("account")) {
            ObjectReader fields(*account, "account");
            control::ClientAccount held;
            held.user_id = fields.text("user_id");
            held.user_public_key = fields.fixed<65>("user_public_key");
            held.signed_device_list = fields.bytes("signed_device_list");
            held.wrapped_user_key = fields.bytesOr("wrapped_user_key");
            const Status account_status = fields.finish();
            if (!account_status.ok()) return account_status;
            config.account = std::move(held);
        }
        const Status status = reader.finish();
        if (!status.ok()) return status;
        handle->random = std::move(common.random);
        config.random = handle->random.get();
        config.protocol_versions = common.protocol_versions;
        config.timing = common.timing;
        config.record_messages = common.record_messages;

        const LogScope scope(&handle->log);
        Result<std::unique_ptr<control::ControlClient>> created = control::ControlClient::create(config, now_ms);
        if (!created.ok()) return created.error();
        handle->client = created.take();
        *out_client = handle.release();
        return okStatus();
    });
}

void apssh_client_free(apssh_client* client) { delete client; }

int32_t apssh_client_receive(apssh_client* client, const uint8_t* data, size_t size, uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) { return automaton.receive(view(data, size), now_ms); });
}

int32_t apssh_client_take_output(apssh_client* client, apssh_buffer* out_data) {
    reset(out_data);
    return onClient(client, [&](control::ControlClient& automaton) { return give(out_data, ByteView(automaton.takeOutput())); });
}

int32_t apssh_client_tick(apssh_client* client, uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) {
        automaton.tick(now_ms);
        return okStatus();
    });
}

int32_t apssh_client_next_wake_ms(const apssh_client* client, uint64_t* out_ms) {
    return guarded([&]() -> Status {
        if (client == nullptr || out_ms == nullptr) return invalid("client or out_ms is NULL");
        *out_ms = client->client->nextWakeMs();
        return okStatus();
    });
}

int32_t apssh_client_transport_closed(apssh_client* client, const char* reason) {
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        const Result<control::CloseReason> parsed = c_api::transportCloseReason(reason == nullptr ? "" : reason);
        if (!parsed.ok()) return parsed.error();
        automaton.transportClosed(parsed.value());
        return okStatus();
    });
}

int32_t apssh_client_close(apssh_client* client) {
    return onClient(client, [&](control::ControlClient& automaton) {
        automaton.close();
        return okStatus();
    });
}

int32_t apssh_client_take_events(apssh_client* client, apssh_buffer* out_json) {
    reset(out_json);
    return onClient(client, [&](control::ControlClient& automaton) {
        Json events = Json::array();
        for (const control::ClientEvent& event : automaton.takeEvents()) events.push_back(c_api::clientEventJson(event));
        return give(out_json, events);
    });
}

int32_t apssh_client_take_log(apssh_client* client, apssh_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (client == nullptr) return invalid("client is NULL");
        return give(out_json, logJson(client->log));
    });
}

int32_t apssh_client_take_wire_messages(apssh_client* client, apssh_buffer* out_json) {
    reset(out_json);
    return onClient(client, [&](control::ControlClient& automaton) {
        return give(out_json, c_api::wireMessagesJson(automaton.takeWireMessages(), true));
    });
}

int32_t apssh_client_state(const apssh_client* client, apssh_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (client == nullptr) return invalid("client is NULL");
        const control::ControlClient& automaton = *client->client;
        const char* state = "closed";
        switch (automaton.state()) {
            case control::ControlClient::State::Handshake: state = "handshake"; break;
            case control::ControlClient::State::Hello:     state = "hello"; break;
            case control::ControlClient::State::Ready:     state = "ready"; break;
            case control::ControlClient::State::Closed:    state = "closed"; break;
        }
        const identity::DeviceListKeeper* keeper = automaton.deviceList();
        const bool has_list = keeper != nullptr && keeper->hasList();
        return give(out_json, Json{{"state", state},
                                   {"close_reason", c_api::closeReasonText(automaton.closeReason())},
                                   {"registered", automaton.isRegistered()},
                                   {"device_id", hexOf(automaton.deviceId())},
                                   {"user_id", automaton.userId()},
                                   {"device_list_version", has_list ? keeper->list().version : 0},
                                   {"signed_device_list", has_list ? hexOf(keeper->signedList()) : std::string()}});
    });
}

int32_t apssh_client_push_random(apssh_client* client, const uint8_t* data, size_t size) {
    return guarded([&]() -> Status {
        if (client == nullptr) return invalid("client is NULL");
        if (client->random == nullptr) return invalid("client was not created with the random queue");
        client->random->push(view(data, size));
        return okStatus();
    });
}

int32_t apssh_client_start_registration(apssh_client* client, const char* email, uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        if (email == nullptr) return invalid("email is NULL");
        return automaton.startRegistration(email, now_ms);
    });
}

int32_t apssh_client_confirm_registration(apssh_client* client, const char* totp_code, uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        if (totp_code == nullptr) return invalid("totp_code is NULL");
        return automaton.confirmRegistration(totp_code, now_ms);
    });
}

int32_t apssh_client_cancel_registration(apssh_client* client, uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) { return automaton.cancelRegistration(now_ms); });
}

int32_t apssh_client_start_device_add(apssh_client* client, const char* email, uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        if (email == nullptr) return invalid("email is NULL");
        return automaton.startDeviceAdd(email, now_ms);
    });
}

int32_t apssh_client_confirm_device_add(apssh_client* client, const char* totp_code, uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        if (totp_code == nullptr) return invalid("totp_code is NULL");
        return automaton.confirmDeviceAdd(totp_code, now_ms);
    });
}

int32_t apssh_client_confirm_pairing_code(apssh_client* client, uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) { return automaton.confirmPairingCode(now_ms); });
}

int32_t apssh_client_discard_device_add(apssh_client* client) {
    return onClient(client, [&](control::ControlClient& automaton) { return automaton.discardDeviceAdd(); });
}

int32_t apssh_client_approve_device_add(apssh_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        const auto id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return automaton.approveDeviceAdd(id.value(), now_ms);
    });
}

int32_t apssh_client_reject_device_add(apssh_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        const auto id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return automaton.rejectDeviceAdd(id.value(), now_ms);
    });
}

int32_t apssh_client_connect(apssh_client* client, const uint8_t* target_device_id, size_t size, const char* application,
                             uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        if (application == nullptr) return invalid("application is NULL");
        const auto target = fixedArray<32>(target_device_id, size, "target_device_id");
        if (!target.ok()) return target.error();
        return automaton.connect(target.value(), application, now_ms);
    });
}

int32_t apssh_client_send_hello(apssh_client* client, uint64_t now_ms) {
    return onClient(client, [&](control::ControlClient& automaton) { return automaton.sendHello(now_ms); });
}

// ---- Automat relay ---------------------------------------------------------------------------------

int32_t apssh_server_create(const uint8_t* config_json, size_t config_size, uint64_t now_ms, apssh_server** out_server) {
    return guarded([&]() -> Status {
        if (out_server == nullptr) return invalid("out_server is NULL");
        *out_server = nullptr;
        const Result<Json> parsed = c_api::parseObject(view(config_json, config_size), "config");
        if (!parsed.ok()) return parsed.error();
        ObjectReader reader(parsed.value(), "config");

        auto handle = std::make_unique<apssh_server>();
        CommonConfig common;
        const Status common_status = readCommon(reader, common);
        if (!common_status.ok()) return common_status;
        const std::vector<uint8_t> service_private_key = reader.bytes("service_private_key");
        control::ControlServer::Config config;
        config.service_private_key = service_private_key;
        config.logger = &sharedLogger();
        config.node = reader.text("node");
        config.client_address = reader.text("client_address");
        const Status status = reader.finish();
        if (!status.ok()) return status;
        handle->random = std::move(common.random);
        config.random = handle->random.get();
        config.protocol_versions = common.protocol_versions;
        config.timing = common.timing;
        config.record_messages = common.record_messages;

        const LogScope scope(&handle->log);
        Result<std::unique_ptr<control::ControlServer>> created = control::ControlServer::create(config, now_ms);
        if (!created.ok()) return created.error();
        handle->server = created.take();
        *out_server = handle.release();
        return okStatus();
    });
}

void apssh_server_free(apssh_server* server) { delete server; }

int32_t apssh_server_receive(apssh_server* server, const uint8_t* data, size_t size, uint64_t now_ms) {
    return onServer(server, [&](control::ControlServer& automaton) { return automaton.receive(view(data, size), now_ms); });
}

int32_t apssh_server_take_output(apssh_server* server, apssh_buffer* out_data) {
    reset(out_data);
    return onServer(server, [&](control::ControlServer& automaton) { return give(out_data, ByteView(automaton.takeOutput())); });
}

int32_t apssh_server_tick(apssh_server* server, uint64_t now_ms) {
    return onServer(server, [&](control::ControlServer& automaton) {
        automaton.tick(now_ms);
        return okStatus();
    });
}

int32_t apssh_server_next_wake_ms(const apssh_server* server, uint64_t* out_ms) {
    return guarded([&]() -> Status {
        if (server == nullptr || out_ms == nullptr) return invalid("server or out_ms is NULL");
        *out_ms = server->server->nextWakeMs();
        return okStatus();
    });
}

int32_t apssh_server_transport_closed(apssh_server* server, const char* reason) {
    return onServer(server, [&](control::ControlServer& automaton) -> Status {
        const Result<control::CloseReason> parsed = c_api::transportCloseReason(reason == nullptr ? "" : reason);
        if (!parsed.ok()) return parsed.error();
        automaton.transportClosed(parsed.value());
        return okStatus();
    });
}

int32_t apssh_server_take_commands(apssh_server* server, apssh_buffer* out_json) {
    reset(out_json);
    return onServer(server, [&](control::ControlServer& automaton) {
        Json commands = Json::array();
        for (const control::ServerCommand& command : automaton.takeCommands()) commands.push_back(c_api::commandJson(command));
        return give(out_json, commands);
    });
}

int32_t apssh_server_complete(apssh_server* server, uint64_t command_id, const uint8_t* result_json, size_t result_size,
                              uint64_t now_ms) {
    return onServer(server, [&](control::ControlServer& automaton) -> Status {
        const Result<Json> parsed = c_api::parseObject(view(result_json, result_size), "result");
        if (!parsed.ok()) return parsed.error();
        const Result<control::CommandResult> result = c_api::commandResultFromJson(parsed.value());
        if (!result.ok()) return result.error();
        return automaton.complete(command_id, result.value(), now_ms);
    });
}

int32_t apssh_server_notify(apssh_server* server, const uint8_t* notification_json, size_t notification_size) {
    return onServer(server, [&](control::ControlServer& automaton) -> Status {
        const Result<Json> parsed = c_api::parseObject(view(notification_json, notification_size), "notification");
        if (!parsed.ok()) return parsed.error();
        const Result<control::Notification> notification = c_api::notificationFromJson(parsed.value());
        if (!notification.ok()) return notification.error();
        return automaton.notify(notification.value());
    });
}

int32_t apssh_server_close(apssh_server* server, const char* reason) {
    return onServer(server, [&](control::ControlServer& automaton) -> Status {
        const Result<control::ByeReason> parsed = c_api::byeReasonFromName(reason == nullptr ? "" : reason);
        if (!parsed.ok()) return parsed.error();
        automaton.close(parsed.value());
        return okStatus();
    });
}

int32_t apssh_server_take_log(apssh_server* server, apssh_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (server == nullptr) return invalid("server is NULL");
        return give(out_json, logJson(server->log));
    });
}

int32_t apssh_server_take_wire_messages(apssh_server* server, apssh_buffer* out_json) {
    reset(out_json);
    return onServer(server, [&](control::ControlServer& automaton) {
        return give(out_json, c_api::wireMessagesJson(automaton.takeWireMessages(), false));
    });
}

int32_t apssh_server_state(const apssh_server* server, apssh_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (server == nullptr) return invalid("server is NULL");
        const control::ControlServer& automaton = *server->server;
        const bool authenticated = automaton.isAuthenticated();
        return give(out_json,
                    Json{{"closed", automaton.isClosed()},
                         {"close_reason", c_api::closeReasonText(automaton.closeReason())},
                         {"authenticated", authenticated},
                         {"hello_done", automaton.helloDone()},
                         {"device_state", control::deviceStateName(automaton.deviceState())},
                         {"device_id", authenticated ? hexOf(automaton.deviceId()) : std::string()},
                         {"device_signing_key", authenticated ? hexOf(automaton.deviceSigningKey()) : std::string()},
                         {"realm", automaton.realm()},
                         {"user_id", automaton.userId()},
                         {"device_info", automaton.helloDone() ? c_api::deviceInfoJson(automaton.deviceInfo()) : Json(nullptr)}});
    });
}

}  // extern "C"
