// @component tasks
// @purpose   Smycka a zivotni cyklus sluzby: start, pauza, pokracovani, stop, tik, stav.
// @depends   core, hooks
// @thread    any
#include <ithaca/tasks/service.h>

#include <ithaca/tasks/thread_rules.h>

#include <cassert>
#include <chrono>
#include <condition_variable>
#include <mutex>

namespace ithaca::tasks {

namespace {
using Clock = std::chrono::steady_clock;
}

// Stav sdileny mezi objektem sluzby, jeji smyckou a hackem zruseni ulohy. Je ve shared_ptr, aby
// ho hacek a pozde spustena uloha mohly bezpecne cist i po zaniku sluzby.
struct ServiceCore::Shared {
    enum class Run : uint8_t { Idle, Submitted, Looping };

    std::mutex              mutex;
    std::condition_variable changed;
    Run                     run = Run::Idle;
    uint64_t                generation = 0;      // cislo startu; stara uloha se podle nej pozna
    bool                    wake_flag = false;   // "neco se stalo" - smycka nema usnout
    bool                    stop_requested = false;
    bool                    paused = false;
    hooks::JobId            job_id = 0;
    hooks::ServiceStatus    status;

    // Probudi smycku. Vlakno: libovolne.
    void wake() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            wake_flag = true;
        }
        changed.notify_all();
    }
};

ServiceCore::ServiceCore(JobManager& jobs, ServiceOptions options)
    : jobs_(jobs), options_(std::move(options)), shared_(std::make_shared<Shared>()) {
    if (options_.threads < 1) options_.threads = 1;
}

ServiceCore::~ServiceCore() {
    // Odvozena trida mela zavolat stopAndWait(). Tady uz jeji virtualni metody neexistuji.
    bool running = false;
    {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        running = shared_->run != Shared::Run::Idle;
    }
    assert(!running && "trida odvozena od Service musi v destruktoru zavolat stopAndWait()");
    if (running) stopAndWait(-1);
}

Status ServiceCore::start() {
    uint64_t generation = 0;
    {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        if (shared_->run != Shared::Run::Idle) return makeError(ErrorCode::Busy, "service is already running");
        shared_->run = Shared::Run::Submitted;
        shared_->stop_requested = false;
        shared_->wake_flag = false;
        generation = ++shared_->generation;
        shared_->status.phase = hooks::ServicePhase::Running;
        shared_->status.iteration = 0;
        shared_->status.error.clear();
        shared_->status.paused = shared_->paused;
    }

    JobSpec spec;
    spec.label = options_.label;
    spec.kind = options_.kind;
    spec.threads = options_.threads;
    spec.dedicated_thread = true;

    // Uloha drzi sdileny stav; na `this` sahne jen kdyz je to jeji start (generation) a sluzbu
    // mezitim nikdo nezastavil (stop pred rozbehem ulohu "odvola").
    std::shared_ptr<Shared> shared = shared_;
    Result<hooks::JobId> id = jobs_.submit(spec, [this, shared, generation](JobContext& context) -> JobResult {
        {
            std::lock_guard<std::mutex> lock(shared->mutex);
            if (shared->generation != generation || shared->run != Shared::Run::Submitted) return cancelledResult();
            shared->run = Shared::Run::Looping;
        }
        return run(context);
    });

    std::lock_guard<std::mutex> lock(shared_->mutex);
    if (!id.ok()) {
        if (shared_->generation == generation) {
            shared_->run = Shared::Run::Idle;
            shared_->status.phase = hooks::ServicePhase::Stopped;
        }
        return id.error();
    }
    shared_->job_id = id.value();
    return okStatus();
}

void ServiceCore::pause() {
    {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        shared_->paused = true;
        shared_->status.paused = true;
        shared_->wake_flag = true;
    }
    shared_->changed.notify_all();
}

void ServiceCore::resume() {
    {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        shared_->paused = false;
        shared_->status.paused = false;
        shared_->wake_flag = true;
    }
    shared_->changed.notify_all();
}

void ServiceCore::stop() {
    hooks::JobId job = 0;
    {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        if (shared_->run == Shared::Run::Idle) return;
        shared_->stop_requested = true;
        shared_->wake_flag = true;
        job = shared_->job_id;
        if (shared_->run == Shared::Run::Submitted) {
            // Uloha se jeste nerozbehla: odvolame ji. Kdyby se rozbehla pozdeji, hned skonci.
            shared_->run = Shared::Run::Idle;
            shared_->status.phase = hooks::ServicePhase::Stopped;
        }
    }
    shared_->changed.notify_all();
    if (job != 0) jobs_.cancel(job);   // cekajici ulohu vyradi z fronty; bezici uz o stopu vi
}

hooks::ServiceStatus ServiceCore::status() const {
    std::lock_guard<std::mutex> lock(shared_->mutex);
    return shared_->status;
}

bool ServiceCore::stopAndWait(int timeout_ms) {
    assert(!isGuiThread() && "ServiceCore::stopAndWait() blokuje - ne z GUI vlakna");
    stop();
    std::unique_lock<std::mutex> lock(shared_->mutex);
    auto idle = [&] { return shared_->run == Shared::Run::Idle; };
    if (timeout_ms < 0) {
        shared_->changed.wait(lock, idle);
        return true;
    }
    return shared_->changed.wait_for(lock, std::chrono::milliseconds(timeout_ms), idle);
}

hooks::JobId ServiceCore::jobId() const {
    std::lock_guard<std::mutex> lock(shared_->mutex);
    return shared_->job_id;
}

void ServiceCore::setError(std::string message) { pending_error_ = std::move(message); }

void ServiceCore::wake() { shared_->wake(); }

void ServiceCore::notePublished(uint64_t version, uint64_t applied_command) {
    std::lock_guard<std::mutex> lock(shared_->mutex);
    shared_->status.version = version;
    shared_->status.applied_command = applied_command;
}

void ServiceCore::sleepUntilWake(JobContext& context) {
    // Spici sluzba nepocita: vrati vlakna do rozpoctu spravce uloh.
    context.idleBegin();
    {
        std::unique_lock<std::mutex> lock(shared_->mutex);
        auto woken = [&] { return shared_->wake_flag; };
        if (options_.tick_interval_ms > 0) {
            shared_->changed.wait_for(lock, std::chrono::milliseconds(options_.tick_interval_ms), woken);
        } else {
            shared_->changed.wait(lock, woken);
        }
    }
    context.idleEnd();
}

JobResult ServiceCore::run(JobContext& context) {
    // Zruseni ulohy (seznam uloh, ukonceni aplikace) smycku probudi. Hacek drzi jen sdileny stav.
    std::shared_ptr<Shared> shared = shared_;
    context.setCancelHook([shared] { shared->wake(); });

    taken_command_ = 0;
    pending_error_.clear();
    bool failed = false;

    const Status started = onStart(context);
    if (!started.ok()) {
        failed = true;
        pending_error_ = errorText(started);
    } else {
        Clock::time_point next_tick = Clock::now() + std::chrono::milliseconds(options_.tick_interval_ms);
        bool waiting = false;   // posledni krok vratil Wait a od te doby se nic nestalo
        for (;;) {
            bool paused = false;
            bool woken = false;
            {
                std::lock_guard<std::mutex> lock(shared_->mutex);
                if (shared_->stop_requested) break;
                // Priznak se nuluje PRED vybranim prikazu: prikaz, ktery prijde potom, ho znovu
                // nastavi a smycka neusne.
                woken = shared_->wake_flag;
                shared_->wake_flag = false;
                paused = shared_->paused;
            }
            if (context.cancelled()) break;

            const uint64_t taken = drainCommands();
            if (taken != 0) taken_command_ = taken;
            if (woken || taken != 0) waiting = false;

            if (options_.tick_interval_ms > 0 && Clock::now() >= next_tick) {
                onTick();
                next_tick = Clock::now() + std::chrono::milliseconds(options_.tick_interval_ms);
            }

            // Pauza, nebo neni co pocitat a probudil nas jen tik: spime dal, krok se nevola.
            if (paused || waiting) {
                sleepUntilWake(context);
                continue;
            }

            const StepResult result = step(context);
            bool finished = false;
            {
                std::lock_guard<std::mutex> lock(shared_->mutex);
                ++shared_->status.iteration;
                if (result == StepResult::Continue) shared_->status.phase = hooks::ServicePhase::Running;
                if (result == StepResult::Wait) shared_->status.phase = hooks::ServicePhase::Waiting;
                finished = result == StepResult::Finished || result == StepResult::Failed;
            }
            if (result == StepResult::Failed) {
                failed = true;
                if (pending_error_.empty()) pending_error_ = "service step failed";
            }
            if (finished) break;
            if (result == StepResult::Wait) {
                waiting = true;
                sleepUntilWake(context);
            }
        }
        onStop();
    }

    context.setCancelHook({});
    JobResult job_result;
    if (failed) job_result = failedResult(ErrorCode::Internal, pending_error_);
    {
        std::lock_guard<std::mutex> lock(shared_->mutex);
        shared_->status.phase = failed ? hooks::ServicePhase::Failed : hooks::ServicePhase::Stopped;
        shared_->status.error = failed ? pending_error_ : std::string();
        shared_->run = Shared::Run::Idle;
    }
    // Od teto chvile se smycka objektu sluzby NEDOTYKA (stopAndWait se vrati a objekt smi zaniknout).
    shared->changed.notify_all();
    return job_result;
}

}  // namespace ithaca::tasks
