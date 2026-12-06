// @component util
// @purpose   Jednoduchy fork-join: rozdeli indexy 0..n-1 mezi nekolik vlaken a pocka na ne.
// @depends   -
// @thread    worker
//
// Pro praci mimo audio vlakno (nacitani vzorku, stavba cache, kontrola integrity souboru).
// Funkce fn(i) smi zapisovat jen do mist, ktera patri indexu i (zadny sdileny stav bez zamku).
#pragma once

#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>

namespace ithaca::util {

// Zavola fn(i) pro kazde i z 0..n-1, nejvys na worker_count vlaknech, a vrati se, az vse dobehne.
// Kazde vlakno si bere dalsi volny index z atomickeho pocitadla. Pri worker_count <= 1 bezi
// vse na volajicim vlakne.
// Vlakno: libovolne krome GUI a audio (blokuje do dokonceni). Chybu nehlasi; fn nesmi vyhodit
// vyjimku (vyjimka z pracovniho vlakna ukonci program).
template <typename Fn>
void parallelFor(int n, int worker_count, Fn&& fn) {
    if (n <= 0) return;
    const int workers = (std::min)(worker_count, n);
    if (workers <= 1) {
        for (int i = 0; i < n; ++i) fn(i);
        return;
    }
    std::atomic<int> next_index{0};
    std::vector<std::thread> threads;
    threads.reserve(static_cast<size_t>(workers));
    for (int t = 0; t < workers; ++t) {
        threads.emplace_back([&] {
            for (;;) {
                const int i = next_index.fetch_add(1, std::memory_order_relaxed);
                if (i >= n) break;
                fn(i);
            }
        });
    }
    for (std::thread& thread : threads) thread.join();
}

// Doporuceny pocet vlaken pro nacitani: polovina jader, nejmene 2, nejvys 8.
// Vlakno: libovolne. Chybu nehlasi (neznamy pocet jader se bere jako 4).
inline int loaderWorkers() {
    int cores = static_cast<int>(std::thread::hardware_concurrency());
    if (cores <= 0) cores = 4;
    return std::clamp(cores / 2, 2, 8);
}

}  // namespace ithaca::util
