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
// Vychozi verze ridicich zprav je verze 4 (kControlProtocolVersionAccountBinding): parovani se
// zavazkem a vazbou na ucet, pozvanky s peer_user_id a result_box, push a offline schranka.
// Nizsi verze lze pro testy vyjednat explicitne pres Config::protocol_versions.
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
#include <ithaca/ap/secure/pairing.h>
#include <ithaca/ap/secure/random_source.h>
#include <ithaca/ap/secure/relay_channel.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/log/log.h>

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ithaca::ap::control {

// ---- Prikazy pro relay ------------------------------------------------------------------------------

// `hello`: co relay o zarizeni vi. Vysledek: Ok (+ account, pending) · RealmUnknown · Unavailable.
// `hint_user_id` je neovereny user_id z `hello.device_list` (prazdne bez seznamu) pro atomickou migraci A -> B.
struct LookupDevice {
    std::string realm;
    std::string hint_user_id;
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
    // Jen verze 1-3 (dnes vzdy chybi: device_add_request pod verzi 4 automat odmita). Podpis vazany na
    // ucet prijde az v DeviceAddSignedCmd.
    std::optional<crypto::P256Signature> key_agreement_signature;
    // Verze 2: zavazek noveho zarizeni (relay ho ulozi k parovani a posle v device_add_pending).
    std::optional<secure::PairingCommit> commit;
};
// `device_add_confirm`: overit kod TOTP uctu. Po Ok relay rozesle device_add_pending pocitacum.
// Vysledek: Ok (user_id, user_public_key, email) · BadCode · Expired · NotAllowed · Throttled ·
// PeerOffline · Unavailable.
struct VerifyDeviceAddCode {
    Id16        pairing_id{};
    std::string totp_code;
};
// `device_add_approve` proslo kontrolami spojeni: atomicky rozhodnout parovani a ulozit seznam
// (jen kdyz relay stale drzi seznam s `held_list_hash`). Vysledek: Ok (email) · Expired ·
// AlreadyResolved · StaleList · NotAllowed · Invalid · Unavailable.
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
// `connect` (cil je v seznamu uctu a neni to volajici). Relay overi roli a pritomnost cile, vyda
// tokeny a cili posle incoming_session. Vysledek: Ok (id = session_id, session_token, leg_node) ·
// NotAllowed · PeerOffline · Unavailable.
struct OpenSession {
    std::string user_id;
    std::string realm;
    DeviceId    target_device_id{};
    std::string application;
};
// Zarizeni zije (`ping` nebo odpoved na `ping`): obnovit pritomnost. Bez vysledku.
struct RefreshPresence {};
// Automat spojeni ukoncil: zavrit transport a uklidit rejstrik. Bez vysledku.
struct CloseTransport {
    CloseReason reason = CloseReason::None;
};
// Pozvanky kontaktu a odebrani hrany kontaktu (registrovane zarizeni).
struct InviteCreateCmd {
    std::string          realm;
    std::string          user_id;
    InviteHandle         handle{};
    std::vector<uint8_t> box;
};
struct InviteCancelCmd {
    std::string  realm;
    std::string  user_id;
    InviteHandle handle{};
};
struct InviteFetchCmd {
    std::string  realm;
    std::string  user_id;
    InviteHandle handle{};
};
struct InviteAcceptCmd {
    std::string          realm;
    std::string          user_id;
    InviteHandle         handle{};
    std::vector<uint8_t> box;
};
struct InviteDoneCmd {
    std::string  realm;
    std::string  user_id;
    InviteHandle handle{};
    // Verze 3: neprusvitny box vysledku (1..256 B), relay ho ulozi k vysledku pozvanky a preda
    // prijemci v invite_result (a ve vysledku invite_status). Chybi = verze 2 nebo bez boxu.
    std::optional<std::vector<uint8_t>> box{};
};
struct InviteRejectCmd {
    std::string  realm;
    std::string  user_id;
    InviteHandle handle{};
};
struct InviteStatusCmd {
    std::string  realm;
    std::string  user_id;
    InviteHandle handle{};
};
struct ContactRemoveCmd {
    std::string realm;
    std::string user_id;
    std::string peer_user_id;
};
// Synchronizace skupinovych hran na relayi. Vysledek: Ok · NotAllowed · Invalid · Throttled · Unavailable
// · GroupLimit (128 skupin uctu) · GroupMemberLimit (32 clenu) - u spojeni verze 1 jako not_allowed.
struct GroupEdgesSyncCmd {
    std::string              realm;
    std::string              user_id;
    std::string              group_id;
    std::vector<std::string> member_user_ids;
    bool                     remove = false;
};

// ---- Verze 2: parovani se zavazkem, push, offline schranka (docs/ap/pairing.md, docs/ap/mailbox.md) ----

// `device_add_challenge` od schvalujiciho zarizeni A (zadost se zavazkem, ktera mu prisla, je platna
// a nerozhodnuta). Relay ATOMICKY svaze parovani s prvnim A (napr. SET NX), posle novemu zarizeni
// `device_add_challenged{pairing_id, nonce_a}` a ostatnim zarizenim uctu `device_add_claimed`.
// Vysledek: Ok · AlreadyResolved (svazano s jinym zarizenim nebo rozhodnuto) · Expired ·
// NotAllowed · PeerOffline (nove zarizeni nema spojeni) · Unavailable.
struct DeviceAddChallengeCmd {
    std::string          realm;
    std::string          user_id;
    Id16                 pairing_id{};
    secure::PairingNonce nonce_a{};
};
// `device_add_reveal` od noveho zarizeni B (az po `device_add_challenged`, jednou). Relay posle
// svazanemu A `device_add_revealed{pairing_id, nonce_b}`. Zavazek uz automat overil, kdyz zadost
// vznikla na tomto spojeni. Vysledek: Ok · Expired · NotAllowed · PeerOffline · Unavailable.
struct DeviceAddRevealCmd {
    std::string          realm;
    Id16                 pairing_id{};
    secure::PairingNonce nonce_b{};
};
// ---- Verze 4: pridani zarizeni vazane na ucet (docs/ap/pairing.md, kap. "Verze 4") ----------------

// `device_add_account` od schvalujiciho zarizeni A (zadost otevrel prave A, reveal dorucen). Relay
// overi, ze je parovani svazane s timto A (bound_device_id), a posle novemu zarizeni B
// `device_add_account_delivered{pairing_id, sealed}`. Obsah je pro relay nepruhledny.
// Vysledek: Ok · Expired · NotAllowed · PeerOffline (B nema spojeni) · Unavailable.
struct DeviceAddAccountCmd {
    std::string          realm;
    std::string          user_id;
    Id16                 pairing_id{};
    std::vector<uint8_t> sealed;
};
// `device_add_signed` od noveho zarizeni B: automat uz overil podpis ap-ka/2 proti realm spojeni a
// user_id z `device_add_confirm`. Relay podpis ulozi k parovani a posle svazanemu A
// `device_add_signature{pairing_id, key_agreement_signature}`.
// Vysledek: Ok · Expired · NotAllowed · PeerOffline (A nema spojeni) · Unavailable.
struct DeviceAddSignedCmd {
    std::string           realm;
    std::string           user_id;
    Id16                  pairing_id{};
    crypto::P256Signature key_agreement_signature{};
};
// `push_register`: ulozit token push zarizeni (TAJEMSTVI - nelogovat, nevracet). Novy token prepise stary.
// Vysledek: Ok · Invalid · Throttled · Unavailable.
struct PushRegisterCmd {
    std::string  realm;
    std::string  user_id;
    DeviceId     device_id{};
    PushPlatform platform = PushPlatform::Fcm;
    std::string  token;
};
// `push_unregister`: zapomenout token zarizeni. Vysledek: Ok · Unavailable.
struct PushUnregisterCmd {
    std::string realm;
    std::string user_id;
    DeviceId    device_id{};
};
// `mailbox_put`: ulozit nepruhledny box do schranky ciloveho zarizeni (vlastni zarizeni uctu, nebo
// zarizeni kontaktu - to overi relay podle hran). Meze na cilove zarizeni: 512 polozek, 4 MiB,
// 128 polozek od jednoho odesilajiciho zarizeni (kMailbox*). Po ulozeni relay cili posle
// `mailbox_available` (ma-li spojeni), jinak ho vzbudi pres push (audit push_wake).
// Vysledek: Ok (mailbox_item_id, expires_at) · NotAllowed · MailboxFull · Throttled · Unavailable.
struct MailboxPutCmd {
    std::string          realm;
    std::string          user_id;
    DeviceId             from_device_id{};
    DeviceId             target_device_id{};
    bool                 own_device = false;   // cil je v seznamu uctu odesilatele
    std::vector<uint8_t> box;
    uint32_t             expires_in = 0;
};
// `mailbox_fetch`: nejstarsi nevyprsene polozky schranky tohoto zarizeni (nejvys max_items).
// Vysledek: Ok (mailbox_items, mailbox_more) · Unavailable. Automat polozky, ktere se nevejdou do
// jedne zpravy, odrizne a nastavi `more`.
struct MailboxFetchCmd {
    std::string realm;
    std::string user_id;
    DeviceId    device_id{};
    uint32_t    max_items = 0;
};
// `mailbox_ack`: smazat potvrzene polozky (nezname id se ignoruji). Vysledek: Ok · Unavailable.
struct MailboxAckCmd {
    std::string                realm;
    std::string                user_id;
    DeviceId                   device_id{};
    std::vector<MailboxItemId> item_ids;
};

using CommandBody = std::variant<LookupDevice, StoreDeviceList, SessionReady, StartRegistration, VerifyRegistrationCode,
                                 CreateAccount, CancelRegistration, StartDeviceAdd, VerifyDeviceAddCode, ApproveDeviceAdd,
                                 RejectDeviceAdd, OpenSession, RefreshPresence, CloseTransport,
                                 InviteCreateCmd, InviteCancelCmd, InviteFetchCmd, InviteAcceptCmd, InviteDoneCmd,
                                 InviteRejectCmd, InviteStatusCmd, ContactRemoveCmd, GroupEdgesSyncCmd,
                                 DeviceAddChallengeCmd, DeviceAddRevealCmd, PushRegisterCmd, PushUnregisterCmd,
                                 MailboxPutCmd, MailboxFetchCmd, MailboxAckCmd, DeviceAddAccountCmd,
                                 DeviceAddSignedCmd>;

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
    AlreadyResolved, StaleList, EmailFailed, Unavailable,
    InviteInvalid, InviteExpired, ContactLimit,
    MailboxFull, GroupLimit, GroupMemberLimit,   // verze 2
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

// Politika a schopnosti realmu vracene v lookup_device (nebo vychozi z ControlServer::Config).
struct RealmPolicy {
    bool                     allow_phone_user_key = false;
    uint32_t                 max_devices = identity::kDeviceListMaxDevices;
    std::vector<std::string> cross_account_applications;
    bool operator==(const RealmPolicy&) const = default;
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
    std::optional<RealmPolicy>   realm_policy;
    crypto::P256PublicKey user_public_key{};
    bool          account_reset = false;
    SessionToken  session_token{};
    std::string   leg_node;
    // Pole pro vysledky prikazu invite_*.
    InviteHandle         invite_handle{};
    std::vector<uint8_t> invite_box;
    uint32_t             expires_in = 0;
    InviteOutcome        invite_outcome = InviteOutcome::Pending;
    // invite_fetch (verze 4): ucet tvurce pozvanky ("u_" + 32 hex) ze zaznamu pozvanky u relay (JSON
    // "peer_user_id"). Na spojeni verze 4 povinny, nizsi verze ho nedostane.
    std::string          invite_peer_user_id;
    // Pole pro vysledky prikazu mailbox_* (verze 2).
    MailboxItemId            mailbox_item_id{};
    std::vector<MailboxItem> mailbox_items;
    bool                     mailbox_more = false;
};

// ---- Automat ---------------------------------------------------------------------------------------

class ControlServer {
public:
    struct Config {
        ByteView              service_private_key;      // soukromy klic sluzby X25519 (32 B); cte se jen v create() (kopie v handshaku, smaze se po nem); ControlServer zadnou kopii nedrzi
        secure::RandomSource* random = nullptr;         // nullptr = system
        log::Logger*          logger = nullptr;         // nullptr = nelogovat
        std::string           node;                     // uzel relay (pole `node` logu)
        std::string           client_address;           // adresa zarizeni (pole `client_address` logu)
        std::vector<uint16_t> protocol_versions = {kControlProtocolVersionAccountBinding};   // verze ridicich zprav (vychozi 4)
        ControlTiming         timing;
        bool                  record_messages = false;  // zaznam otevrenych zprav (testy)
        // Politika realmu: smi zarizeni tridy Phone drzet obaleny uzivatelsky klic a schvalovat pridani?
        bool                  allow_phone_user_key = false;
        // Maximalni pocet zarizeni v seznamu uctu (vychozi 64; lze prepsat v lookup_device.realm_policy).
        uint32_t              max_devices = identity::kDeviceListMaxDevices;
        // Aplikace povolene pro meziuctove `connect` na zarizeni mimo vlastni seznam.
        std::vector<std::string> cross_account_applications;
        // Volitelne vyhledani uctu podle user_id pri atomicke migraci zarizeni A -> B v completeLookup,
        // kdyz relay nenasel nove device_id, ale `hello` nese podepsany `device_list` (verze N+1).
        std::function<std::optional<ServerAccount>(std::string_view realm, std::string_view user_id)>
                              lookup_account_by_user_id;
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
    // Vyjednana verze ridicich zprav (0 pred hello).
    uint16_t                     protocolVersion() const noexcept { return protocol_version_; }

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
        // Verze 2 (parovani na strane noveho zarizeni): zavazek zadosti z tohoto spojeni.
        std::optional<secure::PairingCommit> commit;
        crypto::P256PublicKey                key_agreement_key{};
        bool                                 challenged = false;   // device_add_challenged odeslano
        bool                                 revealed = false;     // device_add_reveal prijat
        // Verze 4 (nove zarizeni): ucet dorucen, podpis ap-ka/2 odeslan nebo odmitnut (jen jeden pokus).
        bool                                 account_delivered = false;
        bool                                 signed_sent = false;
    };
    struct KnownPairing {
        DeviceId    new_device_id{};
        DeviceClass device_class = DeviceClass::Computer;
        uint64_t    expires_at = 0;
        bool        resolved = false;
        // Verze 2: zadost se zavazkem - rozhoduje jen zarizeni, ktere ji otevrelo a dostalo reveal.
        bool        commitment = false;
        bool        claimed = false;            // challenge od tohoto spojeni prijat relay
        bool        claimed_elsewhere = false;  // device_add_claimed: resi jine zarizeni
        bool        revealed = false;           // device_add_revealed doruceno
        // Verze 4 (schvalujici zarizeni): ucet poslan, podpis ap-ka/2 dorucen.
        bool        account_sent = false;
        bool        signature_delivered = false;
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

    void handleMessage(ByteView plaintext, uint64_t now_ms);
    void drainQueue(uint64_t now_ms);
    void startRequest(const Request& request, uint64_t now_ms);
    void startHello(const Hello& hello);
    void startApprove(const DeviceAddApprove& approve, uint64_t now_ms);
    void startReject(const DeviceAddReject& reject, uint64_t now_ms);
    bool startVersion2(const Request& request, uint64_t now_ms);
    void startVersion4(const Request& request, uint64_t now_ms);
    Status completeVersion4(const CommandResult& result, bool& handled);
    Status completeVersion2(const CommandResult& result, bool& handled);
    const KnownPairing* decisionPairing(const Id16& pairing_id, std::string_view step, uint64_t now_ms);

    Status completeLookup(const CommandResult& result);
    void   continueHello();
    Status completeCommand(const CommandResult& result);
    static bool parseHeld(const std::vector<uint8_t>& signed_list, HeldList& out);
    bool   notificationFits(const Notification& notification) const noexcept;

    Config                                      config_;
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
    bool                         allow_phone_user_key_ = false;
    uint32_t                     max_devices_ = identity::kDeviceListMaxDevices;
    std::vector<std::string>     cross_account_applications_;
    OperationState               registration_;
    OperationState               pairing_;
    std::map<Id16, KnownPairing> known_pairings_;       // zadosti dorucene tomuto pocitaci (device_add_pending)
    uint16_t                     protocol_version_ = 0; // vyjednana verze ridicich zprav (po hello)
};

}  // namespace ithaca::ap::control
