// @component core-tests
// @purpose   Prekladany priklad ze stranky docs/api/core.md (kod mezi znackami je v dokumentaci).
// @depends   core
#include <doctest.h>

// [example]
#include <ithaca/core/result.h>
#include <ithaca/core/version.h>

#include <string>

// Funkce, ktera muze selhat, vraci Result<T>: bud hodnotu, nebo chybu.
ithaca::Result<int> parsePort(const std::string& text) {
    if (text.empty()) return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "port is empty");
    int port = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') return ithaca::makeError(ithaca::ErrorCode::Format, "port is not a number: " + text);
        port = port * 10 + (c - '0');
        if (port > 65535) return ithaca::makeError(ithaca::ErrorCode::InvalidArgument, "port is out of range: " + text);
    }
    return port;
}

// Funkce bez navratove hodnoty vraci Status.
ithaca::Status checkLibraryVersion(int required_major) {
    if (ithaca::core::versionMajor() != required_major) {
        return ithaca::makeError(ithaca::ErrorCode::Unsupported,
                                 std::string("ithaca-lib ") + ithaca::core::versionString() + " is not supported");
    }
    return ithaca::okStatus();
}

// Volajici chybu bud zpracuje, nebo ji posle dal.
std::string describePort(const std::string& text) {
    const ithaca::Result<int> port = parsePort(text);
    if (!port.ok()) return "error: " + ithaca::errorText(port.error());
    return "port " + std::to_string(port.value());
}
// [/example]

TEST_CASE("priklad core: Result a Status") {
    CHECK(describePort("7277") == "port 7277");
    CHECK(describePort("72x7") == "error: Format: port is not a number: 72x7");
    CHECK(describePort("") == "error: InvalidArgument: port is empty");
    CHECK(checkLibraryVersion(ITHACA_LIB_VERSION_MAJOR).ok());
    CHECK_FALSE(checkLibraryVersion(ITHACA_LIB_VERSION_MAJOR + 1).ok());
}
