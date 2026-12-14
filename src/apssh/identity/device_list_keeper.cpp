// @component apssh_identity
// @purpose   Implementace DeviceListKeeper: drzeny seznam, pravidla prijeti s udalostmi logu a port pro apssh obal.
// @depends   apssh_events
// @thread    any
#include <ithaca/apssh/identity/device_list_keeper.h>

#include <ithaca/apssh/events/event.h>

#include <span>
#include <utility>

namespace ithaca::apssh::identity {

const char* listSourceName(ListSource source) noexcept {
    switch (source) {
        case ListSource::Local:  return "local";
        case ListSource::Relay:  return "relay";
        case ListSource::Peer:   return "peer";
        case ListSource::Device: return "device";
    }
    return "local";
}

DeviceListKeeper::DeviceListKeeper(Account account, log::Logger* logger) : account_(std::move(account)), logger_(logger) {}

Result<ListVerdict> DeviceListKeeper::accept(ByteView signed_device_list, ListSource source) {
    Result<ListDecision> decision = acceptDeviceList(signed_device_list, account_, list_bytes_);
    if (!decision.ok()) return decision.error();
    ListDecision& result = decision.value();

    if (logger_ != nullptr) {
        // Neznama hodnota je 0 nebo "" (katalog logu): verze je znama az po rozboru obsahu.
        const events::Field source_field = events::Field::text(listSourceName(source));
        const events::Field version = events::Field::integer(result.content_valid ? result.list.version : 0);
        const events::Field hash = result.envelope_valid ? events::Field::bytes(result.list_hash)
                                                         : events::Field::bytes(std::span<const uint8_t>());
        if (result.verdict == ListVerdict::Accepted) {
            (void)events::writeEvent(*logger_, events::EventId::DeviceListAccepted,
                                     {source_field, version, hash, events::Field::integer(result.list.devices.size())});
        } else if (result.verdict == ListVerdict::Unchanged) {
            (void)events::writeEvent(*logger_, events::EventId::DeviceListUnchanged, {source_field, version, hash});
        } else {
            (void)events::writeEvent(*logger_, events::EventId::DeviceListRejected,
                                     {source_field, version, hash, events::Field::text(listVerdictName(result.verdict))});
        }
    }

    if (result.verdict == ListVerdict::Accepted) {
        signed_list_.assign(signed_device_list.begin(), signed_device_list.end());
        list_bytes_ = std::move(result.list_bytes);
        list_hash_ = result.list_hash;
        list_ = std::move(result.list);
        ++change_count_;
    }
    return result.verdict;
}

secure::ListState DeviceListKeeper::listState() const {
    secure::ListState state;
    if (hasList()) {
        state.version = list_.version;
        state.hash = list_hash_;
    }
    return state;
}

std::vector<uint8_t> DeviceListKeeper::signedDeviceList() const { return signed_list_; }

bool DeviceListKeeper::acceptPeerList(ByteView signed_device_list) {
    const Result<ListVerdict> verdict = accept(signed_device_list, ListSource::Peer);
    return verdict.ok() && verdict.value() == ListVerdict::Accepted;
}

bool DeviceListKeeper::isMember(const DeviceId& device_id, const crypto::P256PublicKey& signing_key) const {
    return hasList() && isDeviceInList(list_, device_id, signing_key);
}

}  // namespace ithaca::apssh::identity
