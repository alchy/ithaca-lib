// @component ap_connection
// @purpose   ControlConnection: ridici spojeni zarizeni nad skutecnou linkou - automat ControlClient obsluhovany vlaknem spojeni, udalosti frontou, opakovani pokusu.
// @depends   core, ap_control, ap_events, ap_transport
// @thread    any
//
// Sklada L1 (Link, vlakno LinkRunner) a automat L5 bez I/O (control::ControlClient):
//
//   auto connection = ControlConnection::open(config);        // hned se vrati; spojuje vlakno
//   for (auto& event : connection.value()->waitEvents(1000))  // udalosti linky i automatu
//   connection.value()->startRegistration("tomas@firma.cz");  // operace automatu, z libovolneho vlakna
//   connection.value()->close();                              // `bye`, zavreni linky, konec vlakna
//
// Kazde spojeni zacina novym handshakem obalu relay (novy ControlClient); ucet, ktery zarizeni
// behem zivota spojeni ziskalo nebo zmenilo (registrace, pridani, novy seznam), si spojeni pamatuje
// a dalsi `hello` uz ho nese. Ukladani na disk zustava na vrstve nad tim (udalosti nesou, co ulozit).
//
// Opakovani (docs/ap/design.md, A3): po vypadku se spojeni navazuje stale znovu s prodlevou
// 1, 2, 4 ... nejvys 30 s (nahodna odchylka +-20 %); po navazanem spojeni (`hello` vyrizeno) zacina
// rada znovu od 1 s. Znovu se NEzkousi po zavreni aplikaci a po `bye` s duvodem `replaced` nebo
// `revoked` (jine spojeni tehoz zarizeni ma prednost, resp. zarizeni bylo odebrano).
//
// Vlakna: metody smi volat libovolne vlakno (i soubezne); operace automatu se provadeji na vlaknu
// spojeni a volajici ceka na jejich navratovy stav. Udalosti se ctou frontou - z vlakna spojeni se
// do aplikace nic nevola. NENI RT-SAFE.
// Log (je-li v ControlClient::Config logger): udalosti katalogu na kanalu ap.transport
// (control_connecting, control_connected, control_connect_failed, control_retry_scheduled,
// control_disconnected) a vse, co pise automat.
#pragma once

#include <ithaca/ap/connection/link_events.h>
#include <ithaca/ap/connection/session_connection.h>
#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/events/event.h>
#include <ithaca/ap/transport/link_runner.h>
#include <ithaca/ap/transport/relay_address.h>
#include <ithaca/ap/transport/transport_options.h>
#include <ithaca/core/result.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ithaca::ap::connection {

using ControlConnectionEvent = std::variant<LinkConnecting, LinkOpened, LinkConnectFailed, LinkDisconnected, RetryScheduled,
                                            ConnectionStopped, control::ClientEvent>;
// "link_connecting", "link_opened", "link_connect_failed", "link_closed", "retry_scheduled",
// "connection_stopped", jinak jmeno udalosti automatu (control::clientEventName). RT-SAFE.
const char* controlConnectionEventName(const ControlConnectionEvent& event) noexcept;

class ControlConnection final : private transport::LinkHandler {
public:
    struct Config {
        transport::RelayAddress        relay;
        // Konfigurace automatu (klic sluzby z compat, identita, realm, device_info, ucet z disku,
        // logger). Ukazatele v ni (device_keys, random, logger) musi spojeni prezit.
        control::ControlClient::Config client;
        transport::TransportOptions    transport;
        transport::ReconnectPolicy     reconnect{true, 1000, 30000, 0.2};
        // Jine otevreni linky nez WebSocket na relay (testy: trubka v pameti). Prazdne = WebSocket.
        transport::LinkOpener          opener;
        // Jine otevreni linky datove nohy pro relace z openSession (testy); prazdne = WebSocket.
        std::function<transport::LinkOpener(const std::string& leg_node)> leg_opener;
        // Vola se na vlaknu spojeni pri jeho startu (true) a konci (false); smi byt prazdne.
        // Dostanou ho i relace zalozene pres openSession (kazda ma vlastni vlakno).
        std::function<void(bool)>      thread_hook;
        // Volitelny sekundarni relay pro Active-Passive failover (vlastni klic sluzby, nikdy nesdileny).
        std::optional<transport::RelayAddress>  secondary_relay;
        std::optional<crypto::X25519PublicKey>  secondary_service_key;
        transport::LinkOpener                   secondary_opener;
        transport::RelayFailoverPolicy          failover;
        // Cold-start failover: start rovnou na sekundarnim relayi (primar pri startu nedostupny).
        bool                                    initial_secondary = false;
        bool                                    has_primary_service_key = true;
        std::function<Result<crypto::X25519PublicKey>()> resolve_primary_service_key;
    };

    enum class LinkPhase : uint8_t { Connecting, Open, Waiting, Stopped };
    // Snimek stavu (bezpecny z libovolneho vlakna).
    struct State {
        LinkPhase                    link = LinkPhase::Connecting;
        int                          attempt = 0;
        control::ControlClient::State client = control::ControlClient::State::Closed;   // Closed, kdyz linka neni otevrena
        control::CloseReason         close_reason = control::CloseReason::None;          // duvod posledniho konce
        bool                         registered = false;
        control::DeviceId            device_id{};
        std::string                  user_id;
        uint32_t                     device_list_version = 0;
        std::vector<uint8_t>         signed_device_list;
        transport::RelayRole         active_relay = transport::RelayRole::Primary;
        bool                         pin_mismatch = false;
    };

    // Overi konfiguraci a spusti vlakno spojeni; na spojeni neceka.
    // Chyba: InvalidArgument (konfigurace automatu), Io (vlakno), Internal.
    static Result<std::unique_ptr<ControlConnection>> open(Config config);
    // Zavre spojeni (jako close()) a pocka na vlakno.
    ~ControlConnection() override;

    // Udalosti v poradi vzniku; ceka nejdele `timeout_ms` (0 = neceka, < 0 = bez meze), dokud
    // aspon jedna neni. Po ConnectionStopped uz zadne neprijdou.
    std::vector<ControlConnectionEvent> waitEvents(int timeout_ms);
    State state() const;
    const transport::RelayAddress& relay() const noexcept { return config_.relay; }

    // ---- Operace automatu (control_client.h); cas dodava spojeni ----
    // Navic chyba Io: linka prave neni otevrena (operace se neuklada do fronty na pozdeji).
    Status startRegistration(std::string_view email);
    Status confirmRegistration(std::string_view totp_code);
    Status cancelRegistration();
    Status startDeviceAdd(std::string_view email);
    Status confirmDeviceAdd(std::string_view totp_code);
    Status confirmPairingCode();
    Status discardDeviceAdd();
    Status approveDeviceAdd(const control::Id16& pairing_id);
    Status rejectDeviceAdd(const control::Id16& pairing_id);
    Status connect(const control::DeviceId& target_device_id, std::string_view application);
    // Aktualizuje seznam overenych zarizeni cizich kontaktu (plati okamzite i pro dalsi spojeni).
    void   setContactPeers(std::vector<control::ContactPeer> peers);
    Status sendHello();
    // Jmeno tohoto zarizeni pred registraci / pridanim (ControlClient::setOwnDeviceName); plati i pro
    // dalsi spojeni po vypadku. Kdyz automat prave neexistuje (ceka se na nove spojeni), jen se zapamatuje
    // (overi se format a ze spojeni nema ucet). Chyba: InvalidArgument, Io (spojeni je zastavene), Busy
    // (volano z vlakna spojeni).
    Status setOwnDeviceName(std::string_view name);
    Status acceptPeerDeviceList(control::ByteView signed_device_list);
    // Zmena seznamu zarizeni (ControlClient::revokeDevice / renameDevice); plati az po potvrzeni
    // relay (DeviceListChanged), jinak OperationFailed{hello}. Nove jmeno tohoto zarizeni si spojeni
    // pamatuje pro dalsi `hello` po vypadku (prebira ho z automatu: odmitnute jmeno se vrati).
    Status revokeDevice(const control::DeviceId& device_id);
    Status renameDevice(const control::DeviceId& device_id, std::string_view name);
    // Pozvanky kontaktu a odebrani hrany kontaktu.
    Status createInvite(const control::InviteHandle& handle, control::ByteView box);
    Status cancelInvite(const control::InviteHandle& handle);
    Status fetchInvite(const control::InviteHandle& handle);
    Status acceptInvite(const control::InviteHandle& handle, control::ByteView box);
    Status completeInvite(const control::InviteHandle& handle);
    Status completeInvite(const control::InviteHandle& handle, control::ByteView result_box);   // verze 3
    Status rejectInvite(const control::InviteHandle& handle);
    Status queryInviteStatus(const control::InviteHandle& handle);
    // Verze 2 ridicich zprav (pruchod do ControlClient; popis tam). Chyby jako ostatni operace.
    Status claimDeviceAdd(const control::Id16& pairing_id);
    Status verifyPairingQr(const control::Id16& pairing_id, std::string_view qr_text);
    Status confirmPairingSas(const control::Id16& pairing_id);
    Status registerPush(control::PushPlatform platform, std::string_view token);
    Status unregisterPush();
    Status putMailbox(const control::DeviceId& target_device_id, control::ByteView box, uint32_t expires_in);
    Status fetchMailbox(uint32_t max_items);
    Status ackMailbox(const std::vector<control::MailboxItemId>& item_ids);
    Status removeContact(std::string_view peer_user_id);
    Status syncGroupEdges(std::string_view group_id, const std::vector<std::string>& member_user_ids,
                          bool remove = false);

    // Relace nad datovou nohou z udalosti ConnectAccepted (volajici) / IncomingSessionReceived
    // (cil): slozi adresu nohy z adresy relay a uzlu a otevre ji vlastnim vlaknem. Relace je pak
    // na ridicim spojeni nezavisla. Chyby: Io (linka neni otevrena), jinak jako
    // ControlClient::sessionConfig a SessionConnection::open.
    Result<std::unique_ptr<SessionConnection>> openSession(const control::ConnectAccepted& accepted,
                                                          const std::function<transport::LinkOpener(transport::LinkOpener)>& wrap = {});
    Result<std::unique_ptr<SessionConnection>> openSession(const control::IncomingSessionReceived& incoming,
                                                          const std::function<transport::LinkOpener(transport::LinkOpener)>& wrap = {});
    // Jen konfigurace relace (openSession = sessionConfig + SessionConnection::open) - pro volajiciho,
    // ktery chce pred otevrenim neco zmenit (meze, thread_hook). Chyby: Io, jinak ControlClient::sessionConfig.
    Result<SessionConnection::Config> sessionConfig(const control::ConnectAccepted& accepted);
    Result<SessionConnection::Config> sessionConfig(const control::IncomingSessionReceived& incoming);

    // Preskoci cekani na dalsi pokus (zmena site).
    void reconnectNow() noexcept;
    // Radny konec: `bye` (shutdown), zavreni linky, konec vlakna; pocka nejdele par sekund.
    // Opakovane volani nic nedela. Udalosti, ktere jeste cekaji, jdou dal precist.
    void close();

private:
    explicit ControlConnection(Config config);

    // transport::LinkHandler (vlakno spojeni)
    void     linkConnecting(int attempt) override;
    void     linkConnectFailed(int attempt, transport::ConnectFailure failure, const Error& error) override;
    Status   linkOpened(int attempt, const std::string& description, uint64_t now_ms) override;
    void     linkMessage(transport::ByteView message, uint64_t now_ms) override;
    void     takeOutput(std::vector<std::vector<uint8_t>>& messages) override;
    uint64_t nextWakeMs() override;
    void     tick(uint64_t now_ms) override;
    bool     finished() override;
    void     stopRequested(uint64_t now_ms) override;
    void     linkClosed(const transport::LinkClosed& closed, uint64_t now_ms) override;
    bool     wasEstablished() override;
    bool     wantsReconnect() override;
    void     retryScheduled(int attempt, int base_delay_ms, int delay_ms) override;
    void     runnerStopped() override;
    void     relayRoleChanged(transport::RelayRole role) override;

    Status call(const std::function<Status(control::ControlClient&, uint64_t)>& operation);
    template <typename Event>
    Result<SessionConnection::Config> sessionConfigFrom(const Event& event);
    const transport::RelayAddress& activeRelay() const noexcept;
    void collect();
    void push(ControlConnectionEvent event);
    void publish(LinkPhase phase);
    void refreshStateLocked();
    void logEvent(events::EventId id, std::initializer_list<events::Field> fields);

    Config                                  config_;
    std::unique_ptr<control::ControlClient> client_;        // jen vlakno spojeni
    std::optional<control::ClientAccount>   account_;       // ucet pro dalsi `hello` (jen vlakno spojeni)
    transport::RelayRole                    active_role_ = transport::RelayRole::Primary;   // jen vlakno spojeni
    bool                                    established_ = false;
    bool                                    wants_reconnect_ = true;
    bool                                    pin_mismatch_ = false;
    bool                                    thread_announced_ = false;
    int                                     attempt_ = 0;
    control::CloseReason                    last_close_reason_ = control::CloseReason::None;

    std::atomic<bool>                       open_{false};   // linka je otevrena a automat existuje
    std::atomic<bool>                       closed_{false};
    mutable std::mutex                      mutex_;         // events_, state_, contact_peers_
    std::condition_variable                 changed_;
    std::vector<ControlConnectionEvent>     events_;
    std::vector<control::ContactPeer>       contact_peers_;
    State                                   state_;
    std::unique_ptr<transport::LinkRunner>  runner_;        // posledni clen: zanika prvni
};

}  // namespace ithaca::ap::connection
