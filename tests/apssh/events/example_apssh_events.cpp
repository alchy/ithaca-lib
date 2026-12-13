// @component apssh_events-tests
// @purpose   Prekladany priklad ze stranky docs/api/apssh_events.md: zapis udalosti katalogu do loggeru a cteni odberatelem.
// @depends   apssh_events, log
#include <doctest.h>

#include <ithaca/apssh/events/event.h>
#include <ithaca/log/log.h>

#include <string>
#include <vector>

using namespace ithaca;
namespace events = ithaca::apssh::events;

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
    CHECK(entries[0].topic == "apssh.transport");
    CHECK(entries[0].sev == log::Severity::Info);
    CHECK(entries[0].message == "{\"event\":\"control_connecting\",\"relay\":\"relay.example.com:443\",\"attempt\":1}");

    // Spatny pocet nebo typ poli je chyba volajiciho; do logu se nic nezapise.
    CHECK(events::writeEvent(logger, events::EventId::ControlConnecting, {events::Field::integer(1)}).code ==
          ErrorCode::InvalidArgument);
    CHECK(entries.size() == 1);

    // E-mail do logu jen zkracene.
    CHECK(events::emailHint("tomas@example.com") == "t***@example.com");
}
