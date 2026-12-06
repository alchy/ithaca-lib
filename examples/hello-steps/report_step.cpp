// @component examples
// @purpose   Ukazka hello-steps, modul "report": sleduje zmeny vstupniho artefaktu a po kazde zmene prepocita svuj vystup.
// @depends   workflow, artifact, io, core
// @thread    any
//
// Co ukazka predvadi:
//   - krok zna jen FORMAT vstupu ("demo-count"), ne modul, ktery ho vyrabi,
//   - zmenu vstupu za behu pozna pres artifact::Watcher sveho kontextu (zadny kanal v pameti),
//   - do vystupu zapise, z jake revize vstupu pocital - knihovna z toho pozna stav Stale / Done,
//   - rozpracovany vstup -> rozpracovany vystup; final az po final vstupu.
#include "steps.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/watcher.h>
#include <ithaca/workflow/state.h>
#include <ithaca/workflow/step.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>

namespace hello_steps {

using namespace ithaca;

namespace {

const artifact::ArtifactType kCountType{"demo-count", 1, 1};
const artifact::ArtifactType kReportType{"demo-report", 1, 1};

class ReportStep : public workflow::IWorkflowStep {
public:
    workflow::StepInfo info() const override { return {"report", "Report", "1.0.0", "", 20}; }
    std::vector<workflow::Slot> inputs() const override { return {{"count", kCountType, false, false}}; }
    std::vector<workflow::Slot> outputs() const override { return {{"report", kReportType, false, false}}; }

    Status open(workflow::StepContext& context) override {
        context_ = &context;
        context.watcher.watch(context.inputs.at("count").front());   // zmeny vstupu za behu
        return okStatus();
    }
    void close() override { context_ = nullptr; }
    Status bake() override { return compute(nullptr); }

    // Bez argumentu: spocita vystup jednou z toho, co je na disku.
    // --follow: po kazde zmene vstupu prepocita a skonci, az je vstup final.
    // --timeout-s N: s --follow nejdele N sekund bez zmeny vstupu (vychozi 30).
    int runHeadless(const std::vector<std::string>& args) override {
        bool follow = false;
        int timeout_s = 30;
        for (size_t i = 0; i < args.size(); ++i) {
            if (args[i] == "--follow") follow = true;
            else if (args[i] == "--timeout-s" && i + 1 < args.size()) timeout_s = std::atoi(args[++i].c_str());
        }
        if (!follow) return compute(nullptr).ok() ? 0 : 1;

        auto last_change = std::chrono::steady_clock::now();
        for (;;) {
            artifact::Change change;
            if (context_->watcher.poll(change)) {                    // neblokuje; disk cte vlakno Watcheru
                last_change = std::chrono::steady_clock::now();
                if (change.kind != artifact::ChangeKind::Updated) continue;
                bool input_final = false;
                if (!compute(&input_final).ok()) return 1;
                if (input_final) return 0;                           // vstup je hotovy -> i nas vystup je final
                continue;
            }
            if (std::chrono::steady_clock::now() - last_change > std::chrono::seconds(timeout_s)) {
                std::printf("[report] no input change for %d s, giving up\n", timeout_s);
                return 1;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    }

private:
    // Precte hlavicku vstupu a zapise vystup. `input_final` (smi byt nullptr) rekne, zda byl vstup final.
    Status compute(bool* input_final) {
        const std::string& input_path = context_->inputs.at("count").front();
        Result<artifact::Header> input = artifact::readHeader(context_->vfs, input_path);
        if (!input.ok()) {
            std::printf("[report] cannot read input: %s\n", errorText(input.error()).c_str());
            return input.error();
        }
        const Status type = artifact::checkType(input.value(), kCountType);
        if (!type.ok()) return type;

        const int done = input.value().data.value("done", 0);
        const long long sum = input.value().data.value("sum", 0LL);
        const bool final = input.value().status == artifact::State::Final;

        artifact::Header output;
        output.format = kReportType.format;
        output.version = 1;
        output.producer.module = "report";
        output.producer.module_version = "1.0.0";
        output.producer.app = "hello-steps";
        output.status = final ? artifact::State::Final : artifact::State::Draft;
        output.data["items"] = done;
        output.data["mean"] = done > 0 ? static_cast<double>(sum) / done : 0.0;
        // Z ceho vystup vznikl (revize a otisk vstupu) - podle toho se pozna zastaraly vystup.
        output.inputs.push_back(workflow::makeInputRef(inputs()[0], 0, input_path, input.value()));
        Result<artifact::Header> written = artifact::write(context_->vfs, context_->outputs.at("report"), output);
        if (!written.ok()) return written.error();

        std::printf("[report] input revision %llu (%s): %d items, mean %.2f -> report revision %llu (%s)\n",
                    static_cast<unsigned long long>(input.value().revision), artifact::stateName(input.value().status),
                    done, done > 0 ? static_cast<double>(sum) / done : 0.0,
                    static_cast<unsigned long long>(written.value().revision), artifact::stateName(written.value().status));
        if (input_final) *input_final = final;
        return okStatus();
    }

    workflow::StepContext* context_ = nullptr;
};

}  // namespace

void install_report(workflow::Registrar& registrar) {
    registrar.addStep("report", [] { return std::make_unique<ReportStep>(); });
}

}  // namespace hello_steps
