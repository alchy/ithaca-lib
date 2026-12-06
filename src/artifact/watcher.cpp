// @component artifact
// @purpose   Watcher: pracovni vlakno cte hlavicky sledovanych artefaktu a zmeny radi do fronty.
// @depends   -
// @thread    worker
#include <ithaca/artifact/watcher.h>

#include <algorithm>
#include <chrono>
#include <utility>
#include <vector>

namespace ithaca::artifact {

namespace {

// Monotonni hodiny systemu v milisekundach.
uint64_t steadyNowMs() {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
}

}  // namespace

Watcher::Watcher(io::Vfs& vfs, int poll_interval_ms, ClockFn clock)
    : vfs_(vfs), poll_interval_ms_(std::max(1, poll_interval_ms)), clock_(clock ? std::move(clock) : ClockFn(steadyNowMs)) {
    thread_ = std::thread([this] { threadMain(); });
}

Watcher::~Watcher() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    wake_cv_.notify_all();
    if (thread_.joinable()) thread_.join();
}

void Watcher::watch(const std::string& path) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        watched_.try_emplace(path);   // uz sledovana cesta si necha svuj stav
        wake_ = true;
    }
    wake_cv_.notify_all();
}

void Watcher::unwatch(const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);
    watched_.erase(path);
    queue_.erase(std::remove_if(queue_.begin(), queue_.end(), [&](const Change& change) { return change.path == path; }),
                 queue_.end());
}

bool Watcher::poll(Change& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.empty()) return false;
    out = std::move(queue_.front());
    queue_.pop_front();
    return true;
}

void Watcher::pushLocked(Change change) {
    for (Change& waiting : queue_) {
        if (waiting.path == change.path) {
            waiting = std::move(change);
            return;
        }
    }
    queue_.push_back(std::move(change));
}

void Watcher::scanNow() {
    std::lock_guard<std::mutex> scan_lock(scan_mutex_);

    // Seznam cest se zkopiruje, aby se disk necetl se zamcenou frontou (poll() nesmi cekat).
    std::vector<std::string> paths;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& [path, state] : watched_) paths.push_back(path);
    }

    for (const std::string& path : paths) scanPath(path);
}

void Watcher::scanPath(const std::string& path) {
    // Stat PRED ctenim: kdyby se soubor zmenil mezi stat a ctenim, pristi dotaz uvidi jiny stat
    // a hlavicku precte znovu (obracene poradi by zmenu mohlo prehlednout).
    const io::Stat stat = vfs_.stat(path);
    const bool is_file = stat.kind == io::FileKind::File;
    const uint64_t now_ms = clock_();

    // Stejna velikost a cas jako pri poslednim cteni a od posledni zmeny uz ubehla doba ustaleni:
    // soubor se nezmenil, hlavicka se necte.
    if (is_file) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto found = watched_.find(path);
        if (found == watched_.end()) return;   // mezitim unwatch()
        Watched& state = found->second;
        const bool present = state.seen == Watched::Seen::Valid || state.seen == Watched::Seen::Invalid;
        const bool same_stat = present && state.stat_known && state.size == stat.size && state.mtime_ns == stat.mtime_ns;
        if (!same_stat) {
            state.changed_at_ms = now_ms;
        } else if (now_ms - state.changed_at_ms >= static_cast<uint64_t>(kSettleMs)) {
            return;
        }
    }

    Result<Header> header = is_file ? readHeader(vfs_, path)
                                    : Result<Header>(makeError(ErrorCode::NotFound, "no such file: " + path));

    std::lock_guard<std::mutex> lock(mutex_);
    const auto found = watched_.find(path);
    if (found == watched_.end()) return;   // mezitim unwatch()
    Watched& state = found->second;
    const bool same_file = state.stat_known && state.size == stat.size && state.mtime_ns == stat.mtime_ns;
    state.stat_known = is_file;
    state.size = stat.size;
    state.mtime_ns = stat.mtime_ns;

    if (header.ok()) {
        const bool changed = state.seen != Watched::Seen::Valid || state.revision != header.value().revision ||
                             state.fingerprint != header.value().fingerprint;
        if (!changed) return;
        state.seen = Watched::Seen::Valid;
        state.revision = header.value().revision;
        state.fingerprint = header.value().fingerprint;
        Change change;
        change.path = path;
        change.kind = ChangeKind::Updated;
        change.header = header.take();
        pushLocked(std::move(change));
    } else if (header.error().code == ErrorCode::NotFound) {
        // Zmizeni se hlasi jen u artefaktu, ktery uz byl videt (platny nebo poskozeny).
        const bool was_there = state.seen == Watched::Seen::Valid || state.seen == Watched::Seen::Invalid;
        state.seen = Watched::Seen::Missing;
        if (!was_there) return;
        Change change;
        change.path = path;
        change.kind = ChangeKind::Removed;
        pushLocked(std::move(change));
    } else {
        // Tyz poskozeny soubor se hlasi jednou; jiny poskozeny soubor (jiny stat) znovu.
        if (state.seen == Watched::Seen::Invalid && same_file) return;
        state.seen = Watched::Seen::Invalid;
        Change change;
        change.path = path;
        change.kind = ChangeKind::Invalid;
        change.error = header.error();
        pushLocked(std::move(change));
    }
}

void Watcher::threadMain() {
    for (;;) {
        scanNow();
        std::unique_lock<std::mutex> lock(mutex_);
        wake_cv_.wait_for(lock, std::chrono::milliseconds(poll_interval_ms_), [this] { return stop_ || wake_; });
        if (stop_) return;
        wake_ = false;
    }
}

}  // namespace ithaca::artifact
