// @component ap_identity
// @purpose   Implementace seznamu zarizeni: deterministicke kodovani, prisny rozbor, podpis, pravidla prijeti, nova verze.
// @depends   ap_codec, ap_events, ap_secure
// @thread    any
#include <ithaca/ap/identity/device_list.h>

#include <ithaca/ap/codec/cbor.h>
#include <ithaca/ap/codec/text.h>
#include <ithaca/ap/events/event.h>
#include <ithaca/ap/secure/fingerprint.h>
#include <ithaca/ap/secure/signatures.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace ithaca::ap::identity {

namespace {

using codec::CborValue;

constexpr std::string_view kListContext = "ap-list/1";

Error invalidList(const char* what) { return makeError(ErrorCode::Format, std::string("device list: ") + what); }

bool isLowerHex(char c) noexcept { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }

// user_id = "u_" + 32 hex malymi pismeny.
bool validUserId(std::string_view user_id) noexcept {
    if (user_id.size() != 34 || user_id[0] != 'u' || user_id[1] != '_') return false;
    return std::all_of(user_id.begin() + 2, user_id.end(), isLowerHex);
}

// realm = [a-z][a-z0-9-]{0,31}.
bool validRealm(std::string_view realm) noexcept {
    if (realm.empty() || realm.size() > 32 || realm[0] < 'a' || realm[0] > 'z') return false;
    return std::all_of(realm.begin(), realm.end(),
                       [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
}

// Jmeno zarizeni: 1-64 B platneho UTF-8, bez ridicich znaku U+0000-U+001F a U+007F.
bool validDeviceName(std::string_view name) noexcept {
    if (name.empty() || name.size() > kDeviceNameMaxBytes || !codec::isValidUtf8(name)) return false;
    return std::all_of(name.begin(), name.end(), [](char c) {
        const unsigned char byte = static_cast<unsigned char>(c);
        return byte >= 0x20 && byte != 0x7F;
    });
}

bool isTimestamp(const CborValue& value) noexcept { return value.isUnsigned() && value.asUnsigned() <= kTimestampMax; }

bool isZeroHash(const crypto::Sha256Digest& hash) noexcept {
    return std::all_of(hash.begin(), hash.end(), [](uint8_t byte) { return byte == 0; });
}

template <size_t N>
std::array<uint8_t, N> arrayOf(const std::vector<uint8_t>& bytes) {
    std::array<uint8_t, N> out{};
    std::memcpy(out.data(), bytes.data(), N);
    return out;
}

CborValue encodeEntry(const DeviceEntry& entry) {
    CborValue map = CborValue::map();
    map.set("device_id", CborValue::bytes(entry.device_id));
    map.set("name", CborValue::text(entry.name));
    map.set("device_class", CborValue::text(deviceClassName(entry.device_class)));
    map.set("signing_key", CborValue::bytes(entry.signing_key));
    map.set("key_agreement_key", CborValue::bytes(entry.key_agreement_key));
    map.set("key_agreement_signature", CborValue::bytes(entry.key_agreement_signature));
    map.set("added_at", CborValue::unsignedInteger(entry.added_at));
    return map;
}

// Rozebere a overi zaznam zarizeni. Chyba: Format (neplatny), Internal.
// Zaznam plati jen pro ucet seznamu: podpis dohodoveho klice je ap-ka/2 nad (realm, user_id) seznamu.
Result<DeviceEntry> parseEntry(const CborValue& map, std::string_view realm, std::string_view user_id) {
    if (!map.hasExactKeys({"device_id", "name", "device_class", "signing_key", "key_agreement_key",
                           "key_agreement_signature", "added_at"})) {
        return invalidList("device entry is not a map with exactly the schema keys");
    }
    const CborValue& device_id = *map.find("device_id");
    const CborValue& name = *map.find("name");
    const CborValue& device_class = *map.find("device_class");
    const CborValue& signing_key = *map.find("signing_key");
    const CborValue& key_agreement_key = *map.find("key_agreement_key");
    const CborValue& signature = *map.find("key_agreement_signature");
    const CborValue& added_at = *map.find("added_at");

    if (!device_id.isBytesOfSize(crypto::kSha256Size) || !signing_key.isBytesOfSize(crypto::kP256PublicKeySize) ||
        !key_agreement_key.isBytesOfSize(crypto::kP256PublicKeySize) ||
        !signature.isBytesOfSize(crypto::kP256SignatureSize)) {
        return invalidList("device entry field has a wrong type or size");
    }
    if (!name.isText() || !validDeviceName(name.asText())) return invalidList("device name is not valid");
    if (!device_class.isText() || (device_class.asText() != "computer" && device_class.asText() != "phone")) {
        return invalidList("device_class is not computer or phone");
    }
    if (!isTimestamp(added_at)) return invalidList("added_at is not a timestamp");

    DeviceEntry entry;
    entry.name = std::string(name.asText());
    entry.added_at = added_at.asUnsigned();
    entry.device_class = device_class.asText() == "phone" ? DeviceClass::Phone : DeviceClass::Computer;
    entry.device_id = arrayOf<crypto::kSha256Size>(device_id.asBytes());
    entry.key_agreement_signature = arrayOf<crypto::kP256SignatureSize>(signature.asBytes());

    const Result<crypto::P256PublicKey> parsed_signing = crypto::p256ParsePublicKey(signing_key.asBytes());
    const Result<crypto::P256PublicKey> parsed_agreement = crypto::p256ParsePublicKey(key_agreement_key.asBytes());
    if (!parsed_signing.ok() || !parsed_agreement.ok()) return invalidList("device key is not a valid P-256 point");
    entry.signing_key = parsed_signing.value();
    entry.key_agreement_key = parsed_agreement.value();

    const Result<DeviceId> fingerprint = secure::deviceIdOf(entry.signing_key);
    if (!fingerprint.ok()) return fingerprint.error();
    if (fingerprint.value() != entry.device_id) return invalidList("device_id is not the fingerprint of signing_key");

    const Status verified = secure::verifyKeyAgreementSignatureForAccount(entry.signing_key, entry.key_agreement_key, realm,
                                                                          user_id, entry.key_agreement_signature);
    if (!verified.ok()) {
        if (verified.code == ErrorCode::Internal) return verified;
        return invalidList("key_agreement_signature is not valid for the account of the list");
    }
    return entry;
}

std::vector<uint8_t> listSignatureInput(ByteView list_bytes) {
    std::vector<uint8_t> input(kListContext.begin(), kListContext.end());
    input.insert(input.end(), list_bytes.begin(), list_bytes.end());
    return input;
}

// Zjednoduseny prevod na mala pismena pro porovnani jmen zarizeni: ASCII, Latin-1 a Latin
// Extended-A (pokryva cestinu a vetsinu evropskych jmen). Ostatni znaky se porovnavaji presne.
char32_t foldCase(char32_t c) noexcept {
    if (c >= U'A' && c <= U'Z') return c + 32;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
    if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) return (c % 2 == 0) ? c + 1 : c;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return (c % 2 == 1) ? c + 1 : c;
    if (c == 0x178) return 0xFF;
    return c;
}

// Jmeno jako posloupnost znaku Unicode prevedenych na mala pismena. Text je platne UTF-8.
std::u32string foldedName(std::string_view name) {
    std::u32string folded;
    size_t position = 0;
    while (position < name.size()) {
        const size_t size = codec::utf8PrefixSize(name.substr(position), 1);
        if (size == 0) break;
        const auto byte = [&](size_t offset) { return static_cast<char32_t>(static_cast<unsigned char>(name[position + offset])); };
        char32_t code_point = byte(0);
        if (size == 2) code_point = ((byte(0) & 0x1F) << 6) | (byte(1) & 0x3F);
        if (size == 3) code_point = ((byte(0) & 0x0F) << 12) | ((byte(1) & 0x3F) << 6) | (byte(2) & 0x3F);
        if (size == 4) code_point = ((byte(0) & 0x07) << 18) | ((byte(1) & 0x3F) << 12) | ((byte(2) & 0x3F) << 6) | (byte(3) & 0x3F);
        folded.push_back(foldCase(code_point));
        position += size;
    }
    return folded;
}

// Overi nove zarizeni pro ucet (realm, user_id) a slozi jeho zaznam. Chyba: InvalidArgument,
// VerificationFailed (podpis dohodoveho klice neplati pro tento ucet), Internal.
Result<DeviceEntry> entryFor(const NewDevice& device, uint64_t added_at, std::string_view realm, std::string_view user_id) {
    if (!validDeviceName(device.name)) return makeError(ErrorCode::InvalidArgument, "device name is not valid");
    if (!crypto::p256ParsePublicKey(device.signing_key).ok() || !crypto::p256ParsePublicKey(device.key_agreement_key).ok()) {
        return makeError(ErrorCode::InvalidArgument, "device key is not a valid P-256 point");
    }
    const Status verified = secure::verifyKeyAgreementSignatureForAccount(device.signing_key, device.key_agreement_key,
                                                                          realm, user_id, device.key_agreement_signature);
    if (!verified.ok()) {
        if (verified.code == ErrorCode::Internal || verified.code == ErrorCode::InvalidArgument) return verified;
        return makeError(ErrorCode::VerificationFailed, "key_agreement_signature of the new device is not valid for the account");
    }
    const Result<DeviceId> device_id = secure::deviceIdOf(device.signing_key);
    if (!device_id.ok()) return device_id.error();
    DeviceEntry entry;
    entry.name = device.name;
    entry.added_at = added_at;
    entry.device_id = device_id.value();
    entry.signing_key = device.signing_key;
    entry.device_class = device.device_class;
    entry.key_agreement_key = device.key_agreement_key;
    entry.key_agreement_signature = device.key_agreement_signature;
    return entry;
}

// Zakoduje, podepise a popise novou verzi; volitelne zapise udalost device_list_signed.
Result<SignedListResult> signNewList(const DeviceList& list, ByteView user_private_key, log::Logger* logger) {
    Result<std::vector<uint8_t>> list_bytes = encodeDeviceList(list);
    if (!list_bytes.ok()) return list_bytes.error();
    Result<std::vector<uint8_t>> signed_list = signDeviceList(list_bytes.value(), user_private_key);
    if (!signed_list.ok()) return signed_list.error();
    const Result<crypto::Sha256Digest> hash = deviceListHash(list_bytes.value());
    if (!hash.ok()) return hash.error();

    SignedListResult result;
    result.signed_device_list = signed_list.take();
    result.list_bytes = list_bytes.take();
    result.list_hash = hash.value();
    result.version = list.version;
    result.device_count = list.devices.size();
    if (logger != nullptr) {
        (void)events::writeEvent(*logger, events::EventId::DeviceListSigned,
                                 {events::Field::integer(result.version), events::Field::bytes(result.list_hash),
                                  events::Field::integer(result.device_count)});
    }
    return result;
}

}  // namespace

const char* deviceClassName(DeviceClass device_class) noexcept {
    return device_class == DeviceClass::Phone ? "phone" : "computer";
}

const char* listVerdictName(ListVerdict verdict) noexcept {
    switch (verdict) {
        case ListVerdict::Accepted:     return "accepted";
        case ListVerdict::Unchanged:    return "unchanged";
        case ListVerdict::Invalid:      return "invalid";
        case ListVerdict::BadSignature: return "bad_signature";
        case ListVerdict::WrongAccount: return "wrong_account";
        case ListVerdict::Older:        return "older";
        case ListVerdict::Fork:         return "fork";
        case ListVerdict::BrokenChain:  return "broken_chain";
    }
    return "invalid";
}

Result<std::vector<uint8_t>> encodeDeviceList(const DeviceList& list) {
    std::vector<const DeviceEntry*> order;
    order.reserve(list.devices.size());
    for (const DeviceEntry& entry : list.devices) order.push_back(&entry);
    std::sort(order.begin(), order.end(),
              [](const DeviceEntry* left, const DeviceEntry* right) { return left->device_id < right->device_id; });

    CborValue devices = CborValue::array();
    for (const DeviceEntry* entry : order) devices.append(encodeEntry(*entry));
    CborValue map = CborValue::map();
    map.set("version", CborValue::unsignedInteger(list.version));
    map.set("previous_list_hash", CborValue::bytes(list.previous_list_hash));
    map.set("user_id", CborValue::text(list.user_id));
    map.set("realm", CborValue::text(list.realm));
    map.set("issued_at", CborValue::unsignedInteger(list.issued_at));
    map.set("devices", std::move(devices));
    std::vector<uint8_t> list_bytes = codec::encodeCbor(map);

    // Nikdy nevydat (a nepodepsat) bajty, ktere by prijemce odmitl: stejna kontrola jako u prijemce.
    const Result<DeviceList> parsed = parseDeviceList(list_bytes);
    if (!parsed.ok()) {
        if (parsed.error().code == ErrorCode::Internal) return parsed.error();
        return makeError(ErrorCode::InvalidArgument, parsed.error().message);
    }
    return list_bytes;
}

Result<DeviceList> parseDeviceList(ByteView list_bytes) {
    const Result<CborValue> decoded = codec::decodeCbor(list_bytes);
    if (!decoded.ok()) return invalidList("list_bytes is not deterministic CBOR");
    const CborValue& map = decoded.value();
    if (!map.hasExactKeys({"version", "previous_list_hash", "user_id", "realm", "issued_at", "devices"})) {
        return invalidList("not a map with exactly the schema keys");
    }
    const CborValue& version = *map.find("version");
    const CborValue& previous = *map.find("previous_list_hash");
    const CborValue& user_id = *map.find("user_id");
    const CborValue& realm = *map.find("realm");
    const CborValue& issued_at = *map.find("issued_at");
    const CborValue& devices = *map.find("devices");

    if (!version.isUnsigned() || version.asUnsigned() < 1 || version.asUnsigned() > 0xFFFFFFFFull) {
        return invalidList("version is not a number 1..4294967295");
    }
    if (!isTimestamp(issued_at)) return invalidList("issued_at is not a timestamp");
    if (!previous.isBytesOfSize(crypto::kSha256Size)) return invalidList("previous_list_hash is not 32 bytes");
    if (!user_id.isText() || !validUserId(user_id.asText())) return invalidList("user_id is not valid");
    if (!realm.isText() || !validRealm(realm.asText())) return invalidList("realm is not valid");

    DeviceList list;
    list.version = static_cast<uint32_t>(version.asUnsigned());
    list.issued_at = issued_at.asUnsigned();
    list.previous_list_hash = arrayOf<crypto::kSha256Size>(previous.asBytes());
    list.user_id = std::string(user_id.asText());
    list.realm = std::string(realm.asText());
    // Verze 1 ma predchozi hash ze samych nul - a jen ona.
    if ((list.version == 1) != isZeroHash(list.previous_list_hash)) {
        return invalidList("previous_list_hash must be all zero exactly for version 1");
    }

    if (!devices.isArray() || devices.size() < 1 || devices.size() > kDeviceListMaxDevices) {
        return invalidList("devices is not an array of 1 to 64 entries");
    }
    list.devices.reserve(devices.size());
    for (size_t i = 0; i < devices.size(); ++i) {
        Result<DeviceEntry> entry = parseEntry(devices.at(i), list.realm, list.user_id);
        if (!entry.ok()) return entry.error();
        if (!list.devices.empty() && !(list.devices.back().device_id < entry.value().device_id)) {
            return invalidList("devices are not sorted by device_id or a device_id repeats");
        }
        list.devices.push_back(entry.take());
    }
    return list;
}

Result<crypto::Sha256Digest> deviceListHash(ByteView list_bytes) { return crypto::sha256(list_bytes); }

std::vector<uint8_t> encodeSignedDeviceList(ByteView list_bytes, const crypto::P256Signature& signature) {
    CborValue envelope = CborValue::array();
    envelope.append(CborValue::bytes(list_bytes));
    envelope.append(CborValue::bytes(signature));
    return codec::encodeCbor(envelope);
}

Result<SignedDeviceList> decodeSignedDeviceList(ByteView signed_device_list) {
    const Result<CborValue> decoded = codec::decodeCbor(signed_device_list);
    if (!decoded.ok()) return invalidList("envelope is not deterministic CBOR");
    const CborValue& envelope = decoded.value();
    if (!envelope.isArray() || envelope.size() != 2 || !envelope.at(0).isBytes() ||
        !envelope.at(1).isBytesOfSize(crypto::kP256SignatureSize)) {
        return invalidList("envelope is not an array [list_bytes, signature]");
    }
    SignedDeviceList result;
    result.list_bytes = envelope.at(0).asBytes();
    result.signature = arrayOf<crypto::kP256SignatureSize>(envelope.at(1).asBytes());
    return result;
}

Result<std::vector<uint8_t>> signDeviceList(ByteView list_bytes, ByteView user_private_key) {
    const Result<crypto::P256Signature> signature = crypto::p256Sign(user_private_key, listSignatureInput(list_bytes));
    if (!signature.ok()) return signature.error();
    return encodeSignedDeviceList(list_bytes, signature.value());
}

Result<ListDecision> acceptDeviceList(ByteView signed_device_list, const Account& account, ByteView held_list_bytes) {
    ListDecision decision;

    // 1: obal.
    Result<SignedDeviceList> envelope = decodeSignedDeviceList(signed_device_list);
    if (!envelope.ok()) {
        decision.verdict = ListVerdict::Invalid;
        return decision;
    }
    const Result<crypto::Sha256Digest> hash = deviceListHash(envelope.value().list_bytes);
    if (!hash.ok()) return hash.error();
    decision.envelope_valid = true;
    decision.list_hash = hash.value();
    decision.list_bytes = std::move(envelope.value().list_bytes);

    // 2: podpis nad prijatymi bajty - vzdy pred rozborem obsahu.
    const Status signature = crypto::p256Verify(account.user_public_key, listSignatureInput(decision.list_bytes),
                                                envelope.value().signature);
    if (!signature.ok()) {
        if (signature.code == ErrorCode::Internal) return signature;
        decision.verdict = ListVerdict::BadSignature;
        return decision;
    }

    // 3: obsah.
    Result<DeviceList> list = parseDeviceList(decision.list_bytes);
    if (!list.ok()) {
        if (list.error().code == ErrorCode::Internal) return list.error();
        decision.verdict = ListVerdict::Invalid;
        return decision;
    }
    decision.content_valid = true;
    decision.list = list.take();

    // 4: ucet.
    if (decision.list.user_id != account.user_id || decision.list.realm != account.realm) {
        decision.verdict = ListVerdict::WrongAccount;
        return decision;
    }

    // 5: zadny drzeny seznam.
    if (held_list_bytes.empty()) {
        decision.verdict = ListVerdict::Accepted;
        return decision;
    }
    const Result<DeviceList> held = parseDeviceList(held_list_bytes);
    if (!held.ok()) {
        if (held.error().code == ErrorCode::Internal) return held.error();
        return makeError(ErrorCode::InvalidArgument, "held device list is not valid: " + held.error().message);
    }

    // 6-10: porovnani s drzenym seznamem.
    const uint32_t held_version = held.value().version;
    const bool same_bytes = decision.list_bytes.size() == held_list_bytes.size() &&
                            std::equal(decision.list_bytes.begin(), decision.list_bytes.end(), held_list_bytes.begin());
    if (decision.list.version < held_version) {
        decision.verdict = ListVerdict::Older;
    } else if (decision.list.version == held_version) {
        decision.verdict = same_bytes ? ListVerdict::Unchanged : ListVerdict::Fork;
    } else {
        decision.verdict = ListVerdict::Accepted;
        if (static_cast<uint64_t>(decision.list.version) == static_cast<uint64_t>(held_version) + 1) {
            const Result<crypto::Sha256Digest> held_hash = deviceListHash(held_list_bytes);
            if (!held_hash.ok()) return held_hash.error();
            if (decision.list.previous_list_hash != held_hash.value()) decision.verdict = ListVerdict::BrokenChain;
        }
    }
    return decision;
}

bool isDeviceInList(const DeviceList& list, const DeviceId& device_id, const crypto::P256PublicKey& signing_key) noexcept {
    return std::any_of(list.devices.begin(), list.devices.end(), [&](const DeviceEntry& entry) {
        return entry.device_id == device_id && entry.signing_key == signing_key;
    });
}

Result<SignedListResult> createFirstDeviceList(std::string_view user_id, std::string_view realm, const NewDevice& device,
                                               uint64_t issued_at, ByteView user_private_key, log::Logger* logger) {
    Result<DeviceEntry> entry = entryFor(device, issued_at, realm, user_id);
    if (!entry.ok()) return entry.error();
    DeviceList list;
    list.realm = std::string(realm);
    list.user_id = std::string(user_id);
    list.version = 1;
    list.issued_at = issued_at;
    list.devices.push_back(entry.take());
    return signNewList(list, user_private_key, logger);
}

Result<SignedListResult> addDeviceToList(ByteView held_list_bytes, const NewDevice& device, uint64_t issued_at,
                                         ByteView user_private_key, log::Logger* logger) {
    Result<DeviceList> held = parseDeviceList(held_list_bytes);
    if (!held.ok()) {
        if (held.error().code == ErrorCode::Internal) return held.error();
        return makeError(ErrorCode::InvalidArgument, "held device list is not valid: " + held.error().message);
    }
    if (held.value().version == 0xFFFFFFFFu) return makeError(ErrorCode::InvalidArgument, "device list version is exhausted");
    Result<DeviceEntry> entry = entryFor(device, issued_at, held.value().realm, held.value().user_id);
    if (!entry.ok()) return entry.error();
    const Result<crypto::Sha256Digest> held_hash = deviceListHash(held_list_bytes);
    if (!held_hash.ok()) return held_hash.error();

    DeviceList list;
    list.realm = held.value().realm;
    list.user_id = held.value().user_id;
    list.version = held.value().version + 1;
    list.issued_at = issued_at;
    list.previous_list_hash = held_hash.value();

    // Nahrazeni (R3): zaznam se stejnym jmenem (nebo stejnym id) v nove verzi chybi. Shodu urcuje
    // podepisujici pocitac sam.
    std::vector<DeviceId> replaced;
    const std::u32string new_name = foldedName(entry.value().name);
    for (DeviceEntry& existing : held.value().devices) {
        if (existing.device_id == entry.value().device_id || foldedName(existing.name) == new_name) {
            replaced.push_back(existing.device_id);
        } else {
            list.devices.push_back(std::move(existing));
        }
    }
    if (list.devices.size() >= kDeviceListMaxDevices) return makeError(ErrorCode::InvalidArgument, "device list is full (64 devices)");
    list.devices.push_back(entry.take());

    Result<SignedListResult> result = signNewList(list, user_private_key, logger);
    if (result.ok()) result.value().replaced_device_ids = std::move(replaced);
    return result;
}

namespace {

// Zaklad nove verze nad drzenym seznamem: stejny ucet, verze + 1, navazujici hash, stejna zarizeni.
Result<DeviceList> nextVersionOf(ByteView held_list_bytes, uint64_t issued_at) {
    Result<DeviceList> held = parseDeviceList(held_list_bytes);
    if (!held.ok()) {
        if (held.error().code == ErrorCode::Internal) return held.error();
        return makeError(ErrorCode::InvalidArgument, "held device list is not valid: " + held.error().message);
    }
    if (held.value().version == 0xFFFFFFFFu) return makeError(ErrorCode::InvalidArgument, "device list version is exhausted");
    const Result<crypto::Sha256Digest> held_hash = deviceListHash(held_list_bytes);
    if (!held_hash.ok()) return held_hash.error();
    DeviceList list = held.take();
    list.version += 1;
    list.issued_at = issued_at;
    list.previous_list_hash = held_hash.value();
    return list;
}

}  // namespace

Result<SignedListResult> removeDeviceFromList(ByteView held_list_bytes, const DeviceId& device_id, uint64_t issued_at,
                                              ByteView user_private_key, log::Logger* logger) {
    Result<DeviceList> list = nextVersionOf(held_list_bytes, issued_at);
    if (!list.ok()) return list.error();
    std::vector<DeviceEntry>& devices = list.value().devices;
    const auto found = std::find_if(devices.begin(), devices.end(), [&](const DeviceEntry& entry) { return entry.device_id == device_id; });
    if (found == devices.end()) return makeError(ErrorCode::NotFound, "device is not in the list");
    if (devices.size() == 1) return makeError(ErrorCode::InvalidArgument, "the only device of the account cannot be removed");
    devices.erase(found);
    Result<SignedListResult> result = signNewList(list.value(), user_private_key, logger);
    if (result.ok()) result.value().replaced_device_ids = {device_id};
    return result;
}

bool sameDeviceName(std::string_view a, std::string_view b) { return foldedName(a) == foldedName(b); }

Result<SignedListResult> renameDeviceInList(ByteView held_list_bytes, const DeviceId& device_id, std::string_view name,
                                            uint64_t issued_at, ByteView user_private_key, log::Logger* logger) {
    if (!validDeviceName(name)) return makeError(ErrorCode::InvalidArgument, "device name is not valid");
    Result<DeviceList> list = nextVersionOf(held_list_bytes, issued_at);
    if (!list.ok()) return list.error();
    const std::u32string folded = foldedName(name);
    DeviceEntry* target = nullptr;
    for (DeviceEntry& entry : list.value().devices) {
        if (entry.device_id == device_id) {
            target = &entry;
        } else if (foldedName(entry.name) == folded) {
            return makeError(ErrorCode::InvalidArgument, "another device already has this name");
        }
    }
    if (target == nullptr) return makeError(ErrorCode::NotFound, "device is not in the list");
    if (target->name == name) return makeError(ErrorCode::InvalidArgument, "device already has this name");
    target->name = std::string(name);
    return signNewList(list.value(), user_private_key, logger);
}

}  // namespace ithaca::ap::identity
