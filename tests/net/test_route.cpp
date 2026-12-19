// @component net-tests
// @purpose   Mereni cesty: meze voleb, neprelozitelne jmeno, zpetna smycka (IPv4 i IPv6), zruseni a text adresy.
// @depends   net, core
// @thread    test
#include <ithaca/core/result.h>
#include <ithaca/net/route.h>

#include <doctest.h>

using ithaca::ErrorCode;
namespace net = ithaca::net;

TEST_CASE("route options out of range are refused") {
    for (const int hops : {0, 65}) {
        net::RouteOptions options;
        options.max_hops = hops;
        const auto route = net::traceRoute("127.0.0.1", options);
        REQUIRE_FALSE(route.ok());
        CHECK(route.error().code == ErrorCode::InvalidArgument);
    }
    net::RouteOptions options;
    options.probes = 0;
    CHECK_FALSE(net::traceRoute("127.0.0.1", options).ok());
}

TEST_CASE("an unknown host name is reported as not found") {
    const auto route = net::traceRoute("no-such-host.invalid.", {});   // tecka: bez vyhledavacich domen systemu
    REQUIRE_FALSE(route.ok());
    CHECK((route.error().code == ErrorCode::NotFound || route.error().code == ErrorCode::Unsupported));
}

#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
TEST_CASE("the route to the loopback address is one hop") {
    const auto route = net::traceRoute("127.0.0.1", {});
    REQUIRE(route.ok());
    CHECK(route.value().reached);
    REQUIRE(route.value().hops.size() == 1);
    CHECK(route.value().hops[0].ttl == 1);
    CHECK(net::addressText(route.value().hops[0].address) == "127.0.0.1");
    CHECK(net::addressText(route.value().destination) == "127.0.0.1");
}

TEST_CASE("short timeout loopback measurement succeeds") {
    net::RouteOptions options;
    options.max_hops = 2;
    options.probes = 1;
    options.probe_timeout_ms = 200;
    options.total_timeout_ms = 1000;
    const auto route = net::traceRoute("127.0.0.1", options);
    REQUIRE(route.ok());
    CHECK(route.value().reached);
    REQUIRE(route.value().hops.size() == 1);
}

TEST_CASE("the route to the IPv6 loopback address is one hop") {
    net::RouteOptions options;
    options.max_hops = 2;
    options.probes = 1;
    options.probe_timeout_ms = 200;
    options.total_timeout_ms = 1000;
    const auto route = net::traceRoute("::1", options);
    REQUIRE(route.ok());
    CHECK(route.value().reached);
    REQUIRE(route.value().hops.size() == 1);
    CHECK(net::addressText(route.value().hops[0].address) == "::1");
    CHECK(net::addressText(route.value().destination) == "::1");
}

TEST_CASE("a cancelled measurement ends at once") {
    net::RouteOptions options;
    options.cancelled = [] { return true; };
    const auto route = net::traceRoute("127.0.0.1", options);
    REQUIRE_FALSE(route.ok());
    CHECK(route.error().code == ErrorCode::Cancelled);
}
#endif

TEST_CASE("address text for both address families") {
    const std::vector<uint8_t> four = {192, 0, 2, 1};
    const std::vector<uint8_t> six = {0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
    CHECK(net::addressText(four) == "192.0.2.1");
    CHECK(net::addressText(six) == "2001:db8::1");
    CHECK(net::addressText(std::vector<uint8_t>{1, 2, 3}).empty());
    CHECK(net::reverseName(std::vector<uint8_t>{1}).empty());
}
