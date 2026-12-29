// @component ap_device
// @purpose   Fasada L6: Device - jedno zarizeni nad profilem na disku, ridicim spojenim a relacemi; registrace, pridani zarizeni, seznam zarizeni, spojeni a prichozi relace, udalosti frontou, vse se samo uklada do profilu.
// @depends   core, log, crypto, ap_secure, ap_control, ap_transport, ap_connection, ap_profile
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
#include <ithaca/ap/connection/dns_pin.h>
#include <ithaca/ap/connection/session_connection.h>
#include <ithaca/ap/control/control_client.h>
#include <ithaca/ap/device/session.h>
#include <ithaca/ap/profile/profile.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/crypto/secret_bytes.h>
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
    uint64_t      expires_at = 0;
    control::Id16 pairing_id{};   // zadost, kterou relay prijal (stejne jako status().pairing_id potom)
};
// Pridani tohoto zarizeni: parovaci kod k porovnani se schvalujicim pocitacem; pak
// confirmPairingCode() nebo discardDeviceAdd().
// Verze 2 (Options::protocol_versions obsahuje 2 a relay ji vyjednal): `pairing_qr` = text QR,
// ktery toto zarizeni ukaze ke skenovani schvalujicim zarizenim (hlavni cesta). Kratky kod
// `pairing_sas` je tu prazdny - prijde udalosti PairingSasReady; confirmPairingCode() jde az potom.
struct PairingCodeReady {
    secure::Fingerprint pairing_code{};
    std::string         pairing_qr;    // verze 2; prazdne u verze 1
    std::string         pairing_sas;   // vzdy prazdne zde; viz PairingSasReady
};
// Toto zarizeni je v uctu; ucet je ulozeny v profilu.
struct DeviceAddCompleted {
    std::string         user_id;
    secure::Fingerprint safety_code{};
    control::Id16       pairing_id{};   // zadost, ktera skoncila (stejne jako status().pairing_id predtim)
};
// Pridani tohoto zarizeni skoncilo bez vysledku: "rejected", "expired", "discarded" nebo (verze 2)
// "commitment_lost" (vypadek spojeni behem parovani se zavazkem - zacit znovu). "commitment_lost" prijde
// hned pri konci spojeni (i kdyz relay na zadost jeste neodpovedel; pak je pairing_id nuly), nebo po
// restartu aplikace z prvniho `hello`; jedno pridani konci jen jednou.
struct DeviceAddEnded {
    std::string   reason;
    control::Id16 pairing_id{};   // zadost, ktera skoncila; i u "commitment_lost" hned po restartu
    // Od 11200: duvod zahozeni z automatu (control::DeviceAddEnded::discard_reason), jinak "".
    // U "discarded": "not_confirmed" = zrusil uzivatel (discardDeviceAdd); ostatni = selhani overeni
    // (account_invalid, account_mismatch, list_rejected, unwrap_failed, user_key_mismatch, sas_failed,
    // reveal_failed, signed_failed, result_unexpected) - aplikace ho ukaze jako chybu, ne jako zruseni.
    std::string   detail;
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
    // Verze 2: zadost nese zavazek. Pred approveDeviceAdd() je nutne claimDeviceAdd() a cekat na
    // PairingSasReady (kratky kod), pripadne overit QR (verifyPairingQr). `pairing_sas` se doplni
    // v pendingRequests() po PairingSasReady.
    bool                             commitment = false;
    std::string                      pairing_sas;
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
    // Identifikator odmitnuteho pozadavku (control::OperationFailed::id), podle ktereho volajici
    // spari odmitnuti se svym pozadavkem: registration_id (register_confirm / register_cancel, 16 B),
    // pairing_id (device_add_* krome device_add_request, 16 B), target_device_id (connect,
    // mailbox_put; 32 B), zretezena id polozek (mailbox_ack), handle pozvanky (invite_*, 8 B), bajty
    // textu group_id (group_edges_sync) a peer_user_id (contact_remove). Prazdne, kdyz pozadavek id
    // nema (register, device_add_request, hello, mailbox_fetch, push_*).
    std::vector<uint8_t> id;
    // Jen group_edges_sync: priznak `remove` odmitnuteho pozadavku (control::OperationFailed::remove).
    bool remove = false;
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
// Verze 2 (stejne struktury jako v control::; popis v control_client.h a docs/api/ap_device.md).
using PairingSasReady = control::PairingSasReady;                     // kratky kod je znamy
using PairingCommitMismatch = control::PairingCommitMismatch;         // zavazek nesedi, zadost zamitnuta
using DeviceAddClaimedElsewhere = control::DeviceAddClaimedElsewhere; // zadost resi jine zarizeni
using PushRegistered = control::PushRegistered;
using PushUnregistered = control::PushUnregistered;
using MailboxStored = control::MailboxStored;
using MailboxFetched = control::MailboxFetched;
using MailboxAcked = control::MailboxAcked;
using MailboxAvailable = control::MailboxAvailableReceived;
// Verze 3: ucet kontaktu byl obnoven (neovereno, jen oznacit; popis v control_client.h).
using ContactAccountResetReceived = control::ContactAccountResetReceived;
// Since 11300: signature of the new device's key agreement key failed verification on the approving
// device; the request is rejected (description in control_client.h).
using PairingSignatureInvalid = control::PairingSignatureInvalid;

using Event = std::variant<ConnectionChanged, Connected, AccountLost, RegistrationStarted, RegistrationEmailConfirmed,
                           RegistrationCompleted, RegistrationEnded, DeviceAddStarted, PairingCodeReady, DeviceAddCompleted,
                           DeviceAddEnded, DeviceAddRequested, DeviceAddResolved, DevicesChanged, IncomingSession,
                           OperationFailed, StorageFailed, InviteCreated, InviteCancelCompleted, InviteFetched,
                           InviteAccepted, InviteCompleted, InviteRejected, InviteStatusReceived, InviteRequestReceived,
                           InviteResultReceived, InviteCancelledReceived, ContactRemoved, GroupEdgesSynced,
                           PairingSasReady, PairingCommitMismatch, DeviceAddClaimedElsewhere, PushRegistered,
                           PushUnregistered, MailboxStored, MailboxFetched, MailboxAcked, MailboxAvailable,
                           ContactAccountResetReceived, PairingSignatureInvalid>;
// "connection_changed", "connected", "account_lost", "registration_started", ... Vlakno: libovolne, RT-SAFE.
const char* eventName(const Event& event) noexcept;

// Proc connectTo() selhalo - typovane (doplnek k ErrorCode; Error::message nese stejny duvod textem).
enum class ConnectFailure : uint8_t {
    None,           // spojeni se navazalo
    NotConnected,   // ridici spojeni s relay neni otevrene (Io)
    Invalid,        // cil neni v seznamu / kontaktech, je to toto zarizeni, jmeno aplikace (InvalidArgument)
    InProgress,     // spojovani s timto cilem uz bezi (Busy)
    PeerOffline,    // relay: cil nema ridici spojeni (NotFound) - lze nechat zpravu ve schrance (putMailbox)
    NotAllowed,     // relay: spojeni neni dovolene (InvalidArgument)
    Throttled,      // relay omezuje (Busy, retry_after v OperationFailed)
    Unavailable,    // relay je docasne nedostupny (Busy)
    Timeout,        // relay neodpovedel nebo se neotevrela relace (Timeout)
    Other,          // jina chyba (relace, prima cesta, VerificationFailed z overeni pri zarazeni relace, ...)
};
// "none", "not_connected", "invalid", "in_progress", "peer_offline", ... Vlakno: libovolne, RT-SAFE.
const char* connectFailureName(ConnectFailure failure) noexcept;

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
    PendingOperation           pending = PendingOperation::None;
    std::optional<secure::Fingerprint> pairing_code; // u DeviceAddWaitingPairing a WaitingApproval
    // Nove zarizeni (B): pairing_id vlastni rozpracovane zadosti o pridani (DeviceAddStarted a dal),
    // i po obnoveni spojeni z `hello.pending`; nullopt mimo DeviceAddWaiting*. Neni tajemstvi.
    std::optional<control::Id16> pairing_id;
    // Zero-TOFU (doplnek S19 bod 20). Odkud je klic primarniho relay overen pri poslednim connect():
    // "none" (connect jeste nebezel), "manual" (primary_service_key_pin), "dns_txt" / "dns_txt_dnssec"
    // (zaznam _ap.<domena>, s DNSSEC podle DoH), "stored" (pin z profilu), "tofu" (pripnut bez overeni).
    std::string                pin_source = "none";
    // Sticky: klic primarniho relay nesouhlasil s pinem (compat nebo handshake). Plati do dalsiho
    // uspesneho spusteni connect(), setPrimaryServiceKeyPin, forgetServiceKey nebo disconnect().
    bool                       primary_pin_mismatch = false;
    // Vysledek posledniho dotazu DNS TXT (jen s Options::verify_dns_pin); nullopt = nedotazovano.
    std::optional<connection::DnsPinStatus> dns_pin_status;
    // Verze 2 (toto nove zarizeni): text QR k ukazani a kratky kod (az po PairingSasReady).
    std::string                pairing_qr;
    std::string                pairing_sas;
    uint16_t                   protocol_version = 0; // vyjednana verze ridicich zprav (0 = bez spojeni)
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
    // Overene klice zarizeni ze seznamu zarizeni uctu (identity::DeviceEntry).
    crypto::P256PublicKey signing_key{};
    crypto::P256PublicKey key_agreement_key{};
    crypto::P256Signature key_agreement_signature{};
};

// Zadost o pridani zarizeni, ktera ceka na rozhodnuti tohoto pocitace.
using PendingRequest = DeviceAddRequested;

// Zaznam overeneho zarizeni ciziho kontaktu pro meziuctove relace.
using ContactPeer = control::ContactPeer;

// SessionInfo (otevrena relace) a Session jsou v <ithaca/ap/device/session.h>.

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

// ---- Relace: trida Session je v <ithaca/ap/device/session.h> ------------------------------------------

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
        // Zero-TOFU vynuceni: connect() selze s InvalidArgument, pokud neni nastaven pin ani v profilu
        // (s verify_dns_pin se pin hleda i v DNS).
        bool                        require_service_key_pin = false;
        // Zero-TOFU pres DNS (doplnek S19 bod 20, connection/dns_pin.h): bez primary_service_key_pin overi
        // connect() klic relay zaznamem TXT `_ap.<domena relay>`. Nalezeny klic = pin (neshoda s compat =
        // VerificationFailed, nic se neulozi). Bez zaznamu plati pin z profilu ("stored"); bez nej connect()
        // selze: NotFound (zaznam neni, jmeno neni verejne), Io (DoH nedostupne), VerificationFailed
        // (poruseny nebo rozporny zaznam - vzdy, i s pinem v profilu). TOFU s touto volbou nenastane.
        // Vychozi false = chovani beze zmeny.
        bool                        verify_dns_pin = false;
        // Vymenitelny dotaz DNS (testy, vlastni resolver). Prazdny = connection::lookupDnsServiceKeyPin
        // s volbami `transport` (proxy, casove meze). Vola se z vlakna, ktere vola connect().
        connection::DnsPinResolver  dns_pin_resolver;
        // Pre-connect invisible rezim: potlaci automaticke odesilani route_share mereni.
        bool                        invisible = false;
        // Politika realmu: smi zarizeni tridy Phone drzet obaleny uzivatelsky klic a schvalovat pridani?
        bool                        allow_phone_user_key = false;
        // Zadost o pridani bez zavazku se odmitne i na spojeni verze 1 (ucet bez zarizeni verze 1;
        // ControlClient::Config::require_pairing_commitment). Nove aplikace nastavi true.
        bool                        require_pairing_commitment = false;
        // Volitelny sekundarni relay pro Active-Passive failover (vlastni pripnuty klic, nikdy nesdileny).
        std::optional<transport::RelayEndpoint> secondary_relay;
        transport::RelayFailoverPolicy          failover;
        // Nabizene verze ridicich zprav. Vychozi {1}. {1, 2} zapne parovani se zavazkem (QR / kratky
        // kod), offline schranku a push - kdyz je vyjedna i relay (DeviceStatus::protocol_version).
        std::vector<uint16_t>                   protocol_versions{control::kControlProtocolVersion};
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
    // Relace kontaktu, jehoz zarizeni v novem registru neni (nebo ma jiny otisk uctu), se zavrou;
    // cekajici prichozi zadosti od zarizeni mimo vlastni seznam a registr se odmitnou. Knihovna registr
    // sama nemeni (ani pri ContactRemoved): aplikace ho ma predat hned po odebrani nebo blokaci
    // kontaktu. Muze cekat na zavreni relaci - nevolat z vlakna relace.
    void                     setContactPeers(std::vector<ContactPeer> peers);
    std::vector<ContactPeer> contactPeers() const;
    // Volitelny sekundarni relay pro Active-Passive failover (od pristiho connect()).
    // Vyzaduje vlastni pripnuty nenulovy X25519 service_key (nikdy nesdileny s primarnim relayem).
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
    // Uvolni soubory profilu, aby aplikace mohla slozku profilu smazat i tam, kde otevrene soubory
    // smazat nejde (Windows; wipe). Zavre soubor logu profilu (vlastni logger z Options::log_to_profile
    // zustava platny, jen uz nepise do souboru; logger predany v Options::logger se nemeni). Zamek
    // profilu zustava drzeny az do zniceni Device (druhe otevreni profilu = Busy); jeho soubor jde smazat
    // (io::shredFile, na Windows s POSIX semantikou). Potom zapisy do profilu (setSetting a dalsi) a connect() vrati InvalidArgument
    // "the profile files were released"; cteni (settings, state) vraci posledni stav v pameti.
    // Otevrene relace bezi dal, seznam zarizeni, ktery prinesou, se uz neulozi. deleteHardwareKeys
    // funguje dal. Idempotentni. Jen bez spojeni a ne soubezne s connect().
    // Chyba: InvalidArgument (spojeni bezi - nejdriv disconnect()).
    Status releaseProfileFiles();

    // ---- Stav a nastaveni ----
    DeviceStatus status() const;
    // Verejny klic uzivatele (uctu) z profilu: P-256 nekomprimovany, 65 B (0x04 || X || Y). Z nej
    // aplikace sestavi bezpecnostni kod kontaktu; DeviceStatus::safety_code je jeho otisk. Klic je
    // verejny (neni tajemstvi). Bez spojeni, vlakno libovolne. Ve stavu Lost klic vraci (ucet je
    // v profilu dal; stav ukazuje status().registration). Chyba: NotFound = profil ucet nema
    // (registrace ani pridani zarizeni jeste neskoncilo, nebo resetAccount()).
    Result<crypto::P256PublicKey> selfUserKey() const;
    // true = profil zalozilo toto Device::open() (prvni spusteni na tomto profilu); false = profil
    // uz existoval. Hodnota se behem zivota objektu nemeni. Vlakno libovolne, bez chyby.
    bool profileCreated() const noexcept;
    // Bajty drzeneho podepsaneho seznamu zarizeni uctu (signed_device_list, jak ho prijal profil;
    // rozbor: identity::decodeSignedDeviceList -> list_bytes -> identity::parseDeviceList = zarizeni
    // s signing_key, key_agreement_key a podpisem). Po kazde nove verzi (DevicesChanged) novy obsah.
    // Aplikace ho posila kontaktum (pozvanka) a z nej bere klice vlastnich zarizeni. Neni tajemstvi.
    // Bez spojeni, vlakno libovolne. Chyba: NotFound = profil ucet nema.
    Result<std::vector<uint8_t>> signedDeviceList() const;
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
    // Verze 2 (DeviceAddRequested::commitment): az po claimDeviceAdd() a PairingSasReady a zaroven po
    // overenem QR (verifyPairingQr == ok) nebo potvrzene shode kodu (confirmPairingSas), jinak InvalidArgument.
    Status approveDeviceAdd(const control::Id16& pairing_id); // -> DeviceAddResolved, DevicesChanged
    Status rejectDeviceAdd(const control::Id16& pairing_id);  // -> DeviceAddResolved
    // Verze 2: uzivatel zadost otevrel - posle nahodne nonce_a, relay zadost vaze na toto zarizeni.
    // -> PairingSasReady (kratky kod k porovnani) | PairingCommitMismatch | OperationFailed
    // ("device_add_challenge", "already_resolved" = resi jine zarizeni). Chyba: Io, InvalidArgument,
    // Unsupported (relay nevyjednal verzi 2).
    Status claimDeviceAdd(const control::Id16& pairing_id);
    // Verze 2: overi text QR naskenovany z noveho zarizeni proti zadosti (vola se kdykoli po
    // DeviceAddRequested). ok = klice sedi; VerificationFailed = nesedi (schvaleni se pak odmitne),
    // InvalidArgument = QR jine zadosti / nezname pairing_id, Format = neni to QR parovani, Unsupported.
    Status verifyPairingQr(const control::Id16& pairing_id, std::string_view qr_text);
    // Verze 2, zalozni cesta bez QR: uzivatel potvrdil, ze kratky kod z PairingSasReady se shoduje
    // s kodem na novem zarizeni. Teprve pak projde approveDeviceAdd. Chyba: Io, InvalidArgument
    // (nezname pairing_id, kod jeste neni, neshoda QR, uz rozhodnuto).
    Status confirmPairingSas(const control::Id16& pairing_id);

    // ---- Push a offline schranka (verze 2; registrovane zarizeni) ----
    // Chyby: Io (spojeni neni otevrene), InvalidArgument (parametr, stav), Unsupported (relay
    // nevyjednal verzi 2). Odmitnuti relay prijde jako OperationFailed ("mailbox_put" + "mailbox_full", ...).
    Status registerPush(control::PushPlatform platform, std::string_view token);   // -> PushRegistered
    Status unregisterPush();                                                       // -> PushUnregistered
    // Box (1..32768 B) je pro relay nepruhledny - zapecetit ho pro cil predem (Device::sealToDevice).
    Status putMailbox(const control::DeviceId& target_device_id, control::ByteView box,
                      uint32_t expires_in = control::kMailboxExpiresInMax);        // -> MailboxStored
    Status fetchMailbox(uint32_t max_items = control::kMailboxFetchMaxItems);      // -> MailboxFetched
    Status ackMailbox(const std::vector<control::MailboxItemId>& item_ids);        // -> MailboxAcked

    // Zapeceteni boxu pro cil schranky klici, ktere zarizeni uz drzi (secure::sealToDevice, tvar
    // ap-protocol.md kap. 8.1; vysledek = plaintext + secure::kSealToDeviceOverheadBytes). Cil:
    // zarizeni z drzeneho seznamu uctu (overi key_agreement_signature ap-ka/2 pro ucet seznamu a
    // device_id ze signing_key) nebo kontakt z setContactPeers s key_agreement_public_key (overi
    // ap-ka/2 pro realm a user_id kontaktu). Obsah i associated_data urcuje aplikace (knihovna jejich
    // tvar nepredepisuje); prijemce musi predat tataz associated_data.
    // Chyba: NotFound (cil neni v seznamu ani mezi kontakty, nebo kontakt nema dohodovy klic, podpis,
    // realm nebo user_id), VerificationFailed (podpis dohodoveho klice neplati pro ucet), InvalidArgument (data nad mez),
    // Internal. Spojeni nepotrebuje. Vlakno: libovolne mimo RT.
    Result<std::vector<uint8_t>> sealToDevice(const control::DeviceId& target_device_id, control::ByteView plaintext,
                                              control::ByteView associated_data) const;
    // Otevre box zapeceteny pro toto zarizeni (secure::openFromDevice nad klici profilu, i v cipu).
    // Chyba: InvalidArgument / Format / VerificationFailed (vadny nebo cizi box - zahodit a potvrdit),
    // Device / Internal (docasne - nepotvrzovat, zkusit pozdeji). Vlakno: libovolne mimo RT.
    Result<crypto::SecretBytes> openFromDevice(control::ByteView sealed, control::ByteView associated_data) const;

    // ---- Zarizeni uctu ----
    // Zarizeni z drzeneho seznamu se stavem od relay; prazdne, kdyz profil ucet nema.
    std::vector<DeviceRecord> devices() const;
    // Nove jmeno zarizeni v seznamu / odvolani zarizeni (jen pocitac s uzivatelskym klicem; viz
    // ControlClient::renameDevice / revokeDevice). Plati az po potvrzeni relay -> DevicesChanged (seznam
    // ulozi vlakno sluzby); odmitnuti nebo bez verdiktu -> OperationFailed{"hello"} (docs/api/ap_device.md).
    // Chyby navic: NotFound; InvalidArgument i kdyz predchozi zmena seznamu ceka na verdikt relay.
    // revoke zavre relace odvolavaneho zarizeni hned (i kdyz relay zmenu pak odmitne).
    Status rename(const control::DeviceId& device_id, std::string_view name);
    // Jmeno tohoto zarizeni pred registraci / pridanim do uctu (jen profil bez uctu; s uctem rename()).
    // Ulozi nastaveni profilu "name" a pri bezicim spojeni ho preda automatu
    // (ControlClient::setOwnDeviceName), takze ho ponese pristi registerAccount / requestDeviceAdd.
    // Odmitne-li ho spojeni, nastaveni se vrati (skoncilo-li spojeni, jmeno zustava pro pristi connect).
    // Uspesna zmena za spojeni posle nove hello -> udalost Connected znovu; skonci-li to hello chybou
    // (OperationFailed "hello"), registerAccount / requestDeviceAdd vrati InvalidArgument, dokud se
    // setOwnDeviceName nezavola znovu (i se stejnym jmenem). Chyby: InvalidArgument (ucet
    // existuje, neplatne jmeno, registrace nebo pridani uz bezi i pres vypadek spojeni, hello je na
    // ceste), Io (profil).
    Status setOwnDeviceName(std::string_view name);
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
    // Verze 3: dokonceni s boxem vysledku pro prijemce (1..256 B; popis v ControlClient::completeInvite).
    Status completeInvite(const control::InviteHandle& handle, control::ByteView result_box);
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
    // nebo uz jedno spojovani s timto cilem bezi), Timeout, VerificationFailed (behem otevirani prestal
    // protejsek patrit do seznamu zarizeni nebo kontaktu, nebo ucet neni registrovany; relace se zavre).
    Result<std::unique_ptr<Session>> connectTo(const control::DeviceId& device_id, std::string_view application, int timeout_ms);
    // Totez; `failure` navic rekne typovane proc (napr. PeerOffline -> nechat zpravu ve schrance).
    Result<std::unique_ptr<Session>> connectTo(const control::DeviceId& device_id, std::string_view application, int timeout_ms,
                                               ConnectFailure& failure);
    // Totez; `retry_after` navic dostane pocet sekund, po ktere relay zada dalsi pokus nezkouset
    // (jen u failure Throttled a Unavailable, 1 .. 86 400; jinak 0). Limit relay na otevirani relaci
    // plati pro cele zarizeni, ne jen pro tento cil. Od AP_API_VERSION 10900.
    Result<std::unique_ptr<Session>> connectTo(const control::DeviceId& device_id, std::string_view application, int timeout_ms,
                                               ConnectFailure& failure, uint32_t& retry_after);
    // Prijme prichozi relaci z udalosti IncomingSession. Chyba: NotFound (zadost neni nebo vyprsela), Io,
    // VerificationFailed (jako u connectTo: protejsek uz relaci mit nesmi; relace se zavre).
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
    Result<control::ConnectAccepted> requestConnect(const control::DeviceId& device_id, std::string_view application, int timeout_ms,
                                                    ConnectFailure* failure = nullptr, uint32_t* retry_after = nullptr);
    explicit Device(std::shared_ptr<DeviceCore> core);

    std::shared_ptr<DeviceCore> core_;
};

}  // namespace ithaca::ap::device
