// @component workflow-tests
// @purpose   Test registru kroku: prihlaseni, strom podzalozek, kontrola explicitniho propojeni vystup -> vstup.
// @depends   workflow, core
#include <doctest.h>

#include "workflow_test_steps.h"

#include <ithaca/core/result.h>
#include <ithaca/workflow/registry.h>

#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
using workflow::Link;

namespace {

// Krok s nastavitelnou identitou a kontrakty (jen pro test registru).
class FakeStep : public workflow::IWorkflowStep {
public:
    FakeStep(workflow::StepInfo info, std::vector<workflow::Slot> inputs, std::vector<workflow::Slot> outputs)
        : info_(std::move(info)), inputs_(std::move(inputs)), outputs_(std::move(outputs)) {}
    workflow::StepInfo info() const override { return info_; }
    std::vector<workflow::Slot> inputs() const override { return inputs_; }
    std::vector<workflow::Slot> outputs() const override { return outputs_; }
    Status open(workflow::StepContext&) override { return okStatus(); }
    void close() override {}
    Status bake() override { return okStatus(); }
    int runHeadless(const std::vector<std::string>&) override { return 0; }

private:
    workflow::StepInfo          info_;
    std::vector<workflow::Slot> inputs_;
    std::vector<workflow::Slot> outputs_;
};

void add(workflow::StepRegistry& registry, workflow::StepInfo info, std::vector<workflow::Slot> inputs = {},
         std::vector<workflow::Slot> outputs = {}) {
    const std::string id = info.id;
    registry.addStep(id, [=] { return std::make_unique<FakeStep>(info, inputs, outputs); });
}

workflow::Slot slot(const std::string& role, const std::string& format, int version_min = 1, int version_max = 1,
                    bool many = false) {
    workflow::Slot result;
    result.role = role;
    result.type = {format, version_min, version_max};
    result.many = many;
    return result;
}

}  // namespace

TEST_CASE("registry: prihlaseni modulu jednou funkci a vytvoreni kroku") {
    workflow::StepRegistry registry;
    registry.install(test_steps::install_numbers);
    registry.install(test_steps::install_sum);
    CHECK(registry.check().ok());
    CHECK(registry.has("numbers"));
    CHECK(registry.has("sum"));
    CHECK_FALSE(registry.has("missing"));

    std::unique_ptr<workflow::IWorkflowStep> step = registry.create("sum");
    REQUIRE(step);
    CHECK(step->info().title == "Sum");
    CHECK(registry.create("missing") == nullptr);
    CHECK(registry.inputsOf("sum").size() == 2);
    CHECK(registry.outputsOf("sum")[0].type.format == "test-sum");
    CHECK(registry.inputsOf("missing").empty());
}

TEST_CASE("registry: strom kroku - hlavni kroky podle poradi a pod nimi podzalozky") {
    workflow::StepRegistry registry;
    add(registry, {"export", "Export", "1", "", 60});
    add(registry, {"fit", "Fit", "1", "", 20});
    add(registry, {"mouth", "Mouth", "1", "fit", 2});          // modul ust jako podzalozka fitu
    add(registry, {"eye", "Eye", "1", "fit", 1});              // modul oka jako podzalozka fitu
    add(registry, {"eye.lids", "Lids", "1", "eye", 1});        // jeste o uroven hloub
    add(registry, {"project", "Project", "1", "", 10});
    add(registry, {"beta", "Beta", "1", "", 30});
    add(registry, {"alpha", "Alpha", "1", "", 30});            // stejne poradi: rozhodne id
    REQUIRE(registry.check().ok());

    std::vector<workflow::StepNode> nodes = registry.steps();
    std::vector<std::string> printed;
    for (const workflow::StepNode& node : nodes) printed.push_back(std::string(static_cast<size_t>(node.depth), '>') + node.info.id);
    const std::vector<std::string> expected = {"project", "fit", ">eye", ">>eye.lids", ">mouth", "alpha", "beta", "export"};
    CHECK(printed == expected);

    std::vector<workflow::StepInfo> under_fit = registry.children("fit");
    REQUIRE(under_fit.size() == 2);
    CHECK(under_fit[0].id == "eye");
    CHECK(under_fit[1].id == "mouth");
    CHECK(registry.children("").size() == 5);
    CHECK(registry.children("export").empty());
}

TEST_CASE("registry: chyby prihlaseni vraci check(), registr zustava pouzitelny") {
    workflow::StepRegistry registry;
    add(registry, {"a", "A", "1", "", 1});
    add(registry, {"a", "A again", "1", "", 2});                       // dvakrat stejne id
    registry.addStep("b", workflow::Registrar::Factory{});               // prazdna tovarna
    registry.addStep("c", [] { return std::unique_ptr<workflow::IWorkflowStep>(); });   // tovarna vraci null
    registry.addStep("d", [] {                                           // id se lisi od info().id
        return std::make_unique<FakeStep>(workflow::StepInfo{"other", "D", "1", "", 0},
                                          std::vector<workflow::Slot>{}, std::vector<workflow::Slot>{});
    });
    add(registry, {"child", "Child", "1", "nowhere", 1});              // neznamy rodic
    add(registry, {"twice", "Twice", "1", "", 5}, {slot("in", "f"), slot("in", "f")});   // role dvakrat

    const Status status = registry.check();
    CHECK(status.code == ErrorCode::InvalidArgument);
    for (const char* text : {"'a' is registered twice", "'b' has no factory", "'c' returned null",
                             "registered as 'd' reports id 'other'", "unknown parent 'nowhere'",
                             "declares role 'in' twice"}) {
        CHECK_MESSAGE(status.message.find(text) != std::string::npos, text);
    }
    // Krok s neznamym rodicem nezmizi: je na konci jako hlavni.
    std::vector<workflow::StepNode> nodes = registry.steps();
    REQUIRE(nodes.size() == 3);
    CHECK(nodes[0].info.id == "a");
    CHECK(nodes.back().depth == 0);

    // Cyklus rodicu.
    workflow::StepRegistry cyclic;
    add(cyclic, {"x", "X", "1", "y", 1});
    add(cyclic, {"y", "Y", "1", "x", 1});
    CHECK(cyclic.check().message.find("parent cycle") != std::string::npos);
    CHECK(cyclic.steps().size() == 2);
}

TEST_CASE("registry: kontrola propojeni - role, format, verze, vice zdroju, cyklus") {
    workflow::StepRegistry registry;
    add(registry, {"fit", "Fit", "1", "", 1}, {}, {slot("head", "ithaca-head-shape", 2, 2)});
    add(registry, {"eye", "Eye", "1", "fit", 1}, {slot("head", "ithaca-head-shape", 1, 2)},
        {slot("head", "ithaca-head-shape", 2, 2)});                   // STEJNY format jako fit
    add(registry, {"canvas", "Canvas", "1", "", 2}, {slot("head", "ithaca-head-shape", 2, 3)},
        {slot("layout", "ithaca-uv-layout")});
    add(registry, {"texture", "Texture", "1", "", 3},
        {slot("layout", "ithaca-uv-layout"), slot("tracking", "ithaca-head-tracking", 1, 1, true)},
        {slot("texture", "ithaca-texture")});
    add(registry, {"track_a", "Track A", "1", "", 4}, {}, {slot("tracking", "ithaca-head-tracking")});
    add(registry, {"track_b", "Track B", "1", "", 5}, {}, {slot("tracking", "ithaca-head-tracking")});
    add(registry, {"old", "Old", "1", "", 6}, {slot("head", "ithaca-head-shape", 1, 1)}, {});
    REQUIRE(registry.check().ok());

    // Dva kroky vydavaji stejny format; popis workflow rika, ze platno cte model UPRAVENY okem.
    const std::vector<Link> good = {
        {"fit", "head", "eye", "head"},
        {"eye", "head", "canvas", "head"},
        {"canvas", "layout", "texture", "layout"},
        {"track_a", "tracking", "texture", "tracking"},              // vice zdroju na roli s `many`
        {"track_b", "tracking", "texture", "tracking"},
    };
    CHECK(registry.checkLinks(good).ok());
    CHECK(registry.checkLinks({}).ok());

    auto check = [&](const Link& link, ErrorCode code, const char* text) {
        const Status status = registry.checkLinks({link});
        CHECK(status.code == code);
        CHECK_MESSAGE(status.message.find(text) != std::string::npos, status.message);
    };
    check({"nobody", "head", "eye", "head"}, ErrorCode::InvalidArgument, "unknown step 'nobody'");
    check({"fit", "head", "nobody", "head"}, ErrorCode::InvalidArgument, "unknown step 'nobody'");
    check({"fit", "mesh", "eye", "head"}, ErrorCode::InvalidArgument, "has no output 'mesh'");
    check({"fit", "head", "eye", "mesh"}, ErrorCode::InvalidArgument, "has no input 'mesh'");
    check({"fit", "head", "texture", "layout"}, ErrorCode::Format, "'ithaca-head-shape' v2-2");   // jiny format
    check({"fit", "head", "old", "head"}, ErrorCode::Format, "input expects 'ithaca-head-shape' v1-1");   // jina verze

    // Dve propojeni na vstup bez `many`.
    const Status two = registry.checkLinks({{"fit", "head", "canvas", "head"}, {"eye", "head", "canvas", "head"}});
    CHECK(two.code == ErrorCode::InvalidArgument);
    CHECK(two.message.find("accepts one source") != std::string::npos);

    // Cyklus: krok by cekal na vlastni vystup.
    workflow::StepRegistry loop;
    add(loop, {"a", "A", "1", "", 1}, {slot("in", "f")}, {slot("out", "f")});
    add(loop, {"b", "B", "1", "", 2}, {slot("in", "f")}, {slot("out", "f")});
    const Status cycle = loop.checkLinks({{"a", "out", "b", "in"}, {"b", "out", "a", "in"}});
    CHECK(cycle.code == ErrorCode::InvalidArgument);
    CHECK(cycle.message.find("cycle") != std::string::npos);
    CHECK(loop.checkLinks({{"a", "out", "a", "in"}}).message.find("cycle") != std::string::npos);
}
