// @component examples
// @purpose   Ukazka hello-steps: dva kroky workflow spojene jen souborem - sluzba prubezne zapisuje artefakt, druhy krok na zmenu reaguje.
// @depends   workflow, tasks, artifact, io, core
// @thread    any
//
// Pouziti:
//   hello-steps run <slozka projektu> [--items N] [--delay-ms D]
//       oba kroky bezi SOUCASNE: "count" pocita na pozadi a prubezne prepisuje svuj vystup,
//       "report" jeho zmeny sleduje a prepocitava. Hlavni vlakno jen vypisuje stavy kroku
//       (to, co by v okne kreslily zalozky). Prerusenou praci (Ctrl+C) dalsi spusteni dokonci.
//   hello-steps steps
//   hello-steps state <id> --in role=cesta --out role=cesta
//   hello-steps step  <id> --in role=cesta --out role=cesta [--work slozka] [-- argumenty kroku]
//       jeden krok z prikazove radky nad ulozenymi vstupy (workflow::runStepCli)
//
// Priklad:
//   hello-steps run /tmp/hello-steps --items 60
//   hello-steps step report --in count=/tmp/hello-steps/count/count.artifact.json --out report=/tmp/r.artifact.json
#include "steps.h"

#include <ithaca/hooks/jobs.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/workflow/cli.h>
#include <ithaca/workflow/registry.h>
#include <ithaca/workflow/session.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;

namespace {

// Spusti runHeadless otevreneho kroku jako ulohu. Uloha sama nepocita (pocita sluzba kroku),
// proto po dobu cekani vraci sve vlakno do rozpoctu spravce uloh.
bool submitStep(tasks::JobManager& jobs, workflow::Session& session, const std::string& id,
                std::vector<std::string> args, std::map<std::string, int>& exit_codes) {
    Result<workflow::IWorkflowStep*> step = session.open(id);
    if (!step.ok()) {
        std::fprintf(stderr, "cannot open step '%s': %s\n", id.c_str(), errorText(step.error()).c_str());
        return false;
    }
    workflow::IWorkflowStep* opened = step.value();
    tasks::JobSpec spec;
    spec.label = "Step " + id;
    spec.kind = "step";
    Result<hooks::JobId> job = jobs.submit(
        spec,
        [opened, args](tasks::JobContext& context) {
            context.idleBegin();
            const int code = opened->runHeadless(args);
            context.idleEnd();
            tasks::JobResult result;
            result.data_json = std::to_string(code);
            return result;
        },
        [id, &exit_codes](const hooks::JobInfo&, const tasks::JobResult& result) {   // vlakno, ktere vola pump()
            exit_codes[id] = result.error.ok() ? std::atoi(result.data_json.c_str()) : 1;
        });
    if (job.ok()) session.setRunning(id, true);
    return job.ok();
}

int runLive(const workflow::StepRegistry& registry, const std::vector<std::string>& args) {
    if (args.size() < 2) {
        std::fprintf(stderr, "usage: hello-steps run <project dir> [--items N] [--delay-ms D]\n");
        return 2;
    }
    const std::vector<std::string> count_args(args.begin() + 2, args.end());

    tasks::JobManager jobs;                               // strop vlaken = polovina jader
    workflow::Session session(io::nativeVfs(), registry, jobs, 100);
    workflow::SessionSpec spec;
    spec.project_dir = args[1];
    spec.links = {{"count", "count", "report", "count"}};   // popis workflow: vystup count = vstup report
    const Status configured = session.configure(spec);
    if (!configured.ok()) {
        std::fprintf(stderr, "cannot configure workflow: %s\n", errorText(configured).c_str());
        return 1;
    }
    std::printf("[main] thread limit %d; project %s\n", jobs.maxParallel(), spec.project_dir.c_str());

    std::map<std::string, int> exit_codes;
    if (!submitStep(jobs, session, "count", count_args, exit_codes)) return 1;
    if (!submitStep(jobs, session, "report", {"--follow"}, exit_codes)) return 1;

    // "Smycka GUI": jednou za snimek doruci vysledky uloh a prevezme zmeny souboru. Nic neceka.
    std::map<std::string, std::string> shown;
    auto show_states = [&] {
        for (const workflow::StepNode& node : session.steps()) {
            const workflow::StepStatus status = session.status(node.info.id);
            const std::string text = workflow::stepStateName(status.state);
            if (shown[node.info.id] == text) continue;
            shown[node.info.id] = text;
            std::printf("[main] step %-6s -> %s%s%s\n", node.info.id.c_str(), text.c_str(),
                        status.reason.empty() ? "" : ": ", status.reason.c_str());
        }
    };
    while (exit_codes.size() < 2) {
        jobs.pump();
        for (const auto& [id, code] : exit_codes) session.setRunning(id, false);
        session.pump();
        show_states();
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    session.close("count");
    session.close("report");
    session.refreshNow();
    show_states();

    const bool ok = exit_codes["count"] == 0 && exit_codes["report"] == 0;
    std::printf("[main] %s\n", ok ? "done" : "failed");
    return ok ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    workflow::StepRegistry registry;
    registry.install(hello_steps::install_count);         // seznam modulu = seznam prihlasovacich funkci
    registry.install(hello_steps::install_report);
    const Status registry_ok = registry.check();
    if (!registry_ok.ok()) {
        std::fprintf(stderr, "bad step registry: %s\n", errorText(registry_ok).c_str());
        return 1;
    }

    const std::vector<std::string> args(argv + (argc > 0 ? 1 : 0), argv + argc);
    if (!args.empty() && args[0] == "run") return runLive(registry, args);
    return workflow::runStepCli(registry, argc, argv);    // steps | state | step
}
