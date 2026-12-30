// @component ap_connection-tests
// @purpose   Sitovy test dotazu DoH na pin DNS TXT proti testovacimu serveru: posila se Accept application/dns-json (Cloudflare jiny odmita), duvod selhani prvniho resolveru zustane v detailu.
// @depends   ap_connection
#include <doctest.h>

#include "network_test_util.h"

#include "dns_pin_internal.h"

#include <ithaca/ap/connection/dns_pin.h>

#include <string>
#include <vector>

using namespace network_test;
using namespace ithaca::ap::connection;

namespace {

detail::DohEndpoint endpoint(const std::string& path_before_name) { return {server(), path_before_name}; }

}  // namespace

TEST_CASE("dns_pin DoH: Accept application/dns-json projde serverem, ktery jinou hodnotu odmita jako Cloudflare") {
    const std::vector<detail::DohEndpoint> endpoints = {endpoint("/doh-cf/dns-query?name=")};
    const DnsPinLookup result = detail::lookupDnsPinVia("_ap.relay.example.org", testOptions(), endpoints);
    INFO(result.detail);
    // S Accept application/json by server vratil 400 a vysledek by byl Unavailable.
    CHECK(result.status == DnsPinStatus::NotFound);
    CHECK(result.source == "127.0.0.1");
    CHECK(std::string(detail::kDohAccept) == "application/dns-json");
}

TEST_CASE("dns_pin DoH: prvni resolver Unavailable, zalozni NotFound -> duvod prvniho zustane v detailu") {
    const std::vector<detail::DohEndpoint> endpoints = {endpoint("/doh-broken/dns-query?name="), endpoint("/doh-cf/dns-query?name=")};
    const DnsPinLookup result = detail::lookupDnsPinVia("_ap.relay.example.org", testOptions(), endpoints);
    INFO(result.detail);
    CHECK(result.status == DnsPinStatus::NotFound);
    CHECK(result.detail.find("no v=ap1 TXT record") != std::string::npos);
    CHECK(result.detail.find("earlier: 127.0.0.1: DoH response is not a JSON object") != std::string::npos);
}

TEST_CASE("dns_pin DoH: oba resolvery nedostupne -> Unavailable s obema duvody") {
    const std::vector<detail::DohEndpoint> endpoints = {endpoint("/doh-broken/dns-query?name="), endpoint("/http/503?name=")};
    const DnsPinLookup result = detail::lookupDnsPinVia("_ap.relay.example.org", testOptions(), endpoints);
    INFO(result.detail);
    CHECK(result.status == DnsPinStatus::Unavailable);
    CHECK(result.detail.find("not a JSON object") != std::string::npos);
    CHECK(result.detail.find("HTTP status 503") != std::string::npos);
}

TEST_CASE("dns_pin DoH: spojeni selze -> detail nese druh selhani v hranatych zavorkach") {
    // Port 1 na 127.0.0.1 nikdo neposloucha: TCP selze hned.
    const std::vector<detail::DohEndpoint> endpoints = {{ithaca::ap::transport::RelayAddress{"127.0.0.1", 1}, "/doh-cf/dns-query?name="}};
    const DnsPinLookup result = detail::lookupDnsPinVia("_ap.relay.example.org", testOptions(), endpoints);
    INFO(result.detail);
    CHECK(result.status == DnsPinStatus::Unavailable);
    CHECK(result.detail.find("127.0.0.1 [tcp]") != std::string::npos);
}

TEST_CASE("dns_pin DoH: connect_host spoji TCP na IP bez DNS, ale zachova source i overeni TLS podle address.host") {
    // 1. connect_host = "127.0.0.1", address.host = "localhost" -> projde a source zustane "localhost".
    {
        const std::vector<detail::DohEndpoint> endpoints = {
            {server("good", "localhost"), "/doh-cf/dns-query?name=", "127.0.0.1"},
        };
        const DnsPinLookup result = detail::lookupDnsPinVia("_ap.relay.example.org", testOptions(), endpoints);
        INFO(result.detail);
        CHECK(result.status == DnsPinStatus::NotFound);
        CHECK(result.source == "localhost");
    }

    // 2. connect_host = "127.0.0.1", address.host = "not-in-cert.example.test" -> TCP projde na 127.0.0.1 bez DNS,
    //    ale TLS overuje address.host a selze chybou [certificate].
    {
        const std::vector<detail::DohEndpoint> endpoints = {
            {server("good", "not-in-cert.example.test"), "/doh-cf/dns-query?name=", "127.0.0.1"},
        };
        const DnsPinLookup result = detail::lookupDnsPinVia("_ap.relay.example.org", testOptions(), endpoints);
        INFO(result.detail);
        CHECK(result.status == DnsPinStatus::Unavailable);
        CHECK(result.source == "not-in-cert.example.test");
        CHECK(result.detail.find("not-in-cert.example.test [certificate]") != std::string::npos);
    }

    // 3. Prvni endpoint s connect_host odmitne TCP -> zaloha na druhy endpoint uspeje a detail nese oba.
    {
        const std::vector<detail::DohEndpoint> endpoints = {
            {server("refused", "localhost"), "/doh-cf/dns-query?name=", "127.0.0.1"},
            {server("good", "localhost"), "/doh-cf/dns-query?name=", ""},
        };
        const DnsPinLookup result = detail::lookupDnsPinVia("_ap.relay.example.org", testOptions(), endpoints);
        INFO(result.detail);
        CHECK(result.status == DnsPinStatus::NotFound);
        CHECK(result.source == "localhost");
        CHECK(result.detail.find("earlier: localhost [tcp]") != std::string::npos);
    }
}
