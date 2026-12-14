// @component net-tests
// @purpose   Volba proxy: nastaveni programu, seznamy ze systemu a PAC, vyjimky, promenne prostredi, smycka napremo.
// @depends   net, core
// @thread    test
#include <ithaca/core/result.h>
#include <ithaca/net/system_proxy.h>

#include <doctest.h>

#include <map>

namespace net = ithaca::net;

TEST_CASE("the proxy setting accepts an address and refuses a password") {
    const auto plain = net::parseProxySetting("proxy.example.org:3128");
    REQUIRE(plain.ok());
    CHECK(plain.value().text() == "proxy.example.org:3128");
    CHECK(plain.value().user.empty());
    const auto with_user = net::parseProxySetting("http://DOMAIN\\jan@10.0.0.5/");
    REQUIRE(with_user.ok());
    CHECK(with_user.value().user == "DOMAIN\\jan");
    CHECK(with_user.value().port == 8080);
    for (const char* bad : {"http://jan:secret@proxy:8080", "https://proxy:8080", "socks5://proxy:1080", "proxy:0", "proxy:70000",
                            "pro xy:80", "http://a\r\nX: y@proxy:80", ""})
        CHECK_FALSE(net::parseProxySetting(bad).ok());
}

TEST_CASE("lists from the system and from PAC keep what is supported") {
    bool unsupported = false;
    auto steps = net::parseProxyList("PROXY a.example:80; DIRECT", net::ProxySource::PacUrl, &unsupported);
    REQUIRE(steps.size() == 2);
    CHECK(steps[0].text() == "a.example:80");
    CHECK(steps[1].direct);
    CHECK_FALSE(unsupported);
    steps = net::parseProxyList("http=a:80;https=b:8080;ftp=c:21", net::ProxySource::SystemManual, &unsupported);
    REQUIRE(steps.size() == 1);
    CHECK(steps[0].text() == "b:8080");
    CHECK_FALSE(unsupported);
    steps = net::parseProxyList("http=a:80 https=b:8080", net::ProxySource::SystemManual, &unsupported);
    REQUIRE(steps.size() == 1);
    CHECK(steps[0].text() == "b:8080");
    CHECK(net::proxySteps("relay.example.org", 443, "None", 1000).value().front().direct);
    CHECK(net::proxySteps("relay.example.org", 443, "off", 1000).value().front().direct);
    steps = net::parseProxyList("a.example:80 b.example:81;DIRECT", net::ProxySource::PacUrl, &unsupported);
    REQUIRE(steps.size() == 3);
    CHECK(steps[1].text() == "b.example:81");
    // Proxy jen pro HTTP se spojeni netyka (pujde napremo), SOCKS ano.
    CHECK(net::parseProxyList("http=a:80", net::ProxySource::SystemManual, &unsupported).empty());
    CHECK_FALSE(unsupported);
    CHECK(net::parseProxyList("socks=s:1080", net::ProxySource::SystemManual, &unsupported).empty());
    CHECK(unsupported);
    unsupported = false;
    CHECK(net::parseProxyList("SOCKS s:1080; HTTPS t:443", net::ProxySource::PacUrl, &unsupported).empty());
    CHECK(unsupported);
    // Udaje v adrese z prostredi se nepouziji.
    steps = net::parseProxyList("http://jan:secret@proxy:3128", net::ProxySource::Environment);
    REQUIRE(steps.size() == 1);
    CHECK(steps[0].user.empty());
    CHECK(steps[0].text() == "proxy:3128");
}

TEST_CASE("bypass lists") {
    CHECK(net::proxyBypassed("relay.corp.example", 443, "*.corp.example"));
    CHECK(net::proxyBypassed("relay.corp.example", 443, ".corp.example"));
    CHECK(net::proxyBypassed("relay.corp.example", 443, "corp.example"));
    CHECK(net::proxyBypassed("intranet", 443, "<local>"));
    CHECK(net::proxyBypassed("10.1.2.3", 443, "10.*"));
    CHECK(net::proxyBypassed("a.example", 443, "a.example:443"));
    CHECK(net::proxyBypassed("anything", 1, "*"));
    CHECK(net::proxyBypassed("relay.corp.example", 443, "*.corp.*"));
    CHECK(net::proxyBypassed("relay.corp.example", 443, "https://relay.corp.example"));
    CHECK_FALSE(net::proxyBypassed("relay.other.example", 443, "*.corp.*"));
    CHECK_FALSE(net::proxyBypassed("a.example", 8443, "a.example:443"));
    CHECK_FALSE(net::proxyBypassed("relay.example.org", 443, "<local>;corp.example"));
    CHECK_FALSE(net::proxyBypassed("evilcorp.example", 443, "corp.example"));
}

TEST_CASE("environment variables") {
    std::map<std::string, std::string> variables = {{"HTTPS_PROXY", "http://proxy:3128"}, {"NO_PROXY", "internal.example"}};
    const net::EnvironmentLookup lookup = [&](const char* name) { return variables.count(name) ? variables[name] : std::string(); };
    std::vector<net::ProxyStep>  steps;
    REQUIRE(net::environmentProxy("relay.example.org", 443, lookup, steps));
    REQUIRE(steps.size() == 1);
    CHECK(steps[0].source == net::ProxySource::Environment);
    REQUIRE(net::environmentProxy("x.internal.example", 443, lookup, steps));
    REQUIRE(steps.size() == 1);
    CHECK(steps[0].direct);
    variables = {{"HTTPS_PROXY", "http://user:ab==;c@proxy:3128"}};
    REQUIRE(net::environmentProxy("relay.example.org", 443, lookup, steps));
    REQUIRE(steps.size() == 1);
    CHECK(steps[0].text() == "proxy:3128");
    CHECK(steps[0].user.empty());
    variables.clear();
    CHECK_FALSE(net::environmentProxy("relay.example.org", 443, lookup, steps));
}

TEST_CASE("loopback is direct with auto, an explicit proxy is used as given") {
    for (const char* host : {"127.0.0.1", "localhost", "::1"}) {
        const auto steps = net::proxySteps(host, 443, "auto", 1000);
        REQUIRE(steps.ok());
        CHECK(steps.value().front().direct);
        CHECK_FALSE(net::proxySteps(host, 443, "proxy.example.org:8080", 1000).value().front().direct);
    }
    CHECK(net::proxySteps("relay.example.org", 443, "none", 1000).value().front().direct);
    CHECK_FALSE(net::proxySteps("relay.example.org", 443, "http://a:b@c:1", 1000).ok());
}
