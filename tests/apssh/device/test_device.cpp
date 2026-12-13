// @component apssh_device-tests
// @purpose   Test fasady Device bez site: otevreni nad profilem, snimek stavu, nastaveni, zamek profilu mezi dvema objekty, log do souboru profilu a chovani operaci bez spojeni.
// @depends   apssh_device
//
// Cely prubeh dvou zarizeni proti relay (registrace, pridani, relace, odvolani) zkousi test
// balicku Pythonu python/tests/apssh_api/test_device.py nad stejnou fasadou pres C API.
#include <doctest.h>

#include "../../io/io_test_dir.h"

#include <ithaca/apssh/device/device.h>

#include <filesystem>
#include <memory>
#include <string>

using namespace ithaca;
using namespace ithaca::apssh;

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
    test_support::TempDir dir("apssh-device");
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
    test_support::TempDir dir("apssh-device-lock");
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

    test_support::TempDir empty("apssh-device-nocreate");
    device::Device::Options options;
    options.directory = empty.str();
    options.create = false;
    const Result<std::unique_ptr<device::Device>> missing = device::Device::open(options);
    REQUIRE_FALSE(missing.ok());
    CHECK(missing.error().code == ErrorCode::NotFound);
}

TEST_CASE("device: bez spojeni operace selzou hned a nic neblokuje") {
    test_support::TempDir dir("apssh-device-offline");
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
    const Result<std::unique_ptr<device::Session>> session = opened->connectTo(control::DeviceId{}, "apsshtest", 0);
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
    test_support::TempDir dir("apssh-device-log");
    {
        const std::unique_ptr<device::Device> opened = openDevice(dir.str(), true);
        CHECK(opened->setSetting("log.level", "debug").ok());
        CHECK(opened->setSetting("log.level", "loud").code == ErrorCode::InvalidArgument);
    }
    CHECK(std::filesystem::is_regular_file(dir.path / "apssh.log"));
    CHECK(std::filesystem::file_size(dir.path / "apssh.log") > 0);
}

TEST_CASE("device: jmena udalosti a rozpracovanych operaci") {
    CHECK(std::string(device::eventName(device::Event{device::Connected{}})) == "connected");
    CHECK(std::string(device::eventName(device::Event{device::PairingCodeReady{}})) == "pairing_code_ready");
    CHECK(std::string(device::eventName(device::Event{device::StorageFailed{}})) == "storage_failed");
    CHECK(std::string(device::pendingOperationName(device::PendingOperation::None)) == "none");
    CHECK(std::string(device::pendingOperationName(device::PendingOperation::DeviceAddWaitingApproval)) == "device_add_waiting_approval");
}
