// @component ap_c-tests
// @purpose   JSON udalosti fasady v C API: device_add_started nese pairing_id (od 11100) a device_add_ended reason a pairing_id.
// @depends   ap_c
#include <doctest.h>

#include "../../../src/ap/c_api/device_handles.h"

using namespace ithaca::ap;

namespace {

control::Id16 sampleId() {
    control::Id16 id{};
    for (size_t index = 0; index < id.size(); ++index) id[index] = static_cast<uint8_t>(0xA0 + index);
    return id;
}

}  // namespace

TEST_CASE("ap_c event json: device_add_started nese expires_at a pairing_id (hex)") {
    const c_api::Json json = c_api::deviceEventJson(device::Event{device::DeviceAddStarted{1234, sampleId()}});
    CHECK(json.at("event") == "device_add_started");
    CHECK(json.at("expires_at") == 1234);
    CHECK(json.at("pairing_id") == "a0a1a2a3a4a5a6a7a8a9aaabacadaeaf");
}

TEST_CASE("ap_c event json: device_add_started pred prijetim relay ma pairing_id nuly") {
    const c_api::Json json = c_api::deviceEventJson(device::Event{device::DeviceAddStarted{}});
    CHECK(json.at("pairing_id") == "00000000000000000000000000000000");
}

TEST_CASE("ap_c event json: device_add_ended nese detail (od 11200)") {
    const c_api::Json failed = c_api::deviceEventJson(device::Event{device::DeviceAddEnded{"discarded", sampleId(), "account_invalid"}});
    CHECK(failed.at("detail") == "account_invalid");
    const c_api::Json plain = c_api::deviceEventJson(device::Event{device::DeviceAddEnded{"rejected", sampleId(), ""}});
    CHECK(plain.at("detail") == "");
}

TEST_CASE("ap_c event json: device_add_ended nese reason a pairing_id") {
    const c_api::Json json = c_api::deviceEventJson(device::Event{device::DeviceAddEnded{"commitment_lost", sampleId(), ""}});
    CHECK(json.at("event") == "device_add_ended");
    CHECK(json.at("reason") == "commitment_lost");
    CHECK(json.at("pairing_id") == "a0a1a2a3a4a5a6a7a8a9aaabacadaeaf");
}

TEST_CASE("ap_c event json: pairing_signature_invalid nese pairing_id (od 11300)") {
    const c_api::Json json = c_api::deviceEventJson(device::Event{device::PairingSignatureInvalid{sampleId()}});
    CHECK(json.at("event") == "pairing_signature_invalid");
    CHECK(json.at("pairing_id") == "a0a1a2a3a4a5a6a7a8a9aaabacadaeaf");
}
