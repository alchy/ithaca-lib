// @component examples
// @purpose   Ukazka apssh-probe: zkouska ziveho relay - dotaz compat a ridici spojeni noveho (neregistrovaneho) zarizeni az po vyrizene hello, cele pres zasobnik knihovny.
// @depends   log, crypto, apssh_secure, apssh_transport, apssh_connection
// @thread    main
//
// Pouziti:
//   apssh-probe <relay> [realm] [--client-version x.y.z] [--timeout sekundy]
//
//   <relay>   jmeno relay, napr. relay.example.org nebo relay.example.org:8443 (bez https://)
//   [realm]   realm zarizeni (vychozi "test")
//
// Co udela (totez co tools/live/hello_probe.py v repozitari apssh, ale bez cizi knihovny):
//   1. GET https://<relay>/apssh/v1/compat - vypise verze a otisk klice sluzby,
//   2. vygeneruje jednorazove klice zarizeni (nic neuklada),
//   3. otevre wss://<relay>/apssh/v1/control: TCP, TLS (certifikat overuje uloziste systemu),
//      WebSocket, handshake obalu relay a `hello`,
//   4. vypise udalosti spojeni a zaznamy logu a skonci.
// Navratovy kod: 0 = `hello` vyrizeno, 1 = nepovedlo se, 2 = spatne argumenty.
#include <ithaca/apssh/connection/compat.h>
#include <ithaca/apssh/connection/control_connection.h>
#include <ithaca/apssh/secure/fingerprint.h>
#include <ithaca/apssh/transport/relay_address.h>
#include <ithaca/crypto/software_device_keys.h>
#include <ithaca/log/log.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <variant>
#include <vector>

using namespace ithaca;
using namespace ithaca::apssh;

namespace {

int usage() {
    std::fprintf(stderr, "pouziti: apssh-probe <relay> [realm] [--client-version x.y.z] [--timeout sekundy]\n"
                         "  <relay>  jmeno relay, napr. relay.example.org nebo relay.example.org:8443\n");
    return 2;
}

// Jeden radek o udalosti spojeni.
void printEvent(const connection::ControlConnectionEvent& event) {
    const char* name = connection::controlConnectionEventName(event);
    if (const auto* opened = std::get_if<connection::LinkOpened>(&event)) {
        std::printf("udalost: %s (%s)\n", name, opened->description.c_str());
    } else if (const auto* failed = std::get_if<connection::LinkConnectFailed>(&event)) {
        std::printf("udalost: %s duvod=%s (%s)\n", name, transport::connectFailureName(failed->failure), failed->detail.c_str());
    } else if (const auto* closed = std::get_if<connection::LinkDisconnected>(&event)) {
        std::printf("udalost: %s pricina=%s kod=%u (%s)\n", name, transport::linkCloseCauseName(closed->cause),
                    static_cast<unsigned>(closed->code), closed->detail.c_str());
    } else if (const auto* client = std::get_if<control::ClientEvent>(&event)) {
        if (const auto* hello = std::get_if<control::HelloCompleted>(client)) {
            std::printf("udalost: %s stav_zarizeni=%s verze_protokolu=%u\n", name, control::deviceStateName(hello->device_state),
                        static_cast<unsigned>(hello->protocol_version));
        } else if (const auto* ended = std::get_if<control::ConnectionClosed>(client)) {
            std::printf("udalost: %s duvod=%s\n", name, control::closeReasonName(ended->reason));
        } else {
            std::printf("udalost: %s\n", name);
        }
    } else {
        std::printf("udalost: %s\n", name);
    }
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> positional;
    std::string client_version = "0.1.0";
    int timeout_seconds = 20;
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--client-version" && index + 1 < argc) {
            client_version = argv[++index];
        } else if (argument == "--timeout" && index + 1 < argc) {
            timeout_seconds = std::atoi(argv[++index]);
        } else if (!argument.empty() && argument[0] == '-') {
            return usage();
        } else {
            positional.push_back(argument);
        }
    }
    if (positional.empty() || positional.size() > 2 || timeout_seconds <= 0) return usage();
    const Result<transport::RelayAddress> relay = transport::RelayAddress::parse(positional[0]);
    if (!relay.ok()) {
        std::fprintf(stderr, "chyba: %s\n", errorText(relay.error()).c_str());
        return usage();
    }
    const std::string realm = positional.size() > 1 ? positional[1] : "test";

    // 1. compat: verze a klic sluzby (vychozi volby = certifikat overuje uloziste systemu).
    transport::ConnectFailure failure = transport::ConnectFailure::None;
    const Result<connection::Compat> compat = connection::fetchCompat(relay.value(), client_version, {}, &failure);
    if (!compat.ok()) {
        std::fprintf(stderr, "compat selhal (%s): %s\n", transport::connectFailureName(failure), errorText(compat.error()).c_str());
        return 1;
    }
    const Result<secure::Fingerprint> fingerprint = secure::serviceKeyFingerprint(compat.value().service_key);
    std::printf("compat: compatible=%s relay_version=%s minimum_client_version=%s\n", compat.value().compatible ? "true" : "false",
                compat.value().relay_version.c_str(), compat.value().minimum_client_version.c_str());
    if (fingerprint.ok()) std::printf("otisk klice sluzby: %s\n", secure::fingerprintDisplay(fingerprint.value()).c_str());

    // 2. jednorazove klice zarizeni.
    Result<std::unique_ptr<crypto::SoftwareDeviceKeys>> keys = crypto::SoftwareDeviceKeys::generate();
    if (!keys.ok()) {
        std::fprintf(stderr, "klice zarizeni: %s\n", errorText(keys.error()).c_str());
        return 1;
    }

    // Log jadra na konzoli (kanaly apssh.*).
    log::Logger logger;
    logger.setConsole(false);
    logger.setMinSeverity(log::Severity::Info);
    logger.addSubscriber([](const log::LogEntry& entry) { std::printf("log: [%s] %s\n", entry.topic.c_str(), entry.message.c_str()); });

    // 3. ridici spojeni; jediny pokus (zkouska nema cekat na obnovu).
    connection::ControlConnection::Config config;
    config.relay = relay.value();
    config.reconnect.enabled = false;
    config.client.service_key = compat.value().service_key;
    config.client.device_keys = keys.value().get();
    config.client.logger = &logger;
    config.client.realm = realm;
    config.client.device_info.device_name = "zkouska-hello";
    config.client.device_info.device_class = control::DeviceClass::Computer;
    config.client.device_info.role = control::DeviceRole::Client;
    config.client.device_info.os_account = "zkouska";
    config.client.device_info.os_version = "zkouska";
    config.client.device_info.apssh_version = client_version;

    const auto started = std::chrono::steady_clock::now();
    Result<std::unique_ptr<connection::ControlConnection>> opened = connection::ControlConnection::open(std::move(config));
    if (!opened.ok()) {
        std::fprintf(stderr, "spojeni: %s\n", errorText(opened.error()).c_str());
        return 1;
    }
    connection::ControlConnection& control_connection = *opened.value();

    // 4. udalosti az po vyrizene hello, konec spojeni nebo vyprseni casu.
    bool hello_done = false;
    bool stopped = false;
    long long hello_ms = 0;
    const auto deadline = started + std::chrono::seconds(timeout_seconds);
    while (!hello_done && !stopped && std::chrono::steady_clock::now() < deadline) {
        for (const connection::ControlConnectionEvent& event : control_connection.waitEvents(500)) {
            printEvent(event);
            if (const auto* client = std::get_if<control::ClientEvent>(&event)) {
                if (std::holds_alternative<control::HelloCompleted>(*client)) {
                    hello_done = true;
                    hello_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
                }
            }
            if (std::holds_alternative<connection::ConnectionStopped>(event)) stopped = true;
        }
    }
    if (!hello_done && !stopped) std::printf("hello nedoslo do %d s\n", timeout_seconds);

    control_connection.close();
    for (const connection::ControlConnectionEvent& event : control_connection.waitEvents(0)) printEvent(event);
    if (hello_done) {
        std::printf("vysledek: hello vyrizeno za %lld ms\n", hello_ms);
    } else {
        std::printf("vysledek: NEUSPECH (duvod konce: %s)\n", control::closeReasonName(control_connection.state().close_reason));
    }
    return hello_done ? 0 : 1;
}
