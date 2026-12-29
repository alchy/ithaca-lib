// @component ap_control
// @purpose   Implementace kodeku ridicich zprav: prevod typovanych zprav na deterministicke CBOR a prisne dekodovani podle schematu.
// @depends   ap_codec, ap_secure
// @thread    any
#include <ithaca/ap/control/messages.h>
#include <ithaca/ap/secure/seal.h>

#include <ithaca/ap/codec/text.h>
#include <ithaca/ap/secure/auth_frame.h>
#include <ithaca/ap/secure/secret_wrap.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>

namespace ithaca::ap::control {

namespace {

using codec::CborValue;

constexpr uint64_t kRequestIdMax = 4294967295ull;
constexpr uint64_t kTimestampMax = identity::kTimestampMax;

struct TypeName {
    MessageType type;
    const char* name;
};
constexpr TypeName kTypeNames[] = {
    {MessageType::Hello, "hello"},
    {MessageType::Register, "register"},
    {MessageType::RegisterConfirm, "register_confirm"},
    {MessageType::AccountInit, "account_init"},
    {MessageType::RegisterCancel, "register_cancel"},
    {MessageType::DeviceAddRequest, "device_add_request"},
    {MessageType::DeviceAddConfirm, "device_add_confirm"},
    {MessageType::DeviceAddApprove, "device_add_approve"},
    {MessageType::DeviceAddReject, "device_add_reject"},
    {MessageType::Connect, "connect"},
    {MessageType::Ping, "ping"},
    {MessageType::InviteCreate, "invite_create"},
    {MessageType::InviteCancel, "invite_cancel"},
    {MessageType::InviteFetch, "invite_fetch"},
    {MessageType::InviteAccept, "invite_accept"},
    {MessageType::InviteDone, "invite_done"},
    {MessageType::InviteReject, "invite_reject"},
    {MessageType::InviteStatus, "invite_status"},
    {MessageType::ContactRemove, "contact_remove"},
    {MessageType::GroupEdgesSync, "group_edges_sync"},
    {MessageType::RegisterEmailConfirmed, "register_email_confirmed"},
    {MessageType::RegisterExpired, "register_expired"},
    {MessageType::DeviceAddPending, "device_add_pending"},
    {MessageType::DeviceAddResult, "device_add_result"},
    {MessageType::DeviceAddResolved, "device_add_resolved"},
    {MessageType::IncomingSession, "incoming_session"},
    {MessageType::DeviceListUpdate, "device_list_update"},
    {MessageType::DevicesStatus, "devices_status"},
    {MessageType::Bye, "bye"},
    {MessageType::InviteRequest, "invite_request"},
    {MessageType::InviteResult, "invite_result"},
    {MessageType::InviteCancelled, "invite_cancelled"},
    {MessageType::DeviceAddChallenge, "device_add_challenge"},
    {MessageType::DeviceAddReveal, "device_add_reveal"},
    {MessageType::PushRegister, "push_register"},
    {MessageType::PushUnregister, "push_unregister"},
    {MessageType::MailboxPut, "mailbox_put"},
    {MessageType::MailboxFetch, "mailbox_fetch"},
    {MessageType::MailboxAck, "mailbox_ack"},
    {MessageType::DeviceAddChallenged, "device_add_challenged"},
    {MessageType::DeviceAddRevealed, "device_add_revealed"},
    {MessageType::DeviceAddClaimed, "device_add_claimed"},
    {MessageType::MailboxAvailable, "mailbox_available"},
    {MessageType::ContactAccountReset, "contact_account_reset"},
    {MessageType::DeviceAddAccount, "device_add_account"},
    {MessageType::DeviceAddSigned, "device_add_signed"},
    {MessageType::DeviceAddAccountDelivered, "device_add_account_delivered"},
    {MessageType::DeviceAddSignature, "device_add_signature"},
};

// Typy pozadavku v poradi alternativ RequestBody.
constexpr MessageType kRequestTypes[] = {
    MessageType::Hello, MessageType::Register, MessageType::RegisterConfirm, MessageType::AccountInit,
    MessageType::RegisterCancel, MessageType::DeviceAddRequest, MessageType::DeviceAddConfirm,
    MessageType::DeviceAddApprove, MessageType::DeviceAddReject, MessageType::Connect, MessageType::Ping,
    MessageType::InviteCreate, MessageType::InviteCancel, MessageType::InviteFetch, MessageType::InviteAccept,
    MessageType::InviteDone, MessageType::InviteReject, MessageType::InviteStatus, MessageType::ContactRemove,
    MessageType::GroupEdgesSync, MessageType::DeviceAddChallenge, MessageType::DeviceAddReveal,
    MessageType::PushRegister, MessageType::PushUnregister, MessageType::MailboxPut, MessageType::MailboxFetch,
    MessageType::MailboxAck, MessageType::DeviceAddAccount, MessageType::DeviceAddSigned,
};
static_assert(std::size(kRequestTypes) == std::variant_size_v<RequestBody>);

// Typy oznameni v poradi alternativ Notification.
constexpr MessageType kNotificationTypes[] = {
    MessageType::RegisterEmailConfirmed, MessageType::RegisterExpired, MessageType::DeviceAddPending,
    MessageType::DeviceAddResult, MessageType::DeviceAddResolved, MessageType::IncomingSession,
    MessageType::DeviceListUpdate, MessageType::DevicesStatus, MessageType::Bye, MessageType::InviteRequest,
    MessageType::InviteResult, MessageType::InviteCancelled, MessageType::DeviceAddChallenged,
    MessageType::DeviceAddRevealed, MessageType::DeviceAddClaimed, MessageType::MailboxAvailable,
    MessageType::ContactAccountReset, MessageType::DeviceAddAccountDelivered, MessageType::DeviceAddSignature,
};
static_assert(std::size(kNotificationTypes) == std::variant_size_v<Notification>);

constexpr const char* kErrorNames[] = {
    "version_incompatible", "realm_unknown", "realm_full", "realm_locked", "bad_code", "throttled", "expired",
    "peer_offline", "already_resolved", "stale_list", "not_allowed", "invalid", "unknown_type", "unavailable",
    "invite_invalid", "invite_expired", "contact_limit", "mailbox_full", "group_limit", "group_member_limit",
};
constexpr const char* kByeNames[] = {"shutdown", "replaced", "revoked", "invalid", "expired"};
constexpr const char* kRoleNames[] = {"client", "server", "both"};
constexpr const char* kStateNames[] = {"unregistered", "registered"};
constexpr const char* kPendingKindNames[] = {"registration", "device_add"};
constexpr const char* kPendingStateNames[] = {"waiting_email", "waiting_code", "waiting_account_init",
                                              "waiting_approval", "approved", "rejected"};
constexpr const char* kOutcomeNames[] = {"approved", "rejected", "expired"};
constexpr const char* kInviteOutcomeNames[] = {"pending", "done", "rejected", "expired"};
constexpr const char* kPushPlatformNames[] = {"fcm", "apns"};

// Hodnota vyctu podle jmena v tabulce jmen (poradi tabulky = poradi vyctu).
template <class Enum, size_t N>
bool enumFromName(const char* const (&names)[N], std::string_view name, Enum& out) noexcept {
    for (size_t index = 0; index < N; ++index) {
        if (name == names[index]) {
            out = static_cast<Enum>(index);
            return true;
        }
    }
    return false;
}

bool isLowerAlpha(char c) noexcept { return c >= 'a' && c <= 'z'; }
bool isDigit(char c) noexcept { return c >= '0' && c <= '9'; }
bool isLowerHex(char c) noexcept { return isDigit(c) || (c >= 'a' && c <= 'f'); }

bool allDigits(std::string_view text, size_t size) noexcept {
    return text.size() == size && std::all_of(text.begin(), text.end(), isDigit);
}

// Text 1 .. max bajtu platneho UTF-8.
bool validSizedText(std::string_view text, size_t max_bytes) noexcept {
    return !text.empty() && text.size() <= max_bytes && codec::isValidUtf8(text);
}

template <size_t N>
bool copyBytes(const CborValue& value, std::array<uint8_t, N>& out) noexcept {
    if (!value.isBytesOfSize(N)) return false;
    std::memcpy(out.data(), value.asBytes().data(), N);
    return true;
}

// Cteni mapy podle schematu: kazdy klic se cte nejvys jednou, na konci nesmi zadny zbyt.
class Fields {
public:
    explicit Fields(const CborValue& map) : map_(map), ok_(map.isMap()) {}

    bool ok() const noexcept { return ok_; }
    // Vsechny klice mapy byly precteny a nic neselhalo?
    bool done() const noexcept { return ok_ && used_ == map_.size(); }
    void fail() noexcept { ok_ = false; }
    bool has(std::string_view key) const noexcept { return ok_ && map_.find(key) != nullptr; }

    const CborValue* take(std::string_view key) {
        const CborValue* value = ok_ ? map_.find(key) : nullptr;
        if (value == nullptr) {
            ok_ = false;
        } else {
            ++used_;
        }
        return value;
    }

    void text(std::string_view key, std::string& out, bool (*valid)(std::string_view) noexcept) {
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isText() || !valid(value->asText())) return fail();
        out = std::string(value->asText());
    }

    template <class Enum, size_t N>
    void enumeration(std::string_view key, const char* const (&names)[N], Enum& out) {
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isText() || !enumFromName(names, value->asText(), out)) fail();
    }

    template <size_t N>
    void bytes(std::string_view key, std::array<uint8_t, N>& out) {
        const CborValue* value = take(key);
        if (value != nullptr && !copyBytes(*value, out)) fail();
    }

    template <class Integer>
    void number(std::string_view key, uint64_t minimum, uint64_t maximum, Integer& out) {
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isUnsigned() || value->asUnsigned() < minimum || value->asUnsigned() > maximum) return fail();
        out = static_cast<Integer>(value->asUnsigned());
    }

    void timestamp(std::string_view key, uint64_t& out) { number(key, 0, kTimestampMax, out); }

    void boolean(std::string_view key, bool& out) {
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isBoolean()) return fail();
        out = value->asBoolean();
    }

    void deviceClass(std::string_view key, DeviceClass& out) {
        const CborValue* value = take(key);
        if (value == nullptr || !value->isText()) return fail();
        if (value->asText() == "computer") {
            out = DeviceClass::Computer;
        } else if (value->asText() == "phone") {
            out = DeviceClass::Phone;
        } else {
            fail();
        }
    }

    // signed_device_list: pole [list_bytes, signature (64 B)]; ven jdou bajty obalu.
    void signedList(std::string_view key, std::vector<uint8_t>& out) {
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isArray() || value->size() != 2 || !value->at(0).isBytes() ||
            !value->at(1).isBytesOfSize(crypto::kP256SignatureSize)) {
            return fail();
        }
        out = codec::encodeCbor(*value);
    }

    void wrappedUserKey(std::string_view key, std::vector<uint8_t>& out) {
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isBytesOfSize(secure::kWrappedUserKeySize)) return fail();
        out = value->asBytes();
    }

    void inviteBox(std::string_view key, std::vector<uint8_t>& out) {
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isBytes() || value->asBytes().empty() || value->asBytes().size() > kInviteBoxMaxBytes) return fail();
        out = value->asBytes();
    }

    // Nepovinny ucet protejsku pozvanky (verze 4): "u_" + 32 hex malymi.
    void optionalUserId(std::string_view key, std::optional<std::string>& out) {
        if (!has(key)) return;
        std::string value;
        text(key, value, validUserId);
        if (ok_) out = std::move(value);
    }

    // Nepovinny box vysledku pozvanky (verze 3): 1..256 B.
    void optionalResultBox(std::string_view key, std::optional<std::vector<uint8_t>>& out) {
        if (!has(key)) return;
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isBytes() || value->asBytes().empty() || value->asBytes().size() > kInviteResultBoxMaxBytes) {
            return fail();
        }
        out = value->asBytes();
    }

    // Zapeceteny ucet (verze 4): rezie zapeceteni + aspon 1 B, nejvys kDeviceAddAccountSealedMaxBytes.
    void sealedAccount(std::string_view key, std::vector<uint8_t>& out) {
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isBytes() || value->asBytes().size() <= secure::kSealToDeviceOverheadBytes ||
            value->asBytes().size() > kDeviceAddAccountSealedMaxBytes) {
            return fail();
        }
        out = value->asBytes();
    }

    void mailboxBox(std::string_view key, std::vector<uint8_t>& out) {
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isBytes() || value->asBytes().empty() || value->asBytes().size() > kMailboxBoxMaxBytes) return fail();
        out = value->asBytes();
    }

    // Nepovinny retezec bajtu pevne delky.
    template <size_t N>
    void optionalBytes(std::string_view key, std::optional<std::array<uint8_t, N>>& out) {
        if (!has(key)) return;
        std::array<uint8_t, N> value{};
        bytes(key, value);
        out = value;
    }

    // Pole id (16 B), 1..max polozek, bez opakovani.
    void itemIds(std::string_view key, size_t max_items, std::vector<MailboxItemId>& out) {
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isArray() || value->size() < 1 || value->size() > max_items) return fail();
        out.clear();
        for (size_t index = 0; index < value->size(); ++index) {
            MailboxItemId id{};
            if (!copyBytes(value->at(index), id)) return fail();
            if (std::find(out.begin(), out.end(), id) != out.end()) return fail();
            out.push_back(id);
        }
    }

    void protocolVersions(std::string_view key, std::vector<uint16_t>& out) {
        const CborValue* value = take(key);
        if (value == nullptr) return;
        if (!value->isArray() || value->size() < 1 || value->size() > 8) return fail();
        out.clear();
        for (size_t index = 0; index < value->size(); ++index) {
            const CborValue& item = value->at(index);
            if (!item.isUnsigned() || item.asUnsigned() < 1 || item.asUnsigned() > 65535) return fail();
            out.push_back(static_cast<uint16_t>(item.asUnsigned()));
        }
        if (!secure::validProtocolVersions(out)) fail();
    }

private:
    const CborValue& map_;
    size_t           used_ = 0;
    bool             ok_ = false;
};

// ---- Stavba hodnot CBOR ----------------------------------------------------------------------------

CborValue text(std::string_view value) { return CborValue::text(value); }
CborValue number(uint64_t value) { return CborValue::unsignedInteger(value); }
template <size_t N>
CborValue bytes(const std::array<uint8_t, N>& value) {
    return CborValue::bytes(value);
}

// Obal signed_device_list jako hodnota CBOR. Vadny obal da hodnotu, kterou overeni po zakodovani
// odmitne (prazdne pole).
CborValue signedListValue(const std::vector<uint8_t>& signed_device_list) {
    Result<CborValue> decoded = codec::decodeCbor(signed_device_list);
    return decoded.ok() ? decoded.take() : CborValue::array();
}

CborValue deviceInfoValue(const DeviceInfo& info) {
    CborValue map = CborValue::map();
    map.set("device_name", text(info.device_name));
    map.set("device_class", text(identity::deviceClassName(info.device_class)));
    map.set("role", text(deviceRoleName(info.role)));
    map.set("os_account", text(info.os_account));
    map.set("os_version", text(info.os_version));
    map.set("ap_version", text(info.ap_version));
    return map;
}

bool validOsAccount(std::string_view value) noexcept { return validSizedText(value, 128); }
bool validOsVersion(std::string_view value) noexcept { return validSizedText(value, 64); }

void readDeviceInfo(const CborValue& value, DeviceInfo& out, bool& ok) {
    Fields fields(value);
    fields.text("device_name", out.device_name, validDeviceName);
    fields.deviceClass("device_class", out.device_class);
    fields.enumeration("role", kRoleNames, out.role);
    fields.text("os_account", out.os_account, validOsAccount);
    fields.text("os_version", out.os_version, validOsVersion);
    fields.text("ap_version", out.ap_version, validVersionText);
    ok = ok && fields.done();
}

CborValue pendingValue(const Pending& pending) {
    CborValue map = CborValue::map();
    map.set("kind", text(pendingKindName(pending.kind)));
    map.set("id", bytes(pending.id));
    map.set("state", text(pendingStateName(pending.state)));
    map.set("expires_at", number(pending.expires_at));
    if (!pending.user_id.empty()) map.set("user_id", text(pending.user_id));
    if (pending.user_public_key.has_value()) map.set("user_public_key", bytes(*pending.user_public_key));
    if (!pending.device_list.empty()) map.set("device_list", signedListValue(pending.device_list));
    if (!pending.wrapped_user_key.empty()) map.set("wrapped_user_key", CborValue::bytes(pending.wrapped_user_key));
    return map;
}

bool readPending(const CborValue& value, Pending& out) {
    Fields fields(value);
    fields.enumeration("kind", kPendingKindNames, out.kind);
    fields.bytes("id", out.id);
    fields.enumeration("state", kPendingStateNames, out.state);
    fields.timestamp("expires_at", out.expires_at);
    if (!fields.ok()) return false;
    const PendingState state = out.state;
    if (out.kind == PendingKind::Registration) {
        if (state != PendingState::WaitingEmail && state != PendingState::WaitingCode &&
            state != PendingState::WaitingAccountInit) {
            return false;
        }
        if (state == PendingState::WaitingAccountInit) fields.text("user_id", out.user_id, validUserId);
    } else {
        if (state != PendingState::WaitingCode && state != PendingState::Rejected &&
            state != PendingState::WaitingApproval && state != PendingState::Approved) {
            return false;
        }
        if (state == PendingState::WaitingApproval || state == PendingState::Approved) {
            crypto::P256PublicKey key{};
            fields.bytes("user_public_key", key);
            out.user_public_key = key;
        }
        if (state == PendingState::Approved) {
            fields.signedList("device_list", out.device_list);
            if (fields.has("wrapped_user_key")) fields.wrappedUserKey("wrapped_user_key", out.wrapped_user_key);
        }
    }
    return fields.done();
}

// ---- Pozadavky -----------------------------------------------------------------------------------

CborValue requestValue(const Request& request) {
    CborValue map = CborValue::map();
    map.set("type", text(messageTypeName(requestType(request.body))));
    map.set("request_id", number(request.request_id));
    struct Visitor {
        CborValue& map;
        void operator()(const Hello& m) const {
            map.set("realm", text(m.realm));
            CborValue versions = CborValue::array();
            for (const uint16_t version : m.protocol_versions) versions.append(number(version));
            map.set("protocol_versions", std::move(versions));
            map.set("device_info", deviceInfoValue(m.device_info));
            if (!m.device_list.empty()) map.set("device_list", signedListValue(m.device_list));
        }
        void operator()(const Register& m) const {
            map.set("email", text(m.email));
            map.set("device_name", text(m.device_name));
            map.set("device_class", text(identity::deviceClassName(m.device_class)));
            map.set("realm", text(m.realm));
        }
        void operator()(const RegisterConfirm& m) const {
            map.set("registration_id", bytes(m.registration_id));
            map.set("totp_code", text(m.totp_code));
        }
        void operator()(const AccountInit& m) const {
            map.set("user_public_key", bytes(m.user_public_key));
            map.set("device_list", signedListValue(m.device_list));
        }
        void operator()(const RegisterCancel& m) const { map.set("registration_id", bytes(m.registration_id)); }
        void operator()(const DeviceAddRequest& m) const {
            map.set("email", text(m.email));
            map.set("device_name", text(m.device_name));
            map.set("device_class", text(identity::deviceClassName(m.device_class)));
            map.set("key_agreement_key", bytes(m.key_agreement_key));
            if (m.key_agreement_signature.has_value()) {
                map.set("key_agreement_signature", bytes(*m.key_agreement_signature));
            }
            if (m.commit.has_value()) map.set("commit", bytes(*m.commit));
        }
        void operator()(const DeviceAddConfirm& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("totp_code", text(m.totp_code));
        }
        void operator()(const DeviceAddApprove& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("device_list", signedListValue(m.device_list));
            if (!m.wrapped_user_key.empty()) map.set("wrapped_user_key", CborValue::bytes(m.wrapped_user_key));
        }
        void operator()(const DeviceAddReject& m) const { map.set("pairing_id", bytes(m.pairing_id)); }
        void operator()(const Connect& m) const {
            map.set("target_device_id", bytes(m.target_device_id));
            map.set("application", text(m.application));
        }
        void operator()(const Ping&) const {}
        void operator()(const InviteCreate& m) const {
            map.set("handle", bytes(m.handle));
            map.set("box", CborValue::bytes(m.box));
        }
        void operator()(const InviteCancel& m) const { map.set("handle", bytes(m.handle)); }
        void operator()(const InviteFetch& m) const { map.set("handle", bytes(m.handle)); }
        void operator()(const InviteAccept& m) const {
            map.set("handle", bytes(m.handle));
            map.set("box", CborValue::bytes(m.box));
        }
        void operator()(const InviteDone& m) const {
            map.set("handle", bytes(m.handle));
            if (m.box) map.set("box", CborValue::bytes(*m.box));
        }
        void operator()(const InviteReject& m) const { map.set("handle", bytes(m.handle)); }
        void operator()(const InviteStatus& m) const { map.set("handle", bytes(m.handle)); }
        void operator()(const ContactRemove& m) const { map.set("peer_user_id", text(m.peer_user_id)); }
        void operator()(const GroupEdgesSync& m) const {
            map.set("group_id", text(m.group_id));
            CborValue members = CborValue::array();
            for (const std::string& uid : m.member_user_ids) members.append(text(uid));
            map.set("member_user_ids", std::move(members));
            map.set("remove", CborValue::boolean(m.remove));
        }
        void operator()(const DeviceAddChallenge& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("nonce_a", bytes(m.nonce_a));
        }
        void operator()(const DeviceAddReveal& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("nonce_b", bytes(m.nonce_b));
        }
        void operator()(const PushRegister& m) const {
            map.set("platform", text(pushPlatformName(m.platform)));
            map.set("token", text(m.token));
        }
        void operator()(const PushUnregister&) const {}
        void operator()(const MailboxPut& m) const {
            map.set("target_device_id", bytes(m.target_device_id));
            map.set("box", CborValue::bytes(m.box));
            map.set("expires_in", number(m.expires_in));
        }
        void operator()(const MailboxFetch& m) const { map.set("max_items", number(m.max_items)); }
        void operator()(const MailboxAck& m) const {
            CborValue ids = CborValue::array();
            for (const MailboxItemId& id : m.item_ids) ids.append(bytes(id));
            map.set("item_ids", std::move(ids));
        }
        void operator()(const DeviceAddAccount& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("sealed", CborValue::bytes(m.sealed));
        }
        void operator()(const DeviceAddSigned& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("key_agreement_signature", bytes(m.key_agreement_signature));
        }
    };
    std::visit(Visitor{map}, request.body);
    return map;
}

// Rozebere telo pozadavku typu `type`; klice `type` a `request_id` uz jsou z `fields` prectene.
bool readRequestBody(MessageType type, Fields& fields, RequestBody& out) {
    switch (type) {
        case MessageType::Hello: {
            Hello m;
            fields.text("realm", m.realm, validRealm);
            fields.protocolVersions("protocol_versions", m.protocol_versions);
            bool ok = true;
            if (const CborValue* info = fields.take("device_info")) readDeviceInfo(*info, m.device_info, ok);
            if (!ok) fields.fail();
            if (fields.has("device_list")) fields.signedList("device_list", m.device_list);
            out = std::move(m);
            break;
        }
        case MessageType::Register: {
            Register m;
            fields.text("email", m.email, validEmail);
            fields.text("device_name", m.device_name, validDeviceName);
            fields.deviceClass("device_class", m.device_class);
            fields.text("realm", m.realm, validRealm);
            out = std::move(m);
            break;
        }
        case MessageType::RegisterConfirm: {
            RegisterConfirm m;
            fields.bytes("registration_id", m.registration_id);
            fields.text("totp_code", m.totp_code, validTotpCode);
            out = std::move(m);
            break;
        }
        case MessageType::AccountInit: {
            AccountInit m;
            fields.bytes("user_public_key", m.user_public_key);
            fields.signedList("device_list", m.device_list);
            out = std::move(m);
            break;
        }
        case MessageType::RegisterCancel: {
            RegisterCancel m;
            fields.bytes("registration_id", m.registration_id);
            out = m;
            break;
        }
        case MessageType::DeviceAddRequest: {
            DeviceAddRequest m;
            fields.text("email", m.email, validEmail);
            fields.text("device_name", m.device_name, validDeviceName);
            fields.deviceClass("device_class", m.device_class);
            fields.bytes("key_agreement_key", m.key_agreement_key);
            fields.optionalBytes("key_agreement_signature", m.key_agreement_signature);
            fields.optionalBytes("commit", m.commit);
            out = std::move(m);
            break;
        }
        case MessageType::DeviceAddConfirm: {
            DeviceAddConfirm m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.text("totp_code", m.totp_code, validTotpCode);
            out = std::move(m);
            break;
        }
        case MessageType::DeviceAddApprove: {
            DeviceAddApprove m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.signedList("device_list", m.device_list);
            if (fields.has("wrapped_user_key")) fields.wrappedUserKey("wrapped_user_key", m.wrapped_user_key);
            out = std::move(m);
            break;
        }
        case MessageType::DeviceAddReject: {
            DeviceAddReject m;
            fields.bytes("pairing_id", m.pairing_id);
            out = m;
            break;
        }
        case MessageType::Connect: {
            Connect m;
            fields.bytes("target_device_id", m.target_device_id);
            fields.text("application", m.application, validApplication);
            out = std::move(m);
            break;
        }
        case MessageType::Ping:
            out = Ping{};
            break;
        case MessageType::InviteCreate: {
            InviteCreate m;
            fields.bytes("handle", m.handle);
            fields.inviteBox("box", m.box);
            out = std::move(m);
            break;
        }
        case MessageType::InviteCancel: {
            InviteCancel m;
            fields.bytes("handle", m.handle);
            out = m;
            break;
        }
        case MessageType::InviteFetch: {
            InviteFetch m;
            fields.bytes("handle", m.handle);
            out = m;
            break;
        }
        case MessageType::InviteAccept: {
            InviteAccept m;
            fields.bytes("handle", m.handle);
            fields.inviteBox("box", m.box);
            out = std::move(m);
            break;
        }
        case MessageType::InviteDone: {
            InviteDone m;
            fields.bytes("handle", m.handle);
            fields.optionalResultBox("box", m.box);
            out = std::move(m);
            break;
        }
        case MessageType::InviteReject: {
            InviteReject m;
            fields.bytes("handle", m.handle);
            out = m;
            break;
        }
        case MessageType::InviteStatus: {
            InviteStatus m;
            fields.bytes("handle", m.handle);
            out = m;
            break;
        }
        case MessageType::ContactRemove: {
            ContactRemove m;
            fields.text("peer_user_id", m.peer_user_id, validUserId);
            out = std::move(m);
            break;
        }
        case MessageType::GroupEdgesSync: {
            GroupEdgesSync m;
            fields.text("group_id", m.group_id, validGroupId);
            fields.boolean("remove", m.remove);
            const CborValue* members = fields.take("member_user_ids");
            if (members == nullptr || !members->isArray() || members->size() > kGroupMembersMax) {
                fields.fail();
            } else if (!m.remove && members->size() == 0) {
                fields.fail();
            } else {
                m.member_user_ids.reserve(members->size());
                for (size_t index = 0; index < members->size(); ++index) {
                    const CborValue& item = members->at(index);
                    if (!item.isText() || !validUserId(item.asText())) {
                        fields.fail();
                        break;
                    }
                    m.member_user_ids.emplace_back(item.asText());
                }
            }
            out = std::move(m);
            break;
        }
        case MessageType::DeviceAddChallenge: {
            DeviceAddChallenge m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.bytes("nonce_a", m.nonce_a);
            out = m;
            break;
        }
        case MessageType::DeviceAddReveal: {
            DeviceAddReveal m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.bytes("nonce_b", m.nonce_b);
            out = m;
            break;
        }
        case MessageType::PushRegister: {
            PushRegister m;
            fields.enumeration("platform", kPushPlatformNames, m.platform);
            fields.text("token", m.token, validPushToken);
            out = std::move(m);
            break;
        }
        case MessageType::PushUnregister:
            out = PushUnregister{};
            break;
        case MessageType::MailboxPut: {
            MailboxPut m;
            fields.bytes("target_device_id", m.target_device_id);
            fields.mailboxBox("box", m.box);
            fields.number("expires_in", 1, kMailboxExpiresInMax, m.expires_in);
            out = std::move(m);
            break;
        }
        case MessageType::MailboxFetch: {
            MailboxFetch m;
            fields.number("max_items", 1, kMailboxFetchMaxItems, m.max_items);
            out = m;
            break;
        }
        case MessageType::MailboxAck: {
            MailboxAck m;
            fields.itemIds("item_ids", kMailboxAckMaxItems, m.item_ids);
            out = std::move(m);
            break;
        }
        case MessageType::DeviceAddAccount: {
            DeviceAddAccount m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.sealedAccount("sealed", m.sealed);
            out = std::move(m);
            break;
        }
        case MessageType::DeviceAddSigned: {
            DeviceAddSigned m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.bytes("key_agreement_signature", m.key_agreement_signature);
            out = m;
            break;
        }
        default:
            return false;
    }
    return fields.done();
}

// ---- Vysledky ------------------------------------------------------------------------------------

CborValue mailboxItemValue(const MailboxItem& item) {
    CborValue map = CborValue::map();
    map.set("item_id", bytes(item.item_id));
    map.set("from_device_id", bytes(item.from_device_id));
    map.set("box", CborValue::bytes(item.box));
    map.set("stored_at", number(item.stored_at));
    map.set("expires_at", number(item.expires_at));
    return map;
}

bool readMailboxItems(const CborValue* value, std::vector<MailboxItem>& out) {
    if (value == nullptr || !value->isArray() || value->size() > kMailboxFetchMaxItems) return false;
    for (size_t index = 0; index < value->size(); ++index) {
        MailboxItem item;
        Fields fields(value->at(index));
        fields.bytes("item_id", item.item_id);
        fields.bytes("from_device_id", item.from_device_id);
        fields.mailboxBox("box", item.box);
        fields.timestamp("stored_at", item.stored_at);
        fields.timestamp("expires_at", item.expires_at);
        if (!fields.done()) return false;
        out.push_back(std::move(item));
    }
    return true;
}

CborValue resultValue(const ResultBody& result) {
    CborValue map = CborValue::map();
    struct Visitor {
        CborValue& map;
        void operator()(const EmptyResult&) const {}
        void operator()(const HelloResult& m) const {
            map.set("device_state", text(deviceStateName(m.device_state)));
            if (!m.user_id.empty()) map.set("user_id", text(m.user_id));
            map.set("protocol_version", number(m.protocol_version));
            if (m.pending.has_value()) map.set("pending", pendingValue(*m.pending));
        }
        void operator()(const RegisterResult& m) const {
            map.set("registration_id", bytes(m.registration_id));
            map.set("registration_code", text(m.registration_code));
            map.set("expires_at", number(m.expires_at));
        }
        void operator()(const RegisterConfirmResult& m) const { map.set("user_id", text(m.user_id)); }
        void operator()(const DeviceAddRequestResult& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("expires_at", number(m.expires_at));
        }
        void operator()(const DeviceAddConfirmResult& m) const { map.set("user_public_key", bytes(m.user_public_key)); }
        void operator()(const ConnectResult& m) const {
            map.set("session_id", bytes(m.session_id));
            map.set("session_token", bytes(m.session_token));
            map.set("leg_node", text(m.leg_node));
        }
        void operator()(const InviteCreateResult& m) const {
            map.set("handle", bytes(m.handle));
            map.set("expires_in", number(m.expires_in));
        }
        void operator()(const InviteFetchResult& m) const {
            map.set("box", CborValue::bytes(m.box));
            map.set("expires_in", number(m.expires_in));
            if (m.peer_user_id) map.set("peer_user_id", text(*m.peer_user_id));   // verze 4
        }
        void operator()(const InviteAcceptResult& m) const { map.set("expires_in", number(m.expires_in)); }
        void operator()(const InviteStatusResult& m) const {
            map.set("outcome", text(inviteOutcomeName(m.outcome)));
            if (m.outcome == InviteOutcome::Pending) map.set("expires_in", number(m.expires_in));
            if (m.box) map.set("box", CborValue::bytes(*m.box));
        }
        void operator()(const GroupEdgesSyncResult&) const { map.set("type", text("group_edges_sync_result")); }
        void operator()(const MailboxPutResult& m) const {
            map.set("item_id", bytes(m.item_id));
            map.set("expires_at", number(m.expires_at));
        }
        void operator()(const MailboxFetchResult& m) const {
            CborValue items = CborValue::array();
            for (const MailboxItem& item : m.items) items.append(mailboxItemValue(item));
            map.set("items", std::move(items));
            map.set("more", CborValue::boolean(m.more));
        }
    };
    std::visit(Visitor{map}, result);
    return map;
}

bool readResult(MessageType request_type, const CborValue& value, ResultBody& out) {
    Fields fields(value);
    switch (request_type) {
        case MessageType::Hello: {
            HelloResult m;
            fields.enumeration("device_state", kStateNames, m.device_state);
            fields.number("protocol_version", 1, 65535, m.protocol_version);
            // user_id prave kdyz je zarizeni registrovane.
            if (m.device_state == DeviceState::Registered) fields.text("user_id", m.user_id, validUserId);
            if (fields.has("pending")) {
                Pending pending;
                const CborValue* item = fields.take("pending");
                if (item == nullptr || !readPending(*item, pending)) fields.fail();
                m.pending = std::move(pending);
            }
            out = std::move(m);
            break;
        }
        case MessageType::Register: {
            RegisterResult m;
            fields.bytes("registration_id", m.registration_id);
            fields.text("registration_code", m.registration_code, validRegistrationCode);
            fields.timestamp("expires_at", m.expires_at);
            out = std::move(m);
            break;
        }
        case MessageType::RegisterConfirm: {
            RegisterConfirmResult m;
            fields.text("user_id", m.user_id, validUserId);
            out = std::move(m);
            break;
        }
        case MessageType::DeviceAddRequest: {
            DeviceAddRequestResult m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.timestamp("expires_at", m.expires_at);
            out = m;
            break;
        }
        case MessageType::DeviceAddConfirm: {
            DeviceAddConfirmResult m;
            fields.bytes("user_public_key", m.user_public_key);
            out = m;
            break;
        }
        case MessageType::Connect: {
            ConnectResult m;
            fields.bytes("session_id", m.session_id);
            fields.bytes("session_token", m.session_token);
            fields.text("leg_node", m.leg_node, validLegNode);
            out = std::move(m);
            break;
        }
        case MessageType::InviteCreate: {
            InviteCreateResult m;
            fields.bytes("handle", m.handle);
            fields.number("expires_in", 1, kInviteExpiresInMax, m.expires_in);
            out = m;
            break;
        }
        case MessageType::InviteFetch: {
            InviteFetchResult m;
            fields.inviteBox("box", m.box);
            fields.number("expires_in", 1, kInviteExpiresInMax, m.expires_in);
            fields.optionalUserId("peer_user_id", m.peer_user_id);   // verze 4
            out = std::move(m);
            break;
        }
        case MessageType::InviteAccept: {
            InviteAcceptResult m;
            fields.number("expires_in", 1, kInviteExpiresInMax, m.expires_in);
            out = m;
            break;
        }
        case MessageType::InviteStatus: {
            InviteStatusResult m;
            fields.enumeration("outcome", kInviteOutcomeNames, m.outcome);
            if (fields.ok() && m.outcome == InviteOutcome::Pending) {
                fields.number("expires_in", 1, kInviteExpiresInMax, m.expires_in);
            }
            fields.optionalResultBox("box", m.box);
            if (m.box && m.outcome != InviteOutcome::Done) fields.fail();   // box jen u vysledku Done
            out = std::move(m);
            break;
        }
        case MessageType::GroupEdgesSync: {
            std::string type;
            fields.text("type", type, [](std::string_view value) noexcept { return value == "group_edges_sync_result"; });
            out = GroupEdgesSyncResult{};
            break;
        }
        case MessageType::MailboxPut: {
            MailboxPutResult m;
            fields.bytes("item_id", m.item_id);
            fields.timestamp("expires_at", m.expires_at);
            out = m;
            break;
        }
        case MessageType::MailboxFetch: {
            MailboxFetchResult m;
            if (!readMailboxItems(fields.take("items"), m.items)) fields.fail();
            fields.boolean("more", m.more);
            out = std::move(m);
            break;
        }
        case MessageType::AccountInit:
        case MessageType::RegisterCancel:
        case MessageType::DeviceAddApprove:
        case MessageType::DeviceAddReject:
        case MessageType::Ping:
        case MessageType::InviteCancel:
        case MessageType::InviteDone:
        case MessageType::InviteReject:
        case MessageType::ContactRemove:
        case MessageType::DeviceAddChallenge:
        case MessageType::DeviceAddReveal:
        case MessageType::PushRegister:
        case MessageType::PushUnregister:
        case MessageType::MailboxAck:
        case MessageType::DeviceAddAccount:
        case MessageType::DeviceAddSigned:
            out = EmptyResult{};
            break;
        default:
            return false;
    }
    return fields.done();
}

// Typ pozadavku, ke kteremu vysledek patri (pro overeni pri kodovani). Prazdny vysledek ma vic
// pozadavku - staci jeden z nich.
MessageType requestTypeOfResult(const ResultBody& result) noexcept {
    constexpr MessageType kTypes[] = {MessageType::Ping,             MessageType::Hello,
                                      MessageType::Register,         MessageType::RegisterConfirm,
                                      MessageType::DeviceAddRequest, MessageType::DeviceAddConfirm,
                                      MessageType::Connect,          MessageType::InviteCreate,
                                      MessageType::InviteFetch,      MessageType::InviteAccept,
                                      MessageType::InviteStatus,     MessageType::GroupEdgesSync,
                                      MessageType::MailboxPut,       MessageType::MailboxFetch};
    static_assert(std::size(kTypes) == std::variant_size_v<ResultBody>);
    return kTypes[result.index()];
}

// ---- Chyba ---------------------------------------------------------------------------------------

bool errorHasRetry(ProtocolError code) noexcept {
    return code == ProtocolError::Throttled || code == ProtocolError::Unavailable;
}

bool readError(const CborValue& value, ErrorInfo& out) {
    Fields fields(value);
    fields.enumeration("code", kErrorNames, out.code);
    if (!fields.ok()) return false;
    if (errorHasRetry(out.code)) fields.number("retry_after", 1, kRetryAfterMax, out.retry_after);
    return fields.done();
}

// ---- Oznameni ------------------------------------------------------------------------------------

CborValue notificationValue(const Notification& notification) {
    CborValue map = CborValue::map();
    map.set("type", text(messageTypeName(notificationType(notification))));
    struct Visitor {
        CborValue& map;
        void operator()(const RegisterEmailConfirmed& m) const {
            map.set("registration_id", bytes(m.registration_id));
            map.set("expires_at", number(m.expires_at));
        }
        void operator()(const RegisterExpired& m) const { map.set("registration_id", bytes(m.registration_id)); }
        void operator()(const DeviceAddPending& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("device_name", text(m.device_name));
            map.set("device_class", text(identity::deviceClassName(m.device_class)));
            map.set("signing_key", bytes(m.signing_key));
            map.set("key_agreement_key", bytes(m.key_agreement_key));
            if (m.key_agreement_signature.has_value()) {
                map.set("key_agreement_signature", bytes(*m.key_agreement_signature));
            }
            map.set("requested_at", number(m.requested_at));
            map.set("expires_at", number(m.expires_at));
            map.set("client_address", text(m.client_address));
            if (m.replaces_device_id.has_value()) map.set("replaces_device_id", bytes(*m.replaces_device_id));
            if (m.commit.has_value()) map.set("commit", bytes(*m.commit));
        }
        void operator()(const DeviceAddResult& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("outcome", text(deviceAddOutcomeName(m.outcome)));
            if (!m.device_list.empty()) map.set("device_list", signedListValue(m.device_list));
            if (!m.wrapped_user_key.empty()) map.set("wrapped_user_key", CborValue::bytes(m.wrapped_user_key));
        }
        void operator()(const DeviceAddResolved& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("outcome", text(deviceAddOutcomeName(m.outcome)));
            if (m.resolved_by_device_id.has_value()) map.set("resolved_by_device_id", bytes(*m.resolved_by_device_id));
        }
        void operator()(const IncomingSession& m) const {
            map.set("session_id", bytes(m.session_id));
            map.set("from_device_id", bytes(m.from_device_id));
            map.set("application", text(m.application));
            map.set("session_token", bytes(m.session_token));
            map.set("leg_node", text(m.leg_node));
        }
        void operator()(const DeviceListUpdate& m) const { map.set("device_list", signedListValue(m.device_list)); }
        void operator()(const DevicesStatus& m) const {
            CborValue devices = CborValue::array();
            for (const DeviceStatus& device : m.devices) {
                CborValue item = CborValue::map();
                item.set("device_id", bytes(device.device_id));
                item.set("online", CborValue::boolean(device.online));
                item.set("device_info", deviceInfoValue(device.device_info));
                CborValue addresses = CborValue::array();
                for (const RecentAddress& address : device.recent_addresses) {
                    CborValue entry = CborValue::map();
                    entry.set("address", text(address.address));
                    entry.set("seen_at", number(address.seen_at));
                    addresses.append(std::move(entry));
                }
                item.set("recent_addresses", std::move(addresses));
                devices.append(std::move(item));
            }
            map.set("devices", std::move(devices));
        }
        void operator()(const Bye& m) const { map.set("reason", text(byeReasonName(m.reason))); }
        void operator()(const InviteRequest& m) const {
            map.set("handle", bytes(m.handle));
            map.set("box", CborValue::bytes(m.box));
            map.set("expires_in", number(m.expires_in));
            if (m.peer_user_id) map.set("peer_user_id", text(*m.peer_user_id));   // verze 4
        }
        void operator()(const InviteResult& m) const {
            map.set("handle", bytes(m.handle));
            map.set("outcome", text(inviteOutcomeName(m.outcome)));
            if (m.box) map.set("box", CborValue::bytes(*m.box));
        }
        void operator()(const InviteCancelled& m) const { map.set("handle", bytes(m.handle)); }
        void operator()(const DeviceAddChallenged& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("nonce_a", bytes(m.nonce_a));
        }
        void operator()(const DeviceAddRevealed& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("nonce_b", bytes(m.nonce_b));
        }
        void operator()(const DeviceAddClaimed& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("claimed_by_device_id", bytes(m.claimed_by_device_id));
        }
        void operator()(const MailboxAvailable& m) const { map.set("pending_items", number(m.pending_items)); }
        void operator()(const ContactAccountReset& m) const { map.set("user_id", text(m.user_id)); }
        void operator()(const DeviceAddAccountDelivered& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("sealed", CborValue::bytes(m.sealed));
        }
        void operator()(const DeviceAddSignature& m) const {
            map.set("pairing_id", bytes(m.pairing_id));
            map.set("key_agreement_signature", bytes(m.key_agreement_signature));
        }
    };
    std::visit(Visitor{map}, notification);
    return map;
}

bool readDevicesStatus(const CborValue& value, DevicesStatus& out) {
    if (!value.isArray() || value.size() < 1 || value.size() > kDevicesStatusMaxDevices) return false;
    for (size_t index = 0; index < value.size(); ++index) {
        DeviceStatus device;
        Fields fields(value.at(index));
        fields.bytes("device_id", device.device_id);
        fields.boolean("online", device.online);
        bool ok = true;
        if (const CborValue* info = fields.take("device_info")) readDeviceInfo(*info, device.device_info, ok);
        const CborValue* addresses = fields.take("recent_addresses");
        if (!ok || !fields.done() || !addresses->isArray() || addresses->size() > kRecentAddressesMax) return false;
        for (size_t position = 0; position < addresses->size(); ++position) {
            RecentAddress address;
            Fields entry(addresses->at(position));
            entry.text("address", address.address, validClientAddress);
            entry.timestamp("seen_at", address.seen_at);
            if (!entry.done()) return false;
            device.recent_addresses.push_back(std::move(address));
        }
        out.devices.push_back(std::move(device));
    }
    return true;
}

// Rozebere oznameni typu `type`; klic `type` uz je z `fields` precteny.
bool readNotification(MessageType type, Fields& fields, Notification& out) {
    switch (type) {
        case MessageType::RegisterEmailConfirmed: {
            RegisterEmailConfirmed m;
            fields.bytes("registration_id", m.registration_id);
            fields.timestamp("expires_at", m.expires_at);
            out = m;
            break;
        }
        case MessageType::RegisterExpired: {
            RegisterExpired m;
            fields.bytes("registration_id", m.registration_id);
            out = m;
            break;
        }
        case MessageType::DeviceAddPending: {
            DeviceAddPending m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.text("device_name", m.device_name, validDeviceName);
            fields.deviceClass("device_class", m.device_class);
            fields.bytes("signing_key", m.signing_key);
            fields.bytes("key_agreement_key", m.key_agreement_key);
            fields.optionalBytes("key_agreement_signature", m.key_agreement_signature);
            fields.timestamp("requested_at", m.requested_at);
            fields.timestamp("expires_at", m.expires_at);
            fields.text("client_address", m.client_address, validClientAddress);
            if (fields.has("replaces_device_id")) {
                DeviceId replaced{};
                fields.bytes("replaces_device_id", replaced);
                m.replaces_device_id = replaced;
            }
            fields.optionalBytes("commit", m.commit);
            out = std::move(m);
            break;
        }
        case MessageType::DeviceAddResult: {
            DeviceAddResult m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.enumeration("outcome", kOutcomeNames, m.outcome);
            if (fields.ok() && m.outcome == DeviceAddOutcome::Approved) {
                fields.signedList("device_list", m.device_list);
                if (fields.has("wrapped_user_key")) fields.wrappedUserKey("wrapped_user_key", m.wrapped_user_key);
            }
            out = std::move(m);
            break;
        }
        case MessageType::DeviceAddResolved: {
            DeviceAddResolved m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.enumeration("outcome", kOutcomeNames, m.outcome);
            if (fields.ok() && m.outcome != DeviceAddOutcome::Expired) {
                DeviceId resolver{};
                fields.bytes("resolved_by_device_id", resolver);
                m.resolved_by_device_id = resolver;
            }
            out = m;
            break;
        }
        case MessageType::IncomingSession: {
            IncomingSession m;
            fields.bytes("session_id", m.session_id);
            fields.bytes("from_device_id", m.from_device_id);
            fields.text("application", m.application, validApplication);
            fields.bytes("session_token", m.session_token);
            fields.text("leg_node", m.leg_node, validLegNode);
            out = std::move(m);
            break;
        }
        case MessageType::DeviceListUpdate: {
            DeviceListUpdate m;
            fields.signedList("device_list", m.device_list);
            out = std::move(m);
            break;
        }
        case MessageType::DevicesStatus: {
            DevicesStatus m;
            const CborValue* devices = fields.take("devices");
            if (devices == nullptr || !readDevicesStatus(*devices, m)) fields.fail();
            out = std::move(m);
            break;
        }
        case MessageType::Bye: {
            Bye m;
            fields.enumeration("reason", kByeNames, m.reason);
            out = m;
            break;
        }
        case MessageType::InviteRequest: {
            InviteRequest m;
            fields.bytes("handle", m.handle);
            fields.inviteBox("box", m.box);
            fields.number("expires_in", 1, kInviteExpiresInMax, m.expires_in);
            fields.optionalUserId("peer_user_id", m.peer_user_id);   // verze 4
            out = std::move(m);
            break;
        }
        case MessageType::InviteResult: {
            InviteResult m;
            fields.bytes("handle", m.handle);
            fields.enumeration("outcome", kInviteOutcomeNames, m.outcome);
            if (fields.ok() && m.outcome == InviteOutcome::Pending) fields.fail();
            fields.optionalResultBox("box", m.box);
            if (m.box && m.outcome != InviteOutcome::Done) fields.fail();   // box jen u vysledku Done
            out = std::move(m);
            break;
        }
        case MessageType::InviteCancelled: {
            InviteCancelled m;
            fields.bytes("handle", m.handle);
            out = m;
            break;
        }
        case MessageType::DeviceAddChallenged: {
            DeviceAddChallenged m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.bytes("nonce_a", m.nonce_a);
            out = m;
            break;
        }
        case MessageType::DeviceAddRevealed: {
            DeviceAddRevealed m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.bytes("nonce_b", m.nonce_b);
            out = m;
            break;
        }
        case MessageType::DeviceAddClaimed: {
            DeviceAddClaimed m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.bytes("claimed_by_device_id", m.claimed_by_device_id);
            out = m;
            break;
        }
        case MessageType::MailboxAvailable: {
            MailboxAvailable m;
            fields.number("pending_items", 1, kMailboxMaxItemsPerDevice, m.pending_items);
            out = m;
            break;
        }
        case MessageType::ContactAccountReset: {
            ContactAccountReset m;
            fields.text("user_id", m.user_id, validUserId);
            out = std::move(m);
            break;
        }
        case MessageType::DeviceAddAccountDelivered: {
            DeviceAddAccountDelivered m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.sealedAccount("sealed", m.sealed);
            out = std::move(m);
            break;
        }
        case MessageType::DeviceAddSignature: {
            DeviceAddSignature m;
            fields.bytes("pairing_id", m.pairing_id);
            fields.bytes("key_agreement_signature", m.key_agreement_signature);
            out = m;
            break;
        }
        default:
            return false;
    }
    return fields.done();
}

Error outsideSchema(const char* what) {
    return makeError(ErrorCode::InvalidArgument, std::string("control message is outside the schema: ") + what);
}

// Zakoduje hodnotu a zkontroluje mez velikosti.
Result<std::vector<uint8_t>> finish(const CborValue& value) {
    std::vector<uint8_t> encoded = codec::encodeCbor(value);
    if (encoded.size() > kControlMessageMaxSize) return outsideSchema("message is longer than 65519 bytes");
    return encoded;
}

}  // namespace

// ---- Jmena vyctu ---------------------------------------------------------------------------------

const char* messageTypeName(MessageType type) noexcept {
    for (const TypeName& item : kTypeNames) {
        if (item.type == type) return item.name;
    }
    return "";
}

bool isRequestType(MessageType type) noexcept {
    return std::find(std::begin(kRequestTypes), std::end(kRequestTypes), type) != std::end(kRequestTypes);
}

bool isVersion2Type(MessageType type) noexcept {
    return static_cast<uint8_t>(type) >= static_cast<uint8_t>(MessageType::DeviceAddChallenge);
}

bool isVersion3Type(MessageType type) noexcept {
    return static_cast<uint8_t>(type) >= static_cast<uint8_t>(MessageType::ContactAccountReset);
}

bool isVersion4Type(MessageType type) noexcept {
    return static_cast<uint8_t>(type) >= static_cast<uint8_t>(MessageType::DeviceAddAccount);
}

std::optional<MessageType> messageTypeFromName(std::string_view name) noexcept {
    for (const TypeName& item : kTypeNames) {
        if (name == item.name) return item.type;
    }
    return std::nullopt;
}

const char* protocolErrorName(ProtocolError error) noexcept {
    const size_t index = static_cast<size_t>(error);
    return index < std::size(kErrorNames) ? kErrorNames[index] : "";
}

std::optional<ProtocolError> protocolErrorFromName(std::string_view name) noexcept {
    ProtocolError error = ProtocolError::Invalid;
    if (!enumFromName(kErrorNames, name, error)) return std::nullopt;
    return error;
}

const char* byeReasonName(ByeReason reason) noexcept { return kByeNames[static_cast<size_t>(reason) % std::size(kByeNames)]; }
const char* deviceRoleName(DeviceRole role) noexcept { return kRoleNames[static_cast<size_t>(role) % std::size(kRoleNames)]; }
const char* deviceStateName(DeviceState state) noexcept {
    return kStateNames[static_cast<size_t>(state) % std::size(kStateNames)];
}
const char* pendingKindName(PendingKind kind) noexcept {
    return kPendingKindNames[static_cast<size_t>(kind) % std::size(kPendingKindNames)];
}
const char* pendingStateName(PendingState state) noexcept {
    return kPendingStateNames[static_cast<size_t>(state) % std::size(kPendingStateNames)];
}
const char* deviceAddOutcomeName(DeviceAddOutcome outcome) noexcept {
    return kOutcomeNames[static_cast<size_t>(outcome) % std::size(kOutcomeNames)];
}
const char* inviteOutcomeName(InviteOutcome outcome) noexcept {
    return kInviteOutcomeNames[static_cast<size_t>(outcome) % std::size(kInviteOutcomeNames)];
}
std::optional<InviteOutcome> inviteOutcomeFromName(std::string_view name) noexcept {
    InviteOutcome out = InviteOutcome::Pending;
    if (!enumFromName(kInviteOutcomeNames, name, out)) return std::nullopt;
    return out;
}
const char* pushPlatformName(PushPlatform platform) noexcept {
    return kPushPlatformNames[static_cast<size_t>(platform) % std::size(kPushPlatformNames)];
}
std::optional<PushPlatform> pushPlatformFromName(std::string_view name) noexcept {
    PushPlatform out = PushPlatform::Fcm;
    if (!enumFromName(kPushPlatformNames, name, out)) return std::nullopt;
    return out;
}

MessageType requestType(const RequestBody& body) noexcept { return kRequestTypes[body.index()]; }

MessageType notificationType(const Notification& notification) noexcept { return kNotificationTypes[notification.index()]; }

// ---- Kontroly textu ------------------------------------------------------------------------------

bool validRealm(std::string_view realm) noexcept {
    if (realm.empty() || realm.size() > 32 || !isLowerAlpha(realm[0])) return false;
    return std::all_of(realm.begin(), realm.end(), [](char c) { return isLowerAlpha(c) || isDigit(c) || c == '-'; });
}

bool validEmail(std::string_view email) noexcept {
    const size_t at = email.find('@');
    if (at == std::string_view::npos || at < 1 || at > 64) return false;
    const std::string_view local = email.substr(0, at);
    const std::string_view domain = email.substr(at + 1);
    if (domain.empty() || domain.size() > 189) return false;
    constexpr std::string_view kLocalMarks = ".!#$%&'*+/=?^_{|}~-";
    const bool local_ok = std::all_of(local.begin(), local.end(), [&](char c) {
        return isLowerAlpha(c) || isDigit(c) || kLocalMarks.find(c) != std::string_view::npos;
    });
    const bool domain_ok = std::all_of(domain.begin(), domain.end(),
                                       [](char c) { return isLowerAlpha(c) || isDigit(c) || c == '.' || c == '-'; });
    return local_ok && domain_ok;
}

bool validUserId(std::string_view user_id) noexcept {
    if (user_id.size() != 34 || user_id[0] != 'u' || user_id[1] != '_') return false;
    return std::all_of(user_id.begin() + 2, user_id.end(), isLowerHex);
}

bool validDeviceName(std::string_view name) noexcept {
    if (!validSizedText(name, identity::kDeviceNameMaxBytes)) return false;
    return std::all_of(name.begin(), name.end(), [](char c) {
        const unsigned char byte = static_cast<unsigned char>(c);
        return byte >= 0x20 && byte != 0x7F;
    });
}

bool validApplication(std::string_view application) noexcept {
    if (application.empty() || application.size() > 32 || !isLowerAlpha(application[0])) return false;
    return std::all_of(application.begin(), application.end(), [](char c) { return isLowerAlpha(c) || isDigit(c); });
}

bool validVersionText(std::string_view version) noexcept {
    int    parts = 0;
    size_t digits = 0;
    for (const char c : version) {
        if (isDigit(c)) {
            if (++digits > 5) return false;
        } else if (c == '.') {
            if (digits == 0) return false;
            ++parts;
            digits = 0;
        } else {
            return false;
        }
    }
    return parts == 2 && digits > 0;
}

bool validClientAddress(std::string_view address) noexcept {
    if (address.size() < 2 || address.size() > 45) return false;
    return std::all_of(address.begin(), address.end(), [](char c) { return isLowerHex(c) || c == '.' || c == ':'; });
}

bool validLegNode(std::string_view leg_node) noexcept {
    if (leg_node.empty() || leg_node.size() > 16) return false;
    return std::all_of(leg_node.begin(), leg_node.end(), [](char c) { return isLowerAlpha(c) || isDigit(c); });
}

bool validTotpCode(std::string_view code) noexcept { return allDigits(code, 6); }
bool validRegistrationCode(std::string_view code) noexcept { return allDigits(code, 4); }

bool validGroupId(std::string_view group_id) noexcept {
    if (group_id.empty() || group_id.size() > kGroupIdMaxBytes) return false;
    return std::all_of(group_id.begin(), group_id.end(), [](char c) {
        const auto byte = static_cast<unsigned char>(c);
        return byte >= 0x21 && byte <= 0x7E;
    });
}

bool validPushToken(std::string_view token) noexcept {
    if (token.empty() || token.size() > kPushTokenMaxBytes) return false;
    return std::all_of(token.begin(), token.end(), [](char c) {
        const auto byte = static_cast<unsigned char>(c);
        return byte >= 0x21 && byte <= 0x7E;
    });
}

bool validDeviceInfo(const DeviceInfo& info) noexcept {
    return validDeviceName(info.device_name) && validOsAccount(info.os_account) && validOsVersion(info.os_version) &&
           validVersionText(info.ap_version);
}

std::string lowercaseEmail(std::string_view email) {
    std::string out(email);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    }
    return out;
}

// ---- Kodovani ------------------------------------------------------------------------------------

Result<std::vector<uint8_t>> encodeRequest(const Request& request) {
    const CborValue value = requestValue(request);
    Fields fields(value);
    (void)fields.take("type");
    (void)fields.take("request_id");
    RequestBody check;
    if (!readRequestBody(requestType(request.body), fields, check)) return outsideSchema(messageTypeName(requestType(request.body)));
    return finish(value);
}

Result<std::vector<uint8_t>> encodeResult(uint32_t reply_to, const ResultBody& result) {
    const CborValue body = resultValue(result);
    ResultBody check;
    if (!readResult(requestTypeOfResult(result), body, check)) return outsideSchema("result");
    CborValue map = CborValue::map();
    map.set("reply_to", number(reply_to));
    map.set("result", body);
    return finish(map);
}

Result<std::vector<uint8_t>> encodeError(uint32_t reply_to, const ErrorInfo& error) {
    if (errorHasRetry(error.code) ? (error.retry_after < 1 || error.retry_after > kRetryAfterMax) : error.retry_after != 0) {
        return outsideSchema("retry_after belongs to throttled and unavailable only (1..86400)");
    }
    CborValue body = CborValue::map();
    body.set("code", text(protocolErrorName(error.code)));
    if (errorHasRetry(error.code)) body.set("retry_after", number(error.retry_after));
    CborValue map = CborValue::map();
    map.set("reply_to", number(reply_to));
    map.set("error", std::move(body));
    return finish(map);
}

Result<std::vector<uint8_t>> encodeNotification(const Notification& notification) {
    const CborValue value = notificationValue(notification);
    Fields fields(value);
    (void)fields.take("type");
    Notification check;
    if (!readNotification(notificationType(notification), fields, check)) {
        return outsideSchema(messageTypeName(notificationType(notification)));
    }
    return finish(value);
}

// ---- Dekodovani ----------------------------------------------------------------------------------

DecodedMessage decodeMessage(ByteView data) {
    DecodedMessage out;
    if (data.size() > kControlMessageMaxSize) {
        out.failure = DecodeFailure::TooLarge;
        return out;
    }
    out.failure = DecodeFailure::Invalid;
    const Result<CborValue> decoded = codec::decodeCbor(data);
    if (!decoded.ok() || !decoded.value().isMap()) return out;
    const CborValue& map = decoded.value();

    // Odpoved: {reply_to, result} nebo {reply_to, error}.
    if (const CborValue* reply_to = map.find("reply_to")) {
        out.kind = MessageKind::Response;
        if (!reply_to->isUnsigned() || reply_to->asUnsigned() > kRequestIdMax || map.size() != 2) return out;
        out.response.reply_to = static_cast<uint32_t>(reply_to->asUnsigned());
        if (const CborValue* error = map.find("error")) {
            out.response.is_error = true;
            if (!readError(*error, out.response.error)) return out;
        } else if (const CborValue* result = map.find("result")) {
            if (!result->isMap()) return out;
            out.response.result = *result;
        } else {
            return out;
        }
        out.failure = DecodeFailure::None;
        return out;
    }

    const CborValue* type_value = map.find("type");
    if (type_value == nullptr || !type_value->isText()) return out;
    const std::optional<MessageType> type = messageTypeFromName(type_value->asText());
    Fields fields(map);
    (void)fields.take("type");

    if (const CborValue* request_id = map.find("request_id")) {
        // Pozadavek: se znamym request_id jde odpovedet chybou i na vadnou zpravu.
        if (!request_id->isUnsigned() || request_id->asUnsigned() > kRequestIdMax) return out;
        out.kind = MessageKind::Request;
        out.request_id = static_cast<uint32_t>(request_id->asUnsigned());
        out.request.request_id = *out.request_id;
        (void)fields.take("request_id");
        if (!type.has_value()) {
            out.failure = DecodeFailure::UnknownType;
            return out;
        }
        if (!isRequestType(*type) || !readRequestBody(*type, fields, out.request.body)) return out;
        out.failure = DecodeFailure::None;
        return out;
    }

    out.kind = MessageKind::Notification;
    if (!type.has_value()) {
        out.failure = DecodeFailure::UnknownType;
        return out;
    }
    if (isRequestType(*type) || !readNotification(*type, fields, out.notification)) return out;
    out.failure = DecodeFailure::None;
    return out;
}

Result<ResultBody> decodeResult(MessageType request_type, const codec::CborValue& result) {
    if (!isRequestType(request_type)) return makeError(ErrorCode::InvalidArgument, "message type is not a request");
    ResultBody out;
    if (!readResult(request_type, result, out)) {
        return makeError(ErrorCode::Format, std::string("result of ") + messageTypeName(request_type) + " is outside the schema");
    }
    return out;
}

}  // namespace ithaca::ap::control
