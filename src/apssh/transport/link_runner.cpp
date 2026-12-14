// @component apssh_transport
// @purpose   Implementace vlakna spojeni: smycka nad linkou a handlerem, fronta uloh, opakovani pokusu s rostouci prodlevou.
// @depends   net, crypto
// @thread    any
#include <ithaca/apssh/transport/link_runner.h>

#include <ithaca/crypto/random.h>
#include <ithaca/net/socket.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <system_error>
#include <utility>

namespace ithaca::apssh::transport {

namespace {

constexpr int kIdlePollMs = 30000;   // bez casovace automatu se smycka stejne obcas probudi

// Nahodne cislo 0 .. 1 pro odchylku prodlevy (neni tajemstvi; kdyz generator selze, bez odchylky).
double randomUnit() noexcept {
    std::array<uint8_t, 4> bytes{};
    if (!crypto::randomBytes(bytes).ok()) return 0.5;
    const uint32_t value = (uint32_t{bytes[0]} << 24) | (uint32_t{bytes[1]} << 16) | (uint32_t{bytes[2]} << 8) | bytes[3];
    return static_cast<double>(value) / 4294967295.0;
}

}  // namespace

uint64_t systemNowMs() noexcept {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count());
}

LinkRunner::LinkRunner(LinkOpener opener, LinkHandler& handler, ReconnectPolicy policy)
    : opener_(std::move(opener)), handler_(handler), policy_(policy) {}

LinkRunner::~LinkRunner() {
    requestStop();
    join();
}

Status LinkRunner::start() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (started_) return makeError(ErrorCode::Busy, "link runner was already started");
    if (!opener_) return makeError(ErrorCode::InvalidArgument, "link runner needs an opener");
    Result<std::unique_ptr<net::Waker>> waker = net::Waker::create();
    if (!waker.ok()) return waker.error();
    cancel_ = waker.take();
    accepting_ = true;
    try {
        thread_ = std::thread([this] { run(); });
    } catch (const std::system_error&) {
        accepting_ = false;
        return makeError(ErrorCode::Io, "cannot start the connection thread");
    }
    started_ = true;
    return okStatus();
}

bool LinkRunner::post(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!accepting_) return false;
        tasks_.push_back(std::move(task));
        if (link_ != nullptr) link_->wake();
    }
    if (waiting_.load() && cancel_ != nullptr) cancel_->wake();
    return true;
}

void LinkRunner::wake() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (link_ != nullptr) link_->wake();
}

void LinkRunner::requestStop() noexcept {
    stop_requested_.store(true);
    std::lock_guard<std::mutex> lock(mutex_);
    if (cancel_ != nullptr) cancel_->wake();
    if (link_ != nullptr) link_->wake();
}

void LinkRunner::join() {
    if (thread_.joinable() && !isRunnerThread()) thread_.join();
}

void LinkRunner::reconnectNow() noexcept {
    reconnect_now_.store(true);
    std::lock_guard<std::mutex> lock(mutex_);
    if (cancel_ != nullptr) cancel_->wake();
}

bool LinkRunner::isRunnerThread() const noexcept { return std::this_thread::get_id() == thread_.get_id(); }

void LinkRunner::runTasks() {
    std::vector<std::function<void()>> tasks;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks.swap(tasks_);
    }
    for (std::function<void()>& task : tasks) task();
}

// Ceka na dalsi pokus; vraci false, kdyz ma runner skoncit.
bool LinkRunner::waitForRetry(int delay_ms) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(delay_ms);
    waiting_.store(true);
    for (;;) {
        runTasks();
        if (stop_requested_.load() || reconnect_now_.load()) break;
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
        if (left <= 0) break;
        (void)cancel_->wait(static_cast<int>(left));
    }
    waiting_.store(false);
    return !stop_requested_.load();
}

void LinkRunner::run() {
    int failures = 0;   // pokusy v rade od posledniho navazaneho spojeni
    while (!stop_requested_.load()) {
        runTasks();
        const int attempt = failures + 1;
        reconnect_now_.store(false);
        handler_.linkConnecting(attempt);
        LinkOpenResult opened = opener_(cancel_.get());
        cancel_->reset();
        if (stop_requested_.load()) break;   // linka (je-li) se zavre zanikem
        bool established = false;
        if (opened.link == nullptr) {
            if (reconnect_now_.load()) continue;   // pokus ukoncila zadost o novy pokus
            handler_.linkConnectFailed(attempt, opened.failure, opened.error);
        } else {
            serve(*opened.link, attempt);
            opened.link.reset();
            established = handler_.wasEstablished();
            if (!handler_.wantsReconnect()) break;
        }
        if (!policy_.enabled || stop_requested_.load()) break;
        failures = established ? 1 : failures + 1;
        // Zaklad 1, 2, 4 ... nejvys max; skutecna prodleva s nahodnou odchylkou.
        long long base = policy_.first_delay_ms;
        for (int step = 1; step < failures && base < policy_.max_delay_ms; ++step) base *= 2;
        base = std::min<long long>(base, policy_.max_delay_ms);
        const double factor = 1.0 + policy_.jitter * (2.0 * randomUnit() - 1.0);
        const int delay = std::max(1, static_cast<int>(static_cast<double>(base) * factor));
        handler_.retryScheduled(failures + 1, static_cast<int>(base), delay);
        if (!waitForRetry(delay)) break;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        accepting_ = false;
    }
    runTasks();   // ulohy, ktere stihly prijit, dobehnou (uvidi zavrene spojeni)
    handler_.runnerStopped();
}

void LinkRunner::serve(Link& link, int attempt) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        link_ = &link;
    }
    bool closing = false;
    bool stop_delivered = false;
    if (!handler_.linkOpened(attempt, link.description(), systemNowMs()).ok()) {
        link.close(kCloseNormal);
        closing = true;
    }
    std::vector<std::vector<uint8_t>> output;
    for (;;) {
        runTasks();
        int timeout_ms = kIdlePollMs;
        if (!closing) {
            uint64_t now = systemNowMs();
            uint64_t wake = handler_.nextWakeMs();
            if (wake != 0 && wake <= now) handler_.tick(now);
            if (stop_requested_.load() && !stop_delivered) {
                handler_.stopRequested(now);
                stop_delivered = true;
            }
            output.clear();
            handler_.takeOutput(output);
            for (const std::vector<uint8_t>& message : output) (void)link.send(message);   // konec linky ohlasi poll()
            if (stop_delivered || handler_.finished()) {
                link.close(kCloseNormal);
                closing = true;
            } else {
                now = systemNowMs();
                wake = handler_.nextWakeMs();
                if (wake != 0) timeout_ms = static_cast<int>(std::clamp<uint64_t>(wake > now ? wake - now : 0, 1, kIdlePollMs));
            }
        }
        handler_.outputBacklog(link.pendingBytes());
        link.setReceiving(closing || handler_.acceptsInput());
        LinkEvent event = link.poll(timeout_ms);
        if (event.kind == LinkEvent::Kind::Message) {
            if (!closing) handler_.linkMessage(event.message, systemNowMs());
        } else if (event.kind == LinkEvent::Kind::Closed) {
            handler_.outputBacklog(0);
            handler_.linkClosed(event.closed, systemNowMs());
            break;
        }
    }
    std::lock_guard<std::mutex> lock(mutex_);
    link_ = nullptr;
}

}  // namespace ithaca::apssh::transport
