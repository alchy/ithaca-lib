// @component core-tests
// @purpose   Test verze knihovny: retezec odpovida makrum i cislum z funkci.
// @depends   core
#include <doctest.h>

#include <ithaca/core/version.h>

#include <string>

TEST_CASE("versionString sklada MAJOR.MINOR.PATCH z maker hlavicky") {
    const std::string expected = std::to_string(ITHACA_LIB_VERSION_MAJOR) + "." +
                                 std::to_string(ITHACA_LIB_VERSION_MINOR) + "." +
                                 std::to_string(ITHACA_LIB_VERSION_PATCH);
    CHECK(std::string(ithaca::core::versionString()) == expected);
}

TEST_CASE("cisla verze z funkci odpovidaji makrum") {
    CHECK(ithaca::core::versionMajor() == ITHACA_LIB_VERSION_MAJOR);
    CHECK(ithaca::core::versionMinor() == ITHACA_LIB_VERSION_MINOR);
    CHECK(ithaca::core::versionPatch() == ITHACA_LIB_VERSION_PATCH);
}

TEST_CASE("versionString vraci porad stejny staticky retezec") {
    CHECK(ithaca::core::versionString() == ithaca::core::versionString());
    CHECK(ithaca::core::versionString()[0] != '\0');
}

#ifdef ITHACA_TEST_CMAKE_PROJECT_VERSION
TEST_CASE("verze projektu v CMake je nactena z hlavicky") {
    CHECK(std::string(ithaca::core::versionString()) == ITHACA_TEST_CMAKE_PROJECT_VERSION);
}
#endif
