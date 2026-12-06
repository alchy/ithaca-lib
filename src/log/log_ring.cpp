// @component log
// @purpose   Implementace kruhoveho bufferu zaznamu logu.
// @depends   -
// @thread    any
#include <ithaca/log/log_ring.h>

namespace ithaca::log {

LogRing::LogRing(int capacity) : entries_(static_cast<size_t>(capacity < 1 ? 1 : capacity)) {}

LogRing::~LogRing() { detach(); }

bool LogRing::attach(Logger& logger) {
    detach();
    const Logger::SubscriberId id = logger.addSubscriber([this](const LogEntry& entry) { push(entry); });
    if (id == 0) return false;
    attached_logger_ = &logger;
    subscriber_id_ = id;
    return true;
}

void LogRing::detach() {
    if (!attached_logger_) return;
    // removeSubscriber se vrati, az kdyz odberatel nebezi - potom uz do bufferu nikdo nepise.
    attached_logger_->removeSubscriber(subscriber_id_);
    attached_logger_ = nullptr;
    subscriber_id_ = 0;
}

void LogRing::push(const LogEntry& entry) {
    std::lock_guard<std::mutex> lock(mutex_);
    const int capacity_count = static_cast<int>(entries_.size());
    entries_[static_cast<size_t>(head_)] = entry;
    head_ = (head_ + 1) % capacity_count;
    if (size_ < capacity_count) ++size_;
}

int LogRing::snapshot(LogEntry* out, int max_count) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!out || max_count <= 0 || size_ == 0) return 0;
    const int capacity_count = static_cast<int>(entries_.size());
    const int count = (max_count < size_) ? max_count : size_;
    // Nejstarsi ulozeny zaznam lezi `size_` mist pred pozici zapisu; kdyz se jich chce mene,
    // starsi se preskoci.
    int start = (head_ - size_ + capacity_count) % capacity_count;
    if (size_ > count) start = (start + (size_ - count)) % capacity_count;
    for (int i = 0; i < count; ++i) {
        out[i] = entries_[static_cast<size_t>((start + i) % capacity_count)];
    }
    return count;
}

std::vector<LogEntry> LogRing::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    const int capacity_count = static_cast<int>(entries_.size());
    std::vector<LogEntry> result;
    result.reserve(static_cast<size_t>(size_));
    const int start = (head_ - size_ + capacity_count) % capacity_count;
    for (int i = 0; i < size_; ++i) {
        result.push_back(entries_[static_cast<size_t>((start + i) % capacity_count)]);
    }
    return result;
}

int LogRing::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return size_;
}

int LogRing::capacity() const noexcept { return static_cast<int>(entries_.size()); }

void LogRing::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    head_ = 0;
    size_ = 0;
}

}  // namespace ithaca::log
