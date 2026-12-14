// @component apssh_chat-tests
// @purpose   Uloziste chatu: klice z vektoru, souvisle rady, navrat pri selhani zapisu, trvalost a segmenty, sifra, odlozeni poskozene slozky, razeni, precteni a kvoty.
// @depends   apssh_chat
// @thread    test
#include <ithaca/apssh/chat/chat_store.h>

#include "../../io/io_test_dir.h"
#include "../support/apssh_test_util.h"

#include <doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace chat = ithaca::apssh::chat;
namespace fs = std::filesystem;
using apssh_test::hexArray;
using apssh_test::hexBytes;

namespace {

const chat::DeviceId       kA = [] { chat::DeviceId id{}; id.fill(0x11); return id; }();
const chat::DeviceId       kB = [] { chat::DeviceId id{}; id.fill(0x22); return id; }();
const chat::StreamId       kStreamA = [] { chat::StreamId id{}; id.fill(0xa1); return id; }();
const chat::StreamId       kStreamB = [] { chat::StreamId id{}; id.fill(0xb2); return id; }();
const chat::ConversationId kC = [] { chat::ConversationId id{}; id.fill(0x0c); return id; }();

chat::StoredMessage message(const chat::DeviceId& origin, const chat::StreamId& stream, uint64_t seq, uint64_t sent, std::string text = "x") {
    chat::StoredMessage m;
    m.conversation_id = kC;
    m.origin_device_id = origin;
    m.stream = stream;
    m.seq = seq;
    m.sent_at_ms = sent;
    m.received_at_ms = sent;
    m.text = std::move(text);
    return m;
}

std::unique_ptr<chat::ChatStore> openStore(const std::string& directory, bool create = true) {
    ithaca::Result<std::unique_ptr<chat::ChatStore>> store = chat::ChatStore::open({directory, create, false});
    REQUIRE_MESSAGE(store.ok(), ithaca::errorText(store.error()));
    return store.take();
}

std::unique_ptr<chat::ChatStore> memoryStore() {
    ithaca::Result<std::unique_ptr<chat::ChatStore>> store = chat::ChatStore::open({"", true, true});
    REQUIRE(store.ok());
    return store.take();
}

void addConversation(chat::ChatStore& store) {
    REQUIRE(store.ensureConversation({kC, chat::ConversationKind::Device, {kA, kB}}).ok());
}

void appendCommit(chat::ChatStore& store, chat::StoredMessage m) {
    ithaca::Result<bool> added = store.append(std::move(m));
    REQUIRE(added.ok());
    REQUIRE(added.value());
    REQUIRE(store.commit().status.ok());
}

std::vector<uint8_t> readFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

size_t recordsIn(const chat::ChatStore& store, size_t total) {
    return store.history(kC, total, std::nullopt).size();
}

std::string segmentPath(const std::string& directory, uint32_t number) {
    char name[16];
    std::snprintf(name, sizeof(name), "%08u.seg", number);
    return (fs::path(directory) / ithaca::apssh::codec::toHexLower(kC) / name).string();
}

}  // namespace

TEST_CASE("chat store keys match the golden vectors") {
    const ithaca::io::Json fixture = apssh_test::loadFixture("chat-frames.json");
    const std::vector<uint8_t> master = hexBytes(fixture["keys"]["master"]);
    ithaca::Result<ithaca::crypto::SecretBytes> conversation =
        chat::deriveConversationKey(master, hexArray<16>(fixture["ids"]["device_conversation_id"]));
    ithaca::Result<ithaca::crypto::SecretBytes> state = chat::deriveStateKey(master);
    REQUIRE(conversation.ok());
    REQUIRE(state.ok());
    CHECK(apssh_test::toHex(conversation.value().view()) == fixture["keys"]["conversation_key"].get<std::string>());
    CHECK(apssh_test::toHex(state.value().view()) == fixture["keys"]["state_key"].get<std::string>());
}

TEST_CASE("chat store keeps contiguous streams") {
    auto store = memoryStore();
    addConversation(*store);
    for (uint64_t seq = 1; seq <= 3; ++seq) {
        ithaca::Result<bool> added = store->append(message(kA, kStreamA, seq, 1000));
        REQUIRE(added.ok());
        CHECK(added.value());
    }
    CHECK(store->commit().committed.size() == 3);
    CHECK(store->have(kC, kA, kStreamA) == 3);
    ithaca::Result<bool> duplicate = store->append(message(kA, kStreamA, 2, 1000));
    REQUIRE(duplicate.ok());
    CHECK_FALSE(duplicate.value());
    ithaca::Result<bool> gap = store->append(message(kA, kStreamA, 5, 1000));
    REQUIRE_FALSE(gap.ok());
    CHECK(gap.error().code == ithaca::ErrorCode::InvalidArgument);
    CHECK(store->haveAll(kC) == std::vector<chat::StreamSeq>{{kA, kStreamA, 3}});
    CHECK(store->find(kC, kA, kStreamA, 2)->arrival == 2);
    CHECK(store->lastSentAt(kC, kA, kStreamA) == 1000);
}

TEST_CASE("chat store rolls back what it could not write") {
    auto store = memoryStore();
    addConversation(*store);
    store->setWriteFailureForTest(true);
    REQUIRE(store->append(message(kA, kStreamA, 1, 1000)).ok());
    chat::CommitResult result = store->commit();
    CHECK(result.status.code == ithaca::ErrorCode::Io);
    CHECK(result.committed.empty());
    CHECK(store->have(kC, kA, kStreamA) == 0);
    CHECK(store->count(kC) == 0);
    store->setWriteFailureForTest(false);
    ithaca::Result<bool> again = store->append(message(kA, kStreamA, 1, 1000));
    REQUIRE(again.ok());
    CHECK(again.value());
    CHECK(store->commit().status.ok());
    CHECK(store->find(kC, kA, kStreamA, 1)->arrival == 1);
}

TEST_CASE("chat store survives reopening and splits segments") {
    test_support::TempDir dir("chat");
    const std::string     folder = dir.file("apssh.chat");
    chat::StreamId        stream{};
    {
        auto store = openStore(folder);
        stream = store->ownStream();
        addConversation(*store);
        for (uint64_t seq = 1; seq <= 3; ++seq) appendCommit(*store, message(kA, kStreamA, seq, 1000 + seq, "zprava"));
    }
    {
        auto store = openStore(folder, false);
        CHECK_FALSE(store->report().quarantined);
        CHECK(store->ownStream() == stream);
        CHECK(store->have(kC, kA, kStreamA) == 3);
        const std::vector<chat::StoredMessage> history = store->history(kC, 10, std::nullopt);
        REQUIRE(history.size() == 3);
        CHECK(history[2].text == "zprava");
        CHECK(history[2].sent_at_ms == 1003);
        REQUIRE(store->conversation(kC).has_value());
        CHECK(store->conversation(kC)->members == std::vector<chat::DeviceId>{kA, kB});
    }

    SUBCASE("by record count") {
        test_support::TempDir other("chat-count");
        const std::string     path = other.file("apssh.chat");
        {
            auto store = openStore(path);
            addConversation(*store);
            for (uint64_t seq = 1; seq <= 300; ++seq) appendCommit(*store, message(kA, kStreamA, seq, seq, "0123456789"));
        }
        CHECK(fs::exists(segmentPath(path, 1)));
        CHECK(fs::exists(segmentPath(path, 2)));
        CHECK_FALSE(fs::exists(segmentPath(path, 3)));
        auto store = openStore(path, false);
        CHECK(store->have(kC, kA, kStreamA) == 300);
        CHECK(recordsIn(*store, 1000) == 300);
    }
    SUBCASE("by text size") {
        test_support::TempDir other("chat-size");
        const std::string     path = other.file("apssh.chat");
        {
            auto store = openStore(path);
            addConversation(*store);
            for (uint64_t seq = 1; seq <= 130; ++seq) REQUIRE(store->append(message(kA, kStreamA, seq, seq, std::string(8192, 'a'))).ok());
            REQUIRE(store->commit().status.ok());
        }
        CHECK(fs::exists(segmentPath(path, 2)));
        CHECK_FALSE(fs::exists(segmentPath(path, 3)));
        // Segment 2 nese 2 zpravy: o neco vic nez 2 x 8192 B.
        const uintmax_t second = fs::file_size(segmentPath(path, 2));
        CHECK(second > 2 * 8192);
        CHECK(second < 3 * 8192);
        auto store = openStore(path, false);
        CHECK(store->have(kC, kA, kStreamA) == 130);
    }
}

TEST_CASE("chat store encrypts everything") {
    test_support::TempDir dir("chat-cipher");
    const std::string     folder = dir.file("apssh.chat");
    {
        auto store = openStore(folder);
        addConversation(*store);
        appendCommit(*store, message(kA, kStreamA, 1, 1000, "tajne-slovo-123"));
        REQUIRE(store->setSettings({true, false, chat::PresenceState::Busy, "tajne-slovo-123", 5}).ok());
    }
    const std::vector<uint8_t> segment = readFile(segmentPath(folder, 1));
    REQUIRE(segment.size() > 9);
    CHECK(std::vector<uint8_t>(segment.begin(), segment.begin() + 9) == std::vector<uint8_t>{0x41, 0x50, 0x43, 0x48, 0x01, 0x00, 0x00, 0x00, 0x01});
    const std::string secret = "tajne-slovo-123";
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator(folder)) {
        if (!entry.is_regular_file()) continue;
        const std::vector<uint8_t> bytes = readFile(entry.path());
        CAPTURE(entry.path().string());
        CHECK(std::search(bytes.begin(), bytes.end(), secret.begin(), secret.end()) == bytes.end());
    }
    auto store = openStore(folder, false);
    CHECK(store->settings().note == "tajne-slovo-123");
    CHECK(store->settings().enabled);
}

TEST_CASE("chat store moves a damaged folder aside") {
    test_support::TempDir dir("chat-broken");
    const std::string     folder = dir.file("apssh.chat");
    chat::StreamId        stream{};
    {
        auto store = openStore(folder);
        stream = store->ownStream();
        addConversation(*store);
        appendCommit(*store, message(kA, kStreamA, 1, 1000));
        REQUIRE(store->setSettings({true, true, chat::PresenceState::Away, "", 7}).ok());
    }
    const auto brokenFolders = [&] {
        size_t count = 0;
        for (const fs::directory_entry& entry : fs::directory_iterator(dir.path)) {
            if (entry.path().filename().string().rfind("apssh.chat.broken-", 0) == 0) ++count;
        }
        return count;
    };

    SUBCASE("flipped segment byte") {
        std::vector<uint8_t> bytes = readFile(segmentPath(folder, 1));
        bytes.back() ^= 0x01;
        std::ofstream(segmentPath(folder, 1), std::ios::binary | std::ios::trunc).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        auto store = openStore(folder, false);
        CHECK(store->report().quarantined);
        CHECK(store->report().part == "segment");
        CHECK(store->report().reason == "verification");
        CHECK(store->report().quarantined_to.rfind("apssh.chat.broken-", 0) == 0);
        CHECK(brokenFolders() == 1);
        CHECK(store->conversations().empty());
        CHECK(store->ownStream() != stream);
        CHECK(store->settings().hidden);   // nastaveni ze stareho stavu
        CHECK(store->settings().state == chat::PresenceState::Away);
    }
    SUBCASE("missing key") {
        fs::remove(fs::path(folder) / "key");
        auto store = openStore(folder, false);
        CHECK(store->report().quarantined);
        CHECK(store->report().part == "key");
        CHECK(brokenFolders() == 1);
        CHECK_FALSE(store->settings().enabled);   // stav nesel precist
    }
}

TEST_CASE("chat store refuses a newer format and leaves it alone") {
    test_support::TempDir dir("chat-newer");
    const std::string     folder = dir.file("apssh.chat");
    { openStore(folder); }
    const fs::path       state = fs::path(folder) / "state";
    std::vector<uint8_t> bytes = readFile(state);
    bytes[4] = 0x02;
    std::ofstream(state, std::ios::binary | std::ios::trunc).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    ithaca::Result<std::unique_ptr<chat::ChatStore>> store = chat::ChatStore::open({folder, false, false});
    REQUIRE_FALSE(store.ok());
    CHECK(store.error().code == ithaca::ErrorCode::Unsupported);
    CHECK(readFile(state) == bytes);
    CHECK(fs::exists(fs::path(folder) / "key"));
}

TEST_CASE("chat store without a folder is not created by open") {
    test_support::TempDir dir("chat-none");
    ithaca::Result<std::unique_ptr<chat::ChatStore>> store = chat::ChatStore::open({dir.file("apssh.chat"), false, false});
    REQUIRE_FALSE(store.ok());
    CHECK(store.error().code == ithaca::ErrorCode::NotFound);
    CHECK_FALSE(chat::ChatStore::exists(dir.file("apssh.chat")));
}

TEST_CASE("chat store orders history the same everywhere") {
    auto store = memoryStore();
    addConversation(*store);
    appendCommit(*store, message(kA, kStreamA, 1, 1000));
    appendCommit(*store, message(kA, kStreamA, 2, 1000));
    appendCommit(*store, message(kB, kStreamB, 1, 950));
    const std::vector<chat::StoredMessage> all = store->history(kC, 10, std::nullopt);
    REQUIRE(all.size() == 3);
    CHECK(all[0].origin_device_id == kB);
    CHECK(all[1].seq == 1);
    CHECK(all[2].seq == 2);
    const std::vector<chat::StoredMessage> last = store->history(kC, 2, std::nullopt);
    REQUIRE(last.size() == 2);
    CHECK(last[0].origin_device_id == kA);
    CHECK(last[0].seq == 1);
    const std::vector<chat::StoredMessage> before = store->history(kC, 5, chat::positionOf(all[1]));
    REQUIRE(before.size() == 1);
    CHECK(before[0].origin_device_id == kB);
    CHECK(store->last(kC)->seq == 2);
}

TEST_CASE("chat store counts unread by arrival") {
    auto store = memoryStore();
    addConversation(*store);
    appendCommit(*store, message(kB, kStreamB, 1, 2000));
    REQUIRE(store->markRead(kC).ok());
    CHECK(store->unread(kC, kA) == 0);
    appendCommit(*store, message(kB, kStreamB, 2, 1500));
    appendCommit(*store, message(kA, kStreamA, 1, 3000));
    const std::vector<chat::StoredMessage> all = store->history(kC, 10, std::nullopt);
    REQUIRE(all.size() == 3);
    CHECK(all[0].seq == 2);   // pozde dosla B2 je pred B1
    CHECK(store->unread(kC, kA) == 1);
}

TEST_CASE("chat store quotas") {
    auto store = memoryStore();
    addConversation(*store);
    for (size_t i = 0; i < chat::kMaxStreamsPerConversation; ++i) {
        chat::StreamId stream{};
        stream[0] = static_cast<uint8_t>(i >> 8);
        stream[1] = static_cast<uint8_t>(i & 0xff);
        REQUIRE(store->append(message(kA, stream, 1, 1)).ok());
    }
    REQUIRE(store->commit().status.ok());
    chat::StreamId extra{};
    extra.fill(0xff);
    ithaca::Result<bool> over = store->append(message(kA, extra, 1, 1));
    REQUIRE_FALSE(over.ok());
    CHECK(over.error().code == ithaca::ErrorCode::Busy);

    auto big = memoryStore();
    addConversation(*big);
    const uint64_t count = chat::kConversationQuota / chat::kMaxTextBytes;
    for (uint64_t seq = 1; seq <= count; ++seq) REQUIRE(big->append(message(kA, kStreamA, seq, seq, std::string(chat::kMaxTextBytes, 'q'))).ok());
    REQUIRE(big->commit().status.ok());
    ithaca::Result<bool> full = big->append(message(kA, kStreamA, count + 1, count + 1, "q"));
    REQUIRE_FALSE(full.ok());
    CHECK(full.error().code == ithaca::ErrorCode::Busy);
}

TEST_CASE("chat store remembers what peers have and the read mark") {
    test_support::TempDir dir("chat-peers");
    const std::string     folder = dir.file("apssh.chat");
    {
        auto store = openStore(folder);
        addConversation(*store);
        appendCommit(*store, message(kB, kStreamB, 1, 1));
        REQUIRE(store->markRead(kC).ok());
        store->setPeerHave(kB, kC, kA, kStreamA, 4);
        store->setPeerHave(kB, kC, kA, kStreamA, 2);   // jen roste
        CHECK(store->stateDirty());
        REQUIRE(store->flushState().ok());
        CHECK_FALSE(store->stateDirty());
    }
    auto store = openStore(folder, false);
    CHECK(store->peerHave(kB, kC, kA, kStreamA) == 4);
    CHECK(store->unread(kC, kA) == 0);
    const chat::StreamId before = store->ownStream();
    REQUIRE(store->rotateOwnStream().ok());
    CHECK(store->ownStream() != before);
}
