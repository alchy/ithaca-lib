// @component ap_transport
// @purpose   Implementace vlakna spojeni: smycka nad linkou a handlerem, fronta uloh, opakovani pokusu s rostouci prodlevou.
// @depends   net, crypto
// @thread    any
#include <ithaca/ap/transport/link_runner.h>

#include <ithaca/crypto/random.h>
#include <ithaca/net/socket.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <system_error>
#include <utility>

namespace ithaca::ap::transport {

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

const char* relayRoleName(RelayRole role) noexcept {
    return role == RelayRole::Secondary ? "secondary" : "primary";
}

RelayFailover::RelayFailover(RelayEndpoint primary, std::optional<RelayEndpoint> secondary, RelayFailoverPolicy policy)
    : primary_(std::move(primary)), secondary_(std::move(secondary)), policy_(policy) {}

const RelayEndpoint& RelayFailover::activeEndpoint() const noexcept {
    if (active_ == RelayRole::Secondary && secondary_.has_value()) return *secondary_;
    return primary_;
}

void RelayFailover::onConnectSuccess(uint64_t now_ms) noexcept {
    if (active_ == RelayRole::Primary) {
        consecutive_primary_failures_ = 0;
        secondary_since_ms_ = 0;
    } else if (secondary_since_ms_ == 0) {
        secondary_since_ms_ = now_ms;
    }
}

void RelayFailover::onConnectFailure(uint64_t now_ms) noexcept {
    if (!secondary_.has_value()) {
        ++consecutive_primary_failures_;
        return;
    }
    const int threshold = std::max(1, policy_.failover_after_failures);
    if (active_ == RelayRole::Primary) {
        ++consecutive_primary_failures_;
        if (consecutive_primary_failures_ >= threshold) {
            active_ = RelayRole::Secondary;
            secondary_since_ms_ = now_ms;
        }
    } else {
        // Sekundar selhal: zkusit navrat na primarni uzel, pokud primar nebyl zneplatnen neshodou pinu.
        if (!primary_untrusted_) {
            active_ = RelayRole::Primary;
            consecutive_primary_failures_ = 0;
            secondary_since_ms_ = 0;
        }
    }
}

void RelayFailover::markPrimaryUntrusted(uint64_t now_ms) noexcept {
    primary_untrusted_ = true;
    consecutive_primary_failures_ = std::max(1, policy_.failover_after_failures);
    if (secondary_.has_value()) {
        active_ = RelayRole::Secondary;
        if (secondary_since_ms_ == 0) secondary_since_ms_ = now_ms;
    }
}

bool RelayFailover::shouldProbePrimary(uint64_t now_ms) const noexcept {
    if (primary_untrusted_ || active_ != RelayRole::Secondary || !secondary_.has_value() || policy_.primary_probe_ms == 0 ||
        secondary_since_ms_ == 0) {
        return false;
    }
    return now_ms >= secondary_since_ms_ && (now_ms - secondary_since_ms_) >= policy_.primary_probe_ms;
}

uint64_t RelayFailover::nextPrimaryProbeMs() const noexcept {
    if (primary_untrusted_ || active_ != RelayRole::Secondary || !secondary_.has_value() || policy_.primary_probe_ms == 0 ||
        secondary_since_ms_ == 0) {
        return 0;
    }
    return secondary_since_ms_ + policy_.primary_probe_ms;
}

void RelayFailover::beginPrimaryProbe() noexcept {
    if (!secondary_.has_value() || primary_untrusted_) return;
    active_ = RelayRole::Primary;
    // Pri selhani navratove sondy staci jediny neuspech k okamzitemu navratu na sekundar.
    consecutive_primary_failures_ = std::max(0, std::max(1, policy_.failover_after_failures) - 1);
    secondary_since_ms_ = 0;
}

void RelayFailover::startOnSecondary(uint64_t now_ms) noexcept {
    if (!secondary_.has_value()) return;
    active_ = RelayRole::Secondary;
    consecutive_primary_failures_ = std::max(1, policy_.failover_after_failures);
    secondary_since_ms_ = now_ms;
}

LinkRunner::LinkRunner(LinkOpener opener, LinkHandler& handler, ReconnectPolicy policy)
    : opener_(std::move(opener)), handler_(handler), policy_(policy) {}

LinkRunner::LinkRunner(LinkOpener primary_opener, LinkOpener secondary_opener, LinkHandler& handler, ReconnectPolicy policy,
                       RelayFailoverPolicy failover, bool start_on_secondary, bool primary_untrusted)
    : opener_(std::move(primary_opener)),
      secondary_opener_(std::move(secondary_opener)),
      handler_(handler),
      policy_(policy),
      failover_(RelayEndpoint{"primary", std::nullopt},
                secondary_opener_ ? std::optional<RelayEndpoint>(RelayEndpoint{"secondary", std::nullopt}) : std::nullopt,
                failover) {
    const uint64_t now_ms = systemNowMs();
    if (primary_untrusted) {
        failover_.markPrimaryUntrusted(now_ms);
    }
    if ((start_on_secondary || primary_untrusted) && secondary_opener_) {
        failover_.startOnSecondary(now_ms);
        active_role_.store(RelayRole::Secondary);
    }
}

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
    RelayRole announced_role = RelayRole::Primary;
    while (!stop_requested_.load()) {
        runTasks();
        const RelayRole role = failover_.activeRole();
        active_role_.store(role);
        if (role != announced_role) {
            announced_role = role;
            handler_.relayRoleChanged(role);
        }
        const int attempt = failures + 1;
        reconnect_now_.store(false);
        handler_.linkConnecting(attempt);
        LinkOpener& opener = (role == RelayRole::Secondary && secondary_opener_) ? secondary_opener_ : opener_;
        LinkOpenResult opened = opener(cancel_.get());
        cancel_->reset();
        if (stop_requested_.load()) break;   // linka (je-li) se zavre zanikem
        bool established = false;
        if (opened.link == nullptr) {
            if (reconnect_now_.load()) continue;   // pokus ukoncila zadost o novy pokus
            handler_.linkConnectFailed(attempt, opened.failure, opened.error);
            failover_.onConnectFailure(systemNowMs());
        } else {
            probing_primary_ = false;
            serve(*opened.link, attempt);
            opened.link.reset();
            established = handler_.wasEstablished();
            const bool newly_untrusted = handler_.isPrimaryUntrusted() && !failover_.isPrimaryUntrusted();
            if (newly_untrusted) {
                failover_.markPrimaryUntrusted(systemNowMs());
            }
            if (probing_primary_) {
                probing_primary_ = false;
                if (!policy_.enabled || stop_requested_.load()) break;
                failures = 0;
                continue;   // okamzita navratova sonda na primarni relay
            }
            if (!handler_.wantsReconnect()) break;
            if (newly_untrusted && secondary_opener_ && !stop_requested_.load()) {
                failures = 0;
                continue;   // okamzite prepnuti na nezavisle overeny sekundar po neshode pinu primaru
            }
            if (!established) {
                failover_.onConnectFailure(systemNowMs());
            } else if (failover_.shouldProbePrimary(systemNowMs())) {
                failover_.beginPrimaryProbe();
            }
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
    bool established_recorded = false;
    const auto recordEstablished = [&](uint64_t now_ms) {
        if (!established_recorded && handler_.wasEstablished()) {
            failover_.onConnectSuccess(now_ms);
            established_recorded = true;
        }
    };
    const uint64_t opened_ms = systemNowMs();
    if (!handler_.linkOpened(attempt, link.description(), opened_ms).ok()) {
        link.close(kCloseNormal);
        closing = true;
    } else {
        recordEstablished(opened_ms);
    }
    std::vector<std::vector<uint8_t>> output;
    for (;;) {
        runTasks();
        int timeout_ms = kIdlePollMs;
        if (!closing) {
            uint64_t now = systemNowMs();
            uint64_t wake = handler_.nextWakeMs();
            if (wake != 0 && wake <= now) {
                handler_.tick(now);
                recordEstablished(now);
            }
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
            } else if (established_recorded && failover_.shouldProbePrimary(now)) {
                failover_.beginPrimaryProbe();
                probing_primary_ = true;
                link.close(kCloseNormal);
                closing = true;
            } else {
                now = systemNowMs();
                wake = handler_.nextWakeMs();
                if (wake != 0) timeout_ms = static_cast<int>(std::clamp<uint64_t>(wake > now ? wake - now : 0, 1, kIdlePollMs));
                const uint64_t probe_at = established_recorded ? failover_.nextPrimaryProbeMs() : 0;
                if (probe_at != 0) {
                    const int probe_wait = static_cast<int>(std::clamp<uint64_t>(probe_at > now ? probe_at - now : 0, 1, kIdlePollMs));
                    timeout_ms = std::min(timeout_ms, probe_wait);
                }
            }
        }
        handler_.outputBacklog(link.pendingBytes());
        link.setReceiving(closing || handler_.acceptsInput());
        LinkEvent event = link.poll(timeout_ms);
        if (event.kind == LinkEvent::Kind::Message) {
            if (!closing) {
                const uint64_t msg_ms = systemNowMs();
                handler_.linkMessage(event.message, msg_ms);
                recordEstablished(msg_ms);
            }
        } else if (event.kind == LinkEvent::Kind::Closed) {
            handler_.outputBacklog(0);
            handler_.linkClosed(event.closed, systemNowMs());
            break;
        }
    }
    std::lock_guard<std::mutex> lock(mutex_);
    link_ = nullptr;
}

}  // namespace ithaca::ap::transport
