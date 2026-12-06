// @component workflow-tests
// @purpose   Prekladany priklad ze stranky docs/api/workflow.md: modul kroku, registr, propojeni, relace a prikazova radka.
// @depends   workflow, artifact, io, tasks, core
#include <doctest.h>

// [example]
#include <ithaca/artifact/artifact.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/workflow/cli.h>
#include <ithaca/workflow/registry.h>
#include <ithaca/workflow/session.h>
#include <ithaca/workflow/state.h>
#include <ithaca/workflow/step.h>

#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace ithaca;

// --- Modul kroku "double": precte cislo ze vstupu "source" a vyda dvojnasobek ---------------------
// O kroku, ktery vstup vyrabi, nevi nic - zna jen format artefaktu "demo-number".
class DoubleStep : public workflow::IWorkflowStep {
public:
    workflow::StepInfo info() const override { return {"double", "Double", "1.0.0", "", 20}; }
    std::vector<workflow::Slot> inputs() const override { return {{"source", {"demo-number", 1, 1}, false, false}}; }
    std::vector<workflow::Slot> outputs() const override { return {{"result", {"demo-number", 1, 1}, false, false}}; }

    Status open(workflow::StepContext& context) override {
        context_ = &context;                              // soubory, spravce uloh a Watcher kroku
        return okStatus();
    }
    void close() override { context_ = nullptr; }
    Status bake() override { return compute(); }
    int runHeadless(const std::vector<std::string>&) override { return compute().ok() ? 0 : 1; }

private:
    Status compute() {
        const std::string& source_path = context_->inputs.at("source").front();
        Result<artifact::Header> source = artifact::readHeader(context_->vfs, source_path);
        if (!source.ok()) return source.error();

        artifact::Header output;
        output.format = "demo-number";
        output.version = 1;
        output.producer.module = "double";
        output.status = source.value().status;            // rozpracovany vstup -> rozpracovany vystup
        output.data["value"] = source.value().data["value"].get<int>() * 2;
        // Z ceho vystup vznikl: podle toho knihovna pozna, ze je zastaraly.
        output.inputs.push_back(workflow::makeInputRef(inputs()[0], 0, source_path, source.value()));
        Result<artifact::Header> written = artifact::write(context_->vfs, context_->outputs.at("result"), output);
        return written.ok() ? okStatus() : written.error();
    }
    workflow::StepContext* context_ = nullptr;
};

// Modul se prihlasi JEDNOU funkci.
void install_double(workflow::Registrar& registrar) {
    registrar.addStep("double", [] { return std::make_unique<DoubleStep>(); });
}

// Vnejsi zdroj: soubor, ktery nevyrabi zadny krok (importovana data s hlavickou).
static void writeSource(io::Vfs& vfs, int value) {
    artifact::Header header;
    header.format = "demo-number";
    header.version = 1;
    header.status = artifact::State::Final;
    header.data["value"] = value;
    CHECK(artifact::write(vfs, "/import/number.artifact.json", header).ok());
}

static void exampleWorkflow() {
    io::MemVfs vfs;                                       // v aplikaci io::nativeVfs()
    tasks::JobManager jobs(2);
    workflow::StepRegistry registry;
    registry.install(install_double);

    // Popis workflow aplikace: kde lezi projekt, ktere soubory jsou vstupem ktereho kroku.
    workflow::SessionSpec spec;
    spec.project_dir = "/project";
    spec.sources["double"]["source"] = {"/import/number.artifact.json"};
    workflow::Session session(vfs, registry, jobs);
    CHECK(session.configure(spec).ok());
    CHECK(session.status("double").state == workflow::StepState::Blocked);    // vstup jeste neni

    writeSource(vfs, 21);
    session.refreshNow();                                 // v GUI staci session.pump() jednou za snimek
    CHECK(session.status("double").state == workflow::StepState::Ready);

    // Spocitat krok (z okna tlacitkem; tady primo).
    Result<workflow::IWorkflowStep*> step = session.open("double");
    CHECK(step.ok());
    CHECK(step.value()->runHeadless({}) == 0);
    session.close("double");
    session.refreshNow();
    CHECK(session.status("double").state == workflow::StepState::Done);

    // Vstup se zmenil -> krok je zastaraly; stav se pozna jen z hlavicek souboru.
    writeSource(vfs, 50);
    session.refreshNow();
    CHECK(session.status("double").state == workflow::StepState::Stale);

    // Tentyz krok z prikazove radky nad ulozenymi vstupy (v programu: runStepCli(registry, argc, argv)).
    std::ostringstream out, err;
    const int code = workflow::runStepCli(registry,
        {"step", "double", "--in", "source=/import/number.artifact.json",
         "--out", "result=/project/double/result.artifact.json"}, vfs, out, err);
    CHECK(code == 0);
    CHECK(out.str() == "step 'double': ok, state Done\n");
    CHECK(artifact::readHeader(vfs, "/project/double/result.artifact.json").value().data["value"] == 100);
}
// [/example]

TEST_CASE("priklad ze stranky docs/api/workflow.md") { exampleWorkflow(); }
