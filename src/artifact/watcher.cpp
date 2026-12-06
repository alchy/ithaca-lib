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

Watcher::Watcher(io::Vfs& vfs, int poll_interval_ms)
    : vfs_(vfs), poll_interval_ms_(std::max(1, poll_interval_ms)) {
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

    for (const std::string& path : paths) {
        // Hlavicka je mala (nejvys 1 MiB, bezne stovky bajtu), proto se cte pri kazdem dotazu.
        // Porovnani velikosti a casu zmeny by cteni usetrilo, ale dve revize hlavicky maji
        // casto stejnou velikost a cas souboru muze byt hruby - zmena by se dala prehlednout.
        const io::Stat stat = vfs_.stat(path);
        Result<Header> header = stat.kind == io::FileKind::File
                                    ? readHeader(vfs_, path)
                                    : Result<Header>(makeError(ErrorCode::NotFound, "no such file: " + path));

        std::lock_guard<std::mutex> lock(mutex_);
        const auto found = watched_.find(path);
        if (found == watched_.end()) continue;   // mezitim unwatch()
        Watched& state = found->second;

        if (header.ok()) {
            const bool changed = state.seen != Watched::Seen::Valid || state.revision != header.value().revision ||
                                 state.fingerprint != header.value().fingerprint;
            if (!changed) continue;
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
            if (!was_there) continue;
            Change change;
            change.path = path;
            change.kind = ChangeKind::Removed;
            pushLocked(std::move(change));
        } else {
            const bool same_broken_file = state.seen == Watched::Seen::Invalid && state.size == stat.size &&
                                          state.mtime_ns == stat.mtime_ns;
            if (same_broken_file) continue;
            state.seen = Watched::Seen::Invalid;
            state.size = stat.size;
            state.mtime_ns = stat.mtime_ns;
            Change change;
            change.path = path;
            change.kind = ChangeKind::Invalid;
            change.error = header.error();
            pushLocked(std::move(change));
        }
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
