// @component tasks
// @purpose   Strop pracovnich vlaken (polovina jader, ITHACA_JOBS) a oznaceni GUI vlakna.
// @depends   -
// @thread    any
#include <ithaca/tasks/thread_rules.h>

#include <atomic>
#include <cstdlib>
#include <thread>

namespace ithaca::tasks {

namespace {

// Identifikator GUI vlakna. Prazdna hodnota = zadne vlakno neni oznacene.
std::atomic<std::thread::id> g_gui_thread{std::thread::id()};

}  // namespace

int threadLimitFrom(const char* env_value, unsigned hardware_cores) noexcept {
    if (env_value != nullptr && env_value[0] != 0) {
        char* end = nullptr;
        const long value = std::strtol(env_value, &end, 10);
        if (end != env_value && *end == 0 && value >= 1 && value <= 1024) return static_cast<int>(value);
    }
    const int half = static_cast<int>(hardware_cores / 2);
    return half < 1 ? 1 : half;
}

int defaultThreadLimit() noexcept {
    return threadLimitFrom(std::getenv(kThreadLimitEnv), std::thread::hardware_concurrency());
}

void markGuiThread() noexcept { g_gui_thread.store(std::this_thread::get_id(), std::memory_order_release); }

void clearGuiThread() noexcept { g_gui_thread.store(std::thread::id(), std::memory_order_release); }

bool isGuiThread() noexcept {
    const std::thread::id gui = g_gui_thread.load(std::memory_order_acquire);
    return gui != std::thread::id() && gui == std::this_thread::get_id();
}

}  // namespace ithaca::tasks
