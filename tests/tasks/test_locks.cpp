// @component tasks-tests
// @purpose   Test zamku dat: kolidujici ulohy cekaji, nekolidujici bezi soucasne, LockInfo pro GUI, Busy.
// @depends   tasks, core, hooks
#include <doctest.h>

#include "tasks_test_util.h"

#include <ithaca/core/result.h>
#include <ithaca/hooks/jobs.h>
#include <ithaca/tasks/job_manager.h>

#include <memory>
#include <string>
#include <vector>

using namespace ithaca;
using test_support::Gate;
using test_support::pumpUntil;
using test_support::stateOf;

namespace {

tasks::JobSpec lockedSpec(const std::string& label, std::vector<std::string> locks) {
    tasks::JobSpec spec;
    spec.label = label;
    spec.kind = "edit";
    spec.locks = std::move(locks);
    return spec;
}

tasks::JobFn gated(const std::shared_ptr<Gate>& gate) {
    return [gate](tasks::JobContext&) {
        gate->pass();
        return tasks::JobResult{};
    };
}

}  // namespace

TEST_CASE("locks: kolize ceka, nekolize bezi soucasne a zamek vidi GUI") {
    tasks::JobManager jobs(4);
    auto anchors_gate = std::make_shared<Gate>();
    auto second_gate = std::make_shared<Gate>();
    auto texture_gate = std::make_shared<Gate>();

    Result<hooks::JobId> first = jobs.submit(lockedSpec("Fit head", {"head.anchors"}), gated(anchors_gate));
    Result<hooks::JobId> second = jobs.submit(lockedSpec("Export head", {"head.anchors"}), gated(second_gate));
    Result<hooks::JobId> third = jobs.submit(lockedSpec("Bake texture", {"head.texture"}), gated(texture_gate));
    REQUIRE(first.ok());
    REQUIRE(second.ok());
    REQUIRE(third.ok());

    // Prvni a treti (jina data) bezi soucasne; druha ceka na zamek, i kdyz vlaken je dost.
    REQUIRE(anchors_gate->waitArrived(1));
    REQUIRE(texture_gate->waitArrived(1));
    CHECK(stateOf(jobs, second.value()) == hooks::JobState::Queued);
    CHECK(second_gate->arrived() == 0);

    std::vector<hooks::JobInfo> list;
    jobs.list(list);
    REQUIRE(list.size() == 3);
    CHECK(list[1].waiting_for == "head.anchors locked by job " + std::to_string(first.value()));
    CHECK(list[0].locks == std::vector<std::string>{"head.anchors"});

    // GUI: zamknou se JEN ovladace nad head.anchors a head.texture; ostatni data jsou volna.
    hooks::LockInfo anchors = jobs.lockOf("head.anchors");
    CHECK(anchors.locked);
    CHECK(anchors.job == first.value());
    CHECK(anchors.job_label == "Fit head");
    CHECK(jobs.lockOf("head.texture").locked);
    CHECK_FALSE(jobs.lockOf("head.shape").locked);
    CHECK_FALSE(jobs.lockOf("head").locked);            // zadna hierarchie klicu, jen presna shoda

    // lockOf dava stejnou odpoved jako pomucka nad seznamem uloh.
    for (const char* key : {"head.anchors", "head.texture", "head.shape"}) {
        hooks::LockInfo from_list = hooks::lockFromJobs(list.data(), static_cast<int>(list.size()), key);
        hooks::LockInfo from_manager = jobs.lockOf(key);
        CHECK(from_list.locked == from_manager.locked);
        CHECK(from_list.job == from_manager.job);
        CHECK(from_list.job_label == from_manager.job_label);
    }

    // Po dobehu prvni ulohy se zamek hned preda druhe (jeste pred pump()).
    anchors_gate->open();
    REQUIRE(second_gate->waitArrived(1));
    CHECK(jobs.lockOf("head.anchors").job == second.value());

    second_gate->open();
    texture_gate->open();
    CHECK(pumpUntil(jobs, 3));
    CHECK_FALSE(jobs.lockOf("head.anchors").locked);
    CHECK_FALSE(jobs.lockOf("head.texture").locked);
}

TEST_CASE("locks: uloha cekajici na zamek nebrzdi pozdejsi ulohu nad jinymi daty") {
    tasks::JobManager jobs(2);
    auto holder_gate = std::make_shared<Gate>();
    auto free_gate = std::make_shared<Gate>();
    REQUIRE(jobs.submit(lockedSpec("holder", {"a"}), gated(holder_gate)).ok());
    REQUIRE(holder_gate->waitArrived(1));
    Result<hooks::JobId> waiting = jobs.submit(lockedSpec("waiting", {"a"}), gated(holder_gate));
    REQUIRE(waiting.ok());
    REQUIRE(jobs.submit(lockedSpec("free", {"b"}), gated(free_gate)).ok());

    REQUIRE(free_gate->waitArrived(1));                 // predbehla cekajici ulohu
    CHECK(stateOf(jobs, waiting.value()) == hooks::JobState::Queued);
    holder_gate->open();
    free_gate->open();
    CHECK(pumpUntil(jobs, 3));
}

TEST_CASE("locks: uloha s vice klici ceka, dokud nejsou volne vsechny") {
    tasks::JobManager jobs(4);
    auto gate_a = std::make_shared<Gate>();
    auto gate_b = std::make_shared<Gate>();
    auto both_gate = std::make_shared<Gate>();
    REQUIRE(jobs.submit(lockedSpec("a", {"a"}), gated(gate_a)).ok());
    REQUIRE(jobs.submit(lockedSpec("b", {"b"}), gated(gate_b)).ok());
    REQUIRE(gate_a->waitArrived(1));
    REQUIRE(gate_b->waitArrived(1));
    Result<hooks::JobId> both = jobs.submit(lockedSpec("both", {"a", "b"}), gated(both_gate));
    REQUIRE(both.ok());

    gate_a->open();
    CHECK(pumpUntil(jobs, 1));
    CHECK(stateOf(jobs, both.value()) == hooks::JobState::Queued);   // "b" je porad drzene
    gate_b->open();
    REQUIRE(both_gate->waitArrived(1));
    CHECK(jobs.lockOf("a").job == both.value());
    CHECK(jobs.lockOf("b").job == both.value());
    both_gate->open();
    CHECK(pumpUntil(jobs, 2));
}

TEST_CASE("locks: reject_if_busy vrati hned Busy; bez kolize ulohu prijme") {
    tasks::JobManager jobs(2);
    auto gate = std::make_shared<Gate>();
    REQUIRE(jobs.submit(lockedSpec("Export", {"file.head_obj"}), gated(gate)).ok());
    REQUIRE(gate->waitArrived(1));

    tasks::JobSpec impatient = lockedSpec("Export again", {"file.head_obj"});
    impatient.reject_if_busy = true;
    Result<hooks::JobId> rejected = jobs.submit(impatient, gated(gate));
    CHECK_FALSE(rejected.ok());
    CHECK(rejected.error().code == ErrorCode::Busy);
    CHECK(rejected.error().message.find("file.head_obj") != std::string::npos);

    impatient.locks = {"file.other"};
    Result<hooks::JobId> accepted = jobs.submit(impatient, gated(gate));
    CHECK(accepted.ok());

    // Sluzby zamky nedrzi: uloha bez klicu nikdy nekoliduje.
    tasks::JobSpec no_locks = lockedSpec("service", {});
    no_locks.reject_if_busy = true;
    CHECK(jobs.submit(no_locks, gated(gate)).ok());

    gate->open();
    CHECK(pumpUntil(jobs, 3));
}

TEST_CASE("locks: zrusena cekajici uloha zamek nikdy neziska") {
    tasks::JobManager jobs(2);
    auto gate = std::make_shared<Gate>();
    REQUIRE(jobs.submit(lockedSpec("holder", {"a"}), gated(gate)).ok());
    REQUIRE(gate->waitArrived(1));
    auto never = std::make_shared<Gate>();
    Result<hooks::JobId> waiting = jobs.submit(lockedSpec("waiting", {"a"}), gated(never));
    REQUIRE(waiting.ok());
    jobs.cancel(waiting.value());
    gate->open();
    CHECK(pumpUntil(jobs, 2));
    CHECK(never->arrived() == 0);
    CHECK_FALSE(jobs.lockOf("a").locked);
}
