// @component ap_device-tests
// @purpose   Zprava `route`: kodovani tam a zpet a prisne odmitnuti vseho mimo jeji tvar; odklad vymeny po nezdaru a cekani na probihajici pokus o spojeni.
// @depends   ap_device, ap_codec
// @thread    test
#include <ithaca/ap/codec/cbor.h>
#include <ithaca/ap/device/route_share.h>

#include "../../../src/ap/device/connect_retry.h"

#include <chrono>
#include <thread>
#include <vector>

#include <doctest.h>

namespace device = ithaca::ap::device;
namespace codec = ithaca::ap::codec;
using ithaca::net::RouteHop;

namespace {
device::RouteReport sample() {
    device::RouteReport report;
    report.measured_at = 1700000000;
    report.reached = true;
    report.hops = {RouteHop{1, {192, 0, 2, 1}, 3}, RouteHop{2, {}, 0}, RouteHop{5, std::vector<uint8_t>(16, 1), 60000}};
    return report;
}
}  // namespace

TEST_CASE("a route message survives encoding") {
    const auto decoded = device::decodeRouteReport(device::encodeRouteReport(sample()));
    REQUIRE(decoded.ok());
    CHECK(decoded.value().measured_at == 1700000000);
    CHECK(decoded.value().reached);
    REQUIRE(decoded.value().hops.size() == 3);
    CHECK(decoded.value().hops[0].address == std::vector<uint8_t>{192, 0, 2, 1});
    CHECK(decoded.value().hops[1].address.empty());
    CHECK(decoded.value().hops[2].ttl == 5);
    CHECK(decoded.value().hops[2].rtt_ms == 60000);
}

TEST_CASE("anything outside the shape is refused") {
    auto report = sample();
    report.hops[1].ttl = 1;   // neroste
    CHECK_FALSE(device::decodeRouteReport(device::encodeRouteReport(report)).ok());
    report = sample();
    report.hops[0].address = {1, 2, 3};
    CHECK_FALSE(device::decodeRouteReport(device::encodeRouteReport(report)).ok());
    report = sample();
    report.hops[0].rtt_ms = 60001;
    CHECK_FALSE(device::decodeRouteReport(device::encodeRouteReport(report)).ok());
    report = sample();
    report.hops.assign(65, RouteHop{});
    CHECK_FALSE(device::decodeRouteReport(device::encodeRouteReport(report)).ok());

    auto extra = codec::decodeCbor(device::encodeRouteReport(sample())).value();
    extra.set("command", codec::CborValue::text("dir"));
    CHECK_FALSE(device::decodeRouteReport(codec::encodeCbor(extra)).ok());
    CHECK_FALSE(device::decodeRouteReport(std::vector<uint8_t>{0xff, 0x00}).ok());
    CHECK_FALSE(device::decodeRouteReport(std::vector<uint8_t>(device::kRouteMessageMax + 1, 0)).ok());
}

TEST_CASE("direct route defaults to none and attaches to Known") {
    device::RouteShare::Known known;
    CHECK(known.direct.path == "none");
    CHECK(known.direct.endpoint.empty());
    CHECK(known.direct.reason.empty());
    CHECK_FALSE(known.direct.active);
    CHECK(known.direct.measured_at == 0);
    CHECK_FALSE(known.direct.reached);
    CHECK(known.direct.hops.empty());
}

TEST_CASE("route exchange retry after a failure starts at 1 s and doubles up to the exchange interval") {
    CHECK(device::exchangeRetryDelayMs(9, 300000) == 256000);
    CHECK(device::exchangeRetryDelayMs(10, 300000) == 300000);
    CHECK(device::exchangeRetryDelayMs(1, 60000) == 1000);
    CHECK(device::exchangeRetryDelayMs(2, 60000) == 2000);
    CHECK(device::exchangeRetryDelayMs(3, 60000) == 4000);
    CHECK(device::exchangeRetryDelayMs(6, 60000) == 32000);
    CHECK(device::exchangeRetryDelayMs(7, 60000) == 60000);
    CHECK(device::exchangeRetryDelayMs(1000, 60000) == 60000);
    CHECK(device::exchangeRetryDelayMs(1, 0) == 1000);   // nikdy pod 1 s
    CHECK(device::exchangeRetryDelayMs(5, 3000) == 3000);
}

TEST_CASE("connect waits while another attempt to the same peer is in progress, then returns the real result") {
    // Regrese: zkouska punch pri bezici vymene route skoncila hned chybou Busy (in_progress).
    int              calls = 0;
    std::vector<int> pauses;
    std::vector<int> limits;
    const auto attempt = [&](int timeout_ms, device::ConnectFailure& failure) -> ithaca::Result<std::unique_ptr<device::Session>> {
        ++calls;
        limits.push_back(timeout_ms);
        if (calls <= 3) {
            failure = device::ConnectFailure::InProgress;
            return ithaca::makeError(ithaca::ErrorCode::Busy, "another connection attempt to this device is in progress");
        }
        failure = device::ConnectFailure::PeerOffline;
        return ithaca::makeError(ithaca::ErrorCode::NotFound, "peer offline");
    };
    device::ConnectFailure failure = device::ConnectFailure::None;
    // Pauza opravdu chvili spi: dalsi pokusy musi dostat jen zbytek meze, ne znovu celych 20 s.
    const auto opened = device::connectWaitingInProgress(20000, failure, attempt, [&](int ms) {
        pauses.push_back(ms);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    });
    CHECK_FALSE(opened.ok());
    CHECK(failure == device::ConnectFailure::PeerOffline);
    CHECK(calls == 4);
    CHECK(pauses == std::vector<int>{25, 50, 100});
    REQUIRE(limits.size() == 4);
    CHECK(limits[0] == 20000);
    for (size_t index = 1; index < limits.size(); ++index) CHECK(limits[index] < limits[index - 1]);   // jen zbytek meze
}

TEST_CASE("connect stops waiting for a busy peer when the time limit is spent") {
    int        calls = 0;
    const auto attempt = [&](int, device::ConnectFailure& failure) -> ithaca::Result<std::unique_ptr<device::Session>> {
        ++calls;
        failure = device::ConnectFailure::InProgress;
        return ithaca::makeError(ithaca::ErrorCode::Busy, "busy");
    };
    device::ConnectFailure failure = device::ConnectFailure::None;
    // Mez 20 ms: prvni prodleva 25 ms se uz nevejde - jediny pokus, vysledek Busy beze zmeny.
    const auto opened = device::connectWaitingInProgress(20, failure, attempt, [](int) {});
    CHECK_FALSE(opened.ok());
    CHECK(opened.error().code == ithaca::ErrorCode::Busy);
    CHECK(failure == device::ConnectFailure::InProgress);
    CHECK(calls == 1);
}

TEST_CASE("next route exchange: short backoff after an ordinary failure, full interval after a relay refusal") {
    using F = device::ConnectFailure;
    CHECK(device::nextExchangeDelayMs(true, F::None, 0, 300000) == 300000);
    CHECK(device::nextExchangeDelayMs(false, F::PeerOffline, 1, 300000) == 1000);
    CHECK(device::nextExchangeDelayMs(false, F::Timeout, 2, 300000) == 2000);
    CHECK(device::nextExchangeDelayMs(false, F::InProgress, 3, 300000) == 4000);
    CHECK(device::nextExchangeDelayMs(false, F::None, 1, 300000) == 1000);   // selhalo az po otevreni
    for (const F refusal : {F::NotAllowed, F::Invalid, F::Throttled, F::Unavailable}) {
        CHECK(device::isRelayRefusal(refusal));
        CHECK(device::nextExchangeDelayMs(false, refusal, 0, 300000) == 300000);
    }
    CHECK_FALSE(device::isRelayRefusal(F::PeerOffline));
}
