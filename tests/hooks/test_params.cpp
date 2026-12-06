// @component hooks-tests
// @purpose   Test kontraktu IParamSet pres FakeParamSet: stale id, okamzity zapis, vychozi hodnota, jmena hodnot, vypinac.
// @depends   hooks, testkit
#include <doctest.h>

#include <ithaca/hooks/params.h>
#include <ithaca/testkit/fake_hooks.h>

#include <string>

using namespace ithaca;

namespace {

// Sada tri parametru, jak by ji dal efekt: zisk, tvar vlny (vyber) a ukazatel jen pro cteni.
testkit::FakeParamSet makeParams() {
    testkit::FakeParamSet params;
    params.add({"fx.gain", "GAIN", hooks::ParamKind::Float, -24.f, 12.f, "%.1f dB", 0, "AMP"}, 0.f);
    params.add({"fx.shape", "SHAPE", hooks::ParamKind::Choice, 0.f, 2.f, "%.0f", 0, "AMP"}, 1.f);
    params.add({"fx.reduction", "REDUCTION", hooks::ParamKind::Float, 0.f, 1.f, "%.2f", hooks::kParamReadOnly, ""}, 0.25f);
    params.setValueNames(1, {"sine", "saw", "square"});
    return params;
}

}  // namespace

TEST_CASE("params: index podle staleho id") {
    const testkit::FakeParamSet params = makeParams();
    CHECK(params.count() == 3);
    CHECK(params.indexOf("fx.gain") == 0);
    CHECK(params.indexOf("fx.shape") == 1);
    CHECK(params.indexOf("fx.missing") == -1);
    CHECK(params.indexOf(nullptr) == -1);
    CHECK(std::string(params.info(0).label) == "GAIN");
    CHECK(std::string(params.info(99).id).empty());   // index mimo rozsah: prazdny popis, zadny pad
}

TEST_CASE("params: set se provede hned a orizne do rozsahu") {
    testkit::FakeParamSet params = makeParams();
    CHECK(params.set(0, 6.f));
    CHECK(params.get(0) == 6.f);                      // okamzita cesta: hodnota plati hned
    CHECK(params.set(0, 100.f));
    CHECK(params.get(0) == 12.f);                     // orez do max
    CHECK(params.set_calls.size() == 2);
    CHECK(params.set_calls[1].value == 12.f);

    CHECK_FALSE(params.set(2, 0.9f));                 // jen pro cteni
    CHECK(params.get(2) == 0.25f);
    CHECK_FALSE(params.set(-1, 0.f));
    CHECK_FALSE(params.set(3, 0.f));
}

TEST_CASE("params: vychozi hodnota se smi zmenit za behu a reset ji respektuje") {
    testkit::FakeParamSet params = makeParams();
    params.set(0, 3.f);
    params.set(1, 2.f);
    params.setDefault(0, -6.f);                       // "nacten jiny nastroj"
    CHECK(params.defaultOf(0) == -6.f);

    hooks::resetToDefaults(params);
    CHECK(params.get(0) == -6.f);
    CHECK(params.get(1) == 1.f);
    CHECK(params.get(2) == 0.25f);                    // read-only reset preskoci
}

TEST_CASE("params: jmena hodnot a vypinac skupiny") {
    testkit::FakeParamSet params = makeParams();
    CHECK(std::string(params.valueName(1, 0)) == "sine");
    CHECK(std::string(params.valueName(1, 2)) == "square");
    CHECK(params.valueName(1, 3) == nullptr);         // mimo rozsah
    CHECK(params.valueName(0, 0) == nullptr);         // parametr bez jmen

    CHECK_FALSE(params.hasEnable());
    CHECK(params.enabled());                          // sada bez vypinace je vzdy zapnuta
    params.setHasEnable(true, false);
    CHECK(params.hasEnable());
    CHECK_FALSE(params.enabled());
    params.setEnabled(true);
    CHECK(params.enabled());
    CHECK(params.enable_calls == 1);
}
