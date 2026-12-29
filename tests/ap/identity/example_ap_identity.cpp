// @component ap_identity-tests
// @purpose   Prekladany priklad ze stranky docs/api/ap_identity.md: prvni seznam, pridani zarizeni, prijeti a ap obal mezi dvema zarizenimi.
// @depends   ap_identity, ap_secure, crypto
#include <doctest.h>

#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/identity/device_list_keeper.h>
#include <ithaca/ap/secure/device_channel.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/software_device_keys.h>

#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap;

namespace {

// Nove zarizeni uctu: dohodovy klic podepsany pro ucet (ap-ka/2).
identity::NewDevice describe(crypto::DeviceKeys& keys, const std::string& name, const identity::Account& account) {
    identity::NewDevice device;
    device.name = name;
    device.signing_key = keys.signingPublicKey();
    device.key_agreement_key = keys.keyAgreementPublicKey();
    device.key_agreement_signature = secure::signKeyAgreementKeyForAccount(keys, account.realm, account.user_id).value();
    return device;
}

}  // namespace

TEST_CASE("priklad: seznam zarizeni a ap obal mezi dvema zarizenimi uctu") {
    auto computer_keys = crypto::SoftwareDeviceKeys::generate().take();
    auto laptop_keys = crypto::SoftwareDeviceKeys::generate().take();
    const crypto::P256KeyPair user_key = crypto::p256GenerateKeyPair().take();   // uzivatelsky klic drzi jen pocitac

    identity::Account account;
    account.user_public_key = user_key.public_key;
    account.user_id = "u_0123456789abcdef0123456789abcdef";
    account.realm = "ap";
    const uint64_t now_seconds = 1797120000;

    // Registrace: pocitac podepise prvni seznam; pridani: nova verze s notebookem.
    const identity::SignedListResult first =
        identity::createFirstDeviceList(account.user_id, account.realm, describe(*computer_keys, "Pocitac", account), now_seconds,
                                        user_key.private_key.view())
            .take();
    const identity::SignedListResult second =
        identity::addDeviceToList(first.list_bytes, describe(*laptop_keys, "Notebook", account), now_seconds + 600, user_key.private_key.view())
            .take();

    // Kazde zarizeni prijima seznamy jen pres pravidla prijeti.
    identity::DeviceListKeeper computer_list(account);
    identity::DeviceListKeeper laptop_list(account);
    REQUIRE(computer_list.accept(second.signed_device_list, identity::ListSource::Local).value() == identity::ListVerdict::Accepted);
    REQUIRE(laptop_list.accept(first.signed_device_list, identity::ListSource::Relay).value() == identity::ListVerdict::Accepted);

    // ap obal: notebook vola pocitac. Notebook drzi starsi seznam - novy dostane uvnitr obalu.
    secure::DeviceChannel::Config caller;
    caller.role = secure::HandshakeRole::Initiator;
    caller.peer_device_id = secure::deviceIdOf(computer_keys->signingPublicKey()).value();
    caller.device_keys = laptop_keys.get();
    caller.device_list = &laptop_list;
    secure::DeviceChannel::Config target;
    target.role = secure::HandshakeRole::Responder;
    target.peer_device_id = secure::deviceIdOf(laptop_keys->signingPublicKey()).value();
    target.device_keys = computer_keys.get();
    target.device_list = &computer_list;
    auto caller_channel = secure::DeviceChannel::create(caller, 0).take();
    auto target_channel = secure::DeviceChannel::create(target, 0).take();

    for (int round = 0; round < 8; ++round) {
        const std::vector<uint8_t> to_target = caller_channel->takeOutput();
        const std::vector<uint8_t> to_caller = target_channel->takeOutput();
        if (to_target.empty() && to_caller.empty()) break;
        if (!to_target.empty()) REQUIRE(target_channel->receive(to_target, 100).ok());
        if (!to_caller.empty()) REQUIRE(caller_channel->receive(to_caller, 100).ok());
    }
    REQUIRE(caller_channel->state() == secure::ChannelState::Open);
    REQUIRE(target_channel->state() == secure::ChannelState::Open);
    CHECK(laptop_list.list().version == 2);

    // Data aplikace (proud SSH) jdou az po overeni protejsku.
    const std::vector<uint8_t> data = {'S', 'S', 'H', '-', '2', '.', '0'};
    REQUIRE(caller_channel->send(data).ok());
    REQUIRE(target_channel->receive(caller_channel->takeOutput(), 200).ok());
    CHECK(target_channel->takeReceived() == data);
}
