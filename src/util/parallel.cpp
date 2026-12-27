// @component util
// @purpose   Jednotny vypocet rozpoctu pracovnich vlaken z promenne prostredi ITHACA_JOBS a poctu jader.
// @depends   -
// @thread    any
#include <ithaca/util/parallel.h>

#include <algorithm>
#include <cstdlib>
#include <thread>

namespace ithaca::util {

namespace {

// Prisne parsovani celeho cisla 1..kMaxWorkerBudget z cistych ASCII cislic '0'..'9'.
// Bez strtol, errno a locale. Vraci 0 pri neplatnem vstupu nebo pri preteceni nad kMaxWorkerBudget.
int parseWorkerBudgetEnv(const char* env_value) noexcept {
    if (env_value == nullptr || env_value[0] == '\0') return 0;
    int value = 0;
    for (const char* p = env_value; *p != '\0'; ++p) {
        const char ch = *p;
        if (ch < '0' || ch > '9') return 0;
        value = value * 10 + (ch - '0');
        if (value > kMaxWorkerBudget) return 0;
    }
    return value;
}

}  // namespace

int workerBudgetFrom(const char* env_value,
                     unsigned hardware_cores,
                     int min_workers,
                     int max_workers) noexcept {
    const int hi = (std::max)(1, (std::min)(max_workers, kMaxWorkerBudget));
    const int lo = (std::max)(1, (std::min)(min_workers, hi));

    const int parsed = parseWorkerBudgetEnv(env_value);
    if (parsed > 0) {
        // Explicitni ITHACA_JOBS=1 smi jit pod min_workers (orizne se jen do [1, hi]).
        return (std::min)(parsed, hi);
    }

    const unsigned half = hardware_cores / 2u;
    const unsigned lo_u = static_cast<unsigned>(lo);
    const unsigned hi_u = static_cast<unsigned>(hi);
    if (half < lo_u) return lo;
    if (half > hi_u) return hi;
    return static_cast<int>(half);
}

int workerBudget(int min_workers, int max_workers) noexcept {
    return workerBudgetFrom(std::getenv(kWorkerBudgetEnv),
                            std::thread::hardware_concurrency(),
                            min_workers,
                            max_workers);
}

}  // namespace ithaca::util
