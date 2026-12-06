// @component workflow-tests
// @purpose   Test vypoctu stavu kroku z hlavicek artefaktu: Blocked, Ready, Draft, Done, Stale, vice zdroju na roli.
// @depends   workflow, artifact, io, tasks
#include <doctest.h>

#include "workflow_test_steps.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/workflow/state.h>

#include <string>
#include <vector>

using namespace ithaca;
using workflow::StepState;

namespace {

// Hlavicka, jakou by zapsal artifact::write (jen pole dulezita pro stav).
artifact::Header header(const std::string& format, uint64_t revision, artifact::State status = artifact::State::Final) {
    artifact::Header result;
    result.format = format;
    result.version = 1;
    result.revision = revision;
    result.status = status;
    result.fingerprint = "r" + std::to_string(revision) + "-" + format;
    return result;
}

void put(workflow::HeaderCache& cache, const std::string& path, artifact::Header value) {
    workflow::CachedHeader cached;
    cached.valid = true;
    cached.header = std::move(value);
    cache[path] = std::move(cached);
}

const std::vector<workflow::Slot> kInputs = {{"numbers", test_steps::kNumbersType, false, false},
                                             {"extra", test_steps::kNumbersType, true, true}};
const std::vector<workflow::Slot> kOutputs = {{"sum", test_steps::kSumType, false, false}};

workflow::StepPaths paths() {
    workflow::StepPaths result;
    result.inputs["numbers"] = {"/p/numbers.artifact.json"};
    result.outputs["sum"] = "/p/sum.artifact.json";
    return result;
}

}  // namespace

TEST_CASE("state: klic vstupu a odkaz na vstup u role s vice zdroji") {
    CHECK(workflow::inputKey("tracking", 0, false) == "tracking");
    CHECK(workflow::inputKey("video", 0, true) == "video#0");
    CHECK(workflow::inputKey("video", 12, true) == "video#12");

    artifact::Header input = header("test-numbers", 4);
    artifact::InputRef ref = workflow::makeInputRef(kInputs[1], 2, "../a.artifact.json", input);
    CHECK(ref.role == "extra#2");
    CHECK(ref.path == "../a.artifact.json");
    CHECK(ref.revision == 4);
    CHECK(ref.fingerprint == input.fingerprint);
    CHECK(workflow::makeInputRef(kInputs[0], 0, "x", input).role == "numbers");
}

TEST_CASE("state: Blocked s duvodem - nepropojeny, chybejici, necitelny a spatny vstup") {
    workflow::HeaderCache cache;
    workflow::StepPaths unconnected;
    unconnected.outputs["sum"] = "/p/sum.artifact.json";
    workflow::StepStatus status = workflow::evaluateStep(kInputs, kOutputs, unconnected, cache);
    CHECK(status.state == StepState::Blocked);
    CHECK(status.reason == "input 'numbers' is not connected");

    status = workflow::evaluateStep(kInputs, kOutputs, paths(), cache);
    CHECK(status.state == StepState::Blocked);
    CHECK(status.reason == "input 'numbers' is missing (/p/numbers.artifact.json)");
    CHECK(status.freshness == artifact::Freshness::Missing);

    workflow::CachedHeader broken;
    broken.error = "Format: not JSON";
    cache["/p/numbers.artifact.json"] = broken;
    status = workflow::evaluateStep(kInputs, kOutputs, paths(), cache);
    CHECK(status.state == StepState::Blocked);
    CHECK(status.reason == "input 'numbers' cannot be read: Format: not JSON");

    put(cache, "/p/numbers.artifact.json", header("something-else", 1));
    status = workflow::evaluateStep(kInputs, kOutputs, paths(), cache);
    CHECK(status.state == StepState::Blocked);
    CHECK(status.reason.find("something-else") != std::string::npos);

    // Dva zdroje na roli, ktera bere jen jeden.
    put(cache, "/p/numbers.artifact.json", header("test-numbers", 1));
    workflow::StepPaths two = paths();
    two.inputs["numbers"].push_back("/p/other.artifact.json");
    status = workflow::evaluateStep(kInputs, kOutputs, two, cache);
    CHECK(status.state == StepState::Blocked);
    CHECK(status.reason == "input 'numbers' accepts one source, 2 are connected");
}

TEST_CASE("state: Ready -> Draft -> Done -> Stale podle hlavicek") {
    workflow::HeaderCache cache;
    artifact::Header numbers = header("test-numbers", 3);
    put(cache, "/p/numbers.artifact.json", numbers);

    // Vstup je, vystup neni.
    workflow::StepStatus status = workflow::evaluateStep(kInputs, kOutputs, paths(), cache);
    CHECK(status.state == StepState::Ready);
    CHECK(status.freshness == artifact::Freshness::Missing);

    // Vystup spocitany z dnesniho vstupu, zatim rozpracovany.
    artifact::Header sum = header("test-sum", 1, artifact::State::Draft);
    sum.inputs.push_back(workflow::makeInputRef(kInputs[0], 0, "numbers.artifact.json", numbers));
    put(cache, "/p/sum.artifact.json", sum);
    status = workflow::evaluateStep(kInputs, kOutputs, paths(), cache);
    CHECK(status.state == StepState::Draft);
    CHECK(status.freshness == artifact::Freshness::Fresh);

    // Hotovy vystup.
    sum.status = artifact::State::Final;
    put(cache, "/p/sum.artifact.json", sum);
    status = workflow::evaluateStep(kInputs, kOutputs, paths(), cache);
    CHECK(status.state == StepState::Done);
    CHECK(status.reason.empty());

    // Vstup se zmenil (nova revize a otisk): vystup je zastaraly.
    put(cache, "/p/numbers.artifact.json", header("test-numbers", 4));
    status = workflow::evaluateStep(kInputs, kOutputs, paths(), cache);
    CHECK(status.state == StepState::Stale);
    CHECK(status.freshness == artifact::Freshness::Stale);
    CHECK(status.reason == "output 'sum' was computed from other inputs than those on disk");

    // Vstup zmizel: krok nema z ceho pocitat, ale stary vystup je porad videt jako zastaraly.
    cache.erase("/p/numbers.artifact.json");
    status = workflow::evaluateStep(kInputs, kOutputs, paths(), cache);
    CHECK(status.state == StepState::Blocked);
    CHECK(status.freshness == artifact::Freshness::Stale);

    // Necitelny vystup.
    put(cache, "/p/numbers.artifact.json", numbers);
    workflow::CachedHeader broken;
    broken.error = "Format: truncated";
    cache["/p/sum.artifact.json"] = broken;
    status = workflow::evaluateStep(kInputs, kOutputs, paths(), cache);
    CHECK(status.state == StepState::Stale);
    CHECK(status.freshness == artifact::Freshness::Invalid);
}

TEST_CASE("state: vice zdroju na roli - zmena, pribyti a ubyti zdroje dela vystup zastaralym") {
    workflow::HeaderCache cache;
    artifact::Header numbers = header("test-numbers", 1);
    artifact::Header extra_a = header("test-numbers", 5);
    artifact::Header extra_b = header("test-numbers", 9);
    extra_b.fingerprint = "r9-b";
    put(cache, "/p/numbers.artifact.json", numbers);
    put(cache, "/p/a.artifact.json", extra_a);
    put(cache, "/p/b.artifact.json", extra_b);
    workflow::StepPaths files = paths();
    files.inputs["extra"] = {"/p/a.artifact.json", "/p/b.artifact.json"};

    artifact::Header sum = header("test-sum", 1);
    sum.inputs.push_back(workflow::makeInputRef(kInputs[0], 0, "n", numbers));
    sum.inputs.push_back(workflow::makeInputRef(kInputs[1], 0, "a", extra_a));
    sum.inputs.push_back(workflow::makeInputRef(kInputs[1], 1, "b", extra_b));
    put(cache, "/p/sum.artifact.json", sum);
    CHECK(workflow::evaluateStep(kInputs, kOutputs, files, cache).state == StepState::Done);

    // Zmenil se DRUHY zdroj teze role.
    artifact::Header changed = extra_b;
    changed.revision = 10;
    changed.fingerprint = "r10-b";
    put(cache, "/p/b.artifact.json", changed);
    CHECK(workflow::evaluateStep(kInputs, kOutputs, files, cache).state == StepState::Stale);
    put(cache, "/p/b.artifact.json", extra_b);
    CHECK(workflow::evaluateStep(kInputs, kOutputs, files, cache).state == StepState::Done);

    // Pribyl treti zdroj, o kterem vystup nevi.
    put(cache, "/p/c.artifact.json", header("test-numbers", 2));
    files.inputs["extra"].push_back("/p/c.artifact.json");
    CHECK(workflow::evaluateStep(kInputs, kOutputs, files, cache).state == StepState::Stale);

    // Ubyl zdroj, ze ktereho vystup pocital.
    files.inputs["extra"] = {"/p/a.artifact.json"};
    CHECK(workflow::evaluateStep(kInputs, kOutputs, files, cache).state == StepState::Stale);

    // Nepovinny vstup, ktery na disku chybi, krok neblokuje.
    workflow::StepPaths optional_missing = paths();
    optional_missing.inputs["extra"] = {"/p/not-there.artifact.json"};
    artifact::Header plain = header("test-sum", 2);
    plain.inputs.push_back(workflow::makeInputRef(kInputs[0], 0, "n", numbers));
    put(cache, "/p/sum.artifact.json", plain);
    CHECK(workflow::evaluateStep(kInputs, kOutputs, optional_missing, cache).state == StepState::Done);
}

TEST_CASE("state: priznaky volajiciho - Running, Failed a vlastni duvod kroku") {
    workflow::HeaderCache cache;
    put(cache, "/p/numbers.artifact.json", header("test-numbers", 1));

    workflow::StepFlags flags;
    flags.blocked = "training needs the MLX device";
    workflow::StepStatus status = workflow::evaluateStep(kInputs, kOutputs, paths(), cache, flags);
    CHECK(status.state == StepState::Blocked);                 // krok sam hlasi, ze tady neumi
    CHECK(status.reason == "training needs the MLX device");

    flags.failure = "worker exited with code 2";
    status = workflow::evaluateStep(kInputs, kOutputs, paths(), cache, flags);
    CHECK(status.state == StepState::Failed);
    CHECK(status.reason == "worker exited with code 2");

    flags.running = true;
    CHECK(workflow::evaluateStep(kInputs, kOutputs, paths(), cache, flags).state == StepState::Running);

    for (StepState state : {StepState::Blocked, StepState::Ready, StepState::Running, StepState::Draft,
                            StepState::Done, StepState::Stale, StepState::Failed}) {
        CHECK(std::string(workflow::stepStateName(state)) != "Unknown");
    }
}

TEST_CASE("state: defaultState cte hlavicky z disku (pamet misto disku)") {
    io::MemVfs vfs;
    tasks::JobManager jobs(1);
    artifact::Watcher watcher(vfs, 1000);
    workflow::StepContext context(vfs, jobs, watcher);
    context.inputs["numbers"] = {"/p/numbers.artifact.json"};
    context.outputs["sum"] = "/p/sum/sum.artifact.json";
    context.work_dir = "/p/sum/work";
    test_steps::SumStep step;

    std::string reason;
    CHECK(workflow::defaultState(step, context, false, &reason) == StepState::Blocked);
    CHECK(reason.find("is missing") != std::string::npos);

    REQUIRE(test_steps::writeNumbers(vfs, "/p/numbers.artifact.json", {1, 2, 3}, true).ok());
    CHECK(workflow::defaultState(step, context) == StepState::Ready);
    CHECK(workflow::defaultState(step, context, true) == StepState::Running);

    REQUIRE(step.open(context).ok());
    CHECK(step.runHeadless({}) == 0);
    CHECK(step.lastSum() == 6);
    CHECK(workflow::defaultState(step, context) == StepState::Done);

    // Vstup prepsan novou revizi -> vystup zastaraly; rozpracovany vstup -> rozpracovany vystup.
    REQUIRE(test_steps::writeNumbers(vfs, "/p/numbers.artifact.json", {10}, false).ok());
    CHECK(workflow::defaultState(step, context, false, &reason) == StepState::Stale);
    CHECK(step.runHeadless({}) == 0);
    CHECK(workflow::defaultState(step, context) == StepState::Draft);

    // Poskozeny vstup.
    vfs.addText("/p/numbers.artifact.json", "{ not json");
    CHECK(workflow::defaultState(step, context, false, &reason) == StepState::Blocked);
    CHECK(reason.find("cannot be read") != std::string::npos);

    step.setBlocked("no device");
    CHECK(workflow::defaultState(step, context, false, &reason) == StepState::Blocked);
    CHECK(reason == "no device");
    step.close();
}
