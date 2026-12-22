// @component ap_events-tests
// @purpose   Test koderu udalosti: vsech 106 zlatych zprav bajt po bajtu, pravidla serializace, e-mail, radek relay, zapis do loggeru, chyby a katalog aplikace (EventCatalog).
// @depends   ap_events
#include <doctest.h>

#include "../support/ap_test_util.h"

#include <ithaca/ap/events/event.h>

#include <nlohmann/json.hpp>

#include <deque>
#include <map>
#include <string>
#include <vector>

using namespace ithaca;
namespace events = ithaca::ap::events;
using events::EventId;
using events::Field;

namespace {

// Ze zlate zpravy vytahne hodnoty poli (v poradi) a prevede je na vstup koderu podle typu pole
// z katalogu: id a otisky z hex zpet na bajty.
std::vector<Field> fieldsFromGolden(const events::EventInfo& info, const std::string& message) {
    const nlohmann::ordered_json parsed = nlohmann::ordered_json::parse(message);
    REQUIRE(parsed.size() == info.field_count + 1);
    std::vector<Field> fields;
    size_t index = 0;
    for (auto item = parsed.begin(); item != parsed.end(); ++item, ++index) {
        if (index == 0) {
            REQUIRE(item.key() == "event");
            continue;
        }
        const Result<events::FieldInfo> field = events::eventField(info.id, index - 1);
        REQUIRE(field.ok());
        REQUIRE(item.key() == field.value().name);
        switch (field.value().type) {
            case events::FieldType::Text:
            case events::FieldType::Enum:
                fields.push_back(Field::text(item.value().get<std::string>()));
                break;
            case events::FieldType::Integer:
            case events::FieldType::Seconds:
                fields.push_back(Field::integer(item.value().get<uint64_t>()));
                break;
            case events::FieldType::Boolean:
                fields.push_back(Field::boolean(item.value().get<bool>()));
                break;
            case events::FieldType::Id16:
            case events::FieldType::Id32:
            case events::FieldType::Fingerprint:
                fields.push_back(Field::bytes(ap_test::hexBytes(item.value().get<std::string>())));
                break;
        }
    }
    return fields;
}

// Zakodovana hodnota pole `name` ve zlate zprave (od dvojtecky po carku pred dalsim polem / konec).
std::string goldenValue(const std::string& message, const std::string& name, const std::string& next_name) {
    const std::string start_mark = "\"" + name + "\":";
    const size_t start = message.find(start_mark);
    REQUIRE(start != std::string::npos);
    const size_t begin = start + start_mark.size();
    const size_t end = next_name.empty() ? message.size() - 1 : message.find(",\"" + next_name + "\":", begin);
    REQUIRE(end != std::string::npos);
    return message.substr(begin, end - begin);
}

std::string encoded(EventId id, std::initializer_list<Field> fields) {
    const Result<std::string> message = events::encodeEvent(id, fields);
    REQUIRE_MESSAGE(message.ok(), errorText(message.error()));
    return message.value();
}

ErrorCode encodeError(EventId id, std::initializer_list<Field> fields) { return events::encodeEvent(id, fields).error().code; }

const std::vector<uint8_t> kId16(16, 0xAB);
const std::vector<uint8_t> kId32(32, 0xCD);

}  // namespace

TEST_CASE("zlate zpravy: kazda ze 107 udalosti katalogu da bajtove shodnou zpravu, kanal a uroven") {
    const io::Json fixture = ap_test::loadFixture("log-events.json");
    const io::Json& examples = fixture.at("examples");
    REQUIRE(examples.size() == events::kEventCount);
    REQUIRE(examples.size() == 107);

    ap_test::EventLog log;
    for (size_t index = 0; index < examples.size(); ++index) {
        const io::Json& example = examples.at(index);
        const std::string golden = example.at("message").get<std::string>();
        const events::EventInfo* info = events::eventInfo(static_cast<EventId>(index));
        REQUIRE(info != nullptr);
        CAPTURE(info->name);

        const std::vector<Field> fields = fieldsFromGolden(*info, golden);
        const Result<std::string> message = events::encodeEvent(info->id, fields);
        REQUIRE_MESSAGE(message.ok(), errorText(message.error()));
        CHECK(message.value() == golden);
        CHECK(message.value().size() <= events::kEventMessageMaxBytes);

        // Zapis do loggeru: kanal a uroven z katalogu, zprava bez orezu.
        REQUIRE(events::writeEvent(log.logger, info->id, fields).ok());
        REQUIRE(log.events.size() == index + 1);
        CHECK(log.events.back().channel == example.at("channel").get<std::string>());
        CHECK(log.events.back().level == example.at("level").get<std::string>());
        CHECK(log.events.back().message == golden);
    }
}

TEST_CASE("zlate zpravy: radek relay se slozi ze zaznamu loggeru bez noveho kodovani") {
    const io::Json fixture = ap_test::loadFixture("log-events.json");
    int checked = 0;
    for (const io::Json& example : fixture.at("examples")) {
        if (!example.contains("relay_line")) continue;
        log::LogEntry entry;
        entry.timestamp_us = example.at("timestamp_us").get<long long>();
        entry.topic = example.at("channel").get<std::string>();
        REQUIRE(log::severity_from_string(example.at("level").get<std::string>(), entry.sev));
        entry.message = example.at("message").get<std::string>();
        const Result<std::string> line = events::relayLine(entry);
        REQUIRE(line.ok());
        CHECK(line.value() == example.at("relay_line").get<std::string>());
        ++checked;
    }
    CHECK(checked >= 22);   // 8 udalosti provozniho logu a 14 auditnich

    log::LogEntry other;
    other.message = "volny text";
    CHECK(events::relayLine(other).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("pravidla serializace: priklady encoding_examples z log-events.json") {
    const io::Json fixture = ap_test::loadFixture("log-events.json");
    int texts = 0;
    for (const io::Json& example : fixture.at("encoding_examples")) {
        CAPTURE(example.at("description").get<std::string>());
        const std::string golden = example.at("message").get<std::string>();
        const io::Json& fields = example.at("fields");
        for (size_t i = 0; i < fields.size(); ++i) {
            const std::string name = fields.at(i).at("name").get<std::string>();
            const std::string next = i + 1 < fields.size() ? fields.at(i + 1).at("name").get<std::string>() : "";
            const std::string expected = goldenValue(golden, name, next);
            const io::Json& value = fields.at(i).at("value");
            // Udalost encoding_example v katalogu neni: hodnota se zakoduje polem stejneho typu jine udalosti.
            if (value.is_string()) {
                CHECK(encoded(EventId::ControlConnecting, {Field::text(value.get<std::string>()), Field::integer(1)}) ==
                      "{\"event\":\"control_connecting\",\"relay\":" + expected + ",\"attempt\":1}");
                ++texts;
            } else if (value.is_boolean()) {
                CHECK(encoded(EventId::CompatRequested,
                              {Field::text("1"), Field::text("203.0.113.7"), Field::text("1.0.0"), Field::boolean(value.get<bool>())}) ==
                      "{\"event\":\"compat_requested\",\"node\":\"1\",\"client_address\":\"203.0.113.7\","
                      "\"client_version\":\"1.0.0\",\"compatible\":" + expected + "}");
            } else {
                CHECK(encoded(EventId::ControlConnecting, {Field::text("r"), Field::integer(value.get<uint64_t>())}) ==
                      "{\"event\":\"control_connecting\",\"relay\":\"r\",\"attempt\":" + expected + "}");
            }
        }
    }
    CHECK(texts >= 5);
}

TEST_CASE("pravidla serializace: meze cisel, U+007F, lomitko, text presne 64 znaku") {
    CHECK(encoded(EventId::ControlConnecting, {Field::text("a/b\x7F"), Field::integer(18446744073709551615ull)}) ==
          "{\"event\":\"control_connecting\",\"relay\":\"a/b\x7F\",\"attempt\":18446744073709551615}");
    const std::string exact(64, 'x');
    CHECK(encoded(EventId::ControlConnecting, {Field::text(exact), Field::integer(0)}) ==
          "{\"event\":\"control_connecting\",\"relay\":\"" + exact + "\",\"attempt\":0}");
    CHECK(encoded(EventId::ControlConnecting, {Field::text(exact + "y"), Field::integer(0)}) ==
          "{\"event\":\"control_connecting\",\"relay\":\"" + exact + "\",\"attempt\":0}");
    CHECK(encoded(EventId::ControlConnecting, {Field::text(""), Field::integer(0)}) ==
          "{\"event\":\"control_connecting\",\"relay\":\"\",\"attempt\":0}");
    // Kraceni je pred escapovanim: 64 uvozovek da 128 znaku ve zprave.
    const std::string quotes(70, '"');
    std::string escaped;
    for (int i = 0; i < 64; ++i) escaped += "\\\"";
    CHECK(encoded(EventId::ControlConnecting, {Field::text(quotes), Field::integer(0)}) ==
          "{\"event\":\"control_connecting\",\"relay\":\"" + escaped + "\",\"attempt\":0}");
}

TEST_CASE("id a otisky: bajty jako hex velkymi pismeny, prazdne = nezname") {
    CHECK(encoded(EventId::LegClosed, {Field::bytes(kId16), Field::text("local")}) ==
          "{\"event\":\"leg_closed\",\"session_id\":\"ABABABABABABABABABABABABABABABAB\",\"reason\":\"local\"}");
    CHECK(encoded(EventId::LegClosed, {Field::bytes({}), Field::text("local")}) ==
          "{\"event\":\"leg_closed\",\"session_id\":\"\",\"reason\":\"local\"}");

    // Vycet, ktery povoluje prazdnou hodnotu (pending_kind, pending_state).
    CHECK(encoded(EventId::HelloCompleted, {Field::text("ap"), Field::text("unregistered"), Field::text(""),
                                            Field::integer(1), Field::text(""), Field::text("")}) ==
          "{\"event\":\"hello_completed\",\"realm\":\"ap\",\"device_state\":\"unregistered\",\"user_id\":\"\","
          "\"protocol_version\":1,\"pending_kind\":\"\",\"pending_state\":\"\"}");
}

TEST_CASE("chyby koderu: pocet poli, typ, vycet, delka id, neplatne UTF-8, udalost mimo katalog") {
    CHECK(encodeError(EventId::ControlConnecting, {Field::text("r")}) == ErrorCode::InvalidArgument);
    CHECK(encodeError(EventId::ControlConnecting, {Field::text("r"), Field::integer(1), Field::integer(2)}) ==
          ErrorCode::InvalidArgument);
    CHECK(encodeError(EventId::ControlConnecting, {Field::integer(1), Field::integer(1)}) == ErrorCode::InvalidArgument);
    CHECK(encodeError(EventId::ControlConnecting, {Field::text("r"), Field::text("1")}) == ErrorCode::InvalidArgument);
    CHECK(encodeError(EventId::ControlConnecting, {Field::text("r"), Field::boolean(true)}) == ErrorCode::InvalidArgument);
    CHECK(encodeError(EventId::ControlConnecting, {Field::bytes(kId16), Field::integer(1)}) == ErrorCode::InvalidArgument);
    CHECK(encodeError(EventId::ControlConnecting, {Field::text("\xFF"), Field::integer(1)}) == ErrorCode::InvalidArgument);
    // Hodnota mimo vycet (i prazdna, kdyz ji vycet nepovoluje) a volny text misto vyctu.
    CHECK(encodeError(EventId::LegClosed, {Field::bytes(kId16), Field::text("because")}) == ErrorCode::InvalidArgument);
    CHECK(encodeError(EventId::LegClosed, {Field::bytes(kId16), Field::text("")}) == ErrorCode::InvalidArgument);
    CHECK(encodeError(EventId::LegClosed, {Field::bytes(kId16), Field::integer(1)}) == ErrorCode::InvalidArgument);
    // Id spatne delky nebo jako text.
    CHECK(encodeError(EventId::LegClosed, {Field::bytes(kId32), Field::text("local")}) == ErrorCode::InvalidArgument);
    CHECK(encodeError(EventId::LegClosed, {Field::text("ABAB"), Field::text("local")}) == ErrorCode::InvalidArgument);
    CHECK(encodeError(static_cast<EventId>(events::kEventCount), {}) == ErrorCode::InvalidArgument);

    // Pri chybe se do loggeru nic nezapise.
    ap_test::EventLog log;
    CHECK(events::writeEvent(log.logger, EventId::LegClosed, {Field::bytes(kId16), Field::text("because")}).code ==
          ErrorCode::InvalidArgument);
    CHECK(log.events.empty());
}

TEST_CASE("nejdelsi zprava katalogu projde loggerem cela (delsi nez 255 B)") {
    // Auditni udalost s poli na mezich: texty po 64 znacich o 4 bajtech.
    std::string wide;
    for (int i = 0; i < 64; ++i) wide += "\xF0\x9F\x98\x80";
    ap_test::EventLog log;
    REQUIRE(events::writeEvent(log.logger, EventId::Connect,
                               {Field::text(wide), Field::text(wide), Field::bytes(kId32), Field::text(wide), Field::text(wide),
                                Field::text("ok"), Field::text("registered"), Field::text(wide), Field::text(wide)})
                .ok());
    REQUIRE(log.events.size() == 1);
    const std::string& message = log.events[0].message;
    CHECK(message.size() > 1500);
    CHECK(message.size() <= events::kEventMessageMaxBytes);
    CHECK(message.back() == '}');
    CHECK(nlohmann::json::accept(message));
}

TEST_CASE("emailHint: prvni znak, tri hvezdicky a domena malymi pismeny") {
    const io::Json fixture = ap_test::loadFixture("log-events.json");
    for (const io::Json& example : fixture.at("email_hint")) {
        CHECK(events::emailHint(example.at("email").get<std::string>()) == example.at("email_hint").get<std::string>());
    }
    CHECK(events::emailHint("Tomas@Firma.CZ") == "t***@firma.cz");
    CHECK(events::emailHint("bez-zavinace") == "b***@");
    CHECK(events::emailHint("") == "***@");
}

TEST_CASE("udalost katalogu aplikace (EventSpec): stejna pravidla zapisu jako katalog protokolu") {
    static constexpr const char* kSides[] = {"left", "right"};
    const events::FieldInfo kFields[] = {{"peer_device_id", events::FieldType::Id32},
                                         {"side", events::FieldType::Enum, "side", kSides, 2}};
    const events::EventSpec kGranted{"app_granted", log::Severity::Warning, "app.test", kFields, 2};
    const Result<std::string> message = events::encodeEvent(kGranted, {Field::bytes(kId32), Field::text("left")});
    REQUIRE(message.ok());
    CHECK(message.value() == "{\"event\":\"app_granted\",\"peer_device_id\":\""
                                 "CDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCDCD\",\"side\":\"left\"}");
    CHECK(events::encodeEvent(kGranted, {Field::bytes(kId16), Field::text("left")}).error().code == ErrorCode::InvalidArgument);
    CHECK(events::encodeEvent(kGranted, {Field::bytes(kId32), Field::text("middle")}).error().code == ErrorCode::InvalidArgument);
    CHECK(events::encodeEvent(kGranted, {Field::bytes(kId32)}).error().code == ErrorCode::InvalidArgument);

    ap_test::EventLog log;
    REQUIRE(events::writeEvent(log.logger, kGranted, {Field::bytes(kId32), Field::text("right")}).ok());
    REQUIRE(log.events.size() == 1);
    CHECK(log.events[0].channel == "app.test");
}

// ---- Katalog aplikace (EventCatalog) ----------------------------------------------------------------

namespace {

// Katalog aplikace postaveny za behu testu (vlastni kopie textu; deque = stale adresy).
struct OwnedCatalog {
    std::deque<std::string>                    strings;
    std::deque<std::vector<const char*>>       enum_values;
    std::deque<std::vector<events::FieldInfo>> fields;
    std::vector<events::EventSpec>             specs;

    const char* keep(std::string text) { return strings.emplace_back(std::move(text)).c_str(); }
    events::EventCatalog view() const { return {specs.data(), specs.size()}; }
};

events::FieldType typeOf(const std::string& name, std::string& enum_name) {
    if (name.rfind("enum:", 0) == 0) {
        enum_name = name.substr(5);
        return events::FieldType::Enum;
    }
    if (name == "integer") return events::FieldType::Integer;
    if (name == "seconds") return events::FieldType::Seconds;
    if (name == "boolean") return events::FieldType::Boolean;
    if (name == "id16") return events::FieldType::Id16;
    if (name == "id32") return events::FieldType::Id32;
    if (name == "fingerprint") return events::FieldType::Fingerprint;
    REQUIRE(name == "text");
    return events::FieldType::Text;
}

// Katalog ve tvaru log-events.json / app-events.json; `channel_prefix` se predradi kanalu.
void buildCatalog(OwnedCatalog& out, const io::Json& catalog, const std::string& channel_prefix) {
    std::map<std::string, const std::vector<const char*>*> enums;
    if (catalog.contains("enums")) {
        for (auto it = catalog.at("enums").begin(); it != catalog.at("enums").end(); ++it) {
            std::vector<const char*>& values = out.enum_values.emplace_back();
            for (const io::Json& value : it.value()) values.push_back(out.keep(value.get<std::string>()));
            enums[it.key()] = &values;
        }
    }
    for (const io::Json& event : catalog.at("events")) {
        events::EventSpec spec;
        spec.name = out.keep(event.at("event").get<std::string>());
        REQUIRE(log::severity_from_string(event.at("level").get<std::string>(), spec.severity));
        spec.channel = out.keep(channel_prefix + event.at("channel").get<std::string>());
        std::vector<events::FieldInfo>& infos = out.fields.emplace_back();
        for (const io::Json& field : event.at("fields")) {
            events::FieldInfo info;
            info.name = out.keep(field.at("name").get<std::string>());
            std::string enum_name;
            info.type = typeOf(field.at("type").get<std::string>(), enum_name);
            if (info.type == events::FieldType::Enum) {
                REQUIRE(enums.count(enum_name) == 1);
                info.enum_name = out.keep(enum_name);
                info.enum_values = enums[enum_name]->data();
                info.enum_value_count = enums[enum_name]->size();
            }
            infos.push_back(info);
        }
        spec.fields = infos.data();
        spec.field_count = infos.size();
        out.specs.push_back(spec);
    }
}

// Hodnoty poli z objektu {jmeno: hodnota} v poradi popisu (bajty jako hex).
std::vector<Field> fieldsFromObject(const events::EventSpec& spec, const io::Json& values) {
    std::vector<Field> fields;
    for (size_t i = 0; i < spec.field_count; ++i) {
        const io::Json& value = values.at(spec.fields[i].name);
        switch (spec.fields[i].type) {
            case events::FieldType::Text:
            case events::FieldType::Enum:     fields.push_back(Field::text(value.get<std::string>())); break;
            case events::FieldType::Integer:
            case events::FieldType::Seconds:  fields.push_back(Field::integer(value.get<uint64_t>())); break;
            case events::FieldType::Boolean:  fields.push_back(Field::boolean(value.get<bool>())); break;
            default:                          fields.push_back(Field::bytes(ap_test::hexBytes(value.get<std::string>()))); break;
        }
    }
    return fields;
}

}  // namespace

TEST_CASE("katalog aplikace: zrcadlo katalogu protokolu da bajtove shodne zpravy (106 zlatych zprav)") {
    const io::Json fixture = ap_test::loadFixture("log-events.json");
    OwnedCatalog mirror;
    buildCatalog(mirror, fixture, "mirror.");   // kanal ap.* katalogu aplikace nepatri
    const events::EventCatalog catalog = mirror.view();
    REQUIRE(events::validateCatalog(catalog).ok());
    REQUIRE(catalog.event_count == events::kEventCount);

    ap_test::EventLog log;
    const io::Json& examples = fixture.at("examples");
    for (size_t index = 0; index < examples.size(); ++index) {
        const std::string golden = examples.at(index).at("message").get<std::string>();
        const events::EventInfo* info = events::eventInfo(static_cast<EventId>(index));
        REQUIRE(info != nullptr);
        CAPTURE(info->name);
        const std::vector<Field> fields = fieldsFromGolden(*info, golden);
        const Result<std::string> message = events::encodeEvent(catalog, index, fields);
        REQUIRE_MESSAGE(message.ok(), errorText(message.error()));
        CHECK(message.value() == golden);
        CHECK(events::findEvent(catalog, info->name) == &catalog.events[index]);

        REQUIRE(events::writeEvent(log.logger, catalog, index, fields).ok());
        CHECK(log.events.back().channel == "mirror." + examples.at(index).at("channel").get<std::string>());
        CHECK(log.events.back().level == examples.at(index).at("level").get<std::string>());
        CHECK(log.events.back().message == golden);
    }
}

TEST_CASE("katalog aplikace: zlate zpravy app-events.json (tytez overuje Python), chyby hodnot a katalogu") {
    const io::Json fixture = ap_test::loadFixture("app-events.json");
    OwnedCatalog owned;
    buildCatalog(owned, fixture.at("catalog"), "");
    const events::EventCatalog catalog = owned.view();
    REQUIRE(events::validateCatalog(catalog).ok());

    ap_test::EventLog log;
    for (const io::Json& item : fixture.at("cases")) {
        const std::string name = item.at("event").get<std::string>();
        CAPTURE(name);
        const events::EventSpec* spec = events::findEvent(catalog, name);
        REQUIRE(spec != nullptr);
        const size_t index = static_cast<size_t>(spec - catalog.events);
        const std::vector<Field> fields = fieldsFromObject(*spec, item.at("fields"));
        const Result<std::string> message = events::encodeEvent(catalog, index, fields);
        REQUIRE_MESSAGE(message.ok(), errorText(message.error()));
        CHECK(message.value() == item.at("message").get<std::string>());
        REQUIRE(events::writeEvent(log.logger, catalog, index, fields).ok());
        CHECK(log.events.back().channel == item.at("channel").get<std::string>());
        CHECK(log.events.back().level == item.at("level").get<std::string>());
    }

    // Chyby hodnot: nic se nezapise.
    const size_t written = log.events.size();
    CHECK(events::encodeEvent(catalog, 1, {Field::bytes(kId32), Field::text("middle"), Field::boolean(true),
                                           Field::integer(1), Field::text("")}).error().code == ErrorCode::InvalidArgument);
    CHECK(events::writeEvent(log.logger, catalog, 1, {Field::bytes(kId16), Field::text("left"), Field::boolean(true),
                                                       Field::integer(1), Field::text("")}).code == ErrorCode::InvalidArgument);
    CHECK(events::writeEvent(log.logger, catalog, 1, {Field::bytes(kId32)}).code == ErrorCode::InvalidArgument);
    CHECK(events::writeEvent(log.logger, catalog, 0, {Field::integer(1)}).code == ErrorCode::InvalidArgument);
    CHECK(events::writeEvent(log.logger, catalog, catalog.event_count, {}).code == ErrorCode::InvalidArgument);
    CHECK(events::encodeEvent(events::EventCatalog{}, 0, {}).error().code == ErrorCode::InvalidArgument);
    CHECK(log.events.size() == written);
    CHECK(events::findEvent(catalog, "app_unknown") == nullptr);

    // Chyby tvaru katalogu (tytez pripady odmita C API a Python).
    for (const io::Json& item : fixture.at("invalid_catalogs")) {
        const std::string description = item.at("description").get<std::string>();
        CAPTURE(description);
        if (description == "neznamy vycet" || description == "neznamy typ" || description == "neznama uroven") continue;   // jen JSON
        OwnedCatalog bad;
        buildCatalog(bad, item.at("catalog"), "");
        CHECK(events::validateCatalog(bad.view()).code == ErrorCode::InvalidArgument);
    }
    const events::FieldInfo kNoValues[] = {{"s", events::FieldType::Enum, "e", nullptr, 0}};
    const events::EventSpec kBad[] = {{"a", log::Severity::Info, "app.x", kNoValues, 1}};
    CHECK(events::validateCatalog({kBad, 1}).code == ErrorCode::InvalidArgument);
    CHECK(events::validateCatalog({nullptr, 1}).code == ErrorCode::InvalidArgument);
    CHECK(events::validateCatalog({}).ok());
}
