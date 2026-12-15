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
#include <ithaca/ap/identity/contact_directory.h>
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
    std::string  application;   // aplikace z pozadavku (jde do prologu ap obalu); prazdna jen u rucne slozene udalosti
};
// Jine zarizeni uctu nebo kontaktu se chce spojit (cil); zadost uz prosla kontrolami automatu.
struct IncomingSessionReceived {
    Id16         session_id{};
    DeviceId     from_device_id{};
    std::string  application;
    SessionToken session_token{};
    std::string  leg_node;
    std::string  peer_user_id;   // prazdne = zarizeni vlastniho uctu; jinak user_id kontaktu (z ContactDirectory, ne od relay)
};
// Spojeni skoncilo; automat se dal nepouziva.
struct ConnectionClosed {
    CloseReason reason = CloseReason::None;
};

// ---- Uvod do kontaktu (osobni pozvanka; docs/protocols/ap-messages.md, kap. 8) ----
// Pozvanka vznikla; `expires_in` = zbyvajici sekundy platnosti QR podle hodin relay.
struct InviteCreated {
    InviteHandle handle{};
    uint32_t     expires_in = 0;
};
// Relay pozvanku zrusil na zadost tohoto zarizeni.
struct InviteCancelDone {
    InviteHandle handle{};
};
// Box zakladatele (box_a) z relay; pozvanka zustava platna (fetch ji nespotrebuje).
struct InviteFetched {
    InviteHandle         handle{};
    std::vector<uint8_t> box;
};
// Relay predal box_b zakladateli; `expires_in` = zbyvajici sekundy na schvaleni.
struct InviteAccepted {
    InviteHandle handle{};
    uint32_t     expires_in = 0;
};
// Odmitnuti zakladatelem je potvrzeno.
struct InviteRejectDone {
    InviteHandle handle{};
};
// Schvaleni je potvrzene a relay vytvoril hranu mezi ucty.
struct InviteApproved {
    InviteHandle handle{};
};
struct InviteStatusReceived {
    InviteHandle handle{};
    InviteState  state = InviteState::Waiting;
    uint32_t     expires_in = 0;   // jen Waiting
};
// Hrana s uctem `user_id` je smazana (obema stranam, nikomu se to neoznamuje).
struct ContactRemoved {
    std::string user_id;
};
struct ContactListReceived {
    std::vector<ContactEntry> contacts;
};
// Zakladatel: nekdo pozvanku prijal (`box` = box_b, `expires_in` = sekundy na schvaleni).
struct InviteRequested {
    InviteHandle         handle{};
    std::vector<uint8_t> box;
    uint32_t             expires_in = 0;
};
// Zakladatel: relay pozvanku zrusil (nove QR stejneho uctu ji nahradilo).
struct InviteCancelledByRelay {
    InviteHandle handle{};
};
// Ten, kdo pozvanku prijal: jak skoncila.
struct InviteResultReceived {
    InviteHandle  handle{};
    InviteOutcome outcome = InviteOutcome::Done;
};

using ClientEvent = std::variant<HelloCompleted, OperationFailed, RegistrationCreated, RegistrationEmailConfirmed,
                                 RegistrationExpired, RegistrationCancelled, RegistrationCompleted, DeviceAddCreated,
                                 DeviceAddCodeReady, DeviceAddCompleted, DeviceAddEnded, DeviceAddRequested,
                                 DeviceAddDecided, DeviceAddResolvedElsewhere, DeviceListChanged, DevicesStatusReceived,
                                 ConnectAccepted, IncomingSessionReceived, ConnectionClosed, InviteCreated,
                                 InviteCancelDone, InviteFetched, InviteAccepted, InviteRejectDone, InviteApproved,
                                 InviteStatusReceived, ContactRemoved, ContactListReceived, InviteRequested,
                                 InviteCancelledByRelay, InviteResultReceived>;
// Jmeno udalosti ("hello_completed", "operation_failed", ...). Vlakno: libovolne, RT-SAFE.
const char* clientEventName(const ClientEvent& event) noexcept;

// ---- Automat ---------------------------------------------------------------------------------------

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
        // Kontakty (relace mezi ucty): registr pripnutych klicu a seznamu kontaktu (musi prezit automat) a
        // aplikace, ktere smi zarizeni od kontaktu prijmout a kontaktum nabidnout. Prazdne `contact_applications`
        // nebo chybejici registr = relace od cizich uctu se odmitaji vzdy (`not_contact`), `connectContact` nejde.
        identity::ContactDirectory*  contacts = nullptr;
        std::vector<std::string>     contact_applications;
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
    // Posle `connect` na zarizeni z drzeneho seznamu. Vysledek: ConnectAccepted.
    // Chyba: InvalidArgument (cil neni v seznamu, je to toto zarizeni, spatne jmeno aplikace).
    // Odpovedi relay `invalid` / `not_allowed` prichazeji jako OperationFailed (kryji testy knihovny).
    Status connect(const DeviceId& target_device_id, std::string_view application, uint64_t now_ms);
    // Jako connect, ale cil je zarizeni JINEHO uctu (kontakt): nemusi byt v drzenem seznamu. Relay pusti
    // spojeni jen po hrane mezi ucty, jen v realmu s touto funkci a jen na zarizeni online; jinak
    // OperationFailed `not_allowed` (stejna odpoved pro cizi, neexistujici i bez hrany). Samotny `connect` na
    // relay nic nekontroluje (to je vec relay); relaci z vysledku (sessionConfig / openSession) ale automat sestavi
    // jen pro zarizeni kontaktu z Config::contacts a aplikaci z Config::contact_applications (jinak InvalidArgument).
    // Prichozi relaci od cizi ucty automat prijme jen od zarizeni kontaktu a jen pro tyto aplikace (jinak ji odmitne
    // s duvodem `not_contact`).
    Status connectContact(const DeviceId& target_device_id, std::string_view application, uint64_t now_ms);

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

    // ---- Uvod do kontaktu (jen registrovane zarizeni; relay je povoli jen v realmech s touto funkci) ----
    // Vsechny jen odeslou pozadavek a vysledek prijde jako udalost; chyby relay jako OperationFailed s
    // `id` = uchyt (8 B) nebo `user_id` (text). `invite_invalid` je jedina odpoved na neexistujici,
    // prosly, zruseny, pouzity i cizi uchyt. Uchyt, box ani tajemstvi se nelogujou.
    // Zalozi pozvanku (nove QR stejneho uctu starou zrusi). Vysledek: InviteCreated.
    Status inviteCreate(const InviteHandle& handle, ByteView box_a, uint64_t now_ms);
    // Zrusi pozvanku. Vysledek: InviteCancelDone.
    Status inviteCancel(const InviteHandle& handle, uint64_t now_ms);
    // Stahne box_a (pozvanku nespotrebuje). Vysledek: InviteFetched.
    Status inviteFetch(const InviteHandle& handle, uint64_t now_ms);
    // Prijme pozvanku a preda box_b zakladateli (prvni doruceny accept pozvanku spotrebuje). Vysledek: InviteAccepted.
    Status inviteAccept(const InviteHandle& handle, ByteView box_b, uint64_t now_ms);
    // Zakladatel odmitne zadost. Vysledek: InviteRejectDone.
    Status inviteReject(const InviteHandle& handle, uint64_t now_ms);
    // Zakladatel schvali; relay vytvori hranu. Vysledek: InviteApproved (az po potvrzeni relay).
    Status inviteDone(const InviteHandle& handle, uint64_t now_ms);
    // Ten, kdo pozvanku prijal, se ptá na jeji osud. Vysledek: InviteStatusReceived.
    Status inviteStatus(const InviteHandle& handle, uint64_t now_ms);
    // Smaze hranu s uctem. Vysledek: ContactRemoved.
    Status contactRemove(std::string_view user_id, uint64_t now_ms);
    // Seznam hran tohoto uctu. Vysledek: ContactListReceived.
    Status contactList(uint64_t now_ms);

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
        std::vector<uint8_t> id;       // registration_id / pairing_id / target_device_id
        std::string          application;   // jen u `connect`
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
    Result<uint32_t> sendRequest(RequestBody body, std::vector<uint8_t> id, uint64_t now_ms, std::string application = {});
    Status           sendConnect(const DeviceId& target_device_id, std::string_view application, uint64_t now_ms);
    bool             contactApplication(std::string_view application) const;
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
    void handleContactResult(const OutstandingRequest& request, const ResultBody& result);
    void handleContactNotification(const Notification& notification);
    Status sendContactRequest(RequestBody body, std::vector<uint8_t> id, const char* operation, uint64_t now_ms);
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
