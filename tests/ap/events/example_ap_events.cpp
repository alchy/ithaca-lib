// @component ap_events-tests
// @purpose   Prekladany priklad ze stranky docs/api/ap_events.md: zapis udalosti katalogu protokolu i vlastniho katalogu aplikace do loggeru a cteni odberatelem.
// @depends   ap_events, log
#include <doctest.h>

#include <ithaca/ap/events/event.h>
#include <ithaca/log/log.h>

#include <string>
#include <vector>

using namespace ithaca;
namespace events = ithaca::ap::events;

TEST_CASE("priklad: udalost katalogu v logu") {
    log::Logger logger;
    logger.setConsole(false);
    std::vector<log::LogEntry> entries;
    logger.addSubscriber([&](const log::LogEntry& entry) { entries.push_back(entry); });

    // Pole v poradi katalogu; kanal a uroven urcuje katalog, ne volajici.
    const Status status = events::writeEvent(logger, events::EventId::ControlConnecting,
                                             {events::Field::text("relay.example.com:443"), events::Field::integer(1)});
    REQUIRE(status.ok());
    REQUIRE(entries.size() == 1);
    CHECK(entries[0].topic == "ap.transport");
    CHECK(entries[0].sev == log::Severity::Info);
    CHECK(entries[0].message == "{\"event\":\"control_connecting\",\"relay\":\"relay.example.com:443\",\"attempt\":1}");

    // Spatny pocet nebo typ poli je chyba volajiciho; do logu se nic nezapise.
    CHECK(events::writeEvent(logger, events::EventId::ControlConnecting, {events::Field::integer(1)}).code ==
          ErrorCode::InvalidArgument);
    CHECK(entries.size() == 1);

    // E-mail do logu jen zkracene.
    CHECK(events::emailHint("tomas@example.com") == "t***@example.com");
}

// ---- Vlastni katalog aplikace (stejny text je v docs/api/ap_events.md) ----

namespace app_log {

// Tabulku aplikace typicky vygeneruje jeji nastroj ze schemat kontraktu; tady je psana rucne.
constexpr const char* kSides[] = {"left", "right"};
constexpr events::FieldInfo kGrantFields[] = {
    {"peer_device_id", events::FieldType::Id32},
    {"side", events::FieldType::Enum, "side", kSides, 2},
    {"granted", events::FieldType::Boolean},
    {"valid_for", events::FieldType::Seconds},
};
constexpr events::EventSpec kEvents[] = {
    {"app_started", log::Severity::Info, "app.core", nullptr, 0},
    {"app_grant_changed", log::Severity::Warning, "app.access", kGrantFields, 4},
};
enum Event : size_t { AppStarted = 0, AppGrantChanged = 1 };   // index do kEvents
constexpr events::EventCatalog kCatalog{kEvents, 2};

}  // namespace app_log

TEST_CASE("priklad: vlastni katalog aplikace") {
    log::Logger logger;
    logger.setConsole(false);
    std::vector<log::LogEntry> entries;
    logger.addSubscriber([&](const log::LogEntry& entry) { entries.push_back(entry); });

    // Jednou pri startu (nebo v testu aplikace): tvar katalogu.
    REQUIRE(events::validateCatalog(app_log::kCatalog).ok());

    const std::vector<uint8_t> peer(32, 0xCD);
    const Status status = events::writeEvent(logger, app_log::kCatalog, app_log::AppGrantChanged,
                                             {events::Field::bytes(peer), events::Field::text("left"),
                                              events::Field::boolean(true), events::Field::integer(28800)});
    REQUIRE(status.ok());
    REQUIRE(entries.size() == 1);
    CHECK(entries[0].topic == "app.access");
    CHECK(entries[0].sev == log::Severity::Warning);
    std::string peer_hex;                                   // id jako hex velkymi pismeny
    for (int i = 0; i < 32; ++i) peer_hex += "CD";
    CHECK(entries[0].message == "{\"event\":\"app_grant_changed\",\"peer_device_id\":\"" + peer_hex +
                                    "\",\"side\":\"left\",\"granted\":true,\"valid_for\":28800}");

    // Hodnota mimo vycet: chyba, do logu nic.
    CHECK(events::writeEvent(logger, app_log::kCatalog, app_log::AppGrantChanged,
                             {events::Field::bytes(peer), events::Field::text("middle"), events::Field::boolean(true),
                              events::Field::integer(1)}).code == ErrorCode::InvalidArgument);
    CHECK(entries.size() == 1);

    // Zprava bez zapisu (napr. pro vlastni vystup) a hledani podle jmena.
    const Result<std::string> started = events::encodeEvent(app_log::kCatalog, app_log::AppStarted, {});
    CHECK(started.value() == "{\"event\":\"app_started\"}");
    CHECK(events::findEvent(app_log::kCatalog, "app_grant_changed") == &app_log::kEvents[1]);
}
