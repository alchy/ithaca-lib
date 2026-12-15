// @component ap_identity
// @purpose   Implementace ContactDirectory a ContactPeerPort: pripnuti klice a seznamu kontaktu, aktualizace pravidly prijeti, vyhledani podle zarizeni.
// @depends   -
// @thread    any
#include <ithaca/ap/identity/contact_directory.h>

#include <utility>

namespace ithaca::ap::identity {

namespace {

ContactRecord makeRecord(const crypto::P256PublicKey& key, const ListDecision& decision, ByteView signed_device_list) {
    ContactRecord record;
    record.user_id = decision.list.user_id;
    record.realm = decision.list.realm;
    record.user_public_key = key;
    record.signed_device_list.assign(signed_device_list.begin(), signed_device_list.end());
    record.list_bytes = decision.list_bytes;
    record.list_hash = decision.list_hash;
    record.list = decision.list;
    return record;
}

}  // namespace

bool ContactDirectory::overlaps(const DeviceList& list, std::string_view except_user) const {
    for (const auto& [user_id, contact] : contacts_) {
        if (user_id == except_user) continue;
        for (const DeviceEntry& entry : list.devices) {
            for (const DeviceEntry& held : contact.list.devices) {
                if (held.device_id == entry.device_id) return true;
            }
        }
    }
    return false;
}

Result<ContactRecord> ContactDirectory::pin(const crypto::P256PublicKey& user_public_key, ByteView signed_device_list) {
    const Result<SignedDeviceList> envelope = decodeSignedDeviceList(signed_device_list);
    if (!envelope.ok()) return envelope.error();
    const Result<DeviceList> parsed = parseDeviceList(envelope.value().list_bytes);
    if (!parsed.ok()) return parsed.error();

    const std::lock_guard<std::mutex> lock(mutex_);
    const auto held = contacts_.find(parsed.value().user_id);
    if (held != contacts_.end() && held->second.user_public_key != user_public_key) {
        return makeError(ErrorCode::VerificationFailed, "contact: the pinned user key of this account is different");
    }
    Account account;
    account.user_public_key = user_public_key;
    account.user_id = parsed.value().user_id;
    account.realm = parsed.value().realm;
    const ByteView held_bytes = held == contacts_.end() ? ByteView() : ByteView(held->second.list_bytes);
    const Result<ListDecision> decision = acceptDeviceList(signed_device_list, account, held_bytes);
    if (!decision.ok()) return decision.error();
    if (decision.value().verdict == ListVerdict::Unchanged || decision.value().verdict == ListVerdict::Older) {
        if (held != contacts_.end()) return held->second;
    }
    if (decision.value().verdict != ListVerdict::Accepted) {
        return makeError(ErrorCode::VerificationFailed,
                         std::string("contact: the device list was not accepted (") + listVerdictName(decision.value().verdict) + ")");
    }
    if (overlaps(decision.value().list, account.user_id)) {
        return makeError(ErrorCode::InvalidArgument, "contact: a device of this list belongs to another contact");
    }
    ContactRecord record = makeRecord(user_public_key, decision.value(), signed_device_list);
    contacts_[record.user_id] = record;
    ++changes_;
    return record;
}

Result<ListVerdict> ContactDirectory::update(std::string_view user_id, ByteView signed_device_list) {
    const std::lock_guard<std::mutex> lock(mutex_);
    const auto held = contacts_.find(std::string(user_id));
    if (held == contacts_.end()) return makeError(ErrorCode::NotFound, "contact: no such contact");
    Account account;
    account.user_public_key = held->second.user_public_key;
    account.user_id = held->second.user_id;
    account.realm = held->second.realm;
    const Result<ListDecision> decision = acceptDeviceList(signed_device_list, account, held->second.list_bytes);
    if (!decision.ok()) return decision.error();
    if (decision.value().verdict != ListVerdict::Accepted) return decision.value().verdict;
    if (overlaps(decision.value().list, held->second.user_id)) {
        return makeError(ErrorCode::InvalidArgument, "contact: a device of this list belongs to another contact");
    }
    held->second = makeRecord(held->second.user_public_key, decision.value(), signed_device_list);
    ++changes_;
    return ListVerdict::Accepted;
}

bool ContactDirectory::remove(std::string_view user_id) {
    const std::lock_guard<std::mutex> lock(mutex_);
    const bool removed = contacts_.erase(std::string(user_id)) != 0;
    if (removed) ++changes_;
    return removed;
}

std::optional<ContactRecord> ContactDirectory::find(std::string_view user_id) const {
    const std::lock_guard<std::mutex> lock(mutex_);
    const auto found = contacts_.find(std::string(user_id));
    if (found == contacts_.end()) return std::nullopt;
    return found->second;
}

std::optional<ContactRecord> ContactDirectory::findByDevice(const DeviceId& device_id) const {
    const std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [user_id, contact] : contacts_) {
        for (const DeviceEntry& entry : contact.list.devices) {
            if (entry.device_id == device_id) return contact;
        }
    }
    return std::nullopt;
}

std::vector<ContactRecord> ContactDirectory::list() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    std::vector<ContactRecord> out;
    for (const auto& [user_id, contact] : contacts_) out.push_back(contact);
    return out;
}

uint64_t ContactDirectory::changeCount() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return changes_;
}

ContactPeerPort::ContactPeerPort(ContactDirectory& directory, std::string user_id)
    : directory_(directory), user_id_(std::move(user_id)) {}

bool ContactPeerPort::acceptContactList(ByteView signed_device_list) {
    const Result<ListVerdict> verdict = directory_.update(user_id_, signed_device_list);
    if (!verdict.ok()) return false;
    switch (verdict.value()) {
        case ListVerdict::Accepted: {
            ++changes_;
            signed_list_.assign(signed_device_list.begin(), signed_device_list.end());
            const std::optional<ContactRecord> record = directory_.find(user_id_);
            version_ = record.has_value() ? record->list.version : 0;
            return true;
        }
        case ListVerdict::Unchanged:
        case ListVerdict::Older:
            return true;   // protejsek drzi stejny nebo starsi seznam; o clenstvi rozhoduje ten, ktery drzime
        default:
            return false;
    }
}

bool ContactPeerPort::isMember(const DeviceId& device_id, const crypto::P256PublicKey& signing_key) const {
    const std::optional<ContactRecord> record = directory_.find(user_id_);
    return record.has_value() && isDeviceInList(record->list, device_id, signing_key);
}

}  // namespace ithaca::ap::identity
