// @component util
// @purpose   Jednoduchy fork-join (parallelFor) a jednotny rozpocet pracovnich vlaken (ITHACA_JOBS).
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

// Jmeno promenne prostredi, ktera prepise vychozi rozpocet pracovnich vlaken (SSOT projektu).
inline constexpr const char* kWorkerBudgetEnv = "ITHACA_JOBS";

// Horni mez rozpoctu pracovnich vlaken (ochrana proti nesmyslnym hodnotam v prostredi).
inline constexpr int kMaxWorkerBudget = 1024;

// Spocita rozpocet pracovnich vlaken z textu promenne prostredi a z poctu jader.
// Meze `min_workers` a `max_workers` se nejdrive osetri do platneho rozsahu [1, kMaxWorkerBudget]
// (i pri min_workers > max_workers nebo <= 0).
// - Platne cele cislo z ASCII cislic '0'..'9' v rozsahu [1, kMaxWorkerBudget] ma prednost a orizne
//   se jen do [1, hi] (tj. ITHACA_JOBS=1 smi jit pod min_workers).
// - Prazdny, nulovy, zaporny, neciselny, s mezerami/znamenkem nebo pretekajici text se ignoruje
//   a pouzije se `hardware_cores / 2` oriznute do [lo, hi].
// Vlakno: libovolne, cista funkce, bez I/O a alokace. Chybu nehlasi.
int workerBudgetFrom(const char* env_value,
                     unsigned hardware_cores,
                     int min_workers = 1,
                     int max_workers = kMaxWorkerBudget) noexcept;

// Rozpocet pracovnich vlaken tohoto procesu: cte promennou ITHACA_JOBS a hardware_concurrency().
// Vlakno: libovolne mimo RT (cte promennou prostredi). Chybu nehlasi.
int workerBudget(int min_workers = 1, int max_workers = kMaxWorkerBudget) noexcept;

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

// Doporuceny pocet vlaken pro nacitani: polovina jader, vychozi rozsah 2..8 (respektuje ITHACA_JOBS,
// vcetne ITHACA_JOBS=1).
// Vlakno: libovolne mimo RT. Chybu nehlasi.
inline int loaderWorkers() {
    return workerBudget(2, 8);
}

}  // namespace ithaca::util
