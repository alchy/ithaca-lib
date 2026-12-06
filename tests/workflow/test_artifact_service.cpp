// @component workflow-tests
// @purpose   Test sluzby zapisujici artefakt: casovac misto rucniho tick(), omezena cetnost zapisu, final na konci, ctenar za behu.
// @depends   workflow, artifact, io, tasks
#include <doctest.h>

#include "workflow_test_steps.h"

#include <ithaca/artifact/artifact.h>
#include <ithaca/artifact/watcher.h>
#include <ithaca/io/mem_vfs.h>
#include <ithaca/tasks/job_manager.h>
#include <ithaca/workflow/artifact_service.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace ithaca;
using test_steps::waitUntil;

namespace {

struct CountState   { int value = 0; };
struct CountCommand { int add = 0; };

// Sluzba, ktera pocita do zadaneho cile a po kazdem kroku nabidne stav k zapisu.
class CountService : public workflow::ArtifactService<CountState, CountCommand> {
public:
    CountService(tasks::JobManager& jobs, io::Vfs& vfs, const std::string& path, int min_write_interval_ms,
                 artifact::ThrottledWriter::ClockFn clock = {})
        : ArtifactService(jobs, options(), vfs, path, min_write_interval_ms, std::move(clock)) {}
    ~CountService() override { stopAndWait(); }

    std::atomic<bool> finish_as_final{true};

protected:
    Status onStart(tasks::JobContext&) override { return okStatus(); }
    void onCommand(const CountCommand& command) override { target_ += command.add; }
    tasks::StepResult step(tasks::JobContext&) override {
        if (value_ >= target_) return tasks::StepResult::Wait;
        ++value_;
        auto state = std::make_shared<CountState>();
        state->value = value_;
        publish(std::move(state));
        offerArtifact();                               // zapise hned, nebo odlozi - o cetnost se stara knihovna
        return tasks::StepResult::Continue;
    }
    void onStop() override { finishArtifact(finish_as_final); }
    Status makeArtifact(artifact::Header& header, std::vector<artifact::Attachment>&) override {
        header.format = "test-count";
        header.version = 1;
        header.producer.module = "count";
        header.data["value"] = value_;
        return okStatus();
    }

private:
    static tasks::ServiceOptions options() {
        tasks::ServiceOptions options;
        options.label = "count";
        options.tick_interval_ms = 2;                  // casovac zapisu; vychozi je 250 ms
        return options;
    }
    int value_ = 0;
    int target_ = 0;
};

int valueOnDisk(io::Vfs& vfs, const std::string& path, artifact::State* status = nullptr, uint64_t* revision = nullptr) {
    Result<artifact::Header> header = artifact::readHeader(vfs, path);
    if (!header.ok()) return -1;
    if (status) *status = header.value().status;
    if (revision) *revision = header.value().revision;
    return header.value().data["value"].get<int>();
}

}  // namespace

TEST_CASE("artifact service: prvni stav hned, dalsi az po odstupu (casovac sluzby), final na konci") {
    io::MemVfs vfs;
    tasks::JobManager jobs(2);
    const std::string path = "/project/count/count.artifact.json";
    std::atomic<uint64_t> now_ms{0};                   // falesne hodiny omezovace zapisu
    CountService service(jobs, vfs, path, 2000, [&] { return now_ms.load(); });

    REQUIRE(service.start().ok());
    const uint64_t command = service.post({50});
    CHECK(waitUntil([&] { return service.status().applied_command == command && service.latest()->value == 50; }));
    CHECK(waitUntil([&] { return service.status().phase == hooks::ServicePhase::Waiting; }));

    // Padesat nabidek, ale hodiny stoji: zapsal se jen prvni stav.
    CHECK(service.artifactWrites() == 1);
    CHECK(service.artifactRevision() == 1);
    artifact::State status = artifact::State::Final;
    CHECK(valueOnDisk(vfs, path, &status) == 1);
    CHECK(status == artifact::State::Draft);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));   // casovac tika, ale odstup neuplynul
    CHECK(service.artifactWrites() == 1);

    // Odstup uplynul: odlozeny (posledni) stav zapise casovac sluzby - nikdo nevola tick() rucne,
    // a sluzba pritom spi (Wait).
    now_ms = 2000;
    CHECK(waitUntil([&] { return service.artifactRevision() == 2; }));
    CHECK(valueOnDisk(vfs, path, &status) == 50);
    CHECK(status == artifact::State::Draft);
    CHECK(service.artifactError().ok());

    // Dalsi prace a konec: posledni stav se zapise jako final bez ohledu na odstup.
    service.post({5});
    CHECK(waitUntil([&] { return service.latest()->value == 55; }));
    CHECK(service.stopAndWait(20000));
    uint64_t revision = 0;
    CHECK(valueOnDisk(vfs, path, &status, &revision) == 55);
    CHECK(status == artifact::State::Final);
    CHECK(revision == service.artifactRevision());
    CHECK(service.artifactWrites() <= 4);              // 60 stavu, nejvys 4 zapisy
    CHECK(artifact::validate(vfs, path).ok());

    // Nova sluzba nad hotovym vystupem, ktera nic nespocita: start a stop NESMI zapsat novou
    // revizi (stejny obsah s novym otiskem by udelal zastaralymi vsechny navazujici kroky).
    {
        CountService idle(jobs, vfs, path, 2000, [&] { return now_ms.load(); });
        REQUIRE(idle.start().ok());
        CHECK(waitUntil([&] { return idle.status().phase == hooks::ServicePhase::Waiting; }));
        CHECK(idle.stopAndWait(20000));
        CHECK(idle.artifactWrites() == 0);
    }
    uint64_t revision_after = 0;
    CHECK(valueOnDisk(vfs, path, &status, &revision_after) == 55);
    CHECK(revision_after == revision);
    CHECK(status == artifact::State::Final);
}

TEST_CASE("artifact service: rozpracovany konec zapise posledni stav jako draft") {
    io::MemVfs vfs;
    tasks::JobManager jobs(2);
    const std::string path = "/project/count/count.artifact.json";
    std::atomic<uint64_t> now_ms{0};
    CountService service(jobs, vfs, path, 2000, [&] { return now_ms.load(); });
    service.finish_as_final = false;
    REQUIRE(service.start().ok());
    service.post({10});
    CHECK(waitUntil([&] { return service.latest() && service.latest()->value == 10; }));
    CHECK(service.stopAndWait(20000));
    artifact::State status = artifact::State::Final;
    CHECK(valueOnDisk(vfs, path, &status) == 10);      // posledni stav je na disku i bez uplynuti odstupu
    CHECK(status == artifact::State::Draft);
}

TEST_CASE("artifact service: navazujici modul sleduje soubor za behu a nikdy nevidi rozepsanou revizi") {
    io::MemVfs vfs;
    tasks::JobManager jobs(2);
    const std::string path = "/project/count/count.artifact.json";
    CountService service(jobs, vfs, path, 5);          // skutecne hodiny, odstup 5 ms

    // "Modul B": sleduje vystup modulu A jen pres soubor.
    artifact::Watcher watcher(vfs, 2);
    watcher.watch(path);
    std::atomic<bool> stop_reader{false};
    std::atomic<int> bad_reads{0};
    std::thread reader([&] {
        uint64_t last_revision = 0;
        while (!stop_reader) {
            Result<artifact::Snapshot> snapshot = artifact::open(vfs, path);
            if (!snapshot.ok()) {
                if (snapshot.error().code != ErrorCode::NotFound) ++bad_reads;   // jeste neexistuje = v poradku
                continue;
            }
            if (snapshot.value().header.revision < last_revision) ++bad_reads;   // revize nikdy neklesa
            last_revision = snapshot.value().header.revision;
        }
    });

    const auto begin = std::chrono::steady_clock::now();
    REQUIRE(service.start().ok());
    service.post({400});

    // Modul B prubezne dostava zmeny; hodnota roste; final prijde az po skonceni modulu A.
    int last_value = 0;
    int changes = 0;
    bool saw_final = false;
    bool final_before_stop = false;
    bool stopped = false;
    CHECK(waitUntil([&] {
        artifact::Change change;
        while (watcher.poll(change)) {
            if (change.kind != artifact::ChangeKind::Updated) continue;
            ++changes;
            const int value = change.header.data["value"].get<int>();
            CHECK(value >= last_value);
            last_value = value;
            if (change.header.status == artifact::State::Final) {
                saw_final = true;
                if (!stopped) final_before_stop = true;
            }
        }
        if (!stopped && service.latest() && service.latest()->value == 400) {
            stopped = true;
            service.stop();
        }
        return saw_final;
    }));
    const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - begin).count();
    stop_reader = true;
    reader.join();
    CHECK(service.stopAndWait(20000));

    CHECK(last_value == 400);
    CHECK_FALSE(final_before_stop);
    CHECK(changes >= 1);
    CHECK(bad_reads.load() == 0);
    // Cetnost zapisu neprekrocila limit: nejvys jeden zapis za 5 ms (+ prvni a posledni).
    CHECK(service.artifactWrites() <= static_cast<uint64_t>(elapsed_ms / 5 + 3));
}
