// @component core-tests
// @purpose   Test hlavicky core/c_buffer.h: preklad cistym C, shoda AP_* s ErrorCode, plneni a uvolneni bufferu s nulovanim.
// @depends   core
#include <doctest.h>

#include <ithaca/core/c_buffer.h>
#include <ithaca/core/result.h>

#include <cstring>
#include <string>

extern "C" int ithaca_c_buffer_check(void);   // c_buffer_check.c (cisty C)

using ithaca::ErrorCode;

// Cisla AP_* jsou ithaca::ErrorCode; nova hodnota ErrorCode musi dostat i AP_*.
static_assert(AP_OK == static_cast<int>(ErrorCode::Ok));
static_assert(AP_INVALID_ARGUMENT == static_cast<int>(ErrorCode::InvalidArgument));
static_assert(AP_NOT_FOUND == static_cast<int>(ErrorCode::NotFound));
static_assert(AP_IO == static_cast<int>(ErrorCode::Io));
static_assert(AP_FORMAT == static_cast<int>(ErrorCode::Format));
static_assert(AP_UNSUPPORTED == static_cast<int>(ErrorCode::Unsupported));
static_assert(AP_BUSY == static_cast<int>(ErrorCode::Busy));
static_assert(AP_CANCELLED == static_cast<int>(ErrorCode::Cancelled));
static_assert(AP_TIMEOUT == static_cast<int>(ErrorCode::Timeout));
static_assert(AP_DEVICE == static_cast<int>(ErrorCode::Device));
static_assert(AP_INTERNAL == static_cast<int>(ErrorCode::Internal));
static_assert(AP_VERIFICATION_FAILED == static_cast<int>(ErrorCode::VerificationFailed));

TEST_CASE("c_buffer: hlavicka se preklada cistym C a cisla sedi") {
    CHECK(ithaca_c_buffer_check() == 1);
}

TEST_CASE("c_buffer: cResultCode") {
    CHECK(ithaca::cResultCode(ErrorCode::Ok) == AP_OK);
    CHECK(ithaca::cResultCode(ErrorCode::Timeout) == AP_TIMEOUT);
    CHECK(ithaca::cResultCode(ErrorCode::VerificationFailed) == AP_VERIFICATION_FAILED);
    CHECK(ithaca::cResultCode(static_cast<ErrorCode>(200)) == AP_INTERNAL);
}

TEST_CASE("c_buffer: fillCBuffer a releaseCBuffer") {
    ap_buffer buffer{reinterpret_cast<uint8_t*>(0x1), 5};
    ithaca::resetCBuffer(&buffer);
    CHECK(buffer.data == nullptr);
    CHECK(buffer.size == 0);
    ithaca::resetCBuffer(nullptr);   // NULL je dovoleny

    const uint8_t bytes[] = {1, 2, 3};
    REQUIRE(ithaca::fillCBuffer(&buffer, bytes, sizeof(bytes)).ok());
    REQUIRE(buffer.data != nullptr);
    CHECK(buffer.size == 3);
    CHECK(std::memcmp(buffer.data, bytes, 3) == 0);
    ithaca::releaseCBuffer(&buffer);
    CHECK(buffer.data == nullptr);
    CHECK(buffer.size == 0);

    // Prazdna data: platny ukazatel, delka 0.
    REQUIRE(ithaca::fillCBuffer(&buffer, nullptr, 0).ok());
    CHECK(buffer.data != nullptr);
    CHECK(buffer.size == 0);
    ithaca::releaseCBuffer(&buffer);

    REQUIRE(ithaca::fillCBuffer(&buffer, std::string("text")).ok());
    CHECK(std::string(reinterpret_cast<const char*>(buffer.data), buffer.size) == "text");
    ithaca::releaseCBuffer(&buffer);

    // Chyby: buffer zustane {NULL, 0}.
    CHECK(ithaca::fillCBuffer(nullptr, bytes, 3).code == ErrorCode::InvalidArgument);
    const ithaca::Status bad = ithaca::fillCBuffer(&buffer, nullptr, 4);
    CHECK(bad.code == ErrorCode::InvalidArgument);
    CHECK(buffer.data == nullptr);
    CHECK(buffer.size == 0);

    ithaca::releaseCBuffer(nullptr);   // NULL i prazdny buffer jsou dovolene
    ithaca::releaseCBuffer(&buffer);
}
