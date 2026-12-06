// @component workflow
// @purpose   Implementace vypoctu stavu kroku z hlavicek artefaktu a cteni hlavicek z disku.
// @depends   core, io, artifact
// @thread    any
#include <ithaca/workflow/state.h>

#include <utility>

namespace ithaca::workflow {

std::string inputKey(const std::string& role, size_t index, bool many) {
    if (!many) return role;
    return role + "#" + std::to_string(index);
}

artifact::InputRef makeInputRef(const Slot& slot, size_t index, const std::string& path,
                                const artifact::Header& input) {
    return artifact::makeInputRef(inputKey(slot.role, index, slot.many), path, input);
}

StepStatus evaluateStep(const std::vector<Slot>& inputs, const std::vector<Slot>& outputs,
                        const StepPaths& paths, const HeaderCache& headers, const StepFlags& flags) {
    StepStatus status;

    // ---- vstupy: jsou vsechny povinne k dispozici a ve spravnem formatu? -----------------------
    std::vector<artifact::CurrentInput> current;   // dnesni vstupy pro artifact::freshness
    std::string blocked = flags.blocked;           // vlastni duvod kroku ma prednost
    auto block = [&](std::string reason) {
        if (blocked.empty()) blocked = std::move(reason);   // hlasi se prvni problem
    };
    for (const Slot& slot : inputs) {
        auto found = paths.inputs.find(slot.role);
        const std::vector<std::string> empty;
        const std::vector<std::string>& files = found == paths.inputs.end() ? empty : found->second;
        if (files.empty()) {
            if (!slot.optional) block("input '" + slot.role + "' is not connected");
            continue;
        }
        if (!slot.many && files.size() > 1) {
            block("input '" + slot.role + "' accepts one source, " + std::to_string(files.size()) + " are connected");
            continue;
        }
        for (size_t index = 0; index < files.size(); ++index) {
            artifact::CurrentInput input;
            input.role = inputKey(slot.role, index, slot.many);
            auto cached = headers.find(files[index]);
            if (cached == headers.end()) {
                if (!slot.optional) block("input '" + slot.role + "' is missing (" + files[index] + ")");
            } else if (!cached->second.valid) {
                block("input '" + slot.role + "' cannot be read: " + cached->second.error);
            } else {
                const Status type = artifact::checkType(cached->second.header, slot.type);
                if (!type.ok()) block("input '" + slot.role + "': " + type.message);
                else input.header = &cached->second.header;
            }
            current.push_back(std::move(input));
        }
    }

    // ---- vystupy: existuji, jsou cerstve, jsou final? ------------------------------------------
    int existing = 0;
    int missing = 0;
    bool any_draft = false;
    std::string stale_reason;
    bool invalid = false;
    for (const Slot& slot : outputs) {
        auto path = paths.outputs.find(slot.role);
        auto cached = path == paths.outputs.end() ? headers.end() : headers.find(path->second);
        if (cached == headers.end()) {
            if (!slot.optional) ++missing;
            continue;
        }
        ++existing;
        if (!cached->second.valid) {
            invalid = true;
            if (stale_reason.empty()) stale_reason = "output '" + slot.role + "' cannot be read: " + cached->second.error;
            continue;
        }
        const artifact::Header& header = cached->second.header;
        const artifact::Freshness freshness = artifact::freshness(&header, current);
        if (freshness == artifact::Freshness::Invalid) invalid = true;
        if (freshness != artifact::Freshness::Fresh && stale_reason.empty()) {
            stale_reason = "output '" + slot.role + "' was computed from other inputs than those on disk";
        }
        if (header.status == artifact::State::Draft) any_draft = true;
    }
    if (existing == 0) status.freshness = artifact::Freshness::Missing;
    else if (invalid) status.freshness = artifact::Freshness::Invalid;
    else if (!stale_reason.empty()) status.freshness = artifact::Freshness::Stale;
    else status.freshness = artifact::Freshness::Fresh;

    // ---- stav zalozky -------------------------------------------------------------------------
    if (flags.running) {
        status.state = StepState::Running;
    } else if (!flags.failure.empty()) {
        status.state = StepState::Failed;
        status.reason = flags.failure;
    } else if (!blocked.empty()) {
        status.state = StepState::Blocked;
        status.reason = blocked;
    } else if (existing == 0) {
        status.state = StepState::Ready;
    } else if (!stale_reason.empty()) {
        status.state = StepState::Stale;
        status.reason = stale_reason;
    } else if (any_draft || missing > 0) {
        status.state = StepState::Draft;
        status.reason = any_draft ? "output is a draft" : "some outputs are not written yet";
    } else {
        status.state = StepState::Done;
    }
    return status;
}

void readHeaders(io::Vfs& vfs, const StepPaths& paths, HeaderCache& out) {
    auto read_one = [&](const std::string& path) {
        Result<artifact::Header> header = artifact::readHeader(vfs, path);
        if (header.ok()) {
            CachedHeader cached;
            cached.valid = true;
            cached.header = header.take();
            out[path] = std::move(cached);
        } else if (header.error().code == ErrorCode::NotFound) {
            out.erase(path);                       // soubor neni = zadny zaznam
        } else {
            CachedHeader cached;
            cached.error = errorText(header.error());
            out[path] = std::move(cached);
        }
    };
    for (const auto& [role, files] : paths.inputs) {
        for (const std::string& path : files) read_one(path);
    }
    for (const auto& [role, path] : paths.outputs) read_one(path);
}

StepState defaultState(const IWorkflowStep& step, const StepContext& context, bool running, std::string* reason) {
    HeaderCache headers;
    readHeaders(context.vfs, context, headers);
    StepFlags flags;
    flags.running = running;
    flags.blocked = step.blockedReason();
    StepStatus status = evaluateStep(step.inputs(), step.outputs(), context, headers, flags);
    if (reason) *reason = status.reason;
    return status.state;
}

}  // namespace ithaca::workflow
