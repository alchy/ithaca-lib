// @component hooks-tests
// @purpose   Prekladany priklad ze stranky docs/api/hooks.md (kod mezi znackami je v dokumentaci).
// @depends   hooks, testkit
#include <doctest.h>

#include <ithaca/testkit/fake_hooks.h>

// [example]
#include <ithaca/hooks/jobs.h>
#include <ithaca/hooks/params.h>
#include <ithaca/hooks/state.h>

#include <string>
#include <vector>

// Stav, ktery prehravac vydava do GUI. Typ patri aplikaci, knihovna ho nezna.
struct PlayerState {
    int   voices = 0;
    float peak = 0.f;
};

// Fasada aplikace (hook vrstva): JEDINE, co stranky GUI z prehravace vidi. Uvnitr drzi engine,
// stranky ho nikdy nedostanou do ruky.
class PlayerHooks : public ithaca::hooks::ISnapshotSource<PlayerState> {
public:
    virtual ithaca::hooks::IParamSet& masterParams() = 0;
    virtual void noteOn(int key, int velocity) = 0;                       // okamzita cesta
    virtual void listJobs(std::vector<ithaca::hooks::JobInfo>& out) = 0;  // snimek uloh pro GUI
};

// Co stranka dela kazdy snimek: precte stav, nastavi parametr, zjisti zamek nad daty.
struct FrameResult {
    int  voices = 0;
    bool gain_applied = false;
    bool bank_locked = false;
};

FrameResult oneFrame(PlayerHooks& hooks, float wanted_gain) {
    FrameResult result;

    // 1. Stav: jedna kopie za snimek, zadny ukazatel do enginu.
    PlayerState state;
    hooks.snapshot(state);
    result.voices = state.voices;

    // 2. Parametr podle staleho id. Index se hleda jednou; set() plati HNED.
    ithaca::hooks::IParamSet& master = hooks.masterParams();
    const int gain = master.indexOf("master.gain");
    if (gain >= 0) result.gain_applied = master.set(gain, wanted_gain);

    // 3. Zamek: drzi nekdo data banky? Zamkne se jen skupina ovladacu nad nimi, ne okno.
    std::vector<ithaca::hooks::JobInfo> jobs;
    hooks.listJobs(jobs);
    result.bank_locked = ithaca::hooks::lockFromJobs(jobs.data(), static_cast<int>(jobs.size()), "bank.current").locked;
    return result;
}
// [/example]

namespace {

// Falesna fasada pro test prikladu.
class FakePlayerHooks final : public PlayerHooks {
public:
    ithaca::testkit::FakeParamSet params;
    std::vector<ithaca::hooks::JobInfo> jobs;
    PlayerState state;
    int notes = 0;

    void snapshot(PlayerState& out) const override { out = state; }
    ithaca::hooks::IParamSet& masterParams() override { return params; }
    void noteOn(int, int) override { ++notes; }
    void listJobs(std::vector<ithaca::hooks::JobInfo>& out) override { out = jobs; }
};

}  // namespace

TEST_CASE("priklad hooks: jeden snimek stranky nad fasadou") {
    FakePlayerHooks hooks;
    hooks.params.add({"master.gain", "GAIN", ithaca::hooks::ParamKind::Float, 0.f, 2.f, "%.2f", 0, ""}, 1.f);
    hooks.state.voices = 7;
    hooks.jobs.push_back(ithaca::testkit::makeJob(1, "Load bank", ithaca::hooks::JobState::Running));
    hooks.jobs.back().locks = {"bank.current"};

    const FrameResult result = oneFrame(hooks, 1.5f);
    CHECK(result.voices == 7);
    CHECK(result.gain_applied);
    CHECK(hooks.params.get(0) == 1.5f);
    CHECK(result.bank_locked);

    hooks.jobs.clear();
    CHECK_FALSE(oneFrame(hooks, 1.5f).bank_locked);
}
