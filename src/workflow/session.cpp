// @component workflow
// @purpose   Implementace relace workflow: soubory kroku podle propojeni, pamet hlavicek, stavy, otevirani kroku.
// @depends   -
// @thread    gui
#include <ithaca/workflow/session.h>

#include <set>
#include <utility>

namespace ithaca::workflow {

namespace {

const Slot* findSlot(const std::vector<Slot>& slots, const std::string& role) {
    for (const Slot& slot : slots) {
        if (slot.role == role) return &slot;
    }
    return nullptr;
}

}  // namespace

Session::Session(io::Vfs& vfs, const StepRegistry& registry, tasks::JobManager& jobs, int watch_interval_ms)
    : vfs_(vfs), registry_(registry), jobs_(jobs), watch_interval_ms_(watch_interval_ms) {}

Session::~Session() {
    for (Entry& entry : entries_) {
        if (entry.opened) entry.step->close();
        entry.opened = false;
    }
}

Session::Entry* Session::find(const std::string& id) {
    for (Entry& entry : entries_) {
        if (entry.info.id == id) return &entry;
    }
    return nullptr;
}

const Session::Entry* Session::find(const std::string& id) const {
    for (const Entry& entry : entries_) {
        if (entry.info.id == id) return &entry;
    }
    return nullptr;
}

Status Session::configure(const SessionSpec& spec) {
    if (spec.project_dir.empty()) return makeError(ErrorCode::InvalidArgument, "project directory is empty");
    const Status registry_ok = registry_.check();
    if (!registry_ok.ok()) return registry_ok;
    const Status links_ok = registry_.checkLinks(spec.links);
    if (!links_ok.ok()) return links_ok;
    // Vnejsi zdroje se overi PRED jakoukoli zmenou relace: pri chybe zustane relace, jak byla.
    for (const auto& [step_id, roles] : spec.sources) {
        if (!registry_.has(step_id)) return makeError(ErrorCode::InvalidArgument, "source for unknown step '" + step_id + "'");
        const std::vector<Slot> slots = registry_.inputsOf(step_id);
        for (const auto& [role, files] : roles) {
            if (findSlot(slots, role) == nullptr) {
                return makeError(ErrorCode::InvalidArgument, "step '" + step_id + "' has no input '" + role + "'");
            }
        }
    }

    // Nova sestava: stare kroky zavrit, sledovani zalozit znovu.
    for (Entry& entry : entries_) {
        if (entry.opened) entry.step->close();
    }
    entries_.clear();
    headers_.clear();
    nodes_ = registry_.steps();

    // 1. Kroky a jejich vlastni soubory (vystupy, pracovni slozka).
    for (const StepNode& node : nodes_) {
        Entry entry;
        entry.info = node.info;
        entry.step = registry_.create(node.info.id);
        if (!entry.step) return makeError(ErrorCode::Internal, "cannot create step '" + node.info.id + "'");
        entry.inputs = entry.step->inputs();
        entry.outputs = entry.step->outputs();
        const std::string step_dir = vfs_.join(spec.project_dir, node.info.id);
        entry.paths.work_dir = vfs_.join(step_dir, "work");
        for (const Slot& slot : entry.outputs) {
            entry.paths.outputs[slot.role] = vfs_.join(step_dir, slot.role + ".artifact.json");
        }
        entries_.push_back(std::move(entry));
    }

    // 2. Vnejsi zdroje (soubory, ktere nevyrabi zadny krok).
    for (const auto& [step_id, roles] : spec.sources) {
        Entry* entry = find(step_id);
        for (const auto& [role, files] : roles) {
            for (const std::string& path : files) entry->paths.inputs[role].push_back(path);
        }
    }

    // 3. Propojeni: vystup jednoho kroku je vstupem druheho (v poradi seznamu propojeni).
    for (const Link& link : spec.links) {
        const Entry* from = find(link.from_step);
        Entry* to = find(link.to_step);
        to->paths.inputs[link.to_role].push_back(from->paths.outputs.at(link.from_role));
    }

    // 4. Sledovani vsech souboru jednim Watcherem a prvni cteni hlavicek.
    watcher_ = std::make_unique<artifact::Watcher>(vfs_, watch_interval_ms_);
    std::set<std::string> watched;
    for (const Entry& entry : entries_) {
        for (const auto& [role, files] : entry.paths.inputs) {
            for (const std::string& path : files) watched.insert(path);
        }
        for (const auto& [role, path] : entry.paths.outputs) watched.insert(path);
    }
    for (const std::string& path : watched) watcher_->watch(path);
    refreshNow();
    return okStatus();
}

const StepPaths* Session::paths(const std::string& id) const {
    const Entry* entry = find(id);
    return entry ? &entry->paths : nullptr;
}

void Session::applyChange(const artifact::Change& change) {
    switch (change.kind) {
        case artifact::ChangeKind::Updated:
        case artifact::ChangeKind::Added: {   // novy soubor ve sledovane slozce = jako zmena
            CachedHeader cached;
            cached.valid = true;
            cached.header = change.header;
            headers_[change.path] = std::move(cached);
            break;
        }
        case artifact::ChangeKind::Removed:
            headers_.erase(change.path);
            break;
        case artifact::ChangeKind::Invalid: {
            CachedHeader cached;
            cached.error = errorText(change.error);
            headers_[change.path] = std::move(cached);
            break;
        }
    }
}

int Session::recompute() {
    int changed = 0;
    for (Entry& entry : entries_) {
        StepFlags flags;
        flags.running = entry.running;
        flags.failure = entry.failure;
        flags.blocked = entry.step->blockedReason();   // vlakno GUI: krok necte disk
        StepStatus status = evaluateStep(entry.inputs, entry.outputs, entry.paths, headers_, flags);
        if (status.state != entry.status.state || status.reason != entry.status.reason ||
            status.freshness != entry.status.freshness) {
            ++changed;
        }
        entry.status = std::move(status);
    }
    return changed;
}

int Session::pump() {
    if (!watcher_) return 0;
    artifact::Change change;
    while (watcher_->poll(change)) applyChange(change);   // jen kratky zamek fronty, zadny disk
    return recompute();
}

int Session::refreshNow() {
    if (!watcher_) return 0;
    watcher_->scanNow();   // cte disk na volajicim vlakne
    return pump();
}

StepStatus Session::status(const std::string& id) const {
    const Entry* entry = find(id);
    if (entry == nullptr) {
        StepStatus unknown;
        unknown.state = StepState::Blocked;
        unknown.reason = "unknown step '" + id + "'";
        return unknown;
    }
    return entry->status;
}

void Session::setRunning(const std::string& id, bool running) {
    if (Entry* entry = find(id)) {
        entry->running = running;
        recompute();
    }
}

void Session::setFailed(const std::string& id, const std::string& reason) {
    if (Entry* entry = find(id)) {
        entry->failure = reason;
        recompute();
    }
}

Result<IWorkflowStep*> Session::open(const std::string& id) {
    Entry* entry = find(id);
    if (entry == nullptr) return makeError(ErrorCode::NotFound, "unknown step '" + id + "'");
    if (entry->opened) return entry->step.get();

    // Otevreny krok dostane vlastni Watcher: zmeny svych vstupu si vyzveda sam a relaci je nebere.
    entry->watcher = std::make_unique<artifact::Watcher>(vfs_, watch_interval_ms_);
    entry->context = std::make_unique<StepContext>(vfs_, jobs_, *entry->watcher);
    static_cast<StepPaths&>(*entry->context) = entry->paths;
    vfs_.makeDirs(entry->paths.work_dir);
    const Status opened = entry->step->open(*entry->context);
    if (!opened.ok()) {
        entry->context.reset();
        entry->watcher.reset();
        return opened;
    }
    entry->opened = true;
    return entry->step.get();
}

void Session::close(const std::string& id) {
    Entry* entry = find(id);
    if (entry == nullptr || !entry->opened) return;
    entry->step->close();
    entry->opened = false;
    entry->context.reset();
    entry->watcher.reset();
}

IWorkflowStep* Session::step(const std::string& id) const {
    const Entry* entry = find(id);
    return entry ? entry->step.get() : nullptr;
}

bool Session::isOpen(const std::string& id) const {
    const Entry* entry = find(id);
    return entry != nullptr && entry->opened;
}

}  // namespace ithaca::workflow
