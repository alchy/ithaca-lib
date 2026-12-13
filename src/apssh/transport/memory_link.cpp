// @component apssh_transport
// @purpose   Implementace trubky v pameti: dve fronty zprav pod jednim zamkem, cekani na podminkove promenne.
// @depends   -
// @thread    any
#include <ithaca/apssh/transport/memory_link.h>

#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <optional>
#include <vector>

namespace ithaca::apssh::transport {

namespace {

// Stav sdileny obema konci.
struct Pipe {
    struct End {
        std::deque<std::vector<uint8_t>> inbox;
        std::optional<LinkClosed>        closed;   // konec linky z pohledu tohoto konce
        bool                             woken = false;
        bool                             receiving = true;
        std::condition_variable          changed;
    };
    std::mutex mutex;
    End        ends[2];
};

class MemoryLink final : public Link {
public:
    MemoryLink(std::shared_ptr<Pipe> pipe, int side) : pipe_(std::move(pipe)), side_(side) {}

    ~MemoryLink() override {
        // Zanik bez close() = spadle spojeni.
        std::lock_guard<std::mutex> lock(pipe_->mutex);
        Pipe::End& peer = pipe_->ends[1 - side_];
        if (!peer.closed.has_value()) peer.closed = LinkClosed{LinkCloseCause::Network, kCloseAbnormal, "peer end was destroyed"};
        peer.changed.notify_all();
    }

    Status send(ByteView message) override {
        if (message.empty()) return makeError(ErrorCode::InvalidArgument, "message is empty");
        std::lock_guard<std::mutex> lock(pipe_->mutex);
        if (pipe_->ends[side_].closed.has_value()) return makeError(ErrorCode::Io, "link is closed");
        Pipe::End& peer = pipe_->ends[1 - side_];
        peer.inbox.emplace_back(message.begin(), message.end());
        peer.changed.notify_all();
        return okStatus();
    }

    LinkEvent poll(int timeout_ms) override {
        std::unique_lock<std::mutex> lock(pipe_->mutex);
        Pipe::End& self = pipe_->ends[side_];
        const auto ready = [&] {
            return self.woken || (self.receiving && !self.inbox.empty()) || (self.closed.has_value() && self.inbox.empty());
        };
        if (timeout_ms < 0) {
            self.changed.wait(lock, ready);
        } else {
            self.changed.wait_for(lock, std::chrono::milliseconds(timeout_ms), ready);
        }
        LinkEvent event;
        if (self.receiving && !self.inbox.empty()) {
            event.kind = LinkEvent::Kind::Message;
            event.message = std::move(self.inbox.front());
            self.inbox.pop_front();
        } else if (self.closed.has_value() && self.inbox.empty()) {
            event.kind = LinkEvent::Kind::Closed;
            event.closed = *self.closed;
        } else if (self.woken) {
            self.woken = false;
            event.kind = LinkEvent::Kind::Woken;
        }
        return event;
    }

    void close(uint16_t code) override {
        std::lock_guard<std::mutex> lock(pipe_->mutex);
        Pipe::End& self = pipe_->ends[side_];
        Pipe::End& peer = pipe_->ends[1 - side_];
        if (self.closed.has_value()) return;
        self.closed = LinkClosed{LinkCloseCause::Local, code, "closed"};
        self.inbox.clear();
        if (!peer.closed.has_value()) peer.closed = LinkClosed{LinkCloseCause::Peer, code, ""};
        self.changed.notify_all();
        peer.changed.notify_all();
    }

    void wake() noexcept override {
        std::lock_guard<std::mutex> lock(pipe_->mutex);
        pipe_->ends[side_].woken = true;
        pipe_->ends[side_].changed.notify_all();
    }

    void setReceiving(bool receiving) override {
        std::lock_guard<std::mutex> lock(pipe_->mutex);
        pipe_->ends[side_].receiving = receiving;
    }

    size_t pendingBytes() const noexcept override { return 0; }
    std::string description() const override { return "memory"; }

private:
    std::shared_ptr<Pipe> pipe_;
    int                   side_;
};

}  // namespace

std::pair<std::unique_ptr<Link>, std::unique_ptr<Link>> createMemoryLinkPair() {
    auto pipe = std::make_shared<Pipe>();
    return {std::make_unique<MemoryLink>(pipe, 0), std::make_unique<MemoryLink>(pipe, 1)};
}

}  // namespace ithaca::apssh::transport
