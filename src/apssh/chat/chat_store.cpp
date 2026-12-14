// @component apssh_chat
// @purpose   Uloziste chatu: klic, sifrovany stav a segmenty (AES-256-GCM), nacteni s kontrolou, dvoufazovy zapis s navratem, odlozeni poskozene slozky.
// @depends   crypto, io, util, apssh_codec
// @thread    worker
#include <ithaca/apssh/chat/chat_store.h>

#include <ithaca/apssh/codec/cbor.h>
#include <ithaca/apssh/codec/text.h>
#include <ithaca/crypto/aead.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/random.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/io/private_file.h>
#include <ithaca/io/vfs.h>
#include <ithaca/util/utf8_path.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <map>
#include <set>
#include <system_error>
#include <tuple>
#include <utility>

namespace ithaca::apssh::chat {
namespace {

namespace fs = std::filesystem;
using codec::CborValue;

constexpr uint8_t     kFormatVersion = 1;
constexpr size_t      kKeySize = 32;
constexpr size_t      kNonceSize = 12;
constexpr uint64_t    kMaxSegmentFile = 4ull << 20;
constexpr uint64_t    kMaxStateFile = 64ull << 20;
constexpr const char* kKeyFile = "key";
constexpr const char* kStateFile = "state";

using StreamKey = std::pair<DeviceId, StreamId>;
using PeerKey = std::tuple<DeviceId, ConversationId, DeviceId, StreamId>;

// Druh poskozeni slozky; Io a Unsupported jsou fatalni, Damaged vede na odlozeni.
enum class LoadFailure : uint8_t { Io, Unsupported, Damaged };

struct LoadError {
    LoadFailure failure = LoadFailure::Damaged;
    std::string part;     // key | state | segment
    std::string reason;   // format | verification
    std::string detail;
};

std::vector<uint8_t> textBytes(std::string_view text) { return std::vector<uint8_t>(text.begin(), text.end()); }

void putU32(std::vector<uint8_t>& out, uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(value >> shift));
}

uint32_t getU32(const uint8_t* data) {
    return (static_cast<uint32_t>(data[0]) << 24) | (static_cast<uint32_t>(data[1]) << 16) | (static_cast<uint32_t>(data[2]) << 8) | data[3];
}

template <size_t N>
bool readArray(const CborValue* value, std::array<uint8_t, N>& out) {
    if (value == nullptr || !value->isBytesOfSize(N)) return false;
    std::memcpy(out.data(), value->asBytes().data(), N);
    return true;
}

bool readUnsigned(const CborValue* value, uint64_t& out) {
    if (value == nullptr || !value->isUnsigned()) return false;
    out = value->asUnsigned();
    return true;
}

std::string segmentName(uint32_t number) {
    char name[16];
    std::snprintf(name, sizeof(name), "%08u.seg", number);
    return name;
}

std::string utcStamp() {
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm           tm{};
#if defined(_WIN32)
    gmtime_s(&tm, &now);
#else
    gmtime_r(&now, &tm);
#endif
    char text[32];
    std::strftime(text, sizeof(text), "%Y%m%dT%H%M%SZ", &tm);
    return text;
}

std::vector<uint8_t> segmentAad(const ConversationId& id, uint32_t number) {
    std::vector<uint8_t> aad = textBytes("apssh-chat-segment/1");
    aad.push_back(0);
    aad.insert(aad.end(), id.begin(), id.end());
    putU32(aad, number);
    return aad;
}

CborValue messageRecord(const StoredMessage& message) {
    CborValue map = CborValue::map();
    map.set("record", CborValue::text("message"));
    map.set("origin_device_id", CborValue::bytes(message.origin_device_id));
    map.set("stream", CborValue::bytes(message.stream));
    map.set("seq", CborValue::unsignedInteger(message.seq));
    map.set("sent_at_ms", CborValue::unsignedInteger(message.sent_at_ms));
    map.set("received_at_ms", CborValue::unsignedInteger(message.received_at_ms));
    map.set("arrival", CborValue::unsignedInteger(message.arrival));
    map.set("text", CborValue::text(message.text));
    return map;
}

}  // namespace

MessagePosition positionOf(const StoredMessage& message) noexcept {
    return MessagePosition{message.sent_at_ms, message.origin_device_id, message.stream, message.seq};
}

Result<crypto::SecretBytes> deriveConversationKey(ByteView master, const ConversationId& id) {
    std::vector<uint8_t> info = textBytes("apssh-chat-store/1");
    info.push_back(0);
    info.insert(info.end(), id.begin(), id.end());
    return crypto::hkdfSha256({}, master, info, 32);
}

Result<crypto::SecretBytes> deriveStateKey(ByteView master) {
    const std::vector<uint8_t> info = textBytes("apssh-chat-state/1");
    return crypto::hkdfSha256({}, master, info, 32);
}

struct ChatStore::Impl {
    struct Segment {
        uint32_t number = 0;
        size_t   first = 0;   // index prvniho zaznamu v records
        size_t   count = 0;
        uint64_t text_bytes = 0;
    };
    struct Snapshot {
        size_t               records = 0;
        std::vector<Segment> segments;
        uint64_t             text_bytes = 0;
    };
    struct Conv {
        ConversationMeta                          meta;
        std::vector<StoredMessage>                records;     // poradi prijmu (arrival = index + 1)
        std::vector<Segment>                      segments;
        std::map<StreamKey, std::vector<size_t>>  by_stream;   // index zaznamu podle seq - 1
        uint64_t                                  text_bytes = 0;
        uint64_t                                  read_arrival = 0;
        std::optional<Snapshot>                   staged;      // pred prvnim append davky
        crypto::SecretBytes                       key;
    };

    bool                           memory = false;
    std::string                    directory;
    crypto::SecretBytes            master;
    StreamId                       own_stream{};
    StoredSettings                 settings;
    std::map<ConversationId, Conv> conversations;
    std::map<PeerKey, uint64_t>    peers;
    uint64_t                       total_text = 0;
    bool                           state_dirty = false;
    bool                           fail_writes = false;
    OpenReport                     report;

    std::string path(std::string_view name) const { return util::u8str(util::u8path(directory) / util::u8path(name)); }

    std::string conversationDir(const ConversationId& id) const { return path(codec::toHexLower(id)); }

    Status writeFile(const std::string& file, std::span<const uint8_t> data) {
        if (fail_writes) return makeError(ErrorCode::Io, "write refused (test)");
        if (memory) return okStatus();
        return io::writePrivateFile(file, data);
    }

    const crypto::SecretBytes* keyOf(Conv& conv) {
        if (conv.key.empty()) {
            Result<crypto::SecretBytes> key = deriveConversationKey(master.view(), conv.meta.conversation_id);
            if (!key.ok()) return nullptr;
            conv.key = key.take();
        }
        return &conv.key;
    }

    // ---- zaznamy ----

    uint64_t haveOf(const Conv& conv, const StreamKey& key) const {
        const auto found = conv.by_stream.find(key);
        return found == conv.by_stream.end() ? 0 : found->second.size();
    }

    // Prida zaznam na konec (seq = have + 1 uz overeno). forced = cislo segmentu z disku.
    void addRecord(Conv& conv, StoredMessage message, std::optional<uint32_t> forced) {
        const uint64_t size = message.text.size();
        const bool     fits = !conv.segments.empty() && conv.segments.back().count + 1 <= kSegmentRecords &&
                          conv.segments.back().text_bytes + size <= kSegmentTextBytes;
        if (forced.has_value() ? (conv.segments.empty() || conv.segments.back().number != *forced) : !fits) {
            Segment segment;
            segment.number = forced.has_value() ? *forced : (conv.segments.empty() ? 1 : conv.segments.back().number + 1);
            segment.first = conv.records.size();
            conv.segments.push_back(segment);
        }
        conv.segments.back().count += 1;
        conv.segments.back().text_bytes += size;
        conv.text_bytes += size;
        total_text += size;
        conv.by_stream[{message.origin_device_id, message.stream}].push_back(conv.records.size());
        conv.records.push_back(std::move(message));
    }

    void truncate(Conv& conv, size_t keep) {
        while (conv.records.size() > keep) {
            const StoredMessage& message = conv.records.back();
            const StreamKey      key{message.origin_device_id, message.stream};
            auto                 found = conv.by_stream.find(key);
            found->second.pop_back();
            if (found->second.empty()) conv.by_stream.erase(found);
            conv.text_bytes -= message.text.size();
            total_text -= message.text.size();
            conv.records.pop_back();
        }
    }

    // ---- segmenty ----

    Status writeSegment(Conv& conv, const Segment& segment) {
        CborValue records = CborValue::array();
        for (size_t i = segment.first; i < segment.first + segment.count; ++i) records.append(messageRecord(conv.records[i]));
        const std::vector<uint8_t> plain = codec::encodeCbor(records);
        const crypto::SecretBytes* key = keyOf(conv);
        if (key == nullptr) return makeError(ErrorCode::Internal, "chat key derivation failed");
        std::array<uint8_t, kNonceSize> nonce{};
        Status random = crypto::randomBytes(nonce);
        if (!random.ok()) return random;
        Result<std::vector<uint8_t>> sealed = crypto::aeadSeal(crypto::AeadAlgorithm::Aes256Gcm, key->view(), nonce,
                                                               segmentAad(conv.meta.conversation_id, segment.number), plain);
        if (!sealed.ok()) return sealed.error();
        std::vector<uint8_t> file = textBytes("APCH");
        file.push_back(kFormatVersion);
        putU32(file, segment.number);
        file.insert(file.end(), nonce.begin(), nonce.end());
        file.insert(file.end(), sealed.value().begin(), sealed.value().end());
        if (!memory) {
            std::error_code ec;
            fs::create_directories(util::u8path(conversationDir(conv.meta.conversation_id)), ec);
        }
        return writeFile(util::u8str(util::u8path(conversationDir(conv.meta.conversation_id)) / segmentName(segment.number)), file);
    }

    // ---- stav ----

    CborValue stateValue() const {
        CborValue state = CborValue::map();
        state.set("format_version", CborValue::unsignedInteger(kFormatVersion));
        state.set("stream", CborValue::bytes(own_stream));
        CborValue s = CborValue::map();
        s.set("enabled", CborValue::boolean(settings.enabled));
        s.set("visibility", CborValue::text(settings.hidden ? "hidden" : "devices"));
        s.set("state", CborValue::text(presenceStateName(settings.state)));
        s.set("note", CborValue::text(settings.note));
        s.set("changed_at", CborValue::unsignedInteger(settings.changed_at));
        state.set("settings", std::move(s));
        CborValue list = CborValue::array();
        CborValue read = CborValue::array();
        for (const auto& [id, conv] : conversations) {
            CborValue item = CborValue::map();
            item.set("conversation_id", CborValue::bytes(id));
            item.set("kind", CborValue::text(conversationKindName(conv.meta.kind)));
            CborValue members = CborValue::array();
            for (const DeviceId& member : conv.meta.members) members.append(CborValue::bytes(member));
            item.set("members", std::move(members));
            list.append(std::move(item));
            if (conv.read_arrival != 0) {
                CborValue mark = CborValue::map();
                mark.set("conversation_id", CborValue::bytes(id));
                mark.set("arrival", CborValue::unsignedInteger(conv.read_arrival));
                read.append(std::move(mark));
            }
        }
        state.set("conversations", std::move(list));
        state.set("read", std::move(read));
        CborValue peer_list = CborValue::array();
        auto      it = peers.begin();
        while (it != peers.end()) {
            const DeviceId       device = std::get<0>(it->first);
            const ConversationId id = std::get<1>(it->first);
            CborValue            have = CborValue::array();
            for (; it != peers.end() && std::get<0>(it->first) == device && std::get<1>(it->first) == id; ++it) {
                CborValue entry = CborValue::map();
                entry.set("origin_device_id", CborValue::bytes(std::get<2>(it->first)));
                entry.set("stream", CborValue::bytes(std::get<3>(it->first)));
                entry.set("seq", CborValue::unsignedInteger(it->second));
                have.append(std::move(entry));
            }
            CborValue item = CborValue::map();
            item.set("device_id", CborValue::bytes(device));
            item.set("conversation_id", CborValue::bytes(id));
            item.set("have", std::move(have));
            peer_list.append(std::move(item));
        }
        state.set("peers", std::move(peer_list));
        return state;
    }

    Status writeState() {
        Result<crypto::SecretBytes> key = deriveStateKey(master.view());
        if (!key.ok()) return key.error();
        std::array<uint8_t, kNonceSize> nonce{};
        Status random = crypto::randomBytes(nonce);
        if (!random.ok()) return random;
        const std::vector<uint8_t>   plain = codec::encodeCbor(stateValue());
        Result<std::vector<uint8_t>> sealed =
            crypto::aeadSeal(crypto::AeadAlgorithm::Aes256Gcm, key.value().view(), nonce, textBytes("apssh-chat-state/1"), plain);
        if (!sealed.ok()) return sealed.error();
        std::vector<uint8_t> file = textBytes("APCS");
        file.push_back(kFormatVersion);
        file.insert(file.end(), nonce.begin(), nonce.end());
        file.insert(file.end(), sealed.value().begin(), sealed.value().end());
        Status written = writeFile(path(kStateFile), file);
        if (written.ok()) state_dirty = false;
        return written;
    }

    // Nacte stav. settings_out dostane nastaveni, i kdyz pak selze neco dalsiho.
    std::optional<LoadError> parseState(const std::vector<uint8_t>& file, std::optional<StoredSettings>& settings_out) {
        const auto damaged = [&](std::string reason, std::string detail) {
            return LoadError{LoadFailure::Damaged, "state", std::move(reason), path(kStateFile) + ": " + detail};
        };
        if (file.size() < 5 + kNonceSize + crypto::kAeadTagSize || std::memcmp(file.data(), "APCS", 4) != 0)
            return damaged("format", "bad header");
        if (file[4] != kFormatVersion)
            return LoadError{LoadFailure::Unsupported, "state", "unsupported", path(kStateFile) + ": newer format"};
        Result<crypto::SecretBytes> key = deriveStateKey(master.view());
        if (!key.ok()) return LoadError{LoadFailure::Io, "state", "io", "key derivation failed"};
        const ByteView data(file);
        Result<crypto::SecretBytes> plain = crypto::aeadOpen(crypto::AeadAlgorithm::Aes256Gcm, key.value().view(), data.subspan(5, kNonceSize),
                                                             textBytes("apssh-chat-state/1"), data.subspan(5 + kNonceSize));
        if (!plain.ok()) return damaged("verification", "authentication failed");
        const Result<CborValue> parsed = codec::decodeCbor(plain.value().view());
        if (!parsed.ok()) return damaged("format", "not CBOR");
        const CborValue& state = parsed.value();
        if (!state.isMap()) return damaged("format", "not a map");
        uint64_t version = 0;
        if (!readUnsigned(state.find("format_version"), version)) return damaged("format", "format_version");
        if (version != kFormatVersion) return LoadError{LoadFailure::Unsupported, "state", "unsupported", path(kStateFile) + ": newer format"};
        if (!state.hasExactKeys({"format_version", "stream", "settings", "conversations", "read", "peers"})) return damaged("format", "keys");
        if (!readArray(state.find("stream"), own_stream)) return damaged("format", "stream");
        const CborValue* s = state.find("settings");
        StoredSettings   loaded;
        if (!s->hasExactKeys({"enabled", "visibility", "state", "note", "changed_at"}) || !s->find("enabled")->isBoolean() ||
            !s->find("visibility")->isText() || !s->find("state")->isText() || !s->find("note")->isText() ||
            !readUnsigned(s->find("changed_at"), loaded.changed_at))
            return damaged("format", "settings");
        loaded.enabled = s->find("enabled")->asBoolean();
        const std::string_view visibility = s->find("visibility")->asText();
        if (visibility != "hidden" && visibility != "devices") return damaged("format", "visibility");
        loaded.hidden = visibility == "hidden";
        const std::optional<PresenceState> presence = parsePresenceState(s->find("state")->asText());
        if (!presence.has_value()) return damaged("format", "state");
        loaded.state = *presence;
        loaded.note = std::string(s->find("note")->asText());
        settings = loaded;
        settings_out = loaded;
        const CborValue* list = state.find("conversations");
        if (!list->isArray()) return damaged("format", "conversations");
        for (size_t i = 0; i < list->size(); ++i) {
            const CborValue& item = list->at(i);
            Conv             conv;
            if (!item.hasExactKeys({"conversation_id", "kind", "members"}) || !readArray(item.find("conversation_id"), conv.meta.conversation_id) ||
                !item.find("kind")->isText() || !item.find("members")->isArray())
                return damaged("format", "conversation");
            const std::optional<ConversationKind> kind = parseConversationKind(item.find("kind")->asText());
            if (!kind.has_value()) return damaged("format", "conversation kind");
            conv.meta.kind = *kind;
            const CborValue* members = item.find("members");
            for (size_t m = 0; m < members->size(); ++m) {
                DeviceId member{};
                if (!readArray(&members->at(m), member)) return damaged("format", "member");
                conv.meta.members.push_back(member);
            }
            const ConversationId id = conv.meta.conversation_id;
            if (!conversations.emplace(id, std::move(conv)).second) return damaged("format", "duplicate conversation");
        }
        const CborValue* read = state.find("read");
        if (!read->isArray()) return damaged("format", "read");
        for (size_t i = 0; i < read->size(); ++i) {
            ConversationId id{};
            uint64_t       arrival = 0;
            if (!read->at(i).hasExactKeys({"conversation_id", "arrival"}) || !readArray(read->at(i).find("conversation_id"), id) ||
                !readUnsigned(read->at(i).find("arrival"), arrival))
                return damaged("format", "read mark");
            const auto found = conversations.find(id);
            if (found == conversations.end()) return damaged("format", "read mark conversation");
            found->second.read_arrival = arrival;
        }
        const CborValue* peer_list = state.find("peers");
        if (!peer_list->isArray()) return damaged("format", "peers");
        for (size_t i = 0; i < peer_list->size(); ++i) {
            const CborValue& item = peer_list->at(i);
            DeviceId         device{};
            ConversationId   id{};
            if (!item.hasExactKeys({"device_id", "conversation_id", "have"}) || !readArray(item.find("device_id"), device) ||
                !readArray(item.find("conversation_id"), id) || !item.find("have")->isArray())
                return damaged("format", "peer");
            const CborValue* have = item.find("have");
            for (size_t h = 0; h < have->size(); ++h) {
                DeviceId origin{};
                StreamId stream{};
                uint64_t seq = 0;
                if (!have->at(h).hasExactKeys({"origin_device_id", "stream", "seq"}) || !readArray(have->at(h).find("origin_device_id"), origin) ||
                    !readArray(have->at(h).find("stream"), stream) || !readUnsigned(have->at(h).find("seq"), seq))
                    return damaged("format", "peer have");
                peers[{device, id, origin, stream}] = seq;
            }
        }
        return std::nullopt;
    }

    std::optional<LoadError> loadSegments(Conv& conv) {
        const std::string dir = conversationDir(conv.meta.conversation_id);
        std::error_code   ec;
        if (!fs::is_directory(util::u8path(dir), ec)) return std::nullopt;
        std::set<uint32_t> numbers;
        for (const fs::directory_entry& entry : fs::directory_iterator(util::u8path(dir), ec)) {
            const std::string name = util::u8str(entry.path().filename());
            if (name.size() != 12 || name.substr(8) != ".seg" || !std::all_of(name.begin(), name.begin() + 8, [](char c) { return c >= '0' && c <= '9'; }))
                continue;   // cizi soubory (napr. docasne soubory zapisu) se preskakuji
            numbers.insert(static_cast<uint32_t>(std::stoul(name.substr(0, 8))));
        }
        if (ec) return LoadError{LoadFailure::Io, "segment", "io", dir + ": " + ec.message()};
        uint32_t expected = 1;
        for (const uint32_t number : numbers) {
            const std::string file_path = util::u8str(util::u8path(dir) / segmentName(number));
            const auto damaged = [&](std::string reason, std::string detail) {
                return LoadError{LoadFailure::Damaged, "segment", std::move(reason), file_path + ": " + detail};
            };
            if (number != expected) return damaged("format", "missing segment " + std::to_string(expected));
            ++expected;
            Result<std::vector<uint8_t>> file = io::readAll(io::nativeVfs(), file_path, kMaxSegmentFile);
            if (!file.ok()) return LoadError{LoadFailure::Io, "segment", "io", file_path + ": " + errorText(file.error())};
            const std::vector<uint8_t>& bytes = file.value();
            if (bytes.size() < 9 + kNonceSize + crypto::kAeadTagSize || std::memcmp(bytes.data(), "APCH", 4) != 0)
                return damaged("format", "bad header");
            if (bytes[4] != kFormatVersion) return LoadError{LoadFailure::Unsupported, "segment", "unsupported", file_path + ": newer format"};
            if (getU32(bytes.data() + 5) != number) return damaged("format", "number mismatch");
            const crypto::SecretBytes* key = keyOf(conv);
            if (key == nullptr) return LoadError{LoadFailure::Io, "segment", "io", "key derivation failed"};
            const ByteView data(bytes);
            Result<crypto::SecretBytes> plain = crypto::aeadOpen(crypto::AeadAlgorithm::Aes256Gcm, key->view(), data.subspan(9, kNonceSize),
                                                                 segmentAad(conv.meta.conversation_id, number), data.subspan(9 + kNonceSize));
            if (!plain.ok()) return damaged("verification", "authentication failed");
            const Result<CborValue> parsed = codec::decodeCbor(plain.value().view());
            if (!parsed.ok() || !parsed.value().isArray() || parsed.value().size() == 0) return damaged("format", "records");
            const CborValue& records = parsed.value();
            for (size_t i = 0; i < records.size(); ++i) {
                const CborValue& item = records.at(i);
                StoredMessage    message;
                message.conversation_id = conv.meta.conversation_id;
                if (!item.hasExactKeys({"record", "origin_device_id", "stream", "seq", "sent_at_ms", "received_at_ms", "arrival", "text"}) ||
                    !item.find("record")->isText() || item.find("record")->asText() != "message" ||
                    !readArray(item.find("origin_device_id"), message.origin_device_id) || !readArray(item.find("stream"), message.stream) ||
                    !readUnsigned(item.find("seq"), message.seq) || !readUnsigned(item.find("sent_at_ms"), message.sent_at_ms) ||
                    !readUnsigned(item.find("received_at_ms"), message.received_at_ms) || !readUnsigned(item.find("arrival"), message.arrival) ||
                    !item.find("text")->isText())
                    return damaged("format", "record");
                message.text = std::string(item.find("text")->asText());
                if (message.text.empty() || message.text.size() > kMaxTextBytes || !isAllowedText(message.text, false))
                    return damaged("format", "record text");
                if (message.arrival != conv.records.size() + 1) return damaged("format", "arrival order");
                if (message.seq != haveOf(conv, {message.origin_device_id, message.stream}) + 1) return damaged("format", "stream not contiguous");
                addRecord(conv, std::move(message), number);
            }
        }
        return std::nullopt;
    }

    // Nacte celou slozku (klic uz musi existovat nebo slozka je prazdna).
    std::optional<LoadError> load(std::optional<StoredSettings>& settings_out) {
        std::error_code ec;
        const bool      has_key = fs::is_regular_file(util::u8path(path(kKeyFile)), ec);
        const bool      has_state = fs::is_regular_file(util::u8path(path(kStateFile)), ec);
        bool            has_segments = false;
        for (const fs::directory_entry& entry : fs::directory_iterator(util::u8path(directory), ec)) {
            if (entry.is_directory(ec) && util::u8str(entry.path().filename()).size() == 32) has_segments = true;
        }
        if (ec) return LoadError{LoadFailure::Io, "state", "io", directory + ": " + ec.message()};
        if (!has_key) {
            if (has_state || has_segments) return LoadError{LoadFailure::Damaged, "key", "format", path(kKeyFile) + ": missing"};
            return createFresh();
        }
        Result<std::vector<uint8_t>> key = io::readAll(io::nativeVfs(), path(kKeyFile), 1024);
        if (!key.ok()) return LoadError{LoadFailure::Io, "key", "io", path(kKeyFile) + ": " + errorText(key.error())};
        if (key.value().size() != kKeySize) return LoadError{LoadFailure::Damaged, "key", "format", path(kKeyFile) + ": wrong size"};
        master = crypto::SecretBytes(ByteView(key.value()));
        crypto::secureZero(key.value().data(), key.value().size());
        if (!has_state) {
            if (has_segments) return LoadError{LoadFailure::Damaged, "state", "format", path(kStateFile) + ": missing"};
            return createState();
        }
        Result<std::vector<uint8_t>> state = io::readAll(io::nativeVfs(), path(kStateFile), kMaxStateFile);
        if (!state.ok()) return LoadError{LoadFailure::Io, "state", "io", path(kStateFile) + ": " + errorText(state.error())};
        if (std::optional<LoadError> failed = parseState(state.value(), settings_out)) return failed;
        // Slozky konverzaci, ktere stav nezna, jsou poskozeni (konverzace se zapisuje do stavu driv nez zpravy).
        for (const fs::directory_entry& entry : fs::directory_iterator(util::u8path(directory), ec)) {
            const std::string name = util::u8str(entry.path().filename());
            if (!entry.is_directory(ec) || name.size() != 32) continue;
            const Result<std::vector<uint8_t>> id = codec::fromHex(name);
            ConversationId                     conversation{};
            if (id.ok() && id.value().size() == conversation.size()) std::memcpy(conversation.data(), id.value().data(), conversation.size());
            if (!id.ok() || conversations.count(conversation) == 0)
                return LoadError{LoadFailure::Damaged, "segment", "format", util::u8str(entry.path()) + ": unknown conversation"};
        }
        for (auto& [id, conv] : conversations) {
            if (std::optional<LoadError> failed = loadSegments(conv)) return failed;
        }
        return std::nullopt;
    }

    std::optional<LoadError> createState() {
        Status random = crypto::randomBytes(own_stream);
        if (!random.ok()) return LoadError{LoadFailure::Io, "state", "io", errorText(random)};
        Status written = writeState();
        if (!written.ok()) return LoadError{LoadFailure::Io, "state", "io", errorText(written)};
        return std::nullopt;
    }

    std::optional<LoadError> createFresh() {
        Result<crypto::SecretBytes> key = crypto::randomSecret(kKeySize);
        if (!key.ok()) return LoadError{LoadFailure::Io, "key", "io", errorText(key.error())};
        master = key.take();
        if (!memory) {
            std::error_code ec;
            fs::create_directories(util::u8path(directory), ec);
            if (ec) return LoadError{LoadFailure::Io, "key", "io", directory + ": " + ec.message()};
        }
        Status written = writeFile(path(kKeyFile), master.view());
        if (!written.ok()) return LoadError{LoadFailure::Io, "key", "io", errorText(written)};
        return createState();
    }

    void dropStaged(Conv& conv) {
        if (!conv.staged.has_value()) return;
        truncate(conv, conv.staged->records);
        conv.segments = conv.staged->segments;
        conv.staged.reset();
    }
};

ChatStore::ChatStore(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
ChatStore::~ChatStore() = default;

bool ChatStore::exists(const std::string& directory) {
    std::error_code ec;
    return fs::is_directory(util::u8path(directory), ec);
}

Result<std::unique_ptr<ChatStore>> ChatStore::open(const Options& options) {
    auto impl = std::make_unique<Impl>();
    impl->memory = options.memory;
    impl->directory = options.directory;
    if (options.memory) {
        if (std::optional<LoadError> failed = impl->createFresh()) return makeError(ErrorCode::Io, failed->detail);
        return std::unique_ptr<ChatStore>(new ChatStore(std::move(impl)));
    }
    if (!exists(options.directory)) {
        if (!options.create) return makeError(ErrorCode::NotFound, "the chat store does not exist: " + options.directory);
        if (std::optional<LoadError> failed = impl->createFresh()) return makeError(ErrorCode::Io, failed->detail);
        return std::unique_ptr<ChatStore>(new ChatStore(std::move(impl)));
    }
    std::optional<StoredSettings> settings;
    std::optional<LoadError>      failed = impl->load(settings);
    if (!failed.has_value()) return std::unique_ptr<ChatStore>(new ChatStore(std::move(impl)));
    if (failed->failure == LoadFailure::Io) return makeError(ErrorCode::Io, failed->detail);
    if (failed->failure == LoadFailure::Unsupported) return makeError(ErrorCode::Unsupported, failed->detail);

    // Poskozeni: slozku odlozit stranou a zalozit novou (historie se doplni synchronizaci).
    const fs::path original = util::u8path(options.directory);
    std::string    base = util::u8str(original.filename()) + ".broken-" + utcStamp();
    std::string    target = base;
    std::error_code ec;
    for (int attempt = 2; fs::exists(original.parent_path() / util::u8path(target), ec); ++attempt) target = base + "-" + std::to_string(attempt);
    fs::rename(original, original.parent_path() / util::u8path(target), ec);
    if (ec) return makeError(ErrorCode::Io, "the damaged chat store cannot be moved aside: " + ec.message());
    auto fresh = std::make_unique<Impl>();
    fresh->directory = options.directory;
    if (settings.has_value()) fresh->settings = *settings;
    if (std::optional<LoadError> created = fresh->createFresh()) return makeError(ErrorCode::Io, created->detail);
    fresh->report = OpenReport{true, target, failed->part, failed->reason, failed->detail};
    return std::unique_ptr<ChatStore>(new ChatStore(std::move(fresh)));
}

const OpenReport& ChatStore::report() const noexcept { return impl_->report; }

StreamId ChatStore::ownStream() const noexcept { return impl_->own_stream; }

Status ChatStore::rotateOwnStream() {
    const StreamId previous = impl_->own_stream;
    Status         random = crypto::randomBytes(impl_->own_stream);
    if (!random.ok()) return random;
    Status written = impl_->writeState();
    if (!written.ok()) impl_->own_stream = previous;
    return written;
}

Status ChatStore::ensureConversation(const ConversationMeta& meta) {
    const auto found = impl_->conversations.find(meta.conversation_id);
    if (found != impl_->conversations.end()) {
        if (found->second.meta.kind != meta.kind || found->second.meta.members != meta.members)
            return makeError(ErrorCode::InvalidArgument, "the conversation exists with another kind or members");
        return okStatus();
    }
    Impl::Conv conv;
    conv.meta = meta;
    impl_->conversations.emplace(meta.conversation_id, std::move(conv));
    Status written = impl_->writeState();
    if (!written.ok()) impl_->conversations.erase(meta.conversation_id);
    return written;
}

std::vector<ConversationMeta> ChatStore::conversations() const {
    std::vector<ConversationMeta> result;
    for (const auto& [id, conv] : impl_->conversations) result.push_back(conv.meta);
    return result;
}

std::optional<ConversationMeta> ChatStore::conversation(const ConversationId& id) const {
    const auto found = impl_->conversations.find(id);
    if (found == impl_->conversations.end()) return std::nullopt;
    return found->second.meta;
}

uint64_t ChatStore::have(const ConversationId& id, const DeviceId& origin, const StreamId& stream) const {
    const auto found = impl_->conversations.find(id);
    return found == impl_->conversations.end() ? 0 : impl_->haveOf(found->second, {origin, stream});
}

std::vector<StreamSeq> ChatStore::haveAll(const ConversationId& id) const {
    std::vector<StreamSeq> result;
    const auto             found = impl_->conversations.find(id);
    if (found == impl_->conversations.end()) return result;
    for (const auto& [key, indices] : found->second.by_stream) result.push_back(StreamSeq{key.first, key.second, indices.size()});
    return result;
}

Result<bool> ChatStore::append(StoredMessage message) {
    const auto found = impl_->conversations.find(message.conversation_id);
    if (found == impl_->conversations.end()) return makeError(ErrorCode::InvalidArgument, "unknown conversation");
    Impl::Conv&     conv = found->second;
    const StreamKey key{message.origin_device_id, message.stream};
    const uint64_t  have = impl_->haveOf(conv, key);
    if (message.seq <= have) return false;
    if (message.seq != have + 1) return makeError(ErrorCode::InvalidArgument, "the message leaves a gap in its stream");
    if (message.text.empty()) return makeError(ErrorCode::InvalidArgument, "empty message");
    if (have == 0 && conv.by_stream.size() >= kMaxStreamsPerConversation) return makeError(ErrorCode::Busy, "quota");
    if (conv.text_bytes + message.text.size() > kConversationQuota || impl_->total_text + message.text.size() > kStoreQuota)
        return makeError(ErrorCode::Busy, "quota");
    if (!conv.staged.has_value()) conv.staged = Impl::Snapshot{conv.records.size(), conv.segments, conv.text_bytes};
    message.arrival = conv.records.size() + 1;
    impl_->addRecord(conv, std::move(message), std::nullopt);
    return true;
}

CommitResult ChatStore::commit() {
    CommitResult result;
    for (auto& [id, conv] : impl_->conversations) {
        if (!conv.staged.has_value()) continue;
        const Impl::Snapshot snapshot = *conv.staged;
        // Prvni dotceny segment: ten, ve kterem je prvni pripraveny zaznam.
        size_t first_segment = 0;
        while (first_segment < conv.segments.size() &&
               conv.segments[first_segment].first + conv.segments[first_segment].count <= snapshot.records)
            ++first_segment;
        size_t keep = conv.records.size();
        Status status;
        for (size_t s = first_segment; s < conv.segments.size(); ++s) {
            status = impl_->writeSegment(conv, conv.segments[s]);
            if (!status.ok()) {
                keep = std::max(snapshot.records, conv.segments[s].first);
                break;
            }
        }
        if (status.ok()) {
            for (size_t i = snapshot.records; i < conv.records.size(); ++i) result.committed.push_back(conv.records[i]);
            conv.staged.reset();
            continue;
        }
        // Navrat: zpet na snimek a znovu pridat jen to, co je trvale zapsane.
        std::vector<StoredMessage> durable(conv.records.begin() + static_cast<std::ptrdiff_t>(snapshot.records),
                                           conv.records.begin() + static_cast<std::ptrdiff_t>(keep));
        impl_->dropStaged(conv);
        for (StoredMessage& message : durable) {
            result.committed.push_back(message);
            impl_->addRecord(conv, std::move(message), std::nullopt);
        }
        if (result.status.ok()) result.status = status;
    }
    return result;
}

const StoredMessage* ChatStore::find(const ConversationId& id, const DeviceId& origin, const StreamId& stream, uint64_t seq) const {
    const auto found = impl_->conversations.find(id);
    if (found == impl_->conversations.end() || seq == 0) return nullptr;
    const auto indices = found->second.by_stream.find({origin, stream});
    if (indices == found->second.by_stream.end() || seq > indices->second.size()) return nullptr;
    return &found->second.records[indices->second[seq - 1]];
}

std::vector<StoredMessage> ChatStore::history(const ConversationId& id, size_t limit, const std::optional<MessagePosition>& before) const {
    std::vector<StoredMessage> result;
    const auto                 found = impl_->conversations.find(id);
    if (found == impl_->conversations.end() || limit == 0) return result;
    std::vector<const StoredMessage*> sorted;
    for (const StoredMessage& message : found->second.records) {
        if (!before.has_value() || positionOf(message) < *before) sorted.push_back(&message);
    }
    std::sort(sorted.begin(), sorted.end(), [](const StoredMessage* a, const StoredMessage* b) { return positionOf(*a) < positionOf(*b); });
    const size_t start = sorted.size() > limit ? sorted.size() - limit : 0;
    for (size_t i = start; i < sorted.size(); ++i) result.push_back(*sorted[i]);
    return result;
}

uint64_t ChatStore::count(const ConversationId& id) const {
    const auto found = impl_->conversations.find(id);
    return found == impl_->conversations.end() ? 0 : found->second.records.size();
}

std::optional<StoredMessage> ChatStore::last(const ConversationId& id) const {
    const auto found = impl_->conversations.find(id);
    if (found == impl_->conversations.end() || found->second.records.empty()) return std::nullopt;
    const StoredMessage* best = nullptr;
    for (const StoredMessage& message : found->second.records) {
        if (best == nullptr || positionOf(*best) < positionOf(message)) best = &message;
    }
    return *best;
}

uint64_t ChatStore::lastSentAt(const ConversationId& id, const DeviceId& origin, const StreamId& stream) const {
    const auto found = impl_->conversations.find(id);
    if (found == impl_->conversations.end()) return 0;
    const auto indices = found->second.by_stream.find({origin, stream});
    if (indices == found->second.by_stream.end()) return 0;
    return found->second.records[indices->second.back()].sent_at_ms;
}

uint64_t ChatStore::unread(const ConversationId& id, const DeviceId& self) const {
    const auto found = impl_->conversations.find(id);
    if (found == impl_->conversations.end()) return 0;
    uint64_t count = 0;
    for (const StoredMessage& message : found->second.records) {
        if (message.arrival > found->second.read_arrival && message.origin_device_id != self) ++count;
    }
    return count;
}

Status ChatStore::markRead(const ConversationId& id) {
    const auto found = impl_->conversations.find(id);
    if (found == impl_->conversations.end()) return makeError(ErrorCode::NotFound, "unknown conversation");
    const uint64_t mark = found->second.records.size();
    if (mark == found->second.read_arrival) return okStatus();
    const uint64_t previous = found->second.read_arrival;
    found->second.read_arrival = mark;
    Status written = impl_->writeState();
    if (!written.ok()) found->second.read_arrival = previous;
    return written;
}

uint64_t ChatStore::peerHave(const DeviceId& peer, const ConversationId& id, const DeviceId& origin, const StreamId& stream) const {
    const auto found = impl_->peers.find({peer, id, origin, stream});
    return found == impl_->peers.end() ? 0 : found->second;
}

void ChatStore::setPeerHave(const DeviceId& peer, const ConversationId& id, const DeviceId& origin, const StreamId& stream, uint64_t seq) {
    if (seq == 0) return;
    uint64_t& current = impl_->peers[{peer, id, origin, stream}];
    if (seq > current) {
        current = seq;
        impl_->state_dirty = true;
    }
}

StoredSettings ChatStore::settings() const { return impl_->settings; }

Status ChatStore::setSettings(const StoredSettings& settings) {
    const StoredSettings previous = impl_->settings;
    impl_->settings = settings;
    Status written = impl_->writeState();
    if (!written.ok()) impl_->settings = previous;
    return written;
}

Status ChatStore::flushState() {
    if (!impl_->state_dirty) return okStatus();
    return impl_->writeState();
}

bool ChatStore::stateDirty() const noexcept { return impl_->state_dirty; }

void ChatStore::setWriteFailureForTest(bool fail) noexcept { impl_->fail_writes = fail; }

}  // namespace ithaca::apssh::chat
