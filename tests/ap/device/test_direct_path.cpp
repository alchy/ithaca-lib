// @component ap_device-tests
// @purpose   Zaznam cesty relace: prvni rozhodnuti plati, duvod relay se zapise do logu jednou a pri nedavnem neuspechu rika, kdy pujde zkusit znovu.
// @depends   -
#include "../../../src/ap/device/direct.h"

#include <doctest.h>

#include <string>
#include <vector>

using ithaca::ap::device::SessionPath;

TEST_CASE("session path: the first decision wins and is reported once") {
    std::vector<std::string> reported;
    SessionPath path([&](const std::string& text, const std::string& reason, const std::string& detail) {
        reported.push_back(text + "|" + reason + "|" + detail);
    });
    CHECK(path.get() == "relay");
    CHECK(path.reason().empty());
    path.decide("relay", "no_path", "no probe was answered within 4000 ms");
    path.decide("direct 192.0.2.7:50028", "", "");   // pozdejsi rozhodnuti se ignoruje
    CHECK(path.get() == "relay");
    CHECK(path.reason() == "no_path");
    CHECK(path.detail() == "no probe was answered within 4000 ms");
    REQUIRE(reported.size() == 1);
    CHECK(reported[0] == "relay|no_path|no probe was answered within 4000 ms");
}

TEST_CASE("session path: a direct path has no reason") {
    SessionPath path;
    path.decide("direct 192.0.2.7:50028", "", "");
    CHECK(path.get() == "direct 192.0.2.7:50028");
    CHECK(path.reason().empty());
}
