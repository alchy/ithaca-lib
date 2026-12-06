// @component workflow
// @purpose   Implementace prikazove radky kroku: rozbor argumentu, vypis kroku a stavu, beh kroku bez okna.
// @depends   core, io, artifact, tasks
// @thread    worker
#include <ithaca/workflow/cli.h>

#include <ithaca/artifact/watcher.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/workflow/state.h>
#include <ithaca/workflow/step.h>

#include <chrono>
#include <iostream>
#include <thread>
#include <utility>

namespace ithaca::workflow {

namespace {

constexpr int kExitOk = 0;
constexpr int kExitFailed = 1;
constexpr int kExitUsage = 2;

void printUsage(std::ostream& err) {
    err << "usage:\n"
           "  steps\n"
           "  state <id> --in role=path [--in ...] --out role=path [--out ...]\n"
           "  step  <id> --in role=path [--in ...] --out role=path [--out ...] [--work dir] [-- step args]\n";
}

std::string slotText(const Slot& slot) {
    std::string text = slot.role + ":" + slot.type.format + " v" + std::to_string(slot.type.version_min);
    if (slot.type.version_max != slot.type.version_min) text += "-" + std::to_string(slot.type.version_max);
    if (slot.many) text += " [many]";
    if (slot.optional) text += " [optional]";
    return text;
}

int listSteps(const StepRegistry& registry, std::ostream& out) {
    for (const StepNode& node : registry.steps()) {
        out << std::string(static_cast<size_t>(node.depth) * 2, ' ') << node.info.id << "  \"" << node.info.title << "\"";
        if (!node.info.version.empty()) out << "  " << node.info.version;
        out << "\n";
        const std::string indent(static_cast<size_t>(node.depth) * 2 + 4, ' ');
        for (const Slot& slot : registry.inputsOf(node.info.id)) out << indent << "in   " << slotText(slot) << "\n";
        for (const Slot& slot : registry.outputsOf(node.info.id)) out << indent << "out  " << slotText(slot) << "\n";
    }
    return kExitOk;
}

// Rozebrane argumenty prikazu `state` a `step`.
struct Parsed {
    StepPaths                paths;
    std::vector<std::string> step_args;
};

// "role=cesta" -> dvojice. false = spatny tvar.
bool splitAssignment(const std::string& text, std::string& role, std::string& path) {
    const size_t equals = text.find('=');
    if (equals == std::string::npos || equals == 0 || equals + 1 >= text.size()) return false;
    role = text.substr(0, equals);
    path = text.substr(equals + 1);
    return true;
}

// Rozebere argumenty za id kroku. Chyba = text v `error`.
bool parseArguments(const std::vector<std::string>& args, size_t first, const std::vector<Slot>& inputs,
                    const std::vector<Slot>& outputs, Parsed& parsed, std::string& error) {
    auto has_role = [](const std::vector<Slot>& slots, const std::string& role) {
        for (const Slot& slot : slots) {
            if (slot.role == role) return true;
        }
        return false;
    };
    for (size_t i = first; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "--") {
            parsed.step_args.assign(args.begin() + static_cast<std::ptrdiff_t>(i) + 1, args.end());
            break;
        }
        if (arg != "--in" && arg != "--out" && arg != "--work") {
            error = "unknown argument '" + arg + "'";
            return false;
        }
        if (i + 1 >= args.size()) {
            error = "argument '" + arg + "' needs a value";
            return false;
        }
        const std::string& value = args[++i];
        if (arg == "--work") {
            parsed.paths.work_dir = value;
            continue;
        }
        std::string role, path;
        if (!splitAssignment(value, role, path)) {
            error = "expected role=path after '" + arg + "', got '" + value + "'";
            return false;
        }
        if (arg == "--in") {
            if (!has_role(inputs, role)) {
                error = "step has no input '" + role + "'";
                return false;
            }
            parsed.paths.inputs[role].push_back(path);
        } else {
            if (!has_role(outputs, role)) {
                error = "step has no output '" + role + "'";
                return false;
            }
            if (parsed.paths.outputs.count(role) != 0) {
                error = "output '" + role + "' is given twice";
                return false;
            }
            parsed.paths.outputs[role] = path;
        }
    }
    return true;
}

}  // namespace

bool pumpUntil(tasks::JobManager& jobs, const std::function<bool()>& done, int timeout_ms) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    for (;;) {
        jobs.pump();
        if (done()) return true;
        if (timeout_ms >= 0 && std::chrono::steady_clock::now() >= deadline) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

int runStepCli(const StepRegistry& registry, const std::vector<std::string>& args, io::Vfs& vfs,
               std::ostream& out, std::ostream& err) {
    if (args.empty()) {
        printUsage(err);
        return kExitUsage;
    }
    const std::string& command = args[0];
    if (command == "steps") return listSteps(registry, out);
    if (command != "step" && command != "state") {
        err << "unknown command '" << command << "'\n";
        printUsage(err);
        return kExitUsage;
    }
    if (args.size() < 2) {
        err << "command '" << command << "' needs a step id\n";
        printUsage(err);
        return kExitUsage;
    }
    const std::string& id = args[1];
    std::unique_ptr<IWorkflowStep> step = registry.create(id);
    if (!step) {
        err << "unknown step '" << id << "'; known steps:";
        for (const StepNode& node : registry.steps()) err << " " << node.info.id;
        err << "\n";
        return kExitUsage;
    }

    Parsed parsed;
    std::string error;
    const std::vector<Slot> outputs = step->outputs();
    if (!parseArguments(args, 2, step->inputs(), outputs, parsed, error)) {
        err << error << "\n";
        printUsage(err);
        return kExitUsage;
    }
    for (const Slot& slot : outputs) {
        if (!slot.optional && parsed.paths.outputs.count(slot.role) == 0) {
            err << "output '" << slot.role << "' is not given (--out " << slot.role << "=path)\n";
            return kExitUsage;
        }
    }
    if (parsed.paths.work_dir.empty()) {
        // Vychozi pracovni slozka: vedle prvniho vystupu.
        const std::string base = parsed.paths.outputs.empty() ? vfs.cwd() : vfs.parent(parsed.paths.outputs.begin()->second);
        parsed.paths.work_dir = vfs.join(base, "work");
    }

    // Krok dostane vlastniho spravce uloh a vlastni Watcher - nic dalsiho z aplikace nepotrebuje.
    tasks::JobManager jobs;
    artifact::Watcher watcher(vfs);
    StepContext context(vfs, jobs, watcher);
    static_cast<StepPaths&>(context) = parsed.paths;

    std::string reason;
    const StepState before = defaultState(*step, context, false, &reason);
    if (command == "state") {
        out << stepStateName(before);
        if (!reason.empty()) out << ": " << reason;
        out << "\n";
        return kExitOk;
    }

    if (before == StepState::Blocked) {
        err << "step '" << id << "' is blocked: " << reason << "\n";
        return kExitFailed;
    }
    vfs.makeDirs(context.work_dir);
    const Status opened = step->open(context);
    if (!opened.ok()) {
        err << "step '" << id << "' cannot open: " << errorText(opened) << "\n";
        return kExitFailed;
    }
    const int code = step->runHeadless(parsed.step_args);
    step->close();
    jobs.pump();   // doruceni vysledku uloh, ktere krok jeste nestihl vyzvednout

    const StepState after = defaultState(*step, context, false, &reason);
    out << "step '" << id << "': " << (code == 0 ? "ok" : "failed with code " + std::to_string(code)) << ", state "
        << stepStateName(after);
    if (!reason.empty()) out << " (" << reason << ")";
    out << "\n";
    return code == 0 ? kExitOk : kExitFailed;
}

int runStepCli(const StepRegistry& registry, int argc, char** argv) {
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);
    return runStepCli(registry, args, io::nativeVfs(), std::cout, std::cerr);
}

}  // namespace ithaca::workflow
