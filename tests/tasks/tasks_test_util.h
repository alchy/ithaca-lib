// @component tasks-tests
// @purpose   Pomucky testu tasks: zavora, kterou test ridi beh ulohy, a cekani na podminku s limitem.
// @depends   tasks
//
// Testy nespolehaji na casovani: uloha stoji na zavore (Gate), dokud ji test neotevre, a test
// ceka na udalost (waitUntil), ne pevnou dobu.
#pragma once

#include <ithaca/tasks/job_manager.h>

#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace test_support {

// Zavora: uloha na ni stoji, dokud ji test neotevre. Pocita, kolik uloh k ni dorazilo.
class Gate {
public:
    // Otevre zavoru (natrvalo).
    void open() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            open_ = true;
        }
        changed_.notify_all();
    }
    // Vola uloha: ohlasi prichod a ceka na otevreni.
    void pass() {
        std::unique_lock<std::mutex> lock(mutex_);
        ++arrived_;
        changed_.notify_all();
        changed_.wait(lock, [&] { return open_; });
    }
    // Vola test: pocka, az k zavore dorazi aspon `count` uloh. false = vyprsel limit.
    bool waitArrived(int count, int timeout_ms = 20000) {
        std::unique_lock<std::mutex> lock(mutex_);
        return changed_.wait_for(lock, std::chrono::milliseconds(timeout_ms), [&] { return arrived_ >= count; });
    }
    int arrived() {
        std::lock_guard<std::mutex> lock(mutex_);
        return arrived_;
    }

private:
    std::mutex              mutex_;
    std::condition_variable changed_;
    bool                    open_ = false;
    int                     arrived_ = 0;
};

// Opakuje `condition` po 1 ms, dokud nevrati true; nejdele `timeout_ms`. false = vyprsel limit.
inline bool waitUntil(const std::function<bool()>& condition, int timeout_ms = 20000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (!condition()) {
        if (std::chrono::steady_clock::now() >= deadline) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

// Vola pump(), dokud spravce nedoruci aspon `count` vysledku; nejdele `timeout_ms`.
inline bool pumpUntil(ithaca::tasks::JobManager& jobs, int count, int timeout_ms = 20000) {
    int delivered = 0;
    return waitUntil([&] {
        delivered += jobs.pump();
        return delivered >= count;
    }, timeout_ms);
}

// Stav ulohy podle cisla; Cancelled, kdyz uz v seznamu neni.
inline ithaca::hooks::JobState stateOf(ithaca::tasks::JobManager& jobs, ithaca::hooks::JobId id, bool* found = nullptr) {
    std::vector<ithaca::hooks::JobInfo> list;
    jobs.list(list);
    for (const ithaca::hooks::JobInfo& info : list) {
        if (info.id == id) {
            if (found) *found = true;
            return info.state;
        }
    }
    if (found) *found = false;
    return ithaca::hooks::JobState::Cancelled;
}

}  // namespace test_support
