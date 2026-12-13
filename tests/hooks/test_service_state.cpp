// @component hooks-tests
// @purpose   Test kontraktu sluzby, snimku stavu, proudu stavu a fronty prikazu pres falesne zdroje.
// @depends   hooks, core, testkit
#include <doctest.h>

#include <ithaca/core/result.h>
#include <ithaca/hooks/command.h>
#include <ithaca/hooks/service.h>
#include <ithaca/hooks/state.h>
#include <ithaca/testkit/fake_hooks.h>

#include <memory>
#include <ostream>   // MSVC: vypis shared_ptr v CHECK potrebuje uplny std::ostream
#include <string>
#include <vector>

using namespace ithaca;

namespace {

struct PlayerState {
    int   voices = 0;
    float peak = 0.f;
};

// Typovany prikaz sluzby: velka data se predavaji vlastnictvim (sdileny ukazatel na nemenna data).
struct MoveAnchor {
    int   anchor = 0;
    float x = 0.f, y = 0.f, z = 0.f;
    std::shared_ptr<const std::vector<float>> weights;
};

}  // namespace

TEST_CASE("service: faze, pauza jako priznak a chyba startu hodnotou") {
    testkit::FakeServiceControl service;
    hooks::IServiceControl& control = service;

    CHECK(control.status().phase == hooks::ServicePhase::Stopped);
    CHECK(control.start().ok());
    CHECK(control.status().phase == hooks::ServicePhase::Running);

    const Status again = control.start();             // uz bezi
    CHECK(again.code == ErrorCode::Busy);

    control.pause();
    CHECK(control.status().paused);
    CHECK(control.status().phase == hooks::ServicePhase::Running);   // pauza neni faze
    control.resume();
    CHECK_FALSE(control.status().paused);
    control.stop();
    CHECK(control.status().phase == hooks::ServicePhase::Stopped);
    CHECK(service.start_calls == 2);
    CHECK(service.stop_calls == 1);

    CHECK(std::string(hooks::servicePhaseName(hooks::ServicePhase::Waiting)) == "Waiting");
    CHECK(std::string(hooks::servicePhaseName(static_cast<hooks::ServicePhase>(99))) == "Unknown");
}

TEST_CASE("state: snimek na pozadani kopiruje stav do struktury volajiciho") {
    testkit::FakeSnapshotSource<PlayerState> source;
    source.state.voices = 12;
    source.state.peak = 0.5f;

    const hooks::ISnapshotSource<PlayerState>& hook = source;
    PlayerState seen;
    hook.snapshot(seen);
    CHECK(seen.voices == 12);
    CHECK(seen.peak == 0.5f);

    source.state.voices = 13;                         // zmena zdroje kopii neovlivni
    CHECK(seen.voices == 12);
    CHECK(source.snapshot_calls == 1);
}

TEST_CASE("state: proud stavu vydava nemenne snimky s rostouci verzi") {
    testkit::FakeStateStream<PlayerState> stream;
    CHECK(stream.version() == 0);
    CHECK(stream.latest() == nullptr);                // jeste nic nepublikovano

    stream.publish({4, 0.1f});
    const std::shared_ptr<const PlayerState> first = stream.latest();
    REQUIRE(first != nullptr);
    CHECK(stream.version() == 1);

    stream.publish({9, 0.9f});
    CHECK(stream.version() == 2);
    CHECK(stream.latest()->voices == 9);
    CHECK(first->voices == 4);                        // stary snimek se nemeni, dokud ho nekdo drzi
}

TEST_CASE("command: post vraci poradove cislo a prikaz nese data vlastnictvim") {
    testkit::FakeCommandQueue<MoveAnchor> queue;
    hooks::ICommandQueue<MoveAnchor>& hook = queue;

    auto weights = std::make_shared<const std::vector<float>>(std::vector<float>{0.2f, 0.8f});
    CHECK(hook.post({3, 1.f, 2.f, 3.f, weights}) == 1);
    CHECK(hook.post({4, 0.f, 0.f, 0.f, nullptr}) == 2);

    REQUIRE(queue.posted.size() == 2);
    CHECK(queue.posted[0].anchor == 3);
    CHECK(queue.posted[0].weights.get() == weights.get());   // zadna kopie dat
    CHECK(weights.use_count() == 2);
}
