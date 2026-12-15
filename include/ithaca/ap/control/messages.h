// @component ap_control
// @purpose   Typovane ridici zpravy protokolu ap (pozadavky, vysledky, chyby, oznameni) a jejich prisny kodek nad deterministickym CBOR.
// @depends   core, crypto, ap_codec, ap_secure, ap_identity
// @thread    any
//
// Zavazne schema: docs/protocols/ap-messages.cddl; prehled a pravidla: ap-messages.md.
// Jedna zprava = otevreny text jednoho ramce obalu relay (nejvys 65 519 B).
//
// Kodovani zpravu pred vracenim overi stejnymi pravidly jako dekodovani - zpravu mimo schema
// nejde zakodovat (InvalidArgument). Dekodovani je prisne: neznamy, chybejici nebo opakovany klic,
// nekanonicky tvar a hodnota mimo schema = Invalid.
//
// Podepsany seznam zarizeni (`device_list`) se drzi jako bajty obalu signed_device_list
// ([list_bytes, signature], ap-registry.md) - presne jak prisly, nikdy znovu kodovane. Kodek
// overuje jen tvar obalu (pole dvou retezcu bajtu, podpis 64 B); obsah a podpis seznamu posuzuji
// pravidla prijeti vrstvy identity (identity::acceptDeviceList).
//
// Vlakno: libovolne mimo RT (alokace). Bez I/O.
#pragma once

#include <ithaca/ap/codec/cbor.h>
#include <ithaca/ap/identity/device_list.h>
#include <ithaca/ap/secure/types.h>
#include <ithaca/core/result.h>
#include <ithaca/crypto/p256.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ithaca::ap::control {

using crypto::ByteView;
using identity::DeviceClass;
using secure::DeviceId;

// registration_id, pairing_id, session_id: 16 nahodnych bajtu, prideluje relay.
using Id16 = std::array<uint8_t, 16>;
// session_token: 32 nahodnych bajtu, jednorazovy.
using SessionToken = std::array<uint8_t, 32>;

// Verze ridicich zprav (tohoto katalogu), kterou knihovna umi.
inline constexpr uint16_t kControlProtocolVersion = 1;
// Nejvetsi ridici zprava (otevreny text jednoho ramce obalu relay).
inline constexpr size_t kControlMessageMaxSize = secure::kFramePlaintextMax;
inline constexpr uint32_t kRetryAfterMax = 86400;
inline constexpr size_t kDevicesStatusMaxDevices = 64;
inline constexpr size_t kRecentAddressesMax = 5;
inline constexpr uint32_t kReplacementSecondsMax = 720 * 3600;   // 720 h (realm.<jmeno>.max_devices_replacement_hours)
// Uvod do kontaktu (pozvanka, docs/protocols/ap-messages.md kap. 8): delka uchytu, meze boxu, lhuty a
// nejvetsi pocet hran v seznamu kontaktu. Lhuty meri relay; zarizeni dostava jen zbyvajici sekundy.
inline constexpr size_t   kInviteHandleSize = 8;
inline constexpr size_t   kInviteBoxMin = 29;
inline constexpr size_t   kInviteBoxMax = 4096;
inline constexpr uint32_t kInviteWindowSeconds = 300;
inline constexpr size_t   kContactsMax = 512;

// ---- Vycty ---------------------------------------------------------------------------------------

// Typ zpravy (pole `type`). Pozadavky: Hello .. Ping; oznameni: RegisterEmailConfirmed .. Bye.
enum class MessageType : uint8_t {
    Hello, Register, RegisterConfirm, AccountInit, RegisterCancel,
    DeviceAddRequest, DeviceAddConfirm, DeviceAddApprove, DeviceAddReject, Connect,
    InviteCreate, InviteCancel, InviteFetch, InviteAccept, InviteReject, InviteDone, InviteStatus,
    ContactRemove, ContactList, Ping,
    RegisterEmailConfirmed, RegisterExpired, DeviceAddPending, DeviceAddResult, DeviceAddResolved,
    IncomingSession, DeviceListUpdate, DevicesStatus, InviteRequest, InviteCancelled, InviteResult, Bye,
};
// "hello", "register", ... Vlakno: libovolne, RT-SAFE.
const char* messageTypeName(MessageType type) noexcept;
// Je to typ pozadavku (ma request_id a odpovida se na nej)? Vlakno: libovolne, RT-SAFE.
bool isRequestType(MessageType type) noexcept;
// Typ podle jmena; nullopt pro nezname jmeno.
std::optional<MessageType> messageTypeFromName(std::string_view name) noexcept;

// Kod chyby v odpovedi (ap-messages.md, kap. 8).
enum class ProtocolError : uint8_t {
    VersionIncompatible, RealmUnknown, RealmFull, RealmLocked, BadCode, Throttled, Expired, PeerOffline,
    AlreadyResolved, StaleList, NotAllowed, Invalid, UnknownType, Unavailable,
    InviteInvalid, InviteExpired, ContactLimit, DeviceLimit,
};
// "version_incompatible", ... Vlakno: libovolne, RT-SAFE.
const char* protocolErrorName(ProtocolError error) noexcept;
std::optional<ProtocolError> protocolErrorFromName(std::string_view name) noexcept;

// Chyba v odpovedi. `retry_after` (1 .. 86 400 s) povinne a jen u Throttled a Unavailable, jinak 0.
struct ErrorInfo {
    ProtocolError code = ProtocolError::Invalid;
    uint32_t      retry_after = 0;
    bool operator==(const ErrorInfo&) const = default;
};

enum class ByeReason : uint8_t { Shutdown, Replaced, Revoked, Invalid, Expired };
const char* byeReasonName(ByeReason reason) noexcept;

enum class DeviceRole : uint8_t { Client, Server, Both };
const char* deviceRoleName(DeviceRole role) noexcept;

enum class DeviceState : uint8_t { Unregistered, Registered };
const char* deviceStateName(DeviceState state) noexcept;

enum class PendingKind : uint8_t { Registration, DeviceAdd };
const char* pendingKindName(PendingKind kind) noexcept;

enum class PendingState : uint8_t { WaitingEmail, WaitingCode, WaitingAccountInit, WaitingApproval, Approved, Rejected };
const char* pendingStateName(PendingState state) noexcept;

enum class DeviceAddOutcome : uint8_t { Approved, Rejected, Expired };
const char* deviceAddOutcomeName(DeviceAddOutcome outcome) noexcept;

// Stav pozvanky pro toho, kdo ji prijal (`invite_status`): Waiting = ceka se na schvaleni (s `expires_in`).
enum class InviteState : uint8_t { Waiting, Done, Rejected, Expired };
const char* inviteStateName(InviteState state) noexcept;
// Konec pozvanky (`invite_result`).
enum class InviteOutcome : uint8_t { Done, Rejected, Expired };
const char* inviteOutcomeName(InviteOutcome outcome) noexcept;

// ---- Spolecne casti ------------------------------------------------------------------------------

struct DeviceInfo {
    std::string device_name;                            // 1-64 B UTF-8, bez ridicich znaku
    DeviceClass device_class = DeviceClass::Computer;
    DeviceRole  role = DeviceRole::Both;
    std::string os_account;                             // 1-128 B
    std::string os_version;                             // 1-64 B
    std::string ap_version;                          // "hlavni.mensi.oprava"
    bool operator==(const DeviceInfo&) const = default;
};

// Rozpracovana operace zarizeni, kterou relay jeste drzi (hello_result.pending).
struct Pending {
    PendingKind  kind = PendingKind::Registration;
    Id16         id{};                                  // registration_id nebo pairing_id
    PendingState state = PendingState::WaitingEmail;
    uint64_t     expires_at = 0;
    std::string  user_id;                               // jen registration / waiting_account_init
    std::optional<crypto::P256PublicKey> user_public_key;   // device_add / waiting_approval, approved
    std::vector<uint8_t> device_list;                   // device_add / approved (signed_device_list)
    std::vector<uint8_t> wrapped_user_key;              // device_add / approved, nepovinne (113 B)
    bool operator==(const Pending&) const = default;
};

// ---- Pozadavky (zarizeni -> relay; relay posila jen Ping) -------------------------------------------

struct Hello {
    std::string           realm;
    std::vector<uint16_t> protocol_versions = {kControlProtocolVersion};
    DeviceInfo            device_info;
    std::vector<uint8_t>  device_list;                  // signed_device_list; prazdne = chybi
    bool operator==(const Hello&) const = default;
};
struct Register {
    std::string email;
    std::string device_name;
    DeviceClass device_class = DeviceClass::Computer;
    std::string realm;
    bool operator==(const Register&) const = default;
};
struct RegisterConfirm {
    Id16        registration_id{};
    std::string totp_code;
    bool operator==(const RegisterConfirm&) const = default;
};
struct AccountInit {
    crypto::P256PublicKey user_public_key{};
    std::vector<uint8_t>  device_list;
    bool operator==(const AccountInit&) const = default;
};
struct RegisterCancel {
    Id16 registration_id{};
    bool operator==(const RegisterCancel&) const = default;
};
struct DeviceAddRequest {
    std::string           email;
    std::string           device_name;
    DeviceClass           device_class = DeviceClass::Computer;
    crypto::P256PublicKey key_agreement_key{};
    crypto::P256Signature key_agreement_signature{};
    bool operator==(const DeviceAddRequest&) const = default;
};
struct DeviceAddConfirm {
    Id16        pairing_id{};
    std::string totp_code;
    bool operator==(const DeviceAddConfirm&) const = default;
};
struct DeviceAddApprove {
    Id16                 pairing_id{};
    std::vector<uint8_t> device_list;
    std::vector<uint8_t> wrapped_user_key;              // 113 B; prazdne = chybi (telefon)
    bool operator==(const DeviceAddApprove&) const = default;
};
struct DeviceAddReject {
    Id16 pairing_id{};
    bool operator==(const DeviceAddReject&) const = default;
};
struct Connect {
    DeviceId    target_device_id{};
    std::string application;
    bool operator==(const Connect&) const = default;
};

// ---- Uvod do kontaktu (osobni jednorazova pozvanka; relay nezna tajemstvi, vidi jen uchyt a boxy) ----
using InviteHandle = std::array<uint8_t, kInviteHandleSize>;

// Zalozi pozvanku: `box` je box_a (uzivatelsky klic a seznam zakladatele zasifrovane tajemstvim, ktere relay nema).
struct InviteCreate {
    InviteHandle         handle{};
    std::vector<uint8_t> box;                           // kInviteBoxMin .. kInviteBoxMax
    bool operator==(const InviteCreate&) const = default;
};
struct InviteCancel {
    InviteHandle handle{};
    bool operator==(const InviteCancel&) const = default;
};
struct InviteFetch {
    InviteHandle handle{};
    bool operator==(const InviteFetch&) const = default;
};
// Prijeti pozvanky: `box` je box_b pro zakladatele (relay ho jen preda, neuklada).
struct InviteAccept {
    InviteHandle         handle{};
    std::vector<uint8_t> box;
    bool operator==(const InviteAccept&) const = default;
};
struct InviteReject {
    InviteHandle handle{};
    bool operator==(const InviteReject&) const = default;
};
struct InviteDone {
    InviteHandle handle{};
    bool operator==(const InviteDone&) const = default;
};
struct InviteStatus {
    InviteHandle handle{};
    bool operator==(const InviteStatus&) const = default;
};
// Smaze spolecnou hranu s uctem `user_id` (obema stranam, nikomu se to neoznamuje).
struct ContactRemove {
    std::string user_id;
    bool operator==(const ContactRemove&) const = default;
};
struct ContactList {
    bool operator==(const ContactList&) const = default;
};
struct Ping {
    bool operator==(const Ping&) const = default;
};

using RequestBody = std::variant<Hello, Register, RegisterConfirm, AccountInit, RegisterCancel, DeviceAddRequest,
                                 DeviceAddConfirm, DeviceAddApprove, DeviceAddReject, Connect, InviteCreate,
                                 InviteCancel, InviteFetch, InviteAccept, InviteReject, InviteDone, InviteStatus,
                                 ContactRemove, ContactList, Ping>;

struct Request {
    uint32_t    request_id = 0;
    RequestBody body;
    bool operator==(const Request&) const = default;
};
// Typ zpravy pozadavku. Vlakno: libovolne, RT-SAFE.
MessageType requestType(const RequestBody& body) noexcept;

// ---- Vysledky ------------------------------------------------------------------------------------

struct EmptyResult {
    bool operator==(const EmptyResult&) const = default;
};
struct HelloResult {
    DeviceState            device_state = DeviceState::Unregistered;
    std::string            user_id;                     // prave u Registered
    uint16_t               protocol_version = kControlProtocolVersion;
    std::optional<Pending> pending;
    bool operator==(const HelloResult&) const = default;
};
struct RegisterResult {
    Id16        registration_id{};
    std::string registration_code;                      // 4 cislice
    uint64_t    expires_at = 0;
    bool operator==(const RegisterResult&) const = default;
};
struct RegisterConfirmResult {
    std::string user_id;
    bool operator==(const RegisterConfirmResult&) const = default;
};
struct DeviceAddRequestResult {
    Id16     pairing_id{};
    uint64_t expires_at = 0;
    bool operator==(const DeviceAddRequestResult&) const = default;
};
struct DeviceAddConfirmResult {
    crypto::P256PublicKey user_public_key{};
    bool operator==(const DeviceAddConfirmResult&) const = default;
};
struct ConnectResult {
    Id16         session_id{};
    SessionToken session_token{};
    std::string  leg_node;
    bool operator==(const ConnectResult&) const = default;
};
struct InviteCreateResult {
    uint32_t expires_in = 0;                            // 1 .. 300 s od doruceni na relay
    bool operator==(const InviteCreateResult&) const = default;
};
struct InviteFetchResult {
    std::vector<uint8_t> box;                           // box_a
    bool operator==(const InviteFetchResult&) const = default;
};
struct InviteAcceptResult {
    uint32_t expires_in = 0;                            // zbyva zakladateli na schvaleni (1 .. 300 s)
    bool operator==(const InviteAcceptResult&) const = default;
};
struct InviteStatusResult {
    InviteState state = InviteState::Waiting;
    uint32_t    expires_in = 0;                         // jen u Waiting (1 .. 300 s)
    bool operator==(const InviteStatusResult&) const = default;
};
struct ContactEntry {
    std::string user_id;
    uint64_t    since = 0;                              // kdy hrana vznikla
    bool operator==(const ContactEntry&) const = default;
};
struct ContactListResult {
    std::vector<ContactEntry> contacts;                 // 0 .. 512
    bool operator==(const ContactListResult&) const = default;
};

using ResultBody = std::variant<EmptyResult, HelloResult, RegisterResult, RegisterConfirmResult, DeviceAddRequestResult,
                                DeviceAddConfirmResult, ConnectResult, InviteCreateResult, InviteFetchResult,
                                InviteAcceptResult, InviteStatusResult, ContactListResult>;

// ---- Oznameni (relay -> zarizeni; Bye obema smery) --------------------------------------------------

struct RegisterEmailConfirmed {
    Id16     registration_id{};
    uint64_t expires_at = 0;
    bool operator==(const RegisterEmailConfirmed&) const = default;
};
struct RegisterExpired {
    Id16 registration_id{};
    bool operator==(const RegisterExpired&) const = default;
};
struct DeviceAddPending {
    Id16                    pairing_id{};
    std::string             device_name;
    DeviceClass             device_class = DeviceClass::Computer;
    crypto::P256PublicKey   signing_key{};
    crypto::P256PublicKey   key_agreement_key{};
    crypto::P256Signature   key_agreement_signature{};
    uint64_t                requested_at = 0;
    uint64_t                expires_at = 0;
    std::string             client_address;
    std::optional<DeviceId> replaces_device_id;
    bool operator==(const DeviceAddPending&) const = default;
};
struct DeviceAddResult {
    Id16                 pairing_id{};
    DeviceAddOutcome     outcome = DeviceAddOutcome::Rejected;
    std::vector<uint8_t> device_list;                   // jen Approved
    std::vector<uint8_t> wrapped_user_key;              // jen Approved, nepovinne
    bool operator==(const DeviceAddResult&) const = default;
};
struct DeviceAddResolved {
    Id16                    pairing_id{};
    DeviceAddOutcome        outcome = DeviceAddOutcome::Rejected;
    std::optional<DeviceId> resolved_by_device_id;      // prave kdyz outcome neni Expired
    bool operator==(const DeviceAddResolved&) const = default;
};
struct IncomingSession {
    Id16         session_id{};
    DeviceId     from_device_id{};
    std::string  application;
    SessionToken session_token{};
    std::string  leg_node;
    bool operator==(const IncomingSession&) const = default;
};
struct DeviceListUpdate {
    std::vector<uint8_t> device_list;
    bool operator==(const DeviceListUpdate&) const = default;
};
struct RecentAddress {
    std::string address;
    uint64_t    seen_at = 0;
    bool operator==(const RecentAddress&) const = default;
};
struct DeviceStatus {
    DeviceId                   device_id{};
    bool                       online = false;
    DeviceInfo                 device_info;
    std::vector<RecentAddress> recent_addresses;        // nejvys 5, od nejnovejsi
    // Jen u nahrazujiciho zarizeni uctu na limitu `max_devices` (ap-messages.md kap. 7.5): kolik sekund zbyva do
    // lhuty, po jejimz uplynuti relay zarizeni vyradi; 0 = uz vyrazeno u relay (podepsany seznam je cisti `revoke`).
    std::optional<uint32_t>    replacement_expires_in;
    bool operator==(const DeviceStatus&) const = default;
};
struct DevicesStatus {
    std::vector<DeviceStatus> devices;                  // 1-64
    bool operator==(const DevicesStatus&) const = default;
};
// Zakladateli: nekdo pozvanku prijal; `box` je box_b, `expires_in` zbyva na schvaleni.
struct InviteRequest {
    InviteHandle         handle{};
    std::vector<uint8_t> box;
    uint32_t             expires_in = 0;
    bool operator==(const InviteRequest&) const = default;
};
// Zarizeni zakladatele: pozvanka zanikla (nove QR stejneho uctu ji nahradilo).
struct InviteCancelled {
    InviteHandle handle{};
    bool operator==(const InviteCancelled&) const = default;
};
// Tomu, kdo pozvanku prijal: jak skoncila.
struct InviteResult {
    InviteHandle  handle{};
    InviteOutcome outcome = InviteOutcome::Done;
    bool operator==(const InviteResult&) const = default;
};
struct Bye {
    ByeReason reason = ByeReason::Shutdown;
    bool operator==(const Bye&) const = default;
};

using Notification = std::variant<RegisterEmailConfirmed, RegisterExpired, DeviceAddPending, DeviceAddResult,
                                  DeviceAddResolved, IncomingSession, DeviceListUpdate, DevicesStatus, InviteRequest,
                                  InviteCancelled, InviteResult, Bye>;
MessageType notificationType(const Notification& notification) noexcept;

// ---- Kodovani --------------------------------------------------------------------------------------

// Vsechny vraci otevreny text jedne zpravy. Chyba: InvalidArgument (hodnota nesplnuje schema nebo
// zprava presahuje 65 519 B).
Result<std::vector<uint8_t>> encodeRequest(const Request& request);
Result<std::vector<uint8_t>> encodeResult(uint32_t reply_to, const ResultBody& result);
Result<std::vector<uint8_t>> encodeError(uint32_t reply_to, const ErrorInfo& error);
Result<std::vector<uint8_t>> encodeNotification(const Notification& notification);

// ---- Dekodovani ------------------------------------------------------------------------------------

enum class MessageKind : uint8_t { Request, Response, Notification };

// Proc zpravu nejde prijmout (ap-messages.md, kap. 1).
enum class DecodeFailure : uint8_t {
    None,
    Invalid,       // nejde dekodovat, nekanonicka, klic nebo hodnota mimo schema
    UnknownType,   // neznamy `type`
    TooLarge,      // delsi nez 65 519 B
};

// Odpoved: vysledek zustava jako hodnota CBOR, dokud prijemce podle `reply_to` neurci, na ktery
// pozadavek odpovida (decodeResult).
struct Response {
    uint32_t         reply_to = 0;
    bool             is_error = false;
    ErrorInfo        error;                             // plati pri is_error
    codec::CborValue result;                            // plati pri !is_error (mapa)
};

struct DecodedMessage {
    DecodeFailure              failure = DecodeFailure::None;
    // Vyplnene, kdyz slo z mapy precist i u vadne zpravy (pozadavek se znamym request_id dostane
    // odpoved chybou; vse ostatni vadne = bye s duvodem invalid):
    std::optional<MessageKind> kind;
    std::optional<uint32_t>    request_id;              // u pozadavku
    // Plati pri failure == None podle `kind`:
    Request                    request;
    Response                   response;
    Notification               notification;
};

// Prisne dekoduje jednu zpravu. Chybu hlasi polem `failure` (nikdy nevraci neplatnou zpravu).
DecodedMessage decodeMessage(ByteView data);

// Dekoduje vysledek podle typu pozadavku, na ktery odpovida (hello -> HelloResult, ping ->
// EmptyResult ...). Chyba: Format (vysledek nesplnuje schema), InvalidArgument (typ neni pozadavek).
Result<ResultBody> decodeResult(MessageType request_type, const codec::CborValue& result);

// ---- Kontroly textovych poli (schema) --------------------------------------------------------------
// Vsechny: vlakno libovolne, RT-SAFE, chybu nehlasi.

bool validRealm(std::string_view realm) noexcept;              // [a-z][a-z0-9-]{0,31}
bool validEmail(std::string_view email) noexcept;              // jen mala pismena ASCII, cast pred @ 1-64, za @ 1-189
bool validUserId(std::string_view user_id) noexcept;           // "u_" + 32 hex malymi
bool validDeviceName(std::string_view name) noexcept;          // 1-64 B UTF-8 bez ridicich znaku
bool validApplication(std::string_view application) noexcept;  // [a-z][a-z0-9]{0,31}
bool validVersionText(std::string_view version) noexcept;      // cisla 1-5 cislic oddelena teckami, tri casti
bool validClientAddress(std::string_view address) noexcept;    // [0-9a-f.:]{2,45}
bool validLegNode(std::string_view leg_node) noexcept;         // [a-z0-9]{1,16}
bool validTotpCode(std::string_view code) noexcept;            // 6 cislic
bool validRegistrationCode(std::string_view code) noexcept;    // 4 cislice
bool validDeviceInfo(const DeviceInfo& info) noexcept;

// E-mail malymi pismeny ASCII (prevadi odesilatel pred `register` a `device_add_request`).
std::string lowercaseEmail(std::string_view email);

}  // namespace ithaca::ap::control
