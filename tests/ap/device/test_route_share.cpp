// @component ap_device-tests
// @purpose   Zprava `route`: kodovani tam a zpet a prisne odmitnuti vseho mimo jeji tvar; odklad vymeny po nezdaru.
// @depends   ap_device, ap_codec
// @thread    test
#include <ithaca/ap/codec/cbor.h>
#include <ithaca/ap/device/route_share.h>

#include "../../../src/ap/device/route_retry.h"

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
