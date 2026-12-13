// @component core-tests
// @purpose   Test Result<T>, Status a pomocnych funkci pro chyby.
// @depends   core
#include <doctest.h>

#include <ithaca/core/result.h>

#include <memory>
#include <string>
#include <vector>

using ithaca::Error;
using ithaca::ErrorCode;
using ithaca::Result;
using ithaca::Status;

namespace {

// Ukazkova funkce: deli, nulou delit neumi.
Result<int> divide(int a, int b) {
    if (b == 0) return ithaca::makeError(ErrorCode::InvalidArgument, "division by zero");
    return a / b;
}

Status checkPositive(int value) {
    if (value <= 0) return ithaca::makeError(ErrorCode::InvalidArgument, "value must be positive");
    return ithaca::okStatus();
}

}  // namespace

TEST_CASE("Result s hodnotou: ok, value, valueOr") {
    const Result<int> r = divide(10, 2);
    CHECK(r.ok());
    CHECK(static_cast<bool>(r));
    CHECK(r.value() == 5);
    CHECK(r.valueOr(-1) == 5);
    CHECK(r.error().ok());
    CHECK(r.error().code == ErrorCode::Ok);
}

TEST_CASE("Result s chybou: ok je false, chyba nese kod i text") {
    const Result<int> r = divide(1, 0);
    CHECK_FALSE(r.ok());
    CHECK_FALSE(static_cast<bool>(r));
    CHECK(r.error().code == ErrorCode::InvalidArgument);
    CHECK(r.error().message == "division by zero");
    CHECK(r.valueOr(-1) == -1);
}

TEST_CASE("Result: take presune hodnotu ven (i typ, ktery nejde kopirovat)") {
    Result<std::unique_ptr<std::string>> r(std::make_unique<std::string>("ahoj"));
    REQUIRE(r.ok());
    std::unique_ptr<std::string> taken = r.take();
    REQUIRE(taken != nullptr);
    CHECK(*taken == "ahoj");
}

TEST_CASE("Result: hodnotu lze upravit pres nekonstantni value()") {
    Result<std::vector<int>> r(std::vector<int>{1, 2});
    r.value().push_back(3);
    CHECK(r.value().size() == 3u);
}

TEST_CASE("Result vytvoreny z chyby s kodem Ok nelze - prevede se na Internal") {
    const Result<int> r{Error{}};
    CHECK_FALSE(r.ok());
    CHECK(r.error().code == ErrorCode::Internal);
    CHECK_FALSE(r.error().message.empty());
}

TEST_CASE("Status: okStatus je ok, makeError neni") {
    CHECK(checkPositive(3).ok());
    const Status bad = checkPositive(0);
    CHECK_FALSE(bad.ok());
    CHECK(bad.code == ErrorCode::InvalidArgument);
    CHECK(Status{}.ok());
}

TEST_CASE("errorCodeName a errorText") {
    CHECK(std::string(ithaca::errorCodeName(ErrorCode::Ok)) == "Ok");
    CHECK(std::string(ithaca::errorCodeName(ErrorCode::Io)) == "Io");
    CHECK(std::string(ithaca::errorCodeName(ErrorCode::Internal)) == "Internal");
    CHECK(std::string(ithaca::errorCodeName(ErrorCode::VerificationFailed)) == "VerificationFailed");
    CHECK(std::string(ithaca::errorCodeName(static_cast<ErrorCode>(999))) == "Unknown");
    CHECK(ithaca::errorText(ithaca::makeError(ErrorCode::Io, "cannot open file")) == "Io: cannot open file");
    CHECK(ithaca::errorText(ithaca::makeError(ErrorCode::Timeout, "")) == "Timeout");
}
