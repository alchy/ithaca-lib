// @component workflow-tests
// @purpose   Test testu shody kroku: vyhovujici kroky projdou, krok porusujici kontrakt modulu je odhalen.
// @depends   workflow, testkit, artifact, io, core
#include <doctest.h>

#include "workflow_test_steps.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/testkit/step_conformance.h>
#include <ithaca/workflow/registry.h>

#include <memory>
#include <string>
#include <vector>

using namespace ithaca;

namespace {

// Krok, ktery kontrakt porusuje: nezapise puvod (inputs) a vyda final i z rozpracovaneho vstupu.
class SloppyStep : public test_steps::SumStep {
public:
    workflow::StepInfo info() const override { return {"sloppy", "Sloppy", "1.0.0", "", 30}; }
    int runHeadless(const std::vector<std::string>&) override {
        artifact::Header output;
        output.format = test_steps::kSumType.format;
        output.version = 1;
        output.status = artifact::State::Final;
        output.data["sum"] = 0;
        return artifact::write(context()->vfs, context()->outputs.at("sum"), output).ok() ? 0 : 1;
    }
    Status open(workflow::StepContext& context) override {
        context_ = &context;
        return okStatus();
    }
    workflow::StepContext* context() { return context_; }

private:
    workflow::StepContext* context_ = nullptr;
};

}  // namespace

TEST_CASE("conformance: kroky dodrzujici kontrakt modulu projdou") {
    io::MemVfs vfs;
    workflow::StepRegistry registry;
    registry.install(test_steps::install_numbers);
    registry.install(test_steps::install_sum);

    testkit::StepFixture numbers;
    numbers.output_dir = "/out/numbers";
    numbers.args = {"1,2,3"};
    for (const std::string& problem : testkit::checkStepConformance(registry, "numbers", vfs, numbers)) FAIL_CHECK(problem);

    // Ulozena sada vstupu kroku sum: jeden povinny vstup a dva zdroje na roli "extra".
    REQUIRE(test_steps::writeNumbers(vfs, "/fixtures/numbers.artifact.json", {1, 2}, true).ok());
    REQUIRE(test_steps::writeNumbers(vfs, "/fixtures/a.artifact.json", {10}, true).ok());
    REQUIRE(test_steps::writeNumbers(vfs, "/fixtures/b.artifact.json", {20}, false).ok());   // rozpracovany
    testkit::StepFixture sum;
    sum.inputs["numbers"] = {"/fixtures/numbers.artifact.json"};
    sum.inputs["extra"] = {"/fixtures/a.artifact.json", "/fixtures/b.artifact.json"};
    sum.output_dir = "/out/sum";
    for (const std::string& problem : testkit::checkStepConformance(registry, "sum", vfs, sum)) FAIL_CHECK(problem);

    CHECK(testkit::checkStepConformance(registry, "missing", vfs, sum).size() == 1);
}

TEST_CASE("conformance: poruseni kontraktu modulu se odhali") {
    io::MemVfs vfs;
    workflow::StepRegistry registry;
    registry.addStep("sloppy", [] { return std::make_unique<SloppyStep>(); });
    REQUIRE(test_steps::writeNumbers(vfs, "/fixtures/numbers.artifact.json", {1}, false).ok());   // rozpracovany vstup
    testkit::StepFixture fixture;
    fixture.inputs["numbers"] = {"/fixtures/numbers.artifact.json"};
    fixture.output_dir = "/out/sloppy";

    const std::vector<std::string> problems = testkit::checkStepConformance(registry, "sloppy", vfs, fixture);
    auto reported = [&](const char* text) {
        for (const std::string& problem : problems) {
            if (problem.find(text) != std::string::npos) return true;
        }
        return false;
    };
    CHECK(reported("does not reference input 'numbers'"));
    CHECK(reported("is final although an input is a draft"));
    CHECK(reported("state after the run is Stale"));

    // Chybejici vstup ze sady: krok je Blocked a test to rekne.
    testkit::StepFixture empty;
    empty.output_dir = "/out/empty";
    const std::vector<std::string> blocked = testkit::checkStepConformance(registry, "sloppy", vfs, empty);
    REQUIRE(blocked.size() == 1);
    CHECK(blocked[0].find("is Blocked with the fixture inputs") != std::string::npos);
}
