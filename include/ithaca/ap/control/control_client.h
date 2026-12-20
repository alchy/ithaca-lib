// @component ap_control
// @purpose   ControlClient: stavovy automat ridiciho spojeni na strane zarizeni (hello, registrace, pridani zarizeni, spojeni) bez I/O.
// @depends   core, crypto, log, ap_events, ap_secure, ap_identity
// @thread    any
//
// Sklada obal relay (secure::RelayChannelClient), kodek ridicich zprav a pravidla seznamu zarizeni
// (identity::DeviceListKeeper) do jednoho automatu:
//
//   bajty ze site -> receive()            takeOutput() -> bajty do site
//   operace aplikace (startRegistration, approveDeviceAdd, connect ...)
//   takeEvents() -> typovane udalosti (co se stalo a co ma aplikace ulozit)
//
// Automat nema sokety, vlakna ani hodiny: cas se predava (milisekundy od epochy UTC), nahoda jde
// portem RandomSource. Nic neuklada - co ma vrstva nad nim zapsat na disk (seznam, obaleny
// uzivatelsky klic, user_id), nese udalost. Po `hello` posila `ping` kazdych 25 s; 60 s bez prijate
// zpravy spojeni zavre. Na kazdy pozadavek ceka odpoved podle `request_id`; odpoved bez pozadavku,
// nedekodovatelna zprava nebo nezname oznameni = `bye` s duvodem `invalid` a konec.
//
// Duvera (zakon 2): relay je neduveryhodny. Automat proto sam overuje podpis dohodoveho klice
// noveho zarizeni, pocita parovaci kod, prijima seznam jen podle pravidel prijeti se znamym
// uzivatelskym klicem a uzivatelsky klic prijme jen kdyz jeho verejna cast sedi s klicem, ze
// ktereho pocital potvrzeny parovaci kod.
//
// Log: udalosti katalogu (kanaly ap.secure, ap.identity, ap.service) do Config::logger.
// Vlakno: jedna instance patri jednomu vlaknu; mimo RT (podpis cipem smi blokovat).
// Chyby operaci: InvalidArgument (spatny stav automatu nebo parametr), Device / Internal (cip,
// kryptografie). Chyby protokolu prichazeji jako udalost OperationFailed.
#pragma once

#include <ithaca/ap/control/common.h>
#include <ithaca/ap/control/device_session.h>
#include <ithaca/ap/control/messages.h>
#include <ithaca/ap/events/event.h>
#include <ithaca/ap/identity/device_list_keeper.h>
#include <ithaca/ap/secure/random_source.h>
#include <ithaca/ap/secure/relay_channel.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/device_keys.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/crypto/x25519.h>
#include <ithaca/log/log.h>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace ithaca::ap::control {

// Ucet, ktery zarizeni drzi z drivejska (nactene vrstvou nad automatem z disku).
struct ClientAccount {
    std::string           user_id;
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  signed_device_list;   // drzeny seznam (signed_device_list)
    std::vector<uint8_t>  wrapped_user_key;     // ap.user_key.wrapped (113 B); prazdne = zarizeni klic nema (telefon)
};

// ---- Udalosti automatu ----------------------------------------------------------------------------

// Relay odpovedel na `hello`.
struct HelloCompleted {
    DeviceState            device_state = DeviceState::Unregistered;
    std::string            user_id;
    uint16_t               protocol_version = 0;
    std::optional<Pending> pending;              // rozpracovana operace, na kterou automat navazal
    bool                   registration_lost = false;   // zarizeni melo ucet, relay ho nezna (ucet zalozen znovu)
};
// Pozadavek skoncil chybou relay. `id` = registration_id / pairing_id / target_device_id, je-li znam.
struct OperationFailed {
    MessageType          operation = MessageType::Hello;
    ErrorInfo            error;
    std::vector<uint8_t> id;
};
struct RegistrationCreated {
    Id16        registration_id{};
    std::string registration_code;               // 4 cislice k porovnani se strankou z e-mailu
    uint64_t    expires_at = 0;
};
struct RegistrationEmailConfirmed {
    Id16     registration_id{};
    uint64_t expires_at = 0;
};
struct RegistrationExpired {
    Id16 registration_id{};
};
struct RegistrationCancelled {
    Id16 registration_id{};
};
// Ucet je aktivni. Vrstva nad automatem ulozi seznam, user_id, uzivatelsky klic (verejny) a
// obaleny soukromy klic.
struct RegistrationCompleted {
    Id16                  registration_id{};
    std::string           user_id;
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  signed_device_list;
    std::vector<uint8_t>  wrapped_user_key;      // pro toto zarizeni (113 B)
};
struct DeviceAddCreated {
    Id16     pairing_id{};
    uint64_t expires_at = 0;
};
// Nove zarizeni: kod z telefonu prijat, parovaci kod je spocitany - ukazat uzivateli k porovnani.
struct DeviceAddCodeReady {
    Id16                  pairing_id{};
    crypto::P256PublicKey user_public_key{};
    secure::Fingerprint   pairing_code{};
};
// Nove zarizeni: seznam a klic jsou overene. Vrstva nad automatem je ulozi; automat hned posle
// `hello` se seznamem (nasleduje HelloCompleted se stavem registered).
struct DeviceAddCompleted {
    Id16                  pairing_id{};
    std::string           user_id;
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  signed_device_list;
    std::vector<uint8_t>  wrapped_user_key;      // prazdne u telefonu
};
// Nove zarizeni: pridani skoncilo bez vysledku.
enum class DeviceAddEnd : uint8_t { Rejected, Expired, Discarded };
struct DeviceAddEnded {
    Id16         pairing_id{};
    DeviceAddEnd end = DeviceAddEnd::Rejected;
    std::string  discard_reason;                 // u Discarded: hodnota vyctu device_add_discard
};
// Schvalujici pocitac: prisla zadost o pridani; parovaci kod ukazat uzivateli.
struct DeviceAddRequested {
    Id16                    pairing_id{};
    std::string             device_name;
    DeviceClass             device_class = DeviceClass::Computer;
    DeviceId                new_device_id{};
    std::string             client_address;
    uint64_t                requested_at = 0;
    uint64_t                expires_at = 0;
    secure::Fingerprint     pairing_code{};
    std::optional<DeviceId> replaces_device_id;  // napoveda relay; co se nahradi, urci podpis seznamu
};
// Schvalujici pocitac: relay prijal rozhodnuti tohoto pocitace.
struct DeviceAddDecided {
    Id16 pairing_id{};
    bool approved = false;
};
// Schvalujici pocitac: o zadosti rozhodl jiny pocitac nebo vyprsela.
struct DeviceAddResolvedElsewhere {
    Id16                    pairing_id{};
    DeviceAddOutcome        outcome = DeviceAddOutcome::Rejected;
    std::optional<DeviceId> resolved_by_device_id;
};
// Drzeny seznam se zmenil (ulozit).
struct DeviceListChanged {
    std::vector<uint8_t> signed_device_list;
    uint32_t             version = 0;
};
struct DevicesStatusReceived {
    std::vector<DeviceStatus> devices;
};
// Relay vydal token datove nohy (volajici).
struct ConnectAccepted {
    DeviceId     target_device_id{};
    Id16         session_id{};
    SessionToken session_token{};
    std::string  leg_node;
    std::string  application;
};
// Jine zarizeni uctu se chce spojit (cil); zadost uz prosla kontrolami automatu.
struct IncomingSessionReceived {
    Id16         session_id{};
    DeviceId     from_device_id{};
    std::string  application;
    SessionToken session_token{};
    std::string  leg_node;
};
// Spojeni skoncilo; automat se dal nepouziva.
struct ConnectionClosed {
    CloseReason reason = CloseReason::None;
};
// Pozvanky kontaktu a odebrani hrany kontaktu.
struct InviteCreated {
    InviteHandle handle{};
    uint32_t     expires_in = 0;
};
struct InviteCancelCompleted {
    InviteHandle handle{};
};
struct InviteFetched {
    InviteHandle         handle{};
    std::vector<uint8_t> box;
    uint32_t             expires_in = 0;
};
struct InviteAccepted {
    InviteHandle handle{};
    uint32_t     expires_in = 0;
};
struct InviteCompleted {
    InviteHandle handle{};
};
struct InviteRejected {
    InviteHandle handle{};
};
struct InviteStatusReceived {
    InviteHandle  handle{};
    InviteOutcome outcome = InviteOutcome::Pending;
    uint32_t      expires_in = 0;
};
struct InviteRequestReceived {
    InviteHandle         handle{};
    std::vector<uint8_t> box;
    uint32_t             expires_in = 0;
};
struct InviteResultReceived {
    InviteHandle  handle{};
    InviteOutcome outcome = InviteOutcome::Done;
};
struct InviteCancelledReceived {
    InviteHandle handle{};
};
struct ContactRemoved {
    std::string peer_user_id;
};
struct GroupEdgesSynced {
    std::string group_id;
    bool        remove = false;
};

using ClientEvent = std::variant<HelloCompleted, OperationFailed, RegistrationCreated, RegistrationEmailConfirmed,
                                 RegistrationExpired, RegistrationCancelled, RegistrationCompleted, DeviceAddCreated,
                                 DeviceAddCodeReady, DeviceAddCompleted, DeviceAddEnded, DeviceAddRequested,
                                 DeviceAddDecided, DeviceAddResolvedElsewhere, DeviceListChanged, DevicesStatusReceived,
                                 ConnectAccepted, IncomingSessionReceived, ConnectionClosed,
                                 InviteCreated, InviteCancelCompleted, InviteFetched, InviteAccepted, InviteCompleted,
                                 InviteRejected, InviteStatusReceived, InviteRequestReceived, InviteResultReceived,
                                 InviteCancelledReceived, ContactRemoved, GroupEdgesSynced>;
// Jmeno udalosti ("hello_completed", "operation_failed", ...). Vlakno: libovolne, RT-SAFE.
const char* clientEventName(const ClientEvent& event) noexcept;

// ---- Automat ---------------------------------------------------------------------------------------

// Zaznam jednoho overeneho zarizeni ciziho kontaktu (meziuctova relace).
struct ContactPeer {
    secure::DeviceId                     device_id{};
    crypto::P256PublicKey                signing_public_key{};
    std::array<uint8_t, 32>              user_fp{};
    std::optional<crypto::P256PublicKey> key_agreement_public_key;
    std::string                          user_id;
};

class ControlClient {
public:
    struct Config {
        crypto::X25519PublicKey      service_key{};           // verejny klic relay z `compat`
        crypto::DeviceKeys*          device_keys = nullptr;   // identita zarizeni; musi prezit automat
        secure::RandomSource*        random = nullptr;        // nullptr = system
        log::Logger*                 logger = nullptr;        // nullptr = nelogovat
        std::string                  realm;
        DeviceInfo                   device_info;
        std::optional<ClientAccount> account;                 // zarizeni uz je registrovane
        std::vector<uint16_t>        protocol_versions = {kControlProtocolVersion};   // verze ridicich zprav
        ControlTiming                timing;
        bool                         record_messages = false; // zaznam otevrenych zprav (testy)
        // Aplikace, jejichz prichozi relace prijme zarizeni s roli `client` (jine automat odmitne sam
        // s duvodem role_client, at relay pusti cokoli). Prazdne = zadne. Volbu dava aplikace.
        std::vector<std::string>     client_role_applications;
        // Aplikace povolene pro cizi kontakty (vychozi prazdne = cizi ucty se vzdy odmitnou).
        std::vector<std::string>     contact_applications;
        // Registr overenych zarizeni cizich kontaktu.
        std::vector<ContactPeer>     contact_peers;
        // Politika realmu: smi zarizeni tridy Phone drzet obaleny uzivatelsky klic a schvalovat pridani?
        // Vychozi false (jen Computer); realmy, ktere to vyzaduji, nastavi true.
        bool                         allow_phone_user_key = false;
    };

    enum class State : uint8_t {
        Handshake,   // obal relay
        Hello,       // `hello` odeslano, ceka se na vysledek
        Ready,       // `hello` vyrizeno, jdou operace
        Closed,
    };

    // Zalozi automat a pripravi prvni zpravu obalu relay (takeOutput()).
    // Chyba: InvalidArgument (chybi identita, realm nebo device_info nesplnuji schema, drzeny
    // seznam uctu neprojde pravidly prijeti), Internal.
    static Result<std::unique_ptr<ControlClient>> create(const Config& config, uint64_t now_ms);
    ~ControlClient();

    // ---- Transport ----
    // Bajty prijate ze site. Chyba jen pri selhani obalu relay (automat je pak Closed); chybne
    // ridici zpravy automat vyridi sam (bye + ConnectionClosed).
    Status receive(ByteView bytes, uint64_t now_ms);
    // Bajty k odeslani do site (vyprazdni frontu).
    std::vector<uint8_t> takeOutput();
    // Casovace: mez handshaku, `ping`, 60 s ticha. Volat aspon jednou za sekundu nebo v case nextWakeMs().
    void tick(uint64_t now_ms);
    // Kdy nejpozdeji zavolat tick() (milisekundy od epochy); 0 = automat je zavreny.
    uint64_t nextWakeMs() const noexcept;
    // Transport skoncil: Peer (protejsek zavrel), Network (chyba site) nebo ProtocolViolation
    // (protejsek porusil protokol transportu, napr. textova zprava WebSocketu; v logu `protocol_error`).
    void transportClosed(CloseReason reason = CloseReason::Peer);
    // Posle `bye` (shutdown) a automat zavre.
    void close();
    // Totez s casem volani (jednotny tvar operaci; cas je jen pro vrstvy, ktere ho zapisuji do logu).
    void transportClosed(CloseReason reason, uint64_t now_ms);
    void close(uint64_t now_ms);

    // Udalosti v poradi vzniku (vyprazdni frontu).
    std::vector<ClientEvent> takeEvents();
    // Zaznam otevrenych zprav (jen s Config::record_messages; vyprazdni frontu).
    std::vector<WireMessage> takeWireMessages();

    // ---- Stav ----
    State       state() const noexcept { return state_; }
    CloseReason closeReason() const noexcept { return close_reason_; }
    secure::HandshakeFailure handshakeFailure() const noexcept;
    bool        isRegistered() const noexcept { return registered_; }
    const DeviceId& deviceId() const noexcept;
    const std::string& userId() const noexcept { return user_id_; }
    // Drzeny seznam zarizeni uctu, nebo nullptr (zarizeni zadny ucet nema).
    const identity::DeviceListKeeper* deviceList() const noexcept { return keeper_.get(); }

    // ---- Registrace (R1; jen neregistrovane zarizeni ve stavu Ready) ----
    // Posle `register`. E-mail se prevede na mala pismena. Vysledek: RegistrationCreated.
    Status startRegistration(std::string_view email, uint64_t now_ms);
    // Posle `register_confirm` s kodem z telefonu. Po prijeti automat sam vytvori uzivatelsky klic
    // a prvni seznam a posle `account_init`. Vysledek: RegistrationCompleted.
    Status confirmRegistration(std::string_view totp_code, uint64_t now_ms);
    // Posle `register_cancel`. Vysledek: RegistrationCancelled.
    Status cancelRegistration(uint64_t now_ms);

    // ---- Pridani zarizeni: nove zarizeni (R2) ----
    // Posle `device_add_request` s podepsanym dohodovym klicem. Vysledek: DeviceAddCreated.
    Status startDeviceAdd(std::string_view email, uint64_t now_ms);
    // Posle `device_add_confirm`. Vysledek: DeviceAddCodeReady (parovaci kod k porovnani).
    Status confirmDeviceAdd(std::string_view totp_code, uint64_t now_ms);
    // Uzivatel potvrdil parovaci kod na tomto zarizeni. Teprve pak automat prijme seznam a klic
    // z `device_add_result` (DeviceAddCompleted).
    Status confirmPairingCode(uint64_t now_ms);
    // Uzivatel parovaci kod nepotvrdil: vysledek pridani se zahodi (DeviceAddEnded / Discarded).
    Status discardDeviceAdd();
    // Totez s casem volani (jednotny tvar operaci; cas je jen pro vrstvy, ktere ho zapisuji do logu).
    Status discardDeviceAdd(uint64_t now_ms);

    // ---- Pridani zarizeni: schvalujici pocitac (R2) ----
    // Uzivatel potvrdil parovaci kod zadosti: automat podepise novou verzi seznamu, obali
    // uzivatelsky klic pro nove zarizeni (pocitac) a posle `device_add_approve`. Na `stale_list`
    // podepise znovu nad seznamem z `device_list_update`. Vysledek: DeviceAddDecided.
    Status approveDeviceAdd(const Id16& pairing_id, uint64_t now_ms);
    // Posle `device_add_reject`. Vysledek: DeviceAddDecided.
    Status rejectDeviceAdd(const Id16& pairing_id, uint64_t now_ms);

    // ---- Spojeni (R4) ----
    // Aktualizuje seznam overenych zarizeni cizich kontaktu pro meziuctove relace.
    void setContactPeers(std::vector<ContactPeer> peers);
    // Posle `connect` na zarizeni z drzeneho seznamu (nebo kontaktu pro povolenou aplikaci). Vysledek: ConnectAccepted.
    // Chyba: InvalidArgument (cil neni v seznamu, je to toto zarizeni, spatne jmeno aplikace).
    // Odpovedi relay `invalid` / `not_allowed` prichazeji jako OperationFailed (kryji testy knihovny).
    Status connect(const DeviceId& target_device_id, std::string_view application, uint64_t now_ms);

    // ---- Pozvanky kontaktu a sprava hran (registrovane zarizeni ve stavu Ready) ----
    // Velikost boxu musi byt 1..kInviteBoxMaxBytes (16 KiB).
    Status createInvite(const InviteHandle& handle, ByteView box, uint64_t now_ms);
    Status cancelInvite(const InviteHandle& handle, uint64_t now_ms);
    Status fetchInvite(const InviteHandle& handle, uint64_t now_ms);
    Status acceptInvite(const InviteHandle& handle, ByteView box, uint64_t now_ms);
    Status completeInvite(const InviteHandle& handle, uint64_t now_ms);
    Status rejectInvite(const InviteHandle& handle, uint64_t now_ms);
    Status queryInviteStatus(const InviteHandle& handle, uint64_t now_ms);
    Status removeContact(std::string_view peer_user_id, uint64_t now_ms);
    Status syncGroupEdges(std::string_view group_id, const std::vector<std::string>& member_user_ids, bool remove,
                          uint64_t now_ms);

    // ---- Relace mezi zarizenimi (datova noha; device_session.h) ----
    // Konfigurace relace z vysledku `connect` (volajici) nebo z oznameni `incoming_session` (cil):
    // token, id protejsku, identita, ucet a kopie drzeneho seznamu. Relace je pak na automatu
    // nezavisla (vlastni drzitel seznamu, smi bezet na jinem vlakne i prezit toto spojeni).
    // Chyba: InvalidArgument (zarizeni neni registrovane nebo nedrzi seznam).
    Result<DeviceSession::Config> sessionConfig(const ConnectAccepted& accepted) const;
    Result<DeviceSession::Config> sessionConfig(const IncomingSessionReceived& incoming) const;
    // Zalozi relaci jednim krokem (sessionConfig + DeviceSession::create). Chyby jako
    // DeviceSession::create.
    Result<std::unique_ptr<DeviceSession>> openSession(const ConnectAccepted& accepted, uint64_t now_ms) const;
    Result<std::unique_ptr<DeviceSession>> openSession(const IncomingSessionReceived& incoming, uint64_t now_ms) const;
    // Seznam, ktery relace prijala od protejsku (SessionDeviceListChanged): pouzije pravidla
    // prijeti; novejsi seznam se stane drzenym (DeviceListChanged) a relay ho dostane s pristim
    // `hello`. Chyba: InvalidArgument (zarizeni neni registrovane).
    Status acceptPeerDeviceList(ByteView signed_device_list, uint64_t now_ms);

    // Posle `hello` znovu (stav zarizeni se vyhodnoti znovu). Vysledek: HelloCompleted.
    Status sendHello(uint64_t now_ms);

    // ---- Zmena seznamu zarizeni (jen pocitac, ktery drzi uzivatelsky klic) ----
    // Podepise novou verzi seznamu bez zarizeni `device_id` (odvolani), prijme ji jako drzenou
    // (DeviceListChanged) a posle ji relay v novem `hello` (HelloCompleted); relay ji rozesle
    // ostatnim zarizenim a spojeni odvolaneho ukonci `bye` s duvodem `revoked`.
    // POZOR: odvolany pocitac dal zna uzivatelsky klic (docs/ap/design.md, R3); soubezna zmena
    // seznamu ze dvou pocitacu skonci rozdvojenim (relay prevezme jen prvni).
    // Chyba: InvalidArgument (stav automatu, `hello` je na ceste, zarizeni nedrzi uzivatelsky
    // klic, cil je toto zarizeni), NotFound (zarizeni v seznamu neni), Device / Internal.
    Status revokeDevice(const DeviceId& device_id, uint64_t now_ms);
    // Totez pro nove jmeno zarizeni `device_id` v seznamu. Je-li to toto zarizeni, nese nove jmeno
    // i `device_info` dalsich `hello`. Chyby jako revokeDevice, navic InvalidArgument (jmeno
    // nesplnuje format, je stejne, nebo ho nese jine zarizeni).
    Status renameDevice(const DeviceId& device_id, std::string_view name, uint64_t now_ms);

private:
    struct OutstandingRequest {
        MessageType          type = MessageType::Ping;
        std::vector<uint8_t> id;            // registration_id / pairing_id / target_device_id / group_id
        std::string          application;   // jen pro Connect
        bool                 remove = false; // jen pro GroupEdgesSync
    };
    enum class RegistrationStep : uint8_t { None, Requested, WaitingEmail, WaitingCode, CodeSent, InitSent, CancelSent };
    enum class DeviceAddStep : uint8_t { None, Requested, WaitingCode, CodeSent, WaitingApproval };
    struct Approval {
        DeviceAddPending request;
        DeviceId         new_device_id{};
        bool             decision_sent = false;
        bool             approve = false;
        bool             resign_on_update = false;
        uint32_t         based_on_version = 0;
        std::vector<uint8_t> signed_list;   // odeslana nova verze
    };

    ControlClient() = default;

    void     emit(ClientEvent event);
    void     log(events::EventId id, std::initializer_list<events::Field> fields);
    Status   requireReady(bool registered) const;
    Result<uint32_t> sendRequest(RequestBody body, std::vector<uint8_t> id, uint64_t now_ms);
    void     sendPlain(const Result<std::vector<uint8_t>>& plaintext);
    void     collectOutput();
    void     sendErrorReply(uint32_t request_id, ProtocolError code);
    void     rejectMessage(const char* reason);
    void     finish(CloseReason reason, std::optional<ByeReason> bye);
    Hello    makeHello() const;
    Status   doSendHello(uint64_t now_ms);
    Result<DeviceSession::Config> makeSessionConfig(SessionRole role, const Id16& session_id, const SessionToken& session_token,
                                                    const DeviceId& peer_device_id, const std::string& leg_node,
                                                    const std::string& application) const;

    void handleMessage(ByteView plaintext, uint64_t now_ms);
    void handleResponse(const Response& response, uint64_t now_ms);
    void handleResult(const OutstandingRequest& request, const ResultBody& result, uint64_t now_ms);
    void handleError(const OutstandingRequest& request, const ErrorInfo& error, uint64_t now_ms);
    void handleNotification(const Notification& notification, uint64_t now_ms);
    void handleHelloResult(const HelloResult& result, uint64_t now_ms);
    void handleDeviceAddResult(const DeviceAddResult& result, uint64_t now_ms);
    void handleDeviceAddPending(const DeviceAddPending& pending, uint64_t now_ms);
    void handleListUpdate(const std::vector<uint8_t>& signed_device_list, uint64_t now_ms);
    void handleListUpdate(const std::vector<uint8_t>& signed_device_list, identity::ListSource source, uint64_t now_ms);

    Status sendAccountInit(uint64_t now_ms);
    void   completeRegistration();
    void   pairingCodeKnown(const crypto::P256PublicKey& user_public_key);
    void   tryCompleteDeviceAdd(uint64_t now_ms);
    void   discardResult(const char* reason);
    void   endDeviceAdd(DeviceAddEnd end, const char* reason);
    Status signAndSendApproval(Approval& approval, uint64_t now_ms);
    Result<crypto::SecretBytes> userPrivateKey();
    Status publishList(const Result<identity::SignedListResult>& list, uint64_t now_ms);
    bool   adoptList(const std::vector<uint8_t>& signed_device_list, identity::ListSource source);

    const ContactPeer* findContactPeer(const DeviceId& device_id) const noexcept;
    bool               isContactApplication(std::string_view application) const noexcept;

    State                                   state_ = State::Handshake;
    CloseReason                             close_reason_ = CloseReason::None;
    Config                                  config_;
    std::unique_ptr<secure::RelayChannelClient> channel_;
    std::unique_ptr<identity::DeviceListKeeper> keeper_;
    std::vector<uint8_t>                    output_;
    std::vector<ClientEvent>                events_;
    std::vector<WireMessage>                wire_;
    std::map<uint32_t, OutstandingRequest>  requests_;
    uint32_t                                next_request_id_ = 1;
    uint64_t                                last_received_ms_ = 0;
    uint64_t                                last_ping_ms_ = 0;
    uint64_t                                created_ms_ = 0;
    bool                                    hello_outstanding_ = false;

    bool                  had_account_ = false;        // zarizeni prislo s uctem z disku
    bool                  registered_ = false;
    std::string           user_id_;
    crypto::P256PublicKey user_public_key_{};
    std::vector<uint8_t>  wrapped_user_key_;           // obaleny uzivatelsky klic tohoto zarizeni

    // Registrace.
    RegistrationStep    registration_step_ = RegistrationStep::None;
    Id16                registration_id_{};
    std::string         registration_email_;
    std::string         registration_user_id_;
    crypto::SecretBytes new_user_private_key_;
    crypto::P256PublicKey new_user_public_key_{};
    std::vector<uint8_t> new_signed_list_;

    // Pridani zarizeni (nove zarizeni).
    DeviceAddStep         device_add_step_ = DeviceAddStep::None;
    Id16                  pairing_id_{};
    crypto::P256PublicKey pairing_user_public_key_{};
    bool                  pairing_code_confirmed_ = false;
    std::optional<DeviceAddResult> pairing_result_;

    // Pridani zarizeni (schvalujici pocitac): zadosti podle pairing_id.
    std::map<Id16, Approval> approvals_;
};

}  // namespace ithaca::ap::control
