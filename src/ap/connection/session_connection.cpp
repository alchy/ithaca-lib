// @component ap_connection
// @purpose   Implementace relace nad datovou nohou: handler vlakna spojeni nad automatem DeviceSession, fronty dat a udalosti, zpetny tlak, log transportu.
// @depends   ap_transport
// @thread    any
#include <ithaca/ap/connection/session_connection.h>

#include <ithaca/ap/transport/websocket_link.h>

#include <algorithm>
#include <chrono>
#include <future>
#include <utility>

namespace ithaca::ap::connection {

namespace {

using events::EventId;
using events::Field;

constexpr size_t kMessageChunk = 65536;    // nejvetsi zprava WebSocketu na noze (protokol, kap. 7)
constexpr size_t kSendChunk = 256u << 10;  // po kolika bajtech se data aplikace predavaji vlaknu

control::CloseReason reasonOf(const transport::LinkClosed& closed) noexcept {
    if (closed.cause == transport::LinkCloseCause::Peer && closed.code == transport::kCloseTokenInvalid) {
        return control::CloseReason::TokenInvalid;
    }
    if (closed.cause == transport::LinkCloseCause::Peer && closed.code == transport::kClosePairTimeout) {
        return control::CloseReason::PairTimeout;
    }
    switch (closed.cause) {
        case transport::LinkCloseCause::Local:             return control::CloseReason::Local;
        case transport::LinkCloseCause::Peer:              return control::CloseReason::Peer;
        case transport::LinkCloseCause::Network:           return control::CloseReason::Network;
        case transport::LinkCloseCause::ProtocolViolation: return control::CloseReason::ProtocolViolation;
    }
    return control::CloseReason::Network;
}

template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};
template <class... Ts>
Overloaded(Ts...) -> Overloaded<Ts...>;

}  // namespace

const char* sessionConnectionEventName(const SessionConnectionEvent& event) noexcept {
    return std::visit(Overloaded{[](const LinkConnecting&) { return "link_connecting"; },
                                 [](const LinkOpened&) { return "link_opened"; },
                                 [](const LinkConnectFailed&) { return "link_connect_failed"; },
                                 [](const LinkDisconnected&) { return "link_closed"; },
                                 [](const ConnectionStopped&) { return "connection_stopped"; },
                                 [](const control::SessionEvent& inner) { return control::sessionEventName(inner); }},
                      event);
}

SessionConnection::SessionConnection(Config config) : config_(std::move(config)) {}

Result<std::unique_ptr<SessionConnection>> SessionConnection::open(Config config) {
    Result<std::string> path = transport::legPath(config.session.leg_node);
    if (!path.ok()) return path.error();
    // Konfiguraci relace overi zkusebni zalozeni - chyba se ma vratit hned, ne az z vlakna.
    control::DeviceSession::Config quiet = config.session;
    quiet.logger = nullptr;
    const Result<std::unique_ptr<control::DeviceSession>> probe = control::DeviceSession::create(quiet, transport::systemNowMs());
    if (!probe.ok()) return probe.error();
    if (config.transport.ping_interval_ms == 0) config.transport.ping_interval_ms = kLegPingIntervalMs;
    if (!config.opener) {
        if (config.relay.host.empty()) return makeError(ErrorCode::InvalidArgument, "relay address is empty");
        config.opener = transport::webSocketOpener(config.relay, path.take(), config.transport);
    }
    if (config.wrap_opener) config.opener = config.wrap_opener(config.opener);
    std::unique_ptr<SessionConnection> connection(new SessionConnection(std::move(config)));
    connection->state_.role = probe.value()->role();
    connection->state_.session_id = probe.value()->sessionId();
    connection->state_.leg_node = probe.value()->legNode();
    connection->state_.device_id = probe.value()->deviceId();
    connection->state_.peer_device_id = probe.value()->peerDeviceId();
    transport::LinkHandler& handler = *connection;   // soukroma dedicnost: prevod jen uvnitr tridy
    connection->runner_ = std::make_unique<transport::LinkRunner>(connection->config_.opener, handler, transport::ReconnectPolicy{});
    const Status started = connection->runner_->start();
    if (!started.ok()) return started;
    return connection;
}

SessionConnection::~SessionConnection() {
    close();
    runner_.reset();
}

void SessionConnection::close() {
    if (closed_.exchange(true)) {
        if (runner_ != nullptr && !runner_->isRunnerThread()) {
            std::unique_lock<std::mutex> lock(mutex_);
            changed_.wait(lock, [&] { return state_.stopped; });
        }
        return;
    }
    runner_->requestStop();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        drained_.notify_all();   // send() cekajici na misto skonci
    }
    runner_->join();
}

SessionConnection::Batch SessionConnection::wait(int timeout_ms) {
    Batch batch;
    bool  resume = false;
    {
        std::unique_lock<std::mutex> lock(mutex_);
        const auto ready = [&] { return !events_.empty() || !data_.empty() || state_.stopped || wake_requested_; };
        if (timeout_ms < 0) {
            changed_.wait(lock, ready);
        } else if (timeout_ms > 0) {
            changed_.wait_for(lock, std::chrono::milliseconds(timeout_ms), ready);
        }
        batch.events.swap(events_);
        batch.data.swap(data_);
        batch.stopped = state_.stopped;
        batch.woken = wake_requested_;
        wake_requested_ = false;
        resume = input_paused_;
        input_paused_ = false;
    }
    if (resume) runner_->wake();   // prijem byl pozastaveny zpetnym tlakem
    return batch;
}

void SessionConnection::wake() noexcept {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        wake_requested_ = true;
    }
    changed_.notify_all();
}

SessionConnection::State SessionConnection::state() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

Status SessionConnection::send(control::ByteView data) {
    while (!data.empty()) {
        const size_t size = std::min(kSendChunk, data.size());
        const Status sent = sendChunk(data.first(size));
        if (!sent.ok()) return sent;
        data = data.subspan(size);
    }
    return okStatus();
}

Status SessionConnection::sendChunk(control::ByteView chunk) {
    const auto ended = [] { return makeError(ErrorCode::Io, "session has ended"); };
    {
        std::unique_lock<std::mutex> lock(mutex_);
        if (state_.stopped || state_.session == control::DeviceSession::State::Closed) return ended();
        if (state_.session != control::DeviceSession::State::Open) {
            return makeError(ErrorCode::InvalidArgument, "session is not open yet");
        }
        // Zpetny tlak: dokud linka neodesle, co uz ma.
        drained_.wait(lock, [&] {
            return backlog_bytes_.load(std::memory_order_relaxed) <= config_.send_limit || state_.stopped || closed_.load() ||
                   state_.session == control::DeviceSession::State::Closed;
        });
        if (state_.stopped || closed_.load() || state_.session == control::DeviceSession::State::Closed) return ended();
    }
    if (runner_->isRunnerThread()) return makeError(ErrorCode::Busy, "send called from the connection thread");
    std::promise<Status> promise;
    std::future<Status>  result = promise.get_future();
    const bool posted = runner_->post([&] {
        if (session_ == nullptr) {
            promise.set_value(ended());
            return;
        }
        Status status = session_->send(chunk);
        collect();
        promise.set_value(std::move(status));
    });
    if (!posted) return ended();
    return result.get();
}

// ---- Fronty a stav (vlakno spojeni) ------------------------------------------------------------------

void SessionConnection::push(SessionConnectionEvent event) {
    std::lock_guard<std::mutex> lock(mutex_);
    events_.push_back(std::move(event));
    changed_.notify_all();
}

void SessionConnection::logEvent(EventId id, std::initializer_list<Field> fields) {
    if (config_.session.logger != nullptr) (void)events::writeEvent(*config_.session.logger, id, fields);
}

// Vybere z relace udalosti a prijata data a preda je aplikaci.
void SessionConnection::collect() {
    if (session_ == nullptr) return;
    std::vector<control::SessionEvent> events = session_->takeEvents();
    std::vector<uint8_t>               received = session_->takeReceived();
    for (const control::SessionEvent& event : events) {
        if (const auto* closed = std::get_if<control::SessionClosed>(&event)) final_reason_ = closed->reason;
        if (const auto* failed = std::get_if<control::SessionFailed>(&event)) final_reason_ = failed->transport_reason;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    for (control::SessionEvent& event : events) events_.push_back(SessionConnectionEvent(std::move(event)));
    data_.insert(data_.end(), received.begin(), received.end());
    state_.session = session_->state();
    state_.bytes_sent = session_->bytesSent();
    state_.bytes_received = session_->bytesReceived();
    if (!events.empty() || !received.empty()) changed_.notify_all();
    if (state_.session == control::DeviceSession::State::Closed) drained_.notify_all();
}

// ---- transport::LinkHandler (vlakno spojeni) ---------------------------------------------------------

void SessionConnection::linkConnecting(int attempt) {
    if (!thread_announced_) {
        thread_announced_ = true;
        if (config_.thread_hook) config_.thread_hook(true);
    }
    logEvent(EventId::LegConnecting, {Field::bytes(config_.session.session_id), Field::text(config_.session.leg_node)});
    push(LinkConnecting{attempt});
}

void SessionConnection::linkConnectFailed(int attempt, transport::ConnectFailure failure, const Error& error) {
    logEvent(EventId::LegConnectFailed, {Field::bytes(config_.session.session_id), Field::text(config_.session.leg_node),
                                         Field::text(transport::connectFailureName(failure))});
    push(LinkConnectFailed{attempt, failure, errorText(error)});
}

Status SessionConnection::linkOpened(int attempt, const std::string& description, uint64_t now_ms) {
    Result<std::unique_ptr<control::DeviceSession>> created = control::DeviceSession::create(config_.session, now_ms);
    if (!created.ok()) return created.error();
    session_ = created.take();
    token_sent_ = false;
    // Token odejde jako prvni zprava hned po navratu (takeOutput).
    logEvent(EventId::LegConnected, {Field::bytes(config_.session.session_id), Field::text(config_.session.leg_node)});
    push(LinkOpened{attempt, description});
    return okStatus();
}

void SessionConnection::linkMessage(transport::ByteView message, uint64_t now_ms) {
    if (session_ == nullptr) return;
    (void)session_->receive(message, now_ms);   // chybu relace ohlasi udalosti
    collect();
}

void SessionConnection::takeOutput(std::vector<std::vector<uint8_t>>& messages) {
    if (session_ == nullptr) return;
    collect();
    if (!token_sent_) {
        // Prvni vystup relace je token nohy: samostatna zprava presne 32 B.
        token_sent_ = true;
        messages.push_back(session_->takeOutput());
    }
    const std::vector<uint8_t> bytes = session_->takeOutput();
    for (size_t offset = 0; offset < bytes.size(); offset += kMessageChunk) {
        const size_t size = std::min(kMessageChunk, bytes.size() - offset);
        messages.emplace_back(bytes.begin() + static_cast<std::ptrdiff_t>(offset),
                              bytes.begin() + static_cast<std::ptrdiff_t>(offset + size));
    }
}

uint64_t SessionConnection::nextWakeMs() { return session_ != nullptr ? session_->nextWakeMs() : 0; }

void SessionConnection::tick(uint64_t now_ms) {
    if (session_ == nullptr) return;
    session_->tick(now_ms);
    collect();
}

bool SessionConnection::finished() { return session_ == nullptr || session_->state() == control::DeviceSession::State::Closed; }

void SessionConnection::stopRequested(uint64_t) {
    if (session_ == nullptr) return;
    session_->close();   // zaviraci ramec obalu (je-li relace otevrena)
    collect();
}

void SessionConnection::linkClosed(const transport::LinkClosed& closed, uint64_t) {
    const control::CloseReason link_reason = reasonOf(closed);
    if (session_ != nullptr) {
        if (session_->state() != control::DeviceSession::State::Closed) session_->transportClosed(link_reason);
        collect();
    }
    control::CloseReason reason = final_reason_ != control::CloseReason::None ? final_reason_ : link_reason;
    const char* name = control::closeReasonName(reason);
    if (name[0] == '\0') name = control::closeReasonName(link_reason);
    logEvent(EventId::LegClosed, {Field::bytes(config_.session.session_id), Field::text(name)});
    push(LinkDisconnected{closed.cause, closed.code, reason, closed.detail});
}

void SessionConnection::runnerStopped() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        events_.push_back(ConnectionStopped{});
        state_.stopped = true;
        state_.session = control::DeviceSession::State::Closed;
        backlog_bytes_.store(0, std::memory_order_relaxed);
        changed_.notify_all();
        drained_.notify_all();
    }
    session_.reset();
    if (thread_announced_ && config_.thread_hook) config_.thread_hook(false);
}

bool SessionConnection::acceptsInput() {
    std::lock_guard<std::mutex> lock(mutex_);
    const bool accepts = data_.size() < config_.receive_limit;
    input_paused_ = !accepts;
    return accepts;
}

void SessionConnection::outputBacklog(size_t pending_bytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    const bool was_over = backlog_bytes_.load(std::memory_order_relaxed) > config_.send_limit;
    backlog_bytes_.store(pending_bytes, std::memory_order_relaxed);
    if (was_over && pending_bytes <= config_.send_limit) drained_.notify_all();
}

}  // namespace ithaca::ap::connection
