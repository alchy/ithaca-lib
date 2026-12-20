// @component ap_events
// @purpose   Implementace koderu udalosti logu ap nad generovanou tabulkou katalogu a nad katalogem aplikace.
// @depends   ap_codec
// @thread    any
#include <ithaca/ap/events/event.h>

#include <ithaca/ap/codec/text.h>

#include <cstdio>

namespace ithaca::ap::events {

namespace {

struct EnumRow {
    const char*        name;
    const char* const* values;
    size_t             value_count;
};

struct FieldRow {
    const char* name;
    FieldType   type;
    int         enum_index;   // index do kEnumRows; -1, kdyz pole neni vycet
};

struct EventRow {
    const char*     name;
    log::Severity   severity;
    const char*     channel;
    const FieldRow* fields;
    size_t          field_count;
};

#include "event_catalog_table.inc"

static_assert(sizeof(kEventRows) / sizeof(kEventRows[0]) == kEventCount, "tabulka katalogu a EventId se rozesly");

// Tabulka EventInfo pro verejne dotazy (stejne poradi jako kEventRows).
struct InfoTable {
    EventInfo rows[kEventCount];
    constexpr InfoTable() : rows() {
        for (size_t i = 0; i < kEventCount; ++i) {
            rows[i].id = static_cast<EventId>(i);
            rows[i].name = kEventRows[i].name;
            rows[i].severity = kEventRows[i].severity;
            rows[i].channel = kEventRows[i].channel;
            rows[i].field_count = kEventRows[i].field_count;
        }
    }
};
constexpr InfoTable kInfoTable{};

const EventRow* eventRow(EventId id) noexcept {
    const size_t index = static_cast<size_t>(id);
    return index < kEventCount ? &kEventRows[index] : nullptr;
}

// Text JSON v uvozovkach podle pravidel katalogu (kap. 2).
void appendJsonText(std::string& out, std::string_view text) {
    out.push_back('"');
    for (const char c : text) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char escaped[8];
                    std::snprintf(escaped, sizeof(escaped), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
                    out += escaped;
                } else {
                    out.push_back(c);   // vcetne U+007F a znaku mimo ASCII (UTF-8 primo)
                }
        }
    }
    out.push_back('"');
}

// Pole udalosti pro koder (z tabulky katalogu nebo z tabulky aplikace).
FieldInfo fieldInfoOf(const FieldRow& row) noexcept {
    FieldInfo info;
    info.name = row.name;
    info.type = row.type;
    if (row.enum_index >= 0) {
        const EnumRow& values = kEnumRows[static_cast<size_t>(row.enum_index)];
        info.enum_name = values.name;
        info.enum_values = values.values;
        info.enum_value_count = values.value_count;
    }
    return info;
}

Error fieldError(const char* event, const FieldInfo& field, const char* what) {
    return makeError(ErrorCode::InvalidArgument,
                     std::string("log event ") + event + ", field " + field.name + ": " + what);
}

// Prida hodnotu pole; vraci chybu, kdyz hodnota nesedi s popisem pole.
Status appendFieldValue(std::string& out, const char* event, const FieldInfo& row, const Field& field) {
    switch (row.type) {
        case FieldType::Text: {
            if (field.kind() != Field::Kind::Text) return fieldError(event, row, "expected text");
            const std::string& text = field.textValue();
            if (!codec::isValidUtf8(text)) return fieldError(event, row, "text is not valid UTF-8");
            appendJsonText(out, std::string_view(text).substr(0, codec::utf8PrefixSize(text, kEventTextMaxCodePoints)));
            return okStatus();
        }
        case FieldType::Enum: {
            if (field.kind() != Field::Kind::Text) return fieldError(event, row, "expected an enum value (text)");
            for (size_t i = 0; i < row.enum_value_count; ++i) {
                if (field.textValue() == row.enum_values[i]) {
                    appendJsonText(out, field.textValue());
                    return okStatus();
                }
            }
            return fieldError(event, row, "value is not in the enum");
        }
        case FieldType::Integer:
        case FieldType::Seconds:
            if (field.kind() != Field::Kind::Integer) return fieldError(event, row, "expected an integer");
            out += std::to_string(field.integerValue());
            return okStatus();
        case FieldType::Boolean:
            if (field.kind() != Field::Kind::Boolean) return fieldError(event, row, "expected a boolean");
            out += field.booleanValue() ? "true" : "false";
            return okStatus();
        case FieldType::Id16:
        case FieldType::Id32:
        case FieldType::Fingerprint: {
            if (field.kind() != Field::Kind::Bytes) return fieldError(event, row, "expected bytes");
            const std::string& raw = field.textValue();
            const size_t expected = row.type == FieldType::Id16 ? 16 : 32;
            if (!raw.empty() && raw.size() != expected) return fieldError(event, row, "wrong number of bytes");
            out.push_back('"');
            out += codec::toHexUpper(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(raw.data()), raw.size()));
            out.push_back('"');
            return okStatus();
        }
    }
    return fieldError(event, row, "unknown field type");
}

char lowerAscii(char c) noexcept { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

}  // namespace

const EventInfo* eventInfo(EventId id) noexcept {
    const size_t index = static_cast<size_t>(id);
    return index < kEventCount ? &kInfoTable.rows[index] : nullptr;
}

const EventInfo* findEvent(std::string_view name) noexcept {
    for (size_t i = 0; i < kEventCount; ++i) {
        if (name == kEventRows[i].name) return &kInfoTable.rows[i];
    }
    return nullptr;
}

Result<FieldInfo> eventField(EventId id, size_t index) {
    const EventRow* event = eventRow(id);
    if (event == nullptr || index >= event->field_count) {
        return makeError(ErrorCode::InvalidArgument, "log event or field index is outside the catalog");
    }
    return fieldInfoOf(event->fields[index]);
}

Field Field::text(std::string_view value) {
    Field field;
    field.kind_ = Kind::Text;
    field.text_.assign(value.data(), value.size());
    return field;
}

Field Field::integer(uint64_t value) {
    Field field;
    field.kind_ = Kind::Integer;
    field.number_ = value;
    return field;
}

Field Field::boolean(bool value) {
    Field field;
    field.kind_ = Kind::Boolean;
    field.number_ = value ? 1 : 0;
    return field;
}

Field Field::bytes(std::span<const uint8_t> value) {
    Field field;
    field.kind_ = Kind::Bytes;
    field.text_.assign(reinterpret_cast<const char*>(value.data()), value.size());
    return field;
}

namespace {

// Spolecny koder: `field_at(i)` vraci popis i-teho pole.
template <typename FieldAt>
Result<std::string> encodeWith(const char* name, size_t field_count, FieldAt&& field_at, std::span<const Field> fields) {
    if (fields.size() != field_count) {
        return makeError(ErrorCode::InvalidArgument, std::string("log event ") + name + ": expected " +
                                                         std::to_string(field_count) + " fields, got " +
                                                         std::to_string(fields.size()));
    }
    std::string message = "{\"event\":";
    appendJsonText(message, name);
    for (size_t i = 0; i < fields.size(); ++i) {
        const FieldInfo info = field_at(i);
        message.push_back(',');
        appendJsonText(message, info.name);
        message.push_back(':');
        const Status status = appendFieldValue(message, name, info, fields[i]);
        if (!status.ok()) return status;
    }
    message.push_back('}');
    return message;
}

}  // namespace

Result<std::string> encodeEvent(EventId id, std::span<const Field> fields) {
    const EventRow* event = eventRow(id);
    if (event == nullptr) return makeError(ErrorCode::InvalidArgument, "log event is outside the catalog");
    return encodeWith(event->name, event->field_count, [&](size_t i) { return fieldInfoOf(event->fields[i]); }, fields);
}

Result<std::string> encodeEvent(const EventSpec& spec, std::span<const Field> fields) {
    if (spec.name == nullptr || spec.name[0] == '\0' || spec.channel == nullptr || (spec.fields == nullptr && spec.field_count != 0)) {
        return makeError(ErrorCode::InvalidArgument, "log event specification is incomplete");
    }
    return encodeWith(spec.name, spec.field_count, [&](size_t i) { return spec.fields[i]; }, fields);
}

Result<std::string> encodeEvent(const EventSpec& spec, std::initializer_list<Field> fields) {
    return encodeEvent(spec, std::span<const Field>(fields.begin(), fields.size()));
}

Status writeEvent(log::Logger& logger, const EventSpec& spec, std::span<const Field> fields) {
    const Result<std::string> message = encodeEvent(spec, fields);
    if (!message.ok()) return message.error();
    logger.logFull(spec.channel, spec.severity, message.value());
    return okStatus();
}

Status writeEvent(log::Logger& logger, const EventSpec& spec, std::initializer_list<Field> fields) {
    return writeEvent(logger, spec, std::span<const Field>(fields.begin(), fields.size()));
}

namespace {

Error catalogError(const std::string& what) { return makeError(ErrorCode::InvalidArgument, "event catalog: " + what); }

bool knownFieldType(FieldType type) noexcept {
    switch (type) {
        case FieldType::Text:
        case FieldType::Integer:
        case FieldType::Boolean:
        case FieldType::Seconds:
        case FieldType::Id16:
        case FieldType::Id32:
        case FieldType::Fingerprint:
        case FieldType::Enum:
            return true;
    }
    return false;
}

bool emptyText(const char* text) noexcept { return text == nullptr || text[0] == '\0'; }

}  // namespace

Status validateCatalog(const EventCatalog& catalog) {
    if (catalog.events == nullptr && catalog.event_count != 0) return catalogError("events is NULL");
    for (size_t i = 0; i < catalog.event_count; ++i) {
        const EventSpec& event = catalog.events[i];
        if (emptyText(event.name)) return catalogError("event " + std::to_string(i) + " has no name");
        const std::string name = event.name;
        for (size_t j = 0; j < i; ++j) {
            if (name == catalog.events[j].name) return catalogError("duplicate event " + name);
        }
        if (emptyText(event.channel)) return catalogError(name + ": empty channel");
        if (std::string_view(event.channel).substr(0, 3) == "ap.") return catalogError(name + ": channel ap.* belongs to the protocol");
        if (event.fields == nullptr && event.field_count != 0) return catalogError(name + ": fields is NULL");
        for (size_t f = 0; f < event.field_count; ++f) {
            const FieldInfo& field = event.fields[f];
            if (emptyText(field.name)) return catalogError(name + ": field " + std::to_string(f) + " has no name");
            const std::string field_name = field.name;
            if (field_name == "event") return catalogError(name + ": field name 'event' is reserved");
            for (size_t g = 0; g < f; ++g) {
                if (field_name == event.fields[g].name) return catalogError(name + ": duplicate field " + field_name);
            }
            if (!knownFieldType(field.type)) return catalogError(name + "." + field_name + ": unknown type");
            if (field.type == FieldType::Enum) {
                if (field.enum_values == nullptr || field.enum_value_count == 0) {
                    return catalogError(name + "." + field_name + ": enum has no values");
                }
                for (size_t v = 0; v < field.enum_value_count; ++v) {
                    if (field.enum_values[v] == nullptr) return catalogError(name + "." + field_name + ": enum value is NULL");
                }
            }
        }
    }
    return okStatus();
}

const EventSpec* findEvent(const EventCatalog& catalog, std::string_view name) noexcept {
    if (catalog.events == nullptr) return nullptr;
    for (size_t i = 0; i < catalog.event_count; ++i) {
        if (catalog.events[i].name != nullptr && name == catalog.events[i].name) return &catalog.events[i];
    }
    return nullptr;
}

Result<std::string> encodeEvent(const EventCatalog& catalog, size_t index, std::span<const Field> fields) {
    if (catalog.events == nullptr || index >= catalog.event_count) return catalogError("event index is outside the catalog");
    return encodeEvent(catalog.events[index], fields);
}

Result<std::string> encodeEvent(const EventCatalog& catalog, size_t index, std::initializer_list<Field> fields) {
    return encodeEvent(catalog, index, std::span<const Field>(fields.begin(), fields.size()));
}

Status writeEvent(log::Logger& logger, const EventCatalog& catalog, size_t index, std::span<const Field> fields) {
    if (catalog.events == nullptr || index >= catalog.event_count) return catalogError("event index is outside the catalog");
    return writeEvent(logger, catalog.events[index], fields);
}

Status writeEvent(log::Logger& logger, const EventCatalog& catalog, size_t index, std::initializer_list<Field> fields) {
    return writeEvent(logger, catalog, index, std::span<const Field>(fields.begin(), fields.size()));
}

Result<std::string> encodeEvent(EventId id, std::initializer_list<Field> fields) {
    return encodeEvent(id, std::span<const Field>(fields.begin(), fields.size()));
}

Status writeEvent(log::Logger& logger, EventId id, std::span<const Field> fields) {
    const Result<std::string> message = encodeEvent(id, fields);
    if (!message.ok()) return message.error();
    const EventRow* event = eventRow(id);
    logger.logFull(event->channel, event->severity, message.value());
    return okStatus();
}

Status writeEvent(log::Logger& logger, EventId id, std::initializer_list<Field> fields) {
    return writeEvent(logger, id, std::span<const Field>(fields.begin(), fields.size()));
}

std::string emailHint(std::string_view email) {
    const size_t at = email.find('@');
    const std::string_view local = email.substr(0, at);
    const std::string_view domain = at == std::string_view::npos ? std::string_view() : email.substr(at + 1);
    std::string hint;
    // Prvni znak muze byt vicebajtovy znak UTF-8: vezme se cely.
    const size_t first_size = codec::utf8PrefixSize(local, 1);
    for (const char c : local.substr(0, first_size)) hint.push_back(lowerAscii(c));
    hint += "***@";
    for (const char c : domain) hint.push_back(lowerAscii(c));
    return hint;
}

Result<std::string> relayLine(const log::LogEntry& entry) {
    static constexpr std::string_view kMessageStart = "{\"event\":";
    if (entry.message.compare(0, kMessageStart.size(), kMessageStart) != 0) {
        return makeError(ErrorCode::InvalidArgument, "log entry is not an ap event message");
    }
    std::string level = log::severity_to_string(entry.sev);
    for (char& c : level) c = lowerAscii(c);
    const long long milliseconds = entry.timestamp_us >= 0 ? entry.timestamp_us / 1000 : 0;

    std::string line = "{\"time\":" + std::to_string(milliseconds) + ",\"level\":";
    appendJsonText(line, level);
    line += ",\"component\":";
    appendJsonText(line, entry.topic);
    line.push_back(',');
    line.append(entry.message, 1, std::string::npos);
    line.push_back('\n');
    return line;
}

}  // namespace ithaca::ap::events
