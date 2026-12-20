// @component ap_transport
// @purpose   Implementace DatagramCipher a NoiseDatagramLink: AEAD sifrovani datagramu, 64paketove anti-replay okno, 0-RTT HKDF a primy UDP prenos bez KCP.
// @depends   crypto, net
// @thread    any
#include <ithaca/ap/transport/noise_datagram_link.h>

#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/random.h>
#include <ithaca/net/socket.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <limits>

namespace ithaca::ap::transport {

namespace {

using Clock = std::chrono::steady_clock;

constexpr size_t kAadSize = kDatagramDomainSeparator.size() + kDatagramSessionIdSize + kDatagramHeaderSize;
constexpr int    kMaxNonBlockingDrain = 256;

bool isAllZero(ByteView data) noexcept {
    uint8_t acc = 0;
    for (uint8_t byte : data) acc |= byte;
    return acc == 0;
}

void writeBe16(uint8_t* out, uint16_t value) noexcept {
    out[0] = static_cast<uint8_t>(value >> 8);
    out[1] = static_cast<uint8_t>(value & 0xFFu);
}

uint16_t readBe16(const uint8_t* in) noexcept {
    return static_cast<uint16_t>((static_cast<uint16_t>(in[0]) << 8) | static_cast<uint16_t>(in[1]));
}

void writeBe64(uint8_t* out, uint64_t value) noexcept {
    for (size_t i = 0; i < 8; ++i) {
        out[i] = static_cast<uint8_t>(value >> (56u - 8u * i));
    }
}

uint64_t readBe64(const uint8_t* in) noexcept {
    uint64_t value = 0;
    for (size_t i = 0; i < 8; ++i) {
        value = (value << 8) | static_cast<uint64_t>(in[i]);
    }
    return value;
}

std::array<uint8_t, crypto::kAeadNonceSize> makeNonce(ByteView link_id, uint64_t seq) noexcept {
    std::array<uint8_t, crypto::kAeadNonceSize> nonce{};
    std::memcpy(nonce.data(), link_id.data() + 8, 4);
    for (size_t i = 0; i < 8; ++i) {
        nonce[4 + i] = static_cast<uint8_t>((seq >> (8u * i)) & 0xFFu);
    }
    return nonce;
}

uint64_t nextDatagramLinkEpoch() noexcept {
    static std::atomic<uint64_t> counter{[]() noexcept {
        const auto now_ms = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch())
                .count());
        const uint64_t seed = (now_ms << 16) | uint64_t{1};
        return seed != 0 ? seed : uint64_t{1};
    }()};
    const uint64_t epoch = counter.fetch_add(1, std::memory_order_relaxed);
    return epoch != 0 ? epoch : counter.fetch_add(1, std::memory_order_relaxed);
}

Result<DatagramLinkId> generateLinkId() {
    DatagramLinkId id{};
    writeBe64(id.data(), nextDatagramLinkEpoch());
    std::span<uint8_t> rand_part(id.data() + 8, 8);
    const Status rng_status = crypto::randomBytes(rand_part);
    if (!rng_status.ok()) return rng_status;
    if (isAllZero(rand_part)) {
        const Status retry = crypto::randomBytes(rand_part);
        if (!retry.ok()) return retry;
        if (isAllZero(rand_part)) return makeError(ErrorCode::Internal, "CSPRNG produced all-zero salt");
    }
    return id;
}

Result<crypto::SecretBytes> deriveLinkSubkey(ByteView base_key, const DatagramSessionId& session_id, ByteView link_id) {
    std::array<uint8_t, kDatagramSubkeyDomain.size() + kDatagramSessionIdSize> info{};
    std::memcpy(info.data(), kDatagramSubkeyDomain.data(), kDatagramSubkeyDomain.size());
    std::memcpy(info.data() + kDatagramSubkeyDomain.size(), session_id.data(), session_id.size());
    return crypto::hkdfSha256(link_id, base_key, info, kDatagramKeySize);
}

std::array<uint8_t, kAadSize> makeAad(const DatagramSessionId& session_id, ByteView header) noexcept {
    std::array<uint8_t, kAadSize> aad{};
    size_t                        pos = 0;
    std::memcpy(aad.data() + pos, kDatagramDomainSeparator.data(), kDatagramDomainSeparator.size());
    pos += kDatagramDomainSeparator.size();
    std::memcpy(aad.data() + pos, session_id.data(), session_id.size());
    pos += session_id.size();
    std::memcpy(aad.data() + pos, header.data(), kDatagramHeaderSize);
    return aad;
}

class NoiseDatagramLinkImpl final : public NoiseDatagramLink {
public:
    NoiseDatagramLinkImpl(std::shared_ptr<net::UdpProbe> socket, std::unique_ptr<net::Waker> waker, net::Endpoint peer,
                          DatagramCipher cipher, bool allow_peer_migration, bool allow_loopback)
        : socket_(std::move(socket)),
          waker_(std::move(waker)),
          peer_(peer),
          cipher_(std::move(cipher)),
          allow_peer_migration_(allow_peer_migration),
          allow_loopback_(allow_loopback) {}

    ~NoiseDatagramLinkImpl() override { close(); }

    Status send(ByteView payload, uint16_t stream_tag) override {
        if (cipher_.isClosed()) return makeError(ErrorCode::Io, "datagram link is closed");
        Result<std::vector<uint8_t>> wire = cipher_.seal(payload, stream_tag);
        if (!wire.ok()) return wire.error();
        socket_->sendDatagram(peer_, wire.value());
        return okStatus();
    }

    Result<ReceivedDatagram> receive(int timeout_ms) override {
        if (cipher_.isClosed()) return makeError(ErrorCode::Io, "datagram link is closed");

        const bool has_deadline = timeout_ms > 0;
        const auto deadline = has_deadline ? (Clock::now() + std::chrono::milliseconds(timeout_ms)) : Clock::time_point{};
        std::array<uint8_t, 2048> buffer{};
        int                       nonblocking_attempts = 0;

        for (;;) {
            if (cipher_.isClosed()) return makeError(ErrorCode::Io, "datagram link is closed");

            int wait_ms = -1;
            if (timeout_ms == 0) {
                wait_ms = 0;
            } else if (has_deadline) {
                const auto now = Clock::now();
                if (now >= deadline) return makeError(ErrorCode::Timeout, "datagram receive timed out");
                const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
                wait_ms = std::max<int>(1, static_cast<int>(left));
            }

            net::Endpoint from{};
            bool          woken = false;
            const int     got = socket_->receiveDatagram(buffer, from, wait_ms, waker_.get(), &woken);
            if (woken) return makeError(ErrorCode::Cancelled, "datagram receive woken");
            if (cipher_.isClosed()) return makeError(ErrorCode::Io, "datagram link is closed");
            if (got < 0) return makeError(ErrorCode::Io, "datagram UDP socket receive failed");

            if (got == 0) {
                if (timeout_ms == 0) return makeError(ErrorCode::Timeout, "no datagram available");
                if (has_deadline && Clock::now() >= deadline) return makeError(ErrorCode::Timeout, "datagram receive timed out");
                continue;
            }

            const ByteView packet(buffer.data(), static_cast<size_t>(got));
            const bool     from_peer = (from == peer_);

            if (!from_peer) {
                if (!allow_peer_migration_ || !net::isAllowedPeerCandidate(from, allow_loopback_)) {
                    ++dropped_source_auth_;
                    if (timeout_ms == 0 && ++nonblocking_attempts >= kMaxNonBlockingDrain) {
                        return makeError(ErrorCode::Timeout, "no valid datagram available");
                    }
                    if (has_deadline && Clock::now() >= deadline) {
                        return makeError(ErrorCode::Timeout, "datagram receive timed out");
                    }
                    continue;
                }
                // Migrace peer_ je povolena jen pro autentizovany paket s vyssim `seq` (nebo vyssi epochou linky po rebindu).
                if (!cipher_.canMigratePeer(packet)) {
                    ++dropped_source_auth_;
                    if (timeout_ms == 0 && ++nonblocking_attempts >= kMaxNonBlockingDrain) {
                        return makeError(ErrorCode::Timeout, "no valid datagram available");
                    }
                    if (has_deadline && Clock::now() >= deadline) {
                        return makeError(ErrorCode::Timeout, "datagram receive timed out");
                    }
                    continue;
                }
            }

            Result<DecryptedDatagram> opened = cipher_.open(packet);
            if (!opened.ok()) {
                if (timeout_ms == 0 && ++nonblocking_attempts >= kMaxNonBlockingDrain) {
                    return makeError(ErrorCode::Timeout, "no valid datagram available");
                }
                if (has_deadline && Clock::now() >= deadline) {
                    return makeError(ErrorCode::Timeout, "datagram receive timed out");
                }
                continue;
            }

            if (!from_peer) peer_ = from;

            ReceivedDatagram result;
            result.seq = opened.value().seq;
            result.stream_tag = opened.value().stream_tag;
            result.payload = std::move(opened.value().payload);
            result.from = from;
            return result;
        }
    }

    void wake() noexcept override {
        if (waker_) waker_->wake();
    }

    // Vola se vyhradne z vlastnickeho vlakna (viz kontrakt v noise_datagram_link.h).
    void close() noexcept override { cipher_.close(); }

    bool isClosed() const noexcept override { return cipher_.isClosed(); }

    net::Endpoint peer() const noexcept override { return peer_; }

    DatagramStats stats() const noexcept override {
        DatagramStats result = cipher_.stats();
        result.packets_dropped_auth += dropped_source_auth_;
        return result;
    }

    std::string description() const override {
        return peer_.port != 0 ? "dgram " + peer_.text() : std::string("dgram");
    }

private:
    std::shared_ptr<net::UdpProbe> socket_;
    std::unique_ptr<net::Waker>    waker_;
    net::Endpoint                  peer_{};
    DatagramCipher                 cipher_;
    bool                           allow_peer_migration_ = false;
    bool                           allow_loopback_ = false;
    uint64_t                       dropped_source_auth_ = 0;
};

}  // namespace

DatagramKeys::DatagramKeys(DatagramKeys&& other) noexcept : send_key(other.send_key), recv_key(other.recv_key) {
    other.wipe();
}

DatagramKeys& DatagramKeys::operator=(DatagramKeys&& other) noexcept {
    if (this != &other) {
        send_key = other.send_key;
        recv_key = other.recv_key;
        other.wipe();
    }
    return *this;
}

void DatagramKeys::wipe() noexcept {
    crypto::secureZero(send_key.data(), send_key.size());
    crypto::secureZero(recv_key.data(), recv_key.size());
}

Result<DatagramKeys> deriveDatagramKeys(ByteView shared_secret, const DatagramSessionId& session_id, bool initiator) {
    if (shared_secret.size() != kDatagramKeySize) {
        return makeError(ErrorCode::InvalidArgument, "shared_secret must be 32 bytes");
    }
    if (isAllZero(shared_secret)) {
        return makeError(ErrorCode::InvalidArgument, "shared_secret must not be all-zero");
    }
    if (isAllZero(session_id)) {
        return makeError(ErrorCode::InvalidArgument, "session_id must not be all-zero");
    }
    const ByteView info(reinterpret_cast<const uint8_t*>(kDatagramDomainSeparator.data()), kDatagramDomainSeparator.size());
    Result<crypto::SecretBytes> expanded = crypto::hkdfSha256(session_id, shared_secret, info, 2 * kDatagramKeySize);
    if (!expanded.ok()) return expanded.error();

    DatagramKeys keys;
    const ByteView view = expanded.value().view();
    if (initiator) {
        std::memcpy(keys.send_key.data(), view.data(), kDatagramKeySize);
        std::memcpy(keys.recv_key.data(), view.data() + kDatagramKeySize, kDatagramKeySize);
    } else {
        std::memcpy(keys.recv_key.data(), view.data(), kDatagramKeySize);
        std::memcpy(keys.send_key.data(), view.data() + kDatagramKeySize, kDatagramKeySize);
    }
    return keys;
}

Result<DatagramCipher> DatagramCipher::create(DatagramCipherConfig config) {
    if (isAllZero(config.session_id)) {
        config.keys.wipe();
        return makeError(ErrorCode::InvalidArgument, "session_id must not be all-zero");
    }
    const ByteView send_view(config.keys.send_key.data(), config.keys.send_key.size());
    const ByteView recv_view(config.keys.recv_key.data(), config.keys.recv_key.size());
    if (isAllZero(send_view) || isAllZero(recv_view)) {
        config.keys.wipe();
        return makeError(ErrorCode::InvalidArgument, "datagram keys must not be all-zero");
    }
    if (crypto::constantTimeEqual(send_view, recv_view)) {
        config.keys.wipe();
        return makeError(ErrorCode::InvalidArgument, "send_key and recv_key must be distinct");
    }

    Result<DatagramLinkId> send_link_id = generateLinkId();
    if (!send_link_id.ok()) {
        config.keys.wipe();
        return send_link_id.error();
    }
    Result<crypto::SecretBytes> send_subkey =
        deriveLinkSubkey(send_view, config.session_id, ByteView(send_link_id.value()));
    if (!send_subkey.ok()) {
        config.keys.wipe();
        return send_subkey.error();
    }

    DatagramCipher cipher;
    cipher.send_subkey_ = send_subkey.take();
    cipher.base_recv_key_ = crypto::SecretBytes(recv_view);
    cipher.session_id_ = config.session_id;
    cipher.send_link_id_ = send_link_id.value();
    cipher.algorithm_ = config.algorithm;
    cipher.closed_ = false;
    config.keys.wipe();
    return cipher;
}

DatagramCipher::~DatagramCipher() { close(); }

DatagramCipher::DatagramCipher(DatagramCipher&& other) noexcept
    : send_subkey_(std::move(other.send_subkey_)),
      base_recv_key_(std::move(other.base_recv_key_)),
      active_recv_subkey_(std::move(other.active_recv_subkey_)),
      session_id_(other.session_id_),
      send_link_id_(other.send_link_id_),
      recv_link_id_(other.recv_link_id_),
      recv_epoch_(other.recv_epoch_),
      has_recv_link_id_(other.has_recv_link_id_),
      algorithm_(other.algorithm_),
      send_seq_(other.send_seq_),
      replay_initialized_(other.replay_initialized_),
      replay_max_(other.replay_max_),
      replay_window_(other.replay_window_),
      closed_(other.closed_),
      stats_(other.stats_) {
    other.closed_ = true;
    other.recv_epoch_ = 0;
    other.has_recv_link_id_ = false;
    crypto::secureZero(other.session_id_.data(), other.session_id_.size());
    crypto::secureZero(other.send_link_id_.data(), other.send_link_id_.size());
    crypto::secureZero(other.recv_link_id_.data(), other.recv_link_id_.size());
}

DatagramCipher& DatagramCipher::operator=(DatagramCipher&& other) noexcept {
    if (this != &other) {
        close();
        send_subkey_ = std::move(other.send_subkey_);
        base_recv_key_ = std::move(other.base_recv_key_);
        active_recv_subkey_ = std::move(other.active_recv_subkey_);
        session_id_ = other.session_id_;
        send_link_id_ = other.send_link_id_;
        recv_link_id_ = other.recv_link_id_;
        recv_epoch_ = other.recv_epoch_;
        has_recv_link_id_ = other.has_recv_link_id_;
        algorithm_ = other.algorithm_;
        send_seq_ = other.send_seq_;
        replay_initialized_ = other.replay_initialized_;
        replay_max_ = other.replay_max_;
        replay_window_ = other.replay_window_;
        closed_ = other.closed_;
        stats_ = other.stats_;
        other.closed_ = true;
        other.recv_epoch_ = 0;
        other.has_recv_link_id_ = false;
        crypto::secureZero(other.session_id_.data(), other.session_id_.size());
        crypto::secureZero(other.send_link_id_.data(), other.send_link_id_.size());
        crypto::secureZero(other.recv_link_id_.data(), other.recv_link_id_.size());
    }
    return *this;
}

void DatagramCipher::close() noexcept {
    closed_ = true;
    send_subkey_ = crypto::SecretBytes();
    base_recv_key_ = crypto::SecretBytes();
    active_recv_subkey_ = crypto::SecretBytes();
    recv_epoch_ = 0;
    has_recv_link_id_ = false;
    crypto::secureZero(session_id_.data(), session_id_.size());
    crypto::secureZero(send_link_id_.data(), send_link_id_.size());
    crypto::secureZero(recv_link_id_.data(), recv_link_id_.size());
}

bool DatagramCipher::canMigratePeer(ByteView packet) const noexcept {
    if (closed_) return false;
    if (packet.size() < kDatagramOverhead || packet.size() > kMaxDatagramWireSize) return false;
    if (packet[0] != kDatagramVersion || packet[1] != 0) return false;
    const uint64_t seq = readBe64(packet.data() + 4);
    const ByteView pkt_link_id = packet.subspan(12, kDatagramLinkIdSize);
    const uint64_t pkt_epoch = readBe64(pkt_link_id.data());
    if (seq == 0 || pkt_epoch == 0 || isAllZero(pkt_link_id)) return false;
    if (!has_recv_link_id_) return true;
    if (crypto::constantTimeEqual(ByteView(recv_link_id_), pkt_link_id)) {
        return !replay_initialized_ || seq > replay_max_;
    }
    return pkt_epoch > recv_epoch_;
}

bool DatagramCipher::canAcceptSequence(uint64_t seq) const noexcept {
    if (seq == 0) return false;
    if (!replay_initialized_) return true;
    if (seq > replay_max_) return true;
    const uint64_t diff = replay_max_ - seq;
    if (diff >= kDatagramReplayWindow) return false;
    const uint64_t bit = uint64_t{1} << diff;
    return (replay_window_ & bit) == 0;
}

void DatagramCipher::commitSequence(uint64_t seq) noexcept {
    if (!replay_initialized_) {
        replay_initialized_ = true;
        replay_max_ = seq;
        replay_window_ = 1;
        return;
    }
    if (seq > replay_max_) {
        const uint64_t shift = seq - replay_max_;
        replay_window_ = shift >= kDatagramReplayWindow ? uint64_t{1} : ((replay_window_ << shift) | uint64_t{1});
        replay_max_ = seq;
        return;
    }
    const uint64_t diff = replay_max_ - seq;
    if (diff >= kDatagramReplayWindow) return;
    replay_window_ |= (uint64_t{1} << diff);
}

Result<std::vector<uint8_t>> DatagramCipher::seal(ByteView payload, uint16_t stream_tag) {
    if (closed_) return makeError(ErrorCode::InvalidArgument, "datagram cipher is closed");
    if (payload.size() > kMaxDatagramPayload) {
        return makeError(ErrorCode::InvalidArgument, "datagram payload exceeds kMaxDatagramPayload");
    }
    if (send_seq_ == std::numeric_limits<uint64_t>::max()) {
        return makeError(ErrorCode::Internal, "datagram sequence number exhausted");
    }

    const uint64_t seq = send_seq_ + 1;
    std::array<uint8_t, kDatagramHeaderSize> header{};
    header[0] = kDatagramVersion;
    header[1] = 0;
    writeBe16(header.data() + 2, stream_tag);
    writeBe64(header.data() + 4, seq);
    std::memcpy(header.data() + 12, send_link_id_.data(), send_link_id_.size());

    const auto nonce = makeNonce(ByteView(send_link_id_), seq);
    const auto aad = makeAad(session_id_, header);
    Result<std::vector<uint8_t>> sealed = crypto::aeadSeal(algorithm_, send_subkey_.view(), nonce, aad, payload);
    if (!sealed.ok()) return sealed.error();

    std::vector<uint8_t> wire;
    wire.reserve(kDatagramHeaderSize + sealed.value().size());
    wire.insert(wire.end(), header.begin(), header.end());
    wire.insert(wire.end(), sealed.value().begin(), sealed.value().end());

    send_seq_ = seq;
    ++stats_.packets_sent;
    stats_.bytes_sent += wire.size();
    return wire;
}

Result<DecryptedDatagram> DatagramCipher::open(ByteView packet) {
    if (closed_) return makeError(ErrorCode::InvalidArgument, "datagram cipher is closed");
    if (packet.size() < kDatagramOverhead || packet.size() > kMaxDatagramWireSize) {
        ++stats_.packets_dropped_auth;
        return makeError(ErrorCode::Format, "invalid datagram size");
    }
    if (packet[0] != kDatagramVersion || packet[1] != 0) {
        ++stats_.packets_dropped_auth;
        return makeError(ErrorCode::Format, "unsupported datagram header");
    }

    const uint16_t stream_tag = readBe16(packet.data() + 2);
    const uint64_t seq = readBe64(packet.data() + 4);
    const ByteView pkt_link_id = packet.subspan(12, kDatagramLinkIdSize);
    const uint64_t pkt_epoch = readBe64(pkt_link_id.data());
    if (seq == 0 || pkt_epoch == 0 || isAllZero(pkt_link_id)) {
        ++stats_.packets_dropped_auth;
        return makeError(ErrorCode::Format, "invalid datagram sequence or link_id");
    }

    const bool same_link = has_recv_link_id_ && crypto::constantTimeEqual(ByteView(recv_link_id_), pkt_link_id);
    if (same_link) {
        if (!canAcceptSequence(seq)) {
            ++stats_.packets_dropped_replay;
            return makeError(ErrorCode::VerificationFailed, "replayed datagram");
        }
        const auto nonce = makeNonce(pkt_link_id, seq);
        const auto aad = makeAad(session_id_, packet.first(kDatagramHeaderSize));
        Result<crypto::SecretBytes> plain =
            crypto::aeadOpen(algorithm_, active_recv_subkey_.view(), nonce, aad, packet.subspan(kDatagramHeaderSize));
        if (!plain.ok()) {
            ++stats_.packets_dropped_auth;
            return makeError(ErrorCode::VerificationFailed, "datagram authentication failed");
        }
        commitSequence(seq);
        ++stats_.packets_received;
        stats_.bytes_received += packet.size();

        DecryptedDatagram result;
        result.seq = seq;
        result.stream_tag = stream_tag;
        const ByteView plain_view = plain.value().view();
        result.payload.assign(plain_view.begin(), plain_view.end());
        return result;
    }

    if (has_recv_link_id_ && pkt_epoch <= recv_epoch_) {
        ++stats_.packets_dropped_replay;
        return makeError(ErrorCode::VerificationFailed, "stale datagram link epoch");
    }

    Result<crypto::SecretBytes> candidate_subkey = deriveLinkSubkey(base_recv_key_.view(), session_id_, pkt_link_id);
    if (!candidate_subkey.ok()) return candidate_subkey.error();

    const auto nonce = makeNonce(pkt_link_id, seq);
    const auto aad = makeAad(session_id_, packet.first(kDatagramHeaderSize));
    Result<crypto::SecretBytes> plain =
        crypto::aeadOpen(algorithm_, candidate_subkey.value().view(), nonce, aad, packet.subspan(kDatagramHeaderSize));
    if (!plain.ok()) {
        ++stats_.packets_dropped_auth;
        return makeError(ErrorCode::VerificationFailed, "datagram authentication failed");
    }

    std::memcpy(recv_link_id_.data(), pkt_link_id.data(), kDatagramLinkIdSize);
    recv_epoch_ = pkt_epoch;
    has_recv_link_id_ = true;
    active_recv_subkey_ = candidate_subkey.take();
    replay_initialized_ = true;
    replay_max_ = seq;
    replay_window_ = 1;
    ++stats_.packets_received;
    stats_.bytes_received += packet.size();

    DecryptedDatagram result;
    result.seq = seq;
    result.stream_tag = stream_tag;
    const ByteView plain_view = plain.value().view();
    result.payload.assign(plain_view.begin(), plain_view.end());
    return result;
}

Result<std::unique_ptr<NoiseDatagramLink>> createNoiseDatagramLink(NoiseDatagramLinkOptions options) {
    if (!options.socket || options.socket->localPort() == 0) {
        options.keys.wipe();
        return makeError(ErrorCode::InvalidArgument, "datagram link requires an open UDP socket");
    }
    if (!net::isAllowedPeerCandidate(options.peer, options.allow_loopback)) {
        options.keys.wipe();
        return makeError(ErrorCode::InvalidArgument, "peer endpoint is not allowed");
    }

    Result<std::unique_ptr<net::Waker>> waker = net::Waker::create();
    if (!waker.ok()) {
        options.keys.wipe();
        return waker.error();
    }

    DatagramCipherConfig cipher_config;
    cipher_config.keys = std::move(options.keys);
    cipher_config.session_id = options.session_id;
    cipher_config.algorithm = options.algorithm;

    Result<DatagramCipher> cipher = DatagramCipher::create(std::move(cipher_config));
    if (!cipher.ok()) return cipher.error();

    auto link = std::make_unique<NoiseDatagramLinkImpl>(std::move(options.socket), waker.take(), options.peer,
                                                        cipher.take(), options.allow_peer_migration,
                                                        options.allow_loopback);
    return std::unique_ptr<NoiseDatagramLink>(std::move(link));
}

}  // namespace ithaca::ap::transport
