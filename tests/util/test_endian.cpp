// @component util-tests
// @purpose   Test pomocniku poradi bajtu: zname vzory big- i little-endian, krajni hodnoty, nezarovnane adresy, zpetne cteni a vypocet za prekladu (constexpr).
// @depends   util
#include <doctest.h>

#include <ithaca/util/endian.h>

#include <array>
#include <cstdint>
#include <cstring>

using namespace ithaca;

namespace {

// Vypocet za prekladu: funkce jsou constexpr.
constexpr uint32_t roundTripBe32(uint32_t value) {
    std::array<uint8_t, 4> buffer{};
    util::putBe32(buffer.data(), value);
    return util::getBe32(buffer.data());
}
static_assert(roundTripBe32(0xDEADBEEFu) == 0xDEADBEEFu);

constexpr uint64_t roundTripLe64(uint64_t value) {
    std::array<uint8_t, 8> buffer{};
    util::putLe64(buffer.data(), value);
    return util::getLe64(buffer.data());
}
static_assert(roundTripLe64(0x0123456789ABCDEFull) == 0x0123456789ABCDEFull);

}  // namespace

TEST_CASE("endian: zapis big-endian dava sitove poradi bajtu") {
    uint8_t buffer[8] = {};
    util::putBe16(buffer, 0x0102);
    CHECK(std::memcmp(buffer, "\x01\x02", 2) == 0);
    util::putBe32(buffer, 0x01020304u);
    CHECK(std::memcmp(buffer, "\x01\x02\x03\x04", 4) == 0);
    util::putBe64(buffer, 0x0102030405060708ull);
    CHECK(std::memcmp(buffer, "\x01\x02\x03\x04\x05\x06\x07\x08", 8) == 0);
}

TEST_CASE("endian: zapis little-endian dava nejnizsi bajt prvni") {
    uint8_t buffer[8] = {};
    util::putLe16(buffer, 0x0102);
    CHECK(std::memcmp(buffer, "\x02\x01", 2) == 0);
    util::putLe32(buffer, 0x01020304u);
    CHECK(std::memcmp(buffer, "\x04\x03\x02\x01", 4) == 0);
    util::putLe64(buffer, 0x0102030405060708ull);
    CHECK(std::memcmp(buffer, "\x08\x07\x06\x05\x04\x03\x02\x01", 8) == 0);
}

TEST_CASE("endian: cteni znameho vzoru v obou poradich") {
    const uint8_t pattern[8] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    CHECK(util::getBe16(pattern) == 0x0102);
    CHECK(util::getBe32(pattern) == 0x01020304u);
    CHECK(util::getBe64(pattern) == 0x0102030405060708ull);
    CHECK(util::getLe16(pattern) == 0x0201);
    CHECK(util::getLe32(pattern) == 0x04030201u);
    CHECK(util::getLe64(pattern) == 0x0807060504030201ull);
}

TEST_CASE("endian: krajni hodnoty a horni bit (bez znamenkoveho rozsireni)") {
    uint8_t buffer[8] = {};
    for (const uint64_t value : {0ull, 1ull, 0x80ull, 0xFFull, 0x8000000000000000ull, 0xFFFFFFFFFFFFFFFFull}) {
        util::putBe64(buffer, value);
        CHECK(util::getBe64(buffer) == value);
        util::putLe64(buffer, value);
        CHECK(util::getLe64(buffer) == value);
        const uint32_t low32 = static_cast<uint32_t>(value);
        util::putBe32(buffer, low32);
        CHECK(util::getBe32(buffer) == low32);
        util::putLe32(buffer, low32);
        CHECK(util::getLe32(buffer) == low32);
        const uint16_t low16 = static_cast<uint16_t>(value);
        util::putBe16(buffer, low16);
        CHECK(util::getBe16(buffer) == low16);
        util::putLe16(buffer, low16);
        CHECK(util::getLe16(buffer) == low16);
    }
    const uint8_t high[2] = {0xFF, 0xFE};
    CHECK(util::getBe16(high) == 0xFFFE);
    CHECK(util::getLe16(high) == 0xFEFF);
}

TEST_CASE("endian: nezarovnana adresa a zapis jen do svych bajtu") {
    uint8_t buffer[11];
    std::memset(buffer, 0xAA, sizeof(buffer));
    util::putBe64(buffer + 1, 0x1122334455667788ull);   // lichy posun
    CHECK(buffer[0] == 0xAA);
    CHECK(buffer[9] == 0xAA);
    CHECK(util::getBe64(buffer + 1) == 0x1122334455667788ull);
    CHECK(util::getLe32(buffer + 1) == 0x44332211u);
    util::putLe16(buffer + 9, 0xBEEF);
    CHECK(buffer[9] == 0xEF);
    CHECK(buffer[10] == 0xBE);
    CHECK(util::getBe64(buffer + 1) == 0x1122334455667788ull);   // sousedni bajty nedotcene
}
