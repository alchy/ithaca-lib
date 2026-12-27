// @component tasks
// @purpose   Strop pracovnich vlaken (polovina jader, ITHACA_JOBS) a oznaceni GUI vlakna.
// @depends   util
// @thread    any
#include <ithaca/tasks/thread_rules.h>

#include <ithaca/util/parallel.h>

#include <atomic>
#include <string_view>
#include <thread>

namespace ithaca::tasks {

static_assert(std::string_view(kThreadLimitEnv) == std::string_view(util::kWorkerBudgetEnv),
              "kThreadLimitEnv musi odpovidat ithaca::util::kWorkerBudgetEnv");

namespace {

// Identifikator GUI vlakna. Prazdna hodnota = zadne vlakno neni oznacene.
std::atomic<std::thread::id> g_gui_thread{std::thread::id()};

}  // namespace

int threadLimitFrom(const char* env_value, unsigned hardware_cores) noexcept {
    return util::workerBudgetFrom(env_value, hardware_cores, 1, util::kMaxWorkerBudget);
}

int defaultThreadLimit() noexcept {
    return util::workerBudget(1, util::kMaxWorkerBudget);
}

void markGuiThread() noexcept { g_gui_thread.store(std::this_thread::get_id(), std::memory_order_release); }

void clearGuiThread() noexcept { g_gui_thread.store(std::thread::id(), std::memory_order_release); }

bool isGuiThread() noexcept {
    const std::thread::id gui = g_gui_thread.load(std::memory_order_acquire);
    return gui != std::thread::id() && gui == std::this_thread::get_id();
}

}  // namespace ithaca::tasks
