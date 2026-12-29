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
#include <ithaca/ap/secure/pairing.h>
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
// Uchyt pozvanky kontaktu: 8 nahodnych bajtu (64 bitu).
using InviteHandle = std::array<uint8_t, 8>;

// Verze ridicich zprav (tohoto katalogu), kterou knihovna umi.
inline constexpr uint16_t kControlProtocolVersion = 1;
// Verze 2 = verze 1 + parovaci kod se zavazkem (device_add_challenge / device_add_reveal, pole
// `commit`) + offline schranka a push (push_*, mailbox_*) + chyby mailbox_full, group_limit a
// group_member_limit. Zapina se vyjednanim v `hello` (Config::protocol_versions obou automatu);
// vychozi zustava verze 1. Protistrana bez verze 2 = version_incompatible.
inline constexpr uint16_t kControlProtocolVersionPairingMailbox = 2;
// Verze 3 = verze 2 + neprusvitny box vysledku pozvanky (pole `box` v invite_done, invite_result a ve
// vysledku invite_status; docs/ap/invite-notices.md) + oznameni contact_account_reset. Zapina se
// vyjednanim v `hello` jako verze 2. Na spojeni verze 2 server box vysledku nepredava a
// contact_account_reset neposila; klient bez vyjednane verze 3 box neodesle (Unsupported).
inline constexpr uint16_t kControlProtocolVersionInviteNotices = 3;
// Verze 4 = verze 3 + pridani zarizeni vazane na ucet (docs/ap/pairing.md, kap. "Verze 4"):
// device_add_request a device_add_pending bez key_agreement_signature, nove device_add_account /
// device_add_account_delivered a device_add_signed / device_add_signature. Zarizeni B podepise dohodovy
// klic (ap-ka/2) az pro ucet, ktery mu po SAS poslalo schvalujici zarizeni. Na spojeni pod verzi 4
// server device_add_request odmitne (version_incompatible); ostatni zpravy se nemeni.
inline constexpr uint16_t kControlProtocolVersionAccountBinding = 4;
// Nejvetsi zapeceteny obsah device_add_account (rezie zapeceteni 82 B + CBOR {realm, user_id,
// nonce_a, user_sig} pod 256 B).
inline constexpr size_t kDeviceAddAccountSealedMaxBytes = 512;
// Nejvetsi ridici zprava (otevreny text jednoho ramce obalu relay).
inline constexpr size_t kControlMessageMaxSize = secure::kFramePlaintextMax;
inline constexpr uint32_t kRetryAfterMax = 86400;
inline constexpr size_t kDevicesStatusMaxDevices = 64;
inline constexpr size_t kRecentAddressesMax = 5;
inline constexpr size_t kInviteHandleSize = 8;
// Strop sifrovaneho boxu pozvanky (16 KiB).
inline constexpr size_t kInviteBoxMaxBytes = 16384;
inline constexpr uint32_t kInviteExpiresInMax = 86400;
// Strop boxu vysledku pozvanky (verze 3; neprusvitny pro relay).
inline constexpr size_t kInviteResultBoxMaxBytes = 256;
inline constexpr size_t kGroupIdMaxBytes = 64;
inline constexpr size_t kGroupMembersMax = 32;
// Offline schranka a push (verze 2; limity S11 kanonu - stropy fronty hlida relay).
inline constexpr size_t   kMailboxBoxMaxBytes = 32768;          // jeden zapecetny box
inline constexpr uint32_t kMailboxExpiresInMax = 604800;        // 7 dni
inline constexpr size_t   kMailboxMaxItemsPerDevice = 512;      // cekajicich polozek na cilove zarizeni
inline constexpr size_t   kMailboxMaxBytesPerDevice = 4194304;  // soucet boxu na cilove zarizeni (4 MiB)
inline constexpr size_t   kMailboxMaxItemsPerSender = 128;      // od jednoho odesilajiciho zarizeni na cilove zarizeni
inline constexpr size_t   kMailboxFetchMaxItems = 64;           // polozek v jedne odpovedi mailbox_fetch
inline constexpr size_t   kMailboxAckMaxItems = 64;             // id v jednom mailbox_ack
inline constexpr size_t   kPushTokenMaxBytes = 4096;

// ---- Vycty ---------------------------------------------------------------------------------------

// Typ zpravy (pole `type`). Pozadavky: Hello .. GroupEdgesSync a DeviceAddChallenge .. MailboxAck;
// oznameni: RegisterEmailConfirmed .. InviteCancelled a DeviceAddChallenged .. MailboxAvailable.
// Hodnoty se jen pridavaji na konec (verze 2 od DeviceAddChallenge, verze 3 od ContactAccountReset);
// druh rozhoduje isRequestType.
enum class MessageType : uint8_t {
    Hello, Register, RegisterConfirm, AccountInit, RegisterCancel,
    DeviceAddRequest, DeviceAddConfirm, DeviceAddApprove, DeviceAddReject, Connect, Ping,
    InviteCreate, InviteCancel, InviteFetch, InviteAccept, InviteDone, InviteReject, InviteStatus, ContactRemove,
    GroupEdgesSync,
    RegisterEmailConfirmed, RegisterExpired, DeviceAddPending, DeviceAddResult, DeviceAddResolved,
    IncomingSession, DeviceListUpdate, DevicesStatus, Bye,
    InviteRequest, InviteResult, InviteCancelled,
    // Verze 2: pozadavky.
    DeviceAddChallenge, DeviceAddReveal, PushRegister, PushUnregister, MailboxPut, MailboxFetch, MailboxAck,
    // Verze 2: oznameni.
    DeviceAddChallenged, DeviceAddRevealed, DeviceAddClaimed, MailboxAvailable,
    // Verze 3: oznameni.
    ContactAccountReset,
    // Verze 4: pozadavky.
    DeviceAddAccount, DeviceAddSigned,
    // Verze 4: oznameni.
    DeviceAddAccountDelivered, DeviceAddSignature,
};
// Patri typ do verze 2 katalogu (verze 1 ho nezna; plati i pro typy verze 3)? Vlakno: libovolne, RT-SAFE.
bool isVersion2Type(MessageType type) noexcept;
// Patri typ do verze 3 katalogu (verze 1 a 2 ho neznaji)? Vlakno: libovolne, RT-SAFE.
bool isVersion3Type(MessageType type) noexcept;
// Patri typ do verze 4 katalogu (verze 1 az 3 ho neznaji)? Vlakno: libovolne, RT-SAFE.
bool isVersion4Type(MessageType type) noexcept;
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
    InviteInvalid, InviteExpired, ContactLimit,
    // Verze 2: plna schranka ciloveho zarizeni (S11), strop skupin uctu, strop clenu skupiny.
    MailboxFull, GroupLimit, GroupMemberLimit,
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

enum class InviteOutcome : uint8_t { Pending, Done, Rejected, Expired };
const char* inviteOutcomeName(InviteOutcome outcome) noexcept;
std::optional<InviteOutcome> inviteOutcomeFromName(std::string_view name) noexcept;

// Platforma push (push_register). Fcm = Firebase Cloud Messaging, Apns = Apple Push Notification service.
enum class PushPlatform : uint8_t { Fcm, Apns };
const char* pushPlatformName(PushPlatform platform) noexcept;
std::optional<PushPlatform> pushPlatformFromName(std::string_view name) noexcept;

// Id polozky offline schranky (16 nahodnych bajtu, prideluje relay).
using MailboxItemId = std::array<uint8_t, 16>;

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
    // Jen verze 1-3 (podpis ap-ka/1). Verze 4 ho neposila: dohodovy klic se podepise az pro ucet
    // (device_add_signed).
    std::optional<crypto::P256Signature> key_agreement_signature;
    // Verze 2: zavazek noveho zarizeni (secure::pairingCommit); chybi = parovani verze 1.
    std::optional<secure::PairingCommit> commit;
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
struct Ping {
    bool operator==(const Ping&) const = default;
};
struct InviteCreate {
    InviteHandle         handle{};
    std::vector<uint8_t> box;                           // 1..16384 B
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
struct InviteAccept {
    InviteHandle         handle{};
    std::vector<uint8_t> box;                           // 1..16384 B
    bool operator==(const InviteAccept&) const = default;
};
struct InviteDone {
    InviteHandle handle{};
    // Verze 3: neprusvitny box vysledku pro prijemce pozvanky (1..256 B); relay ho ulozi k vysledku
    // a preda v invite_result / invite_status. Bez boxu se zprava koduje stejne jako ve verzi 2.
    std::optional<std::vector<uint8_t>> box{};
    bool operator==(const InviteDone&) const = default;
};
struct InviteReject {
    InviteHandle handle{};
    bool operator==(const InviteReject&) const = default;
};
struct InviteStatus {
    InviteHandle handle{};
    bool operator==(const InviteStatus&) const = default;
};
struct ContactRemove {
    std::string peer_user_id;
    bool operator==(const ContactRemove&) const = default;
};
struct GroupEdgesSync {
    std::string              group_id;
    std::vector<std::string> member_user_ids;
    bool                     remove = false;
    bool operator==(const GroupEdgesSync&) const = default;
};
// Verze 2: schvalujici zarizeni A otevrelo zadost a posila nonce_a (relay tim zadost vaze na A).
struct DeviceAddChallenge {
    Id16                 pairing_id{};
    secure::PairingNonce nonce_a{};
    bool operator==(const DeviceAddChallenge&) const = default;
};
// Verze 2: nove zarizeni B odhaluje nonce_b (az po prijeti nonce_a).
struct DeviceAddReveal {
    Id16                 pairing_id{};
    secure::PairingNonce nonce_b{};
    bool operator==(const DeviceAddReveal&) const = default;
};
// Verze 4: schvalujici zarizeni A po overeni SAS posila ucet zapeceteny pro B (secure::sealToDevice,
// associated_data = "ap-add-account/1" || pairing_id; obsah CBOR {realm, user_id, nonce_a, user_sig}).
struct DeviceAddAccount {
    Id16                 pairing_id{};
    std::vector<uint8_t> sealed;                        // 83..512 B, pro relay nepruhledne
    bool operator==(const DeviceAddAccount&) const = default;
};
// Verze 4: nove zarizeni B posila podpis dohodoveho klice pro ucet (ap-ka/2).
struct DeviceAddSigned {
    Id16                  pairing_id{};
    crypto::P256Signature key_agreement_signature{};
    bool operator==(const DeviceAddSigned&) const = default;
};
// Verze 2: registrace tokenu push tohoto zarizeni (token je tajemstvi - nikdy do logu).
struct PushRegister {
    PushPlatform platform = PushPlatform::Fcm;
    std::string  token;                                 // 1..4096 tisknutelnych ASCII znaku bez mezer
    bool operator==(const PushRegister&) const = default;
};
struct PushUnregister {
    bool operator==(const PushUnregister&) const = default;
};
// Verze 2: ulozeni zapecetneho boxu do schranky ciloveho zarizeni (pro relay nepruhledny).
struct MailboxPut {
    DeviceId             target_device_id{};
    std::vector<uint8_t> box;                           // 1..32768 B
    uint32_t             expires_in = 0;                // 1..604800 s
    bool operator==(const MailboxPut&) const = default;
};
struct MailboxFetch {
    uint32_t max_items = kMailboxFetchMaxItems;         // 1..64
    bool operator==(const MailboxFetch&) const = default;
};
struct MailboxAck {
    std::vector<MailboxItemId> item_ids;                // 1..64
    bool operator==(const MailboxAck&) const = default;
};

using RequestBody = std::variant<Hello, Register, RegisterConfirm, AccountInit, RegisterCancel, DeviceAddRequest,
                                 DeviceAddConfirm, DeviceAddApprove, DeviceAddReject, Connect, Ping,
                                 InviteCreate, InviteCancel, InviteFetch, InviteAccept, InviteDone, InviteReject,
                                 InviteStatus, ContactRemove, GroupEdgesSync,
                                 DeviceAddChallenge, DeviceAddReveal, PushRegister, PushUnregister, MailboxPut,
                                 MailboxFetch, MailboxAck, DeviceAddAccount, DeviceAddSigned>;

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
    InviteHandle handle{};
    uint32_t     expires_in = 0;
    bool operator==(const InviteCreateResult&) const = default;
};
struct InviteFetchResult {
    std::vector<uint8_t> box;                           // 1..16384 B
    uint32_t             expires_in = 0;
    // Verze 4: ucet tvurce pozvanky ("u_" + 32 hex) podle relay - z jeho zaznamu pozvanky, ne z boxu.
    // Kodek ho cte i zapisuje volitelne; ve verzi 4 ho relay posila vzdy a klient bez nej vysledek odmitne.
    std::optional<std::string> peer_user_id{};
    bool operator==(const InviteFetchResult&) const = default;
};
struct InviteAcceptResult {
    uint32_t expires_in = 0;
    bool operator==(const InviteAcceptResult&) const = default;
};
struct InviteStatusResult {
    InviteOutcome outcome = InviteOutcome::Pending;
    uint32_t      expires_in = 0;                       // prave u outcome == Pending
    std::optional<std::vector<uint8_t>> box{};            // verze 3, jen u outcome == Done (1..256 B)
    bool operator==(const InviteStatusResult&) const = default;
};
struct GroupEdgesSyncResult {
    bool operator==(const GroupEdgesSyncResult&) const = default;
};
struct MailboxPutResult {
    MailboxItemId item_id{};
    uint64_t      expires_at = 0;
    bool operator==(const MailboxPutResult&) const = default;
};
// Polozka schranky. `from_device_id` je tvrzeni relay (neovereno); puvod overuje az obsah boxu.
struct MailboxItem {
    MailboxItemId        item_id{};
    DeviceId             from_device_id{};
    std::vector<uint8_t> box;                           // 1..32768 B
    uint64_t             stored_at = 0;
    uint64_t             expires_at = 0;
    bool operator==(const MailboxItem&) const = default;
};
struct MailboxFetchResult {
    std::vector<MailboxItem> items;                     // 0..64, od nejstarsi
    bool                     more = false;              // ve schrance zustaly dalsi polozky
    bool operator==(const MailboxFetchResult&) const = default;
};

using ResultBody = std::variant<EmptyResult, HelloResult, RegisterResult, RegisterConfirmResult, DeviceAddRequestResult,
                                DeviceAddConfirmResult, ConnectResult, InviteCreateResult, InviteFetchResult,
                                InviteAcceptResult, InviteStatusResult, GroupEdgesSyncResult, MailboxPutResult,
                                MailboxFetchResult>;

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
    // Jen verze 1-3; verze 4 ho neposila (podpis prijde v device_add_signature).
    std::optional<crypto::P256Signature> key_agreement_signature;
    uint64_t                requested_at = 0;
    uint64_t                expires_at = 0;
    std::string             client_address;
    std::optional<DeviceId> replaces_device_id;
    // Verze 2: zavazek noveho zarizeni z `device_add_request`; relay ho posila jen spojenim verze 2.
    std::optional<secure::PairingCommit> commit;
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
    bool operator==(const DeviceStatus&) const = default;
};
struct DevicesStatus {
    std::vector<DeviceStatus> devices;                  // 1-64
    bool operator==(const DevicesStatus&) const = default;
};
struct Bye {
    ByeReason reason = ByeReason::Shutdown;
    bool operator==(const Bye&) const = default;
};
struct InviteRequest {
    InviteHandle         handle{};
    std::vector<uint8_t> box;                           // 1..16384 B
    uint32_t             expires_in = 0;
    // Verze 4: ucet prijemce, ktery pozvanku prijal ("u_" + 32 hex) podle relay - z overeneho spojeni,
    // ne z boxu. Kodek volitelne; ve verzi 4 ho relay posila vzdy a klient bez nej oznameni odmitne.
    std::optional<std::string> peer_user_id{};
    bool operator==(const InviteRequest&) const = default;
};
struct InviteResult {
    InviteHandle  handle{};
    InviteOutcome outcome = InviteOutcome::Done;        // Done, Rejected nebo Expired (nikdy Pending)
    std::optional<std::vector<uint8_t>> box{};            // verze 3, jen u outcome == Done (1..256 B)
    bool operator==(const InviteResult&) const = default;
};
struct InviteCancelled {
    InviteHandle handle{};
    bool operator==(const InviteCancelled&) const = default;
};
// Verze 2: relay predava nonce_a novemu zarizeni B.
struct DeviceAddChallenged {
    Id16                 pairing_id{};
    secure::PairingNonce nonce_a{};
    bool operator==(const DeviceAddChallenged&) const = default;
};
// Verze 2: relay predava nonce_b schvalujicimu zarizeni A, na ktere je zadost vazana.
struct DeviceAddRevealed {
    Id16                 pairing_id{};
    secure::PairingNonce nonce_b{};
    bool operator==(const DeviceAddRevealed&) const = default;
};
// Verze 2: zadost otevrelo jine zarizeni uctu (ostatni ji jen zobrazi jako "resi jine zarizeni").
struct DeviceAddClaimed {
    Id16     pairing_id{};
    DeviceId claimed_by_device_id{};
    bool operator==(const DeviceAddClaimed&) const = default;
};
// Verze 4: relay predava novemu zarizeni B ucet zapeceteny schvalujicim zarizenim A.
struct DeviceAddAccountDelivered {
    Id16                 pairing_id{};
    std::vector<uint8_t> sealed;
    bool operator==(const DeviceAddAccountDelivered&) const = default;
};
// Verze 4: relay predava svazanemu A podpis dohodoveho klice B pro ucet (overeny relayem; A ho overi
// znovu proti vlastnimu uctu).
struct DeviceAddSignature {
    Id16                  pairing_id{};
    crypto::P256Signature key_agreement_signature{};
    bool operator==(const DeviceAddSignature&) const = default;
};
// Verze 2: ve schrance tohoto zarizeni cekaji polozky (pocet je tvrzeni relay).
struct MailboxAvailable {
    uint32_t pending_items = 0;                         // 1..512
    bool operator==(const MailboxAvailable&) const = default;
};
// Verze 3: ucet kontaktu `user_id` byl obnoven (reset uctu, novy identitni klic). NEOVERENE tvrzeni
// relay: smi kontakt jen oznacit, nic neautorizuje a novy klic nenese. Jen registrovanemu zarizeni.
struct ContactAccountReset {
    std::string user_id;                                // "u_" + 32 hex
    bool operator==(const ContactAccountReset&) const = default;
};

using Notification = std::variant<RegisterEmailConfirmed, RegisterExpired, DeviceAddPending, DeviceAddResult,
                                  DeviceAddResolved, IncomingSession, DeviceListUpdate, DevicesStatus, Bye,
                                  InviteRequest, InviteResult, InviteCancelled,
                                  DeviceAddChallenged, DeviceAddRevealed, DeviceAddClaimed, MailboxAvailable,
                                  ContactAccountReset, DeviceAddAccountDelivered, DeviceAddSignature>;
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
bool validGroupId(std::string_view group_id) noexcept;         // 1-64 tisknutelnych ASCII znaku bez mezer
bool validPushToken(std::string_view token) noexcept;          // 1-4096 tisknutelnych ASCII znaku bez mezer
bool validDeviceInfo(const DeviceInfo& info) noexcept;

// E-mail malymi pismeny ASCII (prevadi odesilatel pred `register` a `device_add_request`).
std::string lowercaseEmail(std::string_view email);

}  // namespace ithaca::ap::control
