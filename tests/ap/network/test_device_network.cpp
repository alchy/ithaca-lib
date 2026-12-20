// @component ap_device-tests
// @purpose   Sitove testy fasady Device proti testovacimu serveru TLS + WebSocket: Zero-TOFU pripnuti klice sluzby, GatewayState PinMismatchMitm a cold-start failover na sekundarni relay.
// @depends   ap_device, ap_connection-tests
#include <doctest.h>

#include "../support/ap_test_util.h"
#include "../../io/io_test_dir.h"
#include "network_test_util.h"

#include <ithaca/ap/device/device.h>

#include <memory>
#include <utility>

using namespace network_test;
using ap_test::hexArray;

TEST_CASE("device: Zero-TOFU primary_service_key_pin mismatch fails with VerificationFailed without TOFU") {
    test_support::TempDir dir("ap-device-zero-tofu");
    const io::Json        fixture = ap_test::loadFixture("control-flows.json");
    crypto::X25519PublicKey real_key = hexArray<32>(fixture.at("world").at("service_key"));
    crypto::X25519PublicKey wrong_key = real_key;
    wrong_key[0] ^= 0xFF;

    device::Device::Options opts;
    opts.directory = dir.str();
    opts.transport = testOptions();
    opts.primary_service_key_pin = wrong_key;
    auto opened = device::Device::open(std::move(opts));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<device::Device> dev = opened.take();

    REQUIRE(dev->setSetting("relay", server().display()).ok());
    // Nesoulad pripnuteho klice primarniho relay musi selhat s VerificationFailed, nastavit sticky PinMismatchMitm a nic na disk nepripnout.
    const Status mismatch = dev->connect();
    CHECK(mismatch.code == ErrorCode::VerificationFailed);
    CHECK_FALSE(dev->status().service_pin.has_value());
    CHECK(dev->status().gateway_state == device::GatewayState::PinMismatchMitm);

    // Explicitni oprava pinu zrusi PinMismatchMitm a dovoli connect() uspet.
    REQUIRE(dev->setPrimaryServiceKeyPin(real_key).ok());
    CHECK(dev->status().gateway_state != device::GatewayState::PinMismatchMitm);
    const Status matched = dev->connect();
    REQUIRE_MESSAGE(matched.ok(), errorText(matched));
    CHECK(dev->status().service_pin.has_value());
    CHECK(dev->status().service_pin->service_key == real_key);
    dev->disconnect();
}

TEST_CASE("device: Cold-start failover to secondary relay and sticky PinMismatchMitm on secondary mismatch") {
    const io::Json          fixture = ap_test::loadFixture("control-flows.json");
    crypto::X25519PublicKey real_key = hexArray<32>(fixture.at("world").at("service_key"));
    crypto::X25519PublicKey wrong_sec_key = real_key;
    wrong_sec_key[0] ^= 0xAA;
    crypto::X25519PublicKey prim_pin = real_key;
    prim_pin[1] ^= 0x55;

    test_support::TempDir dir("ap-device-cold-start-failover");
    device::Device::Options opts;
    opts.directory = dir.str();
    opts.transport = testOptions();
    opts.require_service_key_pin = true;
    opts.primary_service_key_pin = prim_pin;
    opts.secondary_relay = transport::RelayEndpoint{server("good").display(), wrong_sec_key};
    auto opened = device::Device::open(std::move(opts));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<device::Device> dev = opened.take();

    // Primarni relay lezi na portu "refused" (sitova chyba Io pri compat), takze connect() zkusi cold-start failover na secondary.
    REQUIRE(dev->setSetting("relay", server("refused").display()).ok());

    // 1. Neshoda klice na secondary_relay -> VerificationFailed + sticky PinMismatchMitm!
    CHECK(dev->connect().code == ErrorCode::VerificationFailed);
    CHECK(dev->status().gateway_state == device::GatewayState::PinMismatchMitm);

    // 2. Po oprave secondary_relay na spravny klic projde cold-start failover, ulozi prim_pin a nastartuje spojeni na secondary!
    REQUIRE(dev->setSecondaryRelay(transport::RelayEndpoint{server("good").display(), real_key}).ok());
    CHECK(dev->status().gateway_state != device::GatewayState::PinMismatchMitm);
    const Status ok = dev->connect();
    REQUIRE_MESSAGE(ok.ok(), errorText(ok));
    REQUIRE(dev->status().service_pin.has_value());
    CHECK(dev->status().service_pin->relay == server("refused").display());
    CHECK(dev->status().service_pin->service_key == prim_pin);
    CHECK(dev->status().active_relay == transport::RelayRole::Secondary);
    dev->disconnect();
}
