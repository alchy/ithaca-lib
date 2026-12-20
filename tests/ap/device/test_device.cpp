// @component ap_device-tests
// @purpose   Test fasady Device bez site: otevreni nad profilem, snimek stavu, nastaveni, zamek profilu, DNS TXT Zero-TOFU a 5krokovy onboarding_steps nad pametovou linkou.
// @depends   crypto, ap_secure, ap_identity, ap_control, ap_transport, ap_device
//
// Cely prubeh dvou zarizeni proti relay (registrace, pridani, relace, odvolani) zkousi test
// balicku Pythonu python/tests/ap_api/test_device.py nad stejnou fasadou pres C API.
#include <doctest.h>

#include "../../io/io_test_dir.h"
#include "../support/ap_test_util.h"

#include <ithaca/ap/control/control_server.h>
#include <ithaca/ap/device/device.h>
#include <ithaca/ap/device/route_share.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/signatures.h>
#include <ithaca/ap/transport/link_runner.h>
#include <ithaca/ap/transport/memory_link.h>
#include <ithaca/crypto/p256.h>
#include <ithaca/crypto/x25519.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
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
    }
    const std::unique_ptr<device::Device> reopened = openDevice(dir.str());
    CHECK(reopened->status().device_id == device_id);
    CHECK(reopened->status().settings.name == "PC-pracovna");
    CHECK(reopened->status().settings.relay == "relay.example.org");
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

TEST_CASE("device: bez spojeni operace selzou hned a nic neblokuje") {
    test_support::TempDir dir("ap-device-offline");
    const std::unique_ptr<device::Device> opened = openDevice(dir.str());

    // Bez adresy relay se spojeni nezacne.
    const Status no_relay = opened->connect();
    CHECK(no_relay.code == ErrorCode::InvalidArgument);
    CHECK(no_relay.message.find("relay") != std::string::npos);
    CHECK(opened->waitConnected(0).code == ErrorCode::Io);

    CHECK(opened->registerAccount("tomas@example.test").code == ErrorCode::Io);
    CHECK(opened->completeRegistration("123456").code == ErrorCode::Io);
    CHECK(opened->cancelRegistration().code == ErrorCode::Io);
    CHECK(opened->requestDeviceAdd("tomas@example.test").code == ErrorCode::Io);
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

    // Sekundarni relay s prazdnym nebo nulovym service_key se normalizuje na std::nullopt a pri connect()
    // povinne vyzaduje automaticky DNS TXT `_ap.<secondary_host>` (H-01, zadne TOFU).
    CHECK(dev->setSecondaryRelay(transport::RelayEndpoint{"secondary.example.org", std::nullopt}).ok());
    REQUIRE(dev->secondaryRelay().has_value());
    CHECK_FALSE(dev->secondaryRelay()->service_key.has_value());

    CHECK(dev->setSecondaryRelay(transport::RelayEndpoint{"secondary.example.org", crypto::X25519PublicKey{}}).ok());
    REQUIRE(dev->secondaryRelay().has_value());
    CHECK_FALSE(dev->secondaryRelay()->service_key.has_value());

    // Neplatna adresa sekundarniho relay se musi odmitnout v setSecondaryRelay i v Device::open().
    CHECK(dev->setSecondaryRelay(transport::RelayEndpoint{"", std::nullopt}).code == ErrorCode::InvalidArgument);
    CHECK(dev->setSecondaryRelay(transport::RelayEndpoint{"not a host", std::nullopt}).code == ErrorCode::InvalidArgument);

    test_support::TempDir dir2("ap-device-bad-secondary");
    device::Device::Options bad_opts;
    bad_opts.directory = dir2.str();
    bad_opts.secondary_relay = transport::RelayEndpoint{"", std::nullopt};
    CHECK(device::Device::open(bad_opts).error().code == ErrorCode::InvalidArgument);

    bad_opts.secondary_relay = transport::RelayEndpoint{"secondary.example.org", crypto::X25519PublicKey{}};
    auto dns_sec_opened = device::Device::open(bad_opts);
    REQUIRE_MESSAGE(dns_sec_opened.ok(), errorText(dns_sec_opened.error()));
    REQUIRE(dns_sec_opened.value()->secondaryRelay().has_value());
    CHECK_FALSE(dns_sec_opened.value()->secondaryRelay()->service_key.has_value());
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

    // H-01: Vychozi produkcni Device::Options ma Zero-TOFU zapnute (require_service_key_pin == true, allow_unverified_tofu == false).
    const device::Device::Options default_opts;
    CHECK(default_opts.require_service_key_pin);
    CHECK_FALSE(default_opts.allow_unverified_tofu);

    test_support::TempDir dir("ap-device-zero-tofu-offline");
    device::Device::Options opts;
    opts.directory = dir.str();
    opts.invisible = true;
    opts.compat_fetcher = [](const transport::RelayAddress&, std::string_view) -> Result<connection::Compat> {
        connection::Compat compat;
        compat.compatible = true;
        compat.relay_version = "0.1.0";
        compat.minimum_client_version = "0.1.0";
        compat.service_key.fill(0x44);
        return compat;
    };
    opts.dns_pin_resolver = [](std::string_view) {
        connection::DnsPinLookup out;
        out.status = connection::DnsPinStatus::NotFound;
        out.fqdn = "_ap.primary.example.org";
        out.source = "custom";
        return out;
    };
    auto opened = device::Device::open(opts);
    REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
    std::unique_ptr<device::Device> dev = opened.take();

    // Pred nastavenim relay je gateway_state = Unconfigured, pin_source = "none" a invisible = true.
    CHECK(dev->status().gateway_state == device::GatewayState::Unconfigured);
    CHECK(dev->status().pin_source == "none");
    CHECK(dev->status().onboarding_steps.empty());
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

    // require_service_key_pin = true bez nastaveneho pinu, bez ulozeneho ServicePin i bez DNS TXT odmitne TOFU!
    CHECK(dev->connect().code == ErrorCode::VerificationFailed);
    REQUIRE(dev->status().onboarding_steps.size() == 5);
    CHECK(dev->status().onboarding_steps[2].id == "dns_txt");
    CHECK(dev->status().onboarding_steps[2].state == device::OnboardingStepState::Failed);

    // Kanonicka shoda adresy (host case-insensitive + implicitni port 443) mezi primarnim a sekundarnim relay se odmitne.
    crypto::X25519PublicKey sec_key{};
    sec_key.fill(0x55);
    CHECK(dev->setSecondaryRelay(transport::RelayEndpoint{"primary.example.org:443", sec_key}).code ==
          ErrorCode::InvalidArgument);
    REQUIRE(dev->setSecondaryRelay(transport::RelayEndpoint{"backup.example.org:443", sec_key}).ok());
    // Ani nasledna zmena primarniho relay na adresu nebo klic sekundarniho relay neprojde.
    CHECK(dev->setSetting("relay", "BACKUP.example.org").code == ErrorCode::InvalidArgument);
}

namespace {

// Jednoduchy automat relay nad pametovou linkou: vyrizi lookup_device a session_ready, aby hello dobehlo bez site.
class MemoryControlRelay {
public:
    MemoryControlRelay(std::vector<uint8_t> service_private_key, std::unique_ptr<transport::Link> server_end)
        : service_private_key_(std::move(service_private_key)), link_(std::move(server_end)) {
        control::ControlServer::Config cfg;
        cfg.service_private_key = service_private_key_;
        cfg.node = "1";
        cfg.client_address = "127.0.0.1";
        auto created = control::ControlServer::create(cfg, transport::systemNowMs());
        REQUIRE_MESSAGE(created.ok(), errorText(created.error()));
        server_ = created.take();
        thread_ = std::thread([this] { run(); });
    }

    ~MemoryControlRelay() {
        stop_.store(true);
        if (link_ != nullptr) link_->wake();
        if (thread_.joinable()) thread_.join();
    }

private:
    void run() {
        while (!stop_.load()) {
            const transport::LinkEvent ev = link_->poll(50);
            if (ev.kind == transport::LinkEvent::Kind::Closed) break;
            if (ev.kind == transport::LinkEvent::Kind::Message) {
                (void)server_->receive(ev.message, transport::systemNowMs());
            }
            for (const control::ServerCommand& cmd : server_->takeCommands()) {
                if (!cmd.awaits_result) continue;
                control::CommandResult ok;
                ok.status = control::CommandStatus::Ok;
                (void)server_->complete(cmd.id, ok, transport::systemNowMs());
            }
            const std::vector<uint8_t> out = server_->takeOutput();
            if (!out.empty()) (void)link_->send(out);
            if (server_->isClosed()) {
                link_->close();
                break;
            }
        }
    }

    std::vector<uint8_t>                    service_private_key_;
    std::unique_ptr<transport::Link>        link_;
    std::unique_ptr<control::ControlServer> server_;
    std::atomic<bool>                       stop_{false};
    std::thread                             thread_;
};

// Aktivni MITM na WSS spojeni: precte zpravu 1 Noise NK handshaku a vrati zfalsovanou 48 B zpravu 2 (2 B delka + 48 B),
// cimz u klienta vyvola HandshakeFailure::DecryptFailed (ErrorCode::VerificationFailed).
class ForgedHandshakeMitmRelay {
public:
    explicit ForgedHandshakeMitmRelay(std::unique_ptr<transport::Link> server_end) : link_(std::move(server_end)) {
        thread_ = std::thread([this] { run(); });
    }

    ~ForgedHandshakeMitmRelay() {
        stop_.store(true);
        if (link_ != nullptr) link_->wake();
        if (thread_.joinable()) thread_.join();
    }

private:
    void run() {
        while (!stop_.load()) {
            const transport::LinkEvent ev = link_->poll(50);
            if (ev.kind == transport::LinkEvent::Kind::Closed) break;
            if (ev.kind == transport::LinkEvent::Kind::Message) {
                std::vector<uint8_t> forged(50, 0xA5);
                forged[0] = 0x00;
                forged[1] = 0x30;   // 48 B zfalsovana Noise NK handshake message 2
                (void)link_->send(forged);
            }
        }
    }

    std::unique_ptr<transport::Link> link_;
    std::atomic<bool>                stop_{false};
    std::thread                      thread_;
};

transport::LinkOpener makeOnceMemoryOpener(std::unique_ptr<transport::Link> client_end) {
    auto holder = std::make_shared<std::unique_ptr<transport::Link>>(std::move(client_end));
    auto mtx = std::make_shared<std::mutex>();
    return [holder, mtx](net::Waker*) {
        const std::lock_guard<std::mutex> lock(*mtx);
        transport::LinkOpenResult res;
        if (*holder != nullptr) {
            res.link = std::move(*holder);
        } else {
            res.failure = transport::ConnectFailure::Tcp;
            res.error = makeError(ErrorCode::Io, "memory link already consumed");
        }
        return res;
    };
}

}  // namespace

TEST_CASE("device: DNS TXT Zero-TOFU (Found DNSSEC/DoH, MITM mismatch, InvalidRecord, NotFound) a 5 onboarding_steps") {
    CHECK(std::string(device::onboardingStepStateName(device::OnboardingStepState::Pending)) == "pending");
    CHECK(std::string(device::onboardingStepStateName(device::OnboardingStepState::Running)) == "running");
    CHECK(std::string(device::onboardingStepStateName(device::OnboardingStepState::Ok)) == "ok");
    CHECK(std::string(device::onboardingStepStateName(device::OnboardingStepState::Warning)) == "warning");
    CHECK(std::string(device::onboardingStepStateName(device::OnboardingStepState::Failed)) == "failed");

    const io::Json               fixture = ap_test::loadFixture("control-flows.json");
    const std::vector<uint8_t>   priv_key = ap_test::hexBytes(fixture.at("world").at("service_private_key"));
    const crypto::X25519PublicKey real_key = ap_test::hexArray<32>(fixture.at("world").at("service_key"));
    crypto::X25519PublicKey      wrong_key = real_key;
    wrong_key[0] ^= 0xFF;

    const auto makeCompat = [&](const crypto::X25519PublicKey& key) {
        return [key](const transport::RelayAddress&, std::string_view) -> Result<connection::Compat> {
            connection::Compat c;
            c.compatible = true;
            c.relay_version = "0.2.0";
            c.minimum_client_version = "0.1.0";
            c.service_key = key;
            return c;
        };
    };

    // 1. Shoda DNS TXT klice s AD=true projde i s require_service_key_pin = true bez rucniho pinu; vsech 5 kroku Ok!
    {
        test_support::TempDir dir("ap-device-dns-dnssec-ok");
        auto pipe = transport::createMemoryLinkPair();
        MemoryControlRelay relay(priv_key, std::move(pipe.second));

        device::Device::Options opts;
        opts.directory = dir.str();
        opts.require_service_key_pin = true;
        opts.reconnect.enabled = false;
        opts.compat_fetcher = makeCompat(real_key);
        opts.control_opener = makeOnceMemoryOpener(std::move(pipe.first));
        opts.dns_pin_resolver = [&](std::string_view host) {
            CHECK(host == "relay.example.org");
            connection::DnsPinLookup dns;
            dns.status = connection::DnsPinStatus::Found;
            dns.fqdn = "_ap.relay.example.org";
            dns.service_key = real_key;
            dns.dnssec_authenticated = true;
            dns.source = "custom";
            return dns;
        };
        auto opened = device::Device::open(std::move(opts));
        REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
        std::unique_ptr<device::Device> dev = opened.take();
        REQUIRE(dev->setSetting("relay", "relay.example.org").ok());

        const Status connected = dev->connect();
        REQUIRE_MESSAGE(connected.ok(), errorText(connected));
        const Status hello_ok = dev->waitConnected(5000);
        REQUIRE_MESSAGE(hello_ok.ok(), errorText(hello_ok));

        const device::DeviceStatus st = dev->status();
        CHECK(st.gateway_state == device::GatewayState::ConnectedPrimary);
        CHECK(st.pin_source == "dns_txt_dnssec");
        REQUIRE(st.service_pin.has_value());
        CHECK(st.service_pin->service_key == real_key);
        REQUIRE(st.onboarding_steps.size() == 5);
        CHECK(st.onboarding_steps[0].id == "endpoint");
        CHECK(st.onboarding_steps[0].state == device::OnboardingStepState::Ok);
        CHECK(st.onboarding_steps[0].detail == "relay.example.org:443");
        CHECK(st.onboarding_steps[1].id == "https_compat");
        CHECK(st.onboarding_steps[1].state == device::OnboardingStepState::Ok);
        CHECK(st.onboarding_steps[1].detail.find("v0.2.0") != std::string::npos);
        CHECK(st.onboarding_steps[2].id == "dns_txt");
        CHECK(st.onboarding_steps[2].state == device::OnboardingStepState::Ok);
        CHECK(st.onboarding_steps[2].detail == "_ap.relay.example.org (DNSSEC)");
        CHECK(st.onboarding_steps[3].id == "pin_key");
        CHECK(st.onboarding_steps[3].state == device::OnboardingStepState::Ok);
        CHECK_FALSE(st.onboarding_steps[3].detail.empty());
        CHECK(st.onboarding_steps[4].id == "control_hello");
        CHECK(st.onboarding_steps[4].state == device::OnboardingStepState::Ok);
        CHECK(st.onboarding_steps[4].detail == "unregistered");
        dev->disconnect();
    }

    // 2. Neshoda DNS TXT klice (MITM) -> VerificationFailed, GatewayState::PinMismatchMitm, krok "dns_txt" == Failed!
    {
        test_support::TempDir dir("ap-device-dns-mitm");
        device::Device::Options opts;
        opts.directory = dir.str();
        opts.compat_fetcher = makeCompat(wrong_key);
        opts.dns_pin_resolver = [&](std::string_view) {
            connection::DnsPinLookup dns;
            dns.status = connection::DnsPinStatus::Found;
            dns.fqdn = "_ap.relay.example.org";
            dns.service_key = real_key;
            dns.dnssec_authenticated = false;
            dns.source = "custom";
            return dns;
        };
        auto opened = device::Device::open(std::move(opts));
        REQUIRE(opened.ok());
        std::unique_ptr<device::Device> dev = opened.take();
        REQUIRE(dev->setSetting("relay", "relay.example.org").ok());

        const Status res = dev->connect();
        CHECK(res.code == ErrorCode::VerificationFailed);

        const device::DeviceStatus st = dev->status();
        CHECK(st.gateway_state == device::GatewayState::PinMismatchMitm);
        CHECK_FALSE(st.service_pin.has_value());
        REQUIRE(st.onboarding_steps.size() == 5);
        CHECK(st.onboarding_steps[0].state == device::OnboardingStepState::Ok);
        CHECK(st.onboarding_steps[1].state == device::OnboardingStepState::Ok);
        CHECK(st.onboarding_steps[2].id == "dns_txt");
        CHECK(st.onboarding_steps[2].state == device::OnboardingStepState::Failed);
        CHECK(st.onboarding_steps[2].detail == "MITM: key mismatch vs _ap.relay.example.org");
        CHECK(st.onboarding_steps[3].state == device::OnboardingStepState::Pending);
        CHECK(st.onboarding_steps[4].state == device::OnboardingStepState::Pending);
    }

    // 3. InvalidRecord v DNS TXT -> fail-closed VerificationFailed + PinMismatchMitm + krok "dns_txt" == Failed!
    {
        test_support::TempDir dir("ap-device-dns-invalid");
        device::Device::Options opts;
        opts.directory = dir.str();
        opts.compat_fetcher = makeCompat(real_key);
        opts.dns_pin_resolver = [](std::string_view) {
            connection::DnsPinLookup dns;
            dns.status = connection::DnsPinStatus::InvalidRecord;
            dns.fqdn = "_ap.relay.example.org";
            dns.detail = "conflicting v=ap1 service keys in DNS TXT";
            return dns;
        };
        auto opened = device::Device::open(std::move(opts));
        REQUIRE(opened.ok());
        std::unique_ptr<device::Device> dev = opened.take();
        REQUIRE(dev->setSetting("relay", "relay.example.org").ok());

        CHECK(dev->connect().code == ErrorCode::VerificationFailed);
        const device::DeviceStatus st = dev->status();
        CHECK(st.gateway_state == device::GatewayState::PinMismatchMitm);
        REQUIRE(st.onboarding_steps.size() == 5);
        CHECK(st.onboarding_steps[2].state == device::OnboardingStepState::Failed);
        CHECK(st.onboarding_steps[2].detail == "conflicting v=ap1 service keys in DNS TXT");
    }

    // 4a. Vychozi Device::Options (Zero-TOFU, allow_unverified_tofu == false) pri NotFound i SkippedLocal selze fail-closed!
    {
        test_support::TempDir dir("ap-device-dns-notfound-failclosed");
        device::Device::Options opts;
        opts.directory = dir.str();
        opts.reconnect.enabled = false;
        opts.compat_fetcher = makeCompat(real_key);
        opts.dns_pin_resolver = [](std::string_view) {
            connection::DnsPinLookup dns;
            dns.status = connection::DnsPinStatus::NotFound;
            dns.fqdn = "_ap.relay.example.org";
            return dns;
        };
        auto opened = device::Device::open(std::move(opts));
        REQUIRE(opened.ok());
        std::unique_ptr<device::Device> dev = opened.take();
        REQUIRE(dev->setSetting("relay", "relay.example.org").ok());
        CHECK(dev->connect().code == ErrorCode::VerificationFailed);
        CHECK_FALSE(dev->status().service_pin.has_value());
    }

    // 4b. NotFound s explicitnim allow_unverified_tofu = true (jen loopback testy) -> Warning + "tofu" pri prvnim spojeni
    //     a "stored" pri dalsim spojeni; zastaveni ridiciho spojeni s chybou pred hello -> krok "control_hello" == Failed!
    {
        test_support::TempDir dir("ap-device-dns-notfound-tofu");
        {
            auto pipe = transport::createMemoryLinkPair();
            MemoryControlRelay relay(priv_key, std::move(pipe.second));
            device::Device::Options opts;
            opts.directory = dir.str();
            opts.allow_unverified_tofu = true;
            opts.reconnect.enabled = false;
            opts.compat_fetcher = makeCompat(real_key);
            opts.control_opener = makeOnceMemoryOpener(std::move(pipe.first));
            opts.dns_pin_resolver = [](std::string_view) {
                connection::DnsPinLookup dns;
                dns.status = connection::DnsPinStatus::NotFound;
                dns.fqdn = "_ap.relay.example.org";
                return dns;
            };
            auto opened = device::Device::open(std::move(opts));
            REQUIRE(opened.ok());
            std::unique_ptr<device::Device> dev = opened.take();
            REQUIRE(dev->setSetting("relay", "relay.example.org").ok());
            REQUIRE(dev->connect().ok());
            REQUIRE(dev->waitConnected(5000).ok());
            const device::DeviceStatus st = dev->status();
            CHECK(st.pin_source == "tofu");
            REQUIRE(st.onboarding_steps.size() == 5);
            CHECK(st.onboarding_steps[2].state == device::OnboardingStepState::Warning);
            CHECK(st.onboarding_steps[2].detail == "_ap.relay.example.org: not_found");
            CHECK(st.onboarding_steps[4].state == device::OnboardingStepState::Ok);
        }

        // Druhe otevreni tehoz profilu: pin uz je ulozeny, ale ridici linka hned selze (reconnect vypnuty) ->
        // pin_source == "stored" a control_hello skonci jako Failed.
        {
            device::Device::Options opts;
            opts.directory = dir.str();
            opts.reconnect.enabled = false;
            opts.compat_fetcher = makeCompat(real_key);
            opts.control_opener = [](net::Waker*) {
                transport::LinkOpenResult res;
                res.failure = transport::ConnectFailure::Tcp;
                res.error = makeError(ErrorCode::Io, "connection refused");
                return res;
            };
            opts.dns_pin_resolver = [](std::string_view) {
                connection::DnsPinLookup dns;
                dns.status = connection::DnsPinStatus::Unavailable;
                dns.fqdn = "_ap.relay.example.org";
                return dns;
            };
            auto opened = device::Device::open(std::move(opts));
            REQUIRE(opened.ok());
            std::unique_ptr<device::Device> dev = opened.take();
            REQUIRE(dev->connect().ok());
            CHECK(dev->waitConnected(5000).code == ErrorCode::Io);
            const device::DeviceStatus st = dev->status();
            CHECK(st.pin_source == "stored");
            REQUIRE(st.onboarding_steps.size() == 5);
            CHECK(st.onboarding_steps[2].state == device::OnboardingStepState::Warning);
            CHECK(st.onboarding_steps[2].detail == "_ap.relay.example.org: unavailable");
            CHECK(st.onboarding_steps[4].id == "control_hello");
            CHECK(st.onboarding_steps[4].state == device::OnboardingStepState::Failed);
        }
    }
}

TEST_CASE("device: H-01 sekundarni DNS TXT a M-02 failover na overeny sekundarni relay pri MITM primarniho relay") {
    const io::Json                fixture = ap_test::loadFixture("control-flows.json");
    const crypto::X25519PublicKey prim_pub = ap_test::hexArray<32>(fixture.at("world").at("service_key"));

    const auto mitm_kp = crypto::x25519GenerateKeyPair();
    REQUIRE(mitm_kp.ok());
    const crypto::X25519PublicKey mitm_pub = mitm_kp.value().public_key;

    const auto sec_kp = crypto::x25519GenerateKeyPair();
    REQUIRE(sec_kp.ok());
    const std::vector<uint8_t>    sec_priv(sec_kp.value().private_key.view().begin(),
                                           sec_kp.value().private_key.view().end());
    const crypto::X25519PublicKey sec_pub = sec_kp.value().public_key;

    // 1. Primarni /compat MITM + sekundarni relay bez rucniho klice overeny pres DNS TXT `_ap.backup.example.org`
    //    -> ConnectedSecondary + sticky primary_pin_mismatch == true, podvrzeny klic primaru NENI pripnuty!
    {
        test_support::TempDir dir("ap-device-m02-compat-mitm-sec-dns");
        auto sec_pipe = transport::createMemoryLinkPair();
        MemoryControlRelay sec_relay(sec_priv, std::move(sec_pipe.second));
        std::atomic<int> primary_opens{0};

        device::Device::Options opts;
        opts.directory = dir.str();
        opts.reconnect.enabled = false;
        opts.secondary_relay = transport::RelayEndpoint{"backup.example.org", std::nullopt};
        opts.compat_fetcher = [&](const transport::RelayAddress& addr, std::string_view) -> Result<connection::Compat> {
            connection::Compat c;
            c.compatible = true;
            c.relay_version = "0.2.0";
            c.minimum_client_version = "0.1.0";
            c.service_key = (addr.host == "backup.example.org") ? sec_pub : mitm_pub;
            return c;
        };
        opts.dns_pin_resolver = [&](std::string_view host) {
            connection::DnsPinLookup dns;
            dns.status = connection::DnsPinStatus::Found;
            dns.fqdn = "_ap." + std::string(host);
            dns.service_key = (host == "backup.example.org") ? sec_pub : prim_pub;
            dns.dnssec_authenticated = true;
            dns.source = "custom";
            return dns;
        };
        opts.control_opener = [&](net::Waker*) {
            primary_opens.fetch_add(1);
            transport::LinkOpenResult res;
            res.failure = transport::ConnectFailure::Tcp;
            res.error = makeError(ErrorCode::Io, "untrusted primary must not be opened");
            return res;
        };
        opts.secondary_control_opener = makeOnceMemoryOpener(std::move(sec_pipe.first));

        auto opened = device::Device::open(std::move(opts));
        REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
        std::unique_ptr<device::Device> dev = opened.take();
        REQUIRE(dev->setSetting("relay", "primary.example.org").ok());

        REQUIRE_MESSAGE(dev->connect().ok(), "connect should fail over to DNS-verified secondary");
        REQUIRE_MESSAGE(dev->waitConnected(5000).ok(), "hello on secondary should succeed");

        const device::DeviceStatus st = dev->status();
        CHECK(st.gateway_state == device::GatewayState::ConnectedSecondary);
        CHECK(st.active_relay == transport::RelayRole::Secondary);
        CHECK(st.primary_pin_mismatch);
        CHECK(st.pin_source == "dns_txt_dnssec");
        CHECK_FALSE(st.service_pin.has_value());
        CHECK(primary_opens.load() == 0);
        dev->disconnect();
    }

    // 2. Primarni WSS Noise handshake MITM (/compat vratil legitimni prim_pub, ale WSS spojeni drzi utocnik s mitm_priv)
    //    + overeny sekundarni relay (pres DNS TXT `_ap.backup.example.org`, nulovy service_key) ->
    //    okamzity failover bez cekani na 3 pokusy, ConnectedSecondary + sticky primary_pin_mismatch == true,
    //    a primarni relay se uz nikdy znovu nesonduje!
    {
        test_support::TempDir dir("ap-device-m02-wss-mitm-sec-dns");
        auto prim_pipe = transport::createMemoryLinkPair();
        auto sec_pipe = transport::createMemoryLinkPair();
        ForgedHandshakeMitmRelay mitm_primary(std::move(prim_pipe.second));
        MemoryControlRelay       valid_secondary(sec_priv, std::move(sec_pipe.second));
        std::atomic<int>         primary_opens{0};

        device::Device::Options opts;
        opts.directory = dir.str();
        opts.primary_service_key_pin = prim_pub;
        opts.secondary_relay = transport::RelayEndpoint{"backup.example.org", crypto::X25519PublicKey{}};
        opts.failover.failover_after_failures = 5;
        opts.failover.primary_probe_ms = 40;
        opts.reconnect.enabled = true;
        opts.reconnect.first_delay_ms = 20;
        opts.reconnect.max_delay_ms = 50;
        opts.compat_fetcher = [&](const transport::RelayAddress& addr, std::string_view) -> Result<connection::Compat> {
            connection::Compat c;
            c.compatible = true;
            c.relay_version = "0.2.0";
            c.minimum_client_version = "0.1.0";
            c.service_key = (addr.host == "backup.example.org") ? sec_pub : prim_pub;
            return c;
        };
        opts.dns_pin_resolver = [&](std::string_view host) {
            connection::DnsPinLookup dns;
            dns.status = connection::DnsPinStatus::Found;
            dns.fqdn = "_ap." + std::string(host);
            dns.service_key = (host == "backup.example.org") ? sec_pub : prim_pub;
            dns.dnssec_authenticated = false;
            dns.source = "custom";
            return dns;
        };
        auto once_primary = makeOnceMemoryOpener(std::move(prim_pipe.first));
        opts.control_opener = [&](net::Waker* w) {
            primary_opens.fetch_add(1);
            return once_primary(w);
        };
        opts.secondary_control_opener = makeOnceMemoryOpener(std::move(sec_pipe.first));

        auto opened = device::Device::open(std::move(opts));
        REQUIRE_MESSAGE(opened.ok(), errorText(opened.error()));
        std::unique_ptr<device::Device> dev = opened.take();
        REQUIRE(dev->setSetting("relay", "primary.example.org").ok());

        REQUIRE(dev->connect().ok());
        const Status wait_sec = dev->waitConnected(5000);
        REQUIRE_MESSAGE(wait_sec.ok(), "WSS MITM on primary must fail over to verified secondary: " << errorText(wait_sec));

        // Pockame dele nez primary_probe_ms (40 ms), abychom overili, ze nedubluje sondu na neduveryhodny primar.
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        const device::DeviceStatus st = dev->status();
        CHECK(st.gateway_state == device::GatewayState::ConnectedSecondary);
        CHECK(st.active_relay == transport::RelayRole::Secondary);
        CHECK(st.primary_pin_mismatch);
        CHECK(primary_opens.load() == 1);
        dev->disconnect();
    }

    // 3. Primar nedostupny + sekundar bez rucniho klice a BEZ DNS TXT -> fail-closed VerificationFailed!
    {
        test_support::TempDir dir("ap-device-h01-sec-missing-dns");
        device::Device::Options opts;
        opts.directory = dir.str();
        opts.primary_service_key_pin = prim_pub;
        opts.secondary_relay = transport::RelayEndpoint{"backup.example.org", std::nullopt};
        opts.compat_fetcher = [&](const transport::RelayAddress& addr, std::string_view) -> Result<connection::Compat> {
            if (addr.host == "primary.example.org") return makeError(ErrorCode::Io, "primary unreachable");
            connection::Compat c;
            c.compatible = true;
            c.relay_version = "0.2.0";
            c.minimum_client_version = "0.1.0";
            c.service_key = sec_pub;
            return c;
        };
        opts.dns_pin_resolver = [](std::string_view host) {
            connection::DnsPinLookup dns;
            dns.status = connection::DnsPinStatus::NotFound;
            dns.fqdn = "_ap." + std::string(host);
            return dns;
        };
        auto opened = device::Device::open(std::move(opts));
        REQUIRE(opened.ok());
        std::unique_ptr<device::Device> dev = opened.take();
        REQUIRE(dev->setSetting("relay", "primary.example.org").ok());
        CHECK(dev->connect().code == ErrorCode::VerificationFailed);
    }

    // 4. Primarni MITM + sekundarni MITM -> fail-closed PinMismatchMitm bez nekonecneho opakovani.
    {
        test_support::TempDir dir("ap-device-m02-both-mitm");
        auto prim_pipe = transport::createMemoryLinkPair();
        auto sec_pipe = transport::createMemoryLinkPair();
        ForgedHandshakeMitmRelay mitm_primary(std::move(prim_pipe.second));
        ForgedHandshakeMitmRelay mitm_secondary(std::move(sec_pipe.second));

        device::Device::Options opts;
        opts.directory = dir.str();
        opts.primary_service_key_pin = prim_pub;
        opts.secondary_relay = transport::RelayEndpoint{"backup.example.org", sec_pub};
        opts.reconnect.enabled = true;
        opts.reconnect.first_delay_ms = 20;
        opts.reconnect.max_delay_ms = 50;
        opts.compat_fetcher = [&](const transport::RelayAddress& addr, std::string_view) -> Result<connection::Compat> {
            connection::Compat c;
            c.compatible = true;
            c.relay_version = "0.2.0";
            c.minimum_client_version = "0.1.0";
            c.service_key = (addr.host == "backup.example.org") ? sec_pub : prim_pub;
            return c;
        };
        opts.control_opener = makeOnceMemoryOpener(std::move(prim_pipe.first));
        opts.secondary_control_opener = makeOnceMemoryOpener(std::move(sec_pipe.first));

        auto opened = device::Device::open(std::move(opts));
        REQUIRE(opened.ok());
        std::unique_ptr<device::Device> dev = opened.take();
        REQUIRE(dev->setSetting("relay", "primary.example.org").ok());
        REQUIRE(dev->connect().ok());
        CHECK(dev->waitConnected(5000).code == ErrorCode::Io);
        CHECK(dev->status().gateway_state == device::GatewayState::PinMismatchMitm);
        CHECK(dev->status().primary_pin_mismatch);
    }
}

namespace {

// V pameti bezici mini-relay pro vice zarizeni (registrace, parovani, relace, meziuctovy chat i notifikace).
class MemoryRelayHub {
public:
    explicit MemoryRelayHub(std::vector<uint8_t> service_private_key, crypto::X25519PublicKey service_public_key)
        : service_private_key_(std::move(service_private_key)), service_public_key_(service_public_key) {}

    ~MemoryRelayHub() {
        stop_.store(true);
        std::vector<std::shared_ptr<Conn>> conns;
        std::vector<std::shared_ptr<LegWorker>> legs;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            conns = conns_;
            legs = leg_workers_;
            for (auto& [tok, link] : waiting_legs_) {
                if (link) link->close();
            }
            waiting_legs_.clear();
        }
        for (const auto& c : conns) {
            c->stop.store(true);
            if (c->link) c->link->wake();
        }
        for (const auto& c : conns) {
            if (c->thread.joinable()) c->thread.join();
        }
        for (const auto& lw : legs) {
            lw->stop.store(true);
            if (lw->a) lw->a->wake();
            if (lw->b) lw->b->wake();
        }
        for (const auto& lw : legs) {
            if (lw->thread.joinable()) lw->thread.join();
        }
    }

    const crypto::X25519PublicKey& serviceKey() const noexcept { return service_public_key_; }

    std::function<Result<connection::Compat>(const transport::RelayAddress&, std::string_view)> makeCompatFetcher() const {
        const crypto::X25519PublicKey key = service_public_key_;
        return [key](const transport::RelayAddress&, std::string_view) -> Result<connection::Compat> {
            connection::Compat c;
            c.compatible = true;
            c.relay_version = "0.2.0";
            c.minimum_client_version = "0.1.0";
            c.service_key = key;
            return c;
        };
    }

    transport::LinkOpener makeControlOpener() {
        return [this](net::Waker*) {
            transport::LinkOpenResult res;
            if (stop_.load()) {
                res.failure = transport::ConnectFailure::Tcp;
                res.error = makeError(ErrorCode::Io, "hub stopped");
                return res;
            }
            auto pipe = transport::createMemoryLinkPair();
            auto conn = std::make_shared<Conn>();
            conn->link = std::move(pipe.second);
            control::ControlServer::Config cfg;
            cfg.service_private_key = service_private_key_;
            cfg.node = "1";
            cfg.client_address = "127.0.0.1";
            cfg.cross_account_applications = {"chat"};
            auto created = control::ControlServer::create(cfg, transport::systemNowMs());
            if (!created.ok()) {
                res.failure = transport::ConnectFailure::Tcp;
                res.error = created.error();
                return res;
            }
            conn->server = created.take();
            {
                const std::lock_guard<std::mutex> lock(mutex_);
                conns_.push_back(conn);
            }
            conn->thread = std::thread([this, conn] { runControl(conn); });
            res.link = std::move(pipe.first);
            return res;
        };
    }

    std::function<transport::LinkOpener(const std::string&)> makeLegOpener() {
        return [this](const std::string&) -> transport::LinkOpener {
            return [this](net::Waker*) {
                transport::LinkOpenResult res;
                if (stop_.load()) {
                    res.failure = transport::ConnectFailure::Tcp;
                    res.error = makeError(ErrorCode::Io, "hub stopped");
                    return res;
                }
                auto pipe = transport::createMemoryLinkPair();
                auto lw = std::make_shared<LegWorker>();
                lw->a = std::move(pipe.second);
                {
                    const std::lock_guard<std::mutex> lock(mutex_);
                    leg_workers_.push_back(lw);
                }
                lw->thread = std::thread([this, lw] { runLegAccept(lw); });
                res.link = std::move(pipe.first);
                return res;
            };
        };
    }

    // Neautentizovane odhlaseni / bye("revoked") ze strany kompromitovaneho relay (pro M-03).
    void spoofUnauthenticatedRevoke(const control::DeviceId& device_id) {
        const std::lock_guard<std::mutex> lock(mutex_);
        spoofed_unregistered_.insert(device_id);
        auto it = active_.find(device_id);
        if (it != active_.end()) {
            if (auto conn = it->second.lock()) {
                conn->pending_bye_revoked.store(true);
                conn->link->wake();
            }
        }
    }

    // Vlozi davku notifikaci do aktivniho spojeni daneho zarizeni (pro M-04).
    void enqueueNotifications(const control::DeviceId& device_id, std::vector<control::Notification> batch) {
        const std::lock_guard<std::mutex> lock(mutex_);
        auto it = active_.find(device_id);
        if (it == active_.end()) return;
        if (auto conn = it->second.lock()) {
            {
                const std::lock_guard<std::mutex> qlock(conn->notif_mutex);
                for (auto& n : batch) conn->notifications.push_back(std::move(n));
            }
            conn->link->wake();
        }
    }

private:
    struct Conn {
        std::unique_ptr<transport::Link>        link;
        std::unique_ptr<control::ControlServer> server;
        std::atomic<bool>                       stop{false};
        std::atomic<bool>                       pending_bye_revoked{false};
        std::mutex                              notif_mutex;
        std::vector<control::Notification>      notifications;
        std::thread                             thread;
    };

    struct LegWorker {
        std::unique_ptr<transport::Link> a;
        std::unique_ptr<transport::Link> b;
        std::atomic<bool>                stop{false};
        std::thread                      thread;
    };

    struct PairingEntry {
        std::string               email;
        std::string               user_id;
        control::DeviceAddPending pending;
        std::weak_ptr<Conn>       requester;
    };

    control::Id16 nextId16Locked() {
        ++seq_;
        control::Id16 id{};
        for (int i = 0; i < 8; ++i) id[static_cast<size_t>(i)] = static_cast<uint8_t>((seq_ >> (i * 8)) & 0xFF);
        id[15] = 0xA5;
        return id;
    }

    control::SessionToken nextTokenLocked() {
        ++seq_;
        control::SessionToken tok{};
        for (int i = 0; i < 8; ++i) tok[static_cast<size_t>(i)] = static_cast<uint8_t>((seq_ >> (i * 8)) & 0xFF);
        tok[31] = 0x5A;
        return tok;
    }

    std::string nextUserIdLocked() {
        ++user_seq_;
        char buf[36];
        std::snprintf(buf, sizeof(buf), "u_%032llx", static_cast<unsigned long long>(user_seq_));
        return std::string(buf);
    }

    void updateAccountMembershipLocked(const std::string& user_id, const std::vector<uint8_t>& signed_list) {
        const auto decoded = identity::decodeSignedDeviceList(signed_list);
        if (!decoded.ok()) return;
        const auto parsed = identity::parseDeviceList(decoded.value().list_bytes);
        if (!parsed.ok()) return;
        for (auto it = device_user_.begin(); it != device_user_.end();) {
            if (it->second == user_id) it = device_user_.erase(it);
            else ++it;
        }
        for (const auto& entry : parsed.value().devices) {
            device_user_[entry.device_id] = user_id;
        }
    }

    void broadcastOnlineStatusesLocked(const std::string& user_id) {
        if (user_id.empty()) return;
        control::DevicesStatus ds;
        for (const auto& [dev_id, uid] : device_user_) {
            if (uid != user_id) continue;
            control::DeviceStatus st;
            st.device_id = dev_id;
            auto ait = active_.find(dev_id);
            st.online = (ait != active_.end() && !ait->second.expired());
            st.device_info.device_name = "peer";
            st.device_info.os_account = "test";
            st.device_info.os_version = "1.0";
            st.device_info.ap_version = "0.2.0";
            ds.devices.push_back(std::move(st));
        }
        if (ds.devices.empty()) return;
        for (const auto& [dev_id, uid] : device_user_) {
            if (uid != user_id) continue;
            auto ait = active_.find(dev_id);
            if (ait == active_.end()) continue;
            if (auto peer_conn = ait->second.lock()) {
                const std::lock_guard<std::mutex> qlock(peer_conn->notif_mutex);
                peer_conn->notifications.push_back(ds);
                peer_conn->link->wake();
            }
        }
    }

    void runControl(const std::shared_ptr<Conn>& conn) {
        std::map<control::Id16, std::string> reg_emails;
        while (!stop_.load() && !conn->stop.load()) {
            if (conn->pending_bye_revoked.exchange(false)) {
                conn->server->close(control::ByeReason::Revoked, transport::systemNowMs());
            }
            {
                std::vector<control::Notification> pending_notifs;
                {
                    const std::lock_guard<std::mutex> qlock(conn->notif_mutex);
                    pending_notifs.swap(conn->notifications);
                }
                const uint64_t now = transport::systemNowMs();
                for (const auto& n : pending_notifs) {
                    (void)conn->server->offerNotification(n, now);
                }
            }
            const std::vector<uint8_t> initial_out = conn->server->takeOutput();
            if (!initial_out.empty()) (void)conn->link->send(initial_out);
            if (conn->server->isClosed()) {
                conn->link->close();
                break;
            }

            const transport::LinkEvent ev = conn->link->poll(20);
            if (ev.kind == transport::LinkEvent::Kind::Closed) break;
            const uint64_t now = transport::systemNowMs();
            const uint64_t now_s = now / 1000;
            if (ev.kind == transport::LinkEvent::Kind::Message) {
                (void)conn->server->receive(ev.message, now);
            }

            for (const control::ServerCommand& cmd : conn->server->takeCommands()) {
                if (!cmd.awaits_result) continue;
                control::CommandResult res;
                res.status = control::CommandStatus::Ok;
                std::vector<control::Notification> local_notifs;

                {
                    const std::lock_guard<std::mutex> lock(mutex_);
                    const control::DeviceId caller_id = conn->server->deviceId();
                    std::visit(
                        [&](const auto& body) {
                            using T = std::decay_t<decltype(body)>;
                            if constexpr (std::is_same_v<T, control::LookupDevice>) {
                                control::RealmPolicy policy;
                                policy.cross_account_applications = {"chat"};
                                res.realm_policy = policy;
                                if (spoofed_unregistered_.count(caller_id) == 0) {
                                    const auto uit = device_user_.find(caller_id);
                                    if (uit != device_user_.end()) {
                                        const auto ait = accounts_.find(uit->second);
                                        if (ait != accounts_.end()) res.account = ait->second;
                                    }
                                }
                            } else if constexpr (std::is_same_v<T, control::SessionReady>) {
                                active_[caller_id] = conn;
                                broadcastOnlineStatusesLocked(body.user_id);
                            } else if constexpr (std::is_same_v<T, control::StartRegistration>) {
                                res.id = nextId16Locked();
                                res.registration_code = "4242";
                                res.expires_at = now_s + 600;
                                reg_emails[res.id] = body.email;
                                local_notifs.push_back(control::RegisterEmailConfirmed{res.id, now_s + 600});
                            } else if constexpr (std::is_same_v<T, control::VerifyRegistrationCode>) {
                                res.user_id = nextUserIdLocked();
                                res.email = reg_emails[body.registration_id];
                                res.expires_at = now_s + 600;
                                user_emails_[res.user_id] = res.email;
                            } else if constexpr (std::is_same_v<T, control::CreateAccount>) {
                                control::ServerAccount acc;
                                acc.user_id = body.user_id;
                                acc.user_public_key = body.user_public_key;
                                acc.signed_device_list = body.signed_device_list;
                                accounts_[body.user_id] = acc;
                                const auto eit = user_emails_.find(body.user_id);
                                if (eit != user_emails_.end()) email_to_user_[eit->second] = body.user_id;
                                updateAccountMembershipLocked(body.user_id, body.signed_device_list);
                            } else if constexpr (std::is_same_v<T, control::StartDeviceAdd>) {
                                const control::Id16 pid = nextId16Locked();
                                res.id = pid;
                                res.expires_at = now_s + 600;
                                PairingEntry pe;
                                pe.email = body.email;
                                pe.requester = conn;
                                pe.pending.pairing_id = pid;
                                pe.pending.device_name = body.device_name;
                                pe.pending.device_class = body.device_class;
                                pe.pending.signing_key = body.signing_key;
                                pe.pending.key_agreement_key = body.key_agreement_key;
                                pe.pending.key_agreement_signature = body.key_agreement_signature;
                                pe.pending.requested_at = now_s;
                                pe.pending.expires_at = now_s + 600;
                                pe.pending.client_address = "127.0.0.1";
                                pairings_[pid] = std::move(pe);
                            } else if constexpr (std::is_same_v<T, control::VerifyDeviceAddCode>) {
                                auto pit = pairings_.find(body.pairing_id);
                                if (pit == pairings_.end() || email_to_user_.count(pit->second.email) == 0) {
                                    res.status = control::CommandStatus::NotAllowed;
                                } else {
                                    const std::string uid = email_to_user_[pit->second.email];
                                    const auto& acc = accounts_[uid];
                                    pit->second.user_id = uid;
                                    res.user_id = uid;
                                    res.user_public_key = acc.user_public_key;
                                    res.email = pit->second.email;
                                    for (const auto& [dev_id, owner_uid] : device_user_) {
                                        if (owner_uid != uid) continue;
                                        auto ait = active_.find(dev_id);
                                        if (ait == active_.end()) continue;
                                        if (auto approver = ait->second.lock()) {
                                            const std::lock_guard<std::mutex> qlock(approver->notif_mutex);
                                            approver->notifications.push_back(pit->second.pending);
                                            approver->link->wake();
                                        }
                                    }
                                }
                            } else if constexpr (std::is_same_v<T, control::ApproveDeviceAdd>) {
                                auto& acc = accounts_[body.user_id];
                                acc.signed_device_list = body.signed_device_list;
                                updateAccountMembershipLocked(body.user_id, body.signed_device_list);
                                auto pit = pairings_.find(body.pairing_id);
                                if (pit != pairings_.end()) {
                                    res.email = pit->second.email;
                                    if (auto req_conn = pit->second.requester.lock()) {
                                        control::DeviceAddResult dar;
                                        dar.pairing_id = body.pairing_id;
                                        dar.outcome = control::DeviceAddOutcome::Approved;
                                        dar.device_list = body.signed_device_list;
                                        dar.wrapped_user_key = body.wrapped_user_key;
                                        const std::lock_guard<std::mutex> qlock(req_conn->notif_mutex);
                                        req_conn->notifications.push_back(std::move(dar));
                                        req_conn->link->wake();
                                    }
                                }
                            } else if constexpr (std::is_same_v<T, control::StoreDeviceList>) {
                                accounts_[body.user_id].signed_device_list = body.signed_device_list;
                                const std::vector<control::DeviceId> prev_members = [&] {
                                    std::vector<control::DeviceId> out;
                                    for (const auto& [did, uid] : device_user_) {
                                        if (uid == body.user_id) out.push_back(did);
                                    }
                                    return out;
                                }();
                                updateAccountMembershipLocked(body.user_id, body.signed_device_list);
                                for (const auto& did : prev_members) {
                                    if (did == caller_id) continue;
                                    auto ait = active_.find(did);
                                    if (ait == active_.end()) continue;
                                    if (auto peer_conn = ait->second.lock()) {
                                        const std::lock_guard<std::mutex> qlock(peer_conn->notif_mutex);
                                        peer_conn->notifications.push_back(control::DeviceListUpdate{body.signed_device_list});
                                        peer_conn->link->wake();
                                    }
                                }
                                broadcastOnlineStatusesLocked(body.user_id);
                            } else if constexpr (std::is_same_v<T, control::OpenSession>) {
                                auto tit = active_.find(body.target_device_id);
                                std::shared_ptr<Conn> target_conn = (tit != active_.end()) ? tit->second.lock() : nullptr;
                                if (!target_conn) {
                                    res.status = control::CommandStatus::PeerOffline;
                                } else {
                                    const control::Id16 sid = nextId16Locked();
                                    const control::SessionToken caller_tok = nextTokenLocked();
                                    const control::SessionToken target_tok = nextTokenLocked();
                                    leg_peer_token_[caller_tok] = target_tok;
                                    leg_peer_token_[target_tok] = caller_tok;
                                    res.id = sid;
                                    res.session_token = caller_tok;
                                    res.leg_node = "1";
                                    control::IncomingSession inc;
                                    inc.session_id = sid;
                                    inc.from_device_id = caller_id;
                                    inc.application = body.application;
                                    inc.session_token = target_tok;
                                    inc.leg_node = "1";
                                    const std::lock_guard<std::mutex> qlock(target_conn->notif_mutex);
                                    target_conn->notifications.push_back(std::move(inc));
                                    target_conn->link->wake();
                                }
                            } else {
                                // Ostatni prikazy (ContactRemoveCmd apod.) -> vychozi Ok.
                            }
                        },
                        cmd.body);
                }

                if (conn->server->isClosed()) break;
                const Status comp_st = conn->server->complete(cmd.id, res, now);
                if (!comp_st.ok()) {
                    conn->server->close(control::ByeReason::Shutdown, now);
                    break;
                }
                for (const auto& ln : local_notifs) {
                    (void)conn->server->offerNotification(ln, now);
                }
            }

            const std::vector<uint8_t> out = conn->server->takeOutput();
            if (!out.empty()) (void)conn->link->send(out);
            if (conn->server->isClosed()) {
                conn->link->close();
                break;
            }
        }
        const std::lock_guard<std::mutex> lock(mutex_);
        if (conn->server->isAuthenticated()) {
            const auto it = active_.find(conn->server->deviceId());
            if (it != active_.end() && it->second.lock() == conn) active_.erase(it);
        }
    }

    void runLegAccept(const std::shared_ptr<LegWorker>& lw) {
        control::SessionToken my_tok{};
        bool got_token = false;
        while (!stop_.load() && !lw->stop.load() && !got_token) {
            const transport::LinkEvent ev = lw->a->poll(50);
            if (ev.kind == transport::LinkEvent::Kind::Closed) return;
            if (ev.kind == transport::LinkEvent::Kind::Message) {
                if (ev.message.size() != 32) {
                    lw->a->close();
                    return;
                }
                std::copy(ev.message.begin(), ev.message.end(), my_tok.begin());
                got_token = true;
            }
        }
        if (!got_token) return;

        {
            const std::lock_guard<std::mutex> lock(mutex_);
            const auto pit = leg_peer_token_.find(my_tok);
            if (pit == leg_peer_token_.end()) {
                lw->a->close();
                return;
            }
            const control::SessionToken peer_tok = pit->second;
            const auto wit = waiting_legs_.find(peer_tok);
            if (wit == waiting_legs_.end()) {
                waiting_legs_[my_tok] = std::move(lw->a);
                return;
            }
            lw->b = std::move(wit->second);
            waiting_legs_.erase(wit);
            leg_peer_token_.erase(my_tok);
            leg_peer_token_.erase(peer_tok);
        }

        // Prelevani zprav mezi obema nohami relace.
        while (!stop_.load() && !lw->stop.load()) {
            bool activity = false;
            const transport::LinkEvent eva = lw->a->poll(5);
            if (eva.kind == transport::LinkEvent::Kind::Message) {
                activity = true;
                (void)lw->b->send(eva.message);
            } else if (eva.kind == transport::LinkEvent::Kind::Closed) {
                lw->b->close(eva.closed.code);
                return;
            }
            const transport::LinkEvent evb = lw->b->poll(activity ? 0 : 5);
            if (evb.kind == transport::LinkEvent::Kind::Message) {
                (void)lw->a->send(evb.message);
            } else if (evb.kind == transport::LinkEvent::Kind::Closed) {
                lw->a->close(evb.closed.code);
                return;
            }
        }
    }

    std::vector<uint8_t>                                   service_private_key_;
    crypto::X25519PublicKey                                service_public_key_{};
    std::atomic<bool>                                      stop_{false};
    std::mutex                                             mutex_;
    uint64_t                                               seq_ = 0;
    uint64_t                                               user_seq_ = 0;
    std::vector<std::shared_ptr<Conn>>                     conns_;
    std::vector<std::shared_ptr<LegWorker>>                leg_workers_;
    std::map<std::string, control::ServerAccount>          accounts_;
    std::map<std::string, std::string>                     user_emails_;
    std::map<std::string, std::string>                     email_to_user_;
    std::map<control::DeviceId, std::string>               device_user_;
    std::map<control::DeviceId, std::weak_ptr<Conn>>       active_;
    std::set<control::DeviceId>                            spoofed_unregistered_;
    std::map<control::Id16, PairingEntry>                  pairings_;
    std::map<control::SessionToken, control::SessionToken> leg_peer_token_;
    std::map<control::SessionToken, std::unique_ptr<transport::Link>> waiting_legs_;
};

template <typename T>
std::optional<T> waitForDeviceEvent(device::Device& dev, int timeout_ms = 5000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
                              deadline - std::chrono::steady_clock::now())
                              .count();
        for (device::Event& ev : dev.waitEvents(static_cast<int>(std::min<long long>(100, std::max<long long>(1, left))))) {
            if (auto* matched = std::get_if<T>(&ev)) {
                return std::move(*matched);
            }
        }
    }
    return std::nullopt;
}

}  // namespace

TEST_CASE("device: M-03 neautentizovany AccountLost nesmi shodit otevrenou primou P2P relaci; podepsane revoke ji zavre") {
    const io::Json                fixture = ap_test::loadFixture("control-flows.json");
    const std::vector<uint8_t>    priv_key = ap_test::hexBytes(fixture.at("world").at("service_private_key"));
    const crypto::X25519PublicKey pub_key = ap_test::hexArray<32>(fixture.at("world").at("service_key"));
    MemoryRelayHub                hub(priv_key, pub_key);

    test_support::TempDir pc_dir("ap-device-m03-pc");
    test_support::TempDir mac_dir("ap-device-m03-mac");

    auto makeOpts = [&](const std::string& dir) {
        device::Device::Options opts;
        opts.directory = dir;
        opts.primary_service_key_pin = pub_key;
        opts.allow_loopback_direct = true;
        opts.client_role_applications = {"aptest"};
        opts.reconnect.enabled = true;
        opts.reconnect.first_delay_ms = 30;
        opts.reconnect.max_delay_ms = 100;
        opts.compat_fetcher = hub.makeCompatFetcher();
        opts.control_opener = hub.makeControlOpener();
        opts.leg_opener = hub.makeLegOpener();
        return opts;
    };

    auto pc_open = device::Device::open(makeOpts(pc_dir.str()));
    auto mac_open = device::Device::open(makeOpts(mac_dir.str()));
    REQUIRE_MESSAGE(pc_open.ok(), errorText(pc_open.error()));
    REQUIRE_MESSAGE(mac_open.ok(), errorText(mac_open.error()));
    std::unique_ptr<device::Device> pc = pc_open.take();
    std::unique_ptr<device::Device> mac = mac_open.take();

    REQUIRE(pc->setSetting("name", "PC").ok());
    REQUIRE(pc->setSetting("relay", "127.0.0.1:4443").ok());
    REQUIRE(mac->setSetting("name", "Mac").ok());
    REQUIRE(mac->setSetting("relay", "127.0.0.1:4443").ok());

    REQUIRE(pc->connect().ok());
    REQUIRE(mac->connect().ok());
    REQUIRE(pc->waitConnected(5000).ok());
    REQUIRE(mac->waitConnected(5000).ok());

    // 1. Registrace PC a pridani Macu do stejneho uctu.
    REQUIRE(pc->registerAccount("alice@example.test").ok());
    REQUIRE(waitForDeviceEvent<device::RegistrationEmailConfirmed>(*pc).has_value());
    REQUIRE(pc->completeRegistration("123456").ok());
    REQUIRE(waitForDeviceEvent<device::RegistrationCompleted>(*pc).has_value());

    REQUIRE(mac->requestDeviceAdd("alice@example.test").ok());
    REQUIRE(waitForDeviceEvent<device::DeviceAddStarted>(*mac).has_value());
    REQUIRE(mac->confirmDeviceAdd("123456").ok());
    REQUIRE(waitForDeviceEvent<device::PairingCodeReady>(*mac).has_value());
    REQUIRE(mac->confirmPairingCode().ok());

    const auto req = waitForDeviceEvent<device::DeviceAddRequested>(*pc);
    REQUIRE(req.has_value());
    REQUIRE(pc->approveDeviceAdd(req->pairing_id).ok());
    REQUIRE(waitForDeviceEvent<device::DeviceAddCompleted>(*mac).has_value());

    // Pockame, az Mac dokonci po-parovaci reconnect + hello jako registrovany clen uctu.
    const auto mac_connected_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < mac_connected_deadline) {
        const auto st = mac->status();
        if (st.connected && st.registration == profile::RegistrationState::Registered) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
    REQUIRE(mac->status().connected);

    // 2. Navazani prime P2P relace (UDP+KCP pres 127.0.0.1) mezi PC a Macem.
    const control::DeviceId mac_id = mac->status().device_id;
    auto pc_sess_res = pc->connectTo(mac_id, "aptest", 8000);
    REQUIRE_MESSAGE(pc_sess_res.ok(), errorText(pc_sess_res.error()));
    std::unique_ptr<device::Session> pc_sess = pc_sess_res.take();

    const auto inc = waitForDeviceEvent<device::IncomingSession>(*mac);
    REQUIRE(inc.has_value());
    auto mac_sess_res = mac->acceptIncoming(inc->session_id);
    REQUIRE_MESSAGE(mac_sess_res.ok(), errorText(mac_sess_res.error()));
    std::unique_ptr<device::Session> mac_sess = mac_sess_res.take();

    REQUIRE_MESSAGE(pc_sess->waitOpen(8000).ok(), "PC direct session waitOpen failed");
    REQUIRE_MESSAGE(mac_sess->waitOpen(8000).ok(), "Mac direct session waitOpen failed");

    const std::vector<uint8_t> ping = {'p', '2', 'p', '-', '1'};
    REQUIRE(pc_sess->send(ping).ok());
    const device::Session::Received got1 = mac_sess->receive(5000);
    CHECK_FALSE(got1.closed);
    CHECK(got1.data == ping);
    CHECK(pc_sess->path().rfind("direct 127.0.0.1:", 0) == 0);
    CHECK(mac_sess->path().rfind("direct 127.0.0.1:", 0) == 0);

    // 3. Kompromitovany relay posle Macu neautentizovane `bye("revoked")` a pri dalsim hello tvrdi `unregistered`.
    hub.spoofUnauthenticatedRevoke(mac_id);
    REQUIRE(waitForDeviceEvent<device::AccountLost>(*mac, 5000).has_value());
    CHECK(mac->status().registration == profile::RegistrationState::Lost);

    // M-03: Jiz otevrena autentizovana prima P2P relace MUSI zustat otevrena a prenaset data obema smery!
    const std::vector<uint8_t> msg_after_spoof = {'s', 't', 'i', 'l', 'l', '-', 'a', 'l', 'i', 'v', 'e'};
    REQUIRE(mac_sess->send(msg_after_spoof).ok());
    const device::Session::Received got2 = pc_sess->receive(5000);
    CHECK_FALSE(got2.closed);
    CHECK(got2.data == msg_after_spoof);

    const std::vector<uint8_t> reply_after_spoof = {'a', 'c', 'k', '-', 'p', '2', 'p'};
    REQUIRE(pc_sess->send(reply_after_spoof).ok());
    const device::Session::Received got3 = mac_sess->receive(5000);
    CHECK_FALSE(got3.closed);
    CHECK(got3.data == reply_after_spoof);

    // 4. Skutecne kryptograficky podepsane odvolani Macu na PC (`pc->revoke(mac_id)`) relaci okamzite ukonci!
    REQUIRE(pc->revoke(mac_id).ok());
    const device::Session::Received pc_closed = pc_sess->receive(5000);
    CHECK(pc_closed.closed);
    const device::Session::Received mac_closed = mac_sess->receive(5000);
    CHECK(mac_closed.closed);
}

TEST_CASE("device: L-01 okamzite uzavreni meziuctove relace pri setContactPeers a removeContact") {
    const io::Json                fixture = ap_test::loadFixture("control-flows.json");
    const std::vector<uint8_t>    priv_key = ap_test::hexBytes(fixture.at("world").at("service_private_key"));
    const crypto::X25519PublicKey pub_key = ap_test::hexArray<32>(fixture.at("world").at("service_key"));
    MemoryRelayHub                hub(priv_key, pub_key);

    test_support::TempDir alice_dir("ap-device-l01-alice");
    test_support::TempDir bob_dir("ap-device-l01-bob");

    auto makeKeyStore = [] {
        auto keys = crypto::SoftwareDeviceKeys::generate();
        REQUIRE(keys.ok());
        return std::shared_ptr<crypto::SoftwareDeviceKeys>(keys.take().release());
    };
    const auto alice_keys = makeKeyStore();
    const auto bob_keys = makeKeyStore();

    auto makeOpts = [&](const std::string& dir, std::shared_ptr<crypto::DeviceKeys> keys) {
        device::Device::Options opts;
        opts.directory = dir;
        opts.device_keys = std::move(keys);
        opts.primary_service_key_pin = pub_key;
        opts.client_role_applications = {"chat"};
        opts.contact_applications = {"chat"};
        opts.reconnect.enabled = false;
        opts.compat_fetcher = hub.makeCompatFetcher();
        opts.control_opener = hub.makeControlOpener();
        opts.leg_opener = hub.makeLegOpener();
        return opts;
    };

    auto alice_open = device::Device::open(makeOpts(alice_dir.str(), alice_keys));
    auto bob_open = device::Device::open(makeOpts(bob_dir.str(), bob_keys));
    REQUIRE(alice_open.ok());
    REQUIRE(bob_open.ok());
    std::unique_ptr<device::Device> alice = alice_open.take();
    std::unique_ptr<device::Device> bob = bob_open.take();

    REQUIRE(alice->setSetting("relay", "relay.example.org").ok());
    REQUIRE(bob->setSetting("relay", "relay.example.org").ok());
    REQUIRE(alice->connect().ok());
    REQUIRE(bob->connect().ok());
    REQUIRE(alice->waitConnected(5000).ok());
    REQUIRE(bob->waitConnected(5000).ok());

    REQUIRE(alice->registerAccount("alice@example.test").ok());
    REQUIRE(waitForDeviceEvent<device::RegistrationEmailConfirmed>(*alice).has_value());
    REQUIRE(alice->completeRegistration("123456").ok());
    const auto alice_reg = waitForDeviceEvent<device::RegistrationCompleted>(*alice);
    REQUIRE(alice_reg.has_value());

    REQUIRE(bob->registerAccount("bob@example.test").ok());
    REQUIRE(waitForDeviceEvent<device::RegistrationEmailConfirmed>(*bob).has_value());
    REQUIRE(bob->completeRegistration("123456").ok());
    const auto bob_reg = waitForDeviceEvent<device::RegistrationCompleted>(*bob);
    REQUIRE(bob_reg.has_value());

    device::ContactPeer bob_peer;
    bob_peer.device_id = bob->status().device_id;
    bob_peer.signing_public_key = bob_keys->signingPublicKey();
    bob_peer.user_fp = bob_reg->safety_code;
    bob_peer.user_id = bob_reg->user_id;

    device::ContactPeer alice_peer;
    alice_peer.device_id = alice->status().device_id;
    alice_peer.signing_public_key = alice_keys->signingPublicKey();
    alice_peer.user_fp = alice_reg->safety_code;
    alice_peer.user_id = alice_reg->user_id;

    alice->setContactPeers({bob_peer});
    bob->setContactPeers({alice_peer});

    auto openChatSession = [&]() -> std::pair<std::unique_ptr<device::Session>, std::unique_ptr<device::Session>> {
        auto a_res = alice->connectTo(bob_peer.device_id, "chat", 5000);
        REQUIRE_MESSAGE(a_res.ok(), errorText(a_res.error()));
        const auto inc = waitForDeviceEvent<device::IncomingSession>(*bob);
        REQUIRE(inc.has_value());
        auto b_res = bob->acceptIncoming(inc->session_id);
        REQUIRE_MESSAGE(b_res.ok(), errorText(b_res.error()));
        REQUIRE(a_res.value()->waitOpen(5000).ok());
        REQUIRE(b_res.value()->waitOpen(5000).ok());
        return {a_res.take(), b_res.take()};
    };

    // 1. Odebrani kontaktu pres setContactPeers({}) okamzite zavre otevrenou relaci!
    {
        auto [a_sess, b_sess] = openChatSession();
        const std::vector<uint8_t> hi = {'h', 'i'};
        REQUIRE(a_sess->send(hi).ok());
        CHECK(b_sess->receive(3000).data == hi);

        alice->setContactPeers({});
        CHECK(a_sess->receive(3000).closed);
        CHECK(b_sess->receive(3000).closed);
    }

    // 2. Odebrani kontaktu pres removeContact(bob_user_id) rovnez okamzite zavre otevrenou relaci!
    alice->setContactPeers({bob_peer});
    {
        auto [a_sess, b_sess] = openChatSession();
        REQUIRE(alice->removeContact(bob_reg->user_id).ok());
        CHECK(a_sess->receive(3000).closed);
        CHECK(b_sess->receive(3000).closed);
        CHECK(alice->contactPeers().empty());
    }
}

TEST_CASE("device: M-04 omezene fronty udalosti / prichozich relaci / zadosti a limit pracovnich vlaken RouteShare") {
    const io::Json                fixture = ap_test::loadFixture("control-flows.json");
    const std::vector<uint8_t>    priv_key = ap_test::hexBytes(fixture.at("world").at("service_private_key"));
    const crypto::X25519PublicKey pub_key = ap_test::hexArray<32>(fixture.at("world").at("service_key"));
    MemoryRelayHub                hub(priv_key, pub_key);

    test_support::TempDir dir("ap-device-m04-bounds");
    device::Device::Options opts;
    opts.directory = dir.str();
    opts.primary_service_key_pin = pub_key;
    opts.client_role_applications = {"chat", "route"};
    opts.contact_applications = {"chat"};
    opts.reconnect.enabled = false;
    opts.compat_fetcher = hub.makeCompatFetcher();
    opts.control_opener = hub.makeControlOpener();
    opts.leg_opener = hub.makeLegOpener();

    auto opened = device::Device::open(std::move(opts));
    REQUIRE(opened.ok());
    std::unique_ptr<device::Device> dev = opened.take();
    REQUIRE(dev->setSetting("relay", "relay.example.org").ok());
    REQUIRE(dev->connect().ok());
    REQUIRE(dev->waitConnected(5000).ok());

    REQUIRE(dev->registerAccount("flood@example.test").ok());
    REQUIRE(waitForDeviceEvent<device::RegistrationEmailConfirmed>(*dev).has_value());
    REQUIRE(dev->completeRegistration("123456").ok());
    REQUIRE(waitForDeviceEvent<device::RegistrationCompleted>(*dev).has_value());
    (void)dev->waitEvents(0);

    const control::DeviceId self_id = dev->status().device_id;

    // Vygenerujeme platny par klicu pro povoleny kontakt (pro IncomingSession) a pro synteticke DeviceAddPending.
    const auto cand_keys = crypto::SoftwareDeviceKeys::generate();
    REQUIRE(cand_keys.ok());
    const auto cand_dev_id = secure::deviceIdOf(cand_keys.value()->signingPublicKey());
    REQUIRE(cand_dev_id.ok());
    const auto ka_sig = secure::signKeyAgreementKey(*cand_keys.value());
    REQUIRE(ka_sig.ok());

    device::ContactPeer allowed_peer;
    allowed_peer.device_id = cand_dev_id.value();
    allowed_peer.signing_public_key = cand_keys.value()->signingPublicKey();
    allowed_peer.user_fp.fill(0x77);
    dev->setContactPeers({allowed_peer});

    // 1. Zaplava notifikaci od relay bez volani waitEvents():
    //    - 5 000 DevicesStatus s cizimi device_id (nesmi nafouknout mapu statuses),
    //    - 500 IncomingSession (nesmi presahnout 128),
    //    - 200 DeviceAddPending (nesmi presahnout 64),
    //    - celkem 5 700 udalosti (fronta Device::events nesmi presahnout 4 096).
    std::vector<control::Notification> flood;
    flood.reserve(5700);
    const uint64_t now_s = transport::systemNowMs() / 1000;
    for (uint32_t i = 0; i < 5000; ++i) {
        control::DeviceStatus bogus;
        bogus.device_id[0] = 0xFE;
        bogus.device_id[1] = static_cast<uint8_t>((i >> 8) & 0xFF);
        bogus.device_id[2] = static_cast<uint8_t>(i & 0xFF);
        bogus.online = true;
        bogus.device_info.device_name = "bogus";
        bogus.device_info.os_account = "u";
        bogus.device_info.os_version = "1";
        bogus.device_info.ap_version = "0.2.0";
        flood.push_back(control::DevicesStatus{{std::move(bogus)}});
    }
    for (uint32_t i = 0; i < 500; ++i) {
        control::IncomingSession inc;
        inc.session_id[0] = 0x11;
        inc.session_id[1] = static_cast<uint8_t>((i >> 8) & 0xFF);
        inc.session_id[2] = static_cast<uint8_t>(i & 0xFF);
        inc.from_device_id = allowed_peer.device_id;
        inc.application = "chat";
        inc.session_token[0] = 0x22;
        inc.leg_node = "1";
        flood.push_back(std::move(inc));
    }
    for (uint32_t i = 0; i < 200; ++i) {
        control::DeviceAddPending dap;
        dap.pairing_id[0] = 0x33;
        dap.pairing_id[1] = static_cast<uint8_t>(i & 0xFF);
        dap.device_name = "Cand";
        dap.device_class = control::DeviceClass::Computer;
        dap.signing_key = cand_keys.value()->signingPublicKey();
        dap.key_agreement_key = cand_keys.value()->keyAgreementPublicKey();
        dap.key_agreement_signature = ka_sig.value();
        dap.requested_at = now_s;
        dap.expires_at = now_s + 600;
        dap.client_address = "127.0.0.1";
        flood.push_back(std::move(dap));
    }
    hub.enqueueNotifications(self_id, std::move(flood));

    // Pockame, az Device zpracuje prichozi davku (pendingRequests dosahne stropu 64).
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < deadline && dev->pendingRequests().size() < 64) {
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }

    CHECK(dev->devices().size() == 1);
    CHECK(dev->pendingIncoming().size() == 128);
    CHECK(dev->pendingRequests().size() == 64);
    const std::vector<device::Event> drained = dev->waitEvents(0);
    CHECK(drained.size() <= 4096);
    CHECK(drained.size() >= 128);

    // 2. RouteShare::serve nesmi spustit vic nez 8 soubeznych pracovnich vlaken pri zaplave prichozich relaci.
    const std::vector<device::IncomingSession> pending_inc = dev->pendingIncoming();
    REQUIRE(pending_inc.size() >= 20);
    device::RouteShare route_share(*dev, {});
    std::atomic<int>   active_workers{0};
    std::atomic<int>   peak_workers{0};
    std::mutex         gate_mtx;
    std::condition_variable gate_cv;
    bool               release_workers = false;

    for (size_t i = 0; i < 20; ++i) {
        route_share.serve(pending_inc[i].session_id, [&](device::Session& s, const std::function<bool()>& stopping) {
            const int cur = active_workers.fetch_add(1) + 1;
            int prev = peak_workers.load();
            while (cur > prev && !peak_workers.compare_exchange_weak(prev, cur)) {}
            std::unique_lock<std::mutex> lk(gate_mtx);
            gate_cv.wait_for(lk, std::chrono::seconds(5), [&] { return release_workers || stopping(); });
            active_workers.fetch_sub(1);
            s.close();
        });
    }

    // Pockame, az se 8 pracovnich vlaken rozbehne.
    const auto worker_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (std::chrono::steady_clock::now() < worker_deadline && peak_workers.load() < 8) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(peak_workers.load() == 8);
    CHECK(active_workers.load() <= 8);

    {
        const std::lock_guard<std::mutex> lk(gate_mtx);
        release_workers = true;
    }
    gate_cv.notify_all();
    route_share.stop();
    CHECK(active_workers.load() == 0);
}
