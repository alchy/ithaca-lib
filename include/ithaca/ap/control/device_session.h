// @component ap_control
// @purpose   DeviceSession: relace mezi dvema zarizenimi nad datovou nohou (token nohy, ap obal, proud sifrovanych dat, radne zavreni) bez I/O.
// @depends   core, crypto, log, ap_secure, ap_identity
// @thread    any
//
// Dve zarizeni, ktera od relay dostala `session_id`, `session_token` a `leg_node` (vysledek
// `connect` u volajiciho, oznameni `incoming_session` u cile), si nad datovou nohou otevrou ap
// obal a posilaji si sifrovana data. Relay vidi jen token a sifru (ap-protocol.md, kap. 5 - 7).
//
//   prvni vystup (takeOutput)   presne 32 B: session_token - prvni binarni zprava WebSocketu nohy
//   dalsi vystupy               proud bajtu ap obalu (handshake, overeni, ramce dat)
//   receive()                   bajty prijate z nohy (hranice zprav nenesou vyznam)
//   send() / takeReceived()     data aplikace po overeni protejsku (delena do ramcu po 65 519 B)
//   close()                     radne zavreni: zaviraci ramec; transport bez nej = utnuti
//   takeEvents()                SessionOpened / SessionFailed / SessionClosed / SessionDeviceListChanged
//
// Relace mezi ucty (Config::contact_user_id): protejsek je zarizeni kontaktu z ContactDirectory; po
// overovacim ramci si strany vymeni vlastni podepsane seznamy a protejsek se overuje proti seznamu
// kontaktu (ap-protocol.md, kap. 5.4). `peerAccount()` rika, cim ucet protejsku je.
//
// Slozeni: secure::DeviceChannel (Noise NN, podpisy klici zarizeni, vymena stavu seznamu, kontrola
// clenstvi, rekey) a identity::DeviceListKeeper (pravidla prijeti seznamu). Relace ma vlastniho
// drzitele seznamu (kopie drzeneho seznamu v dobe vzniku), takze nezavisi na zivotnosti ani vlaknu
// automatu ridiciho spojeni. Prijme-li od protejsku novejsi seznam, vyda SessionDeviceListChanged -
// vrstva nad relaci ho ulozi a preda automatu (ControlClient::acceptPeerDeviceList).
//
// Bez soketu, vlaken a hodin: cas se predava (milisekundy od epochy UTC). Od vzniku relace do
// overeni protejsku nejvys Config::handshake_timeout_ms (30 s) - v tom je i cekani na druhou nohu.
//
// Log (je-li zadan logger): e2e_handshake_started / _completed / _failed, device_list_state_exchanged,
// device_list_accepted / _rejected (pise obal a drzitel seznamu) a e2e_closed (konec overene relace).
// Token se nikdy neloguje.
// Vlakno: jedna instance patri jednomu vlaknu; mimo RT (podpis cipem smi blokovat).
#pragma once

#include <ithaca/ap/control/common.h>
#include <ithaca/ap/control/messages.h>
#include <ithaca/ap/identity/contact_directory.h>
#include <ithaca/ap/identity/device_list_keeper.h>
#include <ithaca/ap/secure/device_channel.h>
#include <ithaca/ap/secure/random_source.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/log/log.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace ithaca::ap::control {

// Nejvetsi binarni zprava WebSocketu, kterou zarizeni na datovou nohu posila (ap-protocol.md,
// kap. 7); relay prijme nejvys 256 KiB a vetsi zpravu zavre kodem 1009.
inline constexpr size_t kMaxLegMessageSize = 65536;

// Ucet protejsku relace (overeny: z ap obalu a seznamu, ne z udaju relay).
struct PeerAccount {
    bool                own = true;       // protejsek je z vlastniho uctu
    std::string         user_id;
    secure::Fingerprint user_fp{};        // otisk uzivatelskeho klice (A4); u kontaktu klice, ktery je pripnuty
};

// Strana relace: Caller poslal `connect` (iniciator handshaku), Target dostal `incoming_session`.
enum class SessionRole : uint8_t { Caller, Target };
// "caller" / "target". Vlakno: libovolne, RT-SAFE.
const char* sessionRoleName(SessionRole role) noexcept;

// ---- Udalosti relace --------------------------------------------------------------------------------

// Protejsek je overeny (podpis, id z prologu, verze, clenstvi v seznamu); jdou data aplikace.
struct SessionOpened {
    DeviceId    peer_device_id{};
    std::string peer_user_id;   // ucet protejsku: u relace mezi ucty user_id kontaktu, jinak prazdne (vlastni ucet)
};
// Relace skoncila driv, nez byl protejsek overen. `failure` je duvod z vyctu handshake_failure;
// u `closed` rika `transport_reason`, proc skoncil transport (Peer, Network, ProtocolViolation,
// TokenInvalid, PairTimeout; Local = zavrela ji tato strana).
struct SessionFailed {
    secure::HandshakeFailure failure = secure::HandshakeFailure::None;
    CloseReason              transport_reason = CloseReason::None;
};
// Overena relace skoncila. `clean` = radne zavreni (zaviraci ramec protejsku: Peer; vlastni
// close(): Local). Jinak utnuti nebo chyba: duvod transportu, DecryptFailed, ProtocolViolation.
struct SessionClosed {
    CloseReason reason = CloseReason::None;
    bool        clean = false;
};
// Relace prijala od protejsku novejsi seznam zarizeni (ulozit a predat automatu ridiciho spojeni).
struct SessionDeviceListChanged {
    std::vector<uint8_t> signed_device_list;
    uint32_t             version = 0;
    // Prazdne = novejsi seznam VLASTNIHO uctu (ulozit a predat automatu); jinak user_id kontaktu, jehoz novejsi
    // seznam relace prijala (uz je v ContactDirectory; aplikace ho ulozi).
    std::string          contact_user_id;
};

using SessionEvent = std::variant<SessionOpened, SessionFailed, SessionClosed, SessionDeviceListChanged>;
// "session_opened", "session_failed", "session_closed", "device_list_changed". Vlakno: libovolne, RT-SAFE.
const char* sessionEventName(const SessionEvent& event) noexcept;

// ---- Automat ---------------------------------------------------------------------------------------

class DeviceSession {
public:
    struct Config {
        SessionRole           role = SessionRole::Caller;
        Id16                  session_id{};              // do logu
        SessionToken          session_token{};           // brana nohy u relay (tajemstvi do sparovani)
        DeviceId              peer_device_id{};          // target_device_id (volajici) / from_device_id (cil)
        std::string           leg_node;                  // uzel nohy; relace ho jen vraci (legNode())
        crypto::DeviceKeys*   device_keys = nullptr;     // identita tohoto zarizeni; musi prezit relaci
        // Seznam zarizeni: bud ucet a drzeny seznam (relace si zalozi vlastniho drzitele), ...
        identity::Account     account;
        std::vector<uint8_t>  signed_device_list;
        // ... nebo hotovy drzitel (ma prednost; musi prezit relaci a patrit stejnemu vlaknu).
        identity::DeviceListKeeper* device_list = nullptr;
        // Aplikace relace: je v prologu ap obalu (obe strany ji musi znat stejne). Prazdne = prolog bez ni
        // (zkousky obalu); ControlClient ji vzdy vyplni.
        std::string           application;
        // Relace mezi ucty: `contact_user_id` = kontakt, jehoz zarizeni je protejsek; `contacts` jeho pripnuty
        // klic a seznam drzi (musi prezit relaci). `account` a `signed_device_list` jsou i tady VLASTNIHO uctu.
        identity::ContactDirectory* contacts = nullptr;
        std::string           contact_user_id;
        secure::RandomSource* random = nullptr;          // nullptr = system
        log::Logger*          logger = nullptr;          // nullptr = nelogovat
        std::vector<uint16_t> protocol_versions = {secure::kProtocolVersion};   // verze ap obalu
        uint64_t              handshake_timeout_ms = secure::kHandshakeTimeoutMs;
    };

    enum class State : uint8_t {
        Handshake,   // token, handshake a overovani protejsku; data aplikace nejdou
        Open,        // protejsek je overeny
        Closed,
    };

    // Zalozi relaci; prvni takeOutput() vyda token nohy.
    // Chyba: InvalidArgument (chybi identita, seznam neprojde pravidly prijeti nebo zadny neni,
    // spatne protocol_versions), VerificationFailed (protejsek = toto zarizeni - relace se
    // neotevre), Internal.
    static Result<std::unique_ptr<DeviceSession>> create(const Config& config, uint64_t now_ms);
    ~DeviceSession();

    // ---- Transport (datova noha) ----
    // Bajty prijate z nohy. Chyba jen pri selhani obalu (relace je pak Closed a udalost rika proc);
    // bajty po konci relace se zahazuji bez chyby.
    Status receive(ByteView bytes, uint64_t now_ms);
    // Bajty k odeslani do nohy (vyprazdni frontu). PRVNI neprazdny vystup je presne 32 B tokenu a
    // musi odejit jako samostatna binarni zprava WebSocketu; dalsi vystupy jsou proud bajtu.
    std::vector<uint8_t> takeOutput();
    // Totez, ale nejvys `max_bytes` bajtu najednou (0 = bez meze); zbytek vyda dalsi volani. Pro
    // toho, kdo nohu vede sam: zprava WebSocketu na noze smi mit nejvys 64 KiB (kMaxLegMessageSize),
    // vystup po velkem send() je delsi. Token (prvni vystup) jde vzdy cely a sam.
    std::vector<uint8_t> takeOutput(size_t max_bytes);
    // Casova mez overeni protejsku.
    void tick(uint64_t now_ms);
    // Kdy nejpozdeji zavolat tick(); 0 = zadny casovac nebezi (relace je otevrena nebo zavrena).
    uint64_t nextWakeMs() const noexcept;
    // Noha skoncila. Duvod: Peer, Network, ProtocolViolation, TokenInvalid (kod 4001),
    // PairTimeout (kod 4002).
    void transportClosed(CloseReason reason = CloseReason::Peer);
    // Totez s casem volani (jednotny tvar operaci; cas je jen pro vrstvy, ktere ho zapisuji do logu).
    void transportClosed(CloseReason reason, uint64_t now_ms);

    // ---- Data aplikace ----
    // Zasifruje data do ramcu (po nejvys 65 519 B). Jen ve stavu Open; jinak InvalidArgument.
    Status send(ByteView data);
    // Prijata data aplikace v poradi (vyprazdni frontu).
    std::vector<uint8_t> takeReceived();
    // Radne zavreni: posle zaviraci ramec (takeOutput()) a relaci zavre. Pred overenim protejsku
    // relaci jen ukonci (SessionFailed s duvodem closed / Local).
    void close();
    // Totez s casem volani (jednotny tvar operaci; cas je jen pro vrstvy, ktere ho zapisuji do logu).
    void close(uint64_t now_ms);

    // Udalosti v poradi vzniku (vyprazdni frontu).
    std::vector<SessionEvent> takeEvents();

    // ---- Stav ----
    State               state() const noexcept { return state_; }
    SessionRole         role() const noexcept { return role_; }
    const Id16&         sessionId() const noexcept { return session_id_; }
    const std::string&  legNode() const noexcept { return leg_node_; }
    const DeviceId&     deviceId() const noexcept;
    const DeviceId&     peerDeviceId() const noexcept;
    // Ucet protejsku (u relace mezi ucty kontakt z registru, jinak vlastni ucet).
    const PeerAccount&  peerAccount() const noexcept { return peer_account_; }
    // Drzitel seznamu, se kterym relace pracuje.
    const identity::DeviceListKeeper& deviceList() const noexcept { return *keeper_; }
    // Bajty dat aplikace odeslane a prijate touto relaci.
    uint64_t            bytesSent() const noexcept { return bytes_sent_; }
    uint64_t            bytesReceived() const noexcept { return bytes_received_; }

private:
    DeviceSession() = default;
    void emit(SessionEvent event);
    void collect();
    void afterChannel();
    void finishOpen(CloseReason reason, bool clean);

    State                                   state_ = State::Handshake;
    SessionRole                             role_ = SessionRole::Caller;
    Id16                                    session_id_{};
    SessionToken                            session_token_{};
    bool                                    token_taken_ = false;
    std::string                             leg_node_;
    log::Logger*                            logger_ = nullptr;
    std::unique_ptr<identity::DeviceListKeeper> own_keeper_;   // kdyz relace drzi seznam sama
    identity::DeviceListKeeper*             keeper_ = nullptr;
    uint64_t                                keeper_changes_ = 0;
    PeerAccount                             peer_account_;
    std::unique_ptr<identity::ContactPeerPort> contact_port_;
    uint64_t                                contact_changes_ = 0;
    std::unique_ptr<secure::DeviceChannel>  channel_;
    std::vector<uint8_t>                    output_;
    std::vector<uint8_t>                    received_;
    std::vector<SessionEvent>               events_;
    uint64_t                                bytes_sent_ = 0;
    uint64_t                                bytes_received_ = 0;
};

}  // namespace ithaca::ap::control
