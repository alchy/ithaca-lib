// @component apssh_events-tests
// @purpose   Test, ze katalog udalosti prelozeny do knihovny presne odpovida strojove citelnemu katalogu log-events.json.
// @depends   apssh_events
#include <doctest.h>

#include "../support/apssh_test_util.h"

#include <ithaca/apssh/events/event.h>

#include <string>

using namespace ithaca;
namespace events = ithaca::apssh::events;

namespace {

// Jmeno typu pole tak, jak ho pise log-events.json.
std::string typeName(const events::FieldInfo& field) {
    switch (field.type) {
        case events::FieldType::Text:        return "text";
        case events::FieldType::Integer:     return "integer";
        case events::FieldType::Boolean:     return "boolean";
        case events::FieldType::Seconds:     return "seconds";
        case events::FieldType::Id16:        return "id16";
        case events::FieldType::Id32:        return "id32";
        case events::FieldType::Fingerprint: return "fingerprint";
        case events::FieldType::Enum:        return std::string("enum:") + field.enum_name;
    }
    return "?";
}

}  // namespace

TEST_CASE("katalog v knihovne = log-events.json: udalosti, urovne, kanaly, pole, typy a vycty") {
    const io::Json fixture = apssh_test::loadFixture("log-events.json");
    const io::Json& catalog = fixture.at("events");
    REQUIRE(catalog.size() == events::kEventCount);
    CHECK(fixture.at("maximum_message_bytes").get<size_t>() == events::kEventMessageMaxBytes);

    for (size_t index = 0; index < catalog.size(); ++index) {
        const io::Json& expected = catalog.at(index);
        const std::string name = expected.at("event").get<std::string>();
        CAPTURE(name);
        const events::EventInfo* info = events::eventInfo(static_cast<events::EventId>(index));
        REQUIRE(info != nullptr);
        CHECK(static_cast<size_t>(info->id) == index);
        CHECK(info->name == name);
        CHECK(std::string(log::severity_to_string(info->severity)) == expected.at("level").get<std::string>());
        CHECK(info->channel == expected.at("channel").get<std::string>());
        CHECK(events::findEvent(name) == info);

        const io::Json& fields = expected.at("fields");
        REQUIRE(info->field_count == fields.size());
        for (size_t i = 0; i < fields.size(); ++i) {
            const Result<events::FieldInfo> field = events::eventField(info->id, i);
            REQUIRE(field.ok());
            CHECK(field.value().name == fields.at(i).at("name").get<std::string>());
            CHECK(typeName(field.value()) == fields.at(i).at("type").get<std::string>());
            if (field.value().type != events::FieldType::Enum) {
                CHECK(field.value().enum_value_count == 0);
                continue;
            }
            // Hodnoty vyctu ve stejnem poradi jako v katalogu.
            const io::Json& values = fixture.at("enums").at(field.value().enum_name);
            REQUIRE(field.value().enum_value_count == values.size());
            for (size_t v = 0; v < values.size(); ++v) {
                CHECK(field.value().enum_values[v] == values.at(v).get<std::string>());
            }
        }
        CHECK(events::eventField(info->id, fields.size()).error().code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("katalog: kanaly a urovne jsou jen ty z log-events.json a kanal se vejde do loggeru") {
    const io::Json fixture = apssh_test::loadFixture("log-events.json");
    for (size_t index = 0; index < events::kEventCount; ++index) {
        const events::EventInfo* info = events::eventInfo(static_cast<events::EventId>(index));
        REQUIRE(info != nullptr);
        bool known_channel = false;
        for (const io::Json& channel : fixture.at("channels")) known_channel = known_channel || channel.get<std::string>() == info->channel;
        CHECK(known_channel);
        bool known_level = false;
        for (const io::Json& level : fixture.at("levels")) {
            known_level = known_level || level.get<std::string>() == log::severity_to_string(info->severity);
        }
        CHECK(known_level);
        CHECK(std::string(info->channel).size() < log::Logger::kComponentMax);
    }
}

TEST_CASE("katalog: dotaz mimo katalog") {
    CHECK(events::eventInfo(static_cast<events::EventId>(events::kEventCount)) == nullptr);
    CHECK(events::eventInfo(static_cast<events::EventId>(65535)) == nullptr);
    CHECK(events::findEvent("no_such_event") == nullptr);
    CHECK(events::findEvent("") == nullptr);
    CHECK(events::eventField(static_cast<events::EventId>(events::kEventCount), 0).error().code == ErrorCode::InvalidArgument);
    // Vycet EventId odpovida poradi katalogu.
    CHECK(events::eventInfo(events::EventId::ControlConnecting)->name == std::string("control_connecting"));
    CHECK(events::eventInfo(events::EventId::RelayHandshakeStarted)->name == std::string("relay_handshake_started"));
    CHECK(events::eventInfo(events::EventId::Write)->name == std::string("write"));
}
