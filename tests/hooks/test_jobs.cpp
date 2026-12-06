// @component hooks-tests
// @purpose   Test dat o ulohach: Progress s pevnymi buffery, JobInfo, LockInfo a hledani zamku v seznamu uloh.
// @depends   hooks, testkit
#include <doctest.h>

#include <ithaca/hooks/jobs.h>
#include <ithaca/hooks/progress.h>
#include <ithaca/testkit/fake_hooks.h>

#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

using namespace ithaca;

TEST_CASE("progress: kopie bez alokace a podil hotove prace") {
    // Struktura se kopiruje kazdy snimek, proto nesmi nest std::string ani jiny vlastnik pameti.
    CHECK(std::is_trivially_copyable<hooks::Progress>::value);

    hooks::Progress progress;
    CHECK(hooks::progressFraction(progress) == 0.f);   // neznamy rozsah
    progress.total = 200;
    progress.done = 50;
    CHECK(hooks::progressFraction(progress) == doctest::Approx(0.25f));
    progress.done = 500;
    CHECK(hooks::progressFraction(progress) == 1.f);   // nikdy pres 1
    progress.done = -3;
    CHECK(hooks::progressFraction(progress) == 0.f);
}

TEST_CASE("progress: dlouhy text se orizne a vzdy konci nulou") {
    hooks::Progress progress;
    hooks::setProgressPhase(progress, "decode");
    CHECK(std::string(progress.phase) == "decode");

    const std::string long_text(500, 'x');
    hooks::setProgressMessage(progress, long_text.c_str());
    CHECK(std::strlen(progress.message) == sizeof(progress.message) - 1);
    hooks::setProgressPhase(progress, long_text.c_str());
    CHECK(std::strlen(progress.phase) == sizeof(progress.phase) - 1);

    hooks::setProgressMessage(progress, nullptr);
    CHECK(progress.message[0] == 0);
}

TEST_CASE("progress: doplnkove udaje podle klice") {
    hooks::Progress progress;
    CHECK(hooks::setProgressValue(progress, "bytes_loaded", 100.0));
    CHECK(hooks::setProgressValue(progress, "budget_bytes", 400.0));
    CHECK(hooks::setProgressValue(progress, "bytes_loaded", 250.0));   // prepis, ne dalsi polozka
    CHECK(progress.value_count == 2);
    CHECK(hooks::progressValue(progress, "bytes_loaded") == 250.0);
    CHECK(hooks::progressValue(progress, "missing", -1.0) == -1.0);

    CHECK(hooks::setProgressValue(progress, "c", 1.0));
    CHECK(hooks::setProgressValue(progress, "d", 1.0));
    CHECK_FALSE(hooks::setProgressValue(progress, "e", 1.0));          // plno (kMaxValues)
    CHECK_FALSE(hooks::setProgressValue(progress, nullptr, 1.0));
    CHECK(progress.value_count == hooks::Progress::kMaxValues);
}

TEST_CASE("jobs: jmena stavu a dokonceni") {
    CHECK(std::string(hooks::jobStateName(hooks::JobState::Queued)) == "Queued");
    CHECK(std::string(hooks::jobStateName(hooks::JobState::Cancelling)) == "Cancelling");
    CHECK(std::string(hooks::jobStateName(static_cast<hooks::JobState>(200))) == "Unknown");

    CHECK_FALSE(hooks::jobFinished(hooks::JobState::Queued));
    CHECK_FALSE(hooks::jobFinished(hooks::JobState::Running));
    CHECK_FALSE(hooks::jobFinished(hooks::JobState::Cancelling));
    CHECK(hooks::jobFinished(hooks::JobState::Succeeded));
    CHECK(hooks::jobFinished(hooks::JobState::Failed));
    CHECK(hooks::jobFinished(hooks::JobState::Cancelled));
}

TEST_CASE("jobs: zamek drzi jen bezici uloha a shoda klice je presna") {
    std::vector<hooks::JobInfo> jobs;
    jobs.push_back(testkit::makeJob(3, "Old export", hooks::JobState::Succeeded));
    jobs.back().locks = {"head.anchors"};
    jobs.push_back(testkit::makeJob(5, "Queued fit", hooks::JobState::Queued));
    jobs.back().locks = {"head.anchors"};
    jobs.push_back(testkit::makeJob(7, "Export", hooks::JobState::Running));
    jobs.back().locks = {"file.head_obj", "head.anchors"};

    const hooks::LockInfo lock = hooks::lockFromJobs(jobs.data(), static_cast<int>(jobs.size()), "head.anchors");
    CHECK(lock.locked);
    CHECK(lock.job == 7);                       // dokoncena ani cekajici uloha data nedrzi
    CHECK(lock.job_label == "Export");

    // Zadna hierarchie klicu: "head" neni "head.anchors".
    CHECK_FALSE(hooks::lockFromJobs(jobs.data(), static_cast<int>(jobs.size()), "head").locked);
    CHECK_FALSE(hooks::lockFromJobs(jobs.data(), static_cast<int>(jobs.size()), "head.anchors.left").locked);
    CHECK_FALSE(hooks::lockFromJobs(nullptr, 0, "head.anchors").locked);

    // Uloha, ktera se prave rusi, data jeste drzi.
    jobs[2].state = hooks::JobState::Cancelling;
    CHECK(hooks::lockFromJobs(jobs.data(), static_cast<int>(jobs.size()), "file.head_obj").locked);
}
