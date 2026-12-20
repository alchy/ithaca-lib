// @component ap_connection
// @purpose   SessionConnection: relace mezi dvema zarizenimi nad skutecnou datovou nohou - automat DeviceSession obsluhovany vlastnim vlaknem, data a udalosti frontou, zpetny tlak.
// @depends   core, ap_control, ap_events, ap_transport
// @thread    any
//
// Datova noha (docs/protocols/ap-protocol.md, kap. 7): WebSocket `/ap/v1/leg/<uzel>` na
// adrese relay, kterou zarizeni zna; prvni binarni zprava je presne 32 B `session_token`, dal
// proud bajtu ap obalu (zpravy po nejvys 64 KiB, hranice nenesou vyznam). Kod zavreni 4001 =
// token odmitnut, 4002 = druha noha neprisla. Noha ma keepalive WebSocketu (ping po 30 s ticha).
//
//   auto session = control_connection->openSession(accepted);   // nebo SessionConnection::open(config)
//   auto batch = session.value()->wait(1000);                   // udalosti a prijata data
//   session.value()->send(data);                                // po udalosti SessionOpened
//   session.value()->close();                                   // radne zavreni (zaviraci ramec)
//
// Relace se neopakuje: kdyz noha spadne, relace konci (jako u ssh) a aplikace si otevre novou.
// Zpetny tlak: send() ceka, dokud v lince ceka na odeslani vic nez Config::send_limit bajtu;
// prijem se pozastavi, kdyz aplikace nevybrala vic nez Config::receive_limit bajtu.
//
// Vlakna: metody smi volat libovolne vlakno; send() z vice vlaken zaroven zachova poradi jen v
// ramci jednoho vlakna. Z vlakna spojeni se do aplikace nic nevola. NENI RT-SAFE.
// Log (je-li v DeviceSession::Config logger): leg_connecting, leg_connected, leg_connect_failed,
// leg_closed na kanalu ap.transport a vse, co pise relace. Token se neloguje.
#pragma once

#include <ithaca/ap/connection/link_events.h>
#include <ithaca/ap/control/device_session.h>
#include <ithaca/ap/events/event.h>
#include <ithaca/ap/transport/link_runner.h>
#include <ithaca/ap/transport/relay_address.h>
#include <ithaca/ap/transport/transport_options.h>
#include <ithaca/core/result.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <string>
#include <variant>
#include <vector>

namespace ithaca::ap::connection {

using SessionConnectionEvent = std::variant<LinkConnecting, LinkOpened, LinkConnectFailed, LinkDisconnected, ConnectionStopped,
                                            control::SessionEvent>;
// "link_connecting", "link_opened", "link_connect_failed", "link_closed", "connection_stopped",
// jinak jmeno udalosti relace (control::sessionEventName). RT-SAFE.
const char* sessionConnectionEventName(const SessionConnectionEvent& event) noexcept;

// Keepalive datove nohy (kratsi nez proxy_read_timeout pred relay).
inline constexpr int kLegPingIntervalMs = 30000;

class SessionConnection final : private transport::LinkHandler {
public:
    struct Config {
        transport::RelayAddress        relay;
        control::DeviceSession::Config session;      // token, protejsek, identita, seznam, uzel nohy
        transport::TransportOptions    transport;    // ping_interval_ms 0 = pouzije se kLegPingIntervalMs
        transport::LinkOpener          opener;       // testy; prazdne = WebSocket na nohu relay
        std::function<void(bool)>      thread_hook;  // start (true) / konec (false) vlakna spojeni
        std::function<transport::LinkOpener(transport::LinkOpener)> wrap_opener;   // obal otviraku (prima cesta); prazdne = jen noha
        size_t                         send_limit = 4u << 20;
        size_t                         receive_limit = 4u << 20;
    };

    struct State {
        control::DeviceSession::State session = control::DeviceSession::State::Handshake;
        control::SessionRole          role = control::SessionRole::Caller;
        control::Id16                 session_id{};
        std::string                   leg_node;
        control::DeviceId             device_id{};
        control::DeviceId             peer_device_id{};
        uint64_t                      bytes_sent = 0;
        uint64_t                      bytes_received = 0;
        bool                          stopped = false;   // vlakno spojeni skoncilo
    };

    // Co prislo od posledniho wait().
    struct Batch {
        std::vector<SessionConnectionEvent> events;
        std::vector<uint8_t>                data;      // data aplikace v poradi
        bool                                stopped = false;   // vlakno skoncilo a fronty jsou prazdne
        bool                                woken = false;     // wait() vratilo probuzeni z wake() (smi nest i data)
    };

    // Zalozi relaci a spusti vlakno, ktere otevre nohu; na spojeni neceka.
    // Chyba: InvalidArgument (uzel nohy, konfigurace relace), VerificationFailed (protejsek =
    // toto zarizeni), Io (vlakno), Internal.
    static Result<std::unique_ptr<SessionConnection>> open(Config config);
    ~SessionConnection() override;

    // Ceka nejdele `timeout_ms` (0 = neceka, < 0 = bez meze) na udalost, data nebo wake().
    Batch wait(int timeout_ms);
    // Probudi wait() jineho vlakna (Batch::woken = true). Kdyz nikdo neceka, probuzeni se
    // zapamatuje pro pristi wait() (i wait(0)); vic volani pred jednim wait() da jedno probuzeni.
    // Kdo wake() nevola, nic nepozna. Vlakno: libovolne; jen kratky zamek front.
    void wake() noexcept;
    // Data aplikace protejsku. Jen po udalosti SessionOpened; ceka pri zpetnem tlaku.
    // Chyba: InvalidArgument (relace neni otevrena), Io (relace skoncila).
    Status send(control::ByteView data);
    State state() const;
    // Pocet bajtu cekajicich na odeslani v podkladove lince (pro anti-HoL watermark).
    size_t sendBacklogBytes() const noexcept { return backlog_bytes_.load(std::memory_order_relaxed); }
    // Radne zavreni (zaviraci ramec obalu, zavreni nohy, konec vlakna). Opakovane volani nic nedela.
    void close();

private:
    explicit SessionConnection(Config config);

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
    bool     wasEstablished() override { return false; }
    bool     wantsReconnect() override { return false; }
    void     retryScheduled(int, int, int) override {}
    void     runnerStopped() override;
    bool     acceptsInput() override;
    void     outputBacklog(size_t pending_bytes) override;

    void collect();
    void push(SessionConnectionEvent event);
    Status sendChunk(control::ByteView chunk);
    void logEvent(events::EventId id, std::initializer_list<events::Field> fields);

    Config                                  config_;
    std::unique_ptr<control::DeviceSession> session_;      // jen vlakno spojeni (vznika po otevreni nohy)
    bool                                    token_sent_ = false;
    control::CloseReason                    final_reason_ = control::CloseReason::None;   // z udalosti relace
    bool                                    thread_announced_ = false;

    std::atomic<bool>                       closed_{false};
    mutable std::mutex                      mutex_;         // fronty, stav, pocitadla zpetneho tlaku
    std::condition_variable                 changed_;       // wait()
    std::condition_variable                 drained_;       // send()
    std::vector<SessionConnectionEvent>     events_;
    std::vector<uint8_t>                    data_;
    State                                   state_;
    std::atomic<size_t>                     backlog_bytes_{0};    // ceka v lince na odeslani
    bool                                    input_paused_ = false;
    bool                                    wake_requested_ = false;   // wake() od posledniho wait(); pod mutex_
    std::unique_ptr<transport::LinkRunner>  runner_;        // posledni clen: zanika prvni
};

}  // namespace ithaca::ap::connection
