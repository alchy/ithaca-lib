// @component ap_transport
// @purpose   Implementace klienta WebSocketu nad SecureSocket: handshake HTTP, odesilani maskovanych ramcu, prijem, ping/pong, zavirani s kody, keepalive.
// @depends   net, crypto
// @thread    any
#include <ithaca/ap/transport/websocket_link.h>

#include "secure_socket.h"

#include <ithaca/ap/transport/websocket_codec.h>
#include <ithaca/crypto/random.h>
#include <ithaca/net/socket.h>

#include <algorithm>
#include <array>
#include <deque>
#include <utility>

namespace ithaca::ap::transport {

namespace {

constexpr size_t kHeadMax = 16u << 10;
constexpr size_t kWriteChunk = 16u << 10;      // jeden zaznam TLS
constexpr int    kKeepaliveGraceMs = 15000;

class WebSocketLink final : public Link {
public:
    WebSocketLink(std::unique_ptr<SecureSocket> socket, std::unique_ptr<net::Waker> waker, const TransportOptions& options,
                  ByteView early_bytes)
        : socket_(std::move(socket)),
          waker_(std::move(waker)),
          parser_(options.max_message_size),
          ping_interval_ms_(options.ping_interval_ms),
          close_timeout_ms_(options.close_timeout_ms),
          description_(socket_->description()) {
        parser_.feed(early_bytes);
        last_received_ = SteadyClock::now();
    }

    ~WebSocketLink() override {
        if (socket_ != nullptr) socket_->shutdown();
    }

    Status send(ByteView message) override {
        if (state_ != State::Open) return makeError(ErrorCode::Io, "link is closed");
        if (message.empty()) return makeError(ErrorCode::InvalidArgument, "message is empty");
        appendFrame(WebSocketOpcode::Binary, message);
        flush();
        return okStatus();
    }

    LinkEvent poll(int timeout_ms) override {
        const bool infinite = timeout_ms < 0;
        const SteadyClock::time_point deadline = SteadyClock::now() + std::chrono::milliseconds(infinite ? 0 : timeout_ms);
        constexpr size_t kNoMark = static_cast<size_t>(-1);
        size_t backlog_mark = kNoMark;
        for (;;) {
            // Zpravy prijate pred koncem linky se vydaji drive nez jeji konec.
            if (!messages_.empty()) {
                LinkEvent event;
                event.kind = LinkEvent::Kind::Message;
                event.message = std::move(messages_.front());
                messages_.pop_front();
                return event;
            }
            if (state_ == State::Closed) return closedEvent();
            flush();
            // Kdyz se fronta k odeslani behem cekani zmensi na polovinu, vrati se rizeni volajicimu
            // (zpetny tlak odesilani se ridi podle pendingBytes()).
            if (backlog_mark == kNoMark) {
                backlog_mark = pendingBytes();
            } else if (backlog_mark > 0 && pendingBytes() <= backlog_mark / 2) {
                return LinkEvent{};
            }
            drainParser();   // i bajty, ktere prisly hned za odpovedi HTTP
            if (state_ == State::Open || state_ == State::Closing) {
                if (receiving_ && messages_.empty()) readAvailable();
            }
            if (!messages_.empty() || state_ == State::Closed) continue;
            if (!checkTimers()) continue;
            // Odpoved vznikla pri cteni (pong) musi odejit driv, nez se zacne cekat.
            if (pendingBytes() > 0 && !want_write_ && !want_read_for_write_) flush();
            if (state_ == State::Closed) continue;

            int wait_ms = infinite ? -1 : millisecondsUntil(deadline);
            if (!infinite && wait_ms == 0) return LinkEvent{};
            const int timer_ms = nextTimerMs();
            if (timer_ms >= 0 && (wait_ms < 0 || timer_ms < wait_ms)) wait_ms = timer_ms;
            // Data uz desifrovana v TLS soket neohlasi - cist se musi bez cekani.
            if (receiving_ && socket_->hasBufferedData()) continue;
            const net::WaitResult waited = socket_->wait(receiving_ || want_read_for_write_, want_write_, wait_ms, waker_.get());
            if (waited.woken) {
                waker_->reset();
                LinkEvent event;
                event.kind = LinkEvent::Kind::Woken;
                return event;
            }
            if (waited.failed) finish(LinkCloseCause::Network, kCloseAbnormal, "socket wait failed");
        }
    }

    void close(uint16_t code) override {
        if (state_ != State::Open) return;
        close_code_ = code;
        appendFrame(WebSocketOpcode::Close, webSocketClosePayload(code, ""));
        state_ = State::Closing;
        close_deadline_ = SteadyClock::now() + std::chrono::milliseconds(close_timeout_ms_);
        flush();
    }

    void wake() noexcept override { waker_->wake(); }
    void setReceiving(bool receiving) override { receiving_ = receiving; }
    size_t pendingBytes() const noexcept override { return out_.size() - out_offset_; }
    std::string description() const override { return description_; }

private:
    enum class State : uint8_t { Open, Closing, Closed };

    void appendFrame(WebSocketOpcode opcode, ByteView payload) {
        std::array<uint8_t, 4> mask{};
        // Maska musi byt nepredvidatelna (RFC 6455, 10.3); bez nahody se ramec neposle.
        if (!crypto::randomBytes(mask).ok()) {
            finish(LinkCloseCause::Network, kCloseAbnormal, "random generator failed");
            return;
        }
        if (out_offset_ > 0 && out_offset_ == out_.size()) {
            out_.clear();
            out_offset_ = 0;
        }
        appendWebSocketFrame(out_, opcode, payload, mask);
    }

    // Odesle z fronty, co soket prijme.
    void flush() {
        want_write_ = false;
        want_read_for_write_ = false;
        while (state_ != State::Closed && out_offset_ < out_.size()) {
            // Po WantRead / WantWrite chce TLS presne stejny kus znovu.
            const size_t chunk = retry_size_ != 0 ? retry_size_ : std::min(kWriteChunk, out_.size() - out_offset_);
            const crypto::TlsResult written = socket_->write(ByteView(out_.data() + out_offset_, chunk));
            if (written.status == crypto::TlsStatus::Ok) {
                out_offset_ += written.bytes;
                retry_size_ = 0;
                continue;
            }
            if (written.status == crypto::TlsStatus::WantWrite) {
                retry_size_ = chunk;
                want_write_ = true;
                return;
            }
            if (written.status == crypto::TlsStatus::WantRead) {
                retry_size_ = chunk;
                want_read_for_write_ = true;
                return;
            }
            finish(state_ == State::Closing ? LinkCloseCause::Local : LinkCloseCause::Network,
                   state_ == State::Closing ? close_code_ : kCloseAbnormal, "connection was lost while sending");
            return;
        }
        if (out_offset_ > (1u << 20)) {
            out_.erase(out_.begin(), out_.begin() + static_cast<std::ptrdiff_t>(out_offset_));
            out_offset_ = 0;
        }
    }

    // Precte ze soketu, co je k dispozici, a zpracuje ramce.
    void readAvailable() {
        std::array<uint8_t, 16384> buffer{};
        // Nejvys par zaznamu na jedno volani, aby poll() vydaval zpravy prubezne.
        for (int round = 0; round < 8 && state_ != State::Closed; ++round) {
            const crypto::TlsResult got = socket_->read(buffer);
            if (got.status == crypto::TlsStatus::Ok) {
                last_received_ = SteadyClock::now();
                ping_outstanding_ = false;
                parser_.feed(ByteView(buffer.data(), got.bytes));
                drainParser();
                continue;
            }
            if (got.status == crypto::TlsStatus::WantRead) return;
            if (got.status == crypto::TlsStatus::WantWrite) {
                want_write_ = true;
                return;
            }
            if (state_ == State::Closing) {
                finish(LinkCloseCause::Local, close_code_, "peer closed the connection without a close frame");
            } else if (got.status == crypto::TlsStatus::Closed) {
                finish(LinkCloseCause::Network, kCloseAbnormal, "connection closed without a close frame");
            } else {
                finish(LinkCloseCause::Network, kCloseAbnormal, socket_->tlsError().message);
            }
            return;
        }
    }

    void drainParser() {
        WebSocketEvent event;
        while (state_ != State::Closed && parser_.next(event)) {
            switch (event.kind) {
                case WebSocketEvent::Kind::Binary:
                    if (state_ == State::Open) messages_.push_back(std::move(event.payload));
                    break;
                case WebSocketEvent::Kind::Ping:
                    if (state_ == State::Open) appendFrame(WebSocketOpcode::Pong, event.payload);
                    break;
                case WebSocketEvent::Kind::Pong:
                    break;
                case WebSocketEvent::Kind::Close:
                    if (state_ == State::Closing) {
                        finish(LinkCloseCause::Local, close_code_, "closed");
                    } else {
                        // Zaviraci ramec se vraci se stejnym kodem (bez kodu = bez tela).
                        const std::vector<uint8_t> body = event.code == kCloseNoStatus ? std::vector<uint8_t>()
                                                                                       : webSocketClosePayload(event.code, "");
                        appendFrame(WebSocketOpcode::Close, body);
                        flush();
                        finish(LinkCloseCause::Peer, event.code, event.reason);
                    }
                    return;
                case WebSocketEvent::Kind::Violation:
                    if (state_ == State::Open) {
                        appendFrame(WebSocketOpcode::Close, webSocketClosePayload(event.code, ""));
                        flush();
                    }
                    finish(LinkCloseCause::ProtocolViolation, event.code, event.reason);
                    return;
            }
        }
    }

    // Casovace: mez zavirani a keepalive. false = linka prave skoncila.
    bool checkTimers() {
        const SteadyClock::time_point now = SteadyClock::now();
        if (state_ == State::Closing && now >= close_deadline_) {
            finish(LinkCloseCause::Local, close_code_, "peer did not answer the close frame");
            return false;
        }
        if (state_ == State::Open && ping_interval_ms_ > 0) {
            const auto silent = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_received_).count();
            if (silent >= 2LL * ping_interval_ms_ + kKeepaliveGraceMs) {
                finish(LinkCloseCause::Network, kCloseAbnormal, "keepalive timed out");
                return false;
            }
            if (silent >= ping_interval_ms_ && !ping_outstanding_) {
                appendFrame(WebSocketOpcode::Ping, {});
                ping_outstanding_ = true;
                flush();
            }
        }
        return state_ != State::Closed;
    }

    // Za kolik ms je treba se podivat na casovace; -1 = zadny nebezi.
    int nextTimerMs() const {
        if (state_ == State::Closing) return millisecondsUntil(close_deadline_);
        if (state_ == State::Open && ping_interval_ms_ > 0) {
            const SteadyClock::time_point next =
                last_received_ + std::chrono::milliseconds(ping_outstanding_ ? 2LL * ping_interval_ms_ + kKeepaliveGraceMs
                                                                             : static_cast<long long>(ping_interval_ms_));
            return std::max(1, millisecondsUntil(next));
        }
        return -1;
    }

    void finish(LinkCloseCause cause, uint16_t code, std::string detail) {
        if (state_ == State::Closed) return;
        state_ = State::Closed;
        closed_.cause = cause;
        closed_.code = code;
        closed_.detail = std::move(detail);
        socket_->shutdown();
    }

    LinkEvent closedEvent() const {
        LinkEvent event;
        event.kind = LinkEvent::Kind::Closed;
        event.closed = closed_;
        return event;
    }

    std::unique_ptr<SecureSocket> socket_;
    std::unique_ptr<net::Waker>   waker_;
    WebSocketParser               parser_;
    int                           ping_interval_ms_;
    int                           close_timeout_ms_;
    std::string                   description_;
    State                         state_ = State::Open;
    LinkClosed                    closed_;
    uint16_t                      close_code_ = kCloseNormal;
    SteadyClock::time_point       close_deadline_{};
    SteadyClock::time_point       last_received_{};
    bool                          ping_outstanding_ = false;
    bool                          receiving_ = true;
    bool                          want_write_ = false;            // zapis ceka, az soket prijme
    bool                          want_read_for_write_ = false;   // TLS pri zapisu potrebuje cist
    std::vector<uint8_t>          out_;
    size_t                        out_offset_ = 0;
    size_t                        retry_size_ = 0;
    std::deque<std::vector<uint8_t>> messages_;
};

LinkOpenResult failed(ConnectFailure failure, Error error) {
    LinkOpenResult result;
    result.failure = failure;
    result.error = std::move(error);
    return result;
}

}  // namespace

LinkOpenResult openWebSocketLink(const RelayAddress& relay, std::string_view path, const TransportOptions& options,
                                 net::Waker* cancel) {
    const SteadyClock::time_point deadline = SteadyClock::now() + std::chrono::milliseconds(std::max(options.open_timeout_ms, 1));
    Result<std::unique_ptr<net::Waker>> waker = net::Waker::create();
    if (!waker.ok()) return failed(ConnectFailure::Tcp, waker.error());

    SecureSocket::OpenResult opened = SecureSocket::open(relay, options, deadline, cancel);
    if (opened.socket == nullptr) return failed(opened.failure, opened.error);
    SecureSocket& socket = *opened.socket;

    std::array<uint8_t, 16> nonce{};
    const Status random = crypto::randomBytes(nonce);
    if (!random.ok()) return failed(ConnectFailure::WebSocket, random);
    const std::string key = webSocketKey(nonce);
    const std::string request = webSocketRequest(relay.hostHeader(), path, key, userAgentOf(options));
    if (request.empty()) return failed(ConnectFailure::WebSocket, makeError(ErrorCode::InvalidArgument, "HTTP User-Agent contains control characters"));
    const auto transportFailure = [](const Error& error) {
        return error.code == ErrorCode::Timeout || error.code == ErrorCode::Cancelled ? ConnectFailure::Timeout : ConnectFailure::WebSocket;
    };
    const Status sent = socket.writeAll(ByteView(reinterpret_cast<const uint8_t*>(request.data()), request.size()), deadline, cancel);
    if (!sent.ok()) return failed(transportFailure(sent), sent);

    std::string               raw;
    std::array<uint8_t, 2048> chunk{};
    size_t                    head_end = std::string::npos;
    while (head_end == std::string::npos) {
        if (raw.size() > kHeadMax) return failed(ConnectFailure::WebSocket, makeError(ErrorCode::Format, "HTTP response header is too long"));
        const Result<size_t> got = socket.readSome(chunk, deadline, cancel);
        if (!got.ok()) return failed(transportFailure(got.error()), got.error());
        if (got.value() == 0) {
            return failed(ConnectFailure::WebSocket, makeError(ErrorCode::Format, "connection closed before the HTTP response"));
        }
        raw.append(reinterpret_cast<const char*>(chunk.data()), got.value());
        head_end = raw.find("\r\n\r\n");
    }
    const Result<HttpHead> head = parseHttpHead(std::string_view(raw).substr(0, head_end));
    if (!head.ok()) return failed(ConnectFailure::WebSocket, head.error());
    const Status checked = checkWebSocketResponse(head.value(), key);
    if (!checked.ok()) {
        if (socket.proxy().empty()) return failed(ConnectFailure::WebSocket, checked);
        return failed(ConnectFailure::WebSocket, makeError(checked.code, checked.message + " (the connection goes through the proxy " + socket.proxy() + ")"));
    }

    // Bajty za hlavickou uz jsou ramce WebSocketu.
    const std::string_view early = std::string_view(raw).substr(head_end + 4);
    LinkOpenResult result;
    result.link = std::make_unique<WebSocketLink>(std::move(opened.socket), waker.take(), options,
                                                  ByteView(reinterpret_cast<const uint8_t*>(early.data()), early.size()));
    return result;
}

LinkOpener webSocketOpener(RelayAddress relay, std::string path, TransportOptions options) {
    return [relay = std::move(relay), path = std::move(path), options = std::move(options)](net::Waker* cancel) {
        return openWebSocketLink(relay, path, options, cancel);
    };
}

}  // namespace ithaca::ap::transport
