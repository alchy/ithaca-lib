// @component testkit
// @purpose   Test shody modulu kroku workflow: stav, beh bez okna, vystupy s puvodem, zastarani, stranka bez padu.
// @depends   core, io, artifact, tasks, workflow, view
// @thread    worker
//
// Obdoba testu shody modulu z ithaca-legacy pro kroky workflow. Nad ulozenou sadou vstupu overi,
// ze krok dodrzuje kontrakt modulu (docs/architecture.md, kap. 9.2):
//   1. krok je v registru a jeho id sedi,
//   2. bez povinneho vstupu je Blocked,
//   3. se vstupy NENI Blocked a runHeadless skonci nulou,
//   4. vzniknou vsechny povinne deklarovane vystupy, kazdy projde artifact::validate s typem slotu
//      a nese v `inputs` revize a otisky skutecnych vstupu (pod spravnymi klici roli),
//   5. po behu je stav Done nebo Draft (vystup je cerstvy); vystup je final jen kdyz jsou final
//      vsechny vstupy,
//   6. po prepsani vstupu novou revizi je stav Stale (jen u vstupu bez priloh - ten jde prepsat
//      obecne),
//   7. stranka kroku (hasPage) se vykresli do zapisujiciho Ui bez padu.
// Vraci seznam nalezenych poruseni (prazdny = krok vyhovuje); v doctestu:
//   for (const std::string& problem : testkit::checkStepConformance(...)) FAIL_CHECK(problem);
//
// Cil ithaca::testkit tuto hlavicku nelinkuje sam: kdo ji vklada, pripoji si ithaca::workflow.
// NE Z GUI VLAKNA (cte a pise soubory, bezi krok).
#pragma once

#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/watcher.h>
#include <ithaca/core/result.h>
#include <ithaca/io/vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/testkit/recording_ui.h>
#include <ithaca/workflow/registry.h>
#include <ithaca/workflow/state.h>
#include <ithaca/workflow/step.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace ithaca::testkit {

// Ulozena sada vstupu a misto pro vystupy jednoho kroku.
struct StepFixture {
    std::map<std::string, std::vector<std::string>> inputs;   // role -> hlavicky vstupnich artefaktu
    std::string              output_dir;                      // kam krok zapise vystupy a pracovni soubory
    std::vector<std::string> args;                            // argumenty pro runHeadless
};

// Overi shodu kroku `id` s kontraktem modulu nad sadou `fixture`. `vfs` = soubory sady (pamet
// nebo docasna slozka; do `fixture.output_dir` se zapisuje). NE Z GUI VLAKNA. Chybu nehlasi -
// poruseni vraci jako seznam textu.
inline std::vector<std::string> checkStepConformance(const workflow::StepRegistry& registry, const std::string& id,
                                                     io::Vfs& vfs, const StepFixture& fixture) {
    std::vector<std::string> problems;
    std::unique_ptr<workflow::IWorkflowStep> step = registry.create(id);
    if (!step) return {"step '" + id + "' is not registered"};
    if (step->info().id != id) problems.push_back("info().id is '" + step->info().id + "', expected '" + id + "'");
    const std::vector<workflow::Slot> inputs = step->inputs();
    const std::vector<workflow::Slot> outputs = step->outputs();

    tasks::JobManager jobs(2);
    artifact::Watcher watcher(vfs, 50);
    workflow::StepContext context(vfs, jobs, watcher);
    context.work_dir = vfs.join(fixture.output_dir, "work");
    for (const workflow::Slot& slot : outputs) {
        context.outputs[slot.role] = vfs.join(fixture.output_dir, slot.role + ".artifact.json");
    }

    // 2. Bez povinneho vstupu je krok Blocked.
    bool has_required_input = false;
    for (const workflow::Slot& slot : inputs) has_required_input = has_required_input || !slot.optional;
    std::string reason;
    if (has_required_input && workflow::defaultState(*step, context, false, &reason) != workflow::StepState::Blocked) {
        problems.push_back("step without its required inputs is not Blocked");
    }

    // 3. Se vstupy krok neni Blocked a beh bez okna skonci nulou.
    context.inputs = fixture.inputs;
    const workflow::StepState before = workflow::defaultState(*step, context, false, &reason);
    if (before == workflow::StepState::Blocked) {
        problems.push_back("step is Blocked with the fixture inputs: " + reason);
        return problems;
    }
    vfs.makeDirs(context.work_dir);
    const Status opened = step->open(context);
    if (!opened.ok()) {
        problems.push_back("open() failed: " + errorText(opened));
        return problems;
    }
    // 7. Stranka kroku se vykresli bez padu (pred behem i po nem).
    auto draw_page = [&] {
        if (!step->hasPage()) return;
        RecordingUi ui;
        ui.beginFrame();
        step->onFrameBegin();
        step->draw(ui, view::Box{0.f, 0.f, 1280.f, 720.f});
    };
    draw_page();
    const int code = step->runHeadless(fixture.args);
    draw_page();
    step->close();
    if (code != 0) {
        problems.push_back("runHeadless() returned " + std::to_string(code));
        return problems;
    }

    // 4. Vystupy: existuji, jsou platne a nesou puvod.
    bool all_inputs_final = true;
    std::map<std::string, artifact::Header> input_headers;     // klic role -> hlavicka vstupu
    std::string rewritable_input;                              // vstup bez priloh (pro bod 6)
    for (const workflow::Slot& slot : inputs) {
        auto found = fixture.inputs.find(slot.role);
        if (found == fixture.inputs.end()) continue;
        for (size_t index = 0; index < found->second.size(); ++index) {
            Result<artifact::Header> header = artifact::readHeader(vfs, found->second[index]);
            if (!header.ok()) continue;
            if (header.value().status != artifact::State::Final) all_inputs_final = false;
            if (header.value().files.empty() && rewritable_input.empty()) rewritable_input = found->second[index];
            input_headers[workflow::inputKey(slot.role, index, slot.many)] = header.take();
        }
    }
    for (const workflow::Slot& slot : outputs) {
        const std::string& path = context.outputs.at(slot.role);
        Result<artifact::Header> header = artifact::readHeader(vfs, path);
        if (!header.ok()) {
            if (!slot.optional) problems.push_back("declared output '" + slot.role + "' was not written");
            continue;
        }
        const Status valid = artifact::validate(vfs, path, &slot.type);
        if (!valid.ok()) problems.push_back("output '" + slot.role + "' is not valid: " + errorText(valid));
        for (const auto& [key, input] : input_headers) {
            bool referenced = false;
            for (const artifact::InputRef& ref : header.value().inputs) {
                if (ref.role != key) continue;
                referenced = true;
                if (ref.revision != input.revision || ref.fingerprint != input.fingerprint) {
                    problems.push_back("output '" + slot.role + "' references input '" + key + "' with a wrong revision or fingerprint");
                }
            }
            if (!referenced) problems.push_back("output '" + slot.role + "' does not reference input '" + key + "'");
        }
        if (header.value().status == artifact::State::Final && !all_inputs_final) {
            problems.push_back("output '" + slot.role + "' is final although an input is a draft");
        }
    }

    // 5. Stav po behu.
    const workflow::StepState after = workflow::defaultState(*step, context, false, &reason);
    if (after != workflow::StepState::Done && after != workflow::StepState::Draft) {
        problems.push_back(std::string("state after the run is ") + workflow::stepStateName(after) + ": " + reason);
    }

    // 6. Prepsani vstupu novou revizi -> Stale.
    if (!rewritable_input.empty() && !outputs.empty()) {
        Result<artifact::Header> header = artifact::readHeader(vfs, rewritable_input);
        if (header.ok() && artifact::write(vfs, rewritable_input, header.value()).ok()) {
            if (workflow::defaultState(*step, context) != workflow::StepState::Stale) {
                problems.push_back("state is not Stale after an input was rewritten with a new revision");
            }
        }
    }
    return problems;
}

}  // namespace ithaca::testkit
