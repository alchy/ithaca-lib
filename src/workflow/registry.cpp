// @component workflow
// @purpose   Implementace registru kroku: prihlaseni, strom podzalozek, kontrola propojeni vystup -> vstup.
// @depends   core
// @thread    any
#include <ithaca/workflow/registry.h>

#include <algorithm>
#include <map>
#include <set>
#include <utility>

namespace ithaca::workflow {

namespace {

// Poradi sourozencu: podle `order`, pri shode podle id (stabilni vypis).
bool siblingLess(const StepInfo& a, const StepInfo& b) {
    if (a.order != b.order) return a.order < b.order;
    return a.id < b.id;
}

const Slot* findSlot(const std::vector<Slot>& slots, const std::string& role) {
    for (const Slot& slot : slots) {
        if (slot.role == role) return &slot;
    }
    return nullptr;
}

std::string linkText(const Link& link) {
    return link.from_step + "." + link.from_role + " -> " + link.to_step + "." + link.to_role;
}

std::string typeText(const artifact::ArtifactType& type) {
    return "'" + type.format + "' v" + std::to_string(type.version_min) + "-" + std::to_string(type.version_max);
}

}  // namespace

void StepRegistry::install(const std::function<void(Registrar&)>& install_fn) {
    if (install_fn) install_fn(*this);
}

void StepRegistry::addStep(std::string id, Factory factory) {
    if (id.empty()) {
        install_errors_.push_back("step with an empty id");
        return;
    }
    if (!factory) {
        install_errors_.push_back("step '" + id + "' has no factory");
        return;
    }
    if (find(id) != nullptr) {
        install_errors_.push_back("step '" + id + "' is registered twice");
        return;
    }
    // Jedna zkusebni instance: identita a kontrakty se ctou jen jednou a pak se nemeni.
    std::unique_ptr<IWorkflowStep> probe = factory();
    if (!probe) {
        install_errors_.push_back("factory of step '" + id + "' returned null");
        return;
    }
    Entry entry;
    entry.info = probe->info();
    entry.inputs = probe->inputs();
    entry.outputs = probe->outputs();
    entry.factory = std::move(factory);
    if (entry.info.id != id) {
        install_errors_.push_back("step registered as '" + id + "' reports id '" + entry.info.id + "'");
        return;
    }
    entries_.push_back(std::move(entry));
}

const StepRegistry::Entry* StepRegistry::find(const std::string& id) const {
    for (const Entry& entry : entries_) {
        if (entry.info.id == id) return &entry;
    }
    return nullptr;
}

Status StepRegistry::check() const {
    std::vector<std::string> problems = install_errors_;
    for (const Entry& entry : entries_) {
        if (entry.info.parent.empty()) continue;
        if (find(entry.info.parent) == nullptr) {
            problems.push_back("step '" + entry.info.id + "' has unknown parent '" + entry.info.parent + "'");
            continue;
        }
        // Cyklus rodicu: jdeme nahoru nejvys tolikrat, kolik je kroku.
        const Entry* current = &entry;
        size_t hops = 0;
        while (current != nullptr && !current->info.parent.empty() && hops <= entries_.size()) {
            current = find(current->info.parent);
            ++hops;
        }
        if (hops > entries_.size()) problems.push_back("step '" + entry.info.id + "' is in a parent cycle");
    }
    // Opakovana role v ramci vstupu nebo vystupu jednoho kroku.
    for (const Entry& entry : entries_) {
        for (const std::vector<Slot>* slots : {&entry.inputs, &entry.outputs}) {
            std::set<std::string> roles;
            for (const Slot& slot : *slots) {
                if (!roles.insert(slot.role).second) {
                    problems.push_back("step '" + entry.info.id + "' declares role '" + slot.role + "' twice");
                }
            }
        }
    }
    if (problems.empty()) return okStatus();
    std::string text;
    for (const std::string& problem : problems) {
        if (!text.empty()) text += "; ";
        text += problem;
    }
    return makeError(ErrorCode::InvalidArgument, text);
}

std::vector<StepInfo> StepRegistry::children(const std::string& parent) const {
    std::vector<StepInfo> result;
    for (const Entry& entry : entries_) {
        if (entry.info.parent == parent) result.push_back(entry.info);
    }
    std::sort(result.begin(), result.end(), siblingLess);
    return result;
}

std::vector<StepNode> StepRegistry::steps() const {
    std::vector<StepNode> result;
    std::set<std::string> visited;
    // Pruchod do hloubky od hlavnich kroku; `visited` chrani pred cyklem rodicu.
    std::function<void(const std::string&, int)> visit = [&](const std::string& parent, int depth) {
        for (const StepInfo& info : children(parent)) {
            if (!visited.insert(info.id).second) continue;
            result.push_back(StepNode{info, depth});
            visit(info.id, depth + 1);
        }
    };
    visit(std::string(), 0);
    // Kroky s neznamym rodicem (nebo v cyklu) by jinak zmizely: pridaji se na konec jako hlavni.
    std::vector<StepInfo> orphans;
    for (const Entry& entry : entries_) {
        if (visited.count(entry.info.id) == 0) orphans.push_back(entry.info);
    }
    std::sort(orphans.begin(), orphans.end(), siblingLess);
    for (const StepInfo& info : orphans) {
        if (!visited.insert(info.id).second) continue;
        result.push_back(StepNode{info, 0});
        visit(info.id, 1);
    }
    return result;
}

bool StepRegistry::has(const std::string& id) const { return find(id) != nullptr; }

std::vector<Slot> StepRegistry::inputsOf(const std::string& id) const {
    const Entry* entry = find(id);
    return entry ? entry->inputs : std::vector<Slot>();
}

std::vector<Slot> StepRegistry::outputsOf(const std::string& id) const {
    const Entry* entry = find(id);
    return entry ? entry->outputs : std::vector<Slot>();
}

std::unique_ptr<IWorkflowStep> StepRegistry::create(const std::string& id) const {
    const Entry* entry = find(id);
    return entry ? entry->factory() : nullptr;
}

Status StepRegistry::checkLinks(const std::vector<Link>& links) const {
    std::map<std::pair<std::string, std::string>, int> sources_per_input;
    std::map<std::string, std::vector<std::string>> next;   // krok -> kroky, ktere z nej ctou

    for (const Link& link : links) {
        const Entry* from = find(link.from_step);
        const Entry* to = find(link.to_step);
        if (from == nullptr) return makeError(ErrorCode::InvalidArgument, "link " + linkText(link) + ": unknown step '" + link.from_step + "'");
        if (to == nullptr) return makeError(ErrorCode::InvalidArgument, "link " + linkText(link) + ": unknown step '" + link.to_step + "'");
        const Slot* output = findSlot(from->outputs, link.from_role);
        const Slot* input = findSlot(to->inputs, link.to_role);
        if (output == nullptr) {
            return makeError(ErrorCode::InvalidArgument,
                             "link " + linkText(link) + ": step '" + link.from_step + "' has no output '" + link.from_role + "'");
        }
        if (input == nullptr) {
            return makeError(ErrorCode::InvalidArgument,
                             "link " + linkText(link) + ": step '" + link.to_step + "' has no input '" + link.to_role + "'");
        }
        // Format musi byt stejny a rozsahy verzi se musi prekryvat.
        const bool versions_overlap = output->type.version_min <= input->type.version_max &&
                                      input->type.version_min <= output->type.version_max;
        if (output->type.format != input->type.format || !versions_overlap) {
            return makeError(ErrorCode::Format, "link " + linkText(link) + ": output is " + typeText(output->type) +
                                                    ", input expects " + typeText(input->type));
        }
        const int count = ++sources_per_input[{link.to_step, link.to_role}];
        if (count > 1 && !input->many) {
            return makeError(ErrorCode::InvalidArgument, "link " + linkText(link) + ": input '" + link.to_role +
                                                             "' accepts one source, several are linked");
        }
        next[link.from_step].push_back(link.to_step);
    }

    // Cyklus mezi kroky (krok by cekal na vlastni vystup): pruchod do hloubky s barvami.
    std::map<std::string, int> color;   // 0 = nenavstiveno, 1 = rozpracovano, 2 = hotovo
    std::function<bool(const std::string&)> has_cycle = [&](const std::string& id) {
        color[id] = 1;
        for (const std::string& follower : next[id]) {
            if (color[follower] == 1) return true;
            if (color[follower] == 0 && has_cycle(follower)) return true;
        }
        color[id] = 2;
        return false;
    };
    for (const Entry& entry : entries_) {
        if (color[entry.info.id] == 0 && has_cycle(entry.info.id)) {
            return makeError(ErrorCode::InvalidArgument, "links form a cycle through step '" + entry.info.id + "'");
        }
    }
    return okStatus();
}

}  // namespace ithaca::workflow
