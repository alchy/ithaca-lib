// @component apssh_secure-tests
// @purpose   Prekladany priklad ze stranky docs/api/apssh_secure.md: obal relay v pameti - handshake, overeni zarizeni a ridici zprava.
// @depends   apssh_secure, crypto
#include <doctest.h>

#include <ithaca/apssh/secure/fingerprint.h>
#include <ithaca/apssh/secure/relay_channel.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/crypto/x25519.h>

#include <memory>
#include <vector>

using namespace ithaca;
using namespace ithaca::apssh::secure;

TEST_CASE("priklad: obal relay mezi zarizenim a relay bez site") {
    // Identita zarizeni (v provozu cip; v testu softwarove klice) a staticky klic sluzby.
    auto device_keys = crypto::SoftwareDeviceKeys::generate().take();
    const crypto::X25519KeyPair service = crypto::x25519GenerateKeyPair().take();

    RelayChannelClient::Config client_config;
    client_config.service_key = service.public_key;   // zarizeni ho zna z odpovedi `compat`
    client_config.device_keys = device_keys.get();
    auto client = RelayChannelClient::create(client_config, /*now_ms=*/0).take();

    RelayChannelServer::Config server_config;
    server_config.service_private_key = service.private_key.view();
    auto server = RelayChannelServer::create(server_config, 0).take();

    // Automaty jsou bez I/O: bajty mezi nimi prenasi volajici (tady primo, v provozu sit).
    REQUIRE(server->receive(client->takeOutput(), 10).ok());   // zprava 1
    REQUIRE(client->receive(server->takeOutput(), 20).ok());   // zprava 2 -> zarizeni podepise handshake
    REQUIRE(server->receive(client->takeOutput(), 30).ok());   // overovaci ramec
    REQUIRE(client->state() == ChannelState::Open);
    REQUIRE(server->state() == ChannelState::Open);
    CHECK(server->deviceId() == deviceIdOf(device_keys->signingPublicKey()).value());

    // Kazdy ramec = jedna ridici zprava.
    const std::vector<uint8_t> message = {0xA0};
    REQUIRE(client->sendMessage(message).ok());
    REQUIRE(server->receive(client->takeOutput(), 40).ok());
    const std::vector<std::vector<uint8_t>> received = server->takeMessages();
    REQUIRE(received.size() == 1);
    CHECK(received[0] == message);
}
