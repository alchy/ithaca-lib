// @component workflow-tests
// @purpose   Test relace workflow: dva kroky spojene artefaktem - zmena vstupu, zastaraly naslednik, prepocet, cerstvy.
// @depends   workflow, artifact, io, tasks, core
#include <doctest.h>

#include "workflow_test_steps.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/workflow/registry.h>
#include <ithaca/workflow/session.h>

#include <string>
#include <vector>

using namespace ithaca;
using test_steps::waitUntil;
using workflow::StepState;

namespace {

// Registr se dvema moduly a popis workflow: vystup "numbers" kroku numbers je vstupem kroku sum.
struct Fixture {
    io::MemVfs             vfs;
    tasks::JobManager      jobs{2};
    workflow::StepRegistry registry;
    workflow::SessionSpec  spec;

    Fixture() {
        registry.install(test_steps::install_numbers);
        registry.install(test_steps::install_sum);
        spec.project_dir = "/project";
        spec.links = {{"numbers", "numbers", "sum", "numbers"}, {"sum", "sum", "sum.detail", "sum"}};
    }
};

// Otevre krok, pusti ho bez okna a zavre (to, co dela tlacitko "spocitat" nebo prikazova radka).
int runStep(workflow::Session& session, const std::string& id, const std::vector<std::string>& args = {}) {
    Result<workflow::IWorkflowStep*> step = session.open(id);
    REQUIRE(step.ok());
    const int code = step.value()->runHeadless(args);
    session.close(id);
    return code;
}

}  // namespace

TEST_CASE("session: soubory kroku podle propojeni a strom kroku") {
    Fixture fixture;
    workflow::Session session(fixture.vfs, fixture.registry, fixture.jobs, 5);
    REQUIRE(session.configure(fixture.spec).ok());

    REQUIRE(session.steps().size() == 3);
    CHECK(session.steps()[0].info.id == "numbers");
    CHECK(session.steps()[1].info.id == "sum");
    CHECK(session.steps()[2].info.id == "sum.detail");
    CHECK(session.steps()[2].depth == 1);                      // podzalozka kroku sum

    const workflow::StepPaths* numbers = session.paths("numbers");
    const workflow::StepPaths* sum = session.paths("sum");
    REQUIRE(numbers);
    REQUIRE(sum);
    CHECK(numbers->outputs.at("numbers") == "/project/numbers/numbers.artifact.json");
    CHECK(numbers->work_dir == "/project/numbers/work");
    CHECK(numbers->inputs.empty());
    // Vstup kroku sum JE vystupni soubor kroku numbers - zadna jina vazba mezi moduly neni.
    REQUIRE(sum->inputs.at("numbers").size() == 1);
    CHECK(sum->inputs.at("numbers")[0] == numbers->outputs.at("numbers"));
    CHECK(session.paths("missing") == nullptr);
    CHECK(session.step("sum") != nullptr);
    CHECK(session.step("missing") == nullptr);
    CHECK(session.status("missing").state == StepState::Blocked);
}

TEST_CASE("session: zmena vstupu -> naslednik zastaraly -> prepocet -> cerstvy (sledovani pres Watcher)") {
    Fixture fixture;
    workflow::Session session(fixture.vfs, fixture.registry, fixture.jobs, 5);   // dotaz Watcheru po 5 ms
    REQUIRE(session.configure(fixture.spec).ok());

    // Na zacatku: prvni krok muze pocitat, druhy nema vstup.
    CHECK(session.status("numbers").state == StepState::Ready);
    CHECK(session.status("sum").state == StepState::Blocked);
    CHECK(session.status("sum").reason.find("input 'numbers' is missing") != std::string::npos);
    CHECK(session.status("sum.detail").state == StepState::Blocked);

    // Krok 1 vyda vystup. Zmenu neohlasuje nikdo rucne: precte ji Watcher a prevezme pump().
    CHECK(runStep(session, "numbers", {"1,2,3"}) == 0);
    CHECK(waitUntil([&] { session.pump(); return session.status("numbers").state == StepState::Done; }));
    CHECK(waitUntil([&] { session.pump(); return session.status("sum").state == StepState::Ready; }));

    // Krok 2 spocita svuj vystup z vystupu kroku 1.
    CHECK(runStep(session, "sum") == 0);
    CHECK(waitUntil([&] { session.pump(); return session.status("sum").state == StepState::Done; }));
    CHECK(session.status("sum").freshness == artifact::Freshness::Fresh);
    CHECK(waitUntil([&] { session.pump(); return session.status("sum.detail").state == StepState::Ready; }));
    Result<artifact::Header> sum = artifact::readHeader(fixture.vfs, session.paths("sum")->outputs.at("sum"));
    REQUIRE(sum.ok());
    CHECK(sum.value().data["sum"] == 6);
    REQUIRE(sum.value().inputs.size() == 1);
    CHECK(sum.value().inputs[0].role == "numbers");
    CHECK(sum.value().inputs[0].revision == 1);

    // ZMENA VSTUPU: krok 1 prepise vystup novou revizi -> krok 2 je zastaraly.
    CHECK(runStep(session, "numbers", {"10,20"}) == 0);
    CHECK(waitUntil([&] { session.pump(); return session.status("sum").state == StepState::Stale; }));
    CHECK(session.status("sum").freshness == artifact::Freshness::Stale);
    CHECK(session.status("numbers").state == StepState::Done);

    // PREPOCET: krok 2 pocita znovu -> cerstvy, s odkazem na novou revizi vstupu.
    CHECK(runStep(session, "sum") == 0);
    CHECK(waitUntil([&] { session.pump(); return session.status("sum").state == StepState::Done; }));
    sum = artifact::readHeader(fixture.vfs, session.paths("sum")->outputs.at("sum"));
    REQUIRE(sum.ok());
    CHECK(sum.value().data["sum"] == 30);
    CHECK(sum.value().inputs[0].revision == 2);
    CHECK(sum.value().revision == 2);

    // Rozpracovany vstup -> rozpracovany vystup (final az po final vstupu).
    CHECK(runStep(session, "numbers", {"5", "--draft"}) == 0);
    CHECK(waitUntil([&] { session.pump(); return session.status("numbers").state == StepState::Draft; }));
    CHECK(waitUntil([&] { session.pump(); return session.status("sum").state == StepState::Stale; }));
    CHECK(runStep(session, "sum") == 0);
    CHECK(waitUntil([&] { session.pump(); return session.status("sum").state == StepState::Draft; }));
    CHECK(runStep(session, "numbers", {"5"}) == 0);            // "zapeceni" vstupu jako final
    CHECK(waitUntil([&] { session.pump(); return session.status("sum").state == StepState::Stale; }));
    CHECK(runStep(session, "sum") == 0);
    CHECK(waitUntil([&] { session.pump(); return session.status("sum").state == StepState::Done; }));

    // Vstup zmizel -> naslednik je Blocked.
    fixture.vfs.remove(session.paths("numbers")->outputs.at("numbers"));
    CHECK(waitUntil([&] { session.pump(); return session.status("sum").state == StepState::Blocked; }));
    CHECK(session.status("numbers").state == StepState::Ready);
}

TEST_CASE("session: pump() necte disk - bez zmeny nic nehlasi; refreshNow precte hned") {
    Fixture fixture;
    workflow::Session session(fixture.vfs, fixture.registry, fixture.jobs, 60000);   // Watcher prakticky spi
    REQUIRE(session.configure(fixture.spec).ok());
    CHECK(session.pump() == 0);

    REQUIRE(test_steps::writeNumbers(fixture.vfs, "/project/numbers/numbers.artifact.json", {4}, true).ok());
    CHECK(session.refreshNow() == 2);                          // numbers: Ready -> Done, sum: Blocked -> Ready
    CHECK(session.status("numbers").state == StepState::Done);
    CHECK(session.status("sum").state == StepState::Ready);
    CHECK(session.refreshNow() == 0);

    // Poskozeny soubor vstupu: naslednik je Blocked s duvodem.
    fixture.vfs.addText("/project/numbers/numbers.artifact.json", "garbage");
    CHECK(session.refreshNow() >= 1);
    CHECK(session.status("sum").state == StepState::Blocked);
    CHECK(session.status("sum").reason.find("cannot be read") != std::string::npos);
}

TEST_CASE("session: vnejsi zdroje a vice zdroju na roli") {
    Fixture fixture;
    REQUIRE(test_steps::writeNumbers(fixture.vfs, "/import/a.artifact.json", {100}, true).ok());
    REQUIRE(test_steps::writeNumbers(fixture.vfs, "/import/b.artifact.json", {200}, true).ok());
    fixture.spec.sources["sum"]["extra"] = {"/import/a.artifact.json", "/import/b.artifact.json"};
    workflow::Session session(fixture.vfs, fixture.registry, fixture.jobs, 5);
    REQUIRE(session.configure(fixture.spec).ok());
    CHECK(session.paths("sum")->inputs.at("extra").size() == 2);

    CHECK(runStep(session, "numbers", {"1"}) == 0);
    session.refreshNow();
    CHECK(runStep(session, "sum") == 0);
    session.refreshNow();
    CHECK(session.status("sum").state == StepState::Done);
    Result<artifact::Header> sum = artifact::readHeader(fixture.vfs, session.paths("sum")->outputs.at("sum"));
    REQUIRE(sum.ok());
    CHECK(sum.value().data["sum"] == 301);
    REQUIRE(sum.value().inputs.size() == 3);
    CHECK(sum.value().inputs[1].role == "extra#0");
    CHECK(sum.value().inputs[2].role == "extra#1");

    // Zmena DRUHEHO vnejsiho zdroje udela vystup zastaralym.
    REQUIRE(test_steps::writeNumbers(fixture.vfs, "/import/b.artifact.json", {250}, true).ok());
    CHECK(waitUntil([&] { session.pump(); return session.status("sum").state == StepState::Stale; }));

    // Zdroj pro neznamy krok nebo roli je chyba konfigurace.
    workflow::SessionSpec bad = fixture.spec;
    bad.sources["nobody"]["x"] = {"/a"};
    CHECK(session.configure(bad).code == ErrorCode::InvalidArgument);
    bad = fixture.spec;
    bad.sources["sum"]["nope"] = {"/a"};
    CHECK(session.configure(bad).code == ErrorCode::InvalidArgument);
}

TEST_CASE("session: chyby konfigurace - spatne propojeni a prazdna slozka") {
    Fixture fixture;
    workflow::Session session(fixture.vfs, fixture.registry, fixture.jobs, 5);
    workflow::SessionSpec spec = fixture.spec;
    spec.project_dir.clear();
    CHECK(session.configure(spec).code == ErrorCode::InvalidArgument);

    spec = fixture.spec;
    spec.links.push_back({"numbers", "numbers", "sum.detail", "sum"});   // test-numbers do vstupu test-sum
    CHECK(session.configure(spec).code == ErrorCode::Format);
    CHECK(session.pump() == 0);                                // nenakonfigurovana relace nic nedela
    CHECK(session.open("sum").error().code == ErrorCode::NotFound);
}

TEST_CASE("session: bezici a neuspesny krok, vlastni duvod kroku, otevreny krok vidi zmeny vstupu") {
    Fixture fixture;
    workflow::Session session(fixture.vfs, fixture.registry, fixture.jobs, 5);
    REQUIRE(session.configure(fixture.spec).ok());
    CHECK(runStep(session, "numbers", {"1"}) == 0);
    session.refreshNow();
    CHECK(session.status("sum").state == StepState::Ready);

    session.setRunning("sum", true);
    CHECK(session.status("sum").state == StepState::Running);
    session.setRunning("sum", false);
    session.setFailed("sum", "worker crashed");
    CHECK(session.status("sum").state == StepState::Failed);
    CHECK(session.status("sum").reason == "worker crashed");
    session.setFailed("sum", "");
    CHECK(session.status("sum").state == StepState::Ready);

    // Krok sam hlasi, ze na tomto stroji pracovat nemuze.
    auto* sum = static_cast<test_steps::SumStep*>(session.step("sum"));
    sum->setBlocked("no training device");
    CHECK(session.pump() == 1);
    CHECK(session.status("sum").state == StepState::Blocked);
    CHECK(session.status("sum").reason == "no training device");
    sum->setBlocked("");
    session.pump();

    // Otevreny krok ma vlastni Watcher: zmenu sveho vstupu vidi sam, bez prostrednika.
    Result<workflow::IWorkflowStep*> opened = session.open("sum");
    REQUIRE(opened.ok());
    CHECK(session.isOpen("sum"));
    CHECK(session.open("sum").value() == opened.value());      // druhe open vraci tentyz krok
    CHECK(waitUntil([&] { return sum->takeInputChanges() > 0; }));   // prvni stav vstupu
    CHECK(runStep(session, "numbers", {"2"}) == 0);
    CHECK(waitUntil([&] { return sum->takeInputChanges() > 0; }));   // zmena vstupu za behu
    // Relace o zmenu neprisla: ma vlastni Watcher.
    CHECK(waitUntil([&] { session.pump(); return session.paths("numbers") != nullptr &&
                                                 session.status("numbers").state == StepState::Done; }));
    session.close("sum");
    CHECK_FALSE(session.isOpen("sum"));
    session.close("sum");                                      // opakovane zavreni nevadi
}
