// @component ap_device-tests
// @purpose   Test fasady Device bez site: otevreni nad profilem, snimek stavu, nastaveni, zamek profilu mezi dvema objekty, log do souboru profilu, chovani operaci bez spojeni, zapeceteni boxu schranky a klic uctu se zalozenim profilu.
// @depends   ap_device, ap_profile, ap_identity, ap_secure, crypto, io, util
//
// Cely prubeh dvou zarizeni proti relay (registrace, pridani, relace, odvolani) zkousi test
// balicku Pythonu python/tests/ap_api/test_device.py nad stejnou fasadou pres C API.
#include <doctest.h>

#include "../../io/io_test_dir.h"

#include <ithaca/ap/device/device.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/profile/profile.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/secret_wrap.h>
#include <ithaca/ap/secure/seal.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/io/private_file.h>
#include <ithaca/util/utf8_path.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
using namespace ithaca::ap;

namespace {

std::unique_ptr<device::Device> openDevice(const std::string& directory, bool log = false) {
    device::Device::Options options;
    options.directory = directory;
    options.log_to_profile = log;
    Result<std::unique_ptr<device::Device>> opened = device::Device::open(std::move(options));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    return opened.take();
}

}  // namespace

TEST_CASE("device: otevreni zalozi profil; stav, nastaveni a nove otevreni") {
    test_support::TempDir dir("ap-device");
    control::DeviceId device_id{};
    {
        const std::unique_ptr<device::Device> opened = openDevice(dir.str());
        const device::DeviceStatus status = opened->status();
        device_id = status.device_id;
        CHECK(std::filesystem::equivalent(status.directory, dir.path));
        CHECK(status.version == profile::libraryVersion());
        CHECK(status.key_store == "software");
        CHECK(status.registration == profile::RegistrationState::Unregistered);
        CHECK(status.user_id.empty());
        CHECK_FALSE(status.safety_code.has_value());
        CHECK_FALSE(status.service_pin.has_value());
        CHECK_FALSE(status.started);
        CHECK_FALSE(status.connected);
        CHECK(status.link == connection::ControlConnection::LinkPhase::Stopped);
        CHECK(status.pending == device::PendingOperation::None);
        CHECK(opened->devices().empty());
        CHECK(opened->sessions().empty());
        CHECK(opened->pendingRequests().empty());
        CHECK(opened->pendingIncoming().empty());
        CHECK(opened->waitEvents(0).empty());

        CHECK(opened->setSetting("name", "PC-pracovna").ok());
        CHECK(opened->setSetting("relay", "relay.example.org").ok());
        CHECK(opened->setSetting("relay", "not a relay").code == ErrorCode::InvalidArgument);
        CHECK(opened->setSetting("unknown", "x").code == ErrorCode::InvalidArgument);
        CHECK(opened->status().settings.name == "PC-pracovna");
        // Volba aplikace "zustat odpojen": true/false, i za spojeni (knihovna ji jen uklada).
        CHECK_FALSE(opened->status().settings.user_disconnected);
        CHECK(opened->setSetting("connection.user_disconnected", "maybe").code == ErrorCode::InvalidArgument);
        CHECK(opened->setSetting("connection.user_disconnected", "true").ok());
        CHECK(opened->status().settings.user_disconnected);
    }
    const std::unique_ptr<device::Device> reopened = openDevice(dir.str());
    CHECK(reopened->status().device_id == device_id);
    CHECK(reopened->status().settings.name == "PC-pracovna");
    CHECK(reopened->status().settings.relay == "relay.example.org");
    CHECK(reopened->status().settings.user_disconnected);   // prezije restart
}

TEST_CASE("device: profil smi mit otevreny jediny objekt; create = false profil nezaklada") {
    test_support::TempDir dir("ap-device-lock");
    std::unique_ptr<device::Device> first = openDevice(dir.str());
    {
        device::Device::Options options;
        options.directory = dir.str();
        const Result<std::unique_ptr<device::Device>> second = device::Device::open(options);
        REQUIRE_FALSE(second.ok());
        CHECK(second.error().code == ErrorCode::Busy);
    }
    first.reset();
    CHECK(openDevice(dir.str()) != nullptr);

    test_support::TempDir empty("ap-device-nocreate");
    device::Device::Options options;
    options.directory = empty.str();
    options.create = false;
    const Result<std::unique_ptr<device::Device>> missing = device::Device::open(options);
    REQUIRE_FALSE(missing.ok());
    CHECK(missing.error().code == ErrorCode::NotFound);
}

TEST_CASE("device: releaseProfileFiles zavre soubor logu, zamek drzi (druhe otevreni pred smazanim ap.lock = Busy); zapisy pak definovane selzou") {
    test_support::TempDir dir("ap-device-release");
    std::unique_ptr<device::Device> first = openDevice(dir.str(), true);
    REQUIRE(first->logger() != nullptr);
    CHECK_FALSE(first->logger()->filePath().empty());
    REQUIRE(first->setSetting("name", "PC-pred").ok());
    REQUIRE(first->setSetting("relay", "relay.example.org").ok());   // connect() by jinak selhal na chybejicim relay

    REQUIRE(first->releaseProfileFiles().ok());
    CHECK(first->releaseProfileFiles().ok());   // idempotentni
    // Logger zustava platny, jen bez souboru.
    REQUIRE(first->logger() != nullptr);
    CHECK(first->logger()->filePath().empty());
    first->logger()->log("test", log::Severity::Info, "po uvolneni");
    // Zapisy a spojeni: definovana chyba, nic se nezapise; cteni vraci stav v pameti.
    const Status renamed = first->setSetting("name", "PC-po");
    CHECK(renamed.code == ErrorCode::InvalidArgument);
    CHECK(renamed.message.find("released") != std::string::npos);
    const Status connected = first->connect();
    CHECK(connected.code == ErrorCode::InvalidArgument);
    CHECK(connected.message.find("released") != std::string::npos);
    CHECK(first->status().settings.name == "PC-pred");
    // Zamek zustava drzeny: druhe otevreni pred smazanim ap.lock = Busy (po smazani jmena by FileLock
    // zalozil novy zamek - prijate omezeni, kanon S06 bod 7K).
    {
        device::Device::Options options;
        options.directory = dir.str();
        const Result<std::unique_ptr<device::Device>> second = device::Device::open(options);
        REQUIRE_FALSE(second.ok());
        CHECK(second.error().code == ErrorCode::Busy);
    }
    // Soubor zamku i log jdou smazat s drzenym zamkem (jako krok wipe runtime.profile; na Windows
    // sdileni pro mazani a POSIX semantika).
    for (const char* name : {"ap.lock", "ap.log"}) {
        const std::filesystem::path file = dir.path / name;
        REQUIRE(std::filesystem::exists(file));
        CHECK(io::shredFile(util::u8str(file)).ok());
        CHECK_FALSE(std::filesystem::exists(file));
    }
    // Dalsi operace (a jeji log) po skartaci soubor logu ani zamku znovu nezalozi.
    CHECK_FALSE(first->setSetting("name", "PC-po-smazani").ok());
    CHECK_FALSE(std::filesystem::exists(dir.path / "ap.log"));
    CHECK_FALSE(std::filesystem::exists(dir.path / "ap.lock"));
    first.reset();
}

TEST_CASE("device: bez spojeni operace selzou hned a nic neblokuje") {
    test_support::TempDir dir("ap-device-offline");
    const std::unique_ptr<device::Device> opened = openDevice(dir.str());

    // Bez adresy relay se spojeni nezacne.
    const Status no_relay = opened->connect();
    CHECK(no_relay.code == ErrorCode::InvalidArgument);
    CHECK(no_relay.message.find("relay") != std::string::npos);
    CHECK(opened->waitConnected(0).code == ErrorCode::Io);

    CHECK(opened->registerAccount("tomas@firma.cz").code == ErrorCode::Io);
    CHECK(opened->completeRegistration("123456").code == ErrorCode::Io);
    CHECK(opened->cancelRegistration().code == ErrorCode::Io);
    CHECK(opened->requestDeviceAdd("tomas@firma.cz").code == ErrorCode::Io);
    CHECK(opened->confirmDeviceAdd("123456").code == ErrorCode::Io);
    CHECK(opened->confirmPairingCode().code == ErrorCode::Io);
    CHECK(opened->discardDeviceAdd().code == ErrorCode::Io);
    CHECK(opened->approveDeviceAdd(control::Id16{}).code == ErrorCode::Io);
    CHECK(opened->rejectDeviceAdd(control::Id16{}).code == ErrorCode::Io);
    CHECK(opened->rename(control::DeviceId{}, "PC").code == ErrorCode::Io);
    CHECK(opened->revoke(control::DeviceId{}).code == ErrorCode::Io);
    const Result<std::unique_ptr<device::Session>> session = opened->connectTo(control::DeviceId{}, "aptest", 0);
    REQUIRE_FALSE(session.ok());
    CHECK(session.error().code == ErrorCode::Io);
    CHECK(opened->acceptIncoming(control::Id16{}).error().code == ErrorCode::NotFound);
    CHECK(opened->rejectIncoming(control::Id16{}).code == ErrorCode::NotFound);

    // Uklid profilu bez uctu a bez pripnuteho klice nic nemeni.
    CHECK(opened->resetAccount().ok());
    CHECK(opened->forgetServiceKey().ok());
    opened->disconnect();
    opened->reconnectNow();
    CHECK(opened->waitEvents(0).empty());
}

TEST_CASE("device: log do souboru profilu") {
    test_support::TempDir dir("ap-device-log");
    {
        const std::unique_ptr<device::Device> opened = openDevice(dir.str(), true);
        CHECK(opened->setSetting("log.level", "debug").ok());
        CHECK(opened->setSetting("log.level", "loud").code == ErrorCode::InvalidArgument);
    }
    CHECK(std::filesystem::is_regular_file(dir.path / "ap.log"));
    CHECK(std::filesystem::file_size(dir.path / "ap.log") > 0);
}

TEST_CASE("device: jmena udalosti a rozpracovanych operaci") {
    CHECK(std::string(device::eventName(device::Event{device::Connected{}})) == "connected");
    CHECK(std::string(device::eventName(device::Event{device::PairingCodeReady{}})) == "pairing_code_ready");
    CHECK(std::string(device::eventName(device::Event{device::StorageFailed{}})) == "storage_failed");
    CHECK(std::string(device::pendingOperationName(device::PendingOperation::None)) == "none");
    CHECK(std::string(device::pendingOperationName(device::PendingOperation::DeviceAddWaitingApproval)) == "device_add_waiting_approval");
}

TEST_CASE("device: registr kontaktu a volitelny sekundarni relay") {
    test_support::TempDir dir("ap-device-contacts-failover");
    device::Device::Options options;
    options.directory = dir.str();
    options.contact_applications = {"chat"};
    crypto::X25519PublicKey sec_key{};
    sec_key.fill(0x55);
    options.secondary_relay = transport::RelayEndpoint{"secondary.example.org", sec_key};
    options.failover.failover_after_failures = 3;
    options.failover.primary_probe_ms = 300000;

    auto opened = device::Device::open(std::move(options));
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<device::Device> dev = opened.take();

    CHECK(dev->status().active_relay == transport::RelayRole::Primary);
    REQUIRE(dev->secondaryRelay().has_value());
    CHECK(dev->secondaryRelay()->host == "secondary.example.org");
    REQUIRE(dev->secondaryRelay()->service_key.has_value());
    CHECK(*dev->secondaryRelay()->service_key == sec_key);

    device::ContactPeer peer;
    peer.device_id.fill(0x12);
    peer.signing_public_key.fill(0x34);
    peer.user_fp.fill(0x56);
    dev->setContactPeers({peer});
    const std::vector<device::ContactPeer> stored = dev->contactPeers();
    REQUIRE(stored.size() == 1);
    CHECK(stored[0].device_id == peer.device_id);
    CHECK(stored[0].signing_public_key == peer.signing_public_key);
    CHECK(stored[0].user_fp == peer.user_fp);

    CHECK(dev->setSecondaryRelay(std::nullopt).ok());
    CHECK_FALSE(dev->secondaryRelay().has_value());

    // Sekundarni relay bez pripnuteho klice nebo s nulovym klicem se musi odmitnout (zadne TOFU).
    CHECK(dev->setSecondaryRelay(transport::RelayEndpoint{"secondary.example.org", std::nullopt}).code ==
          ErrorCode::InvalidArgument);
    CHECK(dev->setSecondaryRelay(transport::RelayEndpoint{"secondary.example.org", crypto::X25519PublicKey{}}).code ==
          ErrorCode::InvalidArgument);
    CHECK_FALSE(dev->secondaryRelay().has_value());

    // Device::open() rovnez odmitne sekundarni relay bez pripnuteho klice nebo s nulovym klicem.
    test_support::TempDir dir2("ap-device-bad-secondary");
    device::Device::Options bad_opts;
    bad_opts.directory = dir2.str();
    bad_opts.secondary_relay = transport::RelayEndpoint{"secondary.example.org", std::nullopt};
    CHECK(device::Device::open(bad_opts).error().code == ErrorCode::InvalidArgument);

    bad_opts.secondary_relay = transport::RelayEndpoint{"secondary.example.org", crypto::X25519PublicKey{}};
    CHECK(device::Device::open(bad_opts).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("device: Zero-TOFU primary_service_key_pin validation") {
    test_support::TempDir dir("ap-device-primary-pin");
    crypto::X25519PublicKey pin{};
    pin.fill(0x22);
    crypto::X25519PublicKey sec{};
    sec.fill(0x33);

    device::Device::Options opts;
    opts.directory = dir.str();
    opts.primary_service_key_pin = pin;
    opts.secondary_relay = transport::RelayEndpoint{"secondary.example.org", sec};
    auto opened = device::Device::open(opts);
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<device::Device> dev = opened.take();

    REQUIRE(dev->primaryServiceKeyPin().has_value());
    CHECK(*dev->primaryServiceKeyPin() == pin);
    // All-zero pin is rejected.
    CHECK(dev->setPrimaryServiceKeyPin(crypto::X25519PublicKey{}).code == ErrorCode::InvalidArgument);
    // Pin matching secondary relay key is rejected.
    CHECK(dev->setPrimaryServiceKeyPin(sec).code == ErrorCode::VerificationFailed);
    // Clearing pin works.
    CHECK(dev->setPrimaryServiceKeyPin(std::nullopt).ok());
    CHECK_FALSE(dev->primaryServiceKeyPin().has_value());

    // Event names for invite_* and contact_remove.
    CHECK(std::string(device::eventName(device::Event{device::InviteCreated{}})) == "invite_created");
    CHECK(std::string(device::eventName(device::Event{device::InviteRequestReceived{}})) == "invite_request_received");
    CHECK(std::string(device::eventName(device::Event{device::ContactRemoved{}})) == "contact_removed");
    CHECK(std::string(device::eventName(device::Event{device::GroupEdgesSynced{}})) == "group_edges_synced");
}

TEST_CASE("device: GatewayState, require_service_key_pin, canonical relay uniqueness, invisible and deleteHardwareKeys") {
    CHECK(std::string(device::gatewayStateName(device::GatewayState::Unconfigured)) == "unconfigured");
    CHECK(std::string(device::gatewayStateName(device::GatewayState::Connecting)) == "connecting");
    CHECK(std::string(device::gatewayStateName(device::GatewayState::ConnectedPrimary)) == "connected_primary");
    CHECK(std::string(device::gatewayStateName(device::GatewayState::ConnectedSecondary)) == "connected_secondary");
    CHECK(std::string(device::gatewayStateName(device::GatewayState::OfflineRetrying)) == "offline_retrying");
    CHECK(std::string(device::gatewayStateName(device::GatewayState::PinMismatchMitm)) == "pin_mismatch_mitm");

    test_support::TempDir dir("ap-device-zero-tofu-offline");
    device::Device::Options opts;
    opts.directory = dir.str();
    opts.require_service_key_pin = true;
    opts.invisible = true;
    auto opened = device::Device::open(opts);
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<device::Device> dev = opened.take();

    // Pred nastavenim relay je gateway_state = Unconfigured a invisible = true.
    CHECK(dev->status().gateway_state == device::GatewayState::Unconfigured);
    CHECK(dev->invisible());
    CHECK(dev->status().invisible);
    dev->setInvisible(false);
    CHECK_FALSE(dev->invisible());
    dev->setInvisible(true);
    CHECK(dev->status().invisible);

    // U softwarovych klicu vraci deleteHardwareKeys Unsupported.
    CHECK(dev->deleteHardwareKeys().code == ErrorCode::Unsupported);

    REQUIRE(dev->setSetting("relay", "Primary.Example.Org").ok());
    CHECK(dev->status().gateway_state == device::GatewayState::Unconfigured);

    // require_service_key_pin = true bez nastaveneho pinu i bez ulozeneho ServicePin odmitne TOFU!
    CHECK(dev->connect().code == ErrorCode::InvalidArgument);

    // Kanonicka shoda adresy (host case-insensitive + implicitni port 443) mezi primarnim a sekundarnim relay se odmitne.
    crypto::X25519PublicKey sec_key{};
    sec_key.fill(0x55);
    CHECK(dev->setSecondaryRelay(transport::RelayEndpoint{"primary.example.org:443", sec_key}).code ==
          ErrorCode::InvalidArgument);
    REQUIRE(dev->setSecondaryRelay(transport::RelayEndpoint{"backup.example.org:443", sec_key}).ok());
    // Ani nasledna zmena primarniho relay na adresu nebo klic sekundarniho relay neprojde.
    CHECK(dev->setSetting("relay", "BACKUP.example.org").code == ErrorCode::InvalidArgument);
}

TEST_CASE("device: sealToDevice / openFromDevice - kontakt s dohodovym klicem, vlastni klice profilu, chyby") {
    test_support::TempDir dir("ap-device-seal");
    const std::unique_ptr<device::Device> me = openDevice(dir.str());
    const control::DeviceId my_id = me->status().device_id;

    // Cil bez uctu a bez kontaktu: zadny znamy dohodovy klic.
    const std::vector<uint8_t> text = {'a', 'h', 'o', 'j'};
    const std::vector<uint8_t> aad = {'x'};
    CHECK(me->sealToDevice(my_id, text, aad).error().code == ErrorCode::NotFound);

    // Kontakt s dohodovym klicem: box otevre jen jeho klic a jen se stejnymi AAD.
    std::unique_ptr<crypto::SoftwareDeviceKeys> peer_keys = crypto::SoftwareDeviceKeys::generate().take();
    const Result<secure::DeviceId> peer_id = secure::deviceIdOf(peer_keys->signingPublicKey());
    REQUIRE(peer_id.ok());
    device::ContactPeer peer;
    peer.device_id = peer_id.value();
    peer.signing_public_key = peer_keys->signingPublicKey();
    me->setContactPeers({peer});
    CHECK(me->sealToDevice(peer.device_id, text, aad).error().code == ErrorCode::NotFound);   // kontakt bez klice
    peer.key_agreement_public_key = peer_keys->keyAgreementPublicKey();
    me->setContactPeers({peer});
    // GD2-10: dohodovy klic kontaktu bez podpisu se nepouzije (NotFound), s cizim podpisem
    // ani pri nesouhlasnem device_id taky ne (VerificationFailed).
    CHECK(me->sealToDevice(peer.device_id, text, aad).error().code == ErrorCode::NotFound);
    std::unique_ptr<crypto::SoftwareDeviceKeys> other_keys = crypto::SoftwareDeviceKeys::generate().take();
    // Kontakt s ucetem z pripnuteho zaznamu (ap-ka/2 se overuje proti nemu).
    const std::string peer_user_id = "u_0123456789abcdef0123456789abcdef";
    const Result<crypto::P256Signature> foreign = secure::signKeyAgreementKeyForAccount(*other_keys, "ap", peer_user_id);
    REQUIRE(foreign.ok());
    peer.key_agreement_signature = foreign.value();
    me->setContactPeers({peer});
    // Podpis bez uctu kontaktu (realm, user_id) se nepouzije.
    CHECK(me->sealToDevice(peer.device_id, text, aad).error().code == ErrorCode::NotFound);
    peer.realm = "ap";
    peer.user_id = peer_user_id;
    me->setContactPeers({peer});
    CHECK(me->sealToDevice(peer.device_id, text, aad).error().code == ErrorCode::VerificationFailed);
    // Podpis kontaktu bez uctu (ap-ka/1) ani pro jiny ucet (squat) neprojde.
    peer.key_agreement_signature = secure::signKeyAgreementKey(*peer_keys).value();
    me->setContactPeers({peer});
    CHECK(me->sealToDevice(peer.device_id, text, aad).error().code == ErrorCode::VerificationFailed);
    peer.key_agreement_signature =
        secure::signKeyAgreementKeyForAccount(*peer_keys, "ap", "u_ffffffffffffffffffffffffffffffff").value();
    me->setContactPeers({peer});
    CHECK(me->sealToDevice(peer.device_id, text, aad).error().code == ErrorCode::VerificationFailed);
    const Result<crypto::P256Signature> peer_signature = secure::signKeyAgreementKeyForAccount(*peer_keys, "ap", peer_user_id);
    REQUIRE(peer_signature.ok());
    peer.key_agreement_signature = peer_signature.value();
    device::ContactPeer wrong_id = peer;
    wrong_id.signing_public_key = other_keys->signingPublicKey();
    me->setContactPeers({wrong_id});
    CHECK(me->sealToDevice(peer.device_id, text, aad).error().code == ErrorCode::VerificationFailed);
    me->setContactPeers({peer});
    const Result<std::vector<uint8_t>> sealed = me->sealToDevice(peer.device_id, text, aad);
    REQUIRE(sealed.ok());
    CHECK(sealed.value().size() == text.size() + secure::kSealToDeviceOverheadBytes);
    const Result<crypto::SecretBytes> opened = secure::openFromDevice(sealed.value(), aad, *peer_keys);
    REQUIRE(opened.ok());
    CHECK(std::vector<uint8_t>(opened.value().view().begin(), opened.value().view().end()) == text);
    CHECK(secure::openFromDevice(sealed.value(), text, *peer_keys).error().code == ErrorCode::VerificationFailed);
    CHECK(me->openFromDevice(sealed.value(), aad).error().code == ErrorCode::VerificationFailed);   // cizi box

    // Box pro toto zarizeni (zapeceteny jinym odesilatelem) otevre fasada klici profilu.
    std::shared_ptr<crypto::SoftwareDeviceKeys> own_keys = crypto::SoftwareDeviceKeys::generate().take();
    test_support::TempDir own_dir("ap-device-seal-own");
    device::Device::Options options;
    options.directory = own_dir.str();
    options.device_keys = own_keys;
    Result<std::unique_ptr<device::Device>> own = device::Device::open(std::move(options));
    REQUIRE(own.ok());
    const control::DeviceId own_id = own.value()->status().device_id;
    const Result<std::vector<uint8_t>> for_me = secure::sealToDevice(text, aad, own_id, own_keys->keyAgreementPublicKey());
    REQUIRE(for_me.ok());
    const Result<crypto::SecretBytes> mine = own.value()->openFromDevice(for_me.value(), aad);
    REQUIRE(mine.ok());
    CHECK(std::vector<uint8_t>(mine.value().view().begin(), mine.value().view().end()) == text);
    CHECK(own.value()->openFromDevice(for_me.value(), {}).error().code == ErrorCode::VerificationFailed);
    CHECK(own.value()->openFromDevice(std::vector<uint8_t>(10, 0), aad).error().code == ErrorCode::InvalidArgument);

    // Hranice schranky: obsah 32 768 - 82 B se vejde do jednoho boxu.
    const std::vector<uint8_t> largest(control::kMailboxBoxMaxBytes - secure::kSealToDeviceOverheadBytes, 0x5a);
    const Result<std::vector<uint8_t>> full = me->sealToDevice(peer.device_id, largest, aad);
    REQUIRE(full.ok());
    CHECK(full.value().size() == control::kMailboxBoxMaxBytes);
}

TEST_CASE("device: selfUserKey a profileCreated - bez uctu NotFound, s uctem klic uctu a jeho otisk") {
    test_support::TempDir dir("ap-device-self-key");
    {
        const std::unique_ptr<device::Device> fresh = openDevice(dir.str());
        CHECK(fresh->profileCreated());
        const Result<crypto::P256PublicKey> none = fresh->selfUserKey();
        REQUIRE_FALSE(none.ok());
        CHECK(none.error().code == ErrorCode::NotFound);
    }
    // Ucet do profilu primo (jako po registraci): prvni seznam s timto zarizenim.
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  stored_list;
    {
        profile::Profile::Options options;
        options.directory = dir.str();
        Result<std::unique_ptr<profile::Profile>> opened = profile::Profile::open(options);
        REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
        profile::Profile& held = *opened.value();
        CHECK_FALSE(held.created());
        Result<crypto::P256KeyPair> user = crypto::p256GenerateKeyPair();
        REQUIRE(user.ok());
        const char* const user_id = "u_0123456789abcdef0123456789abcdef";
        const Result<crypto::P256Signature> signature = secure::signKeyAgreementKeyForAccount(held.deviceKeys(), "ap", user_id);
        REQUIRE(signature.ok());
        identity::NewDevice entry;
        entry.name = "PC-pracovna";
        entry.signing_key = held.deviceKeys().signingPublicKey();
        entry.key_agreement_key = held.deviceKeys().keyAgreementPublicKey();
        entry.key_agreement_signature = signature.value();
        const Result<identity::SignedListResult> list =
            identity::createFirstDeviceList(user_id, "ap", entry, 1700000000, user.value().private_key.view());
        REQUIRE_MESSAGE(list.ok(), errorText(list.error()));
        const Result<std::vector<uint8_t>> wrapped = secure::wrapUserKey(
            user.value().private_key.view(), "ap", user_id, entry.signing_key, entry.key_agreement_key, entry.key_agreement_signature);
        REQUIRE(wrapped.ok());
        control::ClientAccount account;
        account.user_id = user_id;
        account.user_public_key = user.value().public_key;
        account.signed_device_list = list.value().signed_device_list;
        account.wrapped_user_key = wrapped.value();
        REQUIRE_MESSAGE(held.storeAccount(account, "ap").ok(), "storeAccount");
        user_public_key = user.value().public_key;
        stored_list = list.value().signed_device_list;
    }
    const std::unique_ptr<device::Device> reopened = openDevice(dir.str());
    CHECK_FALSE(reopened->profileCreated());
    const Result<crypto::P256PublicKey> key = reopened->selfUserKey();
    REQUIRE_MESSAGE(key.ok(), errorText(key.error()));
    CHECK(key.value() == user_public_key);
    CHECK(key.value()[0] == 0x04);   // nekomprimovany bod
    const Result<secure::Fingerprint> code = secure::userKeyFingerprint(key.value());
    REQUIRE(code.ok());
    REQUIRE(reopened->status().safety_code.has_value());
    CHECK(*reopened->status().safety_code == code.value());
    // Drzeny podepsany seznam: presne bajty ulozene profilem; rozbor da toto zarizeni s klici.
    const Result<std::vector<uint8_t>> list = reopened->signedDeviceList();
    REQUIRE_MESSAGE(list.ok(), errorText(list.error()));
    CHECK(list.value() == stored_list);
    const Result<identity::SignedDeviceList> signed_list = identity::decodeSignedDeviceList(list.value());
    REQUIRE(signed_list.ok());
    const Result<identity::DeviceList> parsed = identity::parseDeviceList(signed_list.value().list_bytes);
    REQUIRE(parsed.ok());
    REQUIRE(parsed.value().devices.size() == 1);
    CHECK(parsed.value().devices[0].device_id == reopened->status().device_id);
    // DeviceRecord nese overene klice ze seznamu zarizeni (signing_key, key_agreement_key, key_agreement_signature).
    const std::vector<device::DeviceRecord> records = reopened->devices();
    REQUIRE(records.size() == 1);
    CHECK(records[0].device_id == reopened->status().device_id);
    CHECK(records[0].signing_key == parsed.value().devices[0].signing_key);
    CHECK(records[0].key_agreement_key == parsed.value().devices[0].key_agreement_key);
    CHECK(records[0].key_agreement_signature == parsed.value().devices[0].key_agreement_signature);
    CHECK(records[0].signing_key[0] == 0x04);
    CHECK(records[0].key_agreement_key[0] == 0x04);
    CHECK_FALSE(reopened->status().pairing_id.has_value());   // B bez rozpracovaneho pridani
    // Po resetAccount (bez spojeni) klic ani seznam zase nejsou.
    REQUIRE(reopened->resetAccount().ok());
    CHECK(reopened->selfUserKey().error().code == ErrorCode::NotFound);
    CHECK(reopened->signedDeviceList().error().code == ErrorCode::NotFound);
}
