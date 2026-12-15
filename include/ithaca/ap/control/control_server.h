// @component ap_control
// @purpose   ControlServer: stavovy automat jednoho ridiciho spojeni na strane relay - stavy, povolene zpravy, validace, typovane prikazy pro uloziste a politiku relay.
// @depends   core, crypto, log, ap_events, ap_secure
// @thread    any
//
// Deleni prace (docs/ap/design.md, A7): knihovna drzi vse, co je videt na JEDNOM spojeni -
// obal relay, stav zarizeni (pred hello / unregistered / registered), ktera zprava je kdy dovolena,
// kontroly zprav a seznamu, parovani odpovedi, meze a casy, tvary vysledku, kody chyb, duvody `bye`
// a auditni zaznamy spojeni. Relay drzi jen stav sdileny mezi spojenimi (ucty, TOTP, e-mail,
// limity, pritomnost, dorucovani mezi spojenimi): automat mu vydava typovane PRIKAZY
// (takeCommands) a relay vraci typovane VYSLEDKY (complete). Bez vysledku kroku brany operace
// nepokracuje - napr. `account_init` neprojde bez potvrzeneho kodu z telefonu na tomto spojeni
// (nebo bez `pending` od relay).
//
//   bajty ze site -> receive()                takeOutput() -> bajty do site
//   takeCommands() -> prikazy pro relay       complete(id, vysledek) <- relay
//   notify(oznameni) <- relay (zpravy od jinych spojeni: device_add_pending, incoming_session ...)
//
// Pozadavky zarizeni se vyrizuji po jednom: dokud relay nevrati vysledek prikazu, dalsi pozadavky
// cekaji ve fronte (`ping` se vyrizuje hned). Automat nema sokety, vlakna ani hodiny; cas se
// predava (milisekundy od epochy UTC).
//
// Log: provozni udalosti (relay_handshake_rejected, hello_rejected; kanal ap.relay) a auditni
// stopa spojeni (connect, disconnect, register, device_add, device_added, device_list_stored,
// device_list_refused, account_created, account_reset, session_open, email_failed; kanal
// ap.audit) do Config::logger. Udalosti, ktere nevznikaji na spojeni (potvrzeni e-mailu na
// strance, vyprseni, datova noha, sprava), pise relay koderem ap_events sam.
// Vlakno: jedna instance patri jednomu vlaknu; mimo RT.
#pragma once

#include <ithaca/ap/control/common.h>
#include <ithaca/ap/control/messages.h>
#include <ithaca/ap/events/event.h>
#include <ithaca/ap/secure/random_source.h>
#include <ithaca/ap/secure/relay_channel.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/log/log.h>

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

namespace ithaca::ap::control {

// ---- Prikazy pro relay ------------------------------------------------------------------------------

// `hello`: co relay o zarizeni vi. Vysledek: Ok (+ account, pending) · RealmUnknown · Unavailable.
struct LookupDevice {
    std::string realm;
};
// Zarizeni poslalo novejsi platny seznam: ulozit, je-li drzeny seznam stale ten s `held_list_hash`.
// Vysledek: Ok · StaleList (relay uz drzi jiny - nic se nemeni) · Unavailable.
struct StoreDeviceList {
    std::string          user_id;
    std::string          realm;
    std::vector<uint8_t> signed_device_list;
    uint32_t             version = 0;
    crypto::Sha256Digest list_hash{};
    crypto::Sha256Digest held_list_hash{};
};
// `hello` proslo: zapsat spojeni do rejstriku (predchozi spojeni tehoz zarizeni zavrit s duvodem
// replaced), ulozit device_info, adresu a pritomnost. `user_id` prazdne = neregistrovane.
// Vysledek: Ok · Unavailable.
struct SessionReady {
    std::string         realm;
    std::string         user_id;
    DeviceInfo          device_info;
    bool                list_changed = false;        // relay rozesle device_list_update ostatnim zarizenim uctu
    std::optional<Id16> finished_device_add;         // parovani, jehoz vysledek zarizeni ulozilo (ukazatel smazat)
};
// `register`. Vysledek: Ok (id = registration_id, registration_code, expires_at) · Throttled
// (retry_after, limit) · RealmFull · RealmLocked · RealmUnknown · EmailFailed (retry_after) · Unavailable.
struct StartRegistration {
    std::string realm;
    std::string email;
    std::string device_name;
    DeviceClass device_class = DeviceClass::Computer;
};
// `register_confirm`: overit kod TOTP a obsadit slot. Vysledek: Ok (user_id, email, expires_at) ·
// BadCode · Expired · NotAllowed · Throttled · RealmFull · RealmLocked · Unavailable.
struct VerifyRegistrationCode {
    Id16        registration_id{};
    std::string totp_code;
};
// `account_init` proslo kontrolou seznamu: zalozit ucet (nebo reset), ulozit klic a seznam.
// Vysledek: Ok (account_reset, email) · Expired · NotAllowed · Unavailable.
struct CreateAccount {
    Id16                  registration_id{};
    std::string           user_id;
    std::string           realm;
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  signed_device_list;
    uint32_t              version = 0;
    crypto::Sha256Digest  list_hash{};
};
// `register_cancel`. Vysledek: Ok · Unavailable.
struct CancelRegistration {
    Id16 registration_id{};
};
// `device_add_request` (podpis dohodoveho klice uz je overeny). Vysledek: Ok (id = pairing_id,
// expires_at) · Throttled · Unavailable.
struct StartDeviceAdd {
    std::string           realm;
    std::string           email;
    std::string           device_name;
    DeviceClass           device_class = DeviceClass::Computer;
    crypto::P256PublicKey signing_key{};
    crypto::P256PublicKey key_agreement_key{};
    crypto::P256Signature key_agreement_signature{};
};
// `device_add_confirm`: overit kod TOTP uctu. Po Ok relay rozesle device_add_pending pocitacum.
// Vysledek: Ok (user_id, user_public_key, email) · BadCode · Expired · NotAllowed · Throttled ·
// PeerOffline · DeviceLimit (realm uz drzi nejvyssi pocet zarizeni uctu) · Unavailable.
struct VerifyDeviceAddCode {
    Id16        pairing_id{};
    std::string totp_code;
};
// `device_add_approve` proslo kontrolami spojeni: atomicky rozhodnout parovani a ulozit seznam
// (jen kdyz relay stale drzi seznam s `held_list_hash`). Vysledek: Ok (email) · Expired ·
// AlreadyResolved · StaleList · NotAllowed · Invalid · DeviceLimit · Unavailable.
struct ApproveDeviceAdd {
    Id16                  pairing_id{};
    std::string           user_id;
    std::string           realm;
    std::vector<uint8_t>  signed_device_list;
    uint32_t              version = 0;
    crypto::Sha256Digest  list_hash{};
    crypto::Sha256Digest  held_list_hash{};
    std::vector<uint8_t>  wrapped_user_key;          // prazdne u telefonu
    DeviceId              new_device_id{};
    std::vector<DeviceId> removed_device_ids;        // zaznamy, ktere nova verze vypustila (odvolat)
};
// `device_add_reject`. Vysledek: Ok (email) · Expired · AlreadyResolved · NotAllowed · Unavailable.
struct RejectDeviceAdd {
    Id16        pairing_id{};
    std::string user_id;
};
// `connect` (cil neni volajici). Relay overi roli a pritomnost cile, vyda tokeny a cili posle
// incoming_session. `in_account` = cil je v seznamu uctu volajiciho; jinak (`false`) relay pusti spojeni
// jen po hrane mezi ucty (kontakty) a jen pro realm, ktery funkci nabizi, a na cizi nebo neexistujici
// cil odpovi NotAllowed stejne jako na cil bez hrany. Vysledek: Ok (id = session_id, session_token,
// leg_node) · NotAllowed · PeerOffline · Unavailable.
struct OpenSession {
    std::string user_id;
    std::string realm;
    DeviceId    target_device_id{};
    std::string application;
    bool        in_account = true;
};
// ---- Uvod do kontaktu (jen registrovane zarizeni; relay realmu bez teto funkce odpovi NotAllowed) ----
// Relay vidi jen uchyt a boxy; tajemstvi pozvanky nezna. Vsechny: `user_id` a `realm` jsou z tohoto spojeni.
// `invite_create`: zalozit pozvanku, starsi zivou stejneho uctu zrusit (jejimu zarizeni poslat
// invite_cancelled), spocitat lhutu. Vysledek: Ok (expires_in) · InviteInvalid (uchyt uz existuje) ·
// Throttled (retry_after, limit) · NotAllowed · Unavailable.
struct StartInvite {
    std::string          user_id;
    std::string          realm;
    InviteHandle         handle{};
    std::vector<uint8_t> box;
};
// `invite_cancel`: zrusit vlastni pozvanku. Vysledek: Ok (i kdyz uz neni) · NotAllowed · Unavailable.
struct CancelInvite {
    std::string  user_id;
    std::string  realm;
    InviteHandle handle{};
};
// `invite_fetch`: vydat box_a (pozvanku nespotrebuje). Vysledek: Ok (box) · InviteInvalid · Throttled ·
// NotAllowed · Unavailable.
struct FetchInvite {
    std::string  user_id;
    std::string  realm;
    InviteHandle handle{};
};
// `invite_accept`: atomicky overit zivy uchyt a online zakladatele, spotrebovat ho a predat box_b.
// Vysledek: Ok (expires_in) · InviteInvalid · PeerOffline (nic se nespotrebovalo) · ContactLimit ·
// Throttled · NotAllowed · Unavailable.
struct AcceptInvite {
    std::string          user_id;
    std::string          realm;
    InviteHandle         handle{};
    std::vector<uint8_t> box;
};
// `invite_reject`. Vysledek: Ok · InviteInvalid · InviteExpired · NotAllowed · Unavailable.
struct RejectInvite {
    std::string  user_id;
    std::string  realm;
    InviteHandle handle{};
};
// `invite_done`: schvaleni zakladatelem; relay vytvori hranu. Vysledek: Ok · InviteInvalid ·
// InviteExpired (po lhute) · ContactLimit · NotAllowed · Unavailable.
struct FinishInvite {
    std::string  user_id;
    std::string  realm;
    InviteHandle handle{};
};
// `invite_status`: osud pozvanky pro toho, kdo ji prijal. Vysledek: Ok (invite_state, expires_in u
// "waiting") · InviteInvalid · NotAllowed · Unavailable.
struct QueryInvite {
    std::string  user_id;
    std::string  realm;
    InviteHandle handle{};
};
// `contact_remove`: smazat hranu mezi `user_id` a `contact_user_id` (obema stranam, bez oznameni).
// Vysledek: Ok (i kdyz hrana neni) · NotAllowed · Unavailable.
struct RemoveContact {
    std::string user_id;
    std::string realm;
    std::string contact_user_id;
};
// `contact_list`. Vysledek: Ok (contacts) · NotAllowed · Unavailable.
struct ListContacts {
    std::string user_id;
    std::string realm;
};
// Zarizeni zije (`ping` nebo odpoved na `ping`): obnovit pritomnost. Bez vysledku.
struct RefreshPresence {};
// Automat spojeni ukoncil: zavrit transport a uklidit rejstrik. Bez vysledku.
struct CloseTransport {
    CloseReason reason = CloseReason::None;
};

using CommandBody = std::variant<LookupDevice, StoreDeviceList, SessionReady, StartRegistration, VerifyRegistrationCode,
                                 CreateAccount, CancelRegistration, StartDeviceAdd, VerifyDeviceAddCode, ApproveDeviceAdd,
                                 RejectDeviceAdd, OpenSession, RefreshPresence, CloseTransport, StartInvite,
                                 CancelInvite, FetchInvite, AcceptInvite, RejectInvite, FinishInvite, QueryInvite,
                                 RemoveContact, ListContacts>;

struct ServerCommand {
    uint64_t    id = 0;                  // cislo prikazu na tomto spojeni (od 1)
    bool        awaits_result = false;   // true = relay musi zavolat complete(id, ...)
    CommandBody body;
};
// "lookup_device", "store_device_list", ... Vlakno: libovolne, RT-SAFE.
const char* commandName(const CommandBody& body) noexcept;

// ---- Vysledky od relay ------------------------------------------------------------------------------

enum class CommandStatus : uint8_t {
    Ok, Invalid, NotAllowed, Expired, BadCode, Throttled, RealmUnknown, RealmFull, RealmLocked, PeerOffline,
    AlreadyResolved, StaleList, EmailFailed, Unavailable, InviteInvalid, InviteExpired, ContactLimit, DeviceLimit,
};
// "ok", "invalid", ... Vlakno: libovolne, RT-SAFE.
const char* commandStatusName(CommandStatus status) noexcept;
std::optional<CommandStatus> commandStatusFromName(std::string_view name) noexcept;

// Ucet zarizeni, jak ho drzi relay.
struct ServerAccount {
    std::string           user_id;
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  signed_device_list;
};

// Vysledek prikazu. Ktera pole plati, urcuje prikaz (viz komentare prikazu); ostatni se nectou.
struct CommandResult {
    CommandStatus status = CommandStatus::Ok;
    uint32_t      retry_after = 0;       // Throttled, EmailFailed, Unavailable (0 = 5 s u Unavailable, 60 s u EmailFailed)
    std::string   limit;                 // Throttled: hodnota vyctu audit_limit (prazdne = "totp" u kodu, jinak podle adresy)
    std::string   user_id;
    std::string   email;                 // jen do auditu (email_hint); smi byt prazdny
    Id16          id{};                  // registration_id / pairing_id / session_id
    std::string   registration_code;
    uint64_t      expires_at = 0;
    std::optional<ServerAccount> account;
    std::optional<Pending>       pending;
    crypto::P256PublicKey user_public_key{};
    bool          account_reset = false;
    SessionToken  session_token{};
    std::string   leg_node;
    // Uvod do kontaktu: `expires_in` (zbyvajici sekundy, 1 .. 300), `box` (box_a u fetch), `invite_state`
    // ("waiting" / "done" / "rejected" / "expired" u query), `contacts` (u list).
    uint32_t      expires_in = 0;
    std::vector<uint8_t> box;
    std::string   invite_state;
    std::vector<ContactEntry> contacts;
};

// ---- Automat ---------------------------------------------------------------------------------------

class ControlServer {
public:
    struct Config {
        ByteView              service_private_key;      // soukromy klic sluzby X25519 (32 B); zkopiruje se
        secure::RandomSource* random = nullptr;         // nullptr = system
        log::Logger*          logger = nullptr;         // nullptr = nelogovat
        std::string           node;                     // uzel relay (pole `node` logu)
        std::string           client_address;           // adresa zarizeni (pole `client_address` logu)
        std::vector<uint16_t> protocol_versions = {kControlProtocolVersion};   // verze ridicich zprav
        ControlTiming         timing;
        bool                  record_messages = false;  // zaznam otevrenych zprav (testy)
    };

    // Chyba: InvalidArgument (klic sluzby, verze, node nebo adresa), Internal.
    static Result<std::unique_ptr<ControlServer>> create(const Config& config, uint64_t now_ms);
    ~ControlServer();

    // ---- Transport ----
    // Bajty prijate ze site. Chyba jen pri selhani obalu relay (automat se zavre a vyda CloseTransport).
    Status receive(ByteView bytes, uint64_t now_ms);
    std::vector<uint8_t> takeOutput();
    // Casovace: mez handshaku 30 s, `ping` 25 s, ticho 60 s, neregistrovane spojeni 35 minut.
    void tick(uint64_t now_ms);
    // Kdy nejpozdeji zavolat tick(); 0 = automat je zavreny.
    uint64_t nextWakeMs() const noexcept;
    // Transport skoncil: Peer, Network nebo ProtocolViolation (zarizeni porusilo protokol
    // transportu, napr. textova zprava WebSocketu; audit `disconnect` pak nese `protocol_error`).
    void transportClosed(CloseReason reason = CloseReason::Peer);

    // ---- Relay ----
    // Prikazy v poradi vzniku (vyprazdni frontu).
    std::vector<ServerCommand> takeCommands();
    // Vysledek prikazu s awaits_result. Chyba: InvalidArgument (nezname id, stav vysledku, ktery
    // prikaz nezna, chybejici nebo neplatne pole vysledku) - prikaz pak dal ceka na platny vysledek.
    Status complete(uint64_t command_id, const CommandResult& result, uint64_t now_ms);
    // Oznameni pro toto zarizeni (od jineho spojeni nebo od relay). `bye` se timto neposila (close).
    // Chyba: InvalidArgument (oznameni mimo schema nebo ve stavu, kdy ho zarizeni dostat nesmi).
    Status notify(const Notification& notification);
    // Totez, ale "nehodi se pro stav spojeni" neni chyba: vraci true = oznameni odeslano, false =
    // spojeni je zavrene, zarizeni jeste neposlalo `hello`, nebo oznameni nepatri stavu zarizeni
    // (registrovane / neregistrovane) - bezny soubeh, nic se neposlalo. Chyba jen pro vadne
    // oznameni: InvalidArgument (mimo schema, `bye`, neplatny klic nebo seznam uvnitr).
    Result<bool> offerNotification(const Notification& notification);
    // Posle `bye` (Shutdown, Replaced, Revoked) a spojeni zavre.
    void close(ByeReason reason);
    // Volani vyse s casem volani (jednotny tvar operaci; cas je jen pro vrstvy, ktere ho zapisuji
    // do logu - C API ho dava zaznamum logu a auditu).
    void transportClosed(CloseReason reason, uint64_t now_ms);
    Status notify(const Notification& notification, uint64_t now_ms);
    Result<bool> offerNotification(const Notification& notification, uint64_t now_ms);
    void close(ByeReason reason, uint64_t now_ms);

    std::vector<WireMessage> takeWireMessages();

    // ---- Stav ----
    bool        isClosed() const noexcept { return closed_; }
    CloseReason closeReason() const noexcept { return close_reason_; }
    // Zarizeni je overene obalem relay (plati deviceId a deviceSigningKey).
    bool        isAuthenticated() const noexcept;
    bool        helloDone() const noexcept { return hello_done_; }
    DeviceState deviceState() const noexcept { return user_id_.empty() ? DeviceState::Unregistered : DeviceState::Registered; }
    const DeviceId&              deviceId() const noexcept;
    const crypto::P256PublicKey& deviceSigningKey() const noexcept;
    const std::string&           realm() const noexcept { return realm_; }
    const std::string&           userId() const noexcept { return user_id_; }
    const DeviceInfo&            deviceInfo() const noexcept { return device_info_; }

private:
    struct HelloWork {
        std::optional<ServerAccount> account;
        std::optional<Pending>       pending;
        std::vector<uint8_t>         held_signed;
        bool                         registered = false;
        bool                         list_changed = false;
        uint16_t                     protocol_version = 0;
        std::optional<Id16>          finished_device_add;
        // seznam z hello, ktery prosel pravidly a ceka na ulozeni
        std::vector<uint8_t>         new_signed;
        uint32_t                     new_version = 0;
        crypto::Sha256Digest         new_hash{};
    };
    struct Active {
        Request     request;
        uint64_t    command_id = 0;
        CommandBody command;
        HelloWork   hello;
    };
    struct OperationState {
        bool         active = false;
        Id16         id{};
        PendingState state = PendingState::WaitingEmail;
        std::string  user_id;
        std::string  email;
    };
    struct KnownPairing {
        DeviceId    new_device_id{};
        DeviceClass device_class = DeviceClass::Computer;
        uint64_t    expires_at = 0;
        bool        resolved = false;
    };
    struct HeldList {
        std::vector<uint8_t> signed_list;
        std::vector<uint8_t> list_bytes;
        crypto::Sha256Digest hash{};
        identity::DeviceList list;
    };

    ControlServer() = default;

    void collectOutput();
    void sendPlain(const Result<std::vector<uint8_t>>& plaintext);
    void issue(CommandBody body, bool awaits_result);
    void replyResult(const ResultBody& result);
    void replyError(ProtocolError code, uint32_t retry_after = 0);
    void finishConnection(CloseReason reason, std::optional<ByeReason> bye);
    void writeEvent(events::EventId id, const std::vector<events::Field>& fields);
    void audit(events::EventId id, std::string_view realm, std::string_view user_id, std::string_view outcome,
               std::vector<events::Field> extra);
    void auditRegister(std::string_view step, std::string_view outcome, const Id16* registration_id, std::string_view email,
                       std::string_view user_id = {}, std::string_view limit = {});
    void auditDeviceAdd(std::string_view step, std::string_view outcome, const Id16* pairing_id, std::string_view email,
                        std::string_view user_id = {}, std::string_view limit = {});

    void auditInvite(std::string_view step, std::string_view outcome, std::string_view limit = {});
    void auditContact(std::string_view step, std::string_view outcome);
    void startContactRequest(const Request& request);
    Status completeContact(const CommandBody& command, const CommandResult& result);

    void handleMessage(ByteView plaintext, uint64_t now_ms);
    void drainQueue(uint64_t now_ms);
    void startRequest(const Request& request, uint64_t now_ms);
    void startHello(const Hello& hello);
    void startApprove(const DeviceAddApprove& approve, uint64_t now_ms);
    void startReject(const DeviceAddReject& reject, uint64_t now_ms);
    const KnownPairing* decisionPairing(const Id16& pairing_id, std::string_view step, uint64_t now_ms);

    Status completeLookup(const CommandResult& result);
    void   continueHello();
    Status completeCommand(const CommandResult& result);
    static bool parseHeld(const std::vector<uint8_t>& signed_list, HeldList& out);
    bool   notificationFits(const Notification& notification) const noexcept;

    Config                                      config_;
    std::vector<uint8_t>                        service_private_key_;
    std::unique_ptr<secure::RelayChannelServer> channel_;
    std::vector<uint8_t>                        output_;
    std::vector<ServerCommand>                  commands_;
    std::vector<WireMessage>                    wire_;
    std::deque<Request>                         queue_;
    std::optional<Active>                       active_;
    uint64_t                                    next_command_id_ = 1;
    uint32_t                                    next_request_id_ = 1;
    std::set<uint32_t>                          open_pings_;
    uint64_t                                    opened_ms_ = 0;
    uint64_t                                    last_received_ms_ = 0;
    uint64_t                                    last_ping_ms_ = 0;
    bool                                        authenticated_ = false;
    bool                                        closed_ = false;
    CloseReason                                 close_reason_ = CloseReason::None;

    // Stav zarizeni na tomto spojeni.
    bool                         hello_done_ = false;
    std::string                  realm_;
    std::string                  user_id_;              // neprazdne prave u registrovaneho zarizeni
    DeviceInfo                   device_info_;
    crypto::P256PublicKey        user_public_key_{};
    std::optional<HeldList>      held_;                 // seznam uctu, jak ho toto spojeni videlo naposled
    OperationState               registration_;
    OperationState               pairing_;
    std::map<Id16, KnownPairing> known_pairings_;       // zadosti dorucene tomuto pocitaci (device_add_pending)
};

}  // namespace ithaca::ap::control
