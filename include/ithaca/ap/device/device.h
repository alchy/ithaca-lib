// @component ap_device
// @purpose   Fasada L6: Device - jedno zarizeni nad profilem na disku, ridicim spojenim a relacemi; registrace, pridani zarizeni, seznam zarizeni, spojeni a prichozi relace, udalosti frontou, vse se samo uklada do profilu.
// @depends   core, log, ap_secure, ap_control, ap_transport, ap_connection, ap_profile
// @thread    any
//
// Jedina trida, kterou potrebuje aplikace (prikazova radka, okno, sluzba na pozadi):
//
//   auto device = Device::open({.directory = "C:/profily/a"});     // profil se zalozi nebo nacte a zamkne
//   device.value()->connect();                                      // compat, pripnuti klice sluzby, ridici spojeni
//   device.value()->waitConnected(20000);                           // `hello` vyrizeno
//   device.value()->registerAccount("tomas@example.test");          // -> udalost RegistrationStarted (kod k porovnani)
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

#include <ithaca/ap/connection/compat.h>
#include <ithaca/ap/connection/control_connection.h>
#include <ithaca/ap/connection/dns_pin.h>
#include <ithaca/ap/connection/session_connection.h>
#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/profile/profile.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/ap/transport/link_runner.h>
#include <ithaca/ap/transport/transport_options.h>
#include <ithaca/core/result.h>
#include <ithaca/log/log.h>

#include <array>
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
// Jine zarizeni uctu se chce spojit: acceptIncoming(session_id) nebo rejectIncoming(session_id).
struct IncomingSession {
    control::Id16     session_id{};
    control::DeviceId from_device_id{};
    std::string       from_device_name;   // jmeno ze seznamu zarizeni
    std::string       application;
};
// Operace skoncila chybou relay. `operation` = jmeno zpravy ("register", "register_confirm",
// "device_add_confirm", "connect", ...), `error` = kod z katalogu ("bad_code", "throttled", ...).
struct OperationFailed {
    std::string       operation;
    std::string       error;
    uint32_t          retry_after = 0;
    control::DeviceId target_device_id{};   // cil odmitnuteho `connect`; u ostatnich operaci nuly
    std::string       application;          // aplikace odmitnuteho `connect` (z connectTo); jinak ""
};
// Zmenu se nepodarilo zapsat do profilu nebo ji profil odmitl (napr. rozdvojeny seznam).
struct StorageFailed {
    std::string what;     // "account", "device_list", "settings"
    std::string detail;   // anglicky pro log
};

// Udalosti pozvanek kontaktu a spravy hran (stejne struktury jako v control::).
using InviteCreated = control::InviteCreated;
using InviteCancelCompleted = control::InviteCancelCompleted;
using InviteFetched = control::InviteFetched;
using InviteAccepted = control::InviteAccepted;
using InviteCompleted = control::InviteCompleted;
using InviteRejected = control::InviteRejected;
using InviteStatusReceived = control::InviteStatusReceived;
using InviteRequestReceived = control::InviteRequestReceived;
using InviteResultReceived = control::InviteResultReceived;
using InviteCancelledReceived = control::InviteCancelledReceived;
using ContactRemoved = control::ContactRemoved;
using GroupEdgesSynced = control::GroupEdgesSynced;

using Event = std::variant<ConnectionChanged, Connected, AccountLost, RegistrationStarted, RegistrationEmailConfirmed,
                           RegistrationCompleted, RegistrationEnded, DeviceAddStarted, PairingCodeReady, DeviceAddCompleted,
                           DeviceAddEnded, DeviceAddRequested, DeviceAddResolved, DevicesChanged, IncomingSession,
                           OperationFailed, StorageFailed, InviteCreated, InviteCancelCompleted, InviteFetched,
                           InviteAccepted, InviteCompleted, InviteRejected, InviteStatusReceived, InviteRequestReceived,
                           InviteResultReceived, InviteCancelledReceived, ContactRemoved, GroupEdgesSynced>;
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

// 6stavova diagnostika brany (spojeni s primarnim / sekundarnim relayem a detekce MITM / neshody pinu).
enum class GatewayState : uint8_t {
    Unconfigured,
    Connecting,
    ConnectedPrimary,
    ConnectedSecondary,
    OfflineRetrying,
    PinMismatchMitm,
};
// "unconfigured", "connecting", "connected_primary", "connected_secondary", "offline_retrying", "pin_mismatch_mitm".
const char* gatewayStateName(GatewayState state) noexcept;

// Stav jednoho kroku 5krokoveho pripojeni k brane (pro klientske dialogy pripojeni / onboarding).
enum class OnboardingStepState : uint8_t {
    Pending,
    Running,
    Ok,
    Warning,
    Failed,
};
// "pending", "running", "ok", "warning", "failed".
const char* onboardingStepStateName(OnboardingStepState state) noexcept;

struct OnboardingStep {
    std::string         id;      // "endpoint" | "https_compat" | "dns_txt" | "pin_key" | "control_hello"
    OnboardingStepState state = OnboardingStepState::Pending;
    std::string         detail;
};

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
    GatewayState               gateway_state = GatewayState::Unconfigured;
    bool                       invisible = false;
    std::string                proxy;                // "host:port" proxy, pres kterou jde spojeni; prazdne = napremo
    int                        attempt = 0;
    control::CloseReason       close_reason = control::CloseReason::None;
    transport::RelayRole       active_relay = transport::RelayRole::Primary;
    // Sticky priznak neshody klice primarniho relay (zustava true i po uspesnem failoveru na overeny sekundarni relay).
    bool                       primary_pin_mismatch = false;
    PendingOperation           pending = PendingOperation::None;
    std::optional<secure::Fingerprint> pairing_code; // u DeviceAddWaitingPairing a WaitingApproval
    // Zdroj overeni verejneho klice brany: "none" | "manual" | "dns_txt" | "dns_txt_dnssec" | "stored" | "tofu".
    std::string                pin_source = "none";
    std::vector<OnboardingStep> onboarding_steps;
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
};

// Zadost o pridani zarizeni, ktera ceka na rozhodnuti tohoto pocitace.
using PendingRequest = DeviceAddRequested;

// Zaznam overeneho zarizeni ciziho kontaktu pro meziuctove relace.
using ContactPeer = control::ContactPeer;

// Otevrena relace (pro kartu Spojeni a Prichozi).
struct SessionInfo {
    control::Id16     session_id{};
    control::DeviceId peer_device_id{};
    std::string       peer_name;
    std::string       application;
    bool              incoming = false;
    uint64_t          opened_at_ms = 0;
    uint64_t          bytes_sent = 0;
    uint64_t          bytes_received = 0;
    std::string       path = "relay";   // "relay" | "direct <adresa>:<port>"
    std::string       path_reason;      // kdyz path = relay: kod duvodu (viz Session::pathReason), jinak prazdne
    std::string       path_detail;      // kratka anglicka veta k duvodu
    // std::nullopt = vlastni ucet; hodnota = overeny user_fp ciziho kontaktu z ContactPeers.
    std::optional<std::array<uint8_t, 32>> peer_account_fp;
};

// Bajty prenesene s jednim zarizenim ve vsech relacich od otevreni Device (i uz skoncenych).
struct PeerTraffic {
    control::DeviceId peer_device_id{};
    uint64_t          bytes_sent = 0;
    uint64_t          bytes_received = 0;
};

// Posledni znamy stav prime cesty (P2P) k jinemu zarizeni (z aktivnich i nedavnych relaci).
struct DirectPathInfo {
    control::DeviceId peer_device_id{};
    std::string       path = "none";   // "direct" | "relay" | "none"
    std::string       endpoint;        // "<adresa>:<port>" kdyz je prima adresa znama
    std::string       reason;          // kdyz path = "relay": kod duvodu (viz Session::pathReason)
    std::string       detail;          // kratka anglicka veta k duvodu
    uint64_t          updated_at = 0;  // unix s; 0 = jeste nezkouseno
    bool              active = false;  // true = prave bezi otevrena relace s timto zarizenim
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
    // std::nullopt = vlastni ucet; hodnota = overeny user_fp ciziho kontaktu z ContactPeers.
    std::optional<std::array<uint8_t, 32>> peerAccountFp() const noexcept { return info_.peer_account_fp; }

    // Ceka, az je protejsek overeny a jdou data. Chyba: Timeout, Io (noha se neotevrela nebo
    // relace skoncila), VerificationFailed (protejsek neprosel overenim - text nese duvod).
    Status   waitOpen(int timeout_ms);
    // Data protejsku; pri zahlcene lince ceka. Chyba: InvalidArgument (relace neni otevrena), Io (skoncila).
    Status   send(control::ByteView data);
    // Ceka nejdele `timeout_ms` (0 = neceka, < 0 = bez meze) na data nebo konec relace.
    Received receive(int timeout_ms);
    // Stav a pocitadla bajtu.
    connection::SessionConnection::State state() const;
    // Pocet bajtu cekajicich na odeslani v podkladove lince (pro anti-HoL watermark).
    size_t   sendBacklogBytes() const noexcept;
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
    friend class DeviceCore;
    Session(std::shared_ptr<DeviceCore> core, std::unique_ptr<connection::SessionConnection> connection, SessionInfo info,
            std::shared_ptr<SessionPath> path);
    void absorb(connection::SessionConnection::Batch& batch);

    std::shared_ptr<DeviceCore>                    core_;
    std::shared_ptr<connection::SessionConnection> connection_;
    SessionInfo                                    info_;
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
        // Volitelne vnejsi klice zarizeni (HW uloziste / Secure Enclave / TPM / Keystore).
        // nullptr = vychozi softwarove uloziste v souboru ap.device_keys.
        std::shared_ptr<crypto::DeviceKeys> device_keys;
        // Volitelne jmeno vnejsiho uloziste klicu (prazdne = "external" pri device_keys != nullptr).
        std::string external_key_store_name;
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
        // Aplikace povolene pro meziuctove relace s cizimi kontakty (vychozi prazdne = cizi ucty se
        // vzdy odmitnou; aplikace vyzadujici meziuctovy chat nastavi napr. {"chat"}).
        std::vector<std::string>    contact_applications;
        // Zero-TOFU pin verejneho X25519 klice primarniho relay. Je-li nastaven, connect()
        // okamzite selze s VerificationFailed pri jakemkoli nesouladu (zadny TOFU fallback).
        std::optional<std::array<uint8_t, 32>> primary_service_key_pin;
        // Zero-TOFU vynuceni (vychozi true!): connect() selze s VerificationFailed, pokud neni klic overen
        // z rucniho pinu, ulozeneho pinu v profilu ani z DNS TXT zaznamu `_ap.<host>` (`v=ap1`).
        bool                        require_service_key_pin = true;
        // Pouze pro lokalni / loopback testy bez pinu a bez DNS TXT: pri true dovoli neoverene TOFU,
        // pokud neni nastaven rucni pin, ulozeny pin v profilu ani platny DNS TXT zaznam.
        // Pri false (vychozi produkcni stav) je Zero-TOFU (`require_service_key_pin = true`) prisne vynuceno.
        bool                        allow_unverified_tofu = false;
        // Volitelny resolver DNS TXT `_ap.<host>` (testy: deterministicke offline overeni DNS shody, MITM neshody, DNSSEC AD aj.).
        connection::DnsPinResolver  dns_pin_resolver;
        // Volitelna nahrada dotazu `compat` a otevirani linek (jen testy v pameti; prazdne = skutecna sit).
        std::function<Result<connection::Compat>(const transport::RelayAddress&, std::string_view)> compat_fetcher;
        transport::LinkOpener       control_opener;
        transport::LinkOpener       secondary_control_opener;
        std::function<transport::LinkOpener(const std::string& leg_node)> leg_opener;
        bool                        allow_loopback_direct = false;
        // Pre-connect invisible rezim: potlaci automaticke odesilani route_share mereni.
        bool                        invisible = false;
        // Politika realmu: smi zarizeni tridy Phone drzet obaleny uzivatelsky klic a schvalovat pridani?
        bool                        allow_phone_user_key = false;
        // Volitelny sekundarni relay pro Active-Passive failover (vlastni pripnuty klic nebo automaticky DNS TXT `_ap.<secondary_host>`).
        std::optional<transport::RelayEndpoint> secondary_relay;
        transport::RelayFailoverPolicy          failover;
    };

    // Otevre (nebo zalozi) profil a zamkne ho; k relay se nepripojuje. Chyby jako profile::Profile::open.
    static Result<std::unique_ptr<Device>> open(Options options);
    // Odpoji se (disconnect()); otevrene relace bezi dal, dokud je aplikace nezavre.
    ~Device();
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    // Heslo k HTTP proxy (jen Basic, s uzivatelem v nastaveni `proxy`): jen v pameti, od pristiho spojeni.
    void setProxyPassword(std::string password);
    // Registr overenych zarizeni cizich kontaktu (thread-safe; plati okamzite i pro dalsi spojeni).
    void                     setContactPeers(std::vector<ContactPeer> peers);
    std::vector<ContactPeer> contactPeers() const;
    // Volitelny sekundarni relay pro Active-Passive failover (od pristiho connect()).
    // Prazdny / nulovy service_key vynuti automaticke overeni pres DNS TXT `_ap.<secondary_host>` (zadne TOFU);
    // explicitni nenulovy X25519 service_key nesmi byt nikdy sdileny s primarnim relayem.
    Status                                  setSecondaryRelay(std::optional<transport::RelayEndpoint> endpoint);
    std::optional<transport::RelayEndpoint> secondaryRelay() const;
    // Zero-TOFU pin primarniho relay (od pristiho connect(); nullopt = vypnout).
    // Pin nesmi byt nulovy ani shodny se sekundarnim relayem.
    Status                                  setPrimaryServiceKeyPin(std::optional<crypto::X25519PublicKey> pin);
    std::optional<crypto::X25519PublicKey>  primaryServiceKeyPin() const;
    // Rezim invisible (lze nastavit i pred connect(); potlaci automaticke route_share mereni).
    void setInvisible(bool invisible);
    bool invisible() const noexcept;
    // Callback vyvolany pri odvolani zarizeni ze seznamu nebo pri AccountLost (po okamzitem uzavreni jejich Session).
    void setRevocationCallback(std::function<void(const std::vector<control::DeviceId>&)> callback);
    // Smaze klice z vnejsiho / hardwaroveho uloziste (vola DeviceKeys::deleteStoredKeys).
    Status deleteHardwareKeys();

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

    // ---- Zarizeni uctu ----
    // Zarizeni z drzeneho seznamu se stavem od relay; prazdne, kdyz profil ucet nema.
    std::vector<DeviceRecord> devices() const;
    // Nove jmeno zarizeni v seznamu / odvolani zarizeni (jen pocitac s uzivatelskym klicem; viz
    // ControlClient::renameDevice / revokeDevice). -> DevicesChanged. Chyby navic: NotFound.
    Status rename(const control::DeviceId& device_id, std::string_view name);
    Status revoke(const control::DeviceId& device_id);
    // Smaze ucet z profilu (identita zarizeni zustava). Jen kdyz spojeni nebezi. Chyba: InvalidArgument, Io.
    Status resetAccount();
    // Zapomene pripnuty klic sluzby (profil bez uctu, spojeni nebezi). Chyba: InvalidArgument, Io.
    Status forgetServiceKey();

    // ---- Pozvanky kontaktu a sprava hran ----
    Status createInvite(const control::InviteHandle& handle, control::ByteView box);
    Status cancelInvite(const control::InviteHandle& handle);
    Status fetchInvite(const control::InviteHandle& handle);
    Status acceptInvite(const control::InviteHandle& handle, control::ByteView box);
    Status completeInvite(const control::InviteHandle& handle);
    Status rejectInvite(const control::InviteHandle& handle);
    Status queryInviteStatus(const control::InviteHandle& handle);
    Status removeContact(std::string_view peer_user_id);
    Status syncGroupEdges(std::string_view group_id, const std::vector<std::string>& member_user_ids,
                          bool remove = false);

    // ---- Relace ----
    // Spoji se se zarizenim uctu: `connect` na relay, datova noha, ap obal. Ceka nejdele
    // `timeout_ms` na token nohy od relay; overeni protejsku pak hlida Session::waitOpen().
    // Chyba: Io (spojeni neni otevrene nebo spadlo), InvalidArgument (cil neni v seznamu, je to toto
    // zarizeni, jmeno aplikace), NotFound (cil je offline), Busy (relay omezuje nebo je nedostupny,
    // nebo uz jedno spojovani s timto cilem bezi), Timeout.
    Result<std::unique_ptr<Session>> connectTo(const control::DeviceId& device_id, std::string_view application, int timeout_ms);
    // Prijme prichozi relaci z udalosti IncomingSession. Chyba: NotFound (zadost neni nebo vyprsela), Io.
    Result<std::unique_ptr<Session>> acceptIncoming(const control::Id16& session_id);
    // Odmitne ji: noha se neotevre (volajicimu skonci casovou mezi parovani nohy). Chyba: NotFound.
    Status rejectIncoming(const control::Id16& session_id);
    // Prichozi zadosti, ktere cekaji na rozhodnuti, a otevrene relace.
    std::vector<IncomingSession> pendingIncoming() const;
    std::vector<SessionInfo>     sessions() const;
    // Prenesena data po zarizenich (jen obsah relaci, ne ridici spojeni s relay).
    std::vector<PeerTraffic>     traffic() const;
    // Stav prime cesty (P2P vs. relay) k jednomu nebo vsem znamym zarizenim (z aktivnich i nedavnych relaci).
    std::optional<DirectPathInfo> directPath(const control::DeviceId& device_id) const;
    std::vector<DirectPathInfo>   directPaths() const;

private:
    void disconnectInternal(bool clear_pin_mismatch);
    // connect pres relay a cekani na odpoved (bez otevreni relace).
    Result<control::ConnectAccepted> requestConnect(const control::DeviceId& device_id, std::string_view application, int timeout_ms);
    explicit Device(std::shared_ptr<DeviceCore> core);

    std::shared_ptr<DeviceCore> core_;
};

}  // namespace ithaca::ap::device
