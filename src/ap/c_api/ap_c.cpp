// @component ap_c
// @purpose   Implementace plocheho C API: nepruhledne objekty nad ControlClient, ControlServer a DeviceSession, prevod chyb na kody, log do fronty objektu.
// @depends   crypto, crypto_platform, log, ap_codec, ap_events, ap_secure, ap_identity, ap_control
// @thread    any
//
// Log: jadro pise do jednoho sdileneho loggeru procesu (bez konzole a souboru). Jeho odberatel
// zaznam ulozi do fronty objektu, nad kterym prave bezi volani C API na tomto vlakne (ukazatel v
// thread_local); mimo volani se zaznamy zahazuji. Logger::logFull dorucuje odberatelum na
// volajicim vlakne, takze poradi zaznamu = poradi kroku protokolu. Cas zaznamu neni ze systemovych
// hodin: je to cas posledniho volani nad objektem, ktere cas predalo (now_ms), aby byl log
// deterministicky i v case.
#include <ithaca/ap/ap_c.h>

#include "c_api_support.h"
#include "json_values.h"

#include <ithaca/ap/codec/text.h>
#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/control/control_server.h>
#include <ithaca/ap/events/event.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/random_source.h>
#include <ithaca/ap/secure/seal.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/platform_device_keys.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/crypto/x25519.h>
#include <ithaca/log/log.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <exception>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_set>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap;
using c_api::Json;
using c_api::ObjectReader;
using c_api::hexOf;
using crypto::ByteView;

static_assert(AP_INVALID_ARGUMENT == static_cast<int>(ErrorCode::InvalidArgument));
static_assert(AP_FORMAT == static_cast<int>(ErrorCode::Format));
static_assert(AP_TIMEOUT == static_cast<int>(ErrorCode::Timeout));
static_assert(AP_INTERNAL == static_cast<int>(ErrorCode::Internal));
static_assert(AP_VERIFICATION_FAILED == static_cast<int>(ErrorCode::VerificationFailed));

namespace {

using c_api::LogRecord;

thread_local int32_t                 t_last_error_code = AP_OK;
thread_local std::string             t_last_error_detail;
thread_local std::string             t_last_error;
thread_local std::vector<LogRecord>* t_log_sink = nullptr;
thread_local uint64_t                t_log_time_ms = 0;   // cas predany volanim, pod kterym zaznam vznika
// Fronta logu vlakna spojeni (ap_connection_*): zaznamy s casem systemu, pod zamkem fronty.
thread_local c_api::ThreadLog*       t_thread_log = nullptr;

// Sdileny logger procesu. Zamerne se nikdy nerusi: ma vlastni vlakno a jeho ukonceni pri
// uvolnovani sdilene knihovny by na Windows uvizlo.
log::Logger& sharedLogger() {
    static log::Logger* logger = [] {
        auto* created = new log::Logger();
        created->setConsole(false);
        created->setMinSeverity(log::Severity::Debug);
        created->addSubscriber([](const log::LogEntry& entry) {
            if (t_log_sink != nullptr) {
                t_log_sink->push_back({static_cast<long long>(t_log_time_ms * 1000), entry.topic,
                                       log::severity_to_string(entry.sev), entry.message});
            } else if (t_thread_log != nullptr) {
                const long long now_us = std::chrono::duration_cast<std::chrono::microseconds>(
                                             std::chrono::system_clock::now().time_since_epoch())
                                             .count();
                const std::lock_guard<std::mutex> lock(t_thread_log->mutex);
                t_thread_log->records.push_back({now_us, entry.topic, log::severity_to_string(entry.sev), entry.message});
            }
        });
        return created;
    }();
    return *logger;
}

// Po dobu volani smeruje zaznamy logu do fronty objektu.
class LogScope {
public:
    LogScope(std::vector<LogRecord>* sink, uint64_t time_ms) : previous_(t_log_sink), previous_time_ms_(t_log_time_ms) {
        t_log_sink = sink;
        t_log_time_ms = time_ms;
    }
    ~LogScope() {
        t_log_sink = previous_;
        t_log_time_ms = previous_time_ms_;
    }
    LogScope(const LogScope&) = delete;
    LogScope& operator=(const LogScope&) = delete;

private:
    std::vector<LogRecord>* previous_;
    uint64_t                previous_time_ms_;
};

Error invalid(const char* message) { return makeError(ErrorCode::InvalidArgument, message); }

const char* errorCategoryName(int32_t code) noexcept {
    switch (static_cast<ErrorCode>(code)) {
        case ErrorCode::Ok:                 return "ok";
        case ErrorCode::InvalidArgument:
        case ErrorCode::Unsupported:        return "usage";
        case ErrorCode::NotFound:           return "not_found";
        case ErrorCode::Io:                 return "io";
        case ErrorCode::Format:             return "format";
        case ErrorCode::Busy:
        case ErrorCode::Timeout:            return "transient";
        case ErrorCode::Cancelled:          return "cancelled";
        case ErrorCode::Device:             return "hardware";
        case ErrorCode::Internal:           return "internal";
        case ErrorCode::VerificationFailed: return "security";
    }
    return "unknown";
}

int32_t finish(const Status& status) {
    t_last_error_code = static_cast<int32_t>(status.code);
    t_last_error_detail = status.ok() ? std::string() : status.message;
    t_last_error = status.ok() ? std::string() : errorText(status);
    return t_last_error_code;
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
            return AP_INTERNAL;
        }
    } catch (...) {
        return AP_INTERNAL;
    }
}

Status give(ap_buffer* out, const uint8_t* data, size_t size) {
    if (out == nullptr) return invalid("output buffer is NULL");
    auto* memory = static_cast<uint8_t*>(std::malloc(size == 0 ? 1 : size));
    if (memory == nullptr) return makeError(ErrorCode::Internal, "out of memory");
    if (size != 0) std::memcpy(memory, data, size);
    out->data = memory;
    out->size = size;
    return okStatus();
}
Status give(ap_buffer* out, ByteView bytes) { return give(out, bytes.data(), bytes.size()); }
Status give(ap_buffer* out, std::string_view text) {
    return give(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
}
Status give(ap_buffer* out, const Json& value) {
    return give(out, std::string_view(value.dump(-1, ' ', false, Json::error_handler_t::replace)));
}

void reset(ap_buffer* out) {
    if (out != nullptr) {
        out->data = nullptr;
        out->size = 0;
    }
}

Result<ByteView> view(const uint8_t* data, size_t size) {
    if (data == nullptr && size != 0) return invalid("data is NULL with non-zero size");
    return data == nullptr ? ByteView() : ByteView(data, size);
}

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

// Hodnoty poli udalosti z objektu JSON {jmeno pole: hodnota} v poradi popisu pole (katalog
// protokolu i aplikace). Chybejici text = "" (pole pridane do katalogu nerozbije starsiho volajiciho);
// ostatni typy chybet nesmeji, nezname pole je chyba (reader.finish()).
template <typename FieldAt>
std::vector<events::Field> eventFieldsFromJson(ObjectReader& reader, size_t field_count, FieldAt&& field_at) {
    std::vector<events::Field> fields;
    for (size_t index = 0; index < field_count; ++index) {
        const events::FieldInfo field = field_at(index);
        const char* name = field.name;
        switch (field.type) {
            case events::FieldType::Text:
                fields.push_back(events::Field::text(reader.textOr(name, "")));
                break;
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
    return fields;
}

// Typ pole katalogu aplikace z textu ("text", ..., "enum:<jmeno>" - jmeno vraci v `enum_name`).
bool fieldTypeFromName(std::string_view text, events::FieldType& type, std::string& enum_name) {
    static constexpr events::FieldType kTypes[] = {events::FieldType::Text,  events::FieldType::Integer,
                                                   events::FieldType::Boolean, events::FieldType::Seconds,
                                                   events::FieldType::Id16,  events::FieldType::Id32,
                                                   events::FieldType::Fingerprint};
    for (const events::FieldType candidate : kTypes) {
        if (text == fieldTypeName(candidate)) {
            type = candidate;
            return true;
        }
    }
    if (text.substr(0, 5) == "enum:" && text.size() > 5) {
        type = events::FieldType::Enum;
        enum_name = std::string(text.substr(5));
        return true;
    }
    return false;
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

// Adapter C ABI vtable ap_device_keys_callbacks na crypto::DeviceKeys.
// Kontroluje meze, platnost bodu P-256 a bezpecne nuluje docasne citlive buffery (secureZero).
class CallbackDeviceKeys final : public crypto::DeviceKeys {
public:
    static Result<std::shared_ptr<CallbackDeviceKeys>> create(const ap_device_keys_callbacks* callbacks) {
        if (callbacks == nullptr) return invalid("callbacks is NULL");
        if (callbacks->signing_public_key == nullptr || callbacks->agreement_public_key == nullptr ||
            callbacks->sign == nullptr || callbacks->agree == nullptr) {
            return invalid("signing_public_key, agreement_public_key, sign and agree callbacks are required");
        }
        std::array<uint8_t, crypto::kP256PublicKeySize> signing_raw{};
        const int32_t sig_rc = callbacks->signing_public_key(callbacks->user_data, signing_raw.data(), signing_raw.size());
        if (sig_rc != AP_OK) {
            return makeError(ErrorCode::Device, "external device keys signing_public_key callback failed");
        }
        const Result<crypto::P256PublicKey> signing_key = crypto::p256ParsePublicKey(signing_raw);
        if (!signing_key.ok()) return signing_key.error();

        std::array<uint8_t, crypto::kP256PublicKeySize> agree_raw{};
        const int32_t agree_rc = callbacks->agreement_public_key(callbacks->user_data, agree_raw.data(), agree_raw.size());
        if (agree_rc != AP_OK) {
            return makeError(ErrorCode::Device, "external device keys agreement_public_key callback failed");
        }
        const Result<crypto::P256PublicKey> agree_key = crypto::p256ParsePublicKey(agree_raw);
        if (!agree_key.ok()) return agree_key.error();

        std::string store_name = "external";
        if (callbacks->key_store_name != nullptr) {
            const char* name = callbacks->key_store_name(callbacks->user_data);
            if (name != nullptr && name[0] != '\0') store_name = name;
        }
        return std::shared_ptr<CallbackDeviceKeys>(
            new CallbackDeviceKeys(*callbacks, signing_key.value(), agree_key.value(), std::move(store_name)));
    }

    ~CallbackDeviceKeys() override {
        if (armed_ && callbacks_.destroy != nullptr) callbacks_.destroy(callbacks_.user_data);
        crypto::secureZero(&callbacks_, sizeof(callbacks_));
    }

    void arm() noexcept { armed_ = true; }

    const std::string& keyStoreName() const noexcept { return key_store_name_; }

    Result<crypto::P256Signature> sign(ByteView message) override {
        crypto::P256Signature signature{};
        const uint8_t dummy = 0;
        const uint8_t* ptr = message.empty() ? &dummy : message.data();
        const int32_t rc = callbacks_.sign(callbacks_.user_data, ptr, message.size(), signature.data(), signature.size());
        if (rc != AP_OK) {
            crypto::secureZero(signature.data(), signature.size());
            return makeError(ErrorCode::Device, "external device keys sign callback failed");
        }
        Result<crypto::P256Signature> normalized = crypto::p256NormalizeLowS(signature);
        crypto::secureZero(signature.data(), signature.size());
        if (!normalized.ok()) return normalized.error();
        return normalized.take();
    }

    crypto::P256PublicKey signingPublicKey() const override { return signing_public_key_; }

    Result<crypto::SecretBytes> agree(ByteView peer_public_key) override {
        if (peer_public_key.size() != crypto::kP256PublicKeySize) {
            return invalid("peer_public_key must be 65 bytes");
        }
        const Result<crypto::P256PublicKey> validated = crypto::p256ParsePublicKey(peer_public_key);
        if (!validated.ok()) return validated.error();

        std::array<uint8_t, crypto::kP256SharedSecretSize> raw_secret{};
        const int32_t rc = callbacks_.agree(callbacks_.user_data, peer_public_key.data(), peer_public_key.size(),
                                            raw_secret.data(), raw_secret.size());
        if (rc != AP_OK) {
            crypto::secureZero(raw_secret.data(), raw_secret.size());
            return makeError(ErrorCode::Device, "external device keys agree callback failed");
        }
        static constexpr std::array<uint8_t, crypto::kP256SharedSecretSize> kZero32{};
        if (crypto::constantTimeEqual(raw_secret, kZero32)) {
            crypto::secureZero(raw_secret.data(), raw_secret.size());
            return makeError(ErrorCode::Device, "external device keys agree returned all-zero secret");
        }
        crypto::SecretBytes secret(raw_secret.size());
        std::memcpy(secret.mutableView().data(), raw_secret.data(), raw_secret.size());
        crypto::secureZero(raw_secret.data(), raw_secret.size());
        return secret;
    }

    crypto::P256PublicKey keyAgreementPublicKey() const override { return agreement_public_key_; }

    Status deleteStoredKeys() override {
        if (callbacks_.delete_keys == nullptr) {
            return makeError(ErrorCode::Unsupported, "external device keys do not support delete_keys");
        }
        const int32_t rc = callbacks_.delete_keys(callbacks_.user_data);
        if (rc == AP_OK) return okStatus();
        const ErrorCode mapped =
            (rc >= 1 && rc <= static_cast<int32_t>(ErrorCode::VerificationFailed)) ? static_cast<ErrorCode>(rc)
                                                                                    : ErrorCode::Device;
        return makeError(mapped, "external device keys delete_keys callback failed");
    }

private:
    CallbackDeviceKeys(ap_device_keys_callbacks callbacks, crypto::P256PublicKey signing_public_key,
                       crypto::P256PublicKey agreement_public_key, std::string key_store_name)
        : callbacks_(callbacks),
          signing_public_key_(signing_public_key),
          agreement_public_key_(agreement_public_key),
          key_store_name_(std::move(key_store_name)) {}

    ap_device_keys_callbacks callbacks_{};
    crypto::P256PublicKey    signing_public_key_{};
    crypto::P256PublicKey    agreement_public_key_{};
    std::string              key_store_name_;
    bool                     armed_ = false;
};

}  // namespace

struct ap_device_keys {
    std::shared_ptr<crypto::DeviceKeys> keys;
    crypto::SoftwareDeviceKeys*         software_keys = nullptr;   // neowning, jen pro serialize_for_tests
};

// `now_ms` = cas posledniho volani, ktere cas predalo; nesou ho zaznamy logu.
struct ap_client {
    std::unique_ptr<secure::QueuedRandomSource> random;
    std::unique_ptr<control::ControlClient>     client;
    std::vector<LogRecord>                      log;
    uint64_t                                    now_ms = 0;
};

struct ap_server {
    std::unique_ptr<secure::QueuedRandomSource> random;
    std::unique_ptr<control::ControlServer>     server;
    std::vector<LogRecord>                      log;
    uint64_t                                    now_ms = 0;
};

struct ap_session {
    std::unique_ptr<secure::QueuedRandomSource> random;
    std::unique_ptr<control::DeviceSession>     session;
    std::vector<LogRecord>                      log;
    uint64_t                                    now_ms = 0;
};

// Katalog udalosti aplikace nacteny z JSON: vlastni kopie textu (deque = stale adresy) a tabulky
// EventSpec / FieldInfo, nad kterymi pracuje events::EventCatalog.
struct ap_app_catalog {
    std::deque<std::string>                       strings;
    std::deque<std::vector<const char*>>          enum_values;
    std::deque<std::vector<events::FieldInfo>>    fields;
    std::vector<events::EventSpec>                events;
    events::EventCatalog                          catalog;

    const char* keep(std::string text) { return strings.emplace_back(std::move(text)).c_str(); }
};

// ---- Pomucky sdilene se soubory C API nad siti (c_api_support.h) ---------------------------------------

namespace ithaca::ap::c_api {

log::Logger& coreLogger() { return sharedLogger(); }

void setThreadLog(ThreadLog* log) noexcept { t_thread_log = log; }

Json takeLogJson(std::vector<LogRecord>& records) { return logJson(records); }

int32_t finishCall(const Status& status) { return finish(status); }

Status giveBytes(ap_buffer* out, crypto::ByteView bytes) { return give(out, bytes); }
Status giveText(ap_buffer* out, std::string_view text) { return give(out, text); }
Status giveJson(ap_buffer* out, const Json& value) { return give(out, value); }
void   resetBuffer(ap_buffer* out) noexcept { reset(out); }
Result<crypto::ByteView> viewOf(const uint8_t* data, size_t size) { return view(data, size); }

Result<std::shared_ptr<crypto::DeviceKeys>> makeCallbackDeviceKeys(const ap_device_keys_callbacks* callbacks,
                                                                   std::string& out_key_store_name,
                                                                   std::function<void()>& out_arm) {
    auto created = CallbackDeviceKeys::create(callbacks);
    if (!created.ok()) return created.error();
    std::shared_ptr<CallbackDeviceKeys> ptr = created.take();
    out_key_store_name = ptr->keyStoreName();
    out_arm = [ptr]() noexcept { ptr->arm(); };
    return std::static_pointer_cast<crypto::DeviceKeys>(std::move(ptr));
}

Status readClientConfig(ObjectReader& reader, const ap_device_keys* keys, control::ControlClient::Config& config,
                        std::unique_ptr<secure::QueuedRandomSource>& random) {
    if (keys == nullptr) return invalid("keys is NULL");
    CommonConfig common;
    const Status common_status = readCommon(reader, common);
    if (!common_status.ok()) return common_status;
    config.service_key = reader.fixed<32>("service_key");
    config.device_keys = keys->keys.get();
    config.logger = &sharedLogger();
    config.realm = reader.text("realm");
    config.allow_phone_user_key = reader.booleanOr("allow_phone_user_key", false);
    config.require_pairing_commitment = reader.booleanOr("require_pairing_commitment", false);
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
    random = std::move(common.random);
    config.random = random.get();
    config.protocol_versions = common.protocol_versions;
    config.timing = common.timing;
    config.record_messages = common.record_messages;
    return okStatus();
}

namespace {
struct WakeTargets {
    std::mutex                      mutex;
    std::unordered_set<const void*> live;
};
WakeTargets& wakeTargets() {
    static WakeTargets* targets = new WakeTargets();   // zamerne nikdy neuvolneno (wake po konci main)
    return *targets;
}
}  // namespace

void registerWakeTarget(const void* handle) {
    WakeTargets& targets = wakeTargets();
    const std::lock_guard<std::mutex> lock(targets.mutex);
    targets.live.insert(handle);
}

void unregisterWakeTarget(const void* handle) {
    WakeTargets& targets = wakeTargets();
    const std::lock_guard<std::mutex> lock(targets.mutex);
    targets.live.erase(handle);
}

bool wakeIfLive(const void* handle, const std::function<void()>& wake) {
    WakeTargets& targets = wakeTargets();
    const std::lock_guard<std::mutex> lock(targets.mutex);
    if (targets.live.count(handle) == 0) return false;
    wake();   // jen zamek fronty relace a notify - kratke, neblokuje
    return true;
}

}  // namespace ithaca::ap::c_api

namespace {

// Spolecny tvar operaci automatu zarizeni: kontrola objektu, log do fronty, volani.
template <typename Body>
int32_t onClient(ap_client* client, Body&& body) noexcept {
    return guarded([&]() -> Status {
        if (client == nullptr) return invalid("client is NULL");
        const LogScope scope(&client->log, client->now_ms);
        return body(*client->client);
    });
}

// Operace, ktera predava cas: zapamatuje si ho pro zaznamy logu.
template <typename Body>
int32_t onClientAt(ap_client* client, uint64_t now_ms, Body&& body) noexcept {
    if (client != nullptr) client->now_ms = now_ms;
    return onClient(client, std::forward<Body>(body));
}

template <typename Body>
int32_t onServer(ap_server* server, Body&& body) noexcept {
    return guarded([&]() -> Status {
        if (server == nullptr) return invalid("server is NULL");
        const LogScope scope(&server->log, server->now_ms);
        return body(*server->server);
    });
}

template <typename Body>
int32_t onServerAt(ap_server* server, uint64_t now_ms, Body&& body) noexcept {
    if (server != nullptr) server->now_ms = now_ms;
    return onServer(server, std::forward<Body>(body));
}

template <typename Body>
int32_t onSession(ap_session* session, Body&& body) noexcept {
    return guarded([&]() -> Status {
        if (session == nullptr) return invalid("session is NULL");
        const LogScope scope(&session->log, session->now_ms);
        return body(*session->session);
    });
}

template <typename Body>
int32_t onSessionAt(ap_session* session, uint64_t now_ms, Body&& body) noexcept {
    if (session != nullptr) session->now_ms = now_ms;
    return onSession(session, std::forward<Body>(body));
}

Json sessionStateJson(const control::DeviceSession& session) {
    const char* state = "closed";
    switch (session.state()) {
        case control::DeviceSession::State::Handshake: state = "handshake"; break;
        case control::DeviceSession::State::Open:      state = "open"; break;
        case control::DeviceSession::State::Closed:    state = "closed"; break;
    }
    const identity::DeviceListKeeper& keeper = session.deviceList();
    return Json{{"state", state},
                {"role", control::sessionRoleName(session.role())},
                {"session_id", hexOf(session.sessionId())},
                {"leg_node", session.legNode()},
                {"device_id", hexOf(session.deviceId())},
                {"peer_device_id", hexOf(session.peerDeviceId())},
                {"device_list_version", keeper.hasList() ? keeper.list().version : 0},
                {"signed_device_list", keeper.hasList() ? hexOf(keeper.signedList()) : std::string()},
                {"bytes_sent", session.bytesSent()},
                {"bytes_received", session.bytesReceived()}};
}

// Udaje parovani pro ap-add-account/1 z bajtu C API (pevne delky).
Result<secure::AddAccountBinding> addAccountBinding(const uint8_t* pairing_id, size_t pairing_id_size,
                                                    const uint8_t* nonce_a, size_t nonce_a_size, const uint8_t* nonce_b,
                                                    size_t nonce_b_size, const uint8_t* signing_key,
                                                    size_t signing_key_size, const uint8_t* key_agreement_key,
                                                    size_t key_agreement_key_size) {
    const auto id = fixedArray<secure::kPairingIdSize>(pairing_id, pairing_id_size, "pairing_id");
    if (!id.ok()) return id.error();
    const auto a = fixedArray<secure::kPairingNonceSize>(nonce_a, nonce_a_size, "nonce_a");
    if (!a.ok()) return a.error();
    const auto b = fixedArray<secure::kPairingNonceSize>(nonce_b, nonce_b_size, "nonce_b");
    if (!b.ok()) return b.error();
    const auto signing = fixedArray<65>(signing_key, signing_key_size, "signing_key");
    if (!signing.ok()) return signing.error();
    const auto agreement = fixedArray<65>(key_agreement_key, key_agreement_key_size, "key_agreement_key");
    if (!agreement.ok()) return agreement.error();
    secure::AddAccountBinding binding;
    binding.pairing_id = id.value();
    binding.nonce_a = a.value();
    binding.nonce_b = b.value();
    binding.signing_key = signing.value();
    binding.key_agreement_key = agreement.value();
    return binding;
}

}  // namespace

extern "C" {

// ---- Obecne ----------------------------------------------------------------------------------------

uint32_t ap_api_version(void) { return AP_API_VERSION; }

void ap_buffer_free(ap_buffer* buffer) {
    if (buffer == nullptr) return;
    if (buffer->data != nullptr && buffer->size != 0) crypto::secureZero(buffer->data, buffer->size);
    std::free(buffer->data);
    buffer->data = nullptr;
    buffer->size = 0;
}

int32_t ap_last_error(ap_buffer* out_text) {
    reset(out_text);
    if (out_text == nullptr) return AP_INVALID_ARGUMENT;
    try {
        const std::string text = t_last_error;   // give() pres finish() by text prepsal
        return static_cast<int32_t>(give(out_text, std::string_view(text)).code);
    } catch (...) {
        return AP_INTERNAL;
    }
}

int32_t ap_last_error_json(ap_buffer* out_json) {
    reset(out_json);
    if (out_json == nullptr) return AP_INVALID_ARGUMENT;
    try {
        const int32_t     code = t_last_error_code;
        const std::string detail = t_last_error_detail;
        return static_cast<int32_t>(
            give(out_json, Json{{"code", code},
                                {"error_name", ap_error_name(code)},
                                {"category", errorCategoryName(code)},
                                {"detail", detail}})
                .code);
    } catch (...) {
        return AP_INTERNAL;
    }
}

const char* ap_error_name(int32_t code) {
    if (code < 0 || code > static_cast<int32_t>(ErrorCode::VerificationFailed)) return "Unknown";
    return errorCodeName(static_cast<ErrorCode>(code));
}

// ---- Softwarove klice zarizeni ---------------------------------------------------------------------

int32_t ap_device_keys_generate(ap_device_keys** out_keys) {
    return guarded([&]() -> Status {
        if (out_keys == nullptr) return invalid("out_keys is NULL");
        *out_keys = nullptr;
        auto keys = crypto::SoftwareDeviceKeys::generate();
        if (!keys.ok()) return keys.error();
        std::shared_ptr<crypto::SoftwareDeviceKeys> owned(keys.take().release());
        crypto::SoftwareDeviceKeys* raw = owned.get();
        *out_keys = new ap_device_keys{std::move(owned), raw};
        return okStatus();
    });
}

int32_t ap_device_keys_from_serialized(const uint8_t* data, size_t size, ap_device_keys** out_keys) {
    return guarded([&]() -> Status {
        if (out_keys == nullptr) return invalid("out_keys is NULL");
        *out_keys = nullptr;
        const Result<ByteView> bytes = view(data, size);
        if (!bytes.ok()) return bytes.error();
        auto keys = crypto::SoftwareDeviceKeys::fromSerialized(bytes.value());
        if (!keys.ok()) return keys.error();
        std::shared_ptr<crypto::SoftwareDeviceKeys> owned(keys.take().release());
        crypto::SoftwareDeviceKeys* raw = owned.get();
        *out_keys = new ap_device_keys{std::move(owned), raw};
        return okStatus();
    });
}

int32_t ap_device_keys_from_callbacks(const ap_device_keys_callbacks* callbacks, ap_device_keys** out_keys) {
    return guarded([&]() -> Status {
        if (out_keys == nullptr) return invalid("out_keys is NULL");
        *out_keys = nullptr;
        auto adapter = CallbackDeviceKeys::create(callbacks);
        if (!adapter.ok()) return adapter.error();
        std::shared_ptr<CallbackDeviceKeys> ptr = adapter.take();
        *out_keys = new ap_device_keys{std::static_pointer_cast<crypto::DeviceKeys>(ptr), nullptr};
        ptr->arm();
        return okStatus();
    });
}

int32_t ap_device_keys_serialize_for_tests(const ap_device_keys* keys, ap_buffer* out_data) {
    reset(out_data);
    return guarded([&]() -> Status {
        if (keys == nullptr) return invalid("keys is NULL");
        if (keys->software_keys == nullptr) {
            return makeError(ErrorCode::Unsupported, "external device keys cannot be serialized");
        }
        const crypto::SecretBytes serialized = keys->software_keys->serializeForTests();
        return give(out_data, serialized.view());
    });
}

int32_t ap_device_keys_describe(const ap_device_keys* keys, ap_buffer* out_json) {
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

int32_t ap_device_keys_describe_for_account(const ap_device_keys* keys, const char* realm, const char* user_id,
                                            ap_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (keys == nullptr) return invalid("keys is NULL");
        if (realm == nullptr || user_id == nullptr) return invalid("realm or user_id is NULL");
        const Result<secure::DeviceId> device_id = secure::deviceIdOf(keys->keys->signingPublicKey());
        if (!device_id.ok()) return device_id.error();
        const Result<crypto::P256Signature> signature =
            secure::signKeyAgreementKeyForAccount(*keys->keys, realm, user_id);
        if (!signature.ok()) return signature.error();
        return give(out_json, Json{{"signing_key", hexOf(keys->keys->signingPublicKey())},
                                   {"key_agreement_key", hexOf(keys->keys->keyAgreementPublicKey())},
                                   {"key_agreement_signature", hexOf(signature.value())},
                                   {"device_id", hexOf(device_id.value())}});
    });
}

int32_t ap_device_keys_delete_hardware(ap_device_keys* keys) {
    return guarded([&]() -> Status {
        if (keys == nullptr) return invalid("keys is NULL");
        return keys->keys->deleteStoredKeys();
    });
}

void ap_device_keys_free(ap_device_keys* keys) { delete keys; }

int32_t ap_p256_der_to_raw64(const uint8_t* der_sig, size_t der_size, ap_buffer* out_raw64) {
    reset(out_raw64);
    return guarded([&]() -> Status {
        if (out_raw64 == nullptr) return invalid("out_raw64 is NULL");
        if (der_sig == nullptr) return invalid("der_sig is NULL");
        const Result<ByteView> bytes = view(der_sig, der_size);
        if (!bytes.ok()) return bytes.error();
        const Result<crypto::P256Signature> converted = crypto::p256DerToRaw64LowS(bytes.value());
        if (!converted.ok()) return converted.error();
        return give(out_raw64, ByteView(converted.value()));
    });
}

// ---- Zapeceteni pro zarizeni (offline schranka) -----------------------------------------------------

size_t ap_seal_to_device_overhead_bytes(void) { return secure::kSealToDeviceOverheadBytes; }

int32_t ap_seal_to_device(const uint8_t* plaintext, size_t plaintext_size, const uint8_t* associated_data,
                          size_t associated_data_size, const uint8_t* recipient_device_id, size_t device_id_size,
                          const uint8_t* key_agreement_key, size_t key_agreement_key_size, ap_buffer* out_sealed) {
    reset(out_sealed);
    return guarded([&]() -> Status {
        if (out_sealed == nullptr) return invalid("out_sealed is NULL");
        const Result<ByteView> data = view(plaintext, plaintext_size);
        if (!data.ok()) return data.error();
        const Result<ByteView> aad = view(associated_data, associated_data_size);
        if (!aad.ok()) return aad.error();
        const auto device_id = fixedArray<32>(recipient_device_id, device_id_size, "recipient_device_id");
        if (!device_id.ok()) return device_id.error();
        const auto key = fixedArray<65>(key_agreement_key, key_agreement_key_size, "key_agreement_key");
        if (!key.ok()) return key.error();
        const Result<std::vector<uint8_t>> sealed =
            secure::sealToDevice(data.value(), aad.value(), device_id.value(), key.value());
        if (!sealed.ok()) return sealed.error();
        return give(out_sealed, ByteView(sealed.value()));
    });
}

int32_t ap_verify_key_agreement_signature(const uint8_t* signing_key, size_t signing_key_size,
                                          const uint8_t* key_agreement_key, size_t key_agreement_key_size,
                                          const uint8_t* signature, size_t signature_size) {
    return guarded([&]() -> Status {
        const auto signing = fixedArray<65>(signing_key, signing_key_size, "signing_key");
        if (!signing.ok()) return signing.error();
        const auto agreement = fixedArray<65>(key_agreement_key, key_agreement_key_size, "key_agreement_key");
        if (!agreement.ok()) return agreement.error();
        const auto proof = fixedArray<64>(signature, signature_size, "key_agreement_signature");
        if (!proof.ok()) return proof.error();
        return secure::verifyKeyAgreementSignature(signing.value(), agreement.value(), proof.value());
    });
}

int32_t ap_verify_key_agreement_signature_for_account(const uint8_t* signing_key, size_t signing_key_size,
                                                      const uint8_t* key_agreement_key, size_t key_agreement_key_size,
                                                      const char* realm, const char* user_id, const uint8_t* signature,
                                                      size_t signature_size) {
    return guarded([&]() -> Status {
        if (realm == nullptr || user_id == nullptr) return invalid("realm or user_id is NULL");
        const auto signing = fixedArray<65>(signing_key, signing_key_size, "signing_key");
        if (!signing.ok()) return signing.error();
        const auto agreement = fixedArray<65>(key_agreement_key, key_agreement_key_size, "key_agreement_key");
        if (!agreement.ok()) return agreement.error();
        const auto proof = fixedArray<64>(signature, signature_size, "key_agreement_signature");
        if (!proof.ok()) return proof.error();
        return secure::verifyKeyAgreementSignatureForAccount(signing.value(), agreement.value(), realm, user_id,
                                                             proof.value());
    });
}

int32_t ap_sign_add_account(const uint8_t* user_private_key, size_t user_private_key_size, const uint8_t* pairing_id,
                            size_t pairing_id_size, const uint8_t* nonce_a, size_t nonce_a_size, const uint8_t* nonce_b,
                            size_t nonce_b_size, const uint8_t* signing_key, size_t signing_key_size,
                            const uint8_t* key_agreement_key, size_t key_agreement_key_size, const char* realm,
                            const char* user_id, ap_buffer* out_signature) {
    reset(out_signature);
    return guarded([&]() -> Status {
        if (out_signature == nullptr) return invalid("out_signature is NULL");
        if (realm == nullptr || user_id == nullptr) return invalid("realm or user_id is NULL");
        // Pohled na pamet volajiciho (bez kopie soukromeho klice, kterou by bylo treba nulovat).
        const Result<ByteView> private_key = view(user_private_key, user_private_key_size);
        if (!private_key.ok()) return private_key.error();
        if (private_key.value().size() != 32) return invalid("user_private_key must be 32 bytes");
        const Result<secure::AddAccountBinding> binding =
            addAccountBinding(pairing_id, pairing_id_size, nonce_a, nonce_a_size, nonce_b, nonce_b_size, signing_key,
                              signing_key_size, key_agreement_key, key_agreement_key_size);
        if (!binding.ok()) return binding.error();
        const Result<crypto::P256Signature> signature =
            secure::signAddAccount(private_key.value(), binding.value(), realm, user_id);
        if (!signature.ok()) return signature.error();
        return give(out_signature, ByteView(signature.value()));
    });
}

int32_t ap_verify_add_account(const uint8_t* user_public_key, size_t user_public_key_size, const uint8_t* pairing_id,
                              size_t pairing_id_size, const uint8_t* nonce_a, size_t nonce_a_size,
                              const uint8_t* nonce_b, size_t nonce_b_size, const uint8_t* signing_key,
                              size_t signing_key_size, const uint8_t* key_agreement_key, size_t key_agreement_key_size,
                              const char* realm, const char* user_id, const uint8_t* signature, size_t signature_size) {
    return guarded([&]() -> Status {
        if (realm == nullptr || user_id == nullptr) return invalid("realm or user_id is NULL");
        const auto public_key = fixedArray<65>(user_public_key, user_public_key_size, "user_public_key");
        if (!public_key.ok()) return public_key.error();
        const Result<secure::AddAccountBinding> binding =
            addAccountBinding(pairing_id, pairing_id_size, nonce_a, nonce_a_size, nonce_b, nonce_b_size, signing_key,
                              signing_key_size, key_agreement_key, key_agreement_key_size);
        if (!binding.ok()) return binding.error();
        const auto proof = fixedArray<64>(signature, signature_size, "signature");
        if (!proof.ok()) return proof.error();
        return secure::verifyAddAccount(public_key.value(), binding.value(), realm, user_id, proof.value());
    });
}

int32_t ap_open_from_device(const ap_device_keys* keys, const uint8_t* sealed, size_t sealed_size,
                            const uint8_t* associated_data, size_t associated_data_size, ap_buffer* out_plaintext) {
    reset(out_plaintext);
    return guarded([&]() -> Status {
        if (keys == nullptr) return invalid("keys is NULL");
        if (out_plaintext == nullptr) return invalid("out_plaintext is NULL");
        const Result<ByteView> input = view(sealed, sealed_size);
        if (!input.ok()) return input.error();
        const Result<ByteView> aad = view(associated_data, associated_data_size);
        if (!aad.ok()) return aad.error();
        const Result<crypto::SecretBytes> opened = secure::openFromDevice(input.value(), aad.value(), *keys->keys);
        if (!opened.ok()) return opened.error();
        return give(out_plaintext, opened.value().view());
    });
}

// ---- Klic sluzby relay -----------------------------------------------------------------------------

int32_t ap_service_key_generate(ap_buffer* out_private_key) {
    reset(out_private_key);
    return guarded([&]() -> Status {
        const Result<crypto::X25519KeyPair> pair = crypto::x25519GenerateKeyPair();
        if (!pair.ok()) return pair.error();
        return give(out_private_key, pair.value().private_key.view());
    });
}

int32_t ap_service_public_key(const uint8_t* private_key, size_t size, ap_buffer* out_public_key) {
    reset(out_public_key);
    return guarded([&]() -> Status {
        const Result<ByteView> bytes = view(private_key, size);
        if (!bytes.ok()) return bytes.error();
        const Result<crypto::X25519KeyPair> pair = crypto::x25519KeyPairFromPrivateKey(bytes.value());
        if (!pair.ok()) return pair.error();
        return give(out_public_key, ByteView(pair.value().public_key));
    });
}

// ---- Otisky, parovaci kod, seznam zarizeni ---------------------------------------------------------

int32_t ap_fingerprint(const char* role, const uint8_t* key, size_t key_size, ap_buffer* out_fingerprint) {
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

int32_t ap_fingerprint_text(const uint8_t* fingerprint, size_t size, const char* form, ap_buffer* out_text) {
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

int32_t ap_pairing_commit(const uint8_t* signing_key, size_t signing_key_size, const uint8_t* key_agreement_key,
                          size_t key_agreement_key_size, const uint8_t* nonce_b, size_t nonce_b_size, ap_buffer* out_commit) {
    reset(out_commit);
    return guarded([&]() -> Status {
        const auto signing = fixedArray<65>(signing_key, signing_key_size, "signing_key");
        if (!signing.ok()) return signing.error();
        const auto agreement = fixedArray<65>(key_agreement_key, key_agreement_key_size, "key_agreement_key");
        if (!agreement.ok()) return agreement.error();
        const auto nonce = fixedArray<32>(nonce_b, nonce_b_size, "nonce_b");
        if (!nonce.ok()) return nonce.error();
        const Result<secure::PairingCommit> commit = secure::pairingCommit(signing.value(), agreement.value(), nonce.value());
        if (!commit.ok()) return commit.error();
        return give(out_commit, crypto::ByteView(commit.value()));
    });
}

int32_t ap_pairing_verify_commit(const uint8_t* commit, size_t commit_size, const uint8_t* signing_key, size_t signing_key_size,
                                 const uint8_t* key_agreement_key, size_t key_agreement_key_size, const uint8_t* nonce_b,
                                 size_t nonce_b_size) {
    return guarded([&]() -> Status {
        const auto expected = fixedArray<32>(commit, commit_size, "commit");
        if (!expected.ok()) return expected.error();
        const auto signing = fixedArray<65>(signing_key, signing_key_size, "signing_key");
        if (!signing.ok()) return signing.error();
        const auto agreement = fixedArray<65>(key_agreement_key, key_agreement_key_size, "key_agreement_key");
        if (!agreement.ok()) return agreement.error();
        const auto nonce = fixedArray<32>(nonce_b, nonce_b_size, "nonce_b");
        if (!nonce.ok()) return nonce.error();
        return secure::verifyPairingCommit(expected.value(), signing.value(), agreement.value(), nonce.value());
    });
}

}  // extern "C" (pomocne funkce nize nesmi mit C vazbu)

namespace {

// Spolecne vstupy ap_pairing_sas / qr_*: JSON s hex poli; `with_nonces` = sas, jinak QR (commit).
struct PairingParams {
    secure::PairingId     pairing_id{};
    crypto::P256PublicKey signing_key{};
    crypto::P256PublicKey key_agreement_key{};
    crypto::P256PublicKey user_public_key{};
    secure::PairingNonce  nonce_a{};
    secure::PairingNonce  nonce_b{};
    secure::PairingCommit commit{};
};

Result<PairingParams> pairingParams(const uint8_t* params_json, size_t params_size, bool with_nonces) {
    const Result<crypto::ByteView> bytes = c_api::viewOf(params_json, params_size);
    if (!bytes.ok()) return bytes.error();
    const Result<c_api::Json> parsed = c_api::parseObject(bytes.value(), "params");
    if (!parsed.ok()) return parsed.error();
    c_api::ObjectReader reader(parsed.value(), "params");
    PairingParams params;
    params.pairing_id = reader.fixed<16>("pairing_id");
    params.signing_key = reader.fixed<65>("signing_key");
    params.key_agreement_key = reader.fixed<65>("key_agreement_key");
    params.user_public_key = reader.fixed<65>("user_public_key");
    if (with_nonces) {
        params.nonce_a = reader.fixed<32>("nonce_a");
        params.nonce_b = reader.fixed<32>("nonce_b");
    } else {
        params.commit = reader.fixed<32>("commit");
    }
    const Status status = reader.finish();
    if (!status.ok()) return status;
    return params;
}

}  // namespace

extern "C" {

int32_t ap_pairing_sas(const uint8_t* params_json, size_t params_size, ap_buffer* out_text) {
    reset(out_text);
    return guarded([&]() -> Status {
        const Result<PairingParams> params = pairingParams(params_json, params_size, true);
        if (!params.ok()) return params.error();
        const PairingParams& p = params.value();
        const Result<std::string> sas =
            secure::pairingSas(p.pairing_id, p.signing_key, p.key_agreement_key, p.user_public_key, p.nonce_a, p.nonce_b);
        if (!sas.ok()) return sas.error();
        return give(out_text, std::string_view(sas.value()));
    });
}

int32_t ap_pairing_qr_text(const uint8_t* params_json, size_t params_size, ap_buffer* out_text) {
    reset(out_text);
    return guarded([&]() -> Status {
        const Result<PairingParams> params = pairingParams(params_json, params_size, false);
        if (!params.ok()) return params.error();
        const PairingParams& p = params.value();
        const Result<std::string> qr =
            secure::pairingQrText(p.pairing_id, p.signing_key, p.key_agreement_key, p.user_public_key, p.commit);
        if (!qr.ok()) return qr.error();
        return give(out_text, std::string_view(qr.value()));
    });
}

int32_t ap_pairing_qr_parse(const char* qr_text, ap_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (qr_text == nullptr) return invalid("qr_text is NULL");
        const Result<secure::PairingQr> qr = secure::parsePairingQr(qr_text);
        if (!qr.ok()) return qr.error();
        return c_api::giveJson(out_json, c_api::Json{{"version", qr.value().version},
                                                     {"pairing_id", c_api::hexOf(qr.value().pairing_id)},
                                                     {"tag", c_api::hexOf(qr.value().tag)}});
    });
}

int32_t ap_pairing_qr_verify(const char* qr_text, const uint8_t* params_json, size_t params_size) {
    return guarded([&]() -> Status {
        if (qr_text == nullptr) return invalid("qr_text is NULL");
        const Result<PairingParams> params = pairingParams(params_json, params_size, false);
        if (!params.ok()) return params.error();
        const PairingParams& p = params.value();
        return secure::verifyPairingQr(qr_text, p.pairing_id, p.signing_key, p.key_agreement_key, p.user_public_key, p.commit);
    });
}

int32_t ap_pairing_code(const uint8_t* signing_key, size_t signing_key_size, const uint8_t* user_public_key,
                           size_t user_public_key_size, ap_buffer* out_code) {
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

int32_t ap_same_device_name(const char* a, const char* b, int32_t* out_same) {
    if (out_same != nullptr) *out_same = 0;
    return guarded([&]() -> Status {
        if (a == nullptr || b == nullptr) return invalid("device name is NULL");
        if (out_same == nullptr) return invalid("out_same is NULL");
        const std::string_view left(a);
        const std::string_view right(b);
        if (!codec::isValidUtf8(left) || !codec::isValidUtf8(right)) return invalid("device name is not valid UTF-8");
        *out_same = identity::sameDeviceName(left, right) ? 1 : 0;
        return okStatus();
    });
}

int32_t ap_device_list_describe(const uint8_t* signed_device_list, size_t size, ap_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        const Result<ByteView> bytes = view(signed_device_list, size);
        if (!bytes.ok()) return bytes.error();
        const Result<identity::SignedDeviceList> envelope = identity::decodeSignedDeviceList(bytes.value());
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

int32_t ap_event_encode(const char* event_name, const uint8_t* fields_json, size_t fields_size, ap_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (event_name == nullptr) return invalid("event_name is NULL");
        const events::EventInfo* info = events::findEvent(event_name);
        if (info == nullptr) return invalid("event is not in the catalog");
        const Result<ByteView> bytes = view(fields_json, fields_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "fields");
        if (!parsed.ok()) return parsed.error();
        ObjectReader reader(parsed.value(), "fields");
        const std::vector<events::Field> fields = eventFieldsFromJson(reader, info->field_count, [&](size_t index) {
            const Result<events::FieldInfo> field = events::eventField(info->id, index);
            if (!field.ok()) reader.fail("field outside the catalog");
            return field.ok() ? field.value() : events::FieldInfo{};
        });
        const Status status = reader.finish();
        if (!status.ok()) return status;
        const Result<std::string> message = events::encodeEvent(info->id, std::span<const events::Field>(fields));
        if (!message.ok()) return message.error();
        return give(out_json, Json{{"channel", info->channel},
                                   {"level", log::severity_to_string(info->severity)},
                                   {"message", message.value()}});
    });
}

int32_t ap_relay_line(uint64_t timestamp_us, const char* level, const char* channel, const char* message,
                         ap_buffer* out_line) {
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

int32_t ap_app_catalog_create(const uint8_t* catalog_json, size_t catalog_size, ap_app_catalog** out_catalog) {
    return guarded([&]() -> Status {
        if (out_catalog == nullptr) return invalid("out_catalog is NULL");
        *out_catalog = nullptr;
        const Result<ByteView> bytes = view(catalog_json, catalog_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "catalog");
        if (!parsed.ok()) return parsed.error();
        const Json& root = parsed.value();
        for (auto it = root.begin(); it != root.end(); ++it) {
            if (it.key() != "enums" && it.key() != "events") return invalid("catalog: unknown key");
        }
        auto owned = std::make_unique<ap_app_catalog>();
        std::map<std::string, std::vector<const char*>*> enums;
        if (root.contains("enums")) {
            if (!root["enums"].is_object()) return invalid("catalog: enums must be an object");
            for (auto it = root["enums"].begin(); it != root["enums"].end(); ++it) {
                if (!it.value().is_array()) return invalid("catalog: enum values must be an array");
                std::vector<const char*>& values = owned->enum_values.emplace_back();
                for (const Json& value : it.value()) {
                    if (!value.is_string()) return invalid("catalog: enum value must be a string");
                    values.push_back(owned->keep(value.get<std::string>()));
                }
                enums[it.key()] = &values;
            }
        }
        if (!root.contains("events") || !root["events"].is_array()) return invalid("catalog: events must be an array");
        for (const Json& event : root["events"]) {
            if (!event.is_object()) return invalid("catalog: event must be an object");
            ObjectReader reader(event, "catalog event");
            events::EventSpec spec;
            spec.name = owned->keep(reader.text("event"));
            if (!log::severity_from_string(reader.text("level"), spec.severity)) reader.fail("unknown level");
            spec.channel = owned->keep(reader.text("channel"));
            std::vector<events::FieldInfo>& infos = owned->fields.emplace_back();
            if (const Json* list = reader.array("fields"); list != nullptr) {   // pole je volitelne
                for (const Json& field : *list) {
                    if (!field.is_object()) return invalid("catalog: field must be an object");
                    ObjectReader field_reader(field, "catalog field");
                    events::FieldInfo info;
                    info.name = owned->keep(field_reader.text("name"));
                    std::string enum_name;
                    if (!fieldTypeFromName(field_reader.text("type"), info.type, enum_name)) field_reader.fail("unknown type");
                    if (info.type == events::FieldType::Enum) {
                        const auto values = enums.find(enum_name);
                        if (values == enums.end()) field_reader.fail("unknown enum");
                        else {
                            info.enum_name = owned->keep(enum_name);
                            info.enum_values = values->second->data();
                            info.enum_value_count = values->second->size();
                        }
                    }
                    const Status field_status = field_reader.finish();
                    if (!field_status.ok()) return field_status;
                    infos.push_back(info);
                }
            }
            const Status status = reader.finish();
            if (!status.ok()) return status;
            spec.fields = infos.data();
            spec.field_count = infos.size();
            owned->events.push_back(spec);
        }
        owned->catalog = events::EventCatalog{owned->events.data(), owned->events.size()};
        const Status valid = events::validateCatalog(owned->catalog);
        if (!valid.ok()) return valid;
        *out_catalog = owned.release();
        return okStatus();
    });
}

void ap_app_catalog_free(ap_app_catalog* catalog) { delete catalog; }

int32_t ap_app_catalog_encode(const ap_app_catalog* catalog, const char* event_name, const uint8_t* fields_json,
                                size_t fields_size, ap_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (catalog == nullptr) return invalid("catalog is NULL");
        if (event_name == nullptr) return invalid("event_name is NULL");
        const events::EventSpec* spec = events::findEvent(catalog->catalog, event_name);
        if (spec == nullptr) return invalid("event is not in the catalog");
        const Result<ByteView> bytes = view(fields_json, fields_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "fields");
        if (!parsed.ok()) return parsed.error();
        ObjectReader reader(parsed.value(), "fields");
        const std::vector<events::Field> fields =
            eventFieldsFromJson(reader, spec->field_count, [&](size_t index) { return spec->fields[index]; });
        const Status status = reader.finish();
        if (!status.ok()) return status;
        const Result<std::string> message = events::encodeEvent(*spec, std::span<const events::Field>(fields));
        if (!message.ok()) return message.error();
        return give(out_json, Json{{"channel", spec->channel},
                                   {"level", log::severity_to_string(spec->severity)},
                                   {"message", message.value()}});
    });
}

int32_t ap_email_hint(const char* email, ap_buffer* out_text) {
    reset(out_text);
    return guarded([&]() -> Status {
        if (email == nullptr) return invalid("email is NULL");
        return give(out_text, std::string_view(events::emailHint(email)));
    });
}

int32_t ap_event_catalog(ap_buffer* out_json) {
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

int32_t ap_client_create(const uint8_t* config_json, size_t config_size, const ap_device_keys* keys, uint64_t now_ms,
                            ap_client** out_client) {
    return guarded([&]() -> Status {
        if (out_client == nullptr) return invalid("out_client is NULL");
        *out_client = nullptr;
        if (keys == nullptr) return invalid("keys is NULL");
        const Result<ByteView> bytes = view(config_json, config_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "config");
        if (!parsed.ok()) return parsed.error();
        ObjectReader reader(parsed.value(), "config");

        auto handle = std::make_unique<ap_client>();
        control::ControlClient::Config config;
        const Status config_status = c_api::readClientConfig(reader, keys, config, handle->random);
        if (!config_status.ok()) return config_status;
        const Status status = reader.finish();
        if (!status.ok()) return status;

        handle->now_ms = now_ms;
        const LogScope scope(&handle->log, now_ms);
        Result<std::unique_ptr<control::ControlClient>> created = control::ControlClient::create(config, now_ms);
        if (!created.ok()) return created.error();
        handle->client = created.take();
        *out_client = handle.release();
        return okStatus();
    });
}

void ap_client_free(ap_client* client) { delete client; }

int32_t ap_client_receive(ap_client* client, const uint8_t* data, size_t size, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const Result<ByteView> bytes = view(data, size);
        if (!bytes.ok()) return bytes.error();
        return automaton.receive(bytes.value(), now_ms);
    });
}

int32_t ap_client_take_output(ap_client* client, ap_buffer* out_data) {
    reset(out_data);
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        if (out_data == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        return give(out_data, ByteView(automaton.takeOutput()));
    });
}

int32_t ap_client_tick(ap_client* client, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) {
        automaton.tick(now_ms);
        return okStatus();
    });
}

int32_t ap_client_next_wake_ms(const ap_client* client, uint64_t* out_ms) {
    return guarded([&]() -> Status {
        if (client == nullptr || out_ms == nullptr) return invalid("client or out_ms is NULL");
        *out_ms = client->client->nextWakeMs();
        return okStatus();
    });
}

int32_t ap_client_transport_closed(ap_client* client, const char* reason) {
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        const Result<control::CloseReason> parsed = c_api::transportCloseReason(reason == nullptr ? "" : reason);
        if (!parsed.ok()) return parsed.error();
        automaton.transportClosed(parsed.value());
        return okStatus();
    });
}

int32_t ap_client_close(ap_client* client) {
    return onClient(client, [&](control::ControlClient& automaton) {
        automaton.close();
        return okStatus();
    });
}

int32_t ap_client_take_events(ap_client* client, ap_buffer* out_json) {
    reset(out_json);
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        Json events = Json::array();
        for (const control::ClientEvent& event : automaton.takeEvents()) events.push_back(c_api::clientEventJson(event));
        return give(out_json, events);
    });
}

int32_t ap_client_take_log(ap_client* client, ap_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        if (client == nullptr) return invalid("client is NULL");
        return give(out_json, logJson(client->log));
    });
}

int32_t ap_client_take_wire_messages(ap_client* client, ap_buffer* out_json) {
    reset(out_json);
    return onClient(client, [&](control::ControlClient& automaton) -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        return give(out_json, c_api::wireMessagesJson(automaton.takeWireMessages(), true));
    });
}

int32_t ap_client_state(const ap_client* client, ap_buffer* out_json) {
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

int32_t ap_client_push_random(ap_client* client, const uint8_t* data, size_t size) {
    return guarded([&]() -> Status {
        if (client == nullptr) return invalid("client is NULL");
        if (client->random == nullptr) return invalid("client was not created with the random queue");
        const Result<ByteView> bytes = view(data, size);
        if (!bytes.ok()) return bytes.error();
        client->random->push(bytes.value());
        return okStatus();
    });
}

int32_t ap_client_start_registration(ap_client* client, const char* email, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        if (email == nullptr) return invalid("email is NULL");
        return automaton.startRegistration(email, now_ms);
    });
}

int32_t ap_client_confirm_registration(ap_client* client, const char* totp_code, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        if (totp_code == nullptr) return invalid("totp_code is NULL");
        return automaton.confirmRegistration(totp_code, now_ms);
    });
}

int32_t ap_client_cancel_registration(ap_client* client, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) { return automaton.cancelRegistration(now_ms); });
}

int32_t ap_client_start_device_add(ap_client* client, const char* email, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        if (email == nullptr) return invalid("email is NULL");
        return automaton.startDeviceAdd(email, now_ms);
    });
}

int32_t ap_client_confirm_device_add(ap_client* client, const char* totp_code, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        if (totp_code == nullptr) return invalid("totp_code is NULL");
        return automaton.confirmDeviceAdd(totp_code, now_ms);
    });
}

int32_t ap_client_confirm_pairing_code(ap_client* client, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) { return automaton.confirmPairingCode(now_ms); });
}

int32_t ap_client_discard_device_add(ap_client* client) {
    return onClient(client, [&](control::ControlClient& automaton) { return automaton.discardDeviceAdd(); });
}

int32_t ap_client_discard_device_add_at(ap_client* client, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) { return automaton.discardDeviceAdd(now_ms); });
}

int32_t ap_client_approve_device_add(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const auto id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return automaton.approveDeviceAdd(id.value(), now_ms);
    });
}

int32_t ap_client_reject_device_add(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const auto id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return automaton.rejectDeviceAdd(id.value(), now_ms);
    });
}

int32_t ap_client_connect(ap_client* client, const uint8_t* target_device_id, size_t size, const char* application,
                             uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        if (application == nullptr) return invalid("application is NULL");
        const auto target = fixedArray<32>(target_device_id, size, "target_device_id");
        if (!target.ok()) return target.error();
        return automaton.connect(target.value(), application, now_ms);
    });
}

int32_t ap_client_claim_device_add(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const auto id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return automaton.claimDeviceAdd(id.value(), now_ms);
    });
}

int32_t ap_client_confirm_pairing_sas(ap_client* client, const uint8_t* pairing_id, size_t size, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const auto id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return automaton.confirmPairingSas(id.value(), now_ms);
    });
}

int32_t ap_client_verify_pairing_qr(ap_client* client, const uint8_t* pairing_id, size_t size, const char* qr_text,
                                    uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        if (qr_text == nullptr) return invalid("qr_text is NULL");
        const auto id = fixedArray<16>(pairing_id, size, "pairing_id");
        if (!id.ok()) return id.error();
        return automaton.verifyPairingQr(id.value(), qr_text, now_ms);
    });
}

int32_t ap_client_register_push(ap_client* client, const char* platform, const char* token, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const Result<control::PushPlatform> parsed = c_api::pushPlatformArg(platform);
        if (!parsed.ok()) return parsed.error();
        if (token == nullptr) return invalid("token is NULL");
        return automaton.registerPush(parsed.value(), token, now_ms);
    });
}

int32_t ap_client_unregister_push(ap_client* client, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) { return automaton.unregisterPush(now_ms); });
}

int32_t ap_client_mailbox_put(ap_client* client, const uint8_t* target_device_id, size_t target_size, const uint8_t* box,
                              size_t box_size, uint32_t expires_in, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const auto target = fixedArray<32>(target_device_id, target_size, "target_device_id");
        if (!target.ok()) return target.error();
        const Result<crypto::ByteView> bytes = c_api::viewOf(box, box_size);
        if (!bytes.ok()) return bytes.error();
        return automaton.putMailbox(target.value(), bytes.value(), expires_in, now_ms);
    });
}

int32_t ap_client_mailbox_fetch(ap_client* client, uint32_t max_items, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) { return automaton.fetchMailbox(max_items, now_ms); });
}

int32_t ap_client_mailbox_ack(ap_client* client, const uint8_t* item_ids, size_t size, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const Result<std::vector<control::MailboxItemId>> ids = c_api::mailboxItemIds(item_ids, size);
        if (!ids.ok()) return ids.error();
        return automaton.ackMailbox(ids.value(), now_ms);
    });
}

int32_t ap_client_send_hello(ap_client* client, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) { return automaton.sendHello(now_ms); });
}

int32_t ap_client_open_session(ap_client* client, const uint8_t* event_json, size_t event_size, uint64_t now_ms,
                                  ap_session** out_session) {
    return guarded([&]() -> Status {
        if (out_session == nullptr) return invalid("out_session is NULL");
        *out_session = nullptr;
        if (client == nullptr) return invalid("client is NULL");
        const Result<ByteView> bytes = view(event_json, event_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "event");
        if (!parsed.ok()) return parsed.error();
        const Result<c_api::SessionRequest> request = c_api::sessionRequestFromJson(parsed.value());
        if (!request.ok()) return request.error();
        Result<control::DeviceSession::Config> config =
            std::visit([&](const auto& event) { return client->client->sessionConfig(event); }, request.value());
        if (!config.ok()) return config.error();
        // Relace nesmi zaviset na objektech automatu: nahoda ze systemu, log do vlastni fronty.
        config.value().random = nullptr;
        config.value().logger = &sharedLogger();

        auto handle = std::make_unique<ap_session>();
        handle->now_ms = now_ms;
        const LogScope scope(&handle->log, now_ms);
        Result<std::unique_ptr<control::DeviceSession>> created = control::DeviceSession::create(config.value(), now_ms);
        if (!created.ok()) return created.error();
        handle->session = created.take();
        *out_session = handle.release();
        return okStatus();
    });
}

int32_t ap_client_accept_peer_device_list(ap_client* client, const uint8_t* signed_device_list, size_t size,
                                             uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const Result<ByteView> bytes = view(signed_device_list, size);
        if (!bytes.ok()) return bytes.error();
        return automaton.acceptPeerDeviceList(bytes.value(), now_ms);
    });
}

// ---- Relace mezi zarizenimi ------------------------------------------------------------------------

int32_t ap_session_create(const uint8_t* config_json, size_t config_size, const ap_device_keys* keys, uint64_t now_ms,
                             ap_session** out_session) {
    return guarded([&]() -> Status {
        if (out_session == nullptr) return invalid("out_session is NULL");
        *out_session = nullptr;
        if (keys == nullptr) return invalid("keys is NULL");
        const Result<ByteView> bytes = view(config_json, config_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "config");
        if (!parsed.ok()) return parsed.error();
        ObjectReader reader(parsed.value(), "config");

        auto handle = std::make_unique<ap_session>();
        control::DeviceSession::Config config;
        const std::string role = reader.text("role");
        if (role == "caller") {
            config.role = control::SessionRole::Caller;
        } else if (role == "target") {
            config.role = control::SessionRole::Target;
        } else {
            reader.fail("role must be caller or target");
        }
        config.session_id = reader.fixed<16>("session_id");
        config.session_token = reader.fixed<32>("session_token");
        config.peer_device_id = reader.fixed<32>("peer_device_id");
        config.application = reader.textOr("application", "");
        config.leg_node = reader.textOr("leg_node", "");
        config.device_keys = keys->keys.get();
        config.logger = &sharedLogger();
        if (const Json* account = reader.object("account")) {
            ObjectReader fields(*account, "account");
            config.account.user_id = fields.text("user_id");
            config.account.user_public_key = fields.fixed<65>("user_public_key");
            config.account.realm = fields.text("realm");
            config.signed_device_list = fields.bytes("signed_device_list");
            const Status account_status = fields.finish();
            if (!account_status.ok()) return account_status;
        } else {
            reader.fail("missing account");
        }
        if (reader.has("random")) {
            handle->random = std::make_unique<secure::QueuedRandomSource>();
            handle->random->push(reader.bytes("random"));
            config.random = handle->random.get();
        }
        if (const Json* versions = reader.array("protocol_versions")) {
            const Status status = c_api::protocolVersionsFromJson(*versions, config.protocol_versions);
            if (!status.ok()) return status;
        }
        if (const Json* timing = reader.object("timing")) {
            control::ControlTiming parsed_timing;
            const Status status = c_api::timingFromJson(*timing, parsed_timing);
            if (!status.ok()) return status;
            config.handshake_timeout_ms = parsed_timing.handshake_timeout_ms;
        }
        const Status status = reader.finish();
        if (!status.ok()) return status;

        handle->now_ms = now_ms;
        const LogScope scope(&handle->log, now_ms);
        Result<std::unique_ptr<control::DeviceSession>> created = control::DeviceSession::create(config, now_ms);
        if (!created.ok()) return created.error();
        handle->session = created.take();
        *out_session = handle.release();
        return okStatus();
    });
}

void ap_session_free(ap_session* session) { delete session; }

int32_t ap_session_receive(ap_session* session, const uint8_t* data, size_t size, uint64_t now_ms) {
    return onSessionAt(session, now_ms, [&](control::DeviceSession& automaton) -> Status {
        const Result<ByteView> bytes = view(data, size);
        if (!bytes.ok()) return bytes.error();
        return automaton.receive(bytes.value(), now_ms);
    });
}

int32_t ap_session_take_output(ap_session* session, ap_buffer* out_data) {
    reset(out_data);
    return onSession(session, [&](control::DeviceSession& automaton) -> Status {
        if (out_data == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        return give(out_data, ByteView(automaton.takeOutput()));
    });
}

int32_t ap_session_tick(ap_session* session, uint64_t now_ms) {
    return onSessionAt(session, now_ms, [&](control::DeviceSession& automaton) {
        automaton.tick(now_ms);
        return okStatus();
    });
}

int32_t ap_session_next_wake_ms(const ap_session* session, uint64_t* out_ms) {
    return guarded([&]() -> Status {
        if (session == nullptr || out_ms == nullptr) return invalid("session or out_ms is NULL");
        *out_ms = session->session->nextWakeMs();
        return okStatus();
    });
}

int32_t ap_session_transport_closed(ap_session* session, const char* reason) {
    return onSession(session, [&](control::DeviceSession& automaton) -> Status {
        const Result<control::CloseReason> parsed = c_api::legCloseReason(reason == nullptr ? "" : reason);
        if (!parsed.ok()) return parsed.error();
        automaton.transportClosed(parsed.value());
        return okStatus();
    });
}

int32_t ap_session_send(ap_session* session, const uint8_t* data, size_t size) {
    return onSession(session, [&](control::DeviceSession& automaton) -> Status {
        const Result<ByteView> bytes = view(data, size);
        if (!bytes.ok()) return bytes.error();
        return automaton.send(bytes.value());
    });
}

int32_t ap_session_take_received(ap_session* session, ap_buffer* out_data) {
    reset(out_data);
    return onSession(session,
                     [&](control::DeviceSession& automaton) -> Status {
        if (out_data == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        return give(out_data, ByteView(automaton.takeReceived()));
    });
}

int32_t ap_session_close(ap_session* session) {
    return onSession(session, [&](control::DeviceSession& automaton) {
        automaton.close();
        return okStatus();
    });
}

int32_t ap_session_take_events(ap_session* session, ap_buffer* out_json) {
    reset(out_json);
    return onSession(session, [&](control::DeviceSession& automaton) -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        Json events = Json::array();
        for (const control::SessionEvent& event : automaton.takeEvents()) events.push_back(c_api::sessionEventJson(event));
        return give(out_json, events);
    });
}

int32_t ap_session_take_log(ap_session* session, ap_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        if (session == nullptr) return invalid("session is NULL");
        return give(out_json, logJson(session->log));
    });
}

int32_t ap_session_state(const ap_session* session, ap_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (session == nullptr) return invalid("session is NULL");
        return give(out_json, sessionStateJson(*session->session));
    });
}

int32_t ap_session_push_random(ap_session* session, const uint8_t* data, size_t size) {
    return guarded([&]() -> Status {
        if (session == nullptr) return invalid("session is NULL");
        if (session->random == nullptr) return invalid("session was not created with the random queue");
        const Result<ByteView> bytes = view(data, size);
        if (!bytes.ok()) return bytes.error();
        session->random->push(bytes.value());
        return okStatus();
    });
}

// ---- Automat relay ---------------------------------------------------------------------------------

int32_t ap_server_create(const uint8_t* config_json, size_t config_size, uint64_t now_ms, ap_server** out_server) {
    return guarded([&]() -> Status {
        if (out_server == nullptr) return invalid("out_server is NULL");
        *out_server = nullptr;
        const Result<ByteView> bytes = view(config_json, config_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "config");
        if (!parsed.ok()) return parsed.error();
        ObjectReader reader(parsed.value(), "config");

        auto handle = std::make_unique<ap_server>();
        CommonConfig common;
        const Status common_status = readCommon(reader, common);
        if (!common_status.ok()) return common_status;
        // Klic sluzby jen v SecretBytes (nuluje se pri zaniku); docasny vektor z hex se hned vynuluje.
        std::vector<uint8_t> service_key_bytes = reader.bytes("service_private_key");
        const crypto::SecretBytes service_private_key{crypto::ByteView(service_key_bytes)};
        crypto::secureZero(service_key_bytes.data(), service_key_bytes.size());
        control::ControlServer::Config config;
        config.service_private_key = service_private_key.view();
        config.logger = &sharedLogger();
        config.node = reader.text("node");
        config.client_address = reader.text("client_address");
        config.allow_phone_user_key = reader.booleanOr("allow_phone_user_key", false);
        config.max_devices =
            static_cast<uint32_t>(std::min<uint64_t>(reader.numberOr("max_devices", config.max_devices), UINT32_MAX));
        if (const Json* cross_apps = reader.array("cross_account_applications")) {
            for (const Json& app : *cross_apps) {
                if (!app.is_string()) return invalid("cross_account_applications must contain texts");
                config.cross_account_applications.push_back(app.get<std::string>());
            }
        }
        const Status status = reader.finish();
        if (!status.ok()) return status;
        handle->random = std::move(common.random);
        config.random = handle->random.get();
        config.protocol_versions = common.protocol_versions;
        config.timing = common.timing;
        config.record_messages = common.record_messages;

        handle->now_ms = now_ms;
        const LogScope scope(&handle->log, now_ms);
        Result<std::unique_ptr<control::ControlServer>> created = control::ControlServer::create(config, now_ms);
        if (!created.ok()) return created.error();
        handle->server = created.take();
        *out_server = handle.release();
        return okStatus();
    });
}

void ap_server_free(ap_server* server) { delete server; }

int32_t ap_server_receive(ap_server* server, const uint8_t* data, size_t size, uint64_t now_ms) {
    return onServerAt(server, now_ms, [&](control::ControlServer& automaton) -> Status {
        const Result<ByteView> bytes = view(data, size);
        if (!bytes.ok()) return bytes.error();
        return automaton.receive(bytes.value(), now_ms);
    });
}

int32_t ap_server_take_output(ap_server* server, ap_buffer* out_data) {
    reset(out_data);
    return onServer(server, [&](control::ControlServer& automaton) -> Status {
        if (out_data == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        return give(out_data, ByteView(automaton.takeOutput()));
    });
}

int32_t ap_server_tick(ap_server* server, uint64_t now_ms) {
    return onServerAt(server, now_ms, [&](control::ControlServer& automaton) {
        automaton.tick(now_ms);
        return okStatus();
    });
}

int32_t ap_server_next_wake_ms(const ap_server* server, uint64_t* out_ms) {
    return guarded([&]() -> Status {
        if (server == nullptr || out_ms == nullptr) return invalid("server or out_ms is NULL");
        *out_ms = server->server->nextWakeMs();
        return okStatus();
    });
}

int32_t ap_server_transport_closed(ap_server* server, const char* reason) {
    return onServer(server, [&](control::ControlServer& automaton) -> Status {
        const Result<control::CloseReason> parsed = c_api::transportCloseReason(reason == nullptr ? "" : reason);
        if (!parsed.ok()) return parsed.error();
        automaton.transportClosed(parsed.value());
        return okStatus();
    });
}

int32_t ap_server_take_commands(ap_server* server, ap_buffer* out_json) {
    reset(out_json);
    return onServer(server, [&](control::ControlServer& automaton) -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        Json commands = Json::array();
        for (const control::ServerCommand& command : automaton.takeCommands()) commands.push_back(c_api::commandJson(command));
        return give(out_json, commands);
    });
}

int32_t ap_server_complete(ap_server* server, uint64_t command_id, const uint8_t* result_json, size_t result_size,
                              uint64_t now_ms) {
    return onServerAt(server, now_ms, [&](control::ControlServer& automaton) -> Status {
        const Result<ByteView> bytes = view(result_json, result_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "result");
        if (!parsed.ok()) return parsed.error();
        const Result<control::CommandResult> result = c_api::commandResultFromJson(parsed.value());
        if (!result.ok()) return result.error();
        return automaton.complete(command_id, result.value(), now_ms);
    });
}

int32_t ap_server_notify(ap_server* server, const uint8_t* notification_json, size_t notification_size) {
    return onServer(server, [&](control::ControlServer& automaton) -> Status {
        const Result<ByteView> bytes = view(notification_json, notification_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "notification");
        if (!parsed.ok()) return parsed.error();
        const Result<control::Notification> notification = c_api::notificationFromJson(parsed.value());
        if (!notification.ok()) return notification.error();
        return automaton.notify(notification.value());
    });
}

int32_t ap_server_offer_notification(ap_server* server, const uint8_t* notification_json, size_t notification_size,
                                        int32_t* out_sent) {
    return onServer(server, [&](control::ControlServer& automaton) -> Status {
        if (out_sent == nullptr) return invalid("out_sent is NULL");
        *out_sent = 0;
        const Result<ByteView> bytes = view(notification_json, notification_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "notification");
        if (!parsed.ok()) return parsed.error();
        const Result<control::Notification> notification = c_api::notificationFromJson(parsed.value());
        if (!notification.ok()) return notification.error();
        const Result<bool> sent = automaton.offerNotification(notification.value());
        if (!sent.ok()) return sent.error();
        *out_sent = sent.value() ? 1 : 0;
        return okStatus();
    });
}

int32_t ap_server_close(ap_server* server, const char* reason) {
    return onServer(server, [&](control::ControlServer& automaton) -> Status {
        const Result<control::ByeReason> parsed = c_api::byeReasonFromName(reason == nullptr ? "" : reason);
        if (!parsed.ok()) return parsed.error();
        automaton.close(parsed.value());
        return okStatus();
    });
}

int32_t ap_server_take_log(ap_server* server, ap_buffer* out_json) {
    reset(out_json);
    return guarded([&]() -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        if (server == nullptr) return invalid("server is NULL");
        return give(out_json, logJson(server->log));
    });
}

int32_t ap_server_take_wire_messages(ap_server* server, ap_buffer* out_json) {
    reset(out_json);
    return onServer(server, [&](control::ControlServer& automaton) -> Status {
        if (out_json == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        return give(out_json, c_api::wireMessagesJson(automaton.takeWireMessages(), false));
    });
}

int32_t ap_server_state(const ap_server* server, ap_buffer* out_json) {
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

// ---- Varianty s casem volani a zmena seznamu (od verze 1.3.0) ---------------------------------------

int32_t ap_client_transport_closed_at(ap_client* client, const char* reason, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const Result<control::CloseReason> parsed = c_api::transportCloseReason(reason == nullptr ? "" : reason);
        if (!parsed.ok()) return parsed.error();
        automaton.transportClosed(parsed.value(), now_ms);
        return okStatus();
    });
}

int32_t ap_client_close_at(ap_client* client, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) {
        automaton.close(now_ms);
        return okStatus();
    });
}

int32_t ap_client_revoke_device(ap_client* client, const uint8_t* device_id, size_t size, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const Result<control::DeviceId> target = fixedArray<32>(device_id, size, "device_id");
        if (!target.ok()) return target.error();
        return automaton.revokeDevice(target.value(), now_ms);
    });
}

int32_t ap_client_rename_device(ap_client* client, const uint8_t* device_id, size_t size, const char* name, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        const Result<control::DeviceId> target = fixedArray<32>(device_id, size, "device_id");
        if (!target.ok()) return target.error();
        if (name == nullptr) return invalid("name is NULL");
        return automaton.renameDevice(target.value(), name, now_ms);
    });
}

int32_t ap_client_set_own_device_name(ap_client* client, const char* name, uint64_t now_ms) {
    return onClientAt(client, now_ms, [&](control::ControlClient& automaton) -> Status {
        if (name == nullptr) return invalid("name is NULL");
        return automaton.setOwnDeviceName(name, now_ms);
    });
}

int32_t ap_session_transport_closed_at(ap_session* session, const char* reason, uint64_t now_ms) {
    return onSessionAt(session, now_ms, [&](control::DeviceSession& automaton) -> Status {
        const Result<control::CloseReason> parsed = c_api::legCloseReason(reason == nullptr ? "" : reason);
        if (!parsed.ok()) return parsed.error();
        automaton.transportClosed(parsed.value(), now_ms);
        return okStatus();
    });
}

int32_t ap_session_close_at(ap_session* session, uint64_t now_ms) {
    return onSessionAt(session, now_ms, [&](control::DeviceSession& automaton) {
        automaton.close(now_ms);
        return okStatus();
    });
}

int32_t ap_session_take_output_limited(ap_session* session, size_t max_bytes, ap_buffer* out_data) {
    reset(out_data);
    return onSession(session, [&](control::DeviceSession& automaton) -> Status {
        if (out_data == nullptr) return invalid("output buffer is NULL");   // nic nevybrat
        return give(out_data, ByteView(automaton.takeOutput(max_bytes)));
    });
}

int32_t ap_server_transport_closed_at(ap_server* server, const char* reason, uint64_t now_ms) {
    return onServerAt(server, now_ms, [&](control::ControlServer& automaton) -> Status {
        const Result<control::CloseReason> parsed = c_api::transportCloseReason(reason == nullptr ? "" : reason);
        if (!parsed.ok()) return parsed.error();
        automaton.transportClosed(parsed.value(), now_ms);
        return okStatus();
    });
}

int32_t ap_server_notify_at(ap_server* server, const uint8_t* notification_json, size_t notification_size, uint64_t now_ms) {
    return onServerAt(server, now_ms, [&](control::ControlServer& automaton) -> Status {
        const Result<ByteView> bytes = view(notification_json, notification_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "notification");
        if (!parsed.ok()) return parsed.error();
        const Result<control::Notification> notification = c_api::notificationFromJson(parsed.value());
        if (!notification.ok()) return notification.error();
        return automaton.notify(notification.value(), now_ms);
    });
}

int32_t ap_server_offer_notification_at(ap_server* server, const uint8_t* notification_json, size_t notification_size,
                                           uint64_t now_ms, int32_t* out_sent) {
    return onServerAt(server, now_ms, [&](control::ControlServer& automaton) -> Status {
        if (out_sent == nullptr) return invalid("out_sent is NULL");
        *out_sent = 0;
        const Result<ByteView> bytes = view(notification_json, notification_size);
        if (!bytes.ok()) return bytes.error();
        const Result<Json> parsed = c_api::parseObject(bytes.value(), "notification");
        if (!parsed.ok()) return parsed.error();
        const Result<control::Notification> notification = c_api::notificationFromJson(parsed.value());
        if (!notification.ok()) return notification.error();
        const Result<bool> sent = automaton.offerNotification(notification.value(), now_ms);
        if (!sent.ok()) return sent.error();
        *out_sent = sent.value() ? 1 : 0;
        return okStatus();
    });
}

int32_t ap_server_close_at(ap_server* server, const char* reason, uint64_t now_ms) {
    return onServerAt(server, now_ms, [&](control::ControlServer& automaton) -> Status {
        const Result<control::ByeReason> parsed = c_api::byeReasonFromName(reason == nullptr ? "" : reason);
        if (!parsed.ok()) return parsed.error();
        automaton.close(parsed.value(), now_ms);
        return okStatus();
    });
}

}  // extern "C"

// ---- Doplnek S19 bod 17: klice zarizeni v ulozisti OS (zbytek v ap_c_platform.cpp) ----

namespace {

struct PlatformKeyOptions {
    std::string service;
    std::string account;
    std::string metadata_dir;
    bool        create = true;
    bool        use_hardware = true;
    bool        allow_software_file = true;   // doplnek add/linux-keys
};

Result<PlatformKeyOptions> platformKeyOptions(const uint8_t* options_json, size_t options_size) {
    if (options_json == nullptr) return invalid("options_json is NULL");
    const Result<ByteView> bytes = c_api::viewOf(options_json, options_size);
    if (!bytes.ok()) return bytes.error();
    const Result<Json> parsed = c_api::parseObject(bytes.value(), "options");
    if (!parsed.ok()) return parsed.error();
    ObjectReader       reader(parsed.value(), "options");
    PlatformKeyOptions out;
    out.service = reader.text("service");
    out.metadata_dir = reader.text("metadata_dir");
    out.account = reader.textOr("account", "");
    out.create = reader.booleanOr("create", true);
    out.use_hardware = reader.booleanOr("use_hardware", true);
    out.allow_software_file = reader.booleanOr("allow_software_file", true);
    const Status finished = reader.finish();
    if (!finished.ok()) return finished;
    return out;
}

}  // namespace

int32_t ap_device_keys_open_platform(const uint8_t* options_json, size_t options_size, ap_device_keys** out_keys,
                                     ap_buffer* out_info_json) {
    reset(out_info_json);
    if (out_keys != nullptr) *out_keys = nullptr;
    return guarded([&]() -> Status {
        if (out_keys == nullptr) return invalid("out_keys is NULL");
        const Result<PlatformKeyOptions> options = platformKeyOptions(options_json, options_size);
        if (!options.ok()) return options.error();
        Result<c_api::PlatformKeysOpened> opened = c_api::openPlatformDeviceKeys(
            options.value().service, options.value().account, options.value().metadata_dir, options.value().create,
            options.value().use_hardware, options.value().allow_software_file);
        if (!opened.ok()) return opened.error();
        if (out_info_json != nullptr) {
            const Status info = give(out_info_json, Json{{"store_kind", opened.value().store_kind},
                                                          {"storage", opened.value().storage},
                                                          {"fallback_reason", opened.value().fallback_reason},
                                                          {"created", opened.value().created}});
            if (!info.ok()) return info;
        }
        *out_keys = new ap_device_keys{std::move(opened.value().keys), nullptr};
        return okStatus();
    });
}

int32_t ap_device_keys_delete_platform(const uint8_t* options_json, size_t options_size) {
    return guarded([&]() -> Status {
        const Result<PlatformKeyOptions> options = platformKeyOptions(options_json, options_size);
        if (!options.ok()) return options.error();
        crypto::PlatformDeviceKeys::Options platform;
        platform.service_name = options.value().service;
        platform.metadata_dir = options.value().metadata_dir;
        platform.account_or_profile_id = options.value().account;
        if (platform.account_or_profile_id.empty()) {
            Result<std::string> derived = crypto::PlatformDeviceKeys::profileIdFromDirectory(platform.metadata_dir);
            if (!derived.ok()) return derived.error();
            platform.account_or_profile_id = derived.take();
        }
        return crypto::PlatformDeviceKeys::deleteKeys(platform);
    });
}
