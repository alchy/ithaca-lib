// @component workflow-tests
// @purpose   Test prikazove radky kroku: vypis kroku, stav z hlavicek, beh kroku nad ulozenymi vstupy, chyby pouziti.
// @depends   workflow, artifact, io, tasks
#include <doctest.h>

#include "workflow_test_steps.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/io/native_vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/workflow/cli.h>
#include <ithaca/workflow/registry.h>

#include <atomic>
#include <filesystem>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#  include <process.h>
#else
#  include <unistd.h>
#endif

using namespace ithaca;

namespace {

struct Run {
    int         code = 0;
    std::string out;
    std::string err;
};

Run run(const workflow::StepRegistry& registry, io::Vfs& vfs, const std::vector<std::string>& args) {
    std::ostringstream out, err;
    Run result;
    result.code = workflow::runStepCli(registry, args, vfs, out, err);
    result.out = out.str();
    result.err = err.str();
    return result;
}

workflow::StepRegistry makeRegistry() {
    workflow::StepRegistry registry;
    registry.install(test_steps::install_numbers);
    registry.install(test_steps::install_sum);
    return registry;
}

}  // namespace

TEST_CASE("cli: steps vypise strom kroku s kontrakty") {
    workflow::StepRegistry registry = makeRegistry();
    io::MemVfs vfs;
    Run listed = run(registry, vfs, {"steps"});
    CHECK(listed.code == 0);
    const std::string expected =
        "numbers  \"Numbers\"  1.0.0\n"
        "    out  numbers:test-numbers v1\n"
        "sum  \"Sum\"  1.0.0\n"
        "    in   numbers:test-numbers v1\n"
        "    in   extra:test-numbers v1 [many] [optional]\n"
        "    out  sum:test-sum v1\n"
        "  sum.detail  \"Sum detail\"  1.0.0\n"
        "      in   sum:test-sum v1\n";
    CHECK(listed.out == expected);
}

TEST_CASE("cli: krok z prikazove radky nad ulozenymi vstupy - stav, beh, prepocet") {
    workflow::StepRegistry registry = makeRegistry();
    io::MemVfs vfs;
    const std::string numbers = "/data/numbers.artifact.json";
    const std::string sum = "/data/out/sum.artifact.json";

    // Krok bez vstupu: argumenty za "--" dostane runHeadless.
    Run made = run(registry, vfs, {"step", "numbers", "--out", "numbers=" + numbers, "--", "1,2,3"});
    CHECK(made.code == 0);
    CHECK(made.out == "step 'numbers': ok, state Done\n");
    CHECK(made.err.empty());

    // Stav nasledujiciho kroku jen z hlavicek.
    const std::vector<std::string> files = {"--in", "numbers=" + numbers, "--out", "sum=" + sum};
    std::vector<std::string> state_args = {"state", "sum"};
    state_args.insert(state_args.end(), files.begin(), files.end());
    CHECK(run(registry, vfs, state_args).out == "Ready\n");

    std::vector<std::string> step_args = {"step", "sum"};
    step_args.insert(step_args.end(), files.begin(), files.end());
    Run computed = run(registry, vfs, step_args);
    CHECK(computed.code == 0);
    CHECK(computed.out == "step 'sum': ok, state Done\n");
    Result<artifact::Header> header = artifact::readHeader(vfs, sum);
    REQUIRE(header.ok());
    CHECK(header.value().data["sum"] == 6);
    CHECK(run(registry, vfs, state_args).out == "Done\n");
    CHECK(vfs.stat("/data/out/work").kind == io::FileKind::Dir);   // vychozi pracovni slozka vedle vystupu

    // Zmena vstupu -> zastaraly -> prepocet z prikazove radky -> hotovo.
    CHECK(run(registry, vfs, {"step", "numbers", "--out", "numbers=" + numbers, "--", "7"}).code == 0);
    Run stale = run(registry, vfs, state_args);
    CHECK(stale.code == 0);
    CHECK(stale.out == "Stale: output 'sum' was computed from other inputs than those on disk\n");
    CHECK(run(registry, vfs, step_args).code == 0);
    CHECK(run(registry, vfs, state_args).out == "Done\n");
    CHECK(artifact::readHeader(vfs, sum).value().data["sum"] == 7);

    // Vice zdroju na roli a vlastni pracovni slozka.
    REQUIRE(test_steps::writeNumbers(vfs, "/data/a.artifact.json", {10}, true).ok());
    REQUIRE(test_steps::writeNumbers(vfs, "/data/b.artifact.json", {20}, true).ok());
    std::vector<std::string> many = step_args;
    many.insert(many.end(), {"--in", "extra=/data/a.artifact.json", "--in", "extra=/data/b.artifact.json",
                             "--work", "/scratch/sum"});
    CHECK(run(registry, vfs, many).code == 0);
    CHECK(artifact::readHeader(vfs, sum).value().data["sum"] == 37);
    CHECK(vfs.stat("/scratch/sum").kind == io::FileKind::Dir);
}

TEST_CASE("cli: krok bez vstupu je Blocked; selhani kroku = kod 1") {
    workflow::StepRegistry registry = makeRegistry();
    io::MemVfs vfs;
    Run blocked = run(registry, vfs, {"step", "sum", "--in", "numbers=/missing.artifact.json", "--out", "sum=/o/sum.artifact.json"});
    CHECK(blocked.code == 1);
    CHECK(blocked.err.find("step 'sum' is blocked: input 'numbers' is missing") != std::string::npos);
    CHECK(vfs.stat("/o/sum.artifact.json").kind == io::FileKind::None);

    Run not_connected = run(registry, vfs, {"state", "sum", "--out", "sum=/o/sum.artifact.json"});
    CHECK(not_connected.code == 0);
    CHECK(not_connected.out == "Blocked: input 'numbers' is not connected\n");

    REQUIRE(test_steps::writeNumbers(vfs, "/n.artifact.json", {1}, true).ok());
    Run failed = run(registry, vfs, {"step", "sum", "--in", "numbers=/n.artifact.json", "--out", "sum=/o/sum.artifact.json",
                                     "--", "--fail"});
    CHECK(failed.code == 1);
    CHECK(failed.out == "step 'sum': failed with code 7, state Ready\n");
}

TEST_CASE("cli: spatne pouziti = kod 2 a napoveda") {
    workflow::StepRegistry registry = makeRegistry();
    io::MemVfs vfs;
    auto usage = [&](const std::vector<std::string>& args, const char* text) {
        Run result = run(registry, vfs, args);
        CHECK(result.code == 2);
        CHECK_MESSAGE(result.err.find(text) != std::string::npos, result.err);
    };
    usage({}, "usage:");
    usage({"frobnicate"}, "unknown command 'frobnicate'");
    usage({"step"}, "needs a step id");
    usage({"step", "nobody"}, "unknown step 'nobody'; known steps: numbers sum sum.detail");
    usage({"step", "sum", "--in"}, "'--in' needs a value");
    usage({"step", "sum", "--in", "numbers"}, "expected role=path");
    usage({"step", "sum", "--in", "wrong=/a"}, "step has no input 'wrong'");
    usage({"step", "sum", "--out", "wrong=/a"}, "step has no output 'wrong'");
    usage({"step", "sum", "--out", "sum=/a", "--out", "sum=/b"}, "output 'sum' is given twice");
    usage({"step", "sum", "--verbose"}, "unknown argument '--verbose'");
    usage({"step", "sum", "--in", "numbers=/a"}, "output 'sum' is not given");
}

TEST_CASE("cli: skutecne soubory v docasne slozce (nativni Vfs) a pumpUntil") {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() /
#if defined(_WIN32)
        ("ithaca-lib-test-workflow-cli-" + std::to_string(_getpid()));
#else
        ("ithaca-lib-test-workflow-cli-" + std::to_string(getpid()));
#endif
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    {
        workflow::StepRegistry registry = makeRegistry();
        const std::string numbers = (dir / "numbers.artifact.json").string();
        const std::string sum = (dir / "sum" / "sum.artifact.json").string();
        Run made = run(registry, io::nativeVfs(), {"step", "numbers", "--out", "numbers=" + numbers, "--", "4,5"});
        CHECK(made.code == 0);
        Run computed = run(registry, io::nativeVfs(), {"step", "sum", "--in", "numbers=" + numbers, "--out", "sum=" + sum});
        CHECK(computed.code == 0);
        CHECK(std::filesystem::exists(sum));
        CHECK(artifact::validate(io::nativeVfs(), sum).ok());
        CHECK(artifact::readHeader(io::nativeVfs(), sum).value().data["sum"] == 9);
    }
    std::filesystem::remove_all(dir, ec);

    // pumpUntil: doruci vysledek ulohy na volajicim vlakne a vrati se, jakmile je hotovo.
    tasks::JobManager jobs(1);
    std::atomic<bool> delivered{false};
    REQUIRE(jobs.submit({}, [](tasks::JobContext&) { return tasks::JobResult{}; },
                        [&](const hooks::JobInfo&, const tasks::JobResult&) { delivered = true; }).ok());
    CHECK(workflow::pumpUntil(jobs, [&] { return delivered.load(); }, 20000));
    CHECK_FALSE(workflow::pumpUntil(jobs, [] { return false; }, 20));   // limit vyprsel
}
