// @component ap_device
// @purpose   Fasada L6: Device - jedno zarizeni nad profilem na disku, ridicim spojenim a relacemi; registrace, pridani zarizeni, seznam zarizeni, spojeni a prichozi relace, udalosti frontou, vse se samo uklada do profilu.
// @depends   core, log, ap_secure, ap_identity, ap_control, ap_transport, ap_connection, ap_profile
// @thread    any
//
// Jedina trida, kterou potrebuje aplikace (prikazova radka, okno, sluzba na pozadi):
//
//   auto device = Device::open({.directory = "C:/profily/a"});     // profil se zalozi nebo nacte a zamkne
//   device.value()->connect();                                      // compat, pripnuti klice sluzby, ridici spojeni
//   device.value()->waitConnected(20000);                           // `hello` vyrizeno
//   device.value()->registerAccount("tomas@firma.cz");              // -> udalost RegistrationStarted (kod k porovnani)
//   for (auto& event : device.value()->waitEvents(1000)) ...        // RegistrationEmailConfirmed -> zeptat se na kod
//   device.value()->completeRegistration("123456");                 // -> RegistrationCompleted (ucet je v profilu)
//   auto session = device.value()->connectTo(peer_id, "aptest", 30000);   // relace mezi zarizenimi
//   session.value()->send(data);  session.value()->receive(1000);  session.value()->close();
//
// Co fasada dela sama: pri connect() se zepta relay na `compat` a klic sluzby pripne do profilu
// (zmena pripnuteho klice = chyba VerificationFailed, spojeni se neotevre); ucet po registraci a po
// pridani zarizeni, kazdy novejsi seznam zarizeni (pres pravidla prijeti) a zmenu jmena tohoto
// zarizeni v seznamu zapise do profilu driv, nez o nich vyda udalost. Po vypadku se ridici
// spojeni navazuje samo (ControlConnection).
//
// Vlakna: metody smi volat libovolne vlakno. Fasada ma jedno vlakno sluzby (cte udalosti ridiciho
// spojeni, uklada, plni frontu udalosti); z nej se do aplikace nic nevola - udalosti se ctou
// frontou s cekanim (waitEvents). Blokuji jen connect() (dotaz compat), waitConnected(),
// connectTo() a metody relace s casovou mezi. NENI RT-SAFE.
// Tajemstvi (kody z telefonu, tokeny nohy, klice) fasada neloguje ani nevydava v udalostech;
// parovaci kod a kod registrace jsou urcene k zobrazeni.
// Sluzba na pozadi: jeden proces drzi Device (profil je zamceny) a okno i prikazova radka se ho
// ptaji pres mistni IPC - rozhrani teto tridy je uz tvar takoveho IPC (dotazy na snimek stavu,
// prikazy, fronta udalosti); IPC samo zatim neni.
#pragma once

#include <ithaca/ap/connection/control_connection.h>
#include <ithaca/ap/connection/session_connection.h>
#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/identity/contact_directory.h>
#include <ithaca/ap/profile/profile.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/ap/transport/transport_options.h>
#include <ithaca/core/result.h>
#include <ithaca/log/log.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ithaca::ap::device {

// ---- Udalosti fasady ---------------------------------------------------------------------------------

// Stav spojeni s relay se zmenil (snimek je ve status()). `detail` anglicky pro log.
struct ConnectionChanged {
    connection::ControlConnection::LinkPhase link = connection::ControlConnection::LinkPhase::Connecting;
    bool                 connected = false;   // `hello` je vyrizene, jdou operace
    control::CloseReason close_reason = control::CloseReason::None;
    std::string          detail;
};
// `hello` vyrizeno. `registered` = relay zna zarizeni jako clena uctu.
struct Connected {
    bool registered = false;
};
// Profil drzi ucet, ale relay zarizeni v uctu nezna (odvolano nebo ucet zalozen znovu). Profil
// zustava (stav `lost`); novy zacatek je requestDeviceAdd() nebo resetAccount().
struct AccountLost {};
// Registrace: relay poslal e-mail; `registration_code` (4 cislice) porovna uzivatel se strankou.
struct RegistrationStarted {
    std::string registration_code;
    uint64_t    expires_at = 0;
};
// Uzivatel potvrdil e-mail: zeptat se na kod z telefonu a zavolat completeRegistration().
struct RegistrationEmailConfirmed {
    uint64_t expires_at = 0;
};
// Ucet je zalozeny a ulozeny v profilu. `safety_code` = otisk uzivatelskeho klice.
struct RegistrationCompleted {
    std::string         user_id;
    secure::Fingerprint safety_code{};
};
// Registrace skoncila bez uctu: "expired" nebo "cancelled".
struct RegistrationEnded {
    std::string reason;
};
// Pridani tohoto zarizeni: zadost je u relay; zeptat se na kod z telefonu (confirmDeviceAdd()).
struct DeviceAddStarted {
    uint64_t expires_at = 0;
};
// Pridani tohoto zarizeni: parovaci kod k porovnani se schvalujicim pocitacem; pak
// confirmPairingCode() nebo discardDeviceAdd().
struct PairingCodeReady {
    secure::Fingerprint pairing_code{};
};
// Toto zarizeni je v uctu; ucet je ulozeny v profilu.
struct DeviceAddCompleted {
    std::string         user_id;
    secure::Fingerprint safety_code{};
};
// Pridani tohoto zarizeni skoncilo bez vysledku: "rejected", "expired" nebo "discarded".
struct DeviceAddEnded {
    std::string reason;
};
// Schvalujici pocitac: jine zarizeni zada o pridani do uctu. Parovaci kod ukazat uzivateli; po
// jeho potvrzeni approveDeviceAdd(pairing_id), jinak rejectDeviceAdd(pairing_id).
struct DeviceAddRequested {
    control::Id16                    pairing_id{};
    std::string                      device_name;
    control::DeviceClass             device_class = control::DeviceClass::Computer;
    control::DeviceId                new_device_id{};
    std::string                      client_address;        // od relay, neovereno
    uint64_t                         expires_at = 0;
    secure::Fingerprint              pairing_code{};
    std::optional<control::DeviceId> replaces_device_id;    // napoveda relay
};
// Schvalujici pocitac: zadost je rozhodnuta (timto pocitacem, jinym pocitacem, nebo vyprsela).
struct DeviceAddResolved {
    control::Id16 pairing_id{};
    std::string   outcome;          // "approved", "rejected", "expired"
    bool          by_this_device = false;
};
// Seznam zarizeni nebo jejich stav se zmenil (cti devices()).
struct DevicesChanged {
    uint32_t device_list_version = 0;
};
// Jine zarizeni uctu nebo kontaktu se chce spojit: acceptIncoming(session_id) nebo rejectIncoming(session_id).
struct IncomingSession {
    control::Id16     session_id{};
    control::DeviceId from_device_id{};
    std::string       from_device_name;   // jmeno ze seznamu zarizeni (u kontaktu prazdne: jmeno si urci aplikace)
    std::string       application;
    std::string       peer_user_id;       // prazdne = zarizeni vlastniho uctu; jinak user_id kontaktu (z ContactDirectory)
};
// Relace mezi ucty prinesla novejsi podepsany seznam zarizeni kontaktu: uz je v ContactDirectory, aplikace ho
// ulozi (prijal ho obal proti pripnutemu klici, ne relay).
struct ContactListUpdated {
    std::string          user_id;
    std::vector<uint8_t> signed_device_list;
    uint32_t             version = 0;
};
// Operace skoncila chybou relay. `operation` = jmeno zpravy ("register", "register_confirm",
// "device_add_confirm", "connect", ...), `error` = kod z katalogu ("bad_code", "throttled", ...).
struct OperationFailed {
    std::string       operation;
    std::string       error;
    uint32_t          retry_after = 0;
    control::DeviceId target_device_id{};   // cil odmitnuteho `connect`; u ostatnich operaci nuly
    std::string       application;          // aplikace odmitnuteho `connect` (z connectTo); jinak ""
    std::vector<uint8_t> id;                // uchyt pozvanky (8 B) nebo user_id (text) u operaci uvodu do kontaktu; jinak prazdne
};
// Zmenu se nepodarilo zapsat do profilu nebo ji profil odmitl (napr. rozdvojeny seznam).
struct StorageFailed {
    std::string what;     // "account", "device_list", "settings"
    std::string detail;   // anglicky pro log
};

// Uvod do kontaktu: udalosti jsou stejne jako u ControlClient (docs/protocols/ap-messages.md, kap. 8).
using InviteCreated = control::InviteCreated;
using InviteCancelDone = control::InviteCancelDone;
using InviteFetched = control::InviteFetched;
using InviteAccepted = control::InviteAccepted;
using InviteRejectDone = control::InviteRejectDone;
using InviteApproved = control::InviteApproved;
using InviteStatusReceived = control::InviteStatusReceived;
using ContactRemoved = control::ContactRemoved;
using ContactListReceived = control::ContactListReceived;
using InviteRequested = control::InviteRequested;
using InviteCancelledByRelay = control::InviteCancelledByRelay;
using InviteResultReceived = control::InviteResultReceived;
using Event = std::variant<ConnectionChanged, Connected, AccountLost, RegistrationStarted, RegistrationEmailConfirmed,
                           RegistrationCompleted, RegistrationEnded, DeviceAddStarted, PairingCodeReady, DeviceAddCompleted,
                           DeviceAddEnded, DeviceAddRequested, DeviceAddResolved, DevicesChanged, IncomingSession,
                           OperationFailed, StorageFailed, InviteCreated, InviteCancelDone, InviteFetched, InviteAccepted, InviteRejectDone, InviteApproved, InviteStatusReceived, ContactRemoved, ContactListReceived, InviteRequested, InviteCancelledByRelay, InviteResultReceived, ContactListUpdated>;
// "connection_changed", "connected", "account_lost", "registration_started", ... Vlakno: libovolne, RT-SAFE.
const char* eventName(const Event& event) noexcept;

// ---- Snimky stavu ------------------------------------------------------------------------------------

// Rozpracovana operace tohoto zarizeni.
enum class PendingOperation : uint8_t {
    None,
    RegistrationWaitingEmail,   // ceka se na potvrzeni e-mailu
    RegistrationWaitingCode,    // completeRegistration(kod z telefonu)
    DeviceAddWaitingCode,       // confirmDeviceAdd(kod z telefonu)
    DeviceAddWaitingPairing,    // confirmPairingCode() / discardDeviceAdd()
    DeviceAddWaitingApproval,   // ceka se na schvalujici pocitac
};
// "none", "registration_waiting_email", ... Vlakno: libovolne, RT-SAFE.
const char* pendingOperationName(PendingOperation operation) noexcept;

// Stav zarizeni a sluzby (pro stavovy radek, kartu Sluzba a Nastaveni).
struct DeviceStatus {
    std::string                directory;            // slozka profilu
    std::string                version;              // verze knihovny
    control::DeviceId          device_id{};          // otisk podpisoveho klice zarizeni
    std::string                key_store;            // "software"
    profile::Settings          settings;             // jmeno, trida, role, relay, realm
    profile::RegistrationState registration = profile::RegistrationState::Unregistered;
    std::string                user_id;
    std::optional<secure::Fingerprint> safety_code;  // otisk uzivatelskeho klice
    uint32_t                   device_list_version = 0;
    size_t                     device_count = 0;
    std::optional<profile::ServicePin> service_pin;
    // Spojeni.
    bool                       started = false;      // connect() probehl a spojeni bezi (nebo se navazuje)
    connection::ControlConnection::LinkPhase link = connection::ControlConnection::LinkPhase::Stopped;
    bool                       connected = false;    // `hello` je vyrizene
    std::string                proxy;                // "host:port" proxy, pres kterou jde spojeni; prazdne = napremo
    int                        attempt = 0;
    control::CloseReason       close_reason = control::CloseReason::None;
    PendingOperation           pending = PendingOperation::None;
    std::optional<secure::Fingerprint> pairing_code; // u DeviceAddWaitingPairing a WaitingApproval
};

// Jedno zarizeni uctu: zaznam z podepsaneho seznamu (overeno) a stav od relay (neovereno).
struct DeviceRecord {
    control::DeviceId    device_id{};
    std::string          name;
    control::DeviceClass device_class = control::DeviceClass::Computer;
    uint64_t             added_at = 0;
    bool                 this_device = false;
    // Od relay (`devices_status`), neovereno; `status_known` = relay o zarizeni neco poslal.
    bool                 status_known = false;
    bool                 online = false;
    control::DeviceInfo  info;
    std::vector<control::RecentAddress> recent_addresses;
    // Nahrazujici zarizeni uctu na limitu zarizeni (od relay, neovereno): sekundy do vyrazeni u relay, 0 = uz vyrazeno.
    std::optional<uint32_t> replacement_expires_in;
};

// Zadost o pridani zarizeni, ktera ceka na rozhodnuti tohoto pocitace.
using PendingRequest = DeviceAddRequested;

// Otevrena relace (pro kartu Spojeni a Prichozi).
struct SessionInfo {
    control::Id16     session_id{};
    control::DeviceId peer_device_id{};
    std::string       peer_name;
    std::string       application;
    std::string       peer_user_id;     // prazdne = vlastni ucet; jinak user_id kontaktu
    bool              incoming = false;
    uint64_t          opened_at_ms = 0;
    uint64_t          bytes_sent = 0;
    uint64_t          bytes_received = 0;
    std::string       path = "relay";   // "relay" | "direct <adresa>:<port>"
    std::string       path_reason;      // kdyz path = relay: kod duvodu (viz Session::pathReason), jinak prazdne
    std::string       path_detail;      // kratka anglicka veta k duvodu
};

// Bajty prenesene s jednim zarizenim ve vsech relacich od otevreni Device (i uz skoncenych).
struct PeerTraffic {
    control::DeviceId peer_device_id{};
    uint64_t          bytes_sent = 0;
    uint64_t          bytes_received = 0;
};

// ---- Relace -------------------------------------------------------------------------------------------

class DeviceCore;
class SessionPath;

// Relace s jinym zarizenim uctu (sifrovany proud bajtu od konce ke konci). Vznika z
// Device::connectTo / acceptIncoming; smi prezit Device (profil pak zustava zamceny, dokud relace zije).
// Vlakna: metody smi volat libovolne vlakno; receive() jen jedno vlakno zaroven.
class Session {
public:
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    struct Received {
        std::vector<uint8_t> data;                              // prijata data v poradi (smi byt prazdna)
        bool                 closed = false;                    // relace skoncila a vsechna data jsou prectena
        bool                 clean = false;                     // radne zavreni (zaviraci ramec)
        control::CloseReason reason = control::CloseReason::None;
        std::string          failure;                           // relace se neotevrela: duvod handshaku ("peer_unknown", ...)
    };

    const control::Id16&     sessionId() const noexcept { return info_.session_id; }
    const control::DeviceId& peerDeviceId() const noexcept { return info_.peer_device_id; }
    const std::string&       peerName() const noexcept { return info_.peer_name; }
    const std::string&       application() const noexcept { return info_.application; }
    bool                     incoming() const noexcept { return info_.incoming; }
    // Ucet protejsku: vlastni ucet, nebo kontakt (user_id a otisk jeho pripnuteho uzivatelskeho klice). Plati od
    // vzniku relace; ze zarizeni a registru, ne z udaju relay. `own` = true u relace mezi zarizenimi uctu.
    const control::PeerAccount& peerAccount() const noexcept { return peer_account_; }

    // Ceka, az je protejsek overeny a jdou data. Chyba: Timeout, Io (noha se neotevrela nebo
    // relace skoncila), VerificationFailed (protejsek neprosel overenim - text nese duvod).
    Status   waitOpen(int timeout_ms);
    // Data protejsku; pri zahlcene lince ceka. Chyba: InvalidArgument (relace neni otevrena), Io (skoncila).
    Status   send(control::ByteView data);
    // Ceka nejdele `timeout_ms` (0 = neceka, < 0 = bez meze) na data nebo konec relace.
    Received receive(int timeout_ms);
    // Stav a pocitadla bajtu.
    connection::SessionConnection::State state() const;
    // Cesta dat: "relay" nebo "direct <adresa>:<port>" (plati po otevreni relace).
    std::string path() const;
    // Proc relace nejde primo (jen kdyz path() = "relay" a uz se rozhodlo): kod z vyctu direct_reason
    // katalogu logu - off, not_eligible, recent_failure, busy, helper_refused, helper_not_opened,
    // no_answer, no_address, no_path, internal, cancelled, not_offered (volany: volajici primou cestu
    // nenabidl), relay_first (volany: prvni data prisla po relay). Prazdne = jde primo nebo se
    // nerozhodlo (volany se dozvi cestu s prvnim bajtem). pathDetail() = kratka anglicka veta s cisly.
    std::string pathReason() const;
    std::string pathDetail() const;
    // Radne zavreni. Opakovane volani nic nedela.
    void     close();

private:
    friend class Device;
    Session(std::shared_ptr<DeviceCore> core, std::unique_ptr<connection::SessionConnection> connection, SessionInfo info,
            control::PeerAccount peer_account, std::shared_ptr<SessionPath> path);
    void absorb(connection::SessionConnection::Batch& batch);

    std::shared_ptr<DeviceCore>                    core_;
    std::unique_ptr<connection::SessionConnection> connection_;
    SessionInfo                                    info_;
    control::PeerAccount                           peer_account_;
    std::shared_ptr<SessionPath>                   path_;
    // Vysledek cteni udalosti relace (jen vlakno, ktere vola waitOpen / receive).
    std::vector<uint8_t> buffered_;
    bool                 opened_ = false;
    bool                 ended_ = false;
    bool                 clean_ = false;
    bool                 verification_failed_ = false;
    control::CloseReason reason_ = control::CloseReason::None;
    std::string          failure_;
};

// ---- Zarizeni -----------------------------------------------------------------------------------------

class Device {
public:
    struct Options {
        std::string directory;                 // slozka profilu; prazdna = ITHACA_CONFIG_DIR, jinak vychozi
        bool        create = true;             // false = profil musi existovat
        std::string default_realm;             // realm noveho profilu (voli aplikace); prazdny = vychozi knihovny
        log::Logger* logger = nullptr;         // log udalosti protokolu; nullptr = nelogovat. Musi prezit Device i relace.
        // Bez `logger`: fasada si zalozi vlastni logger a pise do souboru <profil>/ap.log (s rotaci,
        // uroven z nastaveni `log.level`). Tajemstvi se do logu nepisi.
        bool        log_to_profile = false;
        transport::TransportOptions transport; // duvera TLS a casove meze (testy: TlsTrust::testRoot)
        transport::ReconnectPolicy  reconnect{true, 1000, 30000, 0.2};
        // Vola se na kazdem vlaknu spojeni a na vlaknu sluzby pri startu (true) a konci (false).
        std::function<void(bool)>   thread_hook;
        // Aplikace, jejichz prichozi relace prijme zarizeni s roli `client` (vychozi zadne: ap na
        // klientovi nic neprijima). Kdyz neni prazdne, fasada pridava pomocnika prime cesty "direct",
        // aby relace tech aplikaci mohly jit primo. Relay ma vlastni seznam (konfigurace relay
        // `connect.client_role_applications`, pomocnou "direct" pridava stejne).
        std::vector<std::string>    client_role_applications;
        // Aplikace, ktere zarizeni prijme od zarizeni KONTAKTU (jineho uctu, jehoz klic a seznam aplikace vlozila do
        // contacts()) a ktere kontaktum nabidne pres connectContact (vychozi zadne: relace od cizich uctu se
        // odmitaji). Zarizeni s roli `client` prijme aplikaci jen kdyz je i v `client_role_applications`. Pomocne
        // aplikace prime cesty (`direct`, `punch`, `route`) tu byt nesmi: Device::open to odmitne (InvalidArgument);
        // relace s kontaktem jde vzdy pres relay.
        std::vector<std::string>    contact_applications;
    };

    // Otevre (nebo zalozi) profil a zamkne ho; k relay se nepripojuje. Chyby jako profile::Profile::open.
    static Result<std::unique_ptr<Device>> open(Options options);
    // Odpoji se (disconnect()); otevrene relace bezi dal, dokud je aplikace nezavre.
    ~Device();
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    // Heslo k HTTP proxy (jen Basic, s uzivatelem v nastaveni `proxy`): jen v pameti, od pristiho spojeni.
    void setProxyPassword(std::string password);

    // ---- Stav a nastaveni ----
    DeviceStatus status() const;
    // Logger udalosti protokolu: Options::logger, nebo vlastni logger profilu (log_to_profile);
    // nullptr = zarizeni neloguje. Zije stejne dlouho jako Device.
    log::Logger* logger() const noexcept;
    // Zmena nastaveni (klice jako profile::Profile::setSetting). Jmeno zarizeni s uctem se meni pres
    // rename(); relay, realm a jmeno jen kdyz spojeni nebezi. Chyba: InvalidArgument, Io.
    Status setSetting(std::string_view key, std::string_view value);

    // ---- Spojeni s relay ----
    // Dotaz `compat` na relay z nastaveni, pripnuti klice sluzby a start ridiciho spojeni (to se pak
    // navazuje a obnovuje samo; `hello` ohlasi udalost Connected). Blokuje nejdele mez otevreni.
    // Chyba: InvalidArgument (chybi relay, spojeni uz bezi, ucet patri jinemu relay / realmu),
    // VerificationFailed (relay ukazuje jiny klic sluzby, nez je pripnuty, nebo certifikat),
    // Unsupported (relay tuto verzi klienta neprijima), NotFound / Io / Timeout / Busy (dotaz compat).
    Status connect();
    // Ceka na vyrizene `hello`. Chyba: Timeout, Io (spojeni skoncilo a dal se nenavazuje - text nese duvod).
    Status waitConnected(int timeout_ms);
    // Radny konec ridiciho spojeni (`bye`), konec vlakna sluzby. Relace bezi dal.
    void   disconnect();
    // Preskoci cekani na dalsi pokus o spojeni (zmena site). Bez spojeni nic nedela.
    void   reconnectNow();

    // Udalosti v poradi vzniku; ceka nejdele `timeout_ms` (0 = neceka, < 0 = bez meze), dokud aspon jedna neni.
    std::vector<Event> waitEvents(int timeout_ms);

    // ---- Registrace (prvni zarizeni uctu) ----
    // Chyby operaci: Io (spojeni neni otevrene), InvalidArgument (stav automatu, parametr).
    Status registerAccount(std::string_view email);          // -> RegistrationStarted, RegistrationEmailConfirmed
    Status completeRegistration(std::string_view totp_code);  // -> RegistrationCompleted | OperationFailed (bad_code: zkusit znovu)
    Status cancelRegistration();                              // -> RegistrationEnded

    // ---- Pridani tohoto zarizeni k uctu ----
    Status requestDeviceAdd(std::string_view email);          // -> DeviceAddStarted
    Status confirmDeviceAdd(std::string_view totp_code);      // -> PairingCodeReady | OperationFailed
    Status confirmPairingCode();                              // -> DeviceAddCompleted | DeviceAddEnded
    Status discardDeviceAdd();                                // -> DeviceAddEnded (discarded)

    // ---- Schvaleni jineho zarizeni (pocitac uctu) ----
    std::vector<PendingRequest> pendingRequests() const;
    Status approveDeviceAdd(const control::Id16& pairing_id); // -> DeviceAddResolved, DevicesChanged
    Status rejectDeviceAdd(const control::Id16& pairing_id);  // -> DeviceAddResolved

    // ---- Kontakty (registr pro relace mezi ucty) ----
    // Registr kontaktu tohoto zarizeni: aplikace do nej vklada pripnuty uzivatelsky klic a podepsany seznam
    // zarizeni kazdeho kontaktu (`pin`), aktualizuje ho (`update`) a maze (`remove`). Smi ho volat libovolne
    // vlakno. Knihovna z nej rozhoduje o prichozich relacich a overuje s nim protejsek v ap obalu. Zije stejne
    // dlouho jako Device (nic z nej se neuklada do profilu - persistence je vec aplikace).
    identity::ContactDirectory& contacts();
    // Ucet drzeny profilem (user_id, uzivatelsky verejny klic a posledni podepsany seznam zarizeni) - to, co aplikace
    // vklada do baliku pozvanky. nullopt = zarizeni ucet nema.
    std::optional<control::ClientAccount> account() const;

    // ---- Zarizeni uctu ----
    // Zarizeni z drzeneho seznamu se stavem od relay; prazdne, kdyz profil ucet nema.
    std::vector<DeviceRecord> devices() const;
    // Nove jmeno zarizeni v seznamu / odvolani zarizeni (jen pocitac s uzivatelskym klicem; viz
    // ControlClient::renameDevice / revokeDevice). -> DevicesChanged. Chyby navic: NotFound.
    Status rename(const control::DeviceId& device_id, std::string_view name);
    Status revoke(const control::DeviceId& device_id);
    // Smaze ucet z profilu (identita zarizeni zustava). Jen kdyz spojeni nebezi. Chyba: InvalidArgument, Io.
    // ---- Uvod do kontaktu (osobne predana pozvanka; jen registrovane zarizeni, relay realmu musi funkci nabizet) ----
    // Vysledek prijde jako udalost (InviteCreated, InviteFetched, ...), chyba relay jako OperationFailed s `id`
    // = uchyt (8 B) nebo user_id. Chyby: Io (neni spojeni), InvalidArgument.
    Status inviteCreate(const control::InviteHandle& handle, control::ByteView box_a);
    Status inviteCancel(const control::InviteHandle& handle);
    Status inviteFetch(const control::InviteHandle& handle);
    Status inviteAccept(const control::InviteHandle& handle, control::ByteView box_b);
    Status inviteReject(const control::InviteHandle& handle);
    Status inviteDone(const control::InviteHandle& handle);
    Status inviteStatus(const control::InviteHandle& handle);
    Status contactRemove(std::string_view user_id);
    Status contactList();
    Status resetAccount();
    // Zapomene pripnuty klic sluzby (profil bez uctu, spojeni nebezi). Chyba: InvalidArgument, Io.
    Status forgetServiceKey();

    // ---- Relace ----
    // Spoji se se zarizenim uctu: `connect` na relay, datova noha, ap obal. Ceka nejdele
    // `timeout_ms` na token nohy od relay; overeni protejsku pak hlida Session::waitOpen().
    // Chyba: Io (spojeni neni otevrene nebo spadlo), InvalidArgument (cil neni v seznamu, je to toto
    // zarizeni, jmeno aplikace), NotFound (cil je offline), Busy (relay omezuje nebo je nedostupny,
    // nebo uz jedno spojovani s timto cilem bezi), Timeout.
    Result<std::unique_ptr<Session>> connectTo(const control::DeviceId& device_id, std::string_view application, int timeout_ms);
    // Spoji se se zarizenim KONTAKTU (jineho uctu): zarizeni musi byt v seznamu kontaktu v contacts(), aplikace
    // v Options::contact_applications a mezi ucty musi byt hrana (relay; jinak NotFound / Busy podle odpovedi).
    // Relace jde vzdy pres relay; obal overuje protejsek proti pripnutemu klici kontaktu. Chyby jako connectTo;
    // InvalidArgument navic: zarizeni neni zarizeni zadneho kontaktu, aplikace neni pro kontakty povolena.
    Result<std::unique_ptr<Session>> connectContact(const control::DeviceId& device_id, std::string_view application, int timeout_ms);
    // Prijme prichozi relaci z udalosti IncomingSession. Chyba: NotFound (zadost neni nebo vyprsela), Io.
    Result<std::unique_ptr<Session>> acceptIncoming(const control::Id16& session_id);
    // Odmitne ji: noha se neotevre (volajicimu skonci casovou mezi parovani nohy). Chyba: NotFound.
    Status rejectIncoming(const control::Id16& session_id);
    // Prichozi zadosti, ktere cekaji na rozhodnuti, a otevrene relace.
    std::vector<IncomingSession> pendingIncoming() const;
    std::vector<SessionInfo>     sessions() const;
    // Prenesena data po zarizenich (jen obsah relaci, ne ridici spojeni s relay).
    std::vector<PeerTraffic>     traffic() const;

private:
    // connect pres relay a cekani na odpoved (bez otevreni relace); `contact` = cil je zarizeni kontaktu.
    Result<control::ConnectAccepted> requestConnect(const control::DeviceId& device_id, std::string_view application, int timeout_ms,
                                                    bool contact = false);
    Result<std::unique_ptr<Session>> openOutgoing(const control::DeviceId& device_id, std::string_view application, int timeout_ms,
                                                  bool contact);
    explicit Device(std::shared_ptr<DeviceCore> core);

    std::shared_ptr<DeviceCore> core_;
};

}  // namespace ithaca::ap::device
