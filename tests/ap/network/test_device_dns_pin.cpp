// @component ap_device-tests
// @purpose   Sitove testy Device::Options::verify_dns_pin (S19 bod 20, audit H-01) proti testovacimu serveru: pin z DNS TXT, pin_source, primary_pin_mismatch a zadne TOFU pri chybejicim zaznamu.
// @depends   ap_device, ap_connection-tests
//
// DNS se nevola: Device dostane podvrzeny DnsPinResolver. Relay je testovaci server na 127.0.0.1.
#include <doctest.h>

#include "../support/ap_test_util.h"
#include "../../io/io_test_dir.h"
#include "network_test_util.h"

#include <ithaca/ap/device/device.h>

#include <atomic>
#include <memory>
#include <string>
#include <utility>

using namespace network_test;
using ap_test::hexArray;

namespace {

struct FakeDns {
    connection::DnsPinStatus status = connection::DnsPinStatus::NotFound;
    crypto::X25519PublicKey  key{};
    bool                     dnssec = false;
    std::atomic<int>         calls{0};
    std::string              last_host;

    connection::DnsPinResolver resolver() {
        return [this](std::string_view host) {
            ++calls;
            last_host = std::string(host);
            connection::DnsPinLookup out;
            out.status = status;
            out.fqdn = "_ap." + std::string(host);
            out.source = "fake";
            out.detail = "fake resolver";
            out.dnssec_authenticated = dnssec;
            if (status == connection::DnsPinStatus::Found) out.service_key = key;
            return out;
        };
    }
};

crypto::X25519PublicKey worldServiceKey() {
    const io::Json fixture = ap_test::loadFixture("control-flows.json");
    return hexArray<32>(fixture.at("world").at("service_key"));
}

std::unique_ptr<device::Device> openDevice(const test_support::TempDir& dir, FakeDns& dns, bool verify = true) {
    device::Device::Options opts;
    opts.directory = dir.str();
    opts.transport = testOptions();
    opts.verify_dns_pin = verify;
    opts.dns_pin_resolver = dns.resolver();
    auto opened = device::Device::open(std::move(opts));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<device::Device> dev = opened.take();
    REQUIRE(dev->setSetting("relay", server().display()).ok());
    return dev;
}

}  // namespace

TEST_CASE("device dns pin: zaznam s jinym klicem -> VerificationFailed, primary_pin_mismatch, nic nepripnuto (H-01)") {
    test_support::TempDir dir("ap-device-dns-mismatch");
    FakeDns               dns;
    dns.status = connection::DnsPinStatus::Found;
    dns.key = worldServiceKey();
    dns.key[0] ^= 0xFF;
    auto dev = openDevice(dir, dns);

    CHECK(dev->connect().code == ErrorCode::VerificationFailed);
    CHECK(dns.calls == 1);
    CHECK(dns.last_host == "127.0.0.1");
    const device::DeviceStatus status = dev->status();
    CHECK_FALSE(status.service_pin.has_value());
    CHECK(status.primary_pin_mismatch);
    CHECK(status.gateway_state == device::GatewayState::PinMismatchMitm);
    CHECK(status.pin_source == "dns_txt");
    REQUIRE(status.dns_pin_status.has_value());
    CHECK(*status.dns_pin_status == connection::DnsPinStatus::Found);
}

TEST_CASE("device dns pin: spravny zaznam pripne klic; dalsi connect bez zaznamu pouzije ulozeny pin") {
    test_support::TempDir dir("ap-device-dns-found");
    FakeDns               dns;
    dns.status = connection::DnsPinStatus::Found;
    dns.key = worldServiceKey();
    dns.dnssec = true;
    auto dev = openDevice(dir, dns);

    const Status first = dev->connect();
    REQUIRE_MESSAGE(first.ok(), errorText(first));
    device::DeviceStatus status = dev->status();
    CHECK(status.pin_source == "dns_txt_dnssec");
    CHECK_FALSE(status.primary_pin_mismatch);
    REQUIRE(status.service_pin.has_value());
    CHECK(status.service_pin->service_key == dns.key);
    dev->disconnect();

    // Zaznam zmizel (nebo DoH nedostupne): plati pin z profilu, ne TOFU.
    for (const connection::DnsPinStatus missing :
         {connection::DnsPinStatus::NotFound, connection::DnsPinStatus::Unavailable, connection::DnsPinStatus::SkippedLocal}) {
        CAPTURE(connection::dnsPinStatusName(missing));
        dns.status = missing;
        const Status again = dev->connect();
        REQUIRE_MESSAGE(again.ok(), errorText(again));
        CHECK(dev->status().pin_source == "stored");
        dev->disconnect();
    }

    // Poruseny zaznam je fail-closed i s ulozenym pinem; pin v profilu zustava.
    dns.status = connection::DnsPinStatus::InvalidRecord;
    CHECK(dev->connect().code == ErrorCode::VerificationFailed);
    REQUIRE(dev->status().service_pin.has_value());
    CHECK(dev->status().service_pin->service_key == worldServiceKey());
}

TEST_CASE("device dns pin: bez zaznamu a bez ulozeneho pinu connect selze a nic nepripne (zadne TOFU)") {
    struct Case {
        connection::DnsPinStatus status;
        ErrorCode                code;
    };
    for (const Case c : {Case{connection::DnsPinStatus::NotFound, ErrorCode::NotFound},
                         Case{connection::DnsPinStatus::SkippedLocal, ErrorCode::NotFound},
                         Case{connection::DnsPinStatus::Unavailable, ErrorCode::Io},
                         Case{connection::DnsPinStatus::InvalidRecord, ErrorCode::VerificationFailed}}) {
        CAPTURE(connection::dnsPinStatusName(c.status));
        test_support::TempDir dir("ap-device-dns-missing");
        FakeDns               dns;
        dns.status = c.status;
        auto dev = openDevice(dir, dns);
        CHECK(dev->connect().code == c.code);
        CHECK_FALSE(dev->status().service_pin.has_value());
        CHECK_FALSE(dev->status().started);
        CHECK_FALSE(dev->status().primary_pin_mismatch);
    }
}

TEST_CASE("device dns pin: rucni pin ma prednost a bez verify_dns_pin se DNS nevola") {
    test_support::TempDir manual_dir("ap-device-dns-manual");
    FakeDns               dns;
    dns.status = connection::DnsPinStatus::InvalidRecord;
    auto manual = openDevice(manual_dir, dns);
    REQUIRE(manual->setPrimaryServiceKeyPin(worldServiceKey()).ok());
    const Status with_pin = manual->connect();
    REQUIRE_MESSAGE(with_pin.ok(), errorText(with_pin));
    CHECK(dns.calls == 0);
    CHECK(manual->status().pin_source == "manual");
    CHECK_FALSE(manual->status().dns_pin_status.has_value());
    manual->disconnect();

    test_support::TempDir off_dir("ap-device-dns-off");
    auto                  off = openDevice(off_dir, dns, false);
    const Status          tofu = off->connect();
    REQUIRE_MESSAGE(tofu.ok(), errorText(tofu));
    CHECK(dns.calls == 0);
    CHECK(off->status().pin_source == "tofu");
    off->disconnect();
    CHECK(off->status().pin_source == "tofu");   // zustava z posledniho connect()
}
