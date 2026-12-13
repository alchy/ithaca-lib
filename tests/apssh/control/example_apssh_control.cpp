// @component apssh_control-tests
// @purpose   Prekladany priklad ze stranky docs/api/apssh_control.md: hello a zacatek registrace mezi ControlClient a ControlServer s relay, ktery odpovida na prikazy.
// @depends   apssh_control, crypto
#include <doctest.h>

#include <ithaca/apssh/control/control_client.h>
#include <ithaca/apssh/control/control_server.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/crypto/x25519.h>

#include <string>
#include <variant>
#include <vector>

using namespace ithaca;
using namespace ithaca::apssh;
using namespace ithaca::apssh::control;

namespace {

// Relay: jen stav sdileny mezi spojenimi. Tady jedina rozpracovana registrace.
struct TinyRelay {
    std::vector<std::string> seen;

    CommandResult answer(const CommandBody& command, uint64_t now_seconds) {
        seen.push_back(commandName(command));
        CommandResult result;                          // status Ok
        if (std::holds_alternative<StartRegistration>(command)) {
            result.id = Id16{0x11, 0x22};              // registration_id losuje relay
            result.registration_code = "7319";         // kod k porovnani se strankou z e-mailu
            result.expires_at = now_seconds + 1800;
        }
        return result;                                 // lookup_device: zarizeni nezname; session_ready: zapsano
    }
};

// Prenese bajty obema smery a necha relay odpovedet na prikazy, dokud se neco deje.
void pump(ControlClient& device, ControlServer& connection, TinyRelay& relay, uint64_t now_ms) {
    for (bool progress = true; progress;) {
        progress = false;
        if (const std::vector<uint8_t> bytes = device.takeOutput(); !bytes.empty()) {
            REQUIRE(connection.receive(bytes, now_ms).ok());
            progress = true;
        }
        for (const ServerCommand& command : connection.takeCommands()) {
            if (command.awaits_result) REQUIRE(connection.complete(command.id, relay.answer(command.body, now_ms / 1000), now_ms).ok());
            progress = true;
        }
        if (const std::vector<uint8_t> bytes = connection.takeOutput(); !bytes.empty()) {
            REQUIRE(device.receive(bytes, now_ms).ok());
            progress = true;
        }
    }
}

}  // namespace

TEST_CASE("priklad: hello a zacatek registrace pres ridici spojeni") {
    const uint64_t now_ms = 1797120000000;
    const crypto::X25519KeyPair service_key = crypto::x25519GenerateKeyPair().take();   // klic sluzby relay
    auto device_keys = crypto::SoftwareDeviceKeys::generate().take();

    ControlClient::Config device_config;
    device_config.service_key = service_key.public_key;       // zarizeni ho zna z `compat`
    device_config.device_keys = device_keys.get();
    device_config.realm = "apssh";
    device_config.device_info = {"PC-pracovna", DeviceClass::Computer, DeviceRole::Both, "tomas", "Windows 11", "1.0.0"};
    auto device = ControlClient::create(device_config, now_ms).take();

    ControlServer::Config connection_config;
    connection_config.service_private_key = service_key.private_key.view();
    connection_config.node = "1";
    connection_config.client_address = "198.51.100.24";
    auto connection = ControlServer::create(connection_config, now_ms).take();

    TinyRelay relay;
    pump(*device, *connection, relay, now_ms);                 // obal relay a `hello`
    CHECK(device->state() == ControlClient::State::Ready);
    CHECK(connection->deviceState() == DeviceState::Unregistered);

    REQUIRE(device->startRegistration("tomas@firma.cz", now_ms).ok());
    pump(*device, *connection, relay, now_ms);
    CHECK(relay.seen == std::vector<std::string>{"lookup_device", "session_ready", "start_registration"});

    bool created = false;
    for (const ClientEvent& event : device->takeEvents()) {
        if (const auto* registration = std::get_if<RegistrationCreated>(&event)) {
            created = true;
            CHECK(registration->registration_code == "7319");   // aplikace ho ukaze uzivateli
        }
    }
    CHECK(created);
}
