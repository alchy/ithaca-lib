// @component examples
// @purpose   Ukazka hello-steps, modul "count": sluzba pocita na pozadi, prubezne zapisuje artefakt a po preruseni navaze.
// @depends   workflow, tasks, artifact, io, core
// @thread    any
//
// Co ukazka predvadi:
//   - sluzba (workflow::ArtifactService) s vlastni smyckou: jedna polozka prace na krok,
//   - prubezny zapis vystupu BEZ rucniho tick(): offerArtifact() po kazdem kroku, o cetnost zapisu
//     a zapis posledniho stavu se stara knihovna (casovac sluzby),
//   - dlouha prerusitelna uloha s navazanim: po startu precte, co uz ve vystupu je, a pokracuje,
//   - rozpracovany vystup je "draft", hotovy "final".
#include "steps.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/tasks/service.h>
#include <ithaca/workflow/artifact_service.h>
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

// Stav a prikaz sluzby - typy modul neopousteji.
struct CountState   { int done = 0; int total = 0; long long sum = 0; };
struct CountCommand { int total = 0; };

class CountService : public workflow::ArtifactService<CountState, CountCommand> {
public:
    CountService(tasks::JobManager& jobs, io::Vfs& vfs, std::string output_path, int delay_ms, int write_interval_ms)
        : ArtifactService(jobs, {"Count", "count"}, vfs, output_path, write_interval_ms),
          vfs_(vfs), output_path_(std::move(output_path)), delay_ms_(delay_ms) {}
    ~CountService() override { stopAndWait(); }

protected:
    Status onStart(tasks::JobContext&) override {
        // Navazani: co uz je ve vystupu z minuleho (prerusenoho) behu, se nepocita znovu.
        Result<artifact::Header> previous = artifact::readHeader(vfs_, output_path_);
        if (previous.ok() && artifact::checkType(previous.value(), kCountType).ok()) {
            done_ = previous.value().data.value("done", 0);
            sum_ = previous.value().data.value("sum", 0LL);
            std::printf("[count] resuming from item %d (revision %llu)\n", done_,
                        static_cast<unsigned long long>(previous.value().revision));
        }
        return okStatus();
    }
    void onCommand(const CountCommand& command) override { total_ = command.total; }   // cil jde menit za behu
    tasks::StepResult step(tasks::JobContext& context) override {
        if (done_ >= total_) return tasks::StepResult::Finished;
        std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms_));   // jedna polozka "prace"
        ++done_;
        sum_ += done_;
        context.setTotal(total_);
        context.setDone(done_);
        auto state = std::make_shared<CountState>();
        state->done = done_;
        state->total = total_;
        state->sum = sum_;
        publish(std::move(state));
        offerArtifact();                                  // zapise hned, nebo odlozi (casovac to dozene)
        return tasks::StepResult::Continue;
    }
    void onStop() override { finishArtifact(done_ >= total_); }   // hotovo = final, preruseno = draft
    Status makeArtifact(artifact::Header& header, std::vector<artifact::Attachment>&) override {
        header.format = kCountType.format;
        header.version = 1;
        header.producer.module = "count";
        header.producer.module_version = "1.0.0";
        header.producer.app = "hello-steps";
        header.data["done"] = done_;
        header.data["total"] = total_;
        header.data["sum"] = sum_;
        return okStatus();
    }

private:
    io::Vfs&    vfs_;
    std::string output_path_;
    int         delay_ms_;
    int         done_ = 0;
    int         total_ = 0;
    long long   sum_ = 0;
};

class CountStep : public workflow::IWorkflowStep {
public:
    workflow::StepInfo info() const override { return {"count", "Count", "1.0.0", "", 10}; }
    std::vector<workflow::Slot> inputs() const override { return {}; }
    std::vector<workflow::Slot> outputs() const override { return {{"count", kCountType, false, false}}; }

    Status open(workflow::StepContext& context) override {
        context_ = &context;
        return okStatus();
    }
    void close() override {
        service_.reset();                                 // zastavi sluzbu a zapise posledni stav
        context_ = nullptr;
    }
    Status bake() override { return okStatus(); }         // final zapisuje sluzba sama, kdyz dopocita

    // Argumenty: --items N (vychozi 40), --delay-ms D (vychozi 25), --write-ms W (vychozi 300).
    int runHeadless(const std::vector<std::string>& args) override {
        int items = 40, delay_ms = 25, write_ms = 300;
        for (size_t i = 0; i + 1 < args.size(); i += 2) {
            if (args[i] == "--items") items = std::atoi(args[i + 1].c_str());
            else if (args[i] == "--delay-ms") delay_ms = std::atoi(args[i + 1].c_str());
            else if (args[i] == "--write-ms") write_ms = std::atoi(args[i + 1].c_str());
        }
        service_ = std::make_unique<CountService>(context_->jobs, context_->vfs, context_->outputs.at("count"),
                                                  delay_ms, write_ms);
        service_->post({items});                          // prikaz pocka ve schrance na start
        if (!service_->start().ok()) return 1;

        // Vlakno, ktere krok spustilo, jen sleduje snimky sluzby (nic nepocita a na nic neceka).
        uint64_t seen_version = 0;
        uint64_t seen_revision = 0;
        for (;;) {
            const hooks::ServiceStatus status = service_->status();
            if (service_->version() != seen_version || service_->artifactRevision() != seen_revision) {
                seen_version = service_->version();
                if (service_->artifactRevision() != seen_revision) {
                    seen_revision = service_->artifactRevision();
                    const std::shared_ptr<const CountState> state = service_->latest();
                    std::printf("[count] item %d / %d, sum %lld -> artifact revision %llu\n", state ? state->done : 0,
                                state ? state->total : items, state ? state->sum : 0LL,
                                static_cast<unsigned long long>(seen_revision));
                }
            }
            if (status.phase == hooks::ServicePhase::Stopped || status.phase == hooks::ServicePhase::Failed) {
                const bool ok = status.phase == hooks::ServicePhase::Stopped;
                // Posledni (final) zapis probehl v onStop; vypis ho.
                std::printf("[count] %s, artifact revision %llu\n", ok ? "finished" : status.error.c_str(),
                            static_cast<unsigned long long>(service_->artifactRevision()));
                return ok ? 0 : 1;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

private:
    workflow::StepContext*        context_ = nullptr;
    std::unique_ptr<CountService> service_;
};

}  // namespace

void install_count(workflow::Registrar& registrar) {
    registrar.addStep("count", [] { return std::make_unique<CountStep>(); });
}

}  // namespace hello_steps
