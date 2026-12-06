// @component tasks
// @purpose   Implementace spravce uloh: fronta, rozpocet vlaken, zamky dat, vlakna uloh, doruceni vysledku.
// @depends   log
// @thread    any
//
// Stavba:
//   Core    - sdileny stav pod jednim zamkem. Drzi ho spravce i kazde vlakno ulohy (shared_ptr),
//             takze uloha opustena pri ukonceni (may_abandon) smi dobehnout i po zaniku spravce.
//   Record  - jedna uloha: popis, funkce, kontext, stav, vysledek.
//   Vlakna  - kazda spustena uloha ma vlastni odpojene vlakno. Pocet ZIVYCH vlaken hlida citac
//             live_threads; destruktor na nej ceka pres podminkovou promennou.
//
// Vsechny funkce s priponou Locked se volaji se zamknutym Core::mutex.
#include <ithaca/tasks/job_manager.h>

#include <ithaca/log/log.h>
#include <ithaca/tasks/thread_rules.h>

#include <algorithm>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <exception>
#include <map>
#include <thread>
#include <utility>

namespace ithaca::tasks {

namespace {

// Jedna uloha.
struct Record {
    hooks::JobId    id = 0;
    JobSpec         spec;
    JobFn           fn;
    DoneFn          on_done;
    hooks::JobState state = hooks::JobState::Queued;
    JobContext      context;
    JobResult       result;
    std::string     error_text;          // text chyby pro JobInfo::error
    std::string     waiting_for;         // proc uloha ceka ve fronte
    bool            cancel_requested = false;
    bool            idle = false;        // uloha spi a jeji vlakna jsou vracena do rozpoctu
    bool            delivered = false;   // vysledek uz prosel pump()
    int             granted_threads = 0; // kolik vlaken rozpoctu uloha drzi (0 = nebezi)
};

using RecordPtr = std::shared_ptr<Record>;

bool isActive(hooks::JobState state) {
    return state == hooks::JobState::Running || state == hooks::JobState::Cancelling;
}

}  // namespace

// ---- sdileny stav -----------------------------------------------------------------------------

struct JobManager::Core {
    mutable std::mutex      mutex;
    std::condition_variable changed;             // konec vlakna, uvolneni rozpoctu
    int                     max_parallel = 1;
    std::map<std::string, int> kind_limits;
    hooks::JobId            next_id = 1;
    std::vector<RecordPtr>  jobs;                // vsechny ulohy v poradi podani (seznam pro GUI)
    std::deque<RecordPtr>   finished;            // dokoncene, cekaji na pump()
    int                     used_threads = 0;    // soucet granted_threads pocitajicich uloh
    int                     peak_threads = 0;
    int                     resume_waiters = 0;  // ulohy cekajici v idleEnd() na rozpocet
    int                     live_threads = 0;    // vlakna uloh, ktera jeste nedobehla
    int                     live_abandonable = 0;// z toho vlakna uloh s may_abandon
    int                     abandon_timeout_ms = 2000;
    bool                    shutdown = false;

    // Snimek ulohy pro GUI.
    hooks::JobInfo infoLocked(const Record& record) const {
        hooks::JobInfo info;
        info.id = record.id;
        info.label = record.spec.label;
        info.kind = record.spec.kind;
        info.state = record.state;
        info.progress = record.context.progress();
        info.progress.running = isActive(record.state);
        info.error = record.error_text;
        info.log_path = record.context.logPath();
        info.locks = record.spec.locks;
        info.cancellable = record.spec.cancellable;
        info.waiting_for = record.state == hooks::JobState::Queued ? record.waiting_for : std::string();
        return info;
    }

    // Najde bezici ulohu, ktera drzi nektery z klicu. `key_out` dostane kolidujici klic.
    const Record* lockHolderLocked(const std::vector<std::string>& keys, std::string* key_out) const {
        for (const RecordPtr& other : jobs) {
            if (!isActive(other->state)) continue;
            for (const std::string& held : other->spec.locks) {
                for (const std::string& wanted : keys) {
                    if (held == wanted) {
                        if (key_out) *key_out = wanted;
                        return other.get();
                    }
                }
            }
        }
        return nullptr;
    }

    // Kolik uloh daneho druhu prave bezi.
    int runningOfKindLocked(const std::string& kind) const {
        int count = 0;
        for (const RecordPtr& other : jobs) {
            if (isActive(other->state) && other->spec.kind == kind) ++count;
        }
        return count;
    }

    // Zabere vlakna rozpoctu a zapamatuje si nejvyssi dosazenou hodnotu.
    void takeThreadsLocked(int count) {
        used_threads += count;
        if (used_threads > peak_threads) peak_threads = used_threads;
    }

    // Oznaci cekajici ulohu jako zrusenou a zaradi ji k doruceni.
    void cancelQueuedLocked(const RecordPtr& record, const char* reason) {
        record->state = hooks::JobState::Cancelled;
        record->result = cancelledResult();
        record->result.error.message = reason;
        record->waiting_for.clear();
        finished.push_back(record);
    }

    // Projde frontu a spusti vse, co spustit jde. Poradi: sluzby, vyssi priorita, poradi podani.
    static void scheduleLocked(const std::shared_ptr<Core>& core);
    // Telo vlakna ulohy: spusti funkci, ulozi vysledek, uvolni zamky a rozpocet, spusti dalsi ulohy.
    static void runJobThread(std::shared_ptr<Core> core, RecordPtr record);
};

// Spojeni kontextu ulohy se spravcem (rozpocet vlaken).
struct JobContext::ManagerLink {
    std::weak_ptr<JobManager::Core> core;
    Record*                         record = nullptr;   // zaznam, ktery kontext vlastni
};

void JobManager::Core::scheduleLocked(const std::shared_ptr<Core>& core) {
    std::vector<RecordPtr> queue;
    for (const RecordPtr& record : core->jobs) {
        if (record->state == hooks::JobState::Queued) queue.push_back(record);
    }
    std::stable_sort(queue.begin(), queue.end(), [](const RecordPtr& a, const RecordPtr& b) {
        if (a->spec.dedicated_thread != b->spec.dedicated_thread) return a->spec.dedicated_thread;
        return a->spec.priority > b->spec.priority;   // pri shode rozhoduje poradi podani (stable)
    });

    bool budget_blocked = false;   // nekdo pred nami ceka na rozpocet -> pozdejsi ho nepredbehnou
    for (const RecordPtr& record : queue) {
        // 1. zamky dat: kolize nebrzdi ostatni
        std::string key;
        if (const Record* holder = core->lockHolderLocked(record->spec.locks, &key)) {
            record->waiting_for = key + " locked by job " + std::to_string(holder->id);
            continue;
        }
        // 2. limit druhu: take nebrzdi ostatni
        if (!record->spec.kind.empty()) {
            auto limit = core->kind_limits.find(record->spec.kind);
            if (limit != core->kind_limits.end() && core->runningOfKindLocked(record->spec.kind) >= limit->second) {
                record->waiting_for = "limit of kind '" + record->spec.kind + "' reached";
                continue;
            }
        }
        // 3. rozpocet vlaken: v poradi fronty; probouzejici se ulohy (idleEnd) maji prednost
        const int need = std::clamp(record->spec.threads, 1, core->max_parallel);
        if (budget_blocked || core->resume_waiters > 0 || core->used_threads + need > core->max_parallel) {
            record->waiting_for = "waiting for a free worker thread";
            budget_blocked = true;
            continue;
        }

        record->state = hooks::JobState::Running;
        record->waiting_for.clear();
        record->granted_threads = need;
        record->context.threads_.store(need, std::memory_order_release);
        core->takeThreadsLocked(need);
        ++core->live_threads;
        if (record->spec.may_abandon) ++core->live_abandonable;
        std::thread(&Core::runJobThread, core, record).detach();
    }
}

void JobManager::Core::runJobThread(std::shared_ptr<Core> core, RecordPtr record) {
    JobResult result;
    bool threw = false;
    try {
        result = record->fn(record->context);
    } catch (const std::exception& e) {
        threw = true;
        result = failedResult(ErrorCode::Internal, std::string("exception in job: ") + e.what());
    } catch (...) {
        threw = true;
        result = failedResult(ErrorCode::Internal, "unknown exception in job");
    }
    // Po navratu funkce uz se hacek zruseni nesmi zavolat (objekt, na ktery ukazuje, muze zaniknout).
    record->context.setCancelHook({});

    // Funkce ulohy a jeji zachycene objekty zaniknou mimo zamek (destruktory mohou byt pomale).
    JobFn finished_fn;
    bool failed = false;
    {
        std::lock_guard<std::mutex> lock(core->mutex);
        finished_fn = std::move(record->fn);
        record->fn = nullptr;

        if (!record->idle) core->used_threads -= record->granted_threads;
        record->idle = false;
        record->granted_threads = 0;

        const bool cancelled = !threw && (result.error.code == ErrorCode::Cancelled ||
                                          (record->cancel_requested && record->spec.cancellable));
        if (cancelled) {
            record->state = hooks::JobState::Cancelled;
            if (result.error.ok()) result.error = makeError(ErrorCode::Cancelled, "cancelled");
        } else if (!result.error.ok()) {
            record->state = hooks::JobState::Failed;
            record->error_text = errorText(result.error);
            failed = true;
        } else {
            record->state = hooks::JobState::Succeeded;
        }
        record->result = std::move(result);
        core->finished.push_back(record);

        scheduleLocked(core);   // uvolnily se zamky a rozpocet
    }
    core->changed.notify_all();   // rozpocet se uvolnil: probudi ulohy cekajici v idleEnd()

    // Zachycene objekty ulohy a zapis do logu jeste PRED ohlasenim konce vlakna: destruktor
    // spravce ceka na live_threads == 0 a po nem uz vlakno nesmi delat nic, co by mohlo sahnout
    // na objekty aplikace nebo na logger.
    finished_fn = nullptr;
    if (failed) {
        // error_text se po dokonceni ulohy uz nemeni, cteni bez zamku je bezpecne.
        LOG_WARN("tasks", "job %u '%s' failed: %s", static_cast<unsigned>(record->id),
                 record->spec.label.c_str(), record->error_text.c_str());
    }
    {
        std::lock_guard<std::mutex> lock(core->mutex);
        --core->live_threads;
        if (record->spec.may_abandon) --core->live_abandonable;
    }
    core->changed.notify_all();   // posledni cin vlakna
}

// ---- JobContext -------------------------------------------------------------------------------

JobContext::JobContext(int threads) { threads_.store(threads < 1 ? 1 : threads, std::memory_order_release); }

JobContext::~JobContext() = default;

void JobContext::setTotal(int64_t total) {
    std::lock_guard<std::mutex> lock(mutex_);
    progress_.total = total < 0 ? 0 : total;
}

void JobContext::setDone(int64_t done) {
    std::lock_guard<std::mutex> lock(mutex_);
    progress_.done = done;
}

void JobContext::step(int64_t count) {
    std::lock_guard<std::mutex> lock(mutex_);
    progress_.done += count;
}

void JobContext::setPhase(const std::string& phase) {
    std::lock_guard<std::mutex> lock(mutex_);
    hooks::setProgressPhase(progress_, phase.c_str());
}

void JobContext::setMessage(const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    hooks::setProgressMessage(progress_, message.c_str());
}

void JobContext::setValue(const char* key, double value) {
    std::lock_guard<std::mutex> lock(mutex_);
    hooks::setProgressValue(progress_, key, value);
}

void JobContext::setLogPath(const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);
    log_path_ = path;
}

hooks::Progress JobContext::progress() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return progress_;
}

std::string JobContext::logPath() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return log_path_;
}

void JobContext::requestCancel() {
    cancel_.store(true, std::memory_order_release);
    // Hacek se vola pod zamkem hacku: setCancelHook({}) tak pocka, az volani skonci.
    std::lock_guard<std::mutex> lock(hook_mutex_);
    if (hook_) hook_();
}

void JobContext::setCancelHook(std::function<void()> hook) {
    std::function<void()> old;
    {
        std::lock_guard<std::mutex> lock(hook_mutex_);
        old = std::move(hook_);
        hook_ = std::move(hook);
    }
    // `old` zanikne mimo zamek.
}

void JobContext::idleBegin() {
    if (!link_) return;
    std::shared_ptr<JobManager::Core> core = link_->core.lock();
    if (!core) return;
    {
        std::lock_guard<std::mutex> lock(core->mutex);
        Record& record = *link_->record;
        if (record.idle || record.granted_threads == 0) return;
        record.idle = true;
        core->used_threads -= record.granted_threads;
        JobManager::Core::scheduleLocked(core);   // uvolneny rozpocet muze spustit cekajici ulohu
    }
    core->changed.notify_all();
}

void JobContext::idleEnd() {
    if (!link_) return;
    std::shared_ptr<JobManager::Core> core = link_->core.lock();
    if (!core) return;
    assert(!isGuiThread() && "JobContext::idleEnd() blokuje - ne z GUI vlakna");
    std::unique_lock<std::mutex> lock(core->mutex);
    Record& record = *link_->record;
    if (!record.idle) return;
    ++core->resume_waiters;
    // Strop se mohl mezitim snizit pod prideleny pocet: pak staci, ze nikdo jiny nepocita.
    core->changed.wait(lock, [&] {
        return core->used_threads + record.granted_threads <= core->max_parallel || core->used_threads == 0;
    });
    --core->resume_waiters;
    record.idle = false;
    core->takeThreadsLocked(record.granted_threads);
    JobManager::Core::scheduleLocked(core);   // fronta cekala, az se probouzejici uloha usadi
}

// ---- pomocne vysledky -------------------------------------------------------------------------

JobResult cancelledResult() {
    JobResult result;
    result.error = makeError(ErrorCode::Cancelled, "cancelled");
    return result;
}

JobResult failedResult(ErrorCode code, std::string message) {
    JobResult result;
    result.error = makeError(code == ErrorCode::Ok ? ErrorCode::Internal : code, std::move(message));
    return result;
}

// ---- JobManager -------------------------------------------------------------------------------

JobManager::JobManager(int max_parallel) : core_(std::make_shared<Core>()) {
    core_->max_parallel = max_parallel > 0 ? max_parallel : defaultThreadLimit();
}

JobManager::~JobManager() {
    requestShutdown();
    std::unique_lock<std::mutex> lock(core_->mutex);
    // Ulohy, ktere se nesmeji opustit: ceka se bez limitu.
    core_->changed.wait(lock, [&] { return core_->live_threads - core_->live_abandonable <= 0; });
    // Ulohy s may_abandon: nejvys limit, pak je nechame dobehnout same (drzi si Core).
    const auto limit = std::chrono::milliseconds(core_->abandon_timeout_ms);
    const bool all_done = core_->changed.wait_for(lock, limit, [&] { return core_->live_threads == 0; });
    if (!all_done) {
        LOG_WARN("tasks", "abandoning %d job thread(s) at shutdown", core_->live_threads);
    }
}

void JobManager::setMaxParallel(int max_parallel) {
    {
        std::lock_guard<std::mutex> lock(core_->mutex);
        core_->max_parallel = max_parallel < 1 ? 1 : max_parallel;
        Core::scheduleLocked(core_);
    }
    core_->changed.notify_all();
}

int JobManager::maxParallel() const {
    std::lock_guard<std::mutex> lock(core_->mutex);
    return core_->max_parallel;
}

void JobManager::setKindLimit(const std::string& kind, int max_running) {
    std::lock_guard<std::mutex> lock(core_->mutex);
    if (max_running <= 0) core_->kind_limits.erase(kind);
    else core_->kind_limits[kind] = max_running;
    Core::scheduleLocked(core_);
}

void JobManager::setAbandonTimeoutMs(int timeout_ms) {
    std::lock_guard<std::mutex> lock(core_->mutex);
    core_->abandon_timeout_ms = timeout_ms < 0 ? 0 : timeout_ms;
}

Result<hooks::JobId> JobManager::submit(const JobSpec& spec, JobFn fn, DoneFn on_done) {
    if (!fn) return makeError(ErrorCode::InvalidArgument, "job function is empty");

    std::lock_guard<std::mutex> lock(core_->mutex);
    if (core_->shutdown) return makeError(ErrorCode::Cancelled, "job manager is shutting down");

    if (spec.reject_if_busy) {
        // Kolize s kteroukoli nedokoncenou ulohou (bezici i cekajici) = hned Busy.
        for (const RecordPtr& other : core_->jobs) {
            if (hooks::jobFinished(other->state)) continue;
            for (const std::string& held : other->spec.locks) {
                for (const std::string& wanted : spec.locks) {
                    if (held == wanted) {
                        return makeError(ErrorCode::Busy, "'" + wanted + "' is locked by job " +
                                                              std::to_string(other->id) + " (" + other->spec.label + ")");
                    }
                }
            }
        }
    }

    // "Posledni vyhrava": cekajici ulohy se stejnym klicem se zrusi; bezici dobehne.
    if (!spec.replace_key.empty()) {
        for (const RecordPtr& other : core_->jobs) {
            if (other->state == hooks::JobState::Queued && other->spec.replace_key == spec.replace_key) {
                core_->cancelQueuedLocked(other, "replaced by a newer request");
            }
        }
    }

    RecordPtr record = std::make_shared<Record>();
    record->id = core_->next_id++;
    if (core_->next_id == 0) core_->next_id = 1;   // 0 znamena "zadna uloha"
    record->spec = spec;
    record->fn = std::move(fn);
    record->on_done = std::move(on_done);
    record->context.id_ = record->id;
    record->context.link_ = std::make_unique<JobContext::ManagerLink>();
    record->context.link_->core = core_;
    record->context.link_->record = record.get();
    core_->jobs.push_back(record);

    Core::scheduleLocked(core_);
    return record->id;
}

void JobManager::cancel(hooks::JobId id) {
    RecordPtr running;
    {
        std::lock_guard<std::mutex> lock(core_->mutex);
        for (const RecordPtr& record : core_->jobs) {
            if (record->id != id) continue;
            if (record->state == hooks::JobState::Queued) {
                core_->cancelQueuedLocked(record, "cancelled");
            } else if (record->state == hooks::JobState::Running && record->spec.cancellable) {
                record->state = hooks::JobState::Cancelling;
                record->cancel_requested = true;
                running = record;
            }
            break;
        }
    }
    // Priznak a hacek mimo zamek spravce (hacek smi brat vlastni zamky).
    if (running) running->context.requestCancel();
}

void JobManager::cancelAll() {
    std::vector<RecordPtr> running;
    {
        std::lock_guard<std::mutex> lock(core_->mutex);
        for (const RecordPtr& record : core_->jobs) {
            if (record->state == hooks::JobState::Queued) {
                core_->cancelQueuedLocked(record, "cancelled");
            } else if (record->state == hooks::JobState::Running && record->spec.cancellable) {
                record->state = hooks::JobState::Cancelling;
                record->cancel_requested = true;
                running.push_back(record);
            }
        }
    }
    for (const RecordPtr& record : running) record->context.requestCancel();
}

void JobManager::dismiss(hooks::JobId id) {
    std::lock_guard<std::mutex> lock(core_->mutex);
    auto it = std::find_if(core_->jobs.begin(), core_->jobs.end(), [&](const RecordPtr& record) {
        return record->id == id && record->delivered && hooks::jobFinished(record->state);
    });
    if (it != core_->jobs.end()) core_->jobs.erase(it);
}

void JobManager::list(std::vector<hooks::JobInfo>& out) const {
    out.clear();
    std::lock_guard<std::mutex> lock(core_->mutex);
    out.reserve(core_->jobs.size());
    for (const RecordPtr& record : core_->jobs) out.push_back(core_->infoLocked(*record));
}

hooks::LockInfo JobManager::lockOf(const std::string& data_key) const {
    hooks::LockInfo info;
    std::lock_guard<std::mutex> lock(core_->mutex);
    if (const Record* holder = core_->lockHolderLocked({data_key}, nullptr)) {
        info.locked = true;
        info.job = holder->id;
        info.job_label = holder->spec.label;
    }
    return info;
}

int JobManager::pump() {
    // Pod zamkem jen vyzvedneme dokoncene ulohy a pripravime jejich snimky.
    struct Delivery {
        hooks::JobInfo info;
        JobResult      result;
        DoneFn         on_done;
    };
    std::vector<Delivery> deliveries;
    {
        std::lock_guard<std::mutex> lock(core_->mutex);
        deliveries.reserve(core_->finished.size());
        for (const RecordPtr& record : core_->finished) {
            Delivery delivery;
            delivery.info = core_->infoLocked(*record);
            delivery.result = record->result;
            delivery.on_done = std::move(record->on_done);
            record->on_done = nullptr;
            record->delivered = true;
            deliveries.push_back(std::move(delivery));
            // Uspesne a zrusene ulohy ze seznamu mizi; chyba zustava, dokud ji uzivatel neodklidi.
            if (record->state != hooks::JobState::Failed) {
                auto it = std::find(core_->jobs.begin(), core_->jobs.end(), record);
                if (it != core_->jobs.end()) core_->jobs.erase(it);
            }
        }
        core_->finished.clear();
    }
    // on_done bez zamku: smi volat submit(), cancel(), list() i pump().
    for (Delivery& delivery : deliveries) {
        if (delivery.on_done) delivery.on_done(delivery.info, delivery.result);
    }
    return static_cast<int>(deliveries.size());
}

bool JobManager::idle() const {
    std::lock_guard<std::mutex> lock(core_->mutex);
    for (const RecordPtr& record : core_->jobs) {
        if (!hooks::jobFinished(record->state)) return false;
    }
    return true;
}

void JobManager::requestShutdown() {
    {
        std::lock_guard<std::mutex> lock(core_->mutex);
        core_->shutdown = true;
    }
    cancelAll();
}

bool JobManager::waitShutdown(int timeout_ms) {
    std::unique_lock<std::mutex> lock(core_->mutex);
    auto done = [&] { return core_->live_threads == 0; };
    if (timeout_ms < 0) {
        core_->changed.wait(lock, done);
        return true;
    }
    return core_->changed.wait_for(lock, std::chrono::milliseconds(timeout_ms), done);
}

int JobManager::usedThreads() const {
    std::lock_guard<std::mutex> lock(core_->mutex);
    return core_->used_threads;
}

int JobManager::peakThreads() const {
    std::lock_guard<std::mutex> lock(core_->mutex);
    return core_->peak_threads;
}

}  // namespace ithaca::tasks
