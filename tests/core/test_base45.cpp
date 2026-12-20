// @component core-tests
// @purpose   Test Base45: vektory RFC 9285 (kap. 4.3 a 4.4), meze z kap. 6 ("FGW" platne, "GGW" ne) a negativni pripady.
// @depends   core
#include <doctest.h>

#include <ithaca/core/base45.h>
#include <ithaca/core/result.h>

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

using namespace ithaca;

namespace {

std::vector<uint8_t> bytesOf(std::string_view text) { return std::vector<uint8_t>(text.begin(), text.end()); }

ErrorCode decodeError(std::string_view text) {
    const auto decoded = core::base45Decode(text);
    return decoded.ok() ? ErrorCode::Ok : decoded.error().code;
}

}  // namespace

TEST_CASE("base45: RFC 9285 kap. 4.3 a 4.4") {
    const std::pair<const char*, const char*> vectors[] = {
        {"AB", "BB8"}, {"Hello!!", "%69 VD92EX0"}, {"base-45", "UJCLQE7W581"}, {"ietf!", "QED8WEX0"}, {"", ""},
    };
    for (const auto& [plain, encoded] : vectors) {
        CHECK(core::base45Encode(bytesOf(plain)) == encoded);
        const auto decoded = core::base45Decode(encoded);
        REQUIRE(decoded.ok());
        CHECK(decoded.value() == bytesOf(plain));
    }
}

TEST_CASE("base45: RFC 9285 kap. 6 - meze hodnot") {
    const auto max = core::base45Decode("FGW");   // 65535
    REQUIRE(max.ok());
    CHECK(max.value() == std::vector<uint8_t>{0xFF, 0xFF});
    CHECK(decodeError("GGW") == ErrorCode::Format);   // 65536
    const auto byte_max = core::base45Decode("U5");   // 255 = 30 + 5 * 45
    REQUIRE(byte_max.ok());
    CHECK(byte_max.value() == std::vector<uint8_t>{0xFF});
    CHECK(decodeError("V5") == ErrorCode::Format);    // 256 = posledni dvojice nad bajt
}

TEST_CASE("base45: striktni dekodovani - znaky a delka") {
    CHECK(decodeError("bb8") == ErrorCode::Format);     // mala pismena nejsou v abecede
    CHECK(decodeError("BB") == ErrorCode::Format);      // 11 + 11 * 45 = 506 > 255
    CHECK(decodeError("00") == ErrorCode::Ok);
    CHECK(decodeError("B") == ErrorCode::Format);       // delka mod 3 == 1
    CHECK(decodeError("BB8B") == ErrorCode::Format);
    CHECK(decodeError("BB_") == ErrorCode::Format);     // znak mimo abecedu
    CHECK(decodeError("BB8\n") == ErrorCode::Format);
    std::array<uint8_t, 4> small{};
    const auto too_small = core::base45DecodeInto("%69 VD92EX0", small);
    REQUIRE_FALSE(too_small.ok());
    CHECK(too_small.error().code == ErrorCode::InvalidArgument);
    std::array<uint8_t, 7> exact{};
    const auto written = core::base45DecodeInto("%69 VD92EX0", exact);
    REQUIRE(written.ok());
    CHECK(written.value() == 7);
}
