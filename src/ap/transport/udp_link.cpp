// @component ap_transport
// @purpose   Implementace linky po UDP: hledani cesty, obal datagramu, smycka KCP, zpetny tlak, udrzovani a zavreni.
// @depends   core, crypto, net
// @thread    any
#include <ithaca/ap/transport/udp_link.h>

#include <ithaca/core/result.h>
#include <ithaca/crypto/hash.h>
#include <ithaca/crypto/secret_bytes.h>
#include <ithaca/net/socket.h>

#include <ikcp.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <deque>
#include <string>

namespace ithaca::ap::transport {

namespace {

using Clock = std::chrono::steady_clock;

constexpr size_t   kTag = 16;
constexpr size_t   kSeq = 8;
constexpr size_t   kHeader = kTag + kSeq + 1;
constexpr int      kSegmentMtu = 1200 - 25;      // segment KCP; datagram i se znackou, poradim a typem ma nejvys 1200 B
constexpr uint32_t kConversation = 1;            // kazda linka ma vlastni klice i soket
constexpr int      kWindow = 1024;
constexpr size_t   kSendPiece = 32u << 10;       // KCP bere najednou mene nez 128 segmentu
constexpr int      kCloseFlushMs = 3000;
constexpr uint8_t  kData = 1;
constexpr uint8_t  kPing = 2;
constexpr uint8_t  kClose = 3;
constexpr uint8_t  kProbe = 4;
constexpr uint8_t  kProbeAck = 5;
constexpr uint8_t  kNominate = 6;
constexpr uint8_t  kNominateAck = 7;

class UdpLinkImpl final : public UdpLink {
public:
    UdpLinkImpl(UdpLinkOptions options, std::unique_ptr<net::Waker> waker) : options_(std::move(options)), waker_(std::move(waker)) {
        start_ = Clock::now();
        kcp_ = ikcp_create(kConversation, this);
        if (kcp_ != nullptr) {
            ikcp_setoutput(kcp_, &UdpLinkImpl::output);
            ikcp_setmtu(kcp_, kSegmentMtu);
            ikcp_wndsize(kcp_, kWindow, kWindow);
            ikcp_nodelay(kcp_, 1, 10, 2, 0);   // rychle opakovani, rizeni zahlceni zapnute
            kcp_->ssthresh = kWindow;          // KCP zacina s prahem 2: bez toho by okno rostlo jen o segment za RTT
            kcp_->stream = 1;                  // proud bajtu, hranice zprav protokol nepotrebuje
        }
        last_heard_ = last_sent_ = now();
        drop_ = options_.drop_first_message;
    }

    ~UdpLinkImpl() override {
        if (kcp_ != nullptr) {
            ikcp_release(kcp_);
            kcp_ = nullptr;
        }
        crypto::secureZero(send_key_.data(), send_key_.size());
        crypto::secureZero(receive_key_.data(), receive_key_.size());
        crypto::secureZero(options_.key.data(), options_.key.size());
    }

    bool          hasKcp() const noexcept { return kcp_ != nullptr; }
    bool          ready() const noexcept override { return ready_; }
    net::Endpoint peer() const noexcept override { return peer_; }
    void          dropNextMessage() noexcept override { drop_ = true; }

    bool derive() {
        static constexpr std::array<uint8_t, 32> kZeroKey{};
        if (crypto::constantTimeEqual(options_.key, kZeroKey)) {
            crypto::secureZero(options_.key.data(), options_.key.size());
            return false;
        }
        const auto one = [&](uint8_t direction, crypto::Sha256Digest& out) {
            const std::array<uint8_t, 9> label = {'a', 'p', '-', 'u', 'd', 'p', '-', '1', direction};
            Result<crypto::Sha256Digest> digest = crypto::hmacSha256(options_.key, label);
            if (!digest.ok()) return false;
            out = digest.value();
            crypto::secureZero(digest.value().data(), digest.value().size());
            return true;
        };
        const bool ok = one(options_.initiator ? 'i' : 'r', send_key_) && one(options_.initiator ? 'r' : 'i', receive_key_);
        crypto::secureZero(options_.key.data(), options_.key.size());
        return ok;
    }

    Status send(ByteView message) override {
        if (message.empty()) return makeError(ErrorCode::InvalidArgument, "empty message");
        if (closing_ || closed_ || kcp_ == nullptr) return makeError(ErrorCode::Io, "the link is closed");
        if (drop_) {
            drop_ = false;
            return okStatus();
        }
        for (size_t at = 0; at < message.size(); at += kSendPiece) {
            const size_t size = std::min(kSendPiece, message.size() - at);
            if (ikcp_send(kcp_, reinterpret_cast<const char*>(message.data() + at), static_cast<int>(size)) < 0)
                return makeError(ErrorCode::Io, "cannot queue data for the direct path");
        }
        ikcp_update(kcp_, now());
        ikcp_flush(kcp_);
        return okStatus();
    }

    LinkEvent poll(int timeout_ms) override {
        const auto deadline = Clock::now() + std::chrono::milliseconds(timeout_ms < 0 ? 0 : timeout_ms);
        const size_t backlog_before = pendingBytes();
        for (;;) {
            LinkEvent event;
            if (closed_ || kcp_ == nullptr) {
                event.kind = LinkEvent::Kind::Closed;
                event.closed = result_;
                return event;
            }
            const uint32_t time = now();
            probe(time);
            const bool was_ready = ready_;
            ikcp_update(kcp_, time);
            if (receiving_ && deliver(event)) return event;
            if (closing_ && (ikcp_waitsnd(kcp_) == 0 || time - closing_since_ > kCloseFlushMs)) {
                for (int i = 0; i < 3; ++i) sendClose(close_code_);
                finish(LinkCloseCause::Local, close_code_, "closed");
                continue;
            }
            // Zavreni protejskem az po vydani vsech dat, ktera prisla pred nim.
            if (peer_closed_ && ikcp_peeksize(kcp_) < 0) {
                finish(LinkCloseCause::Peer, peer_code_, "closed by the peer");
                continue;
            }
            if (ikcp_waitsnd(kcp_) > 0 && kcp_->rmt_wnd == 0) {
                if (!zero_wnd_stalled_ || kcp_->snd_una != zero_wnd_una_) {
                    zero_wnd_stalled_ = true;
                    zero_wnd_since_ = time;
                    zero_wnd_una_ = kcp_->snd_una;
                }
            } else {
                zero_wnd_stalled_ = false;
            }
            const bool zero_wnd_dead =
                zero_wnd_stalled_ && (time - zero_wnd_since_ > static_cast<uint32_t>(options_.dead_after_ms));
            if (!peer_closed_ && (time - last_heard_ > static_cast<uint32_t>(options_.dead_after_ms) || zero_wnd_dead ||
                                  kcp_->state == static_cast<IUINT32>(-1))) {
                finish(LinkCloseCause::Network, kCloseAbnormal,
                       zero_wnd_dead ? "the direct path stalled on zero receive window"
                                     : "the direct path stopped answering");
                continue;
            }
            if (time - last_sent_ >= static_cast<uint32_t>(options_.ping_interval_ms)) transmit(kPing, {});
            if (backlog_before > 0 && pendingBytes() < backlog_before) return event;   // uvolnilo se misto k odeslani

            int wait = static_cast<int>(ikcp_check(kcp_, time) - time);
            wait = std::clamp(wait, 1, ready_ ? 100 : options_.probe_interval_ms);
            if (timeout_ms >= 0) {
                const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count();
                if (left <= 0) wait = 0;
                else wait = static_cast<int>(std::min<long long>(wait, left));
            }
            std::array<uint8_t, 2048> buffer{};
            net::Endpoint             from;
            bool                      woken = false;
            int                       got = options_.socket->receiveDatagram(buffer, from, wait, waker_.get(), &woken);
            if (got < 0) {
                finish(LinkCloseCause::Network, kCloseAbnormal, "the direct path UDP socket failed");
                continue;
            }
            // Vybrat vse, co uz ceka (potvrzeni KCP pak odejdou najednou).
            for (int count = 0; got > 0 && count < 256; ++count) {
                accept(std::span<const uint8_t>(buffer).first(static_cast<size_t>(got)), from);
                got = options_.socket->receiveDatagram(buffer, from, 0, nullptr, nullptr);
            }
            ikcp_flush(kcp_);
            if (!was_ready && ready_) return event;   // volajici se to dozvi hned
            if (woken) {
                event.kind = LinkEvent::Kind::Woken;
                return event;
            }
            if (timeout_ms >= 0 && Clock::now() >= deadline) {
                if (receiving_ && deliver(event)) return event;
                if (!closed_) return event;
            }
        }
    }

    void close(uint16_t code) override {
        if (closing_ || closed_) return;
        closing_ = true;
        close_code_ = code;
        closing_since_ = now();
        if (kcp_ != nullptr) ikcp_flush(kcp_);
    }

    void wake() noexcept override { waker_->wake(); }
    void setReceiving(bool receiving) override { receiving_ = receiving; }
    size_t pendingBytes() const noexcept override {
        return kcp_ != nullptr ? static_cast<size_t>(ikcp_waitsnd(kcp_)) * kcp_->mss : 0;
    }
    std::string description() const override { return peer_.port != 0 ? "direct " + peer_.text() : std::string("direct"); }

private:
    uint32_t now() const {
        return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start_).count()) + 1;
    }

    static int output(const char* data, int size, ikcpcb*, void* user) {
        static_cast<UdpLinkImpl*>(user)->transmit(kData, {reinterpret_cast<const uint8_t*>(data), static_cast<size_t>(size)});
        return 0;
    }

    void transmit(uint8_t type, ByteView body) {
        if (peer_.port == 0) return;   // cesta jeste neni vybrana (KCP to posle znovu)
        sendPacket(type, body, peer_);
    }

    void sendPacket(uint8_t type, ByteView body, const net::Endpoint& to) {
        std::array<uint8_t, kHeader + 1500> packet{};
        if (body.size() > packet.size() - kHeader) return;
        if (send_seq_ == UINT64_MAX) return;
        const uint64_t seq = ++send_seq_;
        for (size_t i = 0; i < kSeq; ++i) packet[kTag + i] = static_cast<uint8_t>(seq >> (56 - 8 * i));
        packet[kTag + kSeq] = type;
        if (!body.empty()) std::memcpy(packet.data() + kHeader, body.data(), body.size());
        const Result<crypto::Sha256Digest> tag =
            crypto::hmacSha256(send_key_, std::span<const uint8_t>(packet).subspan(kTag, kSeq + 1 + body.size()));
        if (!tag.ok()) return;
        std::memcpy(packet.data(), tag.value().data(), kTag);
        options_.socket->sendDatagram(to, std::span<const uint8_t>(packet).first(kHeader + body.size()));
        last_sent_ = now();
    }

    void sendClose(uint16_t code) {
        const std::array<uint8_t, 2> body = {static_cast<uint8_t>(code >> 8), static_cast<uint8_t>(code)};
        transmit(kClose, body);
    }

    // Posuvne okno 64 paketu proti prehrani; prijima jen nevidena sekvencni cisla >= 1.
    bool acceptSequence(uint64_t seq) noexcept {
        if (seq == 0) return false;
        if (!replay_initialized_) {
            replay_initialized_ = true;
            replay_max_ = seq;
            replay_window_ = 1;
            return true;
        }
        if (seq > replay_max_) {
            const uint64_t shift = seq - replay_max_;
            replay_window_ = shift >= 64 ? uint64_t{1} : ((replay_window_ << shift) | uint64_t{1});
            replay_max_ = seq;
            return true;
        }
        const uint64_t diff = replay_max_ - seq;
        if (diff >= 64) return false;
        const uint64_t bit = uint64_t{1} << diff;
        if ((replay_window_ & bit) != 0) return false;
        replay_window_ |= bit;
        return true;
    }

    void accept(std::span<const uint8_t> packet, const net::Endpoint& from) {
        if (packet.size() < kHeader) return;
        const Result<crypto::Sha256Digest> tag = crypto::hmacSha256(receive_key_, packet.subspan(kTag));
        if (!tag.ok()) return;
        if (!crypto::constantTimeEqual(ByteView(tag.value().data(), kTag), packet.first(kTag))) return;
        const uint8_t type = packet[kTag + kSeq];
        if (ready_ && !(from == peer_)) return;
        uint64_t seq = 0;
        for (size_t i = 0; i < kSeq; ++i) seq = (seq << 8) | packet[kTag + i];
        if (!acceptSequence(seq)) return;
        const std::span<const uint8_t> body = packet.subspan(kHeader);
        if (type == kData) {
            constexpr size_t kKcpMinHeader = 24;
            if (kcp_ == nullptr || body.size() < kKcpMinHeader) {
                ++dropped_kcp_packets_;
                return;
            }
            const int rc = ikcp_input(kcp_, reinterpret_cast<const char*>(body.data()), static_cast<long>(body.size()));
            if (rc < 0) {
                ++dropped_kcp_packets_;
                return;
            }
            last_heard_ = now();
            (void)path(type, from);
            return;
        }
        last_heard_ = now();
        if (path(type, from)) return;
        if (type == kClose && body.size() == 2) {
            peer_closed_ = true;
            peer_code_ = static_cast<uint16_t>((body[0] << 8) | body[1]);
        }
    }

    // Zpravy hledani cesty. true = datagram je vyrizeny.
    bool path(uint8_t type, const net::Endpoint& from) {
        if (type == kProbe) {
            sendPacket(kProbeAck, {}, from);
            return true;
        }
        if (type == kProbeAck) {
            if (options_.initiator && peer_.port == 0) {
                peer_ = from;
                sendPacket(kNominate, {}, peer_);
            }
            return true;
        }
        if (type == kNominate) {
            if (options_.initiator) return true;
            if (peer_.port == 0) peer_ = from;
            if (from == peer_) {
                ready_ = true;
                sendPacket(kNominateAck, {}, peer_);
            }
            return true;
        }
        // Cokoli dalsiho od vybrane adresy potvrzuje, ze protejsek volbu zna.
        if (options_.initiator && peer_.port != 0 && from == peer_) ready_ = true;
        return type == kNominateAck;
    }

    void probe(uint32_t time) {
        if (ready_ || time - last_probe_ < static_cast<uint32_t>(options_.probe_interval_ms)) return;
        last_probe_ = time;
        if (options_.initiator && peer_.port != 0) {
            sendPacket(kNominate, {}, peer_);
            return;
        }
        if (peer_.port != 0) return;
        for (size_t i = 0; i < options_.candidates.size() && i < net::kPunchCandidateMax; ++i) {
            if (!net::isAllowedPeerCandidate(options_.candidates[i], options_.allow_loopback)) continue;
            sendPacket(kProbe, {}, options_.candidates[i]);
        }
    }

    bool deliver(LinkEvent& event) {
        const int size = ikcp_peeksize(kcp_);
        if (size <= 0) return false;
        event.message.resize(static_cast<size_t>(size));
        const int got = ikcp_recv(kcp_, reinterpret_cast<char*>(event.message.data()), size);
        if (got <= 0) return false;
        event.message.resize(static_cast<size_t>(got));
        event.kind = LinkEvent::Kind::Message;
        return true;
    }

    void finish(LinkCloseCause cause, uint16_t code, const char* detail) {
        closed_ = true;
        result_.cause = cause;
        result_.code = code;
        result_.detail = detail;
    }

    UdpLinkOptions              options_;
    std::unique_ptr<net::Waker> waker_;
    ikcpcb*                     kcp_ = nullptr;
    Clock::time_point           start_;
    crypto::Sha256Digest        send_key_{};
    crypto::Sha256Digest        receive_key_{};
    uint64_t                    send_seq_ = 0;
    bool                        replay_initialized_ = false;
    uint64_t                    replay_max_ = 0;
    uint64_t                    replay_window_ = 0;
    uint32_t                    last_heard_ = 0;
    uint32_t                    last_sent_ = 0;
    uint32_t                    closing_since_ = 0;
    uint32_t                    last_probe_ = 0;
    bool                        zero_wnd_stalled_ = false;
    uint32_t                    zero_wnd_since_ = 0;
    uint32_t                    zero_wnd_una_ = 0;
    net::Endpoint               peer_{};
    bool                        ready_ = false;
    uint16_t                    close_code_ = kCloseNormal;
    uint16_t                    peer_code_ = kCloseNoStatus;
    bool                        drop_ = false;
    bool                        receiving_ = true;
    bool                        closing_ = false;
    bool                        peer_closed_ = false;
    bool                        closed_ = false;
    uint64_t                    dropped_kcp_packets_ = 0;
    LinkClosed                  result_;
};

}  // namespace

Result<std::unique_ptr<UdpLink>> createUdpLink(UdpLinkOptions options) {
    if (!options.socket || options.candidates.empty()) return makeError(ErrorCode::InvalidArgument, "no direct path");
    static constexpr std::array<uint8_t, 32> kZeroKey{};
    if (crypto::constantTimeEqual(options.key, kZeroKey)) {
        return makeError(ErrorCode::InvalidArgument, "direct path key must not be all-zero");
    }
    Result<std::unique_ptr<net::Waker>> waker = net::Waker::create();
    if (!waker.ok()) return waker.error();
    auto link = std::make_unique<UdpLinkImpl>(std::move(options), waker.take());
    if (!link->hasKcp()) return makeError(ErrorCode::Internal, "cannot allocate KCP control block");
    if (!link->derive()) return makeError(ErrorCode::Internal, "cannot derive the keys of the direct path");
    return std::unique_ptr<UdpLink>(std::move(link));
}

}  // namespace ithaca::ap::transport
