// @component third_party-tests
// @purpose   Smoke test nlohmann/json: rozbor textu, cteni hodnot, zapis zpet, chybny vstup.
// @depends   -
#include <doctest.h>

#include <nlohmann/json.hpp>

#include <string>

TEST_CASE("json: parse, cteni hodnot a dump") {
    const std::string text = R"({"name":"ithaca","version":3,"layers":["core","io"],"gui":true})";

    const nlohmann::json doc = nlohmann::json::parse(text);
    CHECK(doc.at("name").get<std::string>() == "ithaca");
    CHECK(doc.at("version").get<int>() == 3);
    CHECK(doc.at("layers").size() == 2);
    CHECK(doc.at("layers").at(1).get<std::string>() == "io");
    CHECK(doc.at("gui").get<bool>());

    // dump() radi klice abecedne; opetovny rozbor musi dat stejny dokument.
    const std::string dumped = doc.dump();
    CHECK(dumped == R"({"gui":true,"layers":["core","io"],"name":"ithaca","version":3})");
    CHECK(nlohmann::json::parse(dumped) == doc);
}

TEST_CASE("json: chybny vstup jde zachytit bez vyjimky") {
    // Treti parametr false = nevyhazovat vyjimku, vratit hodnotu "discarded".
    const nlohmann::json bad = nlohmann::json::parse("{\"a\": ", nullptr, false);
    CHECK(bad.is_discarded());
}
