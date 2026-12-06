// @component workflow-tests
// @purpose   Dva male kroky workflow pro testy: "numbers" vyda cisla, "sum" je secte; spojene jen artefaktem.
// @depends   workflow, artifact, io, core
//
// Kroky o sobe nevedi: "sum" zna jen format "test-numbers". Typy a kod kroku "numbers" nevklada.
#pragma once

#include <ithaca/artifact/artifact.h>
#include <ithaca/core/result.h>
#include <ithaca/io/json_file.h>
#include <ithaca/io/vfs.h>
#include <ithaca/workflow/registry.h>
#include <ithaca/workflow/state.h>
#include <ithaca/workflow/step.h>

#include <chrono>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace test_steps {

using namespace ithaca;

inline const artifact::ArtifactType kNumbersType{"test-numbers", 1, 1};
inline const artifact::ArtifactType kSumType{"test-sum", 1, 1};

// Zapise artefakt "test-numbers" s danymi cisly.
inline Status writeNumbers(io::Vfs& vfs, const std::string& path, const std::vector<int>& values, bool final) {
    artifact::Header header;
    header.format = kNumbersType.format;
    header.version = 1;
    header.status = final ? artifact::State::Final : artifact::State::Draft;
    header.producer.module = "numbers";
    header.data["values"] = values;
    Result<artifact::Header> written = artifact::write(vfs, path, header);
    return written.ok() ? okStatus() : written.error();
}

// Krok bez vstupu: vyda cisla. Argumenty runHeadless: "1,2,3" (cisla) a nepovinne "--draft".
class NumbersStep : public workflow::IWorkflowStep {
public:
    workflow::StepInfo info() const override { return {"numbers", "Numbers", "1.0.0", "", 10}; }
    std::vector<workflow::Slot> inputs() const override { return {}; }
    std::vector<workflow::Slot> outputs() const override { return {{"numbers", kNumbersType, false, false}}; }

    Status open(workflow::StepContext& context) override {
        context_ = &context;
        return okStatus();
    }
    void close() override { context_ = nullptr; }
    Status bake() override { return writeNumbers(context_->vfs, context_->outputs.at("numbers"), values_, true); }

    int runHeadless(const std::vector<std::string>& args) override {
        bool final = true;
        values_.clear();
        for (const std::string& arg : args) {
            if (arg == "--draft") {
                final = false;
                continue;
            }
            size_t start = 0;
            while (start <= arg.size()) {
                const size_t comma = arg.find(',', start);
                const std::string item = arg.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
                if (!item.empty()) values_.push_back(std::atoi(item.c_str()));
                if (comma == std::string::npos) break;
                start = comma + 1;
            }
        }
        return writeNumbers(context_->vfs, context_->outputs.at("numbers"), values_, final).ok() ? 0 : 1;
    }

private:
    workflow::StepContext* context_ = nullptr;
    std::vector<int>       values_;
};

// Krok, ktery secte cisla ze vstupu "numbers" a ze vsech nepovinnych vstupu "extra" (vice zdroju).
// Vystup je final, jen kdyz byly final vsechny vstupy.
class SumStep : public workflow::IWorkflowStep {
public:
    workflow::StepInfo info() const override { return {"sum", "Sum", "1.0.0", "", 20}; }
    std::vector<workflow::Slot> inputs() const override {
        return {{"numbers", kNumbersType, false, false}, {"extra", kNumbersType, true, true}};
    }
    std::vector<workflow::Slot> outputs() const override { return {{"sum", kSumType, false, false}}; }

    Status open(workflow::StepContext& context) override {
        context_ = &context;
        // Zmeny vstupu za behu: krok si sve vstupy prihlasi u sveho Watcheru.
        for (const auto& [role, files] : context.inputs) {
            for (const std::string& path : files) context.watcher.watch(path);
        }
        return okStatus();
    }
    void close() override { context_ = nullptr; }
    Status bake() override { return compute(); }
    std::string blockedReason() const override { return blocked_; }

    int runHeadless(const std::vector<std::string>& args) override {
        for (const std::string& arg : args) {
            if (arg == "--fail") return 7;
        }
        return compute().ok() ? 0 : 1;
    }

    // Vyzvedne zmeny vstupu od Watcheru kroku; vraci pocet zmen (test: krok vidi zmenu vstupu).
    int takeInputChanges() {
        int count = 0;
        artifact::Change change;
        while (context_ != nullptr && context_->watcher.poll(change)) ++count;
        return count;
    }

    void setBlocked(std::string reason) { blocked_ = std::move(reason); }
    int lastSum() const { return last_sum_; }

private:
    Status compute() {
        artifact::Header output;
        output.format = kSumType.format;
        output.version = 1;
        output.producer.module = "sum";
        bool all_final = true;
        int sum = 0;
        for (const workflow::Slot& slot : inputs()) {
            auto found = context_->inputs.find(slot.role);
            if (found == context_->inputs.end()) continue;
            for (size_t index = 0; index < found->second.size(); ++index) {
                Result<artifact::Header> input = artifact::readHeader(context_->vfs, found->second[index]);
                if (!input.ok()) {
                    if (slot.optional) continue;
                    return input.error();
                }
                for (const io::Json& value : input.value().data["values"]) sum += value.get<int>();
                if (input.value().status != artifact::State::Final) all_final = false;
                // Odkaz na vstup se spravnym klicem role (u `many` "extra#0", "extra#1" ...).
                output.inputs.push_back(workflow::makeInputRef(slot, index, found->second[index], input.value()));
            }
        }
        output.status = all_final ? artifact::State::Final : artifact::State::Draft;
        output.data["sum"] = sum;
        last_sum_ = sum;
        Result<artifact::Header> written = artifact::write(context_->vfs, context_->outputs.at("sum"), output);
        return written.ok() ? okStatus() : written.error();
    }

    workflow::StepContext* context_ = nullptr;
    std::string            blocked_;
    int                    last_sum_ = 0;
};

// Podzalozka kroku "sum" (modul uvnitr kroku): jen pro test stromu, nic nepocita.
class SumDetailStep : public workflow::IWorkflowStep {
public:
    workflow::StepInfo info() const override { return {"sum.detail", "Sum detail", "1.0.0", "sum", 1}; }
    std::vector<workflow::Slot> inputs() const override { return {{"sum", kSumType, false, false}}; }
    std::vector<workflow::Slot> outputs() const override { return {}; }
    Status open(workflow::StepContext&) override { return okStatus(); }
    void close() override {}
    Status bake() override { return okStatus(); }
    int runHeadless(const std::vector<std::string>&) override { return 0; }
};

// Prihlaseni modulu: jedna funkce na modul, zadne staticke objekty.
inline void install_numbers(workflow::Registrar& registrar) {
    registrar.addStep("numbers", [] { return std::make_unique<NumbersStep>(); });
}
inline void install_sum(workflow::Registrar& registrar) {
    registrar.addStep("sum", [] { return std::make_unique<SumStep>(); });
    registrar.addStep("sum.detail", [] { return std::make_unique<SumDetailStep>(); });
}

// Opakuje `condition` po 1 ms, dokud nevrati true; nejdele `timeout_ms`.
inline bool waitUntil(const std::function<bool()>& condition, int timeout_ms = 20000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (!condition()) {
        if (std::chrono::steady_clock::now() >= deadline) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

}  // namespace test_steps
