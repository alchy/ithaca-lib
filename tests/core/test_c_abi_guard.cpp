// @component core-tests
// @purpose   Test c_abi_guard.h: wipeMemory/wipeString, hex prevody, checkJsonDepthLimit a guardedCAbiCall bez nlohmann/json.
// @depends   core
#include <doctest.h>

#include <ithaca/core/c_abi_guard.h>

#include <array>
#include <stdexcept>
#include <string>
#include <vector>

using namespace ithaca;

TEST_CASE("c_abi_guard: wipeMemory a wipeString bezpecne vynuluji data") {
    std::array<uint8_t, 16> raw{};
    raw.fill(0xAB);
    core::wipeMemory(raw.data(), raw.size());
    for (uint8_t b : raw) CHECK(b == 0);
    core::wipeMemory(nullptr, 0);
    core::wipeMemory(nullptr, 10);

    std::string secret = "tajne-heslo-123";
    core::wipeString(secret);
    CHECK(secret.empty());
}

TEST_CASE("c_abi_guard: hex prevody a parseHexFixed") {
    const std::vector<uint8_t> bytes = {0x00, 0x0a, 0x5f, 0xff};
    CHECK(core::toHexLower(bytes) == "000a5fff");

    std::string acc = "0x";
    core::appendHexLower(acc, bytes);
    CHECK(acc == "0x000a5fff");

    CHECK(core::hexNibble('0') == 0);
    CHECK(core::hexNibble('9') == 9);
    CHECK(core::hexNibble('a') == 10);
    CHECK(core::hexNibble('F') == 15);
    CHECK(core::hexNibble('g') == -1);
    CHECK(core::hexNibble(' ') == -1);

    std::array<uint8_t, 4> parsed{};
    REQUIRE(core::parseHexFixed("000A5fFF", parsed));
    CHECK(parsed == std::array<uint8_t, 4>{0x00, 0x0a, 0x5f, 0xff});

    // Chyba delky nebo znaku vynuluje cilove pole.
    CHECK_FALSE(core::parseHexFixed("000a5f", parsed));
    CHECK(parsed == std::array<uint8_t, 4>{0, 0, 0, 0});

    parsed.fill(0x99);
    CHECK_FALSE(core::parseHexFixed("000a5fzz", parsed));
    CHECK(parsed == std::array<uint8_t, 4>{0, 0, 0, 0});
}

TEST_CASE("c_abi_guard: checkJsonDepthLimit rozlisuje vnoreni i retezce s escapovanim") {
    CHECK(core::checkJsonDepthLimit(R"({"a":[{"b":1}]})", 3).ok());
    CHECK(core::checkJsonDepthLimit(R"({"a":[{"b":1}]})", 2).code == ErrorCode::Format);

    // Zavorky uvnitr retezce (vcetne escapovanych uvozovek a lomitka) se nepocitaji.
    const std::string tricky = R"({"s":"{{{{[[[[ \"{{{\" \\\"[[["})";
    CHECK(core::checkJsonDepthLimit(tricky, 1).ok());

    std::string deep(40, '[');
    deep.append(40, ']');
    CHECK(core::checkJsonDepthLimit(deep, 32).code == ErrorCode::Format);
    CHECK(core::checkJsonDepthLimit(deep, 40).ok());
}

TEST_CASE("c_abi_guard: guardedCAbiCall zachyti chyby i C++ vyjimky") {
    int ok_calls = 0;
    ErrorCode last_code = ErrorCode::Ok;
    std::string last_msg;
    auto on_ok = [&]() { ++ok_calls; };
    auto on_err = [&](ErrorCode c, std::string_view m) {
        last_code = c;
        last_msg = std::string(m);
    };

    CHECK(core::guardedCAbiCall([]() -> Status { return okStatus(); }, on_ok, on_err) == AP_OK);
    CHECK(ok_calls == 1);

    CHECK(core::guardedCAbiCall([]() -> Status { return makeError(ErrorCode::Format, "bad"); }, on_ok, on_err) == AP_FORMAT);
    CHECK(last_code == ErrorCode::Format);
    CHECK(last_msg == "bad");

    CHECK(core::guardedCAbiCall([]() -> Status { throw std::runtime_error("boom"); }, on_ok, on_err) == AP_INTERNAL);
    CHECK(last_code == ErrorCode::Internal);
    CHECK(last_msg.find("boom") != std::string::npos);

    CHECK(core::guardedCAbiCall([]() -> Status { throw 42; }, on_err) == AP_INTERNAL);
    CHECK(last_code == ErrorCode::Internal);
}
